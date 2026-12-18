//
// Bigger ingame fonts for high resolutions.
// Idea ported from dk2hires (fontfix.c) by TheMorpheus407, MIT license
// https://github.com/TheMorpheus407/dk2hires
//
// The ingame fonts are bitmap files Data/Text/Default/FONT_INGAME<n>.bf4.
// The game picks the sizes by screen width only for 400, 512, 800 and 1024 pixels
// (see dk2::widthToFontId). Any other width gets the 640x480 sizes 10/14/18, so at 4K the
// info line and the menu captions are ~12-14 pixels high.
//
// Fix: above the reference height the chosen size is multiplied by
// screen height / reference height and rounded up to the next existing font size.
// The font file brings its own metrics, the layout keeps calculating with them.
//
// dk2hires does this by redirecting the file name in CreateFileA. Here it is done one level
// higher, at the place where the game selects the font resource id, so the resource cache
// of the game keeps holding the right font per id.
//

#include "hires_font.h"
#include <iterator>
#include <tools/flame_config.h>


bool patch::hires_font::enabled = true;

namespace {

    flame_config::define_flame_option<int> o_fontRefHeight(
        "flame:hires:font-ref-height", flame_config::OG_Config,
        "High resolution font fix\n"
        "Above this screen height the ingame fonts are scaled by <screen height> / <ref-height>\n"
        "and rounded up to the next existing font size\n"
        "1080 doubles the fonts at 3840x2160. 0 disables the fix\n",
        1080
    );

    // sizes of the existing FONT_INGAME<n>.bf4 files the scaled size may snap to
    constexpr uint32_t sizes[] = {10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48};

}

uint32_t patch::hires_font::scaleFontSize(uint32_t size, uint32_t screenHeight) {
    if (!enabled) return size;
    int refValue = *o_fontRefHeight;
    if (refValue <= 0) return size;
    auto ref = (uint32_t) refValue;
    if (screenHeight <= ref) return size;
    uint32_t want = (size * screenHeight + ref / 2) / ref;
    for (uint32_t s : sizes) {
        if (s >= want) return s;
    }
    return sizes[std::size(sizes) - 1];
}
