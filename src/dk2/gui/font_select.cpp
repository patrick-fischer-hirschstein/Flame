//
// Ingame font selection by screen size
//
#include "dk2_functions.h"
#include "dk2_globals.h"
#include "dk2/MyLangObj.h"
#include "dk2/resources/res_idx/ResIdxMap.h"
#include "patches/big_resolution_fix/hires_font.h"
#include "patches/gui/game/hud_fixes.h"


namespace {

    // resource ids of Data/Text/Default/FONT_INGAME<n>.bf4 in residx.dat
    struct IngameFont {
        uint32_t size;
        int resId;
        bool original;  // reachable in the original game
    };
    constexpr IngameFont ingameFonts[] = {
        {6, 1092, true},  // FONT_INGAME7.bf4
        {8, 1093, true},  // FONT_INGAME8.bf4
        {10, 1095, true},
        {12, 1096, true},
        {14, 1097, true},
        {16, 1098, true},
        {18, 1099, true},
        {20, 1100, true},
        {22, 1101, true},
        {24, 1102, true},
        {26, 1103, false},
        {28, 1104, false},
        {36, 1105, false},
        {48, 1106, false},
    };
    constexpr int defaultFontResId = 1096;  // FONT_INGAME12.bf4
    constexpr uint32_t defaultFontSize = 12;
    constexpr int ResType_Font = 4;

    const IngameFont *findIngameFont(uint32_t size) {
        for (const auto &font : ingameFonts) {
            if (font.size == size) return &font;
        }
        return nullptr;
    }

    bool isFontResource(int resId) {
        dk2::ResIdxMap *index = dk2::MyLangObj_lang_instance.resourceIndex;
        if (index == nullptr) return false;
        dk2::ResIdxMapEntry *entry = index->getResourceByIndex(resId);
        return dk2::ResIdxMapEntry_getTextType(entry) == ResType_Font;
    }

    // nullptr: default font
    const IngameFont *selectIngameFont(uint32_t size, uint32_t width) {
        uint32_t baseSize = size;
        switch (width) {
        case 400: size -= size > 10 ? 4 : 2; break;
        case 512: size -= 2; break;
        case 800: size += 2; break;
        case 1024: size += 4; break;
        default: break;
        }
        if (patch::hires_font::enabled) {
            uint32_t scaled = patch::hires_font::scaleFontSize(baseSize, width, dk2::MyWindow_instance.dwHeight);
            // the bigger fonts are not used by the original game: be sure the language has them
            for (; scaled >= 10 && scaled != size; scaled -= 2) {
                const IngameFont *font = findIngameFont(scaled);
                if (font == nullptr) continue;
                if (!isFontResource(font->resId)) continue;
                return font;
            }
        }
        const IngameFont *font = findIngameFont(size);
        if (font == nullptr || !font->original) return nullptr;
        return font;
    }

}

int __cdecl dk2::widthToFontId(uint32_t size, uint32_t width) {
    const IngameFont *font = selectIngameFont(size, width);
    patch::hud_fixes::onIngameFontSelected(size, font != nullptr ? font->size : defaultFontSize);
    return font != nullptr ? font->resId : defaultFontResId;
}
