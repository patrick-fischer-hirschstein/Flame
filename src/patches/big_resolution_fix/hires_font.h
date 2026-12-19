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

    // baseSize: ingame font size of 640x480 (10, 14 or 18)
    // returns the font size to load for this screen or 0 to keep the choice of the game
    uint32_t scaleFontSize(uint32_t baseSize, uint32_t screenWidth, uint32_t screenHeight);

}

#endif // FLAME_HIRES_FONT_H
