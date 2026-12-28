#include "PCH.h"
#include "Language.h"
#include <SimpleIni.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <string>
// Expose SDK declarations only; resolve the optional Windows API at runtime.
#pragma push_macro("NTDDI_VERSION")
#undef NTDDI_VERSION
#define NTDDI_VERSION NTDDI_WIN10_RS5
#include <icu.h>
#pragma pop_macro("NTDDI_VERSION")

namespace A99RO {
    namespace {
        struct Label {
            std::string text, widget, fallbackWidget;
            std::wstring glyphs;
        };
        std::map<std::string, Label, std::less<>> labels;
        bool translated{};

        std::string LanguageName(std::string name)
        {
            if (name.empty() || name.size() > 48 || name.find_first_not_of(
                "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_- ") != std::string::npos) return {};
            std::string id;
            for (char c : name) if (c != '-' && c != '_' && c != ' ')
                id += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (id.empty() || id == "auto" || id == "default" || id == "system") return {};
            if (id == "con" || id == "prn" || id == "aux" || id == "nul" ||
                (id.size() == 4 && (id.starts_with("com") || id.starts_with("lpt")) && std::isdigit(id.back()))) return {};
            static constexpr std::pair<std::string_view, const char*> aliases[]{
                {"en", "English"}, {"fr", "French"}, {"de", "German"}, {"it", "Italian"},
                {"es", "Spanish"}, {"pl", "Polish"}, {"ru", "Russian"}, {"ar", "Arabic"},
                {"ja", "Japanese"}, {"jp", "Japanese"}, {"ko", "Korean"}, {"kr", "Korean"},
                {"pt", "Portuguese"}, {"ptbr", "Portuguese"}, {"brazilian", "Portuguese"},
                {"brazilianportuguese", "Portuguese"}, {"portuguesebrazil", "Portuguese"},
                {"zh", "ChineseSimplified"}, {"zhcn", "ChineseSimplified"}, {"zhhans", "ChineseSimplified"},
                {"chinese", "ChineseSimplified"}, {"schinese", "ChineseSimplified"}, {"chs", "ChineseSimplified"},
                {"simplifiedchinese", "ChineseSimplified"}, {"chinesesimplified", "ChineseSimplified"},
                {"zhtw", "ChineseTraditional"}, {"zhhant", "ChineseTraditional"}, {"cht", "ChineseTraditional"},
                {"tchinese", "ChineseTraditional"}, {"traditionalchinese", "ChineseTraditional"},
                {"chinesetraditional", "ChineseTraditional"}
            };
            for (auto [key, language] : aliases) if (key == id) return language;
            return name;
        }

        // shortcut: reorder whole labels until providers expose line breaks for per-line bidi.
        bool VisualOrder(std::wstring& line)
        {
            static const auto dll = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (!dll) return false;
            static auto open = reinterpret_cast<decltype(&ubidi_open)>(GetProcAddress(dll,"ubidi_open"));
            static auto close = reinterpret_cast<decltype(&ubidi_close)>(GetProcAddress(dll,"ubidi_close"));
            static auto shape = reinterpret_cast<decltype(&u_shapeArabic)>(GetProcAddress(dll,"u_shapeArabic"));
            static auto para = reinterpret_cast<decltype(&ubidi_setPara)>(GetProcAddress(dll,"ubidi_setPara"));
            static auto write = reinterpret_cast<decltype(&ubidi_writeReordered)>(GetProcAddress(dll,"ubidi_writeReordered"));
            if (!open || !close || !shape || !para || !write) return false;
            std::basic_string<UChar> input(line.begin(),line.end()), shaped(1024,0), output(1024,0);
            UErrorCode err = U_ZERO_ERROR;
            const auto count = shape(input.data(),int(input.size()),shaped.data(),int(shaped.size()),U_SHAPE_LETTERS_SHAPE,&err);
            if (U_FAILURE(err)) return false;
            auto* bidi = open();
            if (!bidi) return false;
            para(bidi,shaped.data(),count,1,nullptr,&err);
            const auto size = write(bidi,output.data(),int(output.size()),
                UBIDI_DO_MIRRORING | UBIDI_KEEP_BASE_COMBINING | UBIDI_REMOVE_BIDI_CONTROLS,&err);
            close(bidi);
            if (U_FAILURE(err) || size <= 0) return false;
            line.assign(output.begin(),output.begin()+size);
            return true;
        }

        bool Safe(std::string_view text)
        {
            // FLICK has fixed 1024-byte buffers and a single-argument tooltip API.
            return !text.empty() && text.size() < 1024 && text.find_first_of("%#\r\n") == text.npos;
        }

        Label Translate(const char* source, const char* key, std::string text)
        {
            const auto suffix = std::string("###A99RO.") + key;
            Label label{source, source + suffix, source + suffix, {}};
            if (!Safe(text)) return label;
            std::wstring wide(text.size(),0);
            const int n = MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),wide.data(),int(wide.size()));
            if (!n) return label;
            wide.resize(n);
            if (std::any_of(wide.begin(),wide.end(),[](wchar_t c){ return c >= 0x590 && c <= 0x8ff; })) {
                if (!VisualOrder(wide)) return label;
                text.resize(1024);
                const int bytes = WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),int(wide.size()),text.data(),int(text.size()),nullptr,nullptr);
                text.resize(bytes);
                if (!Safe(text)) return label;
            }
            for (auto c : wide) if (c > 127 && label.glyphs.find(c) == std::wstring::npos) label.glyphs += c;
            label.text = text;
            label.widget = text + suffix;
            return label;
        }
    }

    bool TranslatedMenu() { return translated; }

    void LoadLanguage()
    {
        CSimpleIniA settings(true), english(true), localized(true);
        std::string name;
        if (settings.LoadFile(L"Data\\SKSE\\Plugins\\A99RO.ini") >= 0)
            name = LanguageName(settings.GetValue("Interface","sLanguage",""));
        if (name.empty()) {
            if (auto* ini = RE::INISettingCollection::GetSingleton())
                if (auto* setting = ini->GetSetting("sLanguage:General"))
                    if (auto* value = setting->GetString()) name = LanguageName(value);
        }
        const std::string folder = "Data\\SKSE\\Plugins\\A99RO\\Languages\\";
        if (english.LoadFile((folder + "English.ini").c_str()) < 0) {
            SKSE::log::warn("Missing English menu catalog; using source labels");
            return;
        }
        if (name.empty() || _stricmp(name.c_str(),"english") == 0 || localized.LoadFile((folder + name + ".ini").c_str()) < 0) {
            localized.Reset();
            name = "English";
        }
        translated = name != "English";
        CSimpleIniA::TNamesDepend keys;
        english.GetAllKeys("Strings",keys);
        for (auto& entry : keys) {
            const auto* key = entry.pItem;
            const auto* source = english.GetValue("Strings",key,"");
            if (!Safe(source) || !Safe(key)) continue;
            const auto* text = localized.GetValue("Strings",key,"");
            // SMF uses slashes to separate section paths.
            constexpr std::string_view navigation[]{"Title","General","Appearance","Floating","Boss","Compatibility","Diagnostics"};
            if (strchr(text,'/') && std::ranges::find(navigation,key) != std::end(navigation)) text = "";
            labels.emplace(source,Translate(source,key,text));
        }
        SKSE::log::info("Menu language: {} ({} source labels)",name,labels.size());
    }

    const char* Localize(const char* source, bool widget, GlyphProbe glyph)
    {
        const auto it = labels.find(source);
        if (it == labels.end()) return source;
        const auto& label = it->second;
        if (glyph) for (auto c : label.glyphs) if (!glyph(c)) return widget ? label.fallbackWidget.c_str() : source;
        return widget ? label.widget.c_str() : label.text.c_str();
    }
}