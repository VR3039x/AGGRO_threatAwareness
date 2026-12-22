#pragma once
#include <chrono>

namespace A99RO {
    struct Settings {
        bool enabled = true, follow = true, avoid = true, onlyPlayer = false;
        float scale = 1, opacity = .9f, x = 0, y = 0;
        bool diagnostics = false;
        bool observeOnly = false;
        bool operator==(const Settings&) const = default;
    };
    Settings ReadSettings();
    void Apply(Settings value);
    bool Save(Settings value);
    bool StartSMF();
    bool StartFlick();
    extern bool trueHUD, provenance, smartTargeting;

    struct Mark {
        float x, y, distance;
        bool player;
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
    inline Placement Place(const Mark& m, const Settings& cfg, Viewport screen)
    {
        const float scale = screen.height / 1080 * std::clamp(1.f - (m.distance - 500) / 3000, .5f, 1.f);
        const bool beside = cfg.follow && trueHUD;
        return {screen.width * m.x + (Offset(beside, cfg.avoid && provenance) + cfg.x) * scale,
                screen.height * m.y + (cfg.y - (beside ? 0 : 44)) * scale, scale};
    }
    void RecordRender(Clock::time_point start);
    template<class Circle>
    void Render(float width, float height, Circle circle)
    {
        if (!activeHUD || !(width > 0 && height > 0)) return;
        const Viewport screen{width,height};
        const auto [cfg,view,start] = Frame(screen);
        const size_t count = cfg.observeOnly ? 0 : view.count;
        for (size_t i = 0; i < count; ++i) {
            const auto& m = view.marks[i];
            if (cfg.onlyPlayer && !m.player) continue;
            const auto [x,y,scale] = Place(m,cfg,screen);
            const float radius = std::max(4.f, 10 * scale * cfg.scale);
            const float alpha = cfg.opacity * std::clamp((3000 - m.distance) / 800, 0.f, 1.f);
            if (!OnScreen(x,y,width,height) || alpha <= 0) continue;
            circle(x,y,radius,radius*.44f,0x101318,alpha);
            circle(x,y,radius,radius*.22f,m.player ? 0xff5045 : 0x9bd6e3,alpha);
            if (m.player) circle(x,y,radius*.34f,0.f,0xff5045,alpha);
        }
        if (cfg.diagnostics) RecordRender(start);
    }

    template<class UI>
    void Menu(UI ui)
    {
        const auto original = ReadSettings();
        auto cfg = original;
        static Settings saved = original;
        static bool confirm = false;
        static const char* status = "";
        ui.heading("Threat awareness   /   0.1.4");
        ui.text(!cfg.enabled ? "Off" : cfg.observeOnly ? "Observing only - indicators hidden" :
            trueHUD && cfg.follow ? "Active   /   TrueHUD floating bars" : "Active   /   Standalone line of sight");
        if (smartTargeting) ui.text("SmartTargetingNPC detected. Targeting remains external.");
        ui.check("Show indicators", &cfg.enabled);
        ui.tip("Red dot: targeting you. Cyan ring: another living target.\nTurning this off stops observation and drawing.");
        ui.check("Only enemies targeting me", &cfg.onlyPlayer);
        ui.tip("Hide cyan rings. This does not change who attacks you.");
        ui.heading("Position and appearance");
        ui.check("Follow TrueHUD floating bars", &cfg.follow);
        ui.tip("Use enemies with floating bars, not fixed boss bars.\nPosition is estimated. Without TrueHUD, use line of sight.");
        ui.check("Reserve space for Provenance", &cfg.avoid);
        ui.tip("Shift right when Provenance is loaded and TrueHUD following is active.");
        ui.slider("Horizontal", &cfg.x, -200.f, 200.f, "%+.0f px");
        ui.tip("Negative moves left, positive moves right. Offsets scale from 1080p with distance.");
        ui.slider("Vertical", &cfg.y, -200.f, 200.f, "%+.0f px");
        ui.tip("Negative moves up, positive moves down. Zero uses the automatic position.");
        ui.slider("Size", &cfg.scale, .5f, 2.f, "%.2fx");
        ui.tip("Change the ring size without moving the anchor. Default: 1.00x.");
        ui.slider("Opacity", &cfg.opacity, .1f, 1.f, "%.2f");
        ui.tip("1.00 is opaque nearby. Distant indicators still fade.");
        if (ui.button("Center offsets")) cfg.x = cfg.y = 0;
        ui.tip("Return both offsets to zero without changing size or opacity.");
        ui.heading("Diagnostics");
        ui.check("Collect timings", &cfg.diagnostics);
        ui.tip("Writes CPU averages and peaks to A99RO.log every 15 seconds.\nUncheck to finish early. Save to remember on restart.");
        if (cfg.diagnostics) ui.text(cfg.enabled ? "Recording   /   A99RO.log every 15 seconds" : "Paused - enable indicators to record");
        ui.check("Observe without drawing (session only)", &cfg.observeOnly);
        ui.tip("Hide the rings to isolate tracking cost. Resets on restart.");
        ui.heading("Changes");
        saved.observeOnly = cfg.observeOnly;
        if (cfg != original) { status = ""; confirm = false; }
        if (confirm) {
            ui.text("Reset HUD settings? Timings stay unchanged.");
            if (ui.button("Confirm reset")) {
                const auto timings = cfg.diagnostics;
                cfg = Settings{};
                cfg.diagnostics = timings;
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
            ui.tip("Keep these settings on the next launch. Session-only drawing mode is excluded.");
            ui.same();
            if (ui.button("Revert")) { cfg = saved; status = "Restored saved settings."; }
            ui.tip("Undo unsaved changes since launch or the last successful save.");
            ui.same();
            if (ui.button("Reset HUD")) confirm = true;
            ui.tip("Preview default HUD settings after confirmation. Save separately to keep them.");
        }
        if (cfg != original) Apply(cfg);
        ui.text(cfg != saved ? "Live preview - unsaved changes" : "No unsaved changes");
        if (*status) ui.text(status);
    }
}