#pragma once

namespace A99RO {
    void LoadLanguage();
    bool TranslatedMenu();
    using GlyphProbe = bool (*)(unsigned);
    const char* Localize(const char* source, bool widget = false, GlyphProbe glyph = nullptr);
}