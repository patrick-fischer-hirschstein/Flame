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
    // and gives the rows of the ingame options menus more room
    void patchGameLayout(dk2::WindowCfg **windows);

    // the screen is wider than 4:3: lengths that the game takes with the x scale are too long
    bool isWideScreen(uint32_t screenWidth, uint32_t screenHeight);

    // pixels to move the icon of a menu entry down, so that its upper edge is in a line with
    // the capital letters of the entry. 0 for entries of one line
    // boxHeight: height of the text line of the entry in pixels
    int menuIconOffsetY(int boxHeight);

    // called with the layout of the ingame GUI before its windows are created for a level
    void onGameLayout(dk2::WindowCfg **windows, uint32_t screenWidth, uint32_t screenHeight);

    // called when the ingame GUI is created for a level
    void onGameGuiInit(uint32_t screenWidth, uint32_t screenHeight);

    // x of an edge of a button of the minimap window in HUD units, so that the button keeps its
    // place in the frame of the minimap. unchanged up to 4:3
    int minimapButtonX(int units, uint32_t screenWidth, uint32_t screenHeight);

    // makes the sector that shows the progress of an icon as high as the icon.
    // called with the vertices (x, y, u, v) of every 2D mesh and the place of the return address
    void fitButtonSector(
        float *vertices, int count, void **returnAddress, uint32_t screenWidth, uint32_t screenHeight);

    // horizontal distance of a mouse position to the center of the minimap, in HUD units as
    // the game expects it. false: use the calculation of the game
    bool minimapClickOffsetX(int mouseX, uint32_t screenWidth, uint32_t screenHeight, int &offsetX);

    // called when the game selects an ingame font
    // baseSize: size at 640x480 (10, 14, 18), size: selected size for the current screen
    void onIngameFontSelected(uint32_t baseSize, uint32_t size);

}

#endif //FLAME_HUD_FIXES_H
