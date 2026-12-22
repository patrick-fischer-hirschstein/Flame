//
// Escape key in the main menu: one level back, leaves the game in the top menu
//

#ifndef FLAME_MENU_ESCAPE_H
#define FLAME_MENU_ESCAPE_H

namespace dk2 {
    struct CFrontEndComponent;
}

namespace patch::menu_escape {

    // the loop of the main menu starts
    void onLoopStart();

    // a key got pressed or released in the main menu
    void onKey(int keyCode, bool isPressed, dk2::CFrontEndComponent *frontEnd);

    // once per iteration of the loop, after the inputs are processed
    void tick(dk2::CFrontEndComponent *frontEnd);

}

#endif //FLAME_MENU_ESCAPE_H
