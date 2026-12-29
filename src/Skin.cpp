#include "PCH.h"
#include "Overlay.h"

namespace A99RO {
    RenderFrame SkinFrame();
    void RecordSkinLoad(Clock::time_point start, Clock::time_point ready);
    struct Row { RE::ActorHandle handle; float x, y, halfWidth; };
    static std::mutex rowLock;
    static std::vector<Row> rows;
    static uint64_t rowEpoch{}, rowTime{};
    static bool mapped{};
    static std::atomic_bool pendingRows{};

    void QueryRows(const std::vector<RE::ActorHandle>& handles, uint64_t epoch)
    {
        if (pendingRows.exchange(true)) return;
        // Only one task owns these buffers; the caller reuses its handles before UI dispatch.
        static std::vector<RE::ActorHandle> snapshot;
        snapshot = handles;
        SKSE::GetTaskInterface()->AddUITask([epoch] {
            static std::vector<Row> found;
            found.clear();
            auto* ui = RE::UI::GetSingleton();
            auto movie = ui ? ui->GetMovieView("TrueHUD") : nullptr;
            RE::GFxValue map, parent;
            // shortcut: TrueHUD's AS2 dictionary is private; replace when V3 gains a row API.
            const bool known = movie && movie->GetVariable(&map,"_root.TrueHUD.bossBarWidgets") && map.IsObject();
            RE::GFxValue::DisplayInfo container;
            if (known && movie->GetVariable(&parent,"_root.TrueHUD.trueHUDMainVisibilityContainer") &&
                parent.IsDisplayObject() && parent.GetDisplayInfo(&container) && container.GetVisible()) {
                const auto rect = movie->GetVisibleFrameRect();
                for (auto h : snapshot) {
                    RE::GFxValue clip;
                    RE::GFxValue::DisplayInfo info;
                    if (rect.IsEmpty() || !map.GetMember(std::to_string(h.native_handle()).c_str(),&clip) ||
                        !clip.IsDisplayObject() || !clip.GetDisplayInfo(&info) || !info.GetVisible() || info.GetAlpha()<=0) continue;
                    const float x = (float(info.GetX()) - rect.left)/rect.Width();
                    const float y = (float(info.GetY()) - rect.top)/rect.Height();
                    const float edge = bossLayout.width * float(info.GetXScale()) / (200 * rect.Width());
                    if (OnScreen(x,y,1,1) && edge>0 && std::isfinite(edge)) found.push_back({h,x,y,edge});
                }
            }
            const auto count = found.size();
            std::unique_lock guard(rowLock);
            const bool changed = !rowTime || mapped!=known || rows.size()!=count;
            rows.swap(found);
            mapped = known;
            rowEpoch = epoch;
            rowTime = GetTickCount64();
            guard.unlock();
            if (changed) SKSE::log::info("TrueHUD boss map: {}, matched rows: {}",known,count);
            pendingRows = false;
        });
    }

    bool ResolveRow(RE::ActorHandle handle, uint64_t epoch, bool single, Mark& mark)
    {
        std::scoped_lock guard(rowLock);
        if (rowEpoch!=epoch || GetTickCount64()-rowTime>150) return false;
        if (!mapped) return single;
        for (const auto& row : rows) if (row.handle == handle) {
            mark.x = row.x;
            mark.y = row.y;
            mark.halfWidth = row.halfWidth;
            return true;
        }
        return false;
    }

    static constexpr auto menuName = "A99ROSkin";
    bool CursorBusy(RE::UI* ui)
    {
        return !ui || ui->IsMenuOpen("Cursor Menu") || ui->IsMenuOpen("Console") ||
            ui->IsMenuOpen("ContainerMenu") || ui->IsMenuOpen("InventoryMenu") || ui->IsMenuOpen("TweenMenu");
    }

    // Scale the silver facets without flattening the dark outline. DisplayInfo sets alpha next.
    template<class Clip, class Transform>
    bool Tint(Clip& clip, unsigned& cached, unsigned key)
    {
        if (cached == key) return true;
        Transform cx;
        cx.SetIdentity();
        if (key) {
            cx.matrix[0][0] = ((key >> 16) & 255) / 200.f;
            cx.matrix[1][0] = ((key >> 8) & 255) / 200.f;
            cx.matrix[2][0] = (key & 255) / 196.f;
        }
        if (!clip.SetCxform(cx)) return false;
        cached = key;
        return true;
    }
    class Skin final : public RE::IMenu {
        // Legacy pairs, up to 12 memory symbols, and two shared heartbeat rings.
        std::array<RE::GFxValue,38> clips;
        std::array<unsigned,36> tints{};
        std::array<bool,38> visible{}, bound{};
        bool memoryArt{}, pulseArt{};
        struct Probe { unsigned actor{}; uint64_t start{}; unsigned checked{}; } probes[2]{};

        // Read back once per peak, keyed by actor rather than a recycled clip index.
        void Verify(const Mark& m, size_t index, float scale, float rim, uint64_t now)
        {
            if (rim > 0) ++beatCounts.cores;
            if (!m.actor) return;
            auto& p = probes[0].actor == m.actor ? probes[0] : probes[1].actor == m.actor ? probes[1] :
                probes[0].start <= probes[1].start ? probes[0] : probes[1];
            if (m.beatStart && (p.actor != m.actor || p.start != m.beatStart)) p = {m.actor,m.beatStart};
            if (p.actor != m.actor || now-p.start > 1150) return;
            const auto age = now-p.start;
            const unsigned bit = age >= heartbeatMs && !m.beatStart && (p.checked & 3) ? 4u :
                age < 400 && rim >= .95f ? 1u : age >= 475 && rim >= .63f ? 2u : 0u;
            if (!bit || (p.checked & bit)) return;
            p.checked |= bit;
            RE::GFxValue::DisplayInfo actual;
            if (!clips[index].GetDisplayInfo(&actual) || !actual.GetVisible() ||
                !(std::abs(actual.GetXScale()-scale)<.5 && std::abs(actual.GetYScale()-scale)<.5)) ++beatCounts.mismatch;
            else if (bit == 1) ++beatCounts.first;
            else if (bit == 2) ++beatCounts.second;
            else ++beatCounts.finished;
        }

        bool Bind(RE::GFxValue& root, int i, const char* symbol)
        {
            RE::GFxValue::DisplayInfo hidden;
            hidden.SetVisible(false);
            // Put rings below all cores, including other actors' marks.
            const int depth = i >= 36 ? 90+i-36 : 100+i;
            return bound[i] = root.AttachMovie(&clips[i],symbol,("mark"+std::to_string(i)).c_str(),depth) &&
                clips[i].IsDisplayObject() && clips[i].SetDisplayInfo(hidden);
        }
        bool Optional(size_t i, const char* symbol)
        {
            if (bound[i]) return true;
            RE::GFxValue root;
            return uiMovie->GetVariable(&root,"_root") && root.IsDisplayObject() && Bind(root,static_cast<int>(i),symbol);
        }
        size_t attached{};
        bool EnsurePairs(size_t pairs)
        {
            if (pairs > 12) return false;
            if (attached >= pairs*2) return true;
            RE::GFxValue root;
            if (!uiMovie->GetVariable(&root,"_root") || !root.IsDisplayObject()) return false;
            for (; attached < pairs*2; ++attached) {
                const int i = static_cast<int>(attached);
                if (!Bind(root,i,i%2 ? "aggroPlayer" : "aggroOther")) return false;
            }
            return true;
        }

    public:
        Skin()
        {
            // Inventory and container can be depth 1. Stay below them and out of cursor selection.
            depthPriority = RE::UI_DEPTH_PRIORITY::k3DUnderHUD;
            menuFlags.set(Flag::kRequiresUpdate,Flag::kAllowSaving,Flag::kAssignCursorToRenderer);
            const auto began = Clock::now();
            auto* manager = RE::BSScaleformManager::GetSingleton();
            const bool movie = manager && manager->LoadMovie(this,uiMovie,"A99RO/A99RO") && uiMovie;
            const auto ready = Clock::now();
            // Validate both symbols immediately; reuse additional pairs until combat ends.
            const bool loaded = movie && EnsurePairs(1);
            if (loaded) if (auto* def = uiMovie->GetMovieDef()) {
                memoryArt = def->GetResource("aggroMemory") != nullptr;
                pulseArt = def->GetResource("aggroPulse") != nullptr;
            }
            RecordSkinLoad(began,ready);
            if (loaded) {
                SKSE::log::info("SWF art: memory={} pulse={}",memoryArt,pulseArt);
                SKSE::log::info("SWF loaded: A99RO/A99RO.swf; combat overlay awaiting updates");
            } else {
                if (uiMovie) uiMovie->SetVisible(false);
                skinFailed = true;
                SKSE::log::warn("Missing or incompatible A99RO/A99RO.swf; using Native");
            }
        }
        ~Skin() override { skinReady = false; skinPulse = 0; }

        RE::UI_MESSAGE_RESULTS ProcessMessage(RE::UIMessage& message) override
        {
            // Hidden movies still receive input; never feed it to a display-only skin.
            if (message.type == RE::UI_MESSAGE_TYPE::kScaleformEvent || message.type == RE::UI_MESSAGE_TYPE::kUserEvent)
                return RE::UI_MESSAGE_RESULTS::kPassOn;
            return IMenu::ProcessMessage(message);
        }

        void AdvanceMovie(float dt, std::uint32_t time) override
        {
            if (skinFailed || !uiMovie) return;
            const auto now = GetTickCount64();
            skinPulse = now;
            const auto frame = SkinFrame();
            const bool trace = frame.cfg.diagnostics && frame.cfg.swf;
            auto* ui = RE::UI::GetSingleton();
            const bool show = skinReady && frame.view.count && !frame.cfg.observeOnly && !McpOpen() && !CursorBusy(ui) &&
                ui->IsShowingMenus() && !ui->GameIsPaused() && ui->IsMenuOpen(RE::HUDMenu::MENU_NAME) &&
                !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
            uiMovie->SetVisible(show);
            if (!show) {
                if (trace && frame.view.count) {
                    if (frame.cfg.observeOnly) ++skinCounts.suppressed;
                    else ++skinCounts.blocked;
                }
                return;
            }
            const auto start = trace ? Clock::now() : Clock::time_point{};
            IMenu::AdvanceMovie(dt,time);
            if (!EnsurePairs(frame.view.count)) {
                uiMovie->SetVisible(false);
                skinFailed = true;
                skinReady = false;
                SKSE::log::warn("SWF marker allocation failed; using Native");
                return;
            }
            const auto rect = uiMovie->GetVisibleFrameRect();
            if (rect.IsEmpty()) {
                if (trace) ++skinCounts.badRect;
                uiMovie->SetVisible(false);
                skinFrameFailed = true;
                return;
            }
            const float unit = rect.Height()/1080.f;
            decltype(visible) used{};
            size_t slot=0, memorySlot=24, pulseSlot=36;
            unsigned failed=0;
            DrawMarks(frame.cfg,frame.view,{rect.Width()/unit,1080},[&](const Mark& m,float x,float y,float r,float alpha,float rim,bool expand) {
                auto index = 2*slot++ + m.player;
                const auto level = MemoryLevel(frame.cfg,m);
                if (level && memoryArt) {
                    if (Optional(memorySlot,"aggroMemory")) index = memorySlot++;
                    else memoryArt = false; // Keep the tinted legacy mark.
                }
                auto key = level ? 0x1000000u | MemoryColor(frame.cfg,level,true) : 0u;
                // Two cached highlight steps, not a color transform on every frame.
                if (expand && frame.cfg.palette != 2 && m.lossAgeMs < 550)
                    key = 0x1000000u | (m.lossAgeMs < 360 ? 0xfff08cu : 0xffab38u);
                if (!m.player && !Tint<RE::GFxValue,RE::GRenderer::Cxform>(clips[index],tints[index],key)) {
                    skinFailed = true;
                    ++failed;
                    return;
                }
                RE::GFxValue::DisplayInfo info;
                info.SetVisible(true);
                info.SetPosition(rect.left+x*unit,rect.top+y*unit);
                // Both silhouettes move; the contour stays within the reserved 2x footprint.
                const float coreScale = 10*r*unit*(1.f + (r < 6.f && !pulseArt ? .25f : .45f)*rim);
                info.SetScale(coreScale,coreScale);
                info.SetAlpha(100*alpha);
                used[index] = clips[index].SetDisplayInfo(info);
                if (!used[index]) { ++failed; return; }
                if (trace) {
                    RecordMark(true,frame.cfg,m);
                    if (m.player && frame.cfg.pulse) Verify(m,index,coreScale,rim,now);
                    if (expand) ++reliefDraws[1];
                }
                if (rim <= 0 || !m.player || m.coreOnly) return;
                if (pulseArt && pulseSlot < clips.size() && !Optional(pulseSlot,"aggroPulse")) pulseArt = false;
                const bool ring = pulseArt && pulseSlot < clips.size();
                if (!ring && r < 6.f) return;
                // The paired hollow symbol sits behind this core. Its failure is decorative only.
                const auto outer = ring ? pulseSlot++ : index-1;
                // Let the outline linger independently of the contracting center.
                const float glow = rim*(2.f-rim);
                const float outerScale = 10*r*unit*MovingRim(glow);
                info.SetScale(outerScale,outerScale);
                info.SetAlpha(100*(ring ? std::min(frame.cfg.opacity,2*alpha) : alpha)*glow);
                used[outer] = (ring || Tint<RE::GFxValue,RE::GRenderer::Cxform>(clips[outer],tints[outer],0x1000000u | (frame.cfg.palette == 2 ? Palette(frame.cfg)[2] : 0xff7560u))) &&
                    clips[outer].SetDisplayInfo(info);
                if (trace) {
                    if (used[outer]) ++rimDraws[1];
                    else ++rimFailures;
                }
            },true);
            if (skinFailed) {
                uiMovie->SetVisible(false);
                skinReady = false;
                SKSE::log::warn("SWF color transform failed; using Native");
            } else if (slot && failed == slot) {
                uiMovie->SetVisible(false);
                skinFrameFailed = true;
            } else if (slot && skinFrameFailed) {
                // A heartbeat alone does not prove that the movie can draw again.
                skinFrameFailed = false;
            }
            if (trace) {
                if (!slot) ++skinCounts.filtered;
                else skinCounts.shown += static_cast<unsigned>(slot)-failed;
                if (failed) skinCounts.showFailed += failed;
            }
            RE::GFxValue::DisplayInfo hidden;
            hidden.SetVisible(false);
            for (size_t i=0; i<visible.size(); ++i)
                if (visible[i] && !used[i] && !clips[i].SetDisplayInfo(hidden)) {
                    // Never present a stale filled center over a hollow release.
                    uiMovie->SetVisible(false);
                    skinFrameFailed = true;
                    used[i] = true; // Retry the hide on the next visible frame.
                    if (trace) ++skinCounts.hideFailed;
                }
            visible = used;
            if (trace) RecordSkinUpdate(start);
        }
    };

    void RegisterSkin()
    {
        if (auto* ui=RE::UI::GetSingleton()) ui->Register(menuName,[]()->RE::IMenu* {return new Skin;});
        else skinFailed = true;
    }
    // Game task only. Never queue a show on top of an open menu.
    void RequestSkin(bool trace, uint64_t epoch, bool wanted)
    {
        static uint64_t session{}, nextCheck{}, retryAt{}, stalledAt{};
        static unsigned shows{}, hides{};
        static bool active{}, closing{};
        if (!wanted || skinFailed) {
            if (!active) return;
            skinWarmUntil = 0;
            skinReady = false;
            skinPulse = 0;
            skinFrameFailed = false;
            // Removing a lower HUD menu can close a newly opened cursor before its owner exits.
            if (!closing && CursorBusy(RE::UI::GetSingleton())) {
                if (!skinDeferred.exchange(true) && trace) SKSE::log::info("SWF lifecycle: suspended for cursor owner");
                return;
            }
            // A queued show may still be invisible to IsMenuOpen. Order the hide after it.
            if (!closing) {
                auto* queue = RE::UIMessageQueue::GetSingleton();
                if (!queue) return;
                queue->AddMessage(menuName,RE::UI_MESSAGE_TYPE::kHide,nullptr);
                if (trace) SKSE::log::info("SWF lifecycle: release combat overlay");
                closing = true;
            }
            active = false;
            skinDeferred = false;
            return;
        }
        if (skinDeferred && skinDeferred.exchange(false)) {
            nextCheck = stalledAt = 0;
            if (trace) SKSE::log::info("SWF lifecycle: resume after cursor owner");
        }
        if (!active || session != epoch) {
            active = true;
            session = epoch;
            nextCheck = retryAt = stalledAt = 0;
            shows = hides = 0;
        }
        const auto now = GetTickCount64();
        // Recheck on the first movie tick rather than waiting for the 250 ms watchdog.
        if (now < nextCheck && !(skinWarmUntil && skinPulse && !skinReady)) return;
        nextCheck = now + 250;
        auto* ui = RE::UI::GetSingleton();
        if (!ui) return;
        const bool open = ui->IsMenuOpen(menuName);
        if (closing && open) return;
        const auto pulse = skinPulse.load();
        const bool live = open && pulse && (pulse >= now || now-pulse < 750);
        const bool changed = skinReady.exchange(live) != live;
        if (changed && trace) SKSE::log::info("SWF lifecycle: open={} updating={} Native fallback={}",open,live,!live);
        if (live) { skinWarmUntil = 0; stalledAt = 0; return; }
        if (!open) { stalledAt = 0; closing = false; skinPulse = 0; }
        if (shows >= 3 || now < retryAt) return;
        if (open) {
            if (hides >= 2) return;
            if (!stalledAt) stalledAt = now;
            if (now-stalledAt < 1500) return;
        }
        if (CursorBusy(ui)) return;
        if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
            closing = open;
            if (open) ++hides;
            else if (++shows == 1) skinWarmUntil = now + 100;
            retryAt = now + (open ? 250 : 2000);
            if (trace) SKSE::log::info("SWF lifecycle: {} shows={}/3",open ? "hide stalled menu" : "show closed menu",shows);
            queue->AddMessage(menuName,open ? RE::UI_MESSAGE_TYPE::kHide : RE::UI_MESSAGE_TYPE::kShow,nullptr);
        }
    }
}