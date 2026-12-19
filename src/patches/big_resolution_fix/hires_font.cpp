//
// Bigger ingame fonts for high resolutions.
// Idea ported from dk2hires (fontfix.c) by TheMorpheus407, MIT license
// https://github.com/TheMorpheus407/dk2hires
//
// The ingame fonts are bitmap files Data/Text/Default/FONT_INGAME<n>.bf4.
// The game loads three of them: 10/14/18 at 640x480 and bigger ones for the screen widths
// 800 (+2) and 1024 (+4) (see dk2::widthToFontId). Any other width gets the 640x480 sizes
// again, although the HUD and the menus are scaled with the screen. At 1920x1080 the info line
// and the menu captions are half as big as at 1024x768, at 4K a quarter.
//
// Fix: every resolution that the original game does not know gets the sizes of 1024x768
// multiplied by screen height / 768, snapped to the nearest existing font size.
// The font file brings its own metrics, the layout keeps calculating with them.
//
// dk2hires does this by redirecting the file name in CreateFileA. Here it is done one level
// higher, at the place where the game selects the font resource id, so the resource cache
// of the game keeps holding the right font per id.
//

#include "hires_font.h"
#include <cstdint>
#include <tools/flame_config.h>


bool patch::hires_font::enabled = true;

namespace {

    flame_config::define_flame_option<int> o_fontScale(
        "flame:hires:font-scale", flame_config::OG_Config,
        "High resolution font fix\n"
        "The game enlarges the ingame fonts with the resolution only up to 1024x768\n"
        "With the fix all other resolutions get the fonts of 1024x768 scaled with the screen height,\n"
        "snapped to the nearest existing font size\n"
        "100 keeps the proportions of 1024x768, bigger values enlarge the fonts. 0 disables the fix\n",
        100
    );

    // sizes of the existing FONT_INGAME<n>.bf4 files the scaled size may snap to
    constexpr uint32_t sizes[] = {10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48};

    constexpr uint32_t refHeight = 768;
    constexpr uint32_t refSizeBonus = 4;  // 1024x768 sizes are the 640x480 sizes + 4

    bool isOriginalWidth(uint32_t width) {
        return width == 400 || width == 512 || width == 640 || width == 800 || width == 1024;
    }

}

uint32_t patch::hires_font::scaleFontSize(uint32_t baseSize, uint32_t screenWidth, uint32_t screenHeight) {
    if (!enabled) return 0;
    int percent = *o_fontScale;
    if (percent <= 0) return 0;
    if (percent > 400) percent = 400;
    if (isOriginalWidth(screenWidth) && screenHeight <= refHeight) return 0;
    uint64_t num = (uint64_t) (baseSize + refSizeBonus) * screenHeight * (uint32_t) percent;
    uint64_t den = (uint64_t) refHeight * 100;
    uint32_t best = sizes[0];
    uint64_t bestDiff = UINT64_MAX;
    for (uint32_t s : sizes) {
        uint64_t scaled = (uint64_t) s * den;
        uint64_t diff = scaled > num ? scaled - num : num - scaled;
        if (diff < bestDiff) {
            bestDiff = diff;
            best = s;
        }
    }
    return best;
}
