//
// Sprites of the ingame HUD: counters, options sliders, mana box, background of the bottom panel
//
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include "dk2/CBridge.h"
#include "dk2/CCamera.h"
#include "dk2/CDefaultPlayerInterface.h"
#include "dk2/CRenderInfo.h"
#include "dk2/CWorld.h"
#include "dk2/MyGameSession.h"
#include "dk2/MyWindow.h"
#include "dk2/button/CButton.h"
#include "dk2/engine/CWorldEntry.h"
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
    constexpr int Sprite_Minus = 106;
    constexpr int Sprite_SmallPlus = 214;  // of the tiny font of the mana income

    // mana box in HUD units: inner edges, lines of the counter and of income/upkeep
    constexpr int Mana_Left = 180;
    constexpr int Mana_Right = 452;
    constexpr int Mana_Y = 0x20;
    constexpr int Mana_Y_TwoLines = 22;
    constexpr int Rate_Y = 73;
    constexpr int Rate_Size = 34;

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

        void draw(CWorldEntry *sprite, int x, int y, int width, int height, int layer, const uint32_t *color) {
            CRenderInfo &ri = info();
            ri.fun_4B37D0(sprite, 0, 0, 1);
            ri._widthScale = width;
            ri._heightScale = height;
            ri.f14 = 0;
            ri.f18 = 0;
            if (color != nullptr) memcpy(&ri.r48, color, 4);
            plif->pGameSession->pBridge->v_f5C_create2DMeshAt(x, y, layer, &ri);
        }
    };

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
    if (alignRight && length < minDigits) x += (minDigits - length) * advance;
    drawDigits(this, text, x, y, size, advance, color);
}

// horizontal slider of the ingame options: slider and its limits left and right of it
void __cdecl dk2::CButton_render_414750(CButton *btn, int a2_plif) {
    auto *plif = (CDefaultPlayerInterface *) a2_plif;
    sub_414850(btn, a2_plif);
    if (btn->f5D_isVisible != 1) return;

    AABB tmp;
    AABB area = *btn->getScreenAABB(&tmp);
    area = *plif->cgui_manager.scaleAabb_2560_1920(&tmp, &area);

    int minOffset = 33;
    if (patch::hud_fixes::isEnabled()) {
        // room for 3 digits. the original offset fits only at 640x480
        int advance = unitsToY(plif, Digit_Normal.h);
        int needed = advance * 3 + advance / 2;
        if (needed > minOffset) minOffset = needed;
    }
    uint32_t color = 0xFFFFFFFF;
    int minValue = (int) btn->f2C_textId;
    int maxValue = (int) (uintptr_t) btn->f30_arg;
    plif->sub_415650(minValue, area.minX - minOffset, area.minY, &color, 1, 3, 0);
    plif->sub_415650(maxValue, area.maxX + 3, area.minY, &color, 0, 0, 0);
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
            int manaY = unitsToY(plif, showRates ? Mana_Y_TwoLines : Mana_Y);
            plif->sub_415650(player->mana, right - 7 * advance, manaY, &manaColor, 1, 7, 0);

            if (showRates) {
                // second line: income left, upkeep right, with the digits of the mana counter in small
                int size = unitsToY(plif, Rate_Size);
                int rateAdvance = unitsToY(plif, Rate_Size * Digit_Normal.h / Digit_Normal.w);
                int y = unitsToY(plif, Rate_Y);
                char text[36];

                int income = player->fun_4C1770();
                int x = left;
                if (income >= 0) {
                    SpriteDrawer drawer(plif);
                    // the plus exists only in the tiny font: its glyph is the upper left third of the sprite
                    int plusSize = size * 9 / 5;
                    int glyph = plusSize * 8 / 25;
                    drawer.draw(&plif->arr277[Sprite_SmallPlus], x + (rateAdvance - glyph) / 2, y + (size - glyph) / 2,
                                plusSize, plusSize, 2, &incomeColor);
                    x += rateAdvance;
                }
                _itoa(income, text, 10);
                drawDigits(plif, text, x, y, size, rateAdvance, &incomeColor);

                int upkeep = player->sub_4C17A0();
                text[0] = '-';
                _itoa(upkeep < 0 ? -upkeep : upkeep, text + 1, 10);
                int width = (int) strlen(text) * rateAdvance;
                drawDigits(plif, text, right - width, y, size, rateAdvance, &upkeepColor);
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
