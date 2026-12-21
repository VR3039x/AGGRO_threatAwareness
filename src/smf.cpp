#include "PCH.h"
#include "Overlay.h"
#include <SKSEMCP/SKSEMenuFramework.hpp>

namespace A99RO {
    namespace I = ImGuiMCP;
    struct SMF {
        void text(const char* s) { I::TextUnformatted(s); }
        void check(const char* s, bool* b) { I::Checkbox(s,b); }
        void slider(const char* s, float* p, float min, float max) { I::SliderFloat(s,p,min,max,"%.2f"); }
        bool button(const char* s) { return I::Button(s); }
    };

    static void __stdcall Draw()
    {
        const auto size = I::GetIO()->DisplaySize;
        auto* draw = I::GetForegroundDrawList();
        if (!draw) return;
        // Cache the function: the SDK wrapper looks up the export on every line.
        static auto add = GetMenuFrameworkFunction<decltype(&I::ImDrawListManager::AddLine)>("ImDrawList_AddLine");
        Render(size.x, size.y, [draw](float x, float y, float u, float v, float thickness, unsigned rgb, float a) {
            const unsigned col = (unsigned(a*255)<<24) | ((rgb&255)<<16) | (rgb&0xff00) | (rgb>>16);
            add(draw,{x,y},{u,v},col,thickness);
        });
    }

    bool StartSMF()
    {
        auto mod = GetMenuFrameworkModule();
        if (!mod) return false;
        for (auto name : {"RegisterHudElement","AddSectionItem","igGetIO","igGetForegroundDrawList_Nil",
                          "ImDrawList_AddLine","igTextUnformatted","igCheckbox","igSliderFloat","igButton"}) {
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