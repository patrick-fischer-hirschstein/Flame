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
// The four buttons in the corners of the minimap are painted with its frame, but their areas
// are placed with the screen width: wider than 4:3 the hover frame is stretched and shifted, and
// the two buttons on the right react only right of their picture.
// The list of the key bindings has its columns at fixed pixel positions that fit the font of
// 640x480. With bigger fonts the key names are printed over the action names.
// The sliders of the ingame options are drawn with the height of the x scale, their knob with
// the y scale: wider than 4:3 the knob fills only the upper part of the bar, the bar reaches
// into the next line and its right end is drawn over the arrow.
// The dark ends of the wooden bars are sized for 640x480: the tube of the bottom bar is stretched
// far over the right edge on bigger screens, the cap of the top bar is too high on wide ones.
// The box behind a text input is always 32 pixels high, the text in it grows with the resolution.
// The entries of the ingame options sit on a grid of 80 units with 8 units between a slider and
// the name of the next option.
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
#include <vector>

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
        "- the minimap stays inside of its frame on wide screens\n"
        "- the buttons of the minimap react and light up where they are painted on wide screens\n"
        "- mana and gold are right aligned in one line, mana income and upkeep stand left of the mana\n"
        "- the sector over an icon of the panel that shows research, production or recharge\n"
        "  fits the icon on wide screens\n"
        "- sliders of the options keep their proportions on wide screens, the knob fills the bar\n"
        "- more room between the entries of the options menus, icons in a line with the text\n"
        "- the dark ends of the wooden bars are not stretched over the edge of the screen\n"
        "- the box of a text input, like the name of a savegame, grows with the resolution\n",
        true
    );

}

bool patch::hud_fixes::isEnabled() {
    return enabled && *o_hudFixes;
}

namespace {

    // the heart button is 128 HUD units wide. its height in pixels follows the screen width
    constexpr int Title_Shift = 128;
    // upper edge of the capital letters in percent of the font size
    constexpr int Icon_CapTop = 23;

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

    // Ingame options menus in HUD units: the title is at y = 0, the entries start at 160 on a
    // grid of 80, the line with "continue" and "back" is at 1100. An entry is a name with an
    // icon, some have a value or a slider in the lines below.
    constexpr int Rows_Top = 160;
    constexpr int Rows_Bottom = 1100;
    constexpr int Rows_Line = 80;
    constexpr int Rows_Lift = 16;  // the first entry moves up
    constexpr int Rows_Extra = 12;  // added between two entries
    constexpr int Rows_BottomShift = 48;  // the last line moves down
    constexpr int Rows_ValueMaxX = 240;  // a value starts at most this far right of its name

    // an entry that has a second line is drawn with its icon in a line with the capital letters
    bool iconOfTwoLines = false;
    uint32_t entryFontSize = 14;  // font of the entry names for the current screen

    int __cdecl renderTwoLineEntry(dk2::CButton *btn, dk2::CDefaultPlayerInterface *plif) {
        iconOfTwoLines = true;
        int result = dk2::CButton_render_428A30(btn, plif);
        iconOfTwoLines = false;
        return result;
    }

    bool isEntryName(const dk2::ButtonCfg &cfg) {
        if (cfg.btn_arg1 != 0 || cfg.y < Rows_Top || cfg.y >= Rows_Bottom) return false;
        return cfg.renderFun == (void *) &dk2::CButton_render_428A30
            || cfg.renderFun == (void *) &dk2::CButton_render_428C30
            || cfg.renderFun == (void *) &dk2::CButton_render_428C60;
    }

    bool hasSecondLine(const dk2::ButtonCfg *buttons, const dk2::ButtonCfg &name) {
        for (const dk2::ButtonCfg *cfg = buttons; cfg->idx != 0xFFFFFFFF; ++cfg) {
            if (cfg->y != name.y + Rows_Line) continue;
            if (cfg->x > name.x && cfg->x - name.x <= Rows_ValueMaxX) return true;
        }
        return false;
    }

    // more room between the entries of an options menu
    void spreadMenuRows(dk2::ButtonCfg *buttons) {
        int16_t starts[16];
        int count = 0;
        for (dk2::ButtonCfg *cfg = buttons; cfg->idx != 0xFFFFFFFF; ++cfg) {
            if (!isEntryName(*cfg)) continue;
            // p_idxLow is the icon of the entry
            if (cfg->renderFun == (void *) &dk2::CButton_render_428A30 && cfg->p_idxLow != 0 && hasSecondLine(buttons, *cfg)) {
                cfg->renderFun = (void *) &renderTwoLineEntry;
            }
            bool known = false;
            for (int i = 0; i < count; ++i) known = known || starts[i] == cfg->y;
            if (!known && count < 16) starts[count++] = cfg->y;
        }
        for (dk2::ButtonCfg *cfg = buttons; cfg->idx != 0xFFFFFFFF; ++cfg) {
            if (cfg->y == Rows_Bottom) {
                cfg->y += Rows_BottomShift;
                continue;
            }
            if (cfg->y < Rows_Top || cfg->y > Rows_Bottom) continue;
            int entry = -1;  // entries above this line
            for (int i = 0; i < count; ++i) {
                if (starts[i] <= cfg->y) ++entry;
            }
            if (entry < 0) continue;
            cfg->y += (int16_t) (entry * Rows_Extra - Rows_Lift);
        }
    }

}

void patch::hud_fixes::patchGameLayout(dk2::WindowCfg **windows) {
    bool spread = isEnabled();
    for (dk2::WindowCfg **it = windows; (*it)->idx != -1; ++it) {
        dk2::ButtonCfg *buttons = (*it)->pButtonCfg_list;
        if (buttons == nullptr) continue;
        bool isMenu = false;
        for (dk2::ButtonCfg *cfg = buttons; cfg->idx != 0xFFFFFFFF; ++cfg) {
            if (!isMenuTitle(*cfg)) continue;
            cfg->renderFun = (void *) &renderMenuTitle;
            isMenu = true;
        }
        if (isMenu && spread) spreadMenuRows(buttons);
    }
}

int patch::hud_fixes::menuIconOffsetY(int boxHeight) {
    if (!iconOfTwoLines || !isEnabled()) return 0;
    // the name is centered in its line. the capital letters start below the upper fifth of the font
    int font = (int) entryFontSize;
    int offset = (boxHeight - font) / 2 + font * Icon_CapTop / 100;
    return offset > 0 ? offset : 0;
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
    constexpr uint32_t EntryFont_BaseSize = 14;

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
    constexpr int Minimap_WindowId = 20;  // GWID_ActivePanel_MiniMap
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
        return patch::hud_fixes::isWideScreen(width, height);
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

bool patch::hud_fixes::isWideScreen(uint32_t screenWidth, uint32_t screenHeight) {
    return screenWidth * 3 > screenHeight * 4;
}

void patch::hud_fixes::onIngameFontSelected(uint32_t baseSize, uint32_t size) {
    if (baseSize == EntryFont_BaseSize) entryFontSize = size;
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

void patch::hud_fixes::onGameLayout(dk2::WindowCfg **windows, uint32_t screenWidth, uint32_t screenHeight) {
    // A button reacts to the cursor in a part of its area that is given by an offset and a size.
    // getScreenAABB moves the areas of the corner buttons of the minimap into its frame,
    // the parts have to shrink with them
    struct Part { dk2::ButtonCfg *cfg; uint16_t offset; uint16_t width; };
    static std::vector<Part> parts;  // with the original values
    if (parts.empty()) {
        for (dk2::WindowCfg **it = windows; (*it)->idx != -1; ++it) {
            if ((*it)->idx != Minimap_WindowId || (*it)->pButtonCfg_list == nullptr) continue;
            for (dk2::ButtonCfg *cfg = (*it)->pButtonCfg_list; cfg->idx != 0xFFFFFFFF; ++cfg) {
                if (cfg->renderFun != (void *) &dk2::CButton_render_4129E0) continue;
                parts.push_back({cfg, cfg->x_offs, cfg->width});
            }
        }
    }
    bool fix = isEnabled() && screenWidth != 0 && screenHeight != 0 && isWiderThan4to3(screenWidth, screenHeight);
    for (const Part &part : parts) {
        part.cfg->x_offs = (uint16_t) (fix ? yUnitsAsX(part.offset, screenWidth, screenHeight) : part.offset);
        part.cfg->width = (uint16_t) (fix ? yUnitsAsX(part.width, screenWidth, screenHeight) : part.width);
    }
}

// The panel shows progress (research, production, recharge) with a sector of the icon that turns like
// the hand of a clock. CEngine2DMeshSurface_create2 makes it with the width of the button as the edge of
// a square. On wide screens the button is lower than wide: the sector hangs out of its lower edge, and
// its picture does not match the icon behind it.
void patch::hud_fixes::fitButtonSector(
        float *vertices, int count, void **returnAddress, uint32_t screenWidth, uint32_t screenHeight) {
    constexpr uintptr_t Sector_ReturnAddress = 0x0041F464;  // the call in CEngine2DMeshSurface_create2
    constexpr int CallerFrame = (9 * 4 + 4 + 4 * 4 + 0x10C) / 4;  // arguments, return address, registers, locals
    constexpr int SizeArg = 3;
    // buttons that draw their icon with a width and a height of their own: tabs, icons of the panel, talisman.
    // the other users of the function draw a square picture
    struct Range { uintptr_t begin, end; };
    constexpr Range buttons[] = {{0x00412260, 0x004129A0}, {0x00412FC0, 0x00414210}, {0x00424840, 0x00424EC0}};

    if ((uintptr_t) *returnAddress != Sector_ReturnAddress) return;
    if (!isEnabled() || screenWidth == 0 || screenHeight == 0) return;
    void **frame = returnAddress + CallerFrame;
    auto caller = (uintptr_t) *frame;
    bool found = false;
    for (const Range &range : buttons) found |= caller >= range.begin && caller < range.end;
    if (!found) return;

    constexpr int Stride = 4;  // x, y, u, v
    float size = *(float *) &frame[SizeArg];
    float ratio = (float) (screenHeight * 4) / (float) (screenWidth * 3);
    float top = vertices[1] - size / 2;  // the first vertex is the center
    for (int i = 0; i < count; ++i) {
        float &y = vertices[i * Stride + 1];
        y = top + (y - top) * ratio;
    }
}

int patch::hud_fixes::minimapButtonX(int units, uint32_t screenWidth, uint32_t screenHeight) {
    if (!isEnabled() || screenWidth == 0 || screenHeight == 0) return units;
    if (!isWiderThan4to3(screenWidth, screenHeight)) return units;
    return minimapX(units, screenWidth, screenHeight);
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
