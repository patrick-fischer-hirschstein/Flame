//
// Texts of Data/Text/Default/Text.str
//
#include "dk2/text/textmap/MyMbStringList.h"
#include "dk2_functions.h"
#include "dk2_globals.h"
#include "patches/desktop_quit_text.h"


uint8_t *__cdecl dk2::MyMbStringList_idx1091_getMbString(uint32_t id) {
    if (uint8_t *text = patch::desktop_quit_text::replace(g_pMyMbStringList_idx1091, id)) return text;
    return (uint8_t *) g_pMyMbStringList_idx1091->getString(id);
}
