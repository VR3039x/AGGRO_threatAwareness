#include "PCH.h"
#include "Overlay.h"
#include <SKSEMCP/SKSEMenuFramework.hpp>

namespace A99RO {
    namespace I = ImGuiMCP;
    namespace D = I::ImDrawListManager;
    static decltype(&I::GetIO) getIO;
    static I::ImDrawList* (*foreground)();
    static decltype(&D::AddCircle) ring;
    static decltype(&D::AddCircleFilled) dot;
    static decltype(&D::AddPolyline) polyline;

    static unsigned Packed(unsigned rgb, float a)
    {
        return (unsigned(a*255)<<24) | ((rgb&255)<<16) | (rgb&0xff00) | ((rgb>>16)&255);
    }
    struct Canvas {
        I::ImDrawList* draw = nullptr;
        bool pending = true;
        void operator()(float x, float y, float r, float thickness, unsigned rgb, float a)
        {
            if (pending) { draw = foreground(); pending = false; }
            if (!draw) return;
            if (thickness > 0) ring(draw,{x,y},r,Packed(rgb,a),24,thickness);
            else dot(draw,{x,y},r,Packed(rgb,a),12);
        }
        void arc(float x, float y, float r, const Arc& path, unsigned rgb, float a)
        {
            if (!draw) return;
            std::array<I::ImVec2, Arc{}.size()> points;
            for (size_t i = 0; i < path.size(); ++i)
                points[i] = {x+r*path[i].x,y+r*path[i].y};
            polyline(draw,points.data(),int(points.size()),Packed(rgb,a),0,r*.25f);
        }
    };
    struct SMF {
        void text(const char* s) { I::TextUnformatted(s); }
        void warning(const char* s) { I::TextColored({1.f,.88f,.2f,1.f},"%s",s); }
        void check(const char* s, bool* b) { I::Checkbox(s,b); }
        void heading(const char* s) { I::SeparatorText(s); }
        void same() { I::SameLine(); }
        void tip(const char* s) { if (I::IsItemHovered()) I::SetTooltip("%s",s); }
        void slider(const char* s, float* p, float min, float max, const char* fmt) {
            I::SetNextItemWidth(-110.f);
            I::SliderFloat(s,p,min,max,fmt,I::ImGuiSliderFlags_AlwaysClamp);
            *p = std::clamp(*p,min,max);
        }
        bool color(const char* s, float* rgb) { return I::ColorEdit3(s,rgb); }
        void preview(const Settings& cfg) {
            const auto pos = I::GetCursorScreenPos();
            I::Dummy({288,64});
            Preview(Canvas{I::GetWindowDrawList(),false},cfg,pos.x,pos.y);
        }
        bool button(const char* s) { return I::Button(s); }
    };

    bool McpOpen()
    {
        // Query the current main window, not input capture or unrelated overlays.
        const auto* window = SKSEMenuFramework::GetMainWindow();
        return window && window->IsOpen.load();
    }

    static void __stdcall Draw()
    {
        if (!activeHUD || McpOpen()) return;
        const auto* io = getIO();
        if (!io) return;
        const auto size = io->DisplaySize;
        Render(size.x, size.y, Canvas{});
    }

    bool StartSMF()
    {
        auto mod = GetMenuFrameworkModule();
        if (!mod) return false;
        const auto load = [mod]<class T>(T& fn, const char* name) {
            fn = reinterpret_cast<T>(GetProcAddress(mod,name));
            if (!fn) SKSE::log::warn("SMF missing {}", name);
            return fn != nullptr;
        };
        if (!load(getIO,"igGetIO") || !load(foreground,"igGetForegroundDrawList_Nil") ||
            !load(ring,"ImDrawList_AddCircle") || !load(dot,"ImDrawList_AddCircleFilled") ||
            !load(polyline,"ImDrawList_AddPolyline")) return false;
        for (auto name : {"RegisterHudElement","AddSectionItem","GetMainWindow",
                          "igSeparatorText","igSameLine","igSetNextItemWidth","igIsItemHovered","igSetTooltipV",
                          "igGetWindowDrawList","igGetCursorScreenPos","igDummy","igColorEdit3",
                          "igTextUnformatted","igTextColoredV","igCheckbox","igSliderFloat","igButton"}) {
            if (!GetProcAddress(mod, name)) {
                SKSE::log::warn("SMF missing {}", name);
                return false;
            }
        }
        SKSEMenuFramework::SetSection(displayName);
        static SMF panel;
        SKSEMenuFramework::AddSectionItem(pages[0], [] { Menu(panel,Page::General); });
        SKSEMenuFramework::AddSectionItem(pages[1], [] { Menu(panel,Page::Appearance); });
        SKSEMenuFramework::AddSectionItem(pages[2], [] { Menu(panel,Page::Floating); });
        SKSEMenuFramework::AddSectionItem(pages[3], [] { Menu(panel,Page::Boss); });
        SKSEMenuFramework::AddSectionItem(pages[4], [] { Menu(panel,Page::Diagnostics); });
        static auto* const element = SKSEMenuFramework::AddHudElement(Draw);
        return element != nullptr;
    }
}