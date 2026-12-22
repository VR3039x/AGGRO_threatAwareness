#include "PCH.h"
#include "Overlay.h"
#include <SKSEMCP/SKSEMenuFramework.hpp>

namespace A99RO {
    namespace I = ImGuiMCP;
    struct SMF {
        void text(const char* s) { I::TextUnformatted(s); }
        void check(const char* s, bool* b) { I::Checkbox(s,b); }
        void heading(const char* s) { I::SeparatorText(s); }
        void same() { I::SameLine(); }
        void tip(const char* s) { if (I::IsItemHovered()) I::SetTooltip("%s",s); }
        void slider(const char* s, float* p, float min, float max, const char* fmt) {
            I::SetNextItemWidth(-110.f);
            I::SliderFloat(s,p,min,max,fmt);
        }
        bool button(const char* s) { return I::Button(s); }
    };

    static void __stdcall Draw()
    {
        if (!activeHUD) return;
        const auto size = I::GetIO()->DisplaySize;
        auto* draw = I::GetForegroundDrawList();
        if (!draw) return;
        static auto ring = GetMenuFrameworkFunction<decltype(&I::ImDrawListManager::AddCircle)>("ImDrawList_AddCircle");
        static auto dot = GetMenuFrameworkFunction<decltype(&I::ImDrawListManager::AddCircleFilled)>("ImDrawList_AddCircleFilled");
        Render(size.x, size.y, [draw](float x, float y, float radius, float thickness, unsigned rgb, float a) {
            const unsigned col = (unsigned(a*255)<<24) | ((rgb&255)<<16) | (rgb&0xff00) | (rgb>>16);
            if (thickness > 0) ring(draw,{x,y},radius,col,24,thickness);
            else dot(draw,{x,y},radius,col,12);
        });
    }

    bool StartSMF()
    {
        auto mod = GetMenuFrameworkModule();
        if (!mod) return false;
        for (auto name : {"RegisterHudElement","AddSectionItem","igGetIO","igGetForegroundDrawList_Nil",
                          "igSeparatorText","igSameLine","igSetNextItemWidth","igIsItemHovered","igSetTooltipV",
                          "ImDrawList_AddCircle","ImDrawList_AddCircleFilled","igTextUnformatted","igCheckbox","igSliderFloat","igButton"}) {
            if (!GetProcAddress(mod, name)) {
                SKSE::log::warn("SMF missing {}", name);
                return false;
            }
        }
        SKSEMenuFramework::SetSection("AGGRO");
        SKSEMenuFramework::AddSectionItem("Threat Awareness", [] { Menu(SMF{}); });
        static auto* const element = SKSEMenuFramework::AddHudElement(Draw);
        return element != nullptr;
    }
}