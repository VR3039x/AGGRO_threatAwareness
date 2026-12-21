#pragma once

namespace A99RO {
    struct Settings {
        bool enabled = true, follow = true, avoid = true, onlyPlayer = false;
        float scale = 1, opacity = .9f, x = 0, y = 0;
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
    Snapshot Frame();

    constexpr float Offset(bool beside, bool reserve)
    {
        return beside ? (reserve ? 120.f : 94.f) : 0.f;
    }
    static_assert(Offset(false,true) == 0 && Offset(true,true) > Offset(true,false));

    template<class Line>
    void Render(float width, float height, Line line)
    {
        const auto cfg = ReadSettings();
        if (!cfg.enabled || width <= 0 || height <= 0) return;
        const auto view = Frame();
        static const auto circle = [] {
            std::array<std::pair<float,float>, 25> points{};
            for (int i = 0; i <= 24; ++i) {
                const float a = i * std::numbers::pi_v<float> / 12;
                points[i] = {std::cos(a), std::sin(a)};
            }
            return points;
        }();
        for (size_t i = 0; i < view.count; ++i) {
            const auto& m = view.marks[i];
            if (cfg.onlyPlayer && !m.player) continue;
            const float scale = height / 1080 * std::clamp(1.f - (m.distance - 500) / 3000, .5f, 1.f);
            const bool beside = cfg.follow && trueHUD;
            const float x = width * m.x + (Offset(beside, cfg.avoid && provenance) + cfg.x) * scale;
            const float y = height * m.y + (cfg.y - (beside ? 0 : 44)) * scale;
            const float radius = std::max(4.f, 10 * scale * cfg.scale);
            const float alpha = cfg.opacity * std::clamp((3000 - m.distance) / 800, 0.f, 1.f);
            const auto ring = [&](float thickness, unsigned rgb) {
                for (size_t j = 1; j < circle.size(); ++j) {
                    const auto [a,b] = circle[j-1];
                    const auto [c,d] = circle[j];
                    line(x+a*radius, y+b*radius, x+c*radius, y+d*radius, thickness, rgb, alpha);
                }
            };
            ring(radius * .44f, 0x101318);
            ring(radius * .22f, m.player ? 0xff5045 : 0x9bd6e3);
            if (m.player) {
                for (int k = -2; k <= 2; ++k) {
                    const float half = radius * (.32f - .08f * std::abs(k));
                    line(x-half, y+k*radius*.12f, x+half, y+k*radius*.12f, radius*.17f, 0xff5045, alpha);
                }
            }
        }
    }

    template<class UI>
    void Menu(UI ui)
    {
        auto cfg = ReadSettings();
        ui.text("AGGRO - Threat Awareness SKSE  /  0.1.0");
        ui.text("Red dot: targeting you. Hollow ring: another target.");
        ui.check("Show indicator", &cfg.enabled);
        ui.check("Only enemies targeting me", &cfg.onlyPlayer);
        ui.check("Follow floating TrueHUD bars when available", &cfg.follow);
        ui.check("Reserve space for Provenance", &cfg.avoid);
        ui.slider("Scale", &cfg.scale, .5f, 2.f);
        ui.slider("Opacity", &cfg.opacity, .1f, 1.f);
        ui.slider("Horizontal offset", &cfg.x, -200.f, 200.f);
        ui.slider("Vertical offset", &cfg.y, -200.f, 200.f);
        Apply(cfg);
        static const char* status = "";
        if (ui.button("Save to A99RO.ini")) status = Save(cfg) ? "Saved." : "Save failed. Check A99RO.ini permissions.";
        if (*status) ui.text(status);
        ui.text(trueHUD ? "TrueHUD v3 connected" : "Standalone head placement");
        if (smartTargeting) ui.text("SmartTargetingNPC detected. Targeting remains external.");
        ui.text("Read only: no AI changes or special bar control.");
    }
}