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
    enum class Page { General, Appearance, Floating, Boss, Compatibility, Diagnostics };
    constexpr const char* pages[]{"General","Appearance","Floating indicators","Boss indicators","Compatibility","Diagnostics"};
    inline std::atomic_bool skinReady{};
    inline std::atomic_bool skinDeferred{};
    inline std::atomic_bool skinFrameFailed{};
    inline std::atomic_bool skinFailed{};
    inline std::atomic_uint64_t skinPulse{};
    inline std::atomic_uint64_t skinWarmUntil{};
    struct SkinCounters {
        std::atomic_uint stale{}, empty{}, suppressed{}, blocked{}, badRect{}, filtered{}, shown{}, showFailed{}, hideFailed{};
    };
    inline SkinCounters skinCounts;
    struct BeatCounts {
        std::atomic_uint cores{}, first{}, second{}, finished{}, mismatch{};
    };
    inline BeatCounts beatCounts;
    inline std::atomic_uint stageCounts[2][5]{};
    inline std::atomic_uint reliefDraws[2]{}, rimDraws[2]{}, rimFailures{};
    void RecordDemo(int stage);
    struct Settings {
        bool enabled = true, follow = true, avoid = true, onlyPlayer = false;
        float scale = 1, opacity = .9f, x = 0, y = 0;
        bool diagnostics = false;
        bool observeOnly = false;
        bool combatDemo = false;
        bool besideBar = false;
        bool segmented = true;
        int palette = 0;
        std::array<unsigned,3> colors{0xc8c8c4,0xffc15a,0xff5045};
        bool evidence = false;
        bool confirmHostility = true;
        bool boss = true;
        float bossX = 0, bossY = 0;
        Anchor anchor = Anchor::Right;
        bool swf = true;
        bool memory = true;
        bool pulse = false;
        bool operator==(const Settings&) const = default;
    };
    Settings ReadSettings();
    void Apply(Settings value);
    bool Save(Settings value);
    bool StartSMF();
    bool McpOpen();
    bool StartFlick();
    inline bool precisionConnected{};
    extern bool trueHUD, provenance, smartTargeting;

    struct Mark {
        float x, y, distance;
        bool player;
        bool fixed = false;
        float halfWidth = 0;
        unsigned memoryLevel = 0;
        unsigned lossAgeMs = 0;
        unsigned actor = 0;
        bool changed = false, relief = false;
        float rim = 0;
        uint64_t beatStart = 0;
        bool coreOnly = false;
    };
    struct Snapshot {
        std::array<Mark, 12> marks{};
        size_t count = 0;
        int demoStage = 0;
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
    void RecordSkinUpdate(Clock::time_point start);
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
    template<size_t N>
    auto MakeArcs()
    {
        // Keep the RC3 budget of 24 line segments per full ring, with 20% gaps.
        static_assert(N == 3 || N == 4);
        std::array<std::array<Point,24/N+1>,N> result{};
        for (size_t i = 0; i < N; ++i) {
            for (size_t j = 0; j < result[i].size(); ++j) {
                const float angle = (-90.f + i*(360.f/N) + j*12.f) * .017453293f;
                result[i][j] = {std::cos(angle),std::sin(angle)};
            }
        }
        return result;
    }
    inline const auto thirds = MakeArcs<3>();
    inline const auto quarters = MakeArcs<4>();

    template<class Circle>
    void Indicator(Circle& circle, const Settings& cfg, const auto& paths,
                   size_t fill, bool player, float x, float y, float r, float alpha)
    {
        if (fill > paths.size()) return;
        const auto rgb = Palette(cfg)[player ? 2 : fill ? 1 : 0];
        circle(x,y,r,r*.44f,0x101318,alpha);
        if constexpr (requires { circle.arc(x,y,r,paths[0],rgb,alpha); }) {
            if (fill && cfg.segmented && r >= 6) {
                circle(x,y,r,r*.22f,0xc8c8c4,alpha*.25f);
                for (size_t i = 0; i < fill; ++i) circle.arc(x,y,r,paths[i],rgb,alpha);
            } else circle(x,y,r,r*.22f,rgb,alpha);
        } else circle(x,y,r,r*.22f,rgb,alpha);
        if (player) circle(x,y,r*.34f,0.f,rgb,alpha);
    }

    constexpr unsigned MemoryLevel(const Settings& cfg, const Mark& m)
    {
        return cfg.memory && !m.player ? std::min(m.memoryLevel,3u) : 0u;
    }

    constexpr unsigned MemoryColor(const Settings& cfg, unsigned level, bool skin = false)
    {
        if (cfg.palette == 2) return cfg.colors[1];
        if (skin) return level == 1 ? 0xffe477u : level == 3 ? 0xff791fu : 0xffb21au;
        return level == 1 ? 0xffd27au : level == 3 ? 0xffac3du : Palette(cfg)[1];
    }

    constexpr int ReplayStage(long long ms)
    {
        return ms >= 0 && ms < 4000 ? int(ms/800)+1 : 0;
    }

    template<class Circle>
    void Preview(Circle&& circle, Settings cfg, float x, float y, float width, int stage=0)
    {
        const int count = cfg.segmented ? 5 : 3;
        if (stage < 0 || stage > count) stage = 0;
        const float step = stage ? width : width/count;
        const float radius = std::min(step*.36f,std::max(6.f,10*cfg.scale));
        auto style = cfg;
        style.colors = Palette(cfg);
        style.palette = 2;
        const int last = stage ? stage : count;
        for (int i=stage ? stage : 1; i<=last; ++i) {
            const unsigned fill = cfg.segmented ? i-1 : 2*(i-1);
            style.colors[1] = MemoryColor(cfg,fill);
            Indicator(circle,style,quarters,fill,i==count,
                      x+(stage ? width/2 : step*(i-.5f)),y+30,radius,cfg.opacity);
        }
    }

    template<class Circle>
    void PlacementPreview(Circle circle, const Settings& cfg, bool boss, float x, float y, float width)
    {
        // Scale a representative 1080p layout to fit, including extreme offsets.
        const float half = boss ? 180.f : 76.f;
        Mark sample{.5f,.5f,0,true,boss,half/1920};
        const auto pos = Place(sample,cfg,{1920,1080});
        const float dx = pos.x-960, dy = pos.y-540;
        const float scale = std::min({.6f,(width/2-14)/std::max(half,std::abs(dx)),
                                     36.f/std::max(1.f,std::abs(dy))});
        const float cx = x+width/2;
        const float row = boss ? 68.f : 104.f;
        for (int i=0;i<(boss ? 2 : 1);++i) {
            const float cy = y+row*(i+.5f);
            circle.bar(cx,cy,std::max(4.f,half*scale));
            const float py = cy+std::clamp(dy*scale,13-row/2,row/2-13);
            if (cfg.swf && !skinFailed) {
                circle(cx+dx*scale,py,7.f,2.f,0xc8c8c4,1.f);
            } else Indicator(circle,cfg,quarters,i ? 0 : 4,!i,cx+dx*scale,py,8,cfg.opacity);
        }
    }

    constexpr unsigned reliefMs = 750, heartbeatMs = 1000;
    // The stock diamond's hollow edge starts at 8 units, the core ink ends at 12.
    constexpr float rimScale = 1.625f, skinRimScale = 2.f;
    constexpr float MovingRim(float strength) { return 1.35f + (skinRimScale-1.35f)*strength; }
    constexpr float Heartbeat(unsigned age)
    {
        // Broaden the peaks without extending the lit intervals or adding submissions.
        auto ease = [](float t) { return t * (2.f-t); };
        if (age < 90) return ease(age / 90.f);
        if (age <= 210) return 1.f;
        if (age < 400) return ease((400-age) / 190.f);
        if (age <= 475 || age >= heartbeatMs) return 0;
        return (2.f/3.f) * ease(age < 575 ? (age-475) / 100.f : (heartbeatMs-age) / 425.f);
    }

    inline float MarkRadius(const Settings& cfg, float scale)
    {
        return std::max(4.f,10 * scale * cfg.scale);
    }

    inline float MarkAlpha(const Settings& cfg, const Mark& m)
    {
        return cfg.opacity * std::clamp((3000 - m.distance) / 800, 0.f, 1.f);
    }

    inline bool CanPulse(const Settings& cfg, float radius, float alpha, bool incoming)
    {
        return cfg.memory && cfg.pulse && radius >= (incoming ? 5.f : 6.f) && alpha >= (incoming ? .1f : .25f);
    }

    inline void RecordMark(bool skin, const Settings& cfg, const Mark& m)
    {
        ++stageCounts[skin][m.player ? 4 : MemoryLevel(cfg,m)];
    }

    template<class Draw>
    void DrawMarks(const Settings& cfg, const Snapshot& view, Viewport screen, Draw draw, bool skin = false)
    {
        const size_t count = cfg.observeOnly ? 0 : view.count;
        for (size_t i = 0; i < count; ++i) {
            const auto& m = view.marks[i];
            if (cfg.onlyPlayer && !m.player) continue;
            const auto [x,y,scale] = Place(m,cfg,screen);
            float radius = MarkRadius(cfg,scale);
            const float alpha = MarkAlpha(cfg,m);
            if (!OnScreen(x,y,screen.width,screen.height) || alpha <= 0) continue;
            const bool animate = CanPulse(cfg,radius,alpha,m.player);
            const bool expand = animate && m.relief && MemoryLevel(cfg,m) && (skin || m.lossAgeMs > 0) && m.lossAgeMs < reliefMs;
            if (expand && skin) {
                const auto age = m.lossAgeMs;
                const float t = age < 100 ? age / 100.f : age <= 300 ? 1.f : (reliefMs-age) / 450.f;
                radius += std::min(6.f, radius * .60f) * t*(2.f-t);
            } else if (expand) {
                const float t = m.lossAgeMs / float(reliefMs);
                radius += std::min(4.f, radius * .30f) * (4*t*(1-t));
            }
            draw(m,x,y,radius,alpha,animate && m.player ? m.rim : 0.f,expand);
        }
    }

    inline bool DemoPosition(const Settings& cfg, const Snapshot& view, Viewport screen, float& x, float& y)
    {
        if (!trueHUD || !cfg.follow) return false;
        struct Spot { float x, y, radius, side; };
        std::array<Spot,12> marks{};
        size_t count = 0;
        DrawMarks(cfg,view,screen,[&](const Mark& mark, float mx, float my, float r, float, float, bool) {
            marks[count++] = {mx,my,r,mark.fixed && cfg.anchor == Anchor::Left ? -1.f : 1.f};
        });
        for (size_t i=0; i<count; ++i) {
            const auto [mx,my,r,side] = marks[i];
            // Place the labeled sample outside the live mark, never in its slot.
            x = mx + side*(1.25f*r+43);
            y = my;
            if (x<36 || x+36>screen.width || y<54 || y+28>screen.height) continue;
            bool clear = true;
            for (size_t j=0; j<count; ++j) {
                const auto& p = marks[j];
                const float pad = 1.25f*p.radius;
                if (std::abs(p.x-x)<36+pad && p.y>y-54-pad && p.y<y+28+pad) {
                    clear = false;
                    break;
                }
            }
            if (clear) return true;
        }
        return false;
    }

    template<class Circle>
    void CombatDemo(Circle& circle, Settings cfg, Viewport screen, int stage, const Snapshot& view = {})
    {
        if (stage < 1 || stage > 5 || screen.width < 200 || screen.height < 180) return;
        float x = screen.width*.5f, y = screen.height*.72f;
        if (cfg.besideBar && !DemoPosition(cfg,view,screen,x,y)) return;
        cfg.segmented = true;
        Preview(circle,cfg,cfg.besideBar ? x-32 : x+28,y-30,64,stage);
        if (cfg.besideBar) { x += 19; y -= 20; }
        else circle.bar(x-18,y,38);
        // Both providers support strokes, but FLICK has no overlay text primitive.
        constexpr std::array<Point,7> d{{{0,0},{0,1.5f},{.65f,1.5f},{1,1.15f},{1,.35f},{.65f,0},{0,0}}};
        constexpr std::array<Point,7> e{{{1,0},{0,0},{0,.75f},{.8f,.75f},{0,.75f},{0,1.5f},{1,1.5f}}};
        constexpr std::array<Point,5> m{{{0,1.5f},{0,0},{.6f,.8f},{1.2f,0},{1.2f,1.5f}}};
        constexpr std::array<Point,5> o{{{0,0},{1,0},{1,1.5f},{0,1.5f},{0,0}}};
        auto letter = [&](float dx, const auto& path) {
            circle.arc(x+dx+1,y-29,11,path,0x101318,1);
            circle.arc(x+dx,y-30,11,path,0xffffff,1);
        };
        letter(-51,d); letter(-34,e); letter(-17,m); letter(2,o);
        RecordDemo(stage);
    }

    template<class Circle>
    void Render(float width, float height, Circle circle)
    {
        if (!activeHUD || !(width > 0 && height > 0)) return;
        const Viewport screen{width,height};
        const auto [cfg,view,start] = Frame(screen);
        if (!cfg.swf || !skinReady || skinFailed || skinFrameFailed) DrawMarks(cfg,view,screen,[&](const Mark& m,float x,float y,float radius,float alpha,float rim,bool expand) {
            auto style = cfg;
            const auto n = MemoryLevel(cfg,m);
            if (n) {
                style.colors = Palette(cfg);
                style.palette = 2;
                style.colors[1] = MemoryColor(cfg,n);
            }
            const bool outline = rim > 0 && !m.coreOnly && radius >= 6.f;
            if (outline) {
                circle(x,y,radius*rimScale,radius*.46f,0x101318,alpha*rim);
                circle(x,y,radius*rimScale,radius*.28f,Palette(cfg)[2],alpha*rim);
            }
            if (!outline && rim > 0) radius *= 1.f + .25f*rim;
            Indicator(circle,style,quarters,m.player ? quarters.size() : n,m.player,x,y,radius,alpha);
            if (cfg.diagnostics) {
                RecordMark(false,cfg,m);
                if (outline) ++rimDraws[0];
                if (expand) ++reliefDraws[0];
            }
        });
        if constexpr (requires { circle.bar(0.f,0.f,0.f); }) {
            if (cfg.combatDemo && !cfg.observeOnly && view.demoStage)
                CombatDemo(circle,cfg,screen,view.demoStage,view);
        }
        if (cfg.diagnostics) RecordRender(start);
    }

    inline const char* RendererStatus(const Settings& cfg)
    {
        return !cfg.swf ? "Renderer: Native" : skinFailed ? "SWF unavailable - using Native" :
            skinReady && !skinFrameFailed ? "Renderer: SWF (updating)" : "SWF inactive - using Native";
    }

    template<class UI>
    inline Clock::time_point replayStart{};

    template<class UI>
    void Appearance(UI& ui, Settings& cfg)
    {
        if (ui.choice("Native",!cfg.swf)) cfg.swf = false;
        if (ui.room(11)) ui.same();
        if (ui.choice("SWF",cfg.swf)) cfg.swf = true;
        ui.text(RendererStatus(cfg));
        auto& replay = replayStart<UI>;
        if (cfg.swf && !skinFailed) {
            replay = {};
            ui.heading("External skin");
            ui.text("The installed skin defines the target symbols.");
            if (cfg.memory) ui.text("Target memory fades over 4 seconds.");
            ui.tip("Restart Skyrim after replacing the skin.");
            return;
        }
        ui.heading("Native preview");
        int stage = 0;
        if (cfg.segmented) {
            if (ui.button("Play color preview")) replay = Clock::now();
            if (replay != Clock::time_point{}) {
                stage = ReplayStage(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-replay).count());
            }
        }
        if (!stage) replay = {};
        ui.preview(cfg,stage);
        ui.text(cfg.memory ? "Amber fades over 4 s after losing focus. Dot: targeting you now." : "Target only. Amber is preview only.");
        if (cfg.segmented && cfg.scale < .6f) ui.text("Preview enlarged. Small marks use solid rings.");
        ui.check("Segmented rings", &cfg.segmented);
        ui.tip("Uncheck for classic rings. Both styles show a center dot when targeting you.");
        ui.heading("Colors");
        if (ui.choice("Nordic",cfg.palette==0)) cfg.palette = 0;
        if (ui.room(17)) ui.same();
        if (ui.choice("Classic cyan",cfg.palette==1)) cfg.palette = 1;
        if (ui.room(25)) ui.same();
        if (ui.choice("Custom",cfg.palette==2)) cfg.palette = 2;
        if (cfg.palette != 2 && ui.button("Copy to Custom")) {
            cfg.colors = Palette(cfg);
            cfg.palette = 2;
        }
        if (cfg.palette == 2) {
            constexpr const char* labels[]{"Other target", "Recently targeted you", "Targeting you"};
            for (int i = 0; i < 3; ++i) {
                auto& c = cfg.colors[i];
                float rgb[]{((c>>16)&255)/255.f, ((c>>8)&255)/255.f, (c&255)/255.f};
                if (ui.color(labels[i],rgb)) {
                    c = 0;
                    for (float v : rgb) c = (c<<8) | unsigned(std::clamp(v,0.f,1.f)*255+.5f);
                }
            }
        }
        else ui.tip("Replace your custom colors with this preset.");
    }

    template<class UI>
    void BossOptions(UI& ui, Settings& cfg)
    {
        ui.check("Show boss indicator", &cfg.boss);
        ui.tip("Use the same placement for each matched row.");
        if (!cfg.boss) return;
        ui.heading("Placement sample");
        ui.placement(cfg,true);
        ui.heading("Anchor");
        auto anchor = [&](Anchor a) {
            const auto label = a==Anchor::Custom ? "Custom XY" : anchors[static_cast<int>(a)];
            if (ui.choice(label,cfg.anchor==a)) cfg.anchor=a;
        };
        if (ui.room(21)) ui.indent(7);
        anchor(Anchor::Above);
        anchor(Anchor::Left);
        if (ui.room(21)) ui.across(14);
        anchor(Anchor::Right);
        if (ui.room(21)) ui.indent(7);
        anchor(Anchor::Bottom);
        anchor(Anchor::Custom);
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
        static bool failed = false;
        static const char* status = "";
        static Page previous = page;
        if (previous != page) {
            replayStart<UI> = {};
            confirm = false;
            previous = page;
        }
        ui.title(page);
        if (!cfg.enabled) ui.text("Indicators off");
        else if (cfg.observeOnly) ui.warning("Observation only - indicators hidden");
        switch (page) {
        case Page::General:
            ui.text("Your Time to Tank   /   0.2.4 RC10-test");
            ui.heading("Awareness");
            ui.check("Show indicators", &cfg.enabled);
            ui.tip("Turning this off stops observation and drawing.");
            ui.check("Only enemies targeting me", &cfg.onlyPlayer);
            ui.tip("Hide indicators for other targets. This does not change who attacks you.");
            ui.check("Target memory", &cfg.memory);
            ui.tip("Amber for 4 s after switching away from you. Off: current target only.");
            ui.check("Pulse on target change", &cfg.pulse);
            ui.tip("With memory on, confirmed switches to you pulse; switches away briefly expand. Crowds and rapid changes can suppress effects.");
            ui.heading("Tracking");
            ui.check("Follow TrueHUD", &cfg.follow);
            ui.check("Confirm hostility", &cfg.confirmHostility);
            ui.tip("Require two consecutive hostile scans instead of one. Neutral actors are always excluded.");
            ui.heading("Status");
            ui.text(RendererStatus(cfg));
            ui.text(cfg.follow && trueHUD ? "Placement: TrueHUD v3" : "Placement: head markers");
            ui.text(ui.provider);
            ui.text("Close the menu to see combat indicators.");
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
            ui.heading("Placement sample");
            ui.placement(cfg,false);
            ui.heading(cfg.follow && trueHUD ? "Floating bar offsets" : "Head marker offsets");
            ui.text("Ctrl+Click a slider to type a value.");
            ui.slider("Horizontal", &cfg.x, -200.f, 200.f, "%+.0f px");
            ui.tip("Negative moves left, positive moves right. Offsets scale from 1080p with distance.");
            ui.slider("Vertical", &cfg.y, -200.f, 200.f, "%+.0f px");
            ui.tip("Negative moves up, positive moves down. Zero uses the automatic position.");
            if (ui.button("Center offsets")) cfg.x = cfg.y = 0;
            if (cfg.follow && trueHUD && provenance) ui.check("Reserve space for Provenance", &cfg.avoid);
            break;
        case Page::Boss:
            if (!trueHUD) ui.text("TrueHUD v3 is required for boss bars.");
            else if (!cfg.follow) ui.text("Enable Follow TrueHUD in General.");
            else BossOptions(ui,cfg);
            break;
        case Page::Compatibility:
            ui.heading("HUD & Interface");
            ui.text(ui.provider);
            ui.status("TrueHUD v3", trueHUD, "Connected", "Unavailable");
            ui.status("Provenance", provenance, "Detected", "Not detected");
            if (provenance && trueHUD && cfg.follow)
                ui.note("Crest spacing: Floating indicators.");
            ui.heading("Target Selection");
            ui.status("SmartTargetingNPC", smartTargeting, "Detected", "Not detected");
            ui.note(smartTargeting ? "STNPC: target selection. Read-only monitoring." :
                "STNPC: optional. Native target monitoring.");
            ui.heading("Hit Detection");
            ui.status("Precision", precisionConnected, "Connected", "Not detected");
            ui.note("Post-hit diagnostics only. No color input.");
            return;
        case Page::Diagnostics:
            ui.heading("Runtime");
            ui.text(ui.provider);
            ui.text(RendererStatus(cfg));
            ui.text(trueHUD ? "TrueHUD v3 connected" : "TrueHUD v3 unavailable");
            ui.heading("Logging");
            ui.check("Collect passive evidence", &cfg.evidence);
            ui.tip("Record health, target changes and available hit samples. No targeting changes.");
            ui.check("Collect timings", &cfg.diagnostics);
            ui.tip("Record CPU timings and SWF visibility counters. Uncheck to finish early.");
            if (cfg.diagnostics || cfg.evidence) ui.text(cfg.enabled ? "A99RO.log updates every 15 seconds." : "Logging paused while disabled.");
            else ui.text("Periodic logging off");
            ui.heading("Session only");
            ui.check("Combat color demo", &cfg.combatDemo);
            ui.check("Beside hostile bar", &cfg.besideBar);
            ui.text(cfg.besideBar ? "DEMO needs a visible TrueHUD mark. Five simulated colors, not measured threat." :
                "In combat, DEMO cycles five simulated Native colors below center.");
            ui.check("Observe without drawing", &cfg.observeOnly);
            ui.text("Hides indicators for timing tests. Resets on restart.");
            break;
        }
        ui.heading("All settings");
        saved.observeOnly = cfg.observeOnly;
        saved.combatDemo = cfg.combatDemo;
        saved.besideBar = cfg.besideBar;
        if (cfg != original) { status = ""; confirm = failed = false; }
        if (confirm) {
            ui.warning("Reset all HUD pages? Diagnostics stay unchanged.");
            if (ui.button("Confirm reset")) {
                cfg = Settings{};
                if (!provenance) cfg.avoid = original.avoid;
                cfg.diagnostics = original.diagnostics;
                cfg.evidence = original.evidence;
                cfg.observeOnly = saved.observeOnly;
                cfg.combatDemo = saved.combatDemo;
                cfg.besideBar = saved.besideBar;
                confirm = failed = false;
                status = "Defaults previewed.";
            }
            if (ui.room(16)) ui.same();
            if (ui.button("Cancel")) confirm = false;
        } else {
            if (failed) ui.warning("Save failed. Check INI permissions.");
            if (cfg != saved) ui.warning("Unsaved changes. Save to keep them.");
            else if (!failed) ui.text(*status ? status : " ");
            if (ui.saveButton()) {
                failed = !Save(cfg);
                if (!failed) { saved = cfg; status = "Settings saved."; }
            }
            ui.tip("Save changes from every page. Session-only options are excluded.");
            if (ui.room(16)) ui.same();
            if (ui.button("Revert")) { cfg = saved; failed = false; status = "Restored saved settings."; }
            ui.tip("Undo unsaved changes on all pages.");
            if (ui.room(26)) ui.across(19);
            if (ui.button("Reset HUD")) confirm = true;
            ui.tip("Preview default HUD settings after confirmation. Save separately to keep them.");
        }
        if (cfg != original) Apply(cfg);
    }
}
