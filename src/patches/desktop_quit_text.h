//
// "Quit to Desktop" instead of "Quit to Windows" in the end game menu
//

#ifndef FLAME_DESKTOP_QUIT_TEXT_H
#define FLAME_DESKTOP_QUIT_TEXT_H

#include <cstdint>

namespace dk2 {
    struct MyMbStringList;
}

namespace patch::desktop_quit_text {

    // The text that is shown in place of the text `id` of Text.str. NULL: the text is not replaced
    uint8_t *replace(dk2::MyMbStringList *texts, uint32_t id);

}

#endif // FLAME_DESKTOP_QUIT_TEXT_H
