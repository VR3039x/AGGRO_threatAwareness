#include "PCH.h"
#include "Overlay.h"
#include "Evidence.h"
#include "Language.h"
#include <charconv>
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
    void RequestSkin(bool trace, uint64_t epoch, bool wanted);
    bool CursorBusy(RE::UI* ui);
    void RegisterSkin();
    void QueryRows(const std::vector<RE::ActorHandle>& handles, uint64_t epoch);
    bool ResolveRow(RE::ActorHandle handle, uint64_t epoch, bool single, Mark& mark);
    static std::mutex lock;
    static Settings settings;
    static Snapshot published;
    static bool pending{}, loading{};
    static ULONGLONG stamp{};
    RenderFrame SkinFrame()
    {
        std::scoped_lock guard(lock);
        RenderFrame frame{settings};
        if (settings.enabled && settings.swf && !loading) {
            if (GetTickCount64()-stamp < 150) {
                frame.view = published;
                if (settings.diagnostics && !published.count) ++skinCounts.empty;
            } else if (settings.diagnostics) ++skinCounts.stale;
        }
        return frame;
    }
    static uint64_t generation{};
    static ULONGLONG nextPoll{};
    // Game thread only. Never retain actors or their 3D across updates.
    struct Hostile {
        RE::ActorHandle handle;
        bool player{}, known{};
        uint64_t lostAt{}, lastOther{}, lastBeat{};
        // Only a live player observation can consume this history; never retain a drawable target.
        bool RecentOther(uint64_t now) const { return lastOther && now-lastOther <= 2000; }
        unsigned Update(bool mine, uint64_t now) {
            lastOther = mine ? 0 : now;
            known = true;
            if (mine) lostAt = 0;
            else if (player) lostAt = now;
            player = mine;
            if (!lostAt) return 0;
            const auto age = now - lostAt;
            return age < 1000 ? 3 : age < 2000 ? 2 : age < 4000 ? 1 : 0;
        }
    };
    static std::vector<Hostile> lastHostiles, thisScan;
    static std::vector<size_t> candidates, bossIndices;
    static std::vector<RE::ActorHandle> bosses;
    static ULONGLONG discoverAt{};
    static uint64_t cacheGeneration{};

    // Completed spans between callbacks, not GPU time. Queue latency is not plugin work.
    static double workPeakUs{}, queuePeakUs{};
    struct Timing {
        uint64_t count{};
        double total{}, peak{};
        void Add(double us) {
            ++count;
            total += us;
            peak = std::max(peak,us);
        }
        double Record(Clock::time_point start, Clock::time_point end = Clock::now()) {
            const auto us = std::chrono::duration<double,std::micro>(end-start).count();
            Add(us);
            workPeakUs = std::max(workPeakUs,us);
            return us;
        }
        double Mean() const { return count ? total / count : 0; }
    };
    struct Cadence {
        Timing gaps;
        unsigned slow{}, hitch{}, suspended{}, gains{}, afterLog{}, afterLoad{};
        unsigned longWork{}, longQueue{};
        double hitchPeakUs{};
        void Add(double us, bool gain, bool logged, bool loaded) {
            if (us > 250000) { ++suspended; return; }
            gaps.Add(us);
            if (us < 25000) return;
            ++slow;
            if (us >= 50000) {
                ++hitch;
                longWork += workPeakUs >= 1000;
                longQueue += queuePeakUs >= 25000;
                hitchPeakUs = std::max(hitchPeakUs,workPeakUs);
            }
            gains += gain;
            afterLog += logged;
            afterLoad += loaded;
        }
    };
    // Under lock. Callback intervals are not GPU present times.
    static Clock::time_point lastCallback;
    static bool inCombat{}, sawGain{}, sawLog{}, sawLoad{};
    struct Metrics {
        Timing observer, renderer, skin;
        Timing queue, evidence, logging, flush, load, movieOpen, firstPair, gainWork;
        Cadence cadence[4];
        uint64_t scans{}, visits{}, bars{}, los{}, losses{}, pulseEligible{}, gains{}, gainEligible{};
        uint64_t beats{}, exhales{}, tiny{}, overlap{};
        unsigned hiddenGains{}, invalidated{}, offscreen{}, recovered{}, cooldown{}, full{}, resumed{}, interrupted{};
        size_t peakCandidates{};
    };
    static Metrics metrics;
    static ULONGLONG reportAt{};
    static std::atomic_uint demoSeen{};

    void RecordDemo(int stage)
    {
        const unsigned bit = 1u << (stage-1);
        if (!(demoSeen.load() & bit) && !(demoSeen.fetch_or(bit) & bit))
            SKSE::log::info("Combat DEMO: Native draw stage {}/5",stage);
    }

    static void Report(const Metrics& report, const Settings& cfg)
    {
        if (cfg.diagnostics) {
            constexpr const char* modes[]{"idle", "SWF", "Native", "observe"};
            for (unsigned i=0; i<4; ++i) {
                const auto& c = report.cadence[i];
                if (!c.gaps.count && !c.suspended) continue;
                SKSE::log::info("Combat trace: {} callback n={} mean/peak {:.2f}/{:.2f} ms >=25/50ms={}/{} slowWithGain/log/load={}/{}/{} excluded>250ms={}",
                    modes[i],c.gaps.count,c.gaps.Mean()/1000,c.gaps.peak/1000,c.slow,c.hitch,c.gains,c.afterLog,c.afterLoad,c.suspended);
                if (c.hitch) SKSE::log::info("Combat trace: {} gaps>=50ms={} withSpan>=1ms={} peakSpanUs={:.1f} withQueue>=25ms={}",
                    modes[i],c.hitch,c.longWork,c.hitchPeakUs,c.longQueue);
            }
            if (report.queue.count || report.load.count || report.logging.peak >= 1000 || report.flush.peak >= 1000)
                SKSE::log::info("Combat trace: us n/mean/peak queue={}/{:.1f}/{:.1f} gainObserver={}/{:.1f}/{:.1f} healthThreat={}/{:.1f}/{:.1f} load={}/{:.1f}/{:.1f} previousReport={:.1f} previousFlush={:.1f}",
                    report.queue.count,report.queue.Mean(),report.queue.peak,report.gainWork.count,report.gainWork.Mean(),report.gainWork.peak,
                    report.evidence.count,report.evidence.Mean(),report.evidence.peak,report.load.count,report.load.Mean(),report.load.peak,report.logging.peak,report.flush.peak);
            if (report.load.count) SKSE::log::info("SWF startup peak us: movie={:.1f} firstPair={:.1f}",report.movieOpen.peak,report.firstPair.peak);
            const auto nr = rimDraws[0].exchange(0), sr = rimDraws[1].exchange(0), failures = rimFailures.exchange(0);
            const auto ne = reliefDraws[0].exchange(0), se = reliefDraws[1].exchange(0);
            if (report.gains || report.losses || nr || sr || ne || se || failures)
                SKSE::log::info("Target pulse: observed/eligible/admitted gains={}/{}/{} losses={}/{}/{} tinyOrFaded={} overlap={} Native rim/exhale={}/{} SWF rim/exhale={}/{} rimFailed={}",
                    report.gains,report.gainEligible,report.beats,report.losses,report.pulseEligible,report.exhales,
                    report.tiny,report.overlap,nr,ne,sr,se,failures);
            if (report.skin.count)
                SKSE::log::info("SWF movie update n={} mean/peak {:.2f}/{:.2f} us",report.skin.count,report.skin.Mean(),report.skin.peak);
            if (report.scans || report.skin.count || report.gains || report.losses) {
                SKSE::log::info("Delivery: hiddenGains={} invalidated={} filteredGains={} recovered={} cooldown={} full={} resumed={} interrupted={}; SWF scaled={} verified first/second/return={}/{}/{} mismatch={}",
                    report.hiddenGains,report.invalidated,report.offscreen,report.recovered,report.cooldown,report.full,report.resumed,report.interrupted,
                    beatCounts.cores.exchange(0),beatCounts.first.exchange(0),beatCounts.second.exchange(0),beatCounts.finished.exchange(0),beatCounts.mismatch.exchange(0));
            }
            for (auto& counts : stageCounts) {
                const auto grey=counts[0].exchange(0), gold=counts[1].exchange(0), orange=counts[2].exchange(0);
                const auto deep=counts[3].exchange(0), red=counts[4].exchange(0);
                if (grey || gold || orange || deep || red)
                    SKSE::log::info("{} submissions: grey={} fading={} recent={} lost={} red={}",
                        &counts == &stageCounts[0] ? "Native" : "SWF",grey,gold,orange,deep,red);
            }
        }
        if (cfg.diagnostics && (cfg.swf || report.skin.count)) {
            const auto pulse = skinPulse.load();
            SKSE::log::info("SWF lifecycle: updating={} failed={} heartbeatMs={} (-1 absent)",skinReady.load(),skinFailed.load(),
                pulse ? static_cast<int64_t>(GetTickCount64()-pulse) : -1);
            SKSE::log::info("SWF frames: stale={} empty={} observeOnly={} menuOrHUD={} badRect={} filtered={}; clip updates: shown={} showFailed={} hideFailed={}",
                skinCounts.stale.exchange(0),skinCounts.empty.exchange(0),skinCounts.suppressed.exchange(0),
                skinCounts.blocked.exchange(0),skinCounts.badRect.exchange(0),skinCounts.filtered.exchange(0),
                skinCounts.shown.exchange(0),skinCounts.showFailed.exchange(0),skinCounts.hideFailed.exchange(0));
        }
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
        if (settings.diagnostics) metrics.renderer.Record(start);
    }

    void RecordSkinUpdate(Clock::time_point start)
    {
        std::scoped_lock guard(lock);
        if (settings.diagnostics) metrics.skin.Record(start);
    }

    void RecordSkinLoad(Clock::time_point start, Clock::time_point ready)
    {
        const auto end = Clock::now();
        std::scoped_lock guard(lock);
        if (!settings.diagnostics) return;
        using Us = std::chrono::duration<double,std::micro>;
        metrics.load.Record(start,end);
        metrics.movieOpen.Add(Us(ready-start).count());
        metrics.firstPair.Add(Us(end-ready).count());
        sawLoad = true;
    }

    // Caller holds lock. Only a task from this generation may release its pending slot.
    static void Reset()
    {
        ++generation;
        skinWarmUntil = 0;
        skinReady = false;
        skinPulse = 0;
        pending = false;
        stamp = nextPoll = 0;
        lastCallback = {};
        workPeakUs = queuePeakUs = 0;
        inCombat = sawGain = sawLog = sawLoad = false;
        published = {};
        activeHUD = settings.enabled && !loading;
        Evidence::Reset(activeHUD && settings.evidence);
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
        bool reset;
        {
            std::scoped_lock guard(lock);
            prev = settings;
            settings = cfg;
            if (prev.combatDemo != cfg.combatDemo || prev.besideBar != cfg.besideBar) demoSeen = 0;
            reset = prev.enabled != cfg.enabled || prev.confirmHostility != cfg.confirmHostility ||
                prev.follow != cfg.follow || prev.boss != cfg.boss || prev.memory != cfg.memory || prev.onlyPlayer != cfg.onlyPlayer ||
                prev.diagnostics != cfg.diagnostics || prev.evidence != cfg.evidence || prev.observeOnly != cfg.observeOnly;
            if (reset) {
                Reset();
                reportAt = GetTickCount64() + 15000;
                report = metrics;
                metrics = {};
            }
        }
        if (prev.swf != cfg.swf && cfg.diagnostics)
            SKSE::log::info("Renderer selected: {}",cfg.swf ? "SWF" : "Native");
        if (prev.pulse != cfg.pulse)
            SKSE::log::info("Pulse on target change: {}",cfg.pulse);
        // Disabled HUDs stop scheduling observers. Recheck live settings on the game task.
        if (prev.enabled && prev.swf && !prev.observeOnly && (!cfg.enabled || !cfg.swf || cfg.observeOnly)) {
            SKSE::GetTaskInterface()->AddTask([] {
                const auto current = ReadSettings();
                if (!current.enabled || !current.swf || current.observeOnly)
                    RequestSkin(current.diagnostics,cacheGeneration,false);
            });
        }
        if (prev.combatDemo != cfg.combatDemo) SKSE::log::info("Combat DEMO: {}",cfg.combatDemo ? "on" : "off");
        if (reset) Report(report,prev);
    }
    static bool Read(CSimpleIniA& ini)
    {
        std::error_code ec;
        const bool exists = std::filesystem::exists(path, ec);
        return !ec && (!exists || ini.LoadFile(path) >= 0);
    }
    static constexpr const char* colorKeys[]{"sOtherColor","sElevatedColor","sPlayerColor"};
    static constexpr unsigned ParseColor(std::string_view text, unsigned fallback)
    {
        if (text.size() != 6) return fallback;
        unsigned rgb{};
        const auto end = text.data() + text.size();
        const auto result = std::from_chars(text.data(),end,rgb,16);
        return result.ec == std::errc{} && result.ptr == end ? rgb : fallback;
    }
    static_assert(ParseColor("00cCFF",1)==0xccff && ParseColor("00fffg",1)==1 && ParseColor("FFF",1)==1);

    static void ReadAppearance(const CSimpleIniA& ini, Settings& cfg)
    {
        if (ini.IsEmpty()) return;
        // Existing pre-0.2 INIs have no appearance keys. Keep their cyan rings.
        cfg.segmented = !_stricmp(ini.GetValue("Appearance","sIndicatorStyle","Classic"),"Segmented");
        const auto preset = ini.GetValue("Appearance","sColorPreset","Classic");
        cfg.palette = !_stricmp(preset,"Nordic") ? 0 : !_stricmp(preset,"Custom") ? 2 : 1;
        for (size_t i = 0; i < cfg.colors.size(); ++i)
            cfg.colors[i] = ParseColor(ini.GetValue("CustomColors",colorKeys[i],""),cfg.colors[i]);
        cfg.memory = ini.GetBoolValue("HUD","bTargetMemory",false);
        cfg.pulse = ini.GetBoolValue("HUD","bPulseOnLoss",false);
        cfg.evidence = ini.GetBoolValue("Diagnostics","bCollectEvidence",false);
        cfg.confirmHostility = ini.GetBoolValue("General","bConfirmHostility",true);
        cfg.boss = ini.GetBoolValue("HUD","bShowBossIndicator",true);
        cfg.swf = !_stricmp(ini.GetValue("Appearance","sRenderer","Native"),"SWF");
        const auto anchor = ini.GetValue("HUD","sBossPlacement","Right");
        cfg.anchor = !_stricmp(anchor,"Top") ? Anchor::Above : Anchor::Right;
        for (size_t i=0; i<std::size(anchors); ++i) if (!_stricmp(anchor,anchors[i])) cfg.anchor = static_cast<Anchor>(i);
    }

    bool Save(Settings s)
    {
        CSimpleIniA ini(true);
        const auto temp = std::wstring(path) + L".tmp";
        if (!Read(ini)) return false;
        for (size_t i = 0; i < s.colors.size(); ++i) {
            char hex[7];
            if (sprintf_s(hex,"%06X",s.colors[i] & 0xffffff)!=6 || ini.SetValue("CustomColors",colorKeys[i],hex)<0) return false;
        }
        return ini.SetValue("HUD","sBossPlacement",anchors[static_cast<int>(s.anchor)])>=0 &&
            ini.SetBoolValue("HUD","bPulseOnLoss",s.pulse)>=0 &&
            ini.SetBoolValue("HUD","bTargetMemory",s.memory)>=0 &&
            ini.SetBoolValue("Diagnostics","bCollectTimings",s.diagnostics)>=0 &&
            ini.SetValue("Appearance","sIndicatorStyle",s.segmented ? "Segmented" : "Classic")>=0 &&
            ini.SetValue("Appearance","sRenderer",s.swf ? "SWF" : "Native")>=0 &&
            ini.SetBoolValue("Diagnostics","bCollectEvidence",s.evidence)>=0 &&
            ini.SetValue("Appearance","sColorPreset",s.palette==0 ? "Nordic" : s.palette==2 ? "Custom" : "Classic")>=0 &&
            ini.SetBoolValue("General","bEnabled",s.enabled)>=0 &&
            ini.SetBoolValue("General","bConfirmHostility",s.confirmHostility)>=0 &&
            ini.SetBoolValue("HUD","bFollowTrueHUD",s.follow)>=0 &&
            ini.SetBoolValue("HUD","bShowBossIndicator",s.boss)>=0 &&
            ini.SetDoubleValue("HUD","fBossOffsetX",s.bossX)>=0 && ini.SetDoubleValue("HUD","fBossOffsetY",s.bossY)>=0 &&
            ini.SetBoolValue("HUD","bAvoidProvenanceOverlap",s.avoid)>=0 &&
            ini.SetBoolValue("HUD","bPlayerTargetsOnly",s.onlyPlayer)>=0 &&
            ini.SetDoubleValue("HUD","fScale",s.scale)>=0 && ini.SetDoubleValue("HUD","fOpacity",s.opacity)>=0 &&
            ini.SetDoubleValue("HUD","fOffsetX",s.x)>=0 && ini.SetDoubleValue("HUD","fOffsetY",s.y)>=0 &&
            ini.SaveFile(temp.c_str())>=0 && MoveFileExW(temp.c_str(),path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }

    // UI callbacks only invalidate; query the final stack on the game task after transfers.
    static struct MenuChanges final : RE::BSTEventSink<RE::MenuOpenCloseEvent> {
        std::atomic_bool dirty{true};
        RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent*,
            RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
            dirty = true;
            // Disabling stops Frame(). Finish a deferred release on the game task after menu changes.
            if (!activeHUD && skinDeferred.exchange(false)) {
                SKSE::GetTaskInterface()->AddTask([] {
                    const auto cfg = ReadSettings();
                    if (!cfg.enabled) RequestSkin(cfg.diagnostics,cacheGeneration,false);
                });
            }
            return RE::BSEventNotifyControl::kContinue;
        }
        bool Blocked(RE::UI* ui) {
            if (dirty.exchange(false)) {
                blocked = ui->IsMenuOpen("LootMenu") || CursorBusy(ui);
            }
            return blocked;
        }
        bool blocked{};
    } menus;

    // Two independent incoming clocks and a shared relief window. Store handle values, never slots or actor pointers.
    struct PulseWindow {
        uint64_t start{};
        unsigned owners[2]{};
        uint64_t lastDraw[2]{}, started[2]{};
        bool missing[2]{};
        bool danger{}, overlapping{};

        void ApplyTo(Snapshot& view, const Settings& cfg, Viewport screen, uint64_t now, Metrics& sample)
        {
            if (!cfg.pulse || !cfg.memory || cfg.observeOnly) { *this = {}; return; }
            if (danger) {
                for (int j=0; j<2; ++j) {
                    if (now-started[j] >= heartbeatMs) owners[j] = 0;
                }
                if (!owners[0] && !owners[1]) *this = {};
            } else if (now-start >= heartbeatMs) *this = {};
            std::array<Mark*,12> gains{};
            size_t count = 0, losses = 0;
            Mark* loss = nullptr;
            Mark* active[2]{};
            for (size_t i=0; i<view.count; ++i) {
                auto& m = view.marks[i];
                if (!m.changed && m.actor != owners[0] && m.actor != owners[1]) continue;
                const auto pos = Place(m,cfg,screen);
                if (!CanPulse(cfg,MarkRadius(cfg,pos.scale),MarkAlpha(cfg,m),m.player)) {
                    if (m.changed) ++sample.tiny;
                    continue;
                }
                if (m.changed) {
                    if (m.player) gains[count++] = &m;
                    else { ++losses; loss = &m; }
                } else if (m.player == danger) {
                    for (int j=0; j<2; ++j) if (owners[j] == m.actor) active[j] = &m;
                }
            }
            // Keep only the original clock, never a stale position or a queued gain.
            for (int j=0; j<2; ++j) {
                if (!owners[j] || !danger) {
                    if (!active[j]) owners[j] = 0;
                    continue;
                }
                if (active[j] && !missing[j]) continue;
                const auto id = owners[j];
                if (now-lastDraw[j] <= 150 && active[j]) {
                    ++sample.resumed;
                    missing[j] = false;
                    continue;
                }
                if (!active[j] && now-lastDraw[j] <= 150 &&
                    std::none_of(view.marks.begin(),view.marks.begin()+view.count,[&](const Mark& m){return m.actor==id;}) &&
                    std::any_of(lastHostiles.begin(),lastHostiles.end(),[&](const Hostile& h){return h.known && h.player && h.handle.native_handle()==id;})) {
                    missing[j] = true;
                    continue;
                }
                ++sample.interrupted;
                active[j] = nullptr;
                owners[j] = 0;
                missing[j] = false;
            }
            if (!danger && count) {
                danger = true;
                owners[0] = 0;
                active[0] = nullptr;
            }
            if (!danger) {
                if (!start && losses == 1) {
                    active[0] = loss;
                    owners[0] = loss->actor;
                    ++sample.exhales;
                } else if (losses) {
                    owners[0] = 0;
                    active[0] = nullptr;
                }
                if (losses && !start) start = now;
                if (active[0]) active[0]->relief = now-start < reliefMs;
                return;
            }
            auto overlaps = [&](const Mark& a, const Mark& b) {
                const auto p = Place(a,cfg,screen), q = Place(b,cfg,screen);
                const float dx = p.x-q.x, dy = p.y-q.y;
                const float gap = 1.2f*(cfg.swf ? skinRimScale : rimScale)*(MarkRadius(cfg,p.scale)+MarkRadius(cfg,q.scale));
                return dx*dx + dy*dy < gap*gap;
            };
            if (count) {
                std::sort(gains.begin(),gains.begin()+count,[](const Mark* a,const Mark* b) {
                    if (a->fixed != b->fixed) return a->fixed;
                    if (a->distance != b->distance) return a->distance < b->distance;
                    return a->actor < b->actor;
                });
                for (size_t i=0; i<count; ++i) {
                    if (owners[0] && owners[1]) { sample.full += static_cast<unsigned>(count-i); break; }
                    auto actor = std::find_if(lastHostiles.begin(),lastHostiles.end(),[&](const Hostile& h) {
                        return h.handle.native_handle() == gains[i]->actor;
                    });
                    if (actor == lastHostiles.end()) continue;
                    if (actor->lastBeat && now-actor->lastBeat < 200) { ++sample.cooldown; continue; }
                    const int j = owners[0] ? 1 : 0;
                    active[j] = gains[i];
                    owners[j] = gains[i]->actor;
                    missing[j] = false;
                    actor->lastBeat = now;
                    started[j] = now;
                    ++sample.beats;
                }
            }
            // Overlap suppresses one outline, never the underlying heartbeat.
            const bool crowded = active[0] && active[1] && overlaps(*active[0],*active[1]);
            if (crowded && !overlapping) ++sample.overlap;
            overlapping = crowded;
            if (crowded) active[1]->coreOnly = true;
            for (int j=0; j<2; ++j) if (active[j]) {
                lastDraw[j] = now;
                active[j]->beatStart = started[j];
                active[j]->rim = Heartbeat(static_cast<unsigned>(now-started[j]));
            }
        }
    };
    static PulseWindow burst;

    // The task owns all engine reads. The renderer only sees normalized screen coordinates.
    static Snapshot Observe(const Settings& cfg, Viewport screen, Metrics& sample, ULONGLONG& delay)
    {
        Snapshot out;
        delay = 200;
        auto* ui = RE::UI::GetSingleton();
        const bool playing = ui && !ui->GameIsPaused() && ui->IsShowingMenus() &&
            ui->IsMenuOpen(RE::HUDMenu::MENU_NAME) && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
        auto* pc = playing ? RE::PlayerCharacter::GetSingleton() : nullptr;
        auto* list = playing ? RE::ProcessLists::GetSingleton() : nullptr;
        // Skyrim Souls can leave gameplay unpaused throughout a loot transfer.
        const bool combat = pc && list && pc->Is3DLoaded() && !pc->IsDead() && pc->IsInCombat() && !menus.Blocked(ui);
        RequestSkin(cfg.diagnostics,cacheGeneration,combat && cfg.swf && !cfg.observeOnly);
        if (!combat) {
            if (playing) delay = 100;
            discoverAt = 0;
            return out;
        }
        delay = 50;
        auto* camera = RE::Main::WorldRootCamera();
        if (!camera) { discoverAt = 0; return out; }
        const auto now = GetTickCount64();
        auto trace = [&](const Hostile& entry, const char* reason) {
            if (!cfg.diagnostics || !cfg.evidence) return;
            auto actor = entry.handle.get();
            if (actor) SKSE::log::info("Transition: ms={} actor={:08X} reason={} lastOtherMs={}",
                now,actor->GetFormID(),reason,entry.lastOther ? now-entry.lastOther : 0);
        };
        auto invalidate = [&](Hostile& entry, const char* reason) {
            if (entry.known) { ++sample.invalidated; trace(entry,reason); }
            entry.known = entry.player = false;
            entry.lostAt = 0;
            if (entry.lastOther && !entry.RecentOther(now)) {
                trace(entry,"expired");
                entry.lastOther = 0;
            }
        };
        if (cfg.combatDemo && !cfg.observeOnly) out.demoStage = ReplayStage(now % 4000);
        if (now >= discoverAt) {
            if (!discoverAt && cfg.evidence) Evidence::ClearTracks();
            if (cfg.diagnostics) ++sample.scans;
            candidates.clear();
            bosses.clear();
            bossIndices.clear();
            if (!discoverAt || now-discoverAt > 200) { lastHostiles.clear(); burst = {}; }
            else if (now-discoverAt > 100) {
                // Keep only active incoming clocks through a short stall, never stale positions or target history.
                std::erase_if(lastHostiles, [&](Hostile& h) {
                    const auto id = h.handle.native_handle();
                    if (!burst.danger || !h.known || !h.player || (burst.owners[0]!=id && burst.owners[1]!=id)) return true;
                    h = Hostile{h.handle};
                    return false;
                });
            }
            thisScan.clear();
            list->ForEachHighActor([&](RE::Actor* actor) {
                if (actor && actor != pc && actor->IsInCombat() && actor->Is3DLoaded() &&
                    !actor->IsDead() && actor->IsHostileToActor(pc)) {
                    const auto handle = actor->GetHandle();
                    const auto index = thisScan.size();
                    auto& entry = thisScan.emplace_back(Hostile{handle});
                    if (index < lastHostiles.size() && lastHostiles[index].handle == handle && (cfg.confirmHostility || cfg.memory)) {
                        entry = lastHostiles[index];
                    } else if (cfg.confirmHostility || cfg.memory) {
                        const auto prev = std::find_if(lastHostiles.begin(),lastHostiles.end(),
                            [&](const Hostile& h) { return h.handle == handle; });
                        if (prev != lastHostiles.end()) entry = *prev;
                        else if (cfg.confirmHostility) return RE::BSContainer::ForEachResult::kContinue;
                    }
                    if (cfg.evidence) {
                        auto target = actor->GetActorRuntimeData().currentCombatTarget.get();
                        if (target && target->Is3DLoaded() && !target->IsDead()) {
                            double statsUs = -1;
                            Evidence::Observe(actor,target.get(),cfg.diagnostics ? &statsUs : nullptr);
                            if (statsUs >= 0) sample.evidence.Add(statsUs);
                        }
                    }
                    if (hud && cfg.follow && cfg.boss) {
                        if (cfg.diagnostics) ++sample.bars;
                        if (!hud->HasInfoBar(handle,true)) {
                            if (cfg.diagnostics) ++sample.bars;
                            if (hud->HasInfoBar(handle,false)) {
                                bosses.push_back(handle);
                                bossIndices.push_back(index);
                            } else if (cfg.memory) {
                                // Consume hidden switches immediately; a returning bar must not replay them.
                                auto target = actor->GetActorRuntimeData().currentCombatTarget.get();
                                if (!target || target->IsDead() || !target->Is3DLoaded()) {
                                    invalidate(entry,!target ? "hidden-null" : target->IsDead() ? "hidden-dead" : "hidden-unloaded");
                                } else {
                                    const bool mine = target.get() == pc;
                                    if (!entry.known || entry.player != mine) {
                                        if (mine && (entry.known || entry.RecentOther(now))) {
                                            ++sample.hiddenGains;
                                            trace(entry,"hidden-gain");
                                        }
                                        entry.lostAt = 0;
                                    }
                                    entry.known = true;
                                    entry.player = mine;
                                    entry.lastOther = mine ? 0 : now;
                                }
                            }
                            return RE::BSContainer::ForEachResult::kContinue;
                        }
                    }
                    candidates.push_back(index);
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            lastHostiles.swap(thisScan);
            if (!bosses.empty()) QueryRows(bosses,cacheGeneration);
            discoverAt = now + 50;
        }
        if (cfg.diagnostics) sample.visits = candidates.size();
        auto observeTarget = [&](Hostile& entry, bool boss) {
            const auto handle = entry.handle;
            auto actor = handle.get();
            if (!actor || !actor->Is3DLoaded() || actor->IsDead() || !actor->IsInCombat()) {
                entry = Hostile{handle};
                return;
            }
            auto target = actor->GetActorRuntimeData().currentCombatTarget.get();
            if (!target || target->IsDead() || !target->Is3DLoaded()) {
                invalidate(entry,!target ? "null" : target->IsDead() ? "dead" : "unloaded");
                return;
            }
            const bool mine = target.get() == pc;
            const bool recovered = !entry.known && mine && entry.RecentOther(now);
            if (!entry.known && entry.lastOther && mine) trace(entry,recovered ? "recovered" : "expired");
            const bool changed = cfg.memory && (recovered || (entry.known && entry.player != mine));
            if (cfg.diagnostics && changed) {
                if (!recovered) trace(entry,mine ? "gain" : "loss");
                if (recovered) ++sample.recovered;
                if (mine) ++sample.gains;
                else ++sample.losses;
                if (cfg.pulse && !cfg.observeOnly) {
                    if (mine) ++sample.gainEligible;
                    else if (!cfg.onlyPlayer) ++sample.pulseEligible;
                }
            }
            const auto level = cfg.memory ? entry.Update(mine,now) : 0u;
            const auto age = level ? static_cast<unsigned>(now-entry.lostAt) : 0u;
            if (!mine && cfg.onlyPlayer) return;
            if (boss) {
                if (out.count == out.marks.size()) return;
                Mark mark{bossLayout.x,bossLayout.y,0,mine,true,bossLayout.width*bossLayout.scale/2560.f,level,age,handle.native_handle(),changed};
                if (!ResolveRow(handle,cacheGeneration,bosses.size()==1,mark)) return;
                const auto pos = Place(mark,cfg,screen);
                if (OnScreen(pos.x,pos.y,screen.width,screen.height)) out.marks[out.count++] = mark;
                return;
            }
            auto head = actor->GetLookingAtLocation();
            head.z += 30;
            const float squared = (head-camera->world.translate).SqrLength();
            if (!(squared < 3000.f * 3000.f)) return;
            float x{}, y{}, z{};
            if (!camera->WorldPtToScreenPt3(head,x,y,z,1e-5f) || !OnScreen(x,1-y,1,1)) return;
            const Mark mark{x,1-y,std::sqrt(squared),mine,false,0,level,age,handle.native_handle(),changed};
            const auto pos = Place(mark,cfg,screen);
            if (!OnScreen(pos.x,pos.y,screen.width,screen.height)) return;

            // Never pay for visibility if this candidate cannot win a slot.
            auto slot = out.marks.begin() + out.count;
            if (slot == out.marks.end()) {
                auto better = [](const Mark& a, const Mark& b) {
                    if (a.fixed != b.fixed) return a.fixed;
                    return a.player != b.player ? a.player : a.distance < b.distance;
                };
                slot = std::max_element(out.marks.begin(),out.marks.end(),better);
                if (!better(mark,*slot)) return;
            }
            bool unused{};
            if (hud && cfg.follow) {
                if (!cfg.boss) {
                    if (cfg.diagnostics) ++sample.bars;
                    if (!hud->HasInfoBar(handle,true)) return;
                }
            } else {
                if (cfg.diagnostics) ++sample.los;
                if (!pc->HasLineOfSight(actor.get(),unused)) return;
            }

            *slot = mark;
            if (out.count < out.marks.size()) ++out.count;
        };
        if (hud && cfg.follow && cfg.boss) for (auto index : bossIndices) {
            if (cfg.diagnostics) ++sample.visits;
            observeTarget(lastHostiles[index],true);
        }
        for (auto index : candidates) observeTarget(lastHostiles[index],false);
        if (cfg.diagnostics && sample.gainEligible) {
            const auto drawn = std::count_if(out.marks.begin(),out.marks.begin()+out.count,
                [](const Mark& m) { return m.changed && m.player; });
            sample.offscreen += static_cast<unsigned>(sample.gainEligible-drawn);
        }
        burst.ApplyTo(out,cfg,screen,now,sample);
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
            if (settings.diagnostics) {
                frame.start = Clock::now();
                if (lastCallback != Clock::time_point{}) {
                    const auto us = std::chrono::duration<double,std::micro>(frame.start-lastCallback).count();
                    const unsigned mode = !inCombat ? 0 : settings.observeOnly ? 3 :
                        settings.swf && skinReady && !skinFailed && !skinFrameFailed ? 1 : 2;
                    metrics.cadence[mode].Add(us,sawGain,sawLog,sawLoad);
                }
                lastCallback = frame.start;
                workPeakUs = queuePeakUs = 0;
                sawGain = sawLog = sawLoad = false;
            }
            if (!settings.enabled || loading || (now < nextPoll && !settings.combatDemo)) return frame;
            if (now-stamp < 150) {
                frame.view = published;
                // Only the provider's Native pass waits; the SWF still needs the published marks.
                if (settings.swf && now < skinWarmUntil && !skinReady && !skinFailed && !skinFrameFailed)
                    frame.view.count = 0;
            }
            if (now < nextPoll || pending) return frame;
            pending = true;
            ticket = generation;
        }
        SKSE::GetTaskInterface()->AddTask([ticket,screen,queued=frame.start] {
            Settings cfg;
            {
                std::scoped_lock guard(lock);
                if (ticket != generation) return;
                cfg = settings;
            }
            const auto start = cfg.diagnostics ? Clock::now() : Clock::time_point{};
            if (cacheGeneration != ticket) {
                menus.dirty = true;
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
                const auto observerUs = metrics.observer.Record(start);
                inCombat = discoverAt != 0;
                if (inCombat && queued != Clock::time_point{}) {
                    const double wait = std::chrono::duration<double,std::micro>(start-queued).count();
                    metrics.queue.Add(wait);
                    queuePeakUs = std::max(queuePeakUs,wait);
                }
                if (sample.gains || sample.hiddenGains) {
                    sawGain = true;
                    metrics.gainWork.Add(observerUs);
                }
                metrics.evidence.count += sample.evidence.count;
                metrics.evidence.total += sample.evidence.total;
                metrics.evidence.peak = std::max(metrics.evidence.peak,sample.evidence.peak);
                metrics.scans += sample.scans;
                metrics.visits += sample.visits;
                metrics.peakCandidates = std::max<size_t>(metrics.peakCandidates,sample.visits);
                metrics.bars += sample.bars;
                metrics.los += sample.los;
                metrics.losses += sample.losses;
                metrics.pulseEligible += sample.pulseEligible;
                metrics.gains += sample.gains;
                metrics.gainEligible += sample.gainEligible;
                metrics.beats += sample.beats;
                metrics.exhales += sample.exhales;
                metrics.tiny += sample.tiny;
                metrics.overlap += sample.overlap;
                metrics.hiddenGains += sample.hiddenGains;
                metrics.invalidated += sample.invalidated;
                metrics.offscreen += sample.offscreen;
                metrics.recovered += sample.recovered;
                metrics.cooldown += sample.cooldown;
                metrics.full += sample.full;
                metrics.resumed += sample.resumed;
                metrics.interrupted += sample.interrupted;
            }
            if ((cfg.diagnostics || cfg.evidence) && stamp >= reportAt) {
                reportAt = stamp + 15000;
                const auto report = metrics;
                metrics = {};
                guard.unlock();
                const auto began = Clock::now();
                if (cfg.diagnostics) Report(report,cfg);
                const auto logged = Clock::now();
                if (cfg.evidence) Evidence::Flush();
                const auto flushed = Clock::now();
                if (cfg.diagnostics) {
                    guard.lock();
                    if (ticket != generation) return;
                    metrics.logging.Record(began,logged);
                    if (cfg.evidence) metrics.flush.Record(logged,flushed);
                    sawLog = true;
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
        Settings cfg{ini.GetBoolValue("General","bEnabled",true),ini.GetBoolValue("HUD","bFollowTrueHUD",true),
            ini.GetBoolValue("HUD","bAvoidProvenanceOverlap",true),ini.GetBoolValue("HUD","bPlayerTargetsOnly",false),
            number("fScale",1,.5f,2),number("fOpacity",.9f,.1f,1),number("fOffsetX",0,-200,200),number("fOffsetY",0,-200,200),
            ini.GetBoolValue("Diagnostics","bCollectTimings",false)};
        ReadAppearance(ini,cfg);
        SKSE::log::info("Your Time to Tank 0.2.4 RC10-test: target memory={}, pulse={}, timings={}, evidence={}",cfg.memory,cfg.pulse,cfg.diagnostics,cfg.evidence);
        LoadLanguage();
        cfg.bossX = number("fBossOffsetX",0,-1920,1920);
        cfg.bossY = number("fBossOffsetY",0,-1080,1080);
        precisionConnected = Evidence::Start();
        RegisterSkin();
        if (auto* ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(&menus);
        Apply(cfg);
        if (GetModuleHandleW(L"TrueHUD.dll"))
            hud = static_cast<TRUEHUD_API::IVTrueHUD3*>(TRUEHUD_API::RequestPluginAPI(TRUEHUD_API::InterfaceVersion::V3));
        trueHUD = hud != nullptr;
        if (trueHUD) {
            for (auto file : {L"Data/MCM/Config/TrueHUD/settings.ini", L"Data/MCM/Settings/TrueHUD.ini"}) {
                CSimpleIniA layout(true);
                if (layout.LoadFile(file) < 0) continue;
                auto read = [&](const char* key, float& val, float low, float high) {
                    const auto v = layout.GetDoubleValue("BossBars",key,val);
                    if (v >= low && v <= high) val = static_cast<float>(v);
                };
                read("fBossBarAnchorX",bossLayout.x,0,1);
                read("fBossBarAnchorY",bossLayout.y,0,1);
                read("fBossBarWidth",bossLayout.width,1,4096);
                read("fBossBarScale",bossLayout.scale,.01f,10);
            }
            SKSE::log::info("Boss layout: anchor {},{} width {} scale {}",bossLayout.x,bossLayout.y,bossLayout.width,bossLayout.scale);
        }
        provenance = GetModuleHandleW(L"Provenance.dll") != nullptr;
        smartTargeting = GetModuleHandleW(L"SmartNPCTargetSelector.dll") || GetModuleHandleW(L"SmartTargetingNPC.dll");
        const auto provider = ini.GetValue("Interface","sUIProvider","Auto");
        const bool flick = _stricmp(provider,"FLICK")==0;
        const char* active = flick ? (StartFlick()?"FLICK":StartSMF()?"SMF":"None") :
                                     (StartSMF()?"SMF":StartFlick()?"FLICK":"None");
        SKSE::log::info("Observer only. Requested {}, active {}. TrueHUD v3: {}, Provenance: {}, SmartTargetingNPC: {}",
            provider, active,trueHUD,provenance,smartTargeting);
        if (ReadSettings().diagnostics) SKSE::log::info("Collect timings enabled; automatic summaries every 15 s while observing.");
        SKSE::log::info("Hostility required: {} consecutive scan(s).",cfg.confirmHostility ? 2 : 1);
        if (cfg.evidence) SKSE::log::info("Passive evidence enabled; 15 s batches. Live targeting only, no pressure prediction.");
    }

    void Listen(SKSE::MessagingInterface::Message* msg)
    {
        using M = SKSE::MessagingInterface;
        if (!msg) return;
        if (msg->type == M::kDataLoaded) Start();
        if (msg->type == M::kPreLoadGame || msg->type == M::kPostLoadGame || msg->type == M::kNewGame) {
            std::scoped_lock guard(lock);
            loading = msg->type == M::kPreLoadGame;
            metrics = {};
            reportAt = GetTickCount64() + 15000;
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