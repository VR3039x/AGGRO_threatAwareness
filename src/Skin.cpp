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
        SKSE::GetTaskInterface()->AddUITask([handles,epoch] {
            std::vector<Row> found;
            auto* ui = RE::UI::GetSingleton();
            auto movie = ui ? ui->GetMovieView("TrueHUD") : nullptr;
            RE::GFxValue map, parent;
            // shortcut: TrueHUD's AS2 dictionary is private; replace when V3 gains a row API.
            const bool known = movie && movie->GetVariable(&map,"_root.TrueHUD.bossBarWidgets") && map.IsObject();
            RE::GFxValue::DisplayInfo container;
            if (known && movie->GetVariable(&parent,"_root.TrueHUD.trueHUDMainVisibilityContainer") &&
                parent.IsDisplayObject() && parent.GetDisplayInfo(&container) && container.GetVisible()) {
                const auto rect = movie->GetVisibleFrameRect();
                for (auto h : handles) {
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
            std::scoped_lock guard(rowLock);
            if (!rowTime || mapped!=known || rows.size()!=found.size())
                SKSE::log::info("TrueHUD boss map: {}, matched rows: {}",known,found.size());
            rows.swap(found);
            mapped = known;
            rowEpoch = epoch;
            rowTime = GetTickCount64();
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
    static std::atomic_bool requested{};
    class Skin final : public RE::IMenu {
        std::array<RE::GFxValue,24> clips;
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
            menuFlags.set(Flag::kAlwaysOpen,Flag::kRequiresUpdate,Flag::kAllowSaving,Flag::kAdvancesUnderPauseMenu);
            if (Load()) {
                skinReady = true;
                SKSE::log::info("SWF ready: A99RO/A99RO.swf");
            } else {
                if (uiMovie) uiMovie->SetVisible(false);
                skinFailed = true;
                SKSE::log::warn("Missing or incompatible A99RO/A99RO.swf; using Native");
            }
        }
        ~Skin() override { skinReady = false; requested = false; }

        void AdvanceMovie(float dt, std::uint32_t time) override
        {
            if (!skinReady || !uiMovie) return;
            const auto frame = SkinFrame();
            auto* ui = RE::UI::GetSingleton();
            const bool show = frame.view.count && !frame.cfg.observeOnly && !McpOpen() && ui &&
                ui->IsShowingMenus() && !ui->GameIsPaused() && ui->IsMenuOpen(RE::HUDMenu::MENU_NAME) &&
                !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
            uiMovie->SetVisible(show);
            if (!show) return;
            IMenu::AdvanceMovie(dt,time);
            const auto rect = uiMovie->GetVisibleFrameRect();
            if (rect.IsEmpty()) { uiMovie->SetVisible(false); return; }
            const float unit = rect.Height()/1080.f;
            std::array<bool,24> used{};
            size_t slot=0;
            DrawMarks(frame.cfg,frame.view,{rect.Width()/unit,1080},[&](const Mark& m,float x,float y,float r,float alpha) {
                const auto index = 2*slot++ + m.player;
                used[index] = true;
                RE::GFxValue::DisplayInfo info;
                info.SetVisible(true);
                info.SetPosition(rect.left+x*unit,rect.top+y*unit);
                info.SetScale(10*r*unit,10*r*unit);
                info.SetAlpha(100*alpha);
                clips[index].SetDisplayInfo(info);
            });
            RE::GFxValue::DisplayInfo hidden;
            hidden.SetVisible(false);
            for (size_t i=0; i<clips.size(); ++i)
                if (visible[i] && !used[i]) clips[i].SetDisplayInfo(hidden);
            visible = used;
        }
    };

    void RegisterSkin()
    {
        if (auto* ui=RE::UI::GetSingleton()) ui->Register(menuName,[]()->RE::IMenu* {return new Skin;});
        else skinFailed = true;
    }
    void RequestSkin()
    {
        if (skinFailed || requested.exchange(true)) return;
        if (auto* queue=RE::UIMessageQueue::GetSingleton()) queue->AddMessage(menuName,RE::UI_MESSAGE_TYPE::kShow,nullptr);
        else requested = false;
    }
}