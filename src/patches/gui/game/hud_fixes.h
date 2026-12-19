//
// Fixes of the ingame HUD numbers for high and wide resolutions
//

#ifndef FLAME_HUD_FIXES_H
#define FLAME_HUD_FIXES_H

#include <cstdint>

namespace dk2 {
    struct WindowCfg;
}

namespace patch::hud_fixes {

    extern bool enabled;

    // flame:hires:hud-fixes
    bool isEnabled();

    // redirects the titles of the ingame menus to a render function
    // that moves them out of the heart button on wide screens
    void patchGameLayout(dk2::WindowCfg **windows);

    // called when the game selects an ingame font
    // baseSize: size at 640x480 (10, 14, 18), size: selected size for the current screen
    void onIngameFontSelected(uint32_t baseSize, uint32_t size);

}

#endif //FLAME_HUD_FIXES_H
