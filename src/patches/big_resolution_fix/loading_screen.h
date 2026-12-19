//
// Loading screen for resolutions the game has no picture for
//

#ifndef FLAME_LOADING_SCREEN_H
#define FLAME_LOADING_SCREEN_H

#include <cstdint>

namespace patch::loading_screen {

    // The part of the screen that shows the loading screen
    struct View {
        int x;
        int y;
        int width;
        int height;
    };

    // the game has a picture in the size of the screen (or none at all): the view is the screen
    void setFullScreen(uint32_t screenWidth, uint32_t screenHeight);
    // The game has pictures for 400x300 .. 1600x1200 only. Picks the picture to show on a screen
    // of another size, it is scaled to the biggest 4:3 part of the screen (the view).
    // index: 0.. for the next best picture if one is missing. false: no more pictures
    bool pickPicture(uint32_t screenWidth, uint32_t screenHeight, int index, uint32_t &width, uint32_t &height);
    // the picked picture is shown
    void setScaled(uint32_t screenWidth, uint32_t screenHeight);

    View getView();
    bool isScaled();
    // converts a place of the 640x480 loading screen to the screen, if the picture is scaled
    void mapRect(long *rect);

}

#endif // FLAME_LOADING_SCREEN_H
