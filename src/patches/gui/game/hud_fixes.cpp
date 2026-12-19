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
// The minimap is a square scaled with the screen height, the panels next to it are placed with
// the screen width. Wider than 4:3 a black gap opens between them.
// The map disc of the minimap mixes both scales: the cut corners of its octagon and its position
// use the screen width, the rest the screen height. Wider than 4:3 the disc is bigger than its
// frame and hangs out of it, the view indicator and the north marker are drawn around a point
// right of the center and clicks are mapped with the wrong center.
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
#include <cstring>

bool patch::hud_fixes::enabled = true;

namespace {

    flame_config::define_flame_option<bool> o_hudFixes(
        "flame:hires:hud-fixes", flame_config::OG_Config,
        "Fixes of the ingame HUD numbers for high and wide resolutions\n"
        "- digits of the counters keep their proportions on wide screens\n"
        "- the numbers of the options sliders do not overlap the slider\n"
        "- mana income and upkeep are drawn bigger with the digits of the mana counter\n"
        "- titles of the ingame menus are not covered by the heart button on wide screens\n"
        "- columns of the key bindings list follow the font size\n"
        "- no black gap between the minimap and the bottom panel on wide screens\n"
        "- the minimap stays inside of its frame on wide screens\n",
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

    // Values that are operands inside of original functions are adjusted in place
    struct Operand {
        uint32_t va;  // address of the instruction
        uint8_t opcode[8];
        uint8_t opcodeSize;
        uint32_t value;  // original operand
    };

    void setOperand(const Operand &op, uint32_t value) {
        auto *code = (uint8_t *) op.va;
        if (memcmp(code, op.opcode, op.opcodeSize) != 0) return;  // not the expected executable
        auto *operand = (uint32_t *) (code + op.opcodeSize);
        if (*operand == value) return;
        DWORD protect;
        if (!VirtualProtect(operand, sizeof(uint32_t), PAGE_EXECUTE_READWRITE, &protect)) return;
        *operand = value;
        VirtualProtect(operand, sizeof(uint32_t), protect, &protect);
        FlushInstructionCache(GetCurrentProcess(), code, op.opcodeSize + sizeof(uint32_t));
    }

    // dk2::CButton_render_42A9F0 prints a row of the key bindings list with
    //   0042ACDD push 0C8h  ; x of the second column
    //   0042AD40 push 12Ch  ; x of the key column
    constexpr Operand listColumns[] = {
        {0x0042ACDD, {0x68}, 1, 200},
        {0x0042AD40, {0x68}, 1, 300},
    };
    constexpr uint32_t SmallFont_BaseSize = 10;

    // The minimap in HUD units: its frame starts at x = 20 and is a square scaled with the
    // screen height. Everything inside has to be measured from there with the y scale.
    // The game takes these x values with the x scale:
    //   CDefaultPlayerInterface::sub_41C660 (octagon of the map disc)
    //     0041C76B mov [esp+3Ch], 20h  ; left edge
    //     0041C7A5 mov [esp+34h], 70h  ; width of a cut corner
    //     0041C7DF mov [esp+34h], 70h  ; height of a cut corner, also taken with the x scale
    //   CDefaultPlayerInterface::fun_41EDC0 (north marker)
    //     0041EE96 mov [esp+18h], 0F4h ; center
    constexpr int Minimap_FrameLeft = 20;
    constexpr int Minimap_Center = 0xF4;
    constexpr Operand minimapDiscLeft {0x0041C76B, {0xC7, 0x44, 0x24, 0x3C}, 4, 0x20};
    constexpr Operand minimapCorners[] = {
        {0x0041C7A5, {0xC7, 0x44, 0x24, 0x34}, 4, 0x70},
        {0x0041C7DF, {0xC7, 0x44, 0x24, 0x34}, 4, 0x70},
    };
    constexpr Operand minimapNorthCenter {0x0041EE96, {0xC7, 0x44, 0x24, 0x18}, 4, Minimap_Center};
    //   CDefaultPlayerInterface::sub_41B180 (view indicator, drawn as lines over the map disc)
    //     0041B18C mov ebx, 20h          ; left edge of the clip rect and of the disc
    //     0041B1D1 mov [esp+0E0h], 1BCh  ; right edge of the clip rect
    //     0041B252 mov [esp+0D0h], 0EEh  ; center of the disc
    constexpr Operand minimapPoints[] = {
        {0x0041B18C, {0xBB}, 1, 0x20},
        {0x0041B1D1, {0xC7, 0x84, 0x24, 0xE0, 0x00, 0x00, 0x00}, 7, 0x1BC},
        {0x0041B252, {0xC7, 0x84, 0x24, 0xD0, 0x00, 0x00, 0x00}, 7, 0xEE},
    };

    bool isWiderThan4to3(uint32_t width, uint32_t height) {
        return width * 3 > height * 4;
    }

    // length in x units that gives on screen the same pixels as <units> with the y scale
    int yUnitsAsX(int units, uint32_t width, uint32_t height) {
        // y scale / x scale = (height / 1920) / (width / 2560)
        return (int) ((units * (int64_t) height * 4 + (int64_t) width * 3 / 2) / ((int64_t) width * 3));
    }

    // x unit of a point of the minimap, so that it keeps its place in the frame
    int minimapX(int units, uint32_t width, uint32_t height) {
        return Minimap_FrameLeft + yUnitsAsX(units - Minimap_FrameLeft, width, height);
    }

}

void patch::hud_fixes::onIngameFontSelected(uint32_t baseSize, uint32_t size) {
    if (baseSize != SmallFont_BaseSize) return;
    if (!isEnabled() || size < SmallFont_BaseSize) size = SmallFont_BaseSize;
    for (const auto &column : listColumns) {
        setOperand(column, column.value * size / SmallFont_BaseSize);
    }
}

void patch::hud_fixes::onGameGuiInit(uint32_t screenWidth, uint32_t screenHeight) {
    bool fix = isEnabled() && screenWidth != 0 && screenHeight != 0 && isWiderThan4to3(screenWidth, screenHeight);
    setOperand(minimapDiscLeft, fix ? minimapX(minimapDiscLeft.value, screenWidth, screenHeight) : minimapDiscLeft.value);
    for (const auto &corner : minimapCorners) {
        setOperand(corner, fix ? yUnitsAsX(corner.value, screenWidth, screenHeight) : corner.value);
    }
    setOperand(minimapNorthCenter, fix ? minimapX(Minimap_Center, screenWidth, screenHeight) : Minimap_Center);
    for (const auto &point : minimapPoints) {
        setOperand(point, fix ? minimapX(point.value, screenWidth, screenHeight) : point.value);
    }
}

bool patch::hud_fixes::minimapClickOffsetX(int mouseX, uint32_t screenWidth, uint32_t screenHeight, int &offsetX) {
    if (!isEnabled() || screenWidth == 0 || screenHeight == 0) return false;
    if (!isWiderThan4to3(screenWidth, screenHeight)) return false;
    // pixels from the left edge of the frame, converted to units with the y scale
    int64_t frameLeft2560 = (int64_t) Minimap_FrameLeft * screenWidth;  // pixels * 2560
    int64_t fromFrame = ((int64_t) mouseX * 2560 - frameLeft2560) * 1920 / ((int64_t) screenHeight * 2560);
    offsetX = (int) fromFrame - (Minimap_Center - Minimap_FrameLeft);
    return true;
}
