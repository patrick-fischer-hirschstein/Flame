//
// The game closes the sound mixer when the screen is made anew (every return from the desktop) and opens it again
// afterwards, but never looks whether that worked. One failure left the game silent until the next start.
//

#ifndef FLAME_REOPEN_SOUND_H
#define FLAME_REOPEN_SOUND_H

namespace patch::reopen_sound {

    // opens the mixer again after the screen was made anew
    void open();

    // called for every frame: repeats a failed opening every two seconds
    void tick();

}

#endif //FLAME_REOPEN_SOUND_H
