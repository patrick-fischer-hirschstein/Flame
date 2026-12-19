//
// Fixes of the ingame HUD numbers for high and wide resolutions
//
// The HUD is laid out in 2560x1920 units that are scaled to the screen separately for x and y.
// The digit sprites of the counters are drawn as squares with the x scale but advance with
// the y scale. On a 16:9 screen the digits are a third too big for their fields and overlap.
// The number left of an options slider is placed with a fixed offset of 33 pixels, which is
// only right at 640x480.
// The mana income and upkeep are drawn with a tiny 4 pixel font over the border of the mana box.
// The round buttons of the top panel grow with the screen width, on 16:9 the heart covers
// the titles of the ingame menus.
// The list of the key bindings has its columns at fixed pixel positions that fit the font of
// 640x480. With bigger fonts the key names are printed over the action names.
//
// see dk2/gui/hud_numbers.cpp
//
#include "hud_fixes.h"
#include <dk2/CDefaultPlayerInterface.h>
#include <dk2/button/CButton.h>
#include <dk2/gui/ButtonCfg.h>
#include <dk2/gui/WindowCfg.h>
#include <dk2/utils/AABB.h>
#include <dk2_functions.h>
#include <tools/flame_config.h>
#include <windows.h>

bool patch::hud_fixes::enabled = true;

namespace {

    flame_config::define_flame_option<bool> o_hudFixes(
        "flame:hires:hud-fixes", flame_config::OG_Config,
        "Fixes of the ingame HUD numbers for high and wide resolutions\n"
        "- digits of the counters keep their proportions on wide screens\n"
        "- the numbers of the options sliders do not overlap the slider\n"
        "- mana income and upkeep are drawn bigger with the digits of the mana counter\n"
        "- titles of the ingame menus are not covered by the heart button on wide screens\n"
        "- columns of the key bindings list follow the font size\n",
        true
    );

}

bool patch::hud_fixes::isEnabled() {
    return enabled && *o_hudFixes;
}

namespace {

    // the heart button is 128 HUD units wide. its height in pixels follows the screen width
    constexpr int Title_Shift = 128;

    void __cdecl renderMenuTitle(dk2::CButton *btn, dk2::CDefaultPlayerInterface *plif) {
        int shift = 0;
        if (patch::hud_fixes::isEnabled()) {
            // wider than 16:10 the heart reaches into the title line
            uint32_t width = plif->cgui_manager.width;
            uint32_t height = plif->cgui_manager.height;
            if (width * 10 > height * 16) shift = Title_Shift;
        }
        auto *area = (dk2::AABB *) &btn->pos;
        area->minX += shift;
        area->maxX += shift;
        dk2::CButton_render_428A30(btn, plif);
        area->minX -= shift;
        area->maxX -= shift;
    }

    bool isMenuTitle(const dk2::ButtonCfg &cfg) {
        return cfg.renderFun == (void *) &dk2::CButton_render_428A30
            && cfg.btn_arg1 == 1 && cfg.y == 0 && cfg.leftClickHandler == nullptr;
    }

}

void patch::hud_fixes::patchGameLayout(dk2::WindowCfg **windows) {
    for (dk2::WindowCfg **it = windows; (*it)->idx != -1; ++it) {
        dk2::ButtonCfg *buttons = (*it)->pButtonCfg_list;
        if (buttons == nullptr) continue;
        for (dk2::ButtonCfg *cfg = buttons; cfg->idx != 0xFFFFFFFF; ++cfg) {
            if (isMenuTitle(*cfg)) cfg->renderFun = (void *) &renderMenuTitle;
        }
    }
}

namespace {

    // dk2::CButton_render_42A9F0 prints a row of the key bindings list with
    //   0042ACDD push 0C8h  ; x of the second column
    //   0042AD40 push 12Ch  ; x of the key column
    // The positions are operands inside of the original function, so they are adjusted in place
    struct ListColumn {
        uint32_t va;
        uint32_t x;
    };
    constexpr ListColumn listColumns[] = {
        {0x0042ACDD, 200},
        {0x0042AD40, 300},
    };
    constexpr uint8_t Op_PushImm32 = 0x68;
    constexpr uint32_t SmallFont_BaseSize = 10;

    void setListColumn(const ListColumn &column, uint32_t x) {
        auto *op = (uint8_t *) column.va;
        if (op[0] != Op_PushImm32) return;  // not the expected executable
        auto *operand = (uint32_t *) (op + 1);
        if (*operand == x) return;
        if (*operand < column.x || *operand > column.x * 16) return;
        DWORD protect;
        if (!VirtualProtect(operand, sizeof(uint32_t), PAGE_EXECUTE_READWRITE, &protect)) return;
        *operand = x;
        VirtualProtect(operand, sizeof(uint32_t), protect, &protect);
        FlushInstructionCache(GetCurrentProcess(), op, 5);
    }

}

void patch::hud_fixes::onIngameFontSelected(uint32_t baseSize, uint32_t size) {
    if (baseSize != SmallFont_BaseSize) return;
    if (!isEnabled() || size < SmallFont_BaseSize) size = SmallFont_BaseSize;
    for (const auto &column : listColumns) {
        setListColumn(column, column.x * size / SmallFont_BaseSize);
    }
}
