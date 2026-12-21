#include "PCH.h"
#include "Overlay.h"
#include <FLICK/FUCK_API.h>

namespace A99RO {
    class Tool final : public FUCK::ITool {
    public:
        const char* Name() const override { return "AGGRO"; }
        void text(const char* s) { FUCK::Text("%s",s); }
        void check(const char* s, bool* b) { FUCK::Checkbox(s,b); }
        void slider(const char* s, float* p, float min, float max) { FUCK::SliderFloat(s,p,min,max,"%.2f"); }
        bool button(const char* s) { return FUCK::Button(s); }
        void Draw() override { Menu(*this); }
        void RenderOverlay() override
        {
            const auto size = FUCK::GetDisplaySize();
            Render(size.x, size.y, [](float x, float y, float u, float v, float thickness, unsigned rgb, float a) {
                FUCK::DrawLine({x,y},{u,v},{(rgb>>16)/255.f, ((rgb>>8)&255)/255.f, (rgb&255)/255.f, a},thickness);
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