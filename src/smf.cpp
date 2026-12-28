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
        void bar(float x, float y, float half) {
            if (!draw) return;
            const I::ImVec2 ends[]{{x-half,y},{x+half,y}};
            polyline(draw,ends,2,Packed(0x101318,1),0,8);
            polyline(draw,ends,2,Packed(0xc8c8c4,.85f),0,4);
        }
        void operator()(float x, float y, float r, float thickness, unsigned rgb, float a)
        {
            if (pending) { draw = foreground(); pending = false; }
            if (!draw) return;
            if (thickness > 0) ring(draw,{x,y},r,Packed(rgb,a),24,thickness);
            else dot(draw,{x,y},r,Packed(rgb,a),12);
        }
        template<size_t N>
        void arc(float x, float y, float r, const std::array<Point,N>& path, unsigned rgb, float a)
        {
            if (!draw) return;
            std::array<I::ImVec2,N> points;
            for (size_t i = 0; i < path.size(); ++i)
                points[i] = {x+r*path[i].x,y+r*path[i].y};
            polyline(draw,points.data(),int(points.size()),Packed(rgb,a),0,r*.25f);
        }
    };
    struct SMF {
        static constexpr auto provider = "Menu: SMF";
        bool icons{}, layout{}, wrap{}, radio{};
        bool glyph(unsigned code) {
            auto* font = icons ? I::GetFont() : nullptr;
            return font && I::ImFontManger::FindGlyphNoFallback(font,static_cast<I::ImWchar>(code));
        }
        void title(Page page) {
            static constexpr struct { unsigned code; const char* text; } labels[]{
                {0xf1de,"\xef\x87\x9e  General"},
                {0xf53f,"\xef\x94\xbf  Appearance"},
                {0xf05b,"\xef\x81\x9b  Floating indicators"},
                {0xf521,"\xef\x94\xa1  Boss indicators"},
                {0xf492,"\xef\x92\x92  Diagnostics"}
            };
            static_assert(std::size(labels)==std::size(pages));
            const auto i = static_cast<size_t>(page);
            heading(glyph(labels[i].code) ? labels[i].text : pages[i]);
        }
        bool saveButton() {
            return button(glyph(0xf0c7) ? "\xef\x83\x87  Save settings###save" : "Save settings###save");
        }
        bool choice(const char* s, bool active) {
            if (radio) return I::RadioButton(s,active);
            if (active) { text(s); return false; }
            return button(s);
        }
        float width() { return layout ? I::GetContentRegionAvail().x : 240.f; }
        float em() { return layout ? I::GetFontSize() : 16.f; }
        bool room(float n) { return width() >= n*em(); }
        void across(float n) { I::SameLine(n*em()); }
        void indent(float n) { I::Dummy({n*em(),0}); I::SameLine(0,0); }
        void text(const char* s) {
            if (wrap) I::PushTextWrapPos();
            I::TextUnformatted(s);
            if (wrap) I::PopTextWrapPos();
        }
        void warning(const char* s) {
            if (wrap) I::PushTextWrapPos();
            I::TextColored({1.f,.88f,.2f,1.f},"%s%s",glyph(0xf071) ? "\xef\x81\xb1  " : "",s);
            if (wrap) I::PopTextWrapPos();
        }
        void check(const char* s, bool* b) { I::Checkbox(s,b); }
        void heading(const char* s) { I::SeparatorText(s); }
        void same() { I::SameLine(); }
        void tip(const char* s) { if (I::IsItemHovered()) I::SetTooltip("%s",s); }
        void slider(const char* s, float* p, float min, float max, const char* fmt) {
            I::SetNextItemWidth(-7*em());
            I::SliderFloat(s,p,min,max,fmt,I::ImGuiSliderFlags_AlwaysClamp);
            *p = std::clamp(*p,min,max);
        }
        bool color(const char* s, float* rgb) { return I::ColorEdit3(s,rgb); }
        void preview(const Settings& cfg, int stage) {
            const auto pos = I::GetCursorScreenPos();
            const float w = std::min(360.f,width());
            if (w<90) return;
            I::Dummy({w,60});
            Preview(Canvas{I::GetWindowDrawList(),false},cfg,pos.x,pos.y,w,stage);
        }
        void placement(const Settings& cfg, bool boss) {
            const float w = std::min(420.f,width());
            if (w<90) return;
            const auto pos = I::GetCursorScreenPos();
            I::Dummy({w,boss ? 136.f : 104.f});
            PlacementPreview(Canvas{I::GetWindowDrawList(),false},cfg,boss,pos.x,pos.y,w);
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
        const auto has = [mod](const char* name){ return GetProcAddress(mod,name)!=nullptr; };
        panel.icons = has("igGetFont") && has("ImFont_FindGlyphNoFallback");
        panel.layout = has("igGetContentRegionAvail") && has("igGetFontSize");
        panel.wrap = has("igPushTextWrapPos") && has("igPopTextWrapPos");
        panel.radio = has("igRadioButton_Bool");
        SKSEMenuFramework::AddSectionItem(pages[0], [] { Menu(panel,Page::General); });
        SKSEMenuFramework::AddSectionItem(pages[1], [] { Menu(panel,Page::Appearance); });
        SKSEMenuFramework::AddSectionItem(pages[2], [] { Menu(panel,Page::Floating); });
        SKSEMenuFramework::AddSectionItem(pages[3], [] { Menu(panel,Page::Boss); });
        SKSEMenuFramework::AddSectionItem(pages[4], [] { Menu(panel,Page::Diagnostics); });
        static auto* const element = SKSEMenuFramework::AddHudElement(Draw);
        return element != nullptr;
    }
}