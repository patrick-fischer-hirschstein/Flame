//
// Created by DiaLight on 4/6/2025.
//

#ifndef SCREEN_RESOLUTION_H
#define SCREEN_RESOLUTION_H

#include <cstdint>
#include <utility>
#include <vector>

namespace patch::screen_resolution {

    extern bool enabled;
    void init();

    void patchMenuWindowResolution(uint32_t &width, uint32_t &height);
    // flame:menu-res is set
    bool hasMenuResolution();
    void patchGameWindowResolution();

    // resolutions flame is configured to use (flame:menu-res, flame:game-res, dk2 video settings)
    std::vector<std::pair<uint32_t, uint32_t>> getRequestedResolutions();

    // game resolution forced by flame:game-res. keeps width and height if it is not set
    bool getGameResolution(uint32_t &width, uint32_t &height);
    // stores the game resolution in flame:game-res
    void setGameResolution(uint32_t width, uint32_t height);

}

#include <Windows.h>

#endif //SCREEN_RESOLUTION_H
