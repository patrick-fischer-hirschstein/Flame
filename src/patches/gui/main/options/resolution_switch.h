//
// Extended list of game resolutions in Options -> Graphics of the main menu
//

#ifndef FLAME_RESOLUTION_SWITCH_H
#define FLAME_RESOLUTION_SWITCH_H

#include <cstdint>
#include <utility>
#include <vector>

namespace dk2 {
    struct CFrontEndComponent;
    struct RenderButtonTextInfo;
}

namespace patch::resolution_switch {

    extern bool enabled;

    // resolutions offered additionally to the original ones
    // (640x480, 800x600, 1024x768, 1280x1024, 1600x1200)
    const std::vector<std::pair<uint32_t, uint32_t>> &getExtraResolutions();

    // appends the texts of the extra resolutions to the prerender list of the resolution button
    // firstSlot is the prerender slot of infos[0]. returns the new count
    int appendButtonTexts(dk2::RenderButtonTextInfo *infos, int count, int maxCount, int firstSlot);

    void onGraphicsOptionsOpen(dk2::CFrontEndComponent *front);
    void onGraphicsOptionsApply(dk2::CFrontEndComponent *front);

    void __cdecl handleLeftClick(int btnId, int slot, dk2::CFrontEndComponent *front);
    void __cdecl handleRightClick(int btnId, int slot, dk2::CFrontEndComponent *front);

}

#endif //FLAME_RESOLUTION_SWITCH_H
