//
// Created by DiaLight on 7/12/2026.
//
#include "dk2/button/CButton.h"
#include "dk2/utils/AABB.h"
#include "dk2/gui/CWindow.h"
#include "dk2/gui/CGuiManager.h"
#include "dk2/gui/game/game_layout.h"
#include "dk2_functions.h"
#include "patches/gui/game/hud_fixes.h"

namespace {

    // one of the four buttons in the corners of the minimap of the game
    // the map itself keeps its area: with the x scale it covers the whole disc on wide screens
    bool isMinimapCornerButton(dk2::CButton *btn) {
        if (btn->f51_pWindow->f40_id != GWID_ActivePanel_MiniMap) return false;
        return (void *) btn->f24_renderFun == (void *) &dk2::CButton_render_4129E0;
    }

}

dk2::AABB *dk2::CButton::getScreenAABB(AABB *out) {

    AABB winPos;
    this->f51_pWindow->getScreenPos(&winPos);

    int thisRight = this->pos.x + this->pos.w;
    int thisBottom = this->pos.y + this->pos.h;

    int minX;
    int maxX;
    if ((this->f61_posFlags & 2) != 0) {
        minX = winPos.maxX - thisRight;
        maxX = winPos.maxX - this->pos.x;
    } else {
        minX = winPos.minX + this->pos.x;
        maxX = winPos.minX + thisRight;
    }

    int minY;
    int maxY;
    if ((this->f61_posFlags & 4) != 0) {
        minY = winPos.maxY - thisBottom;
        maxY = winPos.maxY - this->pos.y;
    } else {
        minY = winPos.minY + this->pos.y;
        maxY = winPos.minY + thisBottom;
    }
    if (isMinimapCornerButton(this)) {
        // the frame of the minimap is a square scaled with the screen height
        CGuiManager *gui = this->f51_pWindow->f4A_c_gui_manager;
        minX = patch::hud_fixes::minimapButtonX(minX, gui->width, gui->height);
        maxX = patch::hud_fixes::minimapButtonX(maxX, gui->width, gui->height);
    }
    *out = AABB {minX, minY, maxX, maxY};
    return out;
}
