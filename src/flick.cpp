#include "PCH.h"
#include "Overlay.h"
#include <FLICK/FUCK_API.h>

namespace A99RO {
    struct FlickCanvas {
        static ImVec4 Color(unsigned rgb, float a) {
            return {((rgb>>16)&255)/255.f, ((rgb>>8)&255)/255.f, (rgb&255)/255.f, a};
        }
        void operator()(float x, float y, float r, float thickness, unsigned rgb, float a) {
            if (thickness > 0) FUCK::DrawCircle({x,y},r,Color(rgb,a),24,thickness);
            else FUCK::DrawCircleFilled({x,y},r,Color(rgb,a),12);
        }
        void arc(float x, float y, float r, const Arc& path, unsigned rgb, float a) {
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
        const char* Name() const override { return displayName; }
        void text(const char* s) { FUCK::Text("%s",s); }
        void warning(const char* s) { FUCK::TextColored({1.f,.88f,.2f,1.f},"%s",s); }
        void check(const char* s, bool* b) { FUCK::Checkbox(s,b); }
        void heading(const char* s) { FUCK::SeparatorText(s); }
        void same() { FUCK::SameLine(); }
        void tip(const char* s) { if (FUCK::IsItemHovered()) FUCK::SetTooltip(s); }
        void slider(const char* s, float* p, float min, float max, const char* fmt) {
            FUCK::SetNextItemWidth(-110.f);
            FUCK::SliderFloat(s,p,min,max,fmt);
            *p = std::clamp(*p,min,max);
        }
        bool color(const char* s, float* rgb) { return FUCK::ColorEdit3(s,rgb); }
        void preview(const Settings& cfg) {
            const auto pos = FUCK::GetCursorScreenPos();
            FUCK::Dummy({288,64});
            Preview(FlickCanvas{},cfg,pos.x,pos.y);
        }
        bool button(const char* s) { return FUCK::Button(s); }
        void Draw() override {
            if (!FUCK::BeginTabBar("A99ROPages")) return;
            for (size_t i=0; i<std::size(pages); ++i) {
                if (!FUCK::BeginTabItem(pages[i])) continue;
                Menu(*this,static_cast<Page>(i));
                FUCK::EndTabItem();
            }
            FUCK::EndTabBar();
        }
        void RenderOverlay() override
        {
            if (!activeHUD || McpOpen()) return;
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