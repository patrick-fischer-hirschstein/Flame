//
// Loading screen for resolutions the game has no picture for
//

#include "loading_screen.h"

namespace {

    patch::loading_screen::View view {0, 0, 640, 480};
    bool scaled = false;

    // 4:3 pictures of FrontEnd.WAD: LoadingScreen\LoadingScreen<w>x<h>
    constexpr uint32_t pictures[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1600, 1200}};
    constexpr int picturesCount = sizeof(pictures) / sizeof(pictures[0]);

    patch::loading_screen::View calcView(uint32_t screenWidth, uint32_t screenHeight) {
        patch::loading_screen::View result;
        if ((uint64_t) screenWidth * 480 >= (uint64_t) screenHeight * 640) {
            result.height = (int) screenHeight;
            result.width = (int) ((uint64_t) screenHeight * 640 / 480);
        } else {
            result.width = (int) screenWidth;
            result.height = (int) ((uint64_t) screenWidth * 480 / 640);
        }
        result.x = ((int) screenWidth - result.width) / 2;
        result.y = ((int) screenHeight - result.height) / 2;
        return result;
    }

}

void patch::loading_screen::setFullScreen(uint32_t screenWidth, uint32_t screenHeight) {
    view = {0, 0, (int) screenWidth, (int) screenHeight};
    scaled = false;
}

bool patch::loading_screen::pickPicture(
    uint32_t screenWidth, uint32_t screenHeight, int index, uint32_t &width, uint32_t &height
) {
    if (index < 0 || index >= picturesCount) return false;
    if (screenWidth < 320 || screenHeight < 240) return false;
    View target = calcView(screenWidth, screenHeight);
    // the smallest picture that is not smaller than the view, then the bigger ones, then the
    // smaller ones from big to small
    int first = picturesCount - 1;
    for (int i = 0; i < picturesCount; ++i) {
        if ((int) pictures[i][1] < target.height) continue;
        first = i;
        break;
    }
    int pick = first + index;
    if (pick >= picturesCount) pick = first - 1 - (pick - picturesCount);
    if (pick < 0) return false;
    width = pictures[pick][0];
    height = pictures[pick][1];
    return true;
}

void patch::loading_screen::setScaled(uint32_t screenWidth, uint32_t screenHeight) {
    view = calcView(screenWidth, screenHeight);
    scaled = true;
}

patch::loading_screen::View patch::loading_screen::getView() { return view; }

bool patch::loading_screen::isScaled() { return scaled; }

void patch::loading_screen::mapRect(long *rect) {
    if (!scaled) return;
    rect[0] = view.x + rect[0] * view.width / 640;
    rect[1] = view.y + rect[1] * view.height / 480;
    rect[2] = view.x + rect[2] * view.width / 640;
    rect[3] = view.y + rect[3] * view.height / 480;
}
