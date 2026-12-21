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
    static std::atomic_bool pending{}, loading{};
    static ULONGLONG stamp{};

    Settings ReadSettings()
    {
        std::scoped_lock guard(lock);
        return settings;
    }
    void Apply(Settings cfg)
    {
        std::scoped_lock guard(lock);
        settings = cfg;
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
            ini.SaveFile(temp.c_str())>=0 && MoveFileExW(temp.c_str(),path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }

    // The task owns all engine reads. The renderer only sees normalized screen coordinates.
    static Snapshot Observe()
    {
        Snapshot out;
        const auto cfg = ReadSettings();
        auto* ui = RE::UI::GetSingleton();
        if (!cfg.enabled || loading || !ui || ui->GameIsPaused() || !ui->IsShowingMenus() ||
            !ui->IsMenuOpen(RE::HUDMenu::MENU_NAME) || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) return out;
        auto* pc = RE::PlayerCharacter::GetSingleton();
        auto* list = RE::ProcessLists::GetSingleton();
        if (!pc || !list || !pc->Is3DLoaded() || pc->IsDead() || !pc->IsInCombat()) return out;
        auto* camera = RE::Main::WorldRootCamera();
        if (!camera) return out;
        list->ForEachHighActor([&](RE::Actor* actor) {
            constexpr auto next = RE::BSContainer::ForEachResult::kContinue;
            if (!actor || actor == pc || !actor->Is3DLoaded() || actor->IsDead() || !actor->IsInCombat()) return next;
            auto target = actor->GetActorRuntimeData().currentCombatTarget.get();
            if (!target || target->IsDead()) return next;
            const bool mine = target.get() == pc;
            if ((!mine && cfg.onlyPlayer) || !actor->IsHostileToActor(pc)) return next;
            auto head = actor->GetLookingAtLocation();
            head.z += 30;
            const float distance = (head-camera->world.translate).Length();
            if (!(distance < 3000)) return next;
            float x{}, y{}, z{};
            if (!camera->WorldPtToScreenPt3(head,x,y,z,1e-5f) || !(x>=0 && x<=1 && y>=0 && y<=1)) return next;
            bool unused{};
            if (hud && cfg.follow) {
                if (!hud->HasInfoBar(actor->GetHandle(),true)) return next;
            } else if (!pc->HasLineOfSight(actor,unused)) return next;

            // Keep the nearest marks, prioritizing enemies targeting the player.
            auto better = [](const Mark& a, const Mark& b) {
                return a.player != b.player ? a.player : a.distance < b.distance;
            };
            Mark mark{x,1-y,distance,mine};
            if (out.count < out.marks.size()) out.marks[out.count++] = mark;
            else {
                auto worst = std::max_element(out.marks.begin(),out.marks.end(),better);
                if (better(mark,*worst)) *worst = mark;
            }
            return next;
        });
        return out;
    }

    Snapshot Frame()
    {
        if (loading) return {};
        if (!pending.exchange(true)) {
            SKSE::GetTaskInterface()->AddTask([] {
                auto fresh = Observe();
                std::scoped_lock guard(lock);
                published = fresh;
                stamp = GetTickCount64();
                pending = false;
            });
        }
        std::scoped_lock guard(lock);
        return GetTickCount64()-stamp < 150 ? published : Snapshot{};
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
            number("fScale",1,.5f,2),number("fOpacity",.9f,.1f,1),number("fOffsetX",0,-200,200),number("fOffsetY",0,-200,200)});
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
    }

    void Listen(SKSE::MessagingInterface::Message* msg)
    {
        using M = SKSE::MessagingInterface;
        if (!msg) return;
        if (msg->type == M::kDataLoaded) Start();
        if (msg->type == M::kPreLoadGame || msg->type == M::kPostLoadGame || msg->type == M::kNewGame) {
            std::scoped_lock guard(lock);
            published = {};
            loading = msg->type == M::kPreLoadGame;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);
    auto* messaging = SKSE::GetMessagingInterface();
    return messaging && messaging->RegisterListener(A99RO::Listen);
}