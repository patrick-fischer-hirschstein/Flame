//
// Keyboard / screen edge scroll speed of the game camera
//
#include "scroll_speed.h"

#include <cstdint>
#include <tools/flame_config.h>

bool patch::scroll_speed::enabled = true;

namespace {

    flame_config::define_flame_option<int> o_scrollSpeed(
        "flame:scroll-speed", flame_config::OG_Config,
        "Speed of scrolling the map with the keyboard and the screen edges in percent\n"
        "The game moves the camera by a fixed step per frame, so at 60 fps the map scrolls quite fast\n"
        "This factor is applied on top of the scroll speed slider of the game options\n"
        "100 is the original speed. allowed values: 10..400\n",
        100
    );

}

int patch::scroll_speed::scale(int distance) {
    if (!enabled) return distance;
    int percent = *o_scrollSpeed;
    if (percent == 100 || percent <= 0) return distance;
    if (percent < 10) percent = 10;
    if (percent > 400) percent = 400;
    return (int) ((int64_t) distance * percent / 100);
}
