#include "PCH.h"
#include "Overlay.h"
#include <FLICK/FUCK_API.h>

namespace A99RO {
    class Tool final : public FUCK::ITool {
    public:
        const char* Name() const override { return "AGGRO"; }
        void text(const char* s) { FUCK::Text("%s",s); }
        void check(const char* s, bool* b) { FUCK::Checkbox(s,b); }
        void heading(const char* s) { FUCK::SeparatorText(s); }
        void same() { FUCK::SameLine(); }
        void tip(const char* s) { if (FUCK::IsItemHovered()) FUCK::SetTooltip(s); }
        void slider(const char* s, float* p, float min, float max, const char* fmt) {
            FUCK::SetNextItemWidth(-110.f);
            FUCK::SliderFloat(s,p,min,max,fmt);
        }
        bool button(const char* s) { return FUCK::Button(s); }
        void Draw() override { Menu(*this); }
        void RenderOverlay() override
        {
            if (!activeHUD) return;
            const auto size = FUCK::GetDisplaySize();
            Render(size.x, size.y, [](float x, float y, float radius, float thickness, unsigned rgb, float a) {
                const ImVec4 color{(rgb>>16)/255.f, ((rgb>>8)&255)/255.f, (rgb&255)/255.f, a};
                if (thickness > 0) FUCK::DrawCircle({x,y},radius,color,24,thickness);
                else FUCK::DrawCircleFilled({x,y},radius,color,12);
            });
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