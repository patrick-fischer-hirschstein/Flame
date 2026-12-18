//
// Bigger ingame fonts for high resolutions.
// Idea ported from dk2hires (fontfix.c) by TheMorpheus407, MIT license
// https://github.com/TheMorpheus407/dk2hires
//

#ifndef FLAME_HIRES_FONT_H
#define FLAME_HIRES_FONT_H

#include <cstdint>

namespace patch::hires_font {

    extern bool enabled;

    // size: ingame font size chosen by the game for the current screen width
    // returns the font size to load instead
    uint32_t scaleFontSize(uint32_t size, uint32_t screenHeight);

}

#endif // FLAME_HIRES_FONT_H
