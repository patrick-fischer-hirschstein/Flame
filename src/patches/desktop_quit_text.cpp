//
// "Quit to Desktop" instead of "Quit to Windows" in the end game menu
//
// The second entry of the end game menu (Esc -> Quit Game) is the text 13 of Text.str,
// "Quit to Windows(R)". The game does not have to run on Windows, and "desktop" is the usual
// word today. No game file is changed, the text is replaced when the game asks for it:
//  - languages with a text in the table below get that text
//  - every other language gets the text 14 of the game, "Quit to operating system", which the
//    game has in all its languages
//
#include "desktop_quit_text.h"

#include <cstring>
#include <dk2/text/textmap/MyMbStringList.h>
#include <dk2_functions.h>
#include <tools/flame_config.h>

namespace {

    flame_config::define_flame_option<bool> o_desktopQuitText(
        "flame:desktop-quit-text", flame_config::OG_Config,
        "End game menu: \"Quit to Desktop\" instead of \"Quit to Windows\"\n"
        "Languages without a text of their own show the text \"Quit to operating system\" of the game\n"
        "false: original text\n",
        true
    );

    constexpr uint32_t TextId_QuitToWindows = 13;
    constexpr uint32_t TextId_QuitToOperatingSystem = 14;

    // original: the text 13 of the language, by which the language is recognized
    struct QuitText {
        const wchar_t *original;
        const wchar_t *replacement;
    };
    // characters above 0x7F are written as escapes, so that the encoding of this file does not matter
    const QuitText quitTexts[] = {
        {L"Zur\xFC" L"ck zu Windows\xAE", L"Zur\xFC" L"ck zum Desktop"},  // German
    };

    // the texts of the game are strings of the indices of its characters (UniToMB.dat)
    bool toGameText(const wchar_t *text, uint8_t *buf, int size) {
        memset(buf, 0, size);
        return dk2::UniToMb_convert((wchar_t *) text, buf, size) != 0;
    }

    const char *resolvedFor = nullptr;  // text 13 of the game
    uint8_t *resolved = nullptr;
    uint8_t textBuf[64];

    uint8_t *resolve(dk2::MyMbStringList *texts, const char *original) {
        uint8_t expected[64];
        for (const auto &quitText : quitTexts) {
            if (!toGameText(quitText.original, expected, sizeof(expected))) continue;
            if (strcmp((const char *) expected, original) != 0) continue;
            if (!toGameText(quitText.replacement, textBuf, sizeof(textBuf))) continue;
            return textBuf;
        }
        return (uint8_t *) texts->getString(TextId_QuitToOperatingSystem);
    }

}

uint8_t *patch::desktop_quit_text::replace(dk2::MyMbStringList *texts, uint32_t id) {
    if (id != TextId_QuitToWindows || texts == nullptr || !*o_desktopQuitText) return nullptr;
    const char *original = texts->getString(TextId_QuitToWindows);
    if (original == nullptr) return nullptr;
    if (original != resolvedFor) {
        resolved = resolve(texts, original);
        resolvedFor = original;
    }
    return resolved;
}
