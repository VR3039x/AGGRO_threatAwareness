#include "PCH.h"
#include "Overlay.h"
#include <SimpleIni.h>
#pragma push_macro("GetModuleHandle")
#undef GetModuleHandle
#define GetModuleHandle GetModuleHandleA
#include <TrueHUDAPI.h>
#pragma pop_macro("GetModuleHandle")

namespace A99RO {
    constexpr auto path = L"Data\\SKSE\\Plugins\\A99RO.ini";
    bool trueHUD{}, provenance{}, smartTargeting{};
    static TRUEHUD_API::IVTrueHUD3* hud{};
    static std::mutex lock;
    static Settings settings;
    static Snapshot published;
    static bool pending{}, loading{};
    static uint64_t generation{};
    static ULONGLONG stamp{};
    static ULONGLONG nextPoll{};
    // Game thread only. Never retain actors or their 3D across updates.
    static std::vector<RE::ActorHandle> candidates;
    static ULONGLONG discoverAt{};
    static uint64_t cacheGeneration{};

    struct Timing {
        uint64_t count{};
        double total{}, peak{};
        void Add(Clock::time_point start) {
            const double us = std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            ++count;
            total += us;
            peak = std::max(peak,us);
        }
        double Mean() const { return count ? total / count : 0; }
    };
    struct Metrics {
        Timing observer, renderer;
        uint64_t scans{}, visits{}, bars{}, los{};
        size_t peakCandidates{};
    };
    static Metrics metrics;
    static ULONGLONG reportAt{};

    static void Report(const Metrics& report, const Settings& cfg)
    {
        if (!report.observer.count && !report.renderer.count) return;
        SKSE::log::info("Sample: {} / {}; observer n={} mean/peak {:.2f}/{:.2f} us; render n={} mean/peak {:.2f}/{:.2f} us; scans={} candidate visits={} peak candidates={} bar queries={} LOS queries={}",
            cfg.observeOnly ? "observe only" : "draw", cfg.follow && trueHUD ? "TrueHUD" : "LOS",
            report.observer.count,report.observer.Mean(),report.observer.peak,
            report.renderer.count,report.renderer.Mean(),report.renderer.peak,
            report.scans,report.visits,report.peakCandidates,report.bars,report.los);
    }

    void RecordRender(Clock::time_point start)
    {
        std::scoped_lock guard(lock);
        if (settings.diagnostics) metrics.renderer.Add(start);
    }

    // Caller holds lock. Only a task from this generation may release its pending slot.
    static void Reset()
    {
        ++generation;
        pending = false;
        stamp = nextPoll = 0;
        published = {};
        activeHUD = settings.enabled && !loading;
    }

    Settings ReadSettings()
    {
        std::scoped_lock guard(lock);
        return settings;
    }
    void Apply(Settings cfg)
    {
        Metrics report;
        Settings prev;
        {
            std::scoped_lock guard(lock);
            prev = settings;
            settings = cfg;
            if (prev.enabled != cfg.enabled || prev.follow != cfg.follow || prev.onlyPlayer != cfg.onlyPlayer ||
                prev.diagnostics != cfg.diagnostics || prev.observeOnly != cfg.observeOnly) Reset();
            else return;
            reportAt = GetTickCount64() + 15000;
            report = metrics;
            metrics = {};
        }
        Report(report,prev);
    }
    static bool Read(CSimpleIniA& ini)
    {
        std::error_code ec;
        const bool exists = std::filesystem::exists(path, ec);
        return !ec && (!exists || ini.LoadFile(path) >= 0);
    }
    bool Save(Settings s)
    {
        CSimpleIniA ini(true);
        const auto temp = std::wstring(path) + L".tmp";
        return Read(ini) && ini.SetBoolValue("General","bEnabled",s.enabled)>=0 &&
            ini.SetBoolValue("HUD","bFollowTrueHUD",s.follow)>=0 &&
            ini.SetBoolValue("HUD","bAvoidProvenanceOverlap",s.avoid)>=0 &&
            ini.SetBoolValue("HUD","bPlayerTargetsOnly",s.onlyPlayer)>=0 &&
            ini.SetDoubleValue("HUD","fScale",s.scale)>=0 && ini.SetDoubleValue("HUD","fOpacity",s.opacity)>=0 &&
            ini.SetDoubleValue("HUD","fOffsetX",s.x)>=0 && ini.SetDoubleValue("HUD","fOffsetY",s.y)>=0 &&
            ini.SetBoolValue("Diagnostics","bCollectTimings",s.diagnostics)>=0 &&
            ini.SaveFile(temp.c_str())>=0 && MoveFileExW(temp.c_str(),path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }

    // The task owns all engine reads. The renderer only sees normalized screen coordinates.
    static Snapshot Observe(const Settings& cfg, Viewport screen, Metrics& sample, ULONGLONG& delay)
    {
        Snapshot out;
        delay = 200;
        auto* ui = RE::UI::GetSingleton();
        if (!ui || ui->GameIsPaused() || !ui->IsShowingMenus() ||
            !ui->IsMenuOpen(RE::HUDMenu::MENU_NAME) || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) return out;
        auto* pc = RE::PlayerCharacter::GetSingleton();
        auto* list = RE::ProcessLists::GetSingleton();
        if (!pc || !list || !pc->Is3DLoaded() || pc->IsDead() || !pc->IsInCombat()) {
            delay = 100;
            discoverAt = 0;
            return out;
        }
        delay = 50;
        auto* camera = RE::Main::WorldRootCamera();
        if (!camera) return out;
        const auto now = GetTickCount64();
        if (now >= discoverAt) {
            if (cfg.diagnostics) ++sample.scans;
            candidates.clear();
            list->ForEachHighActor([&](RE::Actor* actor) {
                if (actor && actor != pc && actor->IsInCombat() && actor->Is3DLoaded() &&
                    !actor->IsDead() && actor->IsHostileToActor(pc)) candidates.push_back(actor->GetHandle());
                return RE::BSContainer::ForEachResult::kContinue;
            });
            discoverAt = now + 50;
        }
        if (cfg.diagnostics) sample.visits = candidates.size();
        for (const auto& handle : candidates) {
            auto actor = handle.get();
            if (!actor || !actor->Is3DLoaded() || actor->IsDead() || !actor->IsInCombat()) continue;
            auto head = actor->GetLookingAtLocation();
            head.z += 30;
            const float squared = (head-camera->world.translate).SqrLength();
            if (!(squared < 3000.f * 3000.f)) continue;
            float x{}, y{}, z{};
            if (!camera->WorldPtToScreenPt3(head,x,y,z,1e-5f) || !OnScreen(x,1-y,1,1)) continue;
            auto target = actor->GetActorRuntimeData().currentCombatTarget.get();
            if (!target || target->IsDead()) continue;
            const bool mine = target.get() == pc;
            if (!mine && cfg.onlyPlayer) continue;
            const Mark mark{x,1-y,std::sqrt(squared),mine};
            const auto pos = Place(mark,cfg,screen);
            if (!OnScreen(pos.x,pos.y,screen.width,screen.height)) continue;

            // Never pay for visibility if this candidate cannot win a slot.
            auto slot = out.marks.begin() + out.count;
            if (slot == out.marks.end()) {
                auto better = [](const Mark& a, const Mark& b) {
                    return a.player != b.player ? a.player : a.distance < b.distance;
                };
                slot = std::max_element(out.marks.begin(),out.marks.end(),better);
                if (!better(mark,*slot)) continue;
            }
            bool unused{};
            if (hud && cfg.follow) {
                if (cfg.diagnostics) ++sample.bars;
                if (!hud->HasInfoBar(handle,true)) continue;
            } else {
                if (cfg.diagnostics) ++sample.los;
                if (!pc->HasLineOfSight(actor.get(),unused)) continue;
            }

            *slot = mark;
            if (out.count < out.marks.size()) ++out.count;
        }
        return out;
    }

    RenderFrame Frame(Viewport screen)
    {
        uint64_t ticket;
        RenderFrame frame;
        {
            std::scoped_lock guard(lock);
            const auto now = GetTickCount64();
            frame.cfg = settings;
            if (settings.diagnostics) frame.start = Clock::now();
            if (!settings.enabled || loading || now < nextPoll) return frame;
            if (now-stamp < 150) frame.view = published;
            if (pending) return frame;
            pending = true;
            ticket = generation;
        }
        SKSE::GetTaskInterface()->AddTask([ticket,screen] {
            Settings cfg;
            {
                std::scoped_lock guard(lock);
                if (ticket != generation) return;
                cfg = settings;
            }
            const auto start = cfg.diagnostics ? Clock::now() : Clock::time_point{};
            if (cacheGeneration != ticket) {
                candidates.clear();
                discoverAt = 0;
                cacheGeneration = ticket;
            }
            Metrics sample;
            ULONGLONG delay;
            auto fresh = Observe(cfg,screen,sample,delay);
            std::unique_lock guard(lock);
            if (ticket != generation) return;
            published = fresh;
            stamp = GetTickCount64();
            nextPoll = fresh.count ? 0 : stamp + delay;
            pending = false;
            if (cfg.diagnostics) {
                metrics.observer.Add(start);
                metrics.scans += sample.scans;
                metrics.visits += sample.visits;
                metrics.peakCandidates = std::max<size_t>(metrics.peakCandidates,sample.visits);
                metrics.bars += sample.bars;
                metrics.los += sample.los;
                if (stamp >= reportAt) {
                    reportAt = stamp + 15000;
                    const auto report = metrics;
                    metrics = {};
                    guard.unlock();
                    Report(report,cfg);
                }
            }
        });
        return frame;
    }

    static void Start()
    {
        if (!SKSE::GetTaskInterface() || REL::Module::IsVR()) {
            SKSE::log::warn("Observer disabled: missing task interface or unsupported VR projection");
            return;
        }
        CSimpleIniA ini(true);
        if (!Read(ini)) SKSE::log::warn("Unable to read A99RO.ini");
        auto number = [&](const char* key, float fallback, float min, float max) {
            auto value = static_cast<float>(ini.GetDoubleValue("HUD",key,fallback));
            return std::isfinite(value) ? std::clamp(value,min,max) : fallback;
        };
        Apply({ini.GetBoolValue("General","bEnabled",true),ini.GetBoolValue("HUD","bFollowTrueHUD",true),
            ini.GetBoolValue("HUD","bAvoidProvenanceOverlap",true),ini.GetBoolValue("HUD","bPlayerTargetsOnly",false),
            number("fScale",1,.5f,2),number("fOpacity",.9f,.1f,1),number("fOffsetX",0,-200,200),number("fOffsetY",0,-200,200),
            ini.GetBoolValue("Diagnostics","bCollectTimings",false)});
        if (GetModuleHandleW(L"TrueHUD.dll"))
            hud = static_cast<TRUEHUD_API::IVTrueHUD3*>(TRUEHUD_API::RequestPluginAPI(TRUEHUD_API::InterfaceVersion::V3));
        trueHUD = hud != nullptr;
        provenance = GetModuleHandleW(L"Provenance.dll") != nullptr;
        smartTargeting = GetModuleHandleW(L"SmartNPCTargetSelector.dll") || GetModuleHandleW(L"SmartTargetingNPC.dll");
        const auto provider = ini.GetValue("Interface","sUIProvider","Auto");
        const bool flick = _stricmp(provider,"FLICK")==0;
        const char* active = flick ? (StartFlick()?"FLICK":StartSMF()?"SMF":"None") :
                                     (StartSMF()?"SMF":StartFlick()?"FLICK":"None");
        SKSE::log::info("Observer only. Requested {}, active {}. TrueHUD v3: {}, Provenance: {}, SmartTargetingNPC: {}",
            provider, active,trueHUD,provenance,smartTargeting);
        if (ReadSettings().diagnostics) SKSE::log::info("Collect timings enabled; automatic summaries every 15 s while observing.");
    }

    void Listen(SKSE::MessagingInterface::Message* msg)
    {
        using M = SKSE::MessagingInterface;
        if (!msg) return;
        if (msg->type == M::kDataLoaded) Start();
        if (msg->type == M::kPreLoadGame || msg->type == M::kPostLoadGame || msg->type == M::kNewGame) {
            std::scoped_lock guard(lock);
            loading = msg->type == M::kPreLoadGame;
            Reset();
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);
    auto* messaging = SKSE::GetMessagingInterface();
    return messaging && messaging->RegisterListener(A99RO::Listen);
}