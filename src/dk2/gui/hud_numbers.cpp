//
// Sprites of the ingame HUD: counters, options sliders, mana box, background of the bottom panel,
// ends of the wooden bars, box of the text inputs
//
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <intrin.h>
#include "dk2/CBridge.h"
#include "dk2/CCamera.h"
#include "dk2/CDefaultPlayerInterface.h"
#include "dk2/CRenderInfo.h"
#include "dk2/CWorld.h"
#include "dk2/MyGameSession.h"
#include "dk2/MyWindow.h"
#include "dk2/button/CButton.h"
#include "dk2/button/CHorizontalSlider.h"
#include "dk2/engine/CWorldEntry.h"
#include "dk2/gui/CGuiManager.h"
#include "dk2/entities/CPlayer.h"
#include "dk2/utils/AABB.h"
#include "dk2/utils/Pos2i.h"
#include "dk2/utils/Size2i.h"
#include "dk2_functions.h"
#include "dk2_globals.h"
#include "patches/gui/game/hud_fixes.h"


namespace {

    using namespace dk2;

    // indices in CDefaultPlayerInterface::arr277
    constexpr int Sprite_ManaBoxLeft = 76;
    constexpr int Sprite_ManaBoxRight = 77;
    constexpr int Sprite_PanelStone = 71;
    constexpr int Sprite_TextBoxLeft = 16;
    constexpr int Sprite_TextBoxMiddle = 17;
    constexpr int Sprite_TextBoxRight = 18;
    constexpr Size2i TextBox_End{16, 32};  // pixels at 640x480
    constexpr Size2i TextBox_EndUnits{64, 128};
    constexpr uint32_t TextBox_Red = 0xFF0000FF;
    constexpr int Sprite_Minus = 106;
    constexpr int Sprite_SmallPlus = 214;  // of the tiny font of the mana income
    constexpr int Sprite_SliderLeft = 12;
    constexpr int Sprite_SliderRight = 13;
    constexpr int Sprite_SliderBar = 14;
    constexpr int Sprite_SliderKnob = 15;

    // mana box in HUD units: inner edges, lines of the counter and of income/upkeep
    constexpr int Mana_Left = 180;
    constexpr int Mana_Right = 452;
    constexpr int Mana_Y = 0x20;
    constexpr int Mana_Digits = 7;  // the counters of mana and gold are laid out for 7 digits
    // income and upkeep below the counter, if the box has no room for them next to it
    constexpr int Mana_Y_TwoLines = 22;
    constexpr int Rate_Y = 73;
    constexpr int Rate_Size = 34;
    // income above upkeep left of the counter
    constexpr int Rate_MinSize = 22;
    constexpr int Rate_Gap = 8;  // between the rates and the counter
    constexpr int Rate_LineGap = 8;  // between income and upkeep
    constexpr int Rate_MinRoom = 320;  // width of the box that is needed for this layout, in y units
    constexpr int Rate_ManaDigits = 5;  // the rates keep their size up to this many digits of mana
    constexpr int Rate_Chars = 4;  // and up to this many characters of their own
    // without the rates on its lower border a counter stands too high in its box
    constexpr int Counter_Drop = 11;

    // the gold counter of the top panel is drawn from here
    constexpr uintptr_t Gold_ReturnAddress = 0x00414E0E;

    // ends of the wooden bars, by the return addresses of their calls of CGuiManager::scaleSize
    // bottom bar (Window_fun_f1E_418EE0): size of one half of the dark tube behind the alarms,
    // and the x of the tube with the distance of the second half as the height
    constexpr uintptr_t BarEnd_TubeSize = 0x00419086;
    constexpr uintptr_t BarEnd_TubePos = 0x004190C0;
    // top bar (CButton_render_42E140): size of the cap and its distance to the right edge
    constexpr uintptr_t BarEnd_CapSize = 0x0042E2B1;
    constexpr uintptr_t BarEnd_CapPos = 0x0042E2F5;
    constexpr int BarEnd_TubeX = 0x820;  // HUD units
    // the game puts the gold a bit further left in its box than the mana, and lower
    constexpr int Gold_ShiftX = 8;

    // slider of the ingame options in HUD units
    constexpr int Slider_Arrow = 0x40;
    constexpr Size2i Slider_KnobInset{8, 0x1C};  // taken from its width, its height
    constexpr Size2i Slider_KnobPos{4, 0x10};
    // inside of the bar in 128th of its height: upper and lower edge
    constexpr int Slider_InsideTop = 25;
    constexpr int Slider_InsideBottom = 96;
    constexpr int Icon_Size = 0x60;

    // digit cell in HUD units: sprite size and distance to the next digit
    constexpr Size2i Digit_Normal{0x30, 0x28};
    constexpr Size2i Digit_Big{0x60, 0x3C};

    constexpr uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
        return (uint32_t) r | ((uint32_t) g << 8) | ((uint32_t) b << 16) | 0xFF000000u;
    }

    struct SpriteDrawer {
        CDefaultPlayerInterface *plif;
        char buf[sizeof(CRenderInfo)];

        explicit SpriteDrawer(CDefaultPlayerInterface *plif) : plif(plif) {
            info().constructor();
        }
        ~SpriteDrawer() {
            info().destructor();
        }
        CRenderInfo &info() { return *(CRenderInfo *) buf; }

        void draw(CWorldEntry *sprite, int x, int y, int width, int height, int layer, const uint32_t *color, uint8_t flags = 0) {
            CRenderInfo &ri = info();
            ri.fun_4B37D0(sprite, 0, 0, 1);
            ri._widthScale = width;
            ri._heightScale = height;
            ri.f14 = 0;
            ri.f18 = 0;
            if (color != nullptr) memcpy(&ri.r48, color, 4);
            ri.f4C |= flags;
            plif->pGameSession->pBridge->v_f5C_create2DMeshAt(x, y, layer, &ri);
        }
    };

    constexpr uint32_t White = 0xFFFFFFFF;

    CWorldEntry *digitSprites(CDefaultPlayerInterface *plif) {
        if ((int) plif->cgui_manager.width < 640) return (CWorldEntry *) plif->f12C6;
        return plif->arr10;
    }

    // draws text of digits and '-' left aligned at x, returns the x behind the text
    int drawDigits(CDefaultPlayerInterface *plif, const char *text, int x, int y, int size, int advance, const uint32_t *color) {
        SpriteDrawer drawer(plif);
        CWorldEntry *digits = digitSprites(plif);
        for (const char *p = text; *p != '\0'; ++p, x += advance) {
            CWorldEntry *sprite;
            if (*p == '-') sprite = &plif->arr277[Sprite_Minus];
            else if (*p >= '0' && *p <= '9') sprite = &digits[*p - '0'];
            else continue;
            drawer.draw(sprite, x, y, size, size, 2, color);
        }
        return x;
    }

    int unitsToX(CDefaultPlayerInterface *plif, int units) { return units * (int) plif->cgui_manager.width / 2560; }
    int unitsToY(CDefaultPlayerInterface *plif, int units) { return units * (int) plif->cgui_manager.height / 1920; }

    // the mana box has room for income and upkeep left of the counter:
    // mana and gold stand in one line in the middle of their boxes
    bool ratesLeftOfMana(CDefaultPlayerInterface *plif) {
        if (!patch::hud_fixes::isEnabled()) return false;
        int width = (int) plif->cgui_manager.width;
        int height = (int) plif->cgui_manager.height;
        if (width <= 600) return false;  // the game shows no rates
        return (unitsToX(plif, Mana_Right) - unitsToX(plif, Mana_Left)) * 1920 >= Rate_MinRoom * height;
    }

    // the HUD fixes are on and the screen is wider than 4:3
    bool fixWideScreen(CDefaultPlayerInterface *plif) {
        return patch::hud_fixes::isEnabled()
            && patch::hud_fixes::isWideScreen(plif->cgui_manager.width, plif->cgui_manager.height);
    }

    // slider of the ingame options in pixels
    struct SliderLayout {
        AABB area;
        int slot;  // room of an arrow at both ends of the area
        int arrow;  // size of an arrow
        int height;  // of the bar

        SliderLayout(CButton *btn, CDefaultPlayerInterface *plif) {
            AABB tmp;
            area = *btn->getScreenAABB(&tmp);
            area = *plif->cgui_manager.scaleAabb_2560_1920(&tmp, &area);
            slot = unitsToX(plif, Slider_Arrow);
            // the original draws arrows and bar as high as an arrow is wide
            arrow = slot;
            if (fixWideScreen(plif)) arrow = unitsToY(plif, Slider_Arrow);
            height = arrow;
        }
        int leftArrowX() const { return area.minX + slot - arrow; }
        int rightArrowX() const { return area.maxX - slot; }
    };

}

// counter of the HUD: mana, gold, creatures, slider limits, ...
void dk2::CDefaultPlayerInterface::sub_415650(int value, int x, int y, uint32_t *color, int alignRight, int minDigits, int big) {
    char text[36];
    _itoa(value, text, 10);
    int length = (int) strlen(text);

    Size2i cell = big == 1 ? Digit_Big : Digit_Normal;
    Size2i scaled;
    this->cgui_manager.scaleSize(&scaled, &cell);
    int size = scaled.w;
    int advance = scaled.h;
    if (patch::hud_fixes::isEnabled()) {
        // the original draws a square with the x scale. keep the 4:3 proportions on wide screens
        int maxSize = unitsToY(this, cell.w);
        if (size > maxSize) size = maxSize;
    }
    if (patch::hud_fixes::isEnabled() && alignRight && (uintptr_t) _ReturnAddress() == Gold_ReturnAddress) {
        // the box of the gold is stretched with the screen width, the digits are not:
        // keep the counter at the right edge of the box, in a line with the mana
        x += unitsToX(this, minDigits * cell.h + Gold_ShiftX) - minDigits * advance;
        if (ratesLeftOfMana(this)) y = unitsToY(this, Mana_Y + Counter_Drop);
    }
    if (alignRight && length < minDigits) x += (minDigits - length) * advance;
    drawDigits(this, text, x, y, size, advance, color);
}

// slider of the ingame options: arrows, bar and knob
void __cdecl dk2::sub_414850(CButton *btn, int a2_plif) {
    auto *plif = (CDefaultPlayerInterface *) a2_plif;
    if (btn->f5D_isVisible != 1) return;
    bool fixed = fixWideScreen(plif);
    SliderLayout slider(btn, plif);
    const AABB &area = slider.area;

    SpriteDrawer drawer(plif);
    // the original takes the width of both arrows from the bar with the y scale:
    // on a wide screen the bar ends inside of the right arrow
    int barWidth = area.maxX - area.minX - (fixed ? 2 * slider.slot : unitsToY(plif, 2 * Slider_Arrow));
    drawer.draw(&plif->arr277[Sprite_SliderLeft], fixed ? slider.leftArrowX() : area.minX, area.minY,
                slider.arrow, slider.height, 3, &White);
    drawer.draw(&plif->arr277[Sprite_SliderBar], area.minX + slider.slot, area.minY,
                barWidth, slider.height, 3, &White);
    drawer.draw(&plif->arr277[Sprite_SliderRight], slider.rightArrowX(), area.minY,
                slider.arrow, slider.height, 3, &White);

    // the knob is placed with the y scale. it fills the bar, if the bar has the height of the y scale too
    AABB tmp;
    AABB knob = *(AABB *) ((CHorizontalSlider *) btn)->v_fun_52A240((uint32_t *) &tmp);
    knob = *plif->cgui_manager.scaleAabb_2560_1920(&tmp, &knob);
    Size2i insetUnits = Slider_KnobInset, inset;
    plif->cgui_manager.scaleSize(&inset, &insetUnits);
    Size2i posUnits = Slider_KnobPos, pos;
    plif->cgui_manager.scaleSize(&pos, &posUnits);
    int knobY = knob.minY + pos.h;
    int knobHeight = inset.h;
    if (patch::hud_fixes::isEnabled()) {
        // the original knob is lower than the inside of the bar. fill it to the pixel
        int top = (slider.height * Slider_InsideTop + 64) / 128;
        int bottom = (slider.height * Slider_InsideBottom + 64) / 128;
        knobY = area.minY + top;
        knobHeight = bottom - top;
    }
    drawer.draw(&plif->arr277[Sprite_SliderKnob], knob.minX + pos.w, knobY,
                knob.maxX - knob.minX - inset.w, knobHeight, 2, &White);
}

// icon of an entry of the ingame menus
void __cdecl dk2::sub_42B7C0(CButton *btn, int a2_plif) {
    auto *plif = (CDefaultPlayerInterface *) a2_plif;
    AABB tmp;
    AABB line = *btn->getScreenAABB(&tmp);
    AABB icon{line.minX, line.minY, line.minX + Icon_Size, line.minY + Icon_Size};
    icon = *plif->cgui_manager.scaleAabb_2560_1920(&tmp, &icon);
    if (btn->f5D_isVisible != 1) return;
    line = *plif->cgui_manager.scaleAabb_2560_1920(&tmp, &line);

    bool highlight = btn->f45_containsCursor != 0 && btn->f34_idxHigh != 0;
    int y = icon.minY + patch::hud_fixes::menuIconOffsetY(line.maxY - line.minY);
    SpriteDrawer drawer(plif);
    drawer.draw(&plif->arr277[(uintptr_t) btn->f30_arg], icon.minX, y,
                icon.maxX - icon.minX, icon.maxY - icon.minY, 6, &White, highlight ? 8 : 0);
}

// horizontal slider of the ingame options: slider and its limits left and right of it
void __cdecl dk2::CButton_render_414750(CButton *btn, int a2_plif) {
    auto *plif = (CDefaultPlayerInterface *) a2_plif;
    sub_414850(btn, a2_plif);
    if (btn->f5D_isVisible != 1) return;

    SliderLayout slider(btn, plif);
    const AABB &area = slider.area;

    int minX = area.minX - 33;
    int maxX = area.maxX + 3;
    int y = area.minY;
    if (patch::hud_fixes::isEnabled()) {
        // room for 3 digits. the original offset fits only at 640x480
        int advance = unitsToY(plif, Digit_Normal.h);
        int needed = advance * 3 + advance / 2;
        if (needed > 33) minX = area.minX - needed;
        if (fixWideScreen(plif)) {
            // the arrows are smaller and stand at the bar: keep the limits next to them, in the middle of the bar
            int shift = slider.slot - slider.arrow;
            minX += shift;
            maxX -= shift;
            y += (slider.height - unitsToY(plif, Digit_Normal.w)) / 2;
        }
    }
    uint32_t color = 0xFFFFFFFF;
    int minValue = (int) btn->f2C_textId;
    int maxValue = (int) (uintptr_t) btn->f30_arg;
    plif->sub_415650(minValue, minX, y, &color, 1, 3, 0);
    plif->sub_415650(maxValue, maxX, y, &color, 0, 0, 0);
}

// box behind a text input, like the name of a savegame or a chat message: two ends and a
// stretched middle. the area is in pixels
// The game draws the box 32 pixels high with ends of 16 pixels at every resolution. That fits
// the input field only at 640x480, on bigger screens the text hangs out of the box.
void dk2::CDefaultPlayerInterface::sub_411B30(int minX, int minY, int maxX, int maxY, int red) {
    Size2i end = TextBox_End;
    if (patch::hud_fixes::isEnabled() && this->cgui_manager.height > 480) {
        end.w = unitsToY(this, TextBox_EndUnits.w);
        end.h = unitsToY(this, TextBox_EndUnits.h);
    }
    const uint32_t color = red == 1 ? TextBox_Red : White;
    SpriteDrawer drawer(this);
    drawer.draw(&this->arr277[Sprite_TextBoxLeft], minX, minY, end.w, end.h, 9, &color);
    drawer.draw(&this->arr277[Sprite_TextBoxMiddle], minX + end.w, minY, maxX - minX - 2 * end.w, end.h, 9, &color);
    drawer.draw(&this->arr277[Sprite_TextBoxRight], maxX - end.w, minY, end.w, end.h, 9, &color);
}

// HUD units to pixels
//
// The wooden bars of the top and of the bottom panel end at the right in a dark piece.
// Bottom: a tube of two sprites from 2080 units to the right edge, the alarms are shown on it.
// The game takes (4 * screen width in pixels - 2080) / 2 as the width of one sprite in units.
// That is half of the room only at 640 pixels. On bigger screens the first sprite alone is
// stretched far over the right edge, 2100 pixels at 1920: the tube is a blurred smear.
// Top: a cap, drawn as a square with the x scale. Wider than 4:3 it is a third too high for the
// bar, which has the y scale, and hangs out of it.
dk2::Size2i *dk2::CGuiManager::scaleSize(Size2i *out, Size2i *in) {
    out->w = (int) (this->width * (uint32_t) in->w) / 2560;
    out->h = (int) (this->height * (uint32_t) in->h) / 1920;
    if (!patch::hud_fixes::isEnabled()) return out;

    auto caller = (uintptr_t) _ReturnAddress();
    if (caller == BarEnd_TubeSize || caller == BarEnd_TubePos) {
        // both halves together reach from the start of the tube to the right edge
        int tubeX = (int) (this->width * BarEnd_TubeX) / 2560;
        int half = ((int) this->width - tubeX + 1) / 2;
        if (caller == BarEnd_TubeSize) out->w = half;
        else out->h = half;
    } else if (caller == BarEnd_CapSize || caller == BarEnd_CapPos) {
        // only the width is used: as the size of the square and as its distance to the right edge
        if (patch::hud_fixes::isWideScreen(this->width, this->height)) {
            out->w = (int) (this->height * (uint32_t) in->w) / 1920;
        }
    }
    return out;
}

// mana box of the top panel
void dk2::CDefaultPlayerInterface::fun_422BC0(CDefaultPlayerInterface *plif) {
    auto *player = (CPlayer *) plif->pCWorld->v_getCTag_508C40(plif->playerTagId);

    // the counter blinks while the mana is drained
    bool show = true;
    uint32_t timeMs = getTimeMs();
    if (plif->pCWorld->v_sub_5096F0()) {
        char *state = plif->pCWorld->v_sub_509700();
        if (state[0] == 0 && (uint8_t) state[1] == 0xF2 && ((timeMs / 250) & 1) != 0) show = false;
    }

    AABB tmp;
    AABB box{0, 12, 224, 124};
    box = *plif->cgui_manager.scaleAabb_2560_1920(&tmp, &box);
    int halfWidth = box.maxX - box.minX;
    int height = box.maxY - box.minY;
    AABB offs{12, 164, 16, 0};
    offs = *plif->cgui_manager.scaleAabb_2560_1920(&tmp, &offs);
    int boxX = box.minX + 4 * offs.minX;
    {
        SpriteDrawer drawer(plif);
        drawer.draw(&this->arr277[Sprite_ManaBoxLeft], boxX, box.minY, halfWidth, height, 8, nullptr);
        drawer.draw(&this->arr277[Sprite_ManaBoxRight], boxX + halfWidth, box.minY, halfWidth, height, 8, nullptr);
    }

    if (show) {
        bool fixed = patch::hud_fixes::isEnabled();
        bool showRates = (int) this->cgui_manager.width > 600;
        uint32_t manaColor = rgb(0x00, 0xFC, 0x9C);
        uint32_t incomeColor = rgb(0x32, 0xFF, 0x32);
        uint32_t upkeepColor = rgb(0xFF, 0x32, 0x32);

        if (!fixed) {
            Size2i manaPos{0xAC, 0x20};
            Size2i pos;
            plif->cgui_manager.scaleSize(&pos, &manaPos);
            plif->sub_415650(player->mana, pos.w, pos.h, &manaColor, 1, 7, 0);
            if (showRates) {
                Size2i ratePos{0xB8, 0x58};
                plif->cgui_manager.scaleSize(&pos, &ratePos);
                plif->sub_415880(player->fun_4C1770(), pos.w, pos.h, &incomeColor, 1);
                ratePos = {0x168, 0x58};
                plif->cgui_manager.scaleSize(&pos, &ratePos);
                plif->sub_415880(player->sub_4C17A0(), pos.w, pos.h, &upkeepColor, 0);
            }
        } else {
            // the box is stretched with the screen width, the digits are not:
            // align everything to the edges of the box instead of fixed positions
            int left = unitsToX(plif, Mana_Left);
            int right = unitsToX(plif, Mana_Right);
            int advance = unitsToY(plif, Digit_Normal.h);
            int unitY = (int) this->cgui_manager.height;  // pixels * 1920 of a y unit
            // a wide box has room for the rates left of the counter: the counter stays in the line of the gold
            bool ratesLeft = ratesLeftOfMana(plif);
            int manaY = unitsToY(plif, ratesLeft ? Mana_Y + Counter_Drop : showRates ? Mana_Y_TwoLines : Mana_Y);
            plif->sub_415650(player->mana, right - Mana_Digits * advance, manaY, &manaColor, 1, Mana_Digits, 0);

            if (showRates) {
                // income and upkeep with the digits of the mana counter in small
                char incomeText[36];
                char upkeepText[36];
                int income = player->fun_4C1770();
                int upkeep = player->sub_4C17A0();
                _itoa(income, incomeText, 10);
                upkeepText[0] = '-';
                _itoa(upkeep < 0 ? -upkeep : upkeep, upkeepText + 1, 10);
                int incomeChars = (int) strlen(incomeText) + (income >= 0 ? 1 : 0);
                int upkeepChars = (int) strlen(upkeepText);

                int sizeUnits = Rate_Size;
                int incomeX = left;
                int incomeY = Rate_Y;
                int upkeepY = Rate_Y;
                bool upkeepLeft = false;
                if (ratesLeft) {
                    // income above upkeep, both left aligned. long numbers get smaller digits to stay off the counter
                    char manaText[36];
                    _itoa(player->mana, manaText, 10);
                    int manaDigits = (int) strlen(manaText);
                    if (manaDigits < Rate_ManaDigits) manaDigits = Rate_ManaDigits;
                    int chars = incomeChars > upkeepChars ? incomeChars : upkeepChars;
                    if (chars < Rate_Chars) chars = Rate_Chars;
                    int room = (right - left) * 1920 / unitY - manaDigits * Digit_Normal.h - Rate_Gap;
                    int fit = room * Digit_Normal.w / (chars * Digit_Normal.h);
                    if (fit < sizeUnits) sizeUnits = fit < Rate_MinSize ? Rate_MinSize : fit;
                    int middle = Mana_Y + Counter_Drop + Digit_Normal.w / 2;
                    incomeY = middle - sizeUnits - Rate_LineGap / 2;
                    upkeepY = middle + Rate_LineGap / 2;
                    upkeepLeft = true;
                }
                int size = unitsToY(plif, sizeUnits);
                int rateAdvance = unitsToY(plif, sizeUnits * Digit_Normal.h / Digit_Normal.w);

                int x = incomeX;
                int y = unitsToY(plif, incomeY);
                if (income >= 0) {
                    SpriteDrawer drawer(plif);
                    // the plus exists only in the tiny font: its glyph is the upper left third of the sprite
                    int plusSize = size * 9 / 5;
                    int glyph = plusSize * 8 / 25;
                    drawer.draw(&plif->arr277[Sprite_SmallPlus], x + (rateAdvance - glyph) / 2, y + (size - glyph) / 2,
                                plusSize, plusSize, 2, &incomeColor);
                    x += rateAdvance;
                }
                drawDigits(plif, incomeText, x, y, size, rateAdvance, &incomeColor);

                x = upkeepLeft ? left : right - upkeepChars * rateAdvance;
                drawDigits(plif, upkeepText, x, unitsToY(plif, upkeepY), size, rateAdvance, &upkeepColor);
            }
        }
    }
    this->sub_422F60(0, 3);
}

// stone background of the bottom panel: tiles from the right edge of the minimap slot to the right
void dk2::CDefaultPlayerInterface::sub_4224B0() {
    if (this->f109 != 1) return;
    int screenWidth = (int) this->cgui_manager.width;
    int screenHeight = (int) this->cgui_manager.height;

    Size2i tileUnits{0x120, 0x120};
    Size2i tile;
    this->cgui_manager.scaleSize(&tile, &tileUnits);
    Size2i startUnits{0x1D8, 0x640};
    Size2i start;
    this->cgui_manager.scaleSize(&start, &startUnits);
    if (tile.w <= 0) return;

    SpriteDrawer drawer(this);
    CWorldEntry *stone = &this->arr277[Sprite_PanelStone];
    for (int x = start.w; x < screenWidth; x += tile.w) {
        drawer.draw(stone, x, start.h, tile.w, tile.h, 9, nullptr);
    }
    if (patch::hud_fixes::isEnabled() && screenWidth * 3 > screenHeight * 4) {
        // the minimap is a square scaled with the screen height, its slot grows with the width:
        // wider than 4:3 the screen stays black between the minimap and the panel.
        // continue the background behind the minimap. the last tile is narrowed to end at the left edge
        for (int right = start.w; right > 0;) {
            int width = right < tile.w ? right : tile.w;
            right -= width;
            drawer.draw(stone, right, start.h, width, tile.h, 9, nullptr);
        }
    }
}

// click on the minimap: remembers the clicked point relative to the center of the map disc
void __cdecl dk2::CButton_handleLeftClick_41A2D0(int, int, CDefaultPlayerInterface *plif) {
    // fields of CDefaultPlayerInterface::gap_138E
#pragma pack(push, 1)
    struct MinimapClick {
        uint8_t mode;  // 138E
        int f138F;
        int offsetX;  // 1393
        int offsetY;  // 1397
        int cameraX;  // 139B
        int cameraY;  // 139F
    };
#pragma pack(pop)
    static_assert(offsetof(MinimapClick, cameraY) == 0x139F - 0x138E);
    auto *click = (MinimapClick *) plif->gap_138E;

    Pos2i mouse = *MyWindow_instance.getMousePos();
    CCamera *camera = plif->pGameSession->pBridge->v_fD0_getCamera();
    click->cameraX = camera->location.x.value + camera->locationOffset.x.value;
    click->cameraY = camera->location.y.value + camera->locationOffset.y.value;

    Pos2i units;
    plif->cgui_manager.sub_52C5F0(&units, &mouse);
    int offsetX = units.x - 0xF4;
    patch::hud_fixes::minimapClickOffsetX(mouse.x, plif->cgui_manager.width, plif->cgui_manager.height, offsetX);
    click->offsetX = offsetX;
    click->offsetY = units.y - 0x690;
    MyWindow_instance.static_getMouseF14();
    click->f138F = 0;
    CDefaultPlayerInterface_sub_41A410(plif);
}
