#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>

namespace A99RO {
    inline constexpr char displayName[] = "Your Time to Tank";
    enum class Anchor { Right, Left, Above, Bottom, Custom };
    constexpr const char* anchors[]{"Right","Left","Above","Bottom","Custom"};
    enum class Page { General, Appearance, Floating, Boss, Diagnostics };
    constexpr const char* pages[]{"General","Appearance","Floating bars","Boss bars","Diagnostics"};
    inline std::atomic_bool skinReady{};
    inline std::atomic_bool skinFailed{};
    struct Settings {
        bool enabled = true, follow = true, avoid = true, onlyPlayer = false;
        float scale = 1, opacity = .9f, x = 0, y = 0;
        bool diagnostics = false;
        bool observeOnly = false;
        bool segmented = true;
        int palette = 0;
        std::array<unsigned,3> colors{0xc8c8c4,0xffc15a,0xff5045};
        bool evidence = false;
        bool confirmHostility = true;
        bool boss = true;
        float bossX = 0, bossY = 0;
        Anchor anchor = Anchor::Right;
        bool swf = false;
        bool operator==(const Settings&) const = default;
    };
    Settings ReadSettings();
    void Apply(Settings value);
    bool Save(Settings value);
    bool StartSMF();
    bool McpOpen();
    bool StartFlick();
    extern bool trueHUD, provenance, smartTargeting;

    struct Mark {
        float x, y, distance;
        bool player;
        bool fixed = false;
        float halfWidth = 0;
    };
    struct Snapshot {
        std::array<Mark, 12> marks{};
        size_t count = 0;
    };
    struct Viewport { float width, height; };

    constexpr float Offset(bool beside, bool reserve)
    {
        return beside ? (reserve ? 120.f : 94.f) : 0.f;
    }
    static_assert(Offset(false,true) == 0 && Offset(true,true) > Offset(true,false));

    constexpr bool OnScreen(float x, float y, float width, float height)
    {
        return x >= 0 && y >= 0 && x < width && y < height;
    }
    static_assert(OnScreen(10,10,20,20) && !OnScreen(20,10,20,20) && !OnScreen(5,-1,20,20));

    inline std::atomic_bool activeHUD{true};
    using Clock = std::chrono::steady_clock;
    struct RenderFrame {
        Settings cfg;
        Snapshot view;
        Clock::time_point start{};
    };
    RenderFrame Frame(Viewport screen);
    struct Placement { float x, y, scale; };
    struct BossLayout { float x = .5f, y = .08f, width = 400, scale = 1; };
    inline BossLayout bossLayout; // Loaded before registering the HUD provider.
    inline Placement Place(const Mark& m, const Settings& cfg, Viewport screen)
    {
        if (m.fixed) {
            const float scale = screen.height / 1080.f;
            const float edge = m.halfWidth * screen.width + 32.f * scale;
            float x = screen.width * m.x + cfg.bossX * scale;
            float y = screen.height * m.y + cfg.bossY * scale;
            switch (cfg.anchor) {
            case Anchor::Right: x += edge; break;
            case Anchor::Left: x -= edge + 32 * scale; break; // Leave room for the level badge.
            case Anchor::Above: y -= 60 * scale; break;
            case Anchor::Bottom: y += 36 * scale; break;
            case Anchor::Custom: break;
            }
            return {x,y,scale};
        }
        const float scale = screen.height / 1080 * std::clamp(1.f - (m.distance - 500) / 3000, .5f, 1.f);
        const bool beside = cfg.follow && trueHUD;
        return {screen.width * m.x + (Offset(beside, cfg.avoid && provenance) + cfg.x) * scale,
                screen.height * m.y + (cfg.y - (beside ? 0 : 44)) * scale, scale};
    }
    void RecordRender(Clock::time_point start);
    constexpr auto Palette(const Settings& cfg)
    {
        if (cfg.palette == 2) return cfg.colors;
        auto colors = Settings{}.colors;
        if (cfg.palette == 1) colors[0] = 0x9bd6e3;
        return colors;
    }
    static_assert(Palette(Settings{.palette=1})[0] == 0x9bd6e3 &&
                  Palette(Settings{.palette=2,.colors={1,2,3}})[2] == 3);

    struct Point { float x, y; };
    using Arc = std::array<Point,9>;
    inline const auto arcs = [] {
        std::array<Arc,3> result{};
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j <= 8; ++j) {
                const float angle = (-138 + i*120 + j*12) * .017453293f;
                result[i][j] = {std::cos(angle),std::sin(angle)};
            }
        }
        return result;
    }();

    template<class Circle>
    void Indicator(Circle& circle, const Settings& cfg, int level, float x, float y, float r, float alpha)
    {
        if (level < 1 || level > 3) return;
        const auto rgb = Palette(cfg)[level-1];
        circle(x,y,r,r*.44f,0x101318,alpha);
        if constexpr (requires { circle.arc(x,y,r,arcs[0],rgb,alpha); }) {
            if (cfg.segmented && r >= 6) {
                circle(x,y,r,r*.22f,0xc8c8c4,alpha*.25f);
                for (int i = 0; i < level; ++i) circle.arc(x,y,r,arcs[i],rgb,alpha);
                if (level == 3) circle(x,y,r*.34f,0.f,rgb,alpha);
                return;
            }
        }
        circle(x,y,r,r*.22f,rgb,alpha);
        if (level == 3) circle(x,y,r*.34f,0.f,rgb,alpha);
    }

    template<class Circle>
    void Preview(Circle circle, const Settings& cfg, float x, float y)
    {
        for (int level = 1; level <= 3; ++level)
            Indicator(circle,cfg,level,x+48+(level-1)*96,y+32,12*cfg.scale,cfg.opacity);
    }

    template<class Draw>
    void DrawMarks(const Settings& cfg, const Snapshot& view, Viewport screen, Draw draw)
    {
        const size_t count = cfg.observeOnly ? 0 : view.count;
        for (size_t i = 0; i < count; ++i) {
            const auto& m = view.marks[i];
            if (cfg.onlyPlayer && !m.player) continue;
            const auto [x,y,scale] = Place(m,cfg,screen);
            const float radius = std::max(4.f, 10 * scale * cfg.scale);
            const float alpha = cfg.opacity * std::clamp((3000 - m.distance) / 800, 0.f, 1.f);
            if (!OnScreen(x,y,screen.width,screen.height) || alpha <= 0) continue;
            draw(m,x,y,radius,alpha);
        }
    }

    template<class Circle>
    void Render(float width, float height, Circle circle)
    {
        if (!activeHUD || !(width > 0 && height > 0)) return;
        const Viewport screen{width,height};
        const auto [cfg,view,start] = Frame(screen);
        if (!cfg.swf || !skinReady) DrawMarks(cfg,view,screen,[&](const Mark& m,float x,float y,float radius,float alpha) {
            Indicator(circle,cfg,m.player ? 3 : 1,x,y,radius,alpha);
        });
        if (cfg.diagnostics) RecordRender(start);
    }

    template<class UI>
    void Appearance(UI& ui, Settings& cfg)
    {
        if (ui.button("Native")) cfg.swf = false;
        ui.same();
        if (ui.button("SWF")) cfg.swf = true;
        ui.text(!cfg.swf ? "Renderer: Native" : skinFailed ? "SWF unavailable - using Native" :
                skinReady ? "Renderer: SWF" : "SWF selected - close menu to load");
        if (cfg.swf && !skinFailed) {
            ui.text("The skin controls shapes and colors.");
            return;
        }
        ui.heading("Native indicators");
        ui.check("Segmented rings", &cfg.segmented);
        ui.tip("Uncheck for classic rings. Both styles show a center dot when targeting you.");
        ui.text(cfg.palette == 2 ? "Selection: Custom" : cfg.palette == 1 ? "Selection: Classic cyan" : "Selection: Nordic");
        if (ui.button("Nordic")) cfg.palette = 0;
        ui.same();
        if (ui.button("Classic cyan")) cfg.palette = 1;
        ui.same();
        if (ui.button("Custom")) cfg.palette = 2;
        if (cfg.palette != 2 && ui.button("Copy to Custom")) {
            cfg.colors = Palette(cfg);
            cfg.palette = 2;
        }
        if (cfg.palette == 2) {
            constexpr const char* labels[]{"Other", "Elevated", "Player"};
            for (int i = 0; i < 3; ++i) {
                auto& c = cfg.colors[i];
                float rgb[]{((c>>16)&255)/255.f, ((c>>8)&255)/255.f, (c&255)/255.f};
                if (ui.color(labels[i],rgb)) {
                    c = 0;
                    for (float v : rgb) c = (c<<8) | unsigned(std::clamp(v,0.f,1.f)*255+.5f);
                }
            }
        }
        ui.preview(cfg);
        ui.text("1 Other     2 Elevated     3 Player");
        ui.text("Elevated is preview only.");
    }

    template<class UI>
    void BossOptions(UI& ui, Settings& cfg)
    {
        ui.check("Show boss indicator", &cfg.boss);
        ui.tip("Use the same placement for each matched row.");
        if (!cfg.boss) return;
        ui.heading("Placement");
        for (size_t i=0; i<std::size(anchors); ++i) {
            if (i && i!=2) ui.same();
            const auto choice = static_cast<Anchor>(i);
            if (ui.button(choice==Anchor::Custom ? "Custom XY" : anchors[i])) cfg.anchor = choice;
        }
        ui.text("Selected:"); ui.same(); ui.text(anchors[static_cast<int>(cfg.anchor)]);
        ui.heading("Fine adjustment");
        ui.text(cfg.anchor==Anchor::Custom ? "Offsets start at each row center." : "Offsets apply to the selected placement.");
        ui.slider("Boss X", &cfg.bossX, -1920.f, 1920.f, "%+.0f px");
        ui.tip("Negative moves left. Ctrl+Click to type a value.");
        ui.slider("Boss Y", &cfg.bossY, -1080.f, 1080.f, "%+.0f px");
        ui.tip("Negative moves up. Ctrl+Click to type a value.");
        if (ui.button("Zero boss offsets")) cfg.bossX = cfg.bossY = 0;
    }

    template<class UI>
    void Menu(UI& ui, Page page)
    {
        const auto original = ReadSettings();
        auto cfg = original;
        static Settings saved = original;
        static bool confirm = false;
        static const char* status = "";
        static Page previous = page;
        if (previous != page) { confirm = false; previous = page; }
        if (!cfg.enabled) ui.text("Indicators off");
        else if (cfg.observeOnly) ui.warning("Observation only - indicators hidden");
        switch (page) {
        case Page::General:
            ui.heading("Your Time to Tank   /   0.2.3 RC3");
            ui.check("Show indicators", &cfg.enabled);
            ui.tip("Turning this off stops observation and drawing.");
            ui.check("Only enemies targeting me", &cfg.onlyPlayer);
            ui.tip("Hide indicators for other targets. This does not change who attacks you.");
            ui.check("Confirm hostility", &cfg.confirmHostility);
            ui.tip("Require two consecutive hostile scans instead of one. Neutral actors are always excluded.");
            ui.heading("Tracking");
            ui.check("Follow TrueHUD", &cfg.follow);
            ui.text(cfg.follow && trueHUD ? "Following floating and boss bars." : "Using line of sight. Boss bars need TrueHUD.");
            break;
        case Page::Appearance:
            ui.heading("Renderer");
            Appearance(ui,cfg);
            ui.heading("Size and opacity");
            ui.slider("Size", &cfg.scale, .5f, 2.f, "%.2fx");
            ui.slider("Opacity", &cfg.opacity, .1f, 1.f, "%.2f");
            ui.tip("Distant floating indicators still fade.");
            break;
        case Page::Floating:
            ui.heading(cfg.follow && trueHUD ? "Floating bar offsets" : "Head marker offsets");
            ui.text("Ctrl+Click a slider to type a value.");
            ui.slider("Horizontal", &cfg.x, -200.f, 200.f, "%+.0f px");
            ui.tip("Negative moves left, positive moves right. Offsets scale from 1080p with distance.");
            ui.slider("Vertical", &cfg.y, -200.f, 200.f, "%+.0f px");
            ui.tip("Negative moves up, positive moves down. Zero uses the automatic position.");
            if (ui.button("Center offsets")) cfg.x = cfg.y = 0;
            break;
        case Page::Boss:
            ui.heading("Boss bars");
            if (!trueHUD) ui.text("TrueHUD v3 is required for boss bars.");
            else if (!cfg.follow) ui.text("Enable Follow TrueHUD in General.");
            else BossOptions(ui,cfg);
            break;
        case Page::Diagnostics:
            ui.heading("Logging");
            ui.check("Collect passive evidence", &cfg.evidence);
            ui.tip("Record health, target changes and available hit samples. No targeting changes.");
            ui.check("Collect timings", &cfg.diagnostics);
            ui.tip("Record CPU averages and peaks. Uncheck to finish early.");
            if (cfg.diagnostics || cfg.evidence) ui.text(cfg.enabled ? "A99RO.log updates every 15 seconds." : "Logging paused while disabled.");
            ui.heading("Session only");
            ui.check("Observe without drawing", &cfg.observeOnly);
            ui.tip("Hide indicators to isolate tracking cost. Resets on restart.");
            break;
        }
        ui.heading("All settings");
        saved.observeOnly = cfg.observeOnly;
        if (cfg != original) { status = ""; confirm = false; }
        if (confirm) {
            ui.warning("Reset all HUD pages? Diagnostics stay unchanged.");
            if (ui.button("Confirm reset")) {
                cfg = Settings{};
                cfg.avoid = original.avoid;
                cfg.diagnostics = original.diagnostics;
                cfg.evidence = original.evidence;
                cfg.observeOnly = saved.observeOnly;
                confirm = false;
                status = "Defaults previewed.";
            }
            ui.same();
            if (ui.button("Cancel")) confirm = false;
        } else {
            if (ui.button("Save settings")) {
                if (Save(cfg)) { saved = cfg; status = "Saved to A99RO.ini."; }
                else status = "Save failed. Check INI permissions.";
            }
            ui.tip("Save changes from every page. Session-only options are excluded.");
            ui.same();
            if (ui.button("Revert")) { cfg = saved; status = "Restored saved settings."; }
            ui.tip("Undo unsaved changes on all pages.");
            ui.same();
            if (ui.button("Reset HUD")) confirm = true;
            ui.tip("Preview default HUD settings after confirmation. Save separately to keep them.");
        }
        if (cfg != original) Apply(cfg);
        if (cfg != saved) ui.warning("Unsaved changes - save to keep them after restart.");
        if (*status) ui.text(status);
    }
}
