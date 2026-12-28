#include "PCH.h"
#include "Overlay.h"
#include "Language.h"
#include <FLICK/FUCK_API.h>

namespace A99RO {
    struct FlickCanvas {
        void bar(float x, float y, float half) {
            FUCK::DrawLine({x-half,y},{x+half,y},Color(0x101318,1),8);
            FUCK::DrawLine({x-half,y},{x+half,y},Color(0xc8c8c4,.85f),4);
        }
        static ImVec4 Color(unsigned rgb, float a) {
            return {((rgb>>16)&255)/255.f, ((rgb>>8)&255)/255.f, (rgb&255)/255.f, a};
        }
        void operator()(float x, float y, float r, float thickness, unsigned rgb, float a) {
            if (thickness > 0) FUCK::DrawCircle({x,y},r,Color(rgb,a),24,thickness);
            else FUCK::DrawCircleFilled({x,y},r,Color(rgb,a),12);
        }
        void arc(float x, float y, float r, const auto& path, unsigned rgb, float a) {
            const auto color = Color(rgb,a);
            ImVec2 last{x+r*path[0].x,y+r*path[0].y};
            for (size_t i = 1; i < path.size(); ++i) {
                const ImVec2 next{x+r*path[i].x,y+r*path[i].y};
                FUCK::DrawLine(last,next,color,r*.25f);
                last = next;
            }
        }
    };

    class Tool final : public FUCK::ITool {
    public:
        const char* Name() const override { return Localize(displayName); }
        static constexpr auto provider = "Menu: FLICK";
        void title(Page page) { heading(pages[static_cast<size_t>(page)]); }
        bool saveButton() { return button("Save settings"); }
        bool choice(const char* s, bool active) {
            if (active) { text(s); return false; }
            return button(s);
        }
        float width() { return FUCK::GetContentRegionAvail().x; }
        float em() { return FUCK::GetTextLineHeight(); }
        bool room(float n) { return !TranslatedMenu() && width() >= n*em(); }
        void across(float n) { FUCK::SameLine(n*em()); }
        void indent(float n) { FUCK::Dummy({n*em(),0}); FUCK::SameLine(0,0); }
        void text(const char* s) { FUCK::TextWrapped("%s",Localize(s)); }
        void status(const char* label, bool present, const char* yes, const char* no) {
            const bool wide = room(26);
            text(label);
            if (wide) across(14);
            if (present) FUCK::TextColored({.66f,.80f,.65f,1.f},"%s",Localize(yes));
            else FUCK::TextColored({.73f,.75f,.78f,1.f},"%s",Localize(no));
        }
        void note(const char* s) {
            FUCK::Dummy({0,.25f*em()});
            FUCK::PushTextWrapPos();
            FUCK::TextColored({.79f,.80f,.82f,1.f},"%s",Localize(s));
            FUCK::PopTextWrapPos();
            FUCK::Dummy({0,.5f*em()});
        }
        void warning(const char* s) {
            FUCK::PushTextWrapPos();
            FUCK::TextColored({1.f,.88f,.2f,1.f},"%s",Localize(s));
            FUCK::PopTextWrapPos();
        }
        void check(const char* s, bool* b) { FUCK::Checkbox(Localize(s,true),b); }
        void heading(const char* s) { FUCK::SeparatorText(Localize(s)); }
        void same() { FUCK::SameLine(); }
        void tip(const char* s) { if (FUCK::IsItemHovered()) FUCK::SetTooltip(Localize(s)); }
        void slider(const char* s, float* p, float min, float max, const char* fmt) {
            const auto* label = Localize(s,true);
            if (TranslatedMenu()) { text(s); label = std::strstr(label,"###"); }
            FUCK::SetNextItemWidth(TranslatedMenu() ? -1.f : -7*em());
            FUCK::SliderFloat(label ? label : s,p,min,max,fmt);
            *p = std::clamp(*p,min,max);
        }
        bool color(const char* s, float* rgb) { return FUCK::ColorEdit3(Localize(s,true),rgb); }
        void preview(const Settings& cfg, int stage) {
            const auto pos = FUCK::GetCursorScreenPos();
            const float w = std::min(360.f,width());
            if (w<90) return;
            FUCK::Dummy({w,60});
            Preview(FlickCanvas{},cfg,pos.x,pos.y,w,stage);
        }
        void placement(const Settings& cfg, bool boss) {
            const float w = std::min(420.f,width());
            if (w<90) return;
            const auto pos = FUCK::GetCursorScreenPos();
            FUCK::Dummy({w,boss ? 136.f : 104.f});
            PlacementPreview(FlickCanvas{},cfg,boss,pos.x,pos.y,w);
        }
        bool button(const char* s) { return FUCK::Button(Localize(s,true)); }
        void Draw() override {
            if (!FUCK::BeginTabBar("A99ROPages")) return;
            for (size_t i=0; i<std::size(pages); ++i) {
                if (!FUCK::BeginTabItem(Localize(pages[i],true))) continue;
                Menu(*this,static_cast<Page>(i));
                FUCK::EndTabItem();
            }
            FUCK::EndTabBar();
        }
        void RenderOverlay() override
        {
            if (!activeHUD || McpOpen() || FUCK::IsMenuOpen()) return;
            const auto size = FUCK::GetDisplaySize();
            Render(size.x, size.y, FlickCanvas{});
        }
    };
    bool StartFlick()
    {
        if (!GetModuleHandleW(L"FUCK.dll") || !FUCK::Connect("A99RO")) return false;
        static Tool tool;
        FUCK::RegisterTool(&tool);
        return true;
    }
}