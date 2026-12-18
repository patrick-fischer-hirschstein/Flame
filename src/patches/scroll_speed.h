//
// Keyboard / screen edge scroll speed of the game camera
//

#ifndef FLAME_SCROLL_SPEED_H
#define FLAME_SCROLL_SPEED_H

namespace patch::scroll_speed {

    extern bool enabled;

    // scales a camera scroll step by flame:scroll-speed percent
    int scale(int distance);

}

#endif //FLAME_SCROLL_SPEED_H
