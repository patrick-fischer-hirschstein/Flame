//
// Created by DiaLight on 6/1/2026.
//
#include <dk2/MyNBitTexture.h>
#include <dk2/text/render/MyStringTexture.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include "patches/opengl/opengl_patch.h"
#include "patches/gui/main/hires_menu.h"
#include "tools/visual_debug.h"


void __cdecl dk2::MyNBitTexture_initWithSurf(MySurface *a1_surf) {
    if (a1_surf) {
        g_MyNBitTexture_myRenderSurface = a1_surf;
        g_MyNBitTexture_lpSurface = a1_surf->lpSurface;
        MyNBitTexture_AABB_sub_5B3510(NULL);
        switch (g_MyNBitTexture_myRenderSurface->desc.dwRGBBitCount) {
            case 16:
                pMyNBitTexture = (MyNBitTexture *) &My16BitTexture_instance;
                g_MyRgbaBitMask_instance.init(g_MyNBitTexture_myRenderSurface);
                break;
            case 24:
                pMyNBitTexture = (MyNBitTexture *) &My24BitTexture_instance;
                g_MyRgbaBitMask_instance.init(g_MyNBitTexture_myRenderSurface);
                break;
            case 32:
                pMyNBitTexture = (MyNBitTexture *) &My32BitTexture_instance;
                g_MyRgbaBitMask_instance.init(g_MyNBitTexture_myRenderSurface);
                break;
            default:
                pMyNBitTexture = (MyNBitTexture *) &My8BitTexture_instance;
                g_MyRgbaBitMask_instance.init(g_MyNBitTexture_myRenderSurface);
                break;
        }
    } else {
        g_MyNBitTexture_myRenderSurface = NULL;
    }
}

void __cdecl dk2::MyNBitTexture_initWithSurfEx(MyDdSurfaceEx *surf) {
    if (surf) {
        g_MyNBitTexture_myRenderSurface = surf->updateDesc();
        g_MyNBitTexture_lpSurface = g_MyNBitTexture_myRenderSurface->lpSurface;
        g_MyNBitTexture_surf_f0 = surf->dd_surf.f0;
        g_MyNBitTexture_surf_f4 = (BYTE *) surf->dd_surf.f4;
        g_MyNBitTexture_surf_f8 = surf->dd_surf.f8;
        g_MyNBitTexture_fill2PaletteMap = (BYTE *) surf->dd_surf.fill2PaletteMap;
        MyNBitTexture_AABB_sub_5B3510(NULL);
        switch (g_MyNBitTexture_myRenderSurface->desc.dwRGBBitCount) {
            case 16:
                pMyNBitTexture = (MyNBitTexture *) &My16BitTexture_instance;
                g_MyRgbaBitMask_instance.init(g_MyNBitTexture_myRenderSurface);
                break;
            case 24:
                pMyNBitTexture = (MyNBitTexture *) &My24BitTexture_instance;
                g_MyRgbaBitMask_instance.init(g_MyNBitTexture_myRenderSurface);
                break;
            case 32:
                pMyNBitTexture = (MyNBitTexture *) &My32BitTexture_instance;
                g_MyRgbaBitMask_instance.init(g_MyNBitTexture_myRenderSurface);
                break;
            default:
                pMyNBitTexture = (MyNBitTexture *) &My8BitTexture_instance;
                g_MyRgbaBitMask_instance.init(g_MyNBitTexture_myRenderSurface);
                break;
        }
    } else {
        g_MyNBitTexture_myRenderSurface = NULL;
    }
}

char dk2::CFrontEndComponent::drawText(MyStringTexture *mst) {
    int status;

    if ((g_lazyInitFlags & 1) == 0) {
        g_lazyInitFlags |= 1u;
        g_MyTextRenderer_instance_70D608.constructor();
        atexit(unknown_libname_17);
    }
    if ((g_lazyInitFlags & 2) == 0) {
        g_lazyInitFlags |= 2u;
        g_mySurface_0.constructor_empty();
        atexit(nullsub_17);
    }
    if ((g_lazyInitFlags & 4) == 0) {
        g_lazyInitFlags |= 4u;
        g_surf_a4.constructor_empty();
        atexit(nullsub_16);
    }
    switch (mst->fontObjType) {
        case 1: break;
        case 2: g_curFontObj = &g_FontObj2_instance; break;
        case 3: g_curFontObj = &g_FontObj3_instance; break;
        case 4: g_curFontObj = &g_FontObj4_instance; break;
        case 5: g_curFontObj = &g_FontObj5_instance; break;
        case 6: g_curFontObj = &g_FontObj6_instance; break;
        case 7: g_curFontObj = &g_FontObj7_instance; break;
        case 8: g_curFontObj = &g_FontObj8_instance; break;
        case 9: g_curFontObj = &g_FontObj9_instance; break;
        default:
            return 0;
    }

    g_curFontObj->reset_f10(&status);
    g_mySurface_p2 = g_MyNBitTexture_myRenderSurface;
    MyNBitTexture_initWithSurf(mst->surf_360C);
    switch (mst->fld21_2) {
        case 0:
            g_MyTextRenderer_instance_70D608.selectMyCR(&status, 0);
            g_MyTextRenderer_instance_70D608.selectMyTR(&status, 2);
            break;
        case 1:
            g_MyTextRenderer_instance_70D608.selectMyCR(&status, 1);
            g_MyTextRenderer_instance_70D608.selectMyTR(&status, 2);
            break;
        case 2:
            g_MyTextRenderer_instance_70D608.selectMyCR(&status, 2);
            g_MyTextRenderer_instance_70D608.selectMyTR(&status, 2);
            break;
        case 3:
            g_MyTextRenderer_instance_70D608.selectMyCR(&status, 3);
            g_MyTextRenderer_instance_70D608.selectMyTR(&status, 3);
            break;
        default:
            break;
    }
    g_curFontObj->setColor(&status, mst->pColor14);

    g_MyTextRenderer_instance_70D608.renderText(
            &status, mst->aabb,
            (uint8_t *) mst->string_MB,
            g_curFontObj, mst->cur_aabb);

    mst->cur_aabb->minX -= 6;
    mst->cur_aabb->maxX += 6;
    mst->cur_aabb->minY -= 6;
    mst->cur_aabb->maxY += 6;

    if (*mst->surf_360C->subSurface(&status, &g_mySurface_0, mst->cur_aabb) < 0) return 0;
    if (*mst->surf_39A4->subSurface(&status, &g_surf_a4, mst->cur_aabb) < 0) return 0;

    int f1C_fld1C_3 = mst->fld1C_3 ? (uint8_t) mst->fld1C_3 : 3;

    if(patch::opengl_patch::enabled) {
//        dump(*mst->surf_360C, "text1");  // text
//        dump(*mst->surf_39A4, "text1");  // empty
    }

    if (mst->pColor18) {
        this->cglow.sub_5524F0(&status, &g_surf_a4, &g_mySurface_0, f1C_fld1C_3, mst->pColor18);
    } else {
        this->cglow.sub_5524F0(
                &status,
                &g_surf_a4, &g_mySurface_0,
                f1C_fld1C_3, &this->color30332
        );
    }

    if(patch::opengl_patch::enabled) {
//        dump(*mst->surf_360C, "text2");  // text
//        dump(*mst->surf_39A4, "text2");  // blurred
    }

    this->cglow.sub_552620(&status, &g_mySurface_0, &g_surf_a4, 1.0);

    if(patch::opengl_patch::enabled) {
//        dump(*mst->surf_360C, "text3");  // blurred
//        dump(*mst->surf_39A4, "text3");  // blurred
    }

    g_curFontObj->checkFlag8(&status);
    g_MyTextRenderer_instance_70D608.renderText(
            &status, mst->aabb,
            (uint8_t *) mst->string_MB,
            g_curFontObj, NULL);
    patch::hires_menu::bakeGlowText(
            mst->surf_360C, mst->cur_aabb, &g_MyTextRenderer_instance_70D608, *mst->aabb,
            (uint8_t *) mst->string_MB, g_curFontObj,
            f1C_fld1C_3, mst->pColor18 ? mst->pColor18 : &this->color30332);


    if(patch::opengl_patch::enabled) {
//        dump(*mst->surf_360C, "text4");  // text + blur
//        dump(*mst->surf_39A4, "text4");  // blurred
    }

    g_curFontObj->setColor(&status, &this->color5FF4);
    MyNBitTexture_initWithSurf(g_mySurface_p2);
    return 1;
}


char dk2::MyNBitTexture::f4_5C4D40(AABB *aabb, Bgraf a3_color) {
    if ((g_MyNBitTexture_surf_f0 & 4) != 0) {
        return this->v_f8(aabb, a3_color);
    } else {
        return this->v_fC(aabb, a3_color);
    }
}

int dk2::MyNBitTexture::f8_5C08E0(AABB *aabb, Bgraf a3_color) {
    int w = AABB_getWidth(aabb);
    int h = AABB_getHeight(aabb);
    this->v_f20(aabb->minX, aabb->minY, w - 1, a3_color);
    this->v_f24(aabb->maxX - 1, aabb->minY, h - 1, a3_color);
    this->v_f20(aabb->minX + 1, aabb->maxY - 1, w - 1, a3_color);
    return this->v_f24(aabb->minX, aabb->minY + 1, h - 1, a3_color);
}

unsigned __int8 dk2::MyNBitTexture::f10_5C1400(int a2, int a3, int a4, Bgraf color) {
    if ((g_MyNBitTexture_surf_f0 & 4) != 0) {
        return (unsigned __int8) this->v_f14(a2, a3, a4, color);
    } else {
        return this->v_f18(a2, a3, a4, color);
    }
}


namespace {

    // The 2d layer of the main menu is drawn scaled (see patches/gui/main/hires_menu.cpp):
    // positions are given for 640x480, a line is more than one pixel wide

    int fillRect(int minX, int minY, int maxX, int maxY, dk2::Bgraf color) {
        dk2::AABB area {minX, minY, maxX, maxY};
        if (area.minX >= area.maxX || area.minY >= area.maxY) return 0;
        if (!dk2::AABB_isIntersectsWithScreen(&area)) return 0;
        return dk2::pMyNBitTexture->v_fC(&area, color);
    }

    int scaledOutline(const dk2::AABB &area, dk2::Bgraf color) {
        int lw = patch::hires_menu::lineWidth();
        if (area.maxX - area.minX <= 2 * lw || area.maxY - area.minY <= 2 * lw) {
            return fillRect(area.minX, area.minY, area.maxX, area.maxY, color);
        }
        fillRect(area.minX, area.minY, area.maxX, area.minY + lw, color);
        fillRect(area.minX, area.maxY - lw, area.maxX, area.maxY, color);
        fillRect(area.minX, area.minY + lw, area.minX + lw, area.maxY - lw, color);
        return fillRect(area.maxX - lw, area.minY + lw, area.maxX, area.maxY - lw, color);
    }

}

char __cdecl dk2::static_MyNBitTexture_f0(int x, int y, Bgraf color) {
    if (patch::hires_menu::isGuiTarget()) {
        int lw = patch::hires_menu::lineWidth();
        x = patch::hires_menu::scalePos(x);
        y = patch::hires_menu::scalePos(y);
        return (char) fillRect(x, y, x + lw, y + lw, color);
    }
    return pMyNBitTexture->v_f0(x, y, color);
}

int __cdecl dk2::static_MyNBitTexture_f4(AABB *a1, Bgraf a2_color) {
    if (patch::hires_menu::isGuiTarget()) {
        AABB area = patch::hires_menu::scaleAabb(*a1);
        if ((g_MyNBitTexture_surf_f0 & 4) != 0) return scaledOutline(area, a2_color);
        return fillRect(area.minX, area.minY, area.maxX, area.maxY, a2_color);
    }
    if (!AABB_isIntersectsWithScreen(a1)) return 0;
    return pMyNBitTexture->v_f4(a1, a2_color);
}

int __cdecl dk2::static_MyNBitTexture_f8(AABB *a1, Bgraf a2) {
    if (patch::hires_menu::isGuiTarget()) {
        return scaledOutline(patch::hires_menu::scaleAabb(*a1), a2);
    }
    if (!AABB_isIntersectsWithScreen(a1)) return 0;
    return pMyNBitTexture->v_f8(a1, a2);
}

int __cdecl dk2::static_MyNBitTexture_f1C(int a1, int a2, int a3, int a4, Bgraf a5_color) {
    if (patch::hires_menu::isGuiTarget()) {
        a1 = patch::hires_menu::scalePos(a1);
        a2 = patch::hires_menu::scalePos(a2);
        a3 = patch::hires_menu::scalePos(a3);
        a4 = patch::hires_menu::scalePos(a4);
    }
    AABB v6;
    v6.minX = a1;
    v6.minY = a2;
    v6.maxX = a3;
    v6.maxY = a4;
    if (!AABB_isIntersectsWithScreen(&v6)) return 0;
    return pMyNBitTexture->v_f1C(a1, a2, a3, a4, a5_color);
}

__int16 __cdecl dk2::static_MyNBitTexture_f20(int a1, int a2, int a3, Bgraf a4_color) {
    if (patch::hires_menu::isGuiTarget()) {  // horizontal line
        int minX = patch::hires_menu::scalePos(a1);
        int minY = patch::hires_menu::scalePos(a2);
        int maxX = patch::hires_menu::scalePos(a1 + a3);
        return (__int16) fillRect(minX, minY, maxX, minY + patch::hires_menu::lineWidth(), a4_color);
    }
    AABB v6;
    v6.minX = a1;
    v6.minY = a2;
    v6.maxX = a3 + a1;
    v6.maxY = a2 + 1;
    if (!AABB_isIntersectsWithScreen(&v6)) return 0;
    return (uint16_t) pMyNBitTexture->v_f20(a1, a2, a3, a4_color);
}

int __cdecl dk2::static_MyNBitTexture_f24(int a1, int a2, int a3, Bgraf a4_color) {
    if (patch::hires_menu::isGuiTarget()) {  // vertical line
        int minX = patch::hires_menu::scalePos(a1);
        int minY = patch::hires_menu::scalePos(a2);
        int maxY = patch::hires_menu::scalePos(a2 + a3);
        return fillRect(minX, minY, minX + patch::hires_menu::lineWidth(), maxY, a4_color);
    }
    AABB v5;
    v5.minX = a1;
    v5.minY = a2;
    v5.maxX = a1 + 1;
    v5.maxY = a3 + a2;
    if (!AABB_isIntersectsWithScreen(&v5)) return 0;
    return pMyNBitTexture->v_f24(a1, a2, a3, a4_color);
}

int __cdecl dk2::static_MyNBitTexture_f10(int a1_mouseX, int a2_mouseY, int a3, Bgraf color) {
    if (patch::hires_menu::isGuiTarget()) {
        a1_mouseX = patch::hires_menu::scalePos(a1_mouseX);
        a2_mouseY = patch::hires_menu::scalePos(a2_mouseY);
        a3 = patch::hires_menu::scalePos(a3);
    }
    AABB v5;
    v5.minY = a2_mouseY - a3;
    v5.minX = a1_mouseX - a3;
    v5.maxX = a3 + a1_mouseX;
    v5.maxY = a3 + a2_mouseY;
    if (!AABB_isIntersectsWithScreen(&v5)) return 0;
    return pMyNBitTexture->v_f10(a1_mouseX, a2_mouseY, a3, color);
}

BYTE *__cdecl dk2::MyNBitTexture_f14_renderIfInScreen(int centerX, int centerY, int size, Bgraf a4) {
    if (patch::hires_menu::isGuiTarget()) {
        centerX = patch::hires_menu::scalePos(centerX);
        centerY = patch::hires_menu::scalePos(centerY);
        size = patch::hires_menu::scalePos(size);
    }
    AABB v5;
    v5.minY = centerY - size;
    v5.minX = centerX - size;
    v5.maxX = size + centerX;
    v5.maxY = size + centerY;
    if (!AABB_isIntersectsWithScreen(&v5)) return 0;
    return pMyNBitTexture->v_f14(centerX, centerY, size, a4);
}

char __cdecl dk2::static_MyNBitTexture_f18(int a1, int a2, int a3, Bgraf color) {
    int lines = 1;
    if (patch::hires_menu::isGuiTarget()) {  // circle
        a1 = patch::hires_menu::scalePos(a1);
        a2 = patch::hires_menu::scalePos(a2);
        a3 = patch::hires_menu::scalePos(a3);
        lines = patch::hires_menu::lineWidth();
    }
    AABB v6;
    v6.minY = a2 - a3;
    v6.minX = a1 - a3;
    v6.maxX = a3 + a1;
    v6.maxY = a3 + a2;
    if (!AABB_isIntersectsWithScreen(&v6)) return 0;
    char result = 0;
    for (int i = 0; i < lines && a3 - i > 0; ++i) {
        result = (uint8_t) pMyNBitTexture->v_f18(a1, a2, a3 - i, color);
    }
    return result;
}

int __cdecl dk2::MyNBitTexture_fC(AABB *a1, Bgraf a2) {
    AABB scaled;
    // the clip rectangle is given in pixels of the surface
    if (a1 != &g_MyNBitTexture_renderSurfAabb && patch::hires_menu::isGuiTarget()) {
        scaled = patch::hires_menu::scaleAabb(*a1);
        a1 = &scaled;
    }
    if (!AABB_isIntersectsWithScreen(a1)) return 0;
    return (uint8_t) pMyNBitTexture->v_fC(a1, a2);
}

// Sets the clip rectangle of the drawing functions. NULL: no clipping
BOOL __cdecl dk2::MySurface_AABB_calc(AABB *a1) {
    AABB surfSize {0, 0, g_surfAabb.maxX - g_surfAabb.minX, g_surfAabb.maxY - g_surfAabb.minY};
    AABB area = surfSize;
    if (a1 != NULL) {
        area = patch::hires_menu::isGuiTarget() ? patch::hires_menu::scaleAabb(*a1) : *a1;
        AABB_normalize(&area);
        if (!AABB_intersect(&area, &surfSize)) AABB_collapseToMax(&area);
    }
    MySurface *surf = g_MyNBitTexture_myRenderSurface;
    g_MyNBitTexture_renderSurfAabb.minX = -g_surfAabb.minX;
    g_MyNBitTexture_renderSurfAabb.minY = -g_surfAabb.minY;
    g_MyNBitTexture_renderSurfAabb.maxX = surf->size.w - g_surfAabb.minX;
    g_MyNBitTexture_renderSurfAabb.maxY = surf->size.h - g_surfAabb.minY;
    BOOL result = AABB_intersect(&g_MyNBitTexture_renderSurfAabb, &area);
    if (!result) {
        g_MyNBitTexture_renderSurfAabb.minX = 0;
        g_MyNBitTexture_renderSurfAabb.minY = 0;
        g_MyNBitTexture_renderSurfAabb.maxX = 0;
        g_MyNBitTexture_renderSurfAabb.maxY = 0;
    }
    return result;
}

char __cdecl dk2::static_MyNBitTexture_f30(int a1, int a2, const char *a3_text, Bgraf a4_color) {
    return pMyNBitTexture->v_f30(a1, a2, a3_text, a4_color);
}

void __cdecl dk2::static_MyNBitTexture_f38(int a1, int a2, int a3) {
    pMyNBitTexture->v_f38(a1, a2, (unsigned __int8 **)a3);
}

void __cdecl dk2::static_MyNBitTexture_f3C(int a1, int a2, int a3, int a4, char a5) {
    pMyNBitTexture->v_f3C(a1, (char **)a2, a3, a4, a5);
}


