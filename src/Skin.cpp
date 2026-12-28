#include "PCH.h"
#include "Overlay.h"

namespace A99RO {
    RenderFrame SkinFrame();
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
        std::array<RE::GFxValue,24> clips;
        std::array<unsigned,12> tints{};
        std::array<bool,24> visible{};

        bool Load()
        {
            auto* manager = RE::BSScaleformManager::GetSingleton();
            RE::GFxValue root;
            if (!manager || !manager->LoadMovie(this,uiMovie,"A99RO/A99RO") || !uiMovie ||
                !uiMovie->GetVariable(&root,"_root") || !root.IsDisplayObject()) return false;
            RE::GFxValue::DisplayInfo hidden;
            hidden.SetVisible(false);
            for (int i=0; i<24; ++i) {
                auto& clip = clips[i];
                if (!root.AttachMovie(&clip,i%2 ? "aggroPlayer" : "aggroOther",
                    ("mark"+std::to_string(i)).c_str(),100+i) || !clip.IsDisplayObject() ||
                    !clip.SetDisplayInfo(hidden)) return false;
            }
            return true;
        }

    public:
        Skin()
        {
            depthPriority = RE::UI_DEPTH_PRIORITY::kHUD;
            // Transient combat overlay, not an always-open HUD or a cursor owner.
            menuFlags.set(Flag::kRequiresUpdate,Flag::kAllowSaving);
            if (Load()) {
                SKSE::log::info("SWF loaded: A99RO/A99RO.swf; combat overlay awaiting updates");
            } else {
                if (uiMovie) uiMovie->SetVisible(false);
                skinFailed = true;
                SKSE::log::warn("Missing or incompatible A99RO/A99RO.swf; using Native");
            }
        }
        ~Skin() override { skinReady = false; skinPulse = 0; }

        void AdvanceMovie(float dt, std::uint32_t time) override
        {
            if (skinFailed || !uiMovie) return;
            skinPulse = GetTickCount64();
            const auto frame = SkinFrame();
            const bool trace = frame.cfg.diagnostics && frame.cfg.swf;
            auto* ui = RE::UI::GetSingleton();
            const bool show = skinReady && frame.view.count && !frame.cfg.observeOnly && !McpOpen() && ui &&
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
            IMenu::AdvanceMovie(dt,time);
            const auto rect = uiMovie->GetVisibleFrameRect();
            if (rect.IsEmpty()) {
                if (trace) ++skinCounts.badRect;
                uiMovie->SetVisible(false);
                skinFrameFailed = true;
                return;
            }
            const float unit = rect.Height()/1080.f;
            std::array<bool,24> used{};
            size_t slot=0;
            unsigned failed=0;
            DrawMarks(frame.cfg,frame.view,{rect.Width()/unit,1080},[&](const Mark& m,float x,float y,float r,float alpha) {
                const auto index = 2*slot++ + m.player;
                const auto level = MemoryLevel(frame.cfg,m);
                const auto key = level ? 0x1000000u | MemoryColor(frame.cfg,level,true) : 0u;
                if (!m.player && !Tint<RE::GFxValue,RE::GRenderer::Cxform>(clips[index],tints[index/2],key)) {
                    skinFailed = true;
                    ++failed;
                    return;
                }
                RE::GFxValue::DisplayInfo info;
                info.SetVisible(true);
                info.SetPosition(rect.left+x*unit,rect.top+y*unit);
                info.SetScale(10*r*unit,10*r*unit);
                info.SetAlpha(100*alpha);
                used[index] = clips[index].SetDisplayInfo(info);
                if (!used[index]) ++failed;
                else if (trace) RecordMark(true,frame.cfg,m,r);
            });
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
            for (size_t i=0; i<clips.size(); ++i)
                if (visible[i] && !used[i] && !clips[i].SetDisplayInfo(hidden)) {
                    used[i] = true; // Retry the hide on the next visible frame.
                    if (trace) ++skinCounts.hideFailed;
                }
            visible = used;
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
            skinReady = false;
            skinPulse = 0;
            skinFrameFailed = false;
            // A queued show may still be invisible to IsMenuOpen. Order the hide after it.
            if (!closing) {
                auto* queue = RE::UIMessageQueue::GetSingleton();
                if (!queue) return;
                queue->AddMessage(menuName,RE::UI_MESSAGE_TYPE::kHide,nullptr);
                if (trace) SKSE::log::info("SWF lifecycle: release combat overlay");
                closing = true;
            }
            active = false;
            return;
        }
        if (!active || session != epoch) {
            active = true;
            session = epoch;
            nextCheck = retryAt = stalledAt = 0;
            shows = hides = 0;
        }
        const auto now = GetTickCount64();
        if (now < nextCheck) return;
        nextCheck = now + 250;
        auto* ui = RE::UI::GetSingleton();
        if (!ui) return;
        const bool open = ui->IsMenuOpen(menuName);
        if (closing && open) return;
        const auto pulse = skinPulse.load();
        const bool live = open && pulse && (pulse >= now || now-pulse < 750);
        const bool changed = skinReady.exchange(live) != live;
        if (changed && trace) SKSE::log::info("SWF lifecycle: open={} updating={} Native fallback={}",open,live,!live);
        if (live) { stalledAt = 0; return; }
        if (!open) { stalledAt = 0; closing = false; skinPulse = 0; }
        if (shows >= 3 || now < retryAt) return;
        if (open) {
            if (hides >= 2) return;
            if (!stalledAt) stalledAt = now;
            if (now-stalledAt < 1500) return;
        }
        if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
            closing = open;
            if (open) ++hides;
            else ++shows;
            retryAt = now + (open ? 250 : 2000);
            if (trace) SKSE::log::info("SWF lifecycle: {} shows={}/3",open ? "hide stalled menu" : "show closed menu",shows);
            queue->AddMessage(menuName,open ? RE::UI_MESSAGE_TYPE::kHide : RE::UI_MESSAGE_TYPE::kShow,nullptr);
        }
    }
}