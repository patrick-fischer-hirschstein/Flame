//
// Escape key in the main menu: one level back, leaves the game in the top menu
//
#include "menu_escape.h"

#include <Windows.h>
#include <dk2/button/CClickButton.h>
#include <dk2/components/CFrontEndComponent.h>
#include <dk2/gui/CGuiManager.h>
#include <dk2/gui/CWindow.h>
#include <dk2/gui/main/main_layout.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include <tools/flame_config.h>

namespace {

    flame_config::define_flame_option<bool> o_menuEscape(
        "flame:menu-escape", flame_config::OG_Config,
        "Escape goes back one level in the main menu, like a click on the cross\n"
        "(or on the check mark if the menu has no cross)\n"
        "In the top menu it leaves the game without asking. The entry \"Quit\" still asks\n",
        true
    );

    constexpr DWORD StartDelayMs = 1500;  // Escape skips the title screen and the movies, too
    constexpr DWORD TypingDelayMs = 300;  // Escape ends the input of a text
    constexpr DWORD LoopGapMs = 1500;  // the loop was interrupted by a movie or by loading, not by a slow frame
    constexpr DWORD GapDelayMs = 300;

    constexpr int Command_LeaveGame = 111;  // of dk2::CButton_handleLeftClick_changeMenu

    DWORD g_ignoreUntil = 0;
    DWORD g_lastTick = 0;
    bool g_isDown = false;
    bool g_requested = false;

    void ignoreFor(DWORD now, DWORD ms) {
        if ((int) (now + ms - g_ignoreUntil) > 0) g_ignoreUntil = now + ms;
    }

    template<typename Fun>
    dk2::CButton *findButton(dk2::CWindow *window, Fun *renderFun) {
        for (dk2::CButton *btn = window->f66_buttons; btn; btn = btn->f78_next) {
            if (!btn->f5D_isVisible || btn->f49_leftClickHandler == nullptr) continue;
            if ((void *) btn->f24_renderFun == (void *) renderFun) return btn;
        }
        return nullptr;
    }

    // the same as a click with the mouse, see CClickButton::handleClick
    void click(dk2::CGuiManager &manager, dk2::CButton *btn, dk2::CFrontEndComponent *frontEnd) {
        uint32_t isPressed = btn->f3D__isPressed;
        int leftButton = manager.fC0;
        manager.fC0 = 1;
        btn->f3D__isPressed = 0;
        ((dk2::CClickButton *) btn)->handleClick((dk2::CDefaultPlayerInterface *) frontEnd);
        btn->f3D__isPressed = isPressed;
        manager.fC0 = leftButton;
        manager.pbtn_A0 = nullptr;
    }

    void goBack(dk2::CFrontEndComponent *frontEnd) {
        dk2::CGuiManager &manager = frontEnd->cgui_manager;
        if (manager.pbtn_A0 != nullptr) return;  // a button is held with the mouse
        dk2::CButton *cross = nullptr;
        dk2::CButton *checkMark = nullptr;
        dk2::CWindow *mainWindow = nullptr;
        // no window is shown while the camera moves to the next menu
        for (dk2::CWindow *win = &manager.windowListEnd; win; win = win->f5E_next) {
            if (!win->f44_isCurrent) continue;
            if (win->f40_id == MWID_Main) mainWindow = win;
            if (cross == nullptr) cross = findButton(win, &dk2::CClickButton_renderExitBtn);
            if (checkMark == nullptr) checkMark = findButton(win, &dk2::CClickButton_renderApplyBtn);
        }
        if (cross != nullptr) {
            click(manager, cross, frontEnd);
        } else if (checkMark != nullptr) {
            click(manager, checkMark, frontEnd);
        } else if (mainWindow != nullptr) {
            dk2::CButton_handleLeftClick_changeMenu(0, Command_LeaveGame, frontEnd);
        }
    }

}

void patch::menu_escape::onLoopStart() {
    DWORD now = GetTickCount();
    g_lastTick = now;
    g_ignoreUntil = now + StartDelayMs;
    g_isDown = false;
    g_requested = false;
}

void patch::menu_escape::onKey(int keyCode, bool isPressed, dk2::CFrontEndComponent *frontEnd) {
    if (keyCode != DIK_ESCAPE) return;
    bool wasDown = g_isDown;
    g_isDown = isPressed;
    if (!isPressed || wasDown) return;
    if (frontEnd->f30C1A) return;  // waits for the new key of a key binding
    g_requested = true;
}

void patch::menu_escape::tick(dk2::CFrontEndComponent *frontEnd) {
    DWORD now = GetTickCount();
    if (now - g_lastTick > LoopGapMs) ignoreFor(now, GapDelayMs);
    g_lastTick = now;
    if (frontEnd->cgui_manager.sub_52C520()) ignoreFor(now, TypingDelayMs);  // a text gets typed
    if (!g_requested) return;
    g_requested = false;
    if (!*o_menuEscape) return;
    if ((int) (now - g_ignoreUntil) < 0) return;
    goBack(frontEnd);
}
