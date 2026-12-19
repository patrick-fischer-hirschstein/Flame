//
// Main menu in the game resolution, including wide screens
//
// The original front end always runs at 640x480 and gets stretched to the screen. Flame can run
// it at another resolution (flame:menu-res), but the front end is not made for that: fonts and
// art have fixed sizes and a lot of its code works with pixel positions of 640x480.
//
// With this fix the menu uses the game resolution by default. The 3d hall is rendered at the
// full resolution, on a wide screen with more of the hall to the sides (see hires_camera). The
// 2d layer keeps thinking it runs at 640x480:
//  - the gui manager of the front end gets 640x480 as screen size and mouse positions converted
//    to 640x480. The gui manager (shared with the game) reads the screen size and the mouse
//    position on its own, these reads are redirected while the front end runs
//  - the 2d layer is drawn to the centered 4:3 part of the screen. Everything that draws to it
//    scales positions and sizes with screen height / 480:
//      art (MySurface_static_copy): scaled bilinear
//      text (MyTextRenderer): drawn with the font that fits the scaled size. FONT_INGAME<n> has
//        the same glyphs as FONT_FRONTEND<n> and exists in more sizes (up to 72)
//      lines, rectangles, clip rectangles (MyNBitTexture)
//      text of buttons and titles, which is drawn to a surface once: drawn again in the
//        resolution of the screen when the surface is copied to the 2d layer (bakeText)
//      pictures copied with DirectDraw (map preview, briefing, title screen): stretched
//
#include "hires_menu.h"
#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>
#include <dk2/MyLangObj.h>
#include <dk2/MySurface.h>
#include <dk2/CursorDrawer.h>
#include <dk2/MyDdSurfaceEx.h>
#include <dk2/engine/game_engine.h>
#include <dk2/MyWindow.h>
#include <dk2/Obj62C964.h>
#include <dk2/components/CFrontEndComponent.h>
#include <dk2/gui/CGuiManager.h>
#include <dk2/resources/res_idx/ResIdxMap.h>
#include <dk2/text/render/FontObj.h>
#include <dk2/text/render/MyTextRenderer.h>
#include <dk2/utils/AABB.h>
#include <dk2/utils/Pos2i.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include <patches/big_resolution_fix/hires_camera.h>
#include <patches/big_resolution_fix/screen_resolution.h>
#include <patches/logging.h>
#include <tools/flame_config.h>


namespace {

    flame_config::define_flame_option<bool> o_menuFullRes(
        "flame:hires:menu-fullres", flame_config::OG_Config,
        "Main menu in the game resolution\n"
        "The original main menu runs at 640x480 and gets stretched to the screen\n"
        "With this option it uses the game resolution, text and art are scaled to the screen height\n"
        "and wide screens show more of the hall to the sides\n"
        "flame:menu-res still forces a resolution. false: original 640x480 menu\n",
        true
    );

    constexpr int BaseWidth = 640;
    constexpr int BaseHeight = 480;
    constexpr int ResType_Font = 4;

    dk2::CFrontEndComponent *frontEnd = nullptr;
    uint32_t screenWidth = 0;
    uint32_t screenHeight = 0;
    bool active = false;
    bool inGuiDraw = false;
    bool inScaledBlt = false;

    // scale of the 2d layer = scaleNum / scaleDen
    int scaleNum = 1;
    int scaleDen = 1;
    int viewWidth = 0;
    int viewHeight = 0;
    int viewOffsetX = 0;
    int viewOffsetY = 0;

    int scaleRound(int value) {
        int64_t scaled = (int64_t) value * scaleNum * 2 + scaleDen;
        int64_t den = (int64_t) scaleDen * 2;
        int64_t result = scaled / den;
        if (scaled % den < 0) --result;  // floor
        return (int) result;
    }

    int unscaleFloor(int value) {
        int64_t scaled = (int64_t) value * scaleDen;
        int64_t result = scaled / scaleNum;
        if (scaled % scaleNum < 0) --result;
        return (int) result;
    }

    // ---- 640x480 for the gui manager ----

    uint32_t guiWidth = BaseWidth;
    uint32_t guiHeight = BaseHeight;
    dk2::Pos2i guiMouse {0, 0};

    dk2::Pos2i toGui(dk2::Pos2i screen) {
        return {unscaleFloor(screen.x - viewOffsetX), unscaleFloor(screen.y - viewOffsetY)};
    }

    // replaces the call of MyWindow::getMousePos (thiscall without arguments)
    dk2::Pos2i *__fastcall guiMousePosThunk(dk2::MyWindow *window) {
        guiMouse = toGui(*window->getMousePos());
        return &guiMouse;
    }

    // replaces the call of CGuiManager::fun_52C0A0 (thiscall) with the position of a mouse click
    int __fastcall guiClickThunk(dk2::CGuiManager *manager, void *, dk2::Pos2i pos, int key, int isPressed) {
        return manager->fun_52C0A0(toGui(pos), key, isPressed);
    }

    // replaces calls of MyTextRenderer::renderText2 (thiscall), which measures a text
    int *__fastcall measureTextThunk(
        dk2::MyTextRenderer *renderer, void *, int *status, dk2::AABB *aabb, char *str, dk2::FontObj *font,
        dk2::AABB *result
    ) {
        patch::hires_menu::ScaledText scaledText(renderer, aabb, (const uint8_t *) str, font, result);
        return renderer->renderText2(status, aabb, str, font, result);
    }

    void writeCode(uint32_t va, uint32_t value) {
        auto *pos = (uint8_t *) (uintptr_t) va;
        DWORD oldProtect;
        if (!VirtualProtect(pos, 4, PAGE_EXECUTE_READWRITE, &oldProtect)) return;
        memcpy(pos, &value, 4);
        VirtualProtect(pos, 4, oldProtect, &oldProtect);
        FlushInstructionCache(GetCurrentProcess(), pos, 4);
    }

    uint32_t readCode(uint32_t va) {
        uint32_t value;
        memcpy(&value, (const void *) (uintptr_t) va, 4);
        return value;
    }

    // The gui manager copies the screen size of MyWindow in three functions:
    //     0052BC53 mov eax, [00756EEC]  ; CGuiManager::sub_52BC50 (per frame)
    //     0052BC6E mov eax, [00756EF0]
    //     0052BFCB mov esi, [00756EEC]  ; CGuiManager::probably_isCursorAtButton
    //     0052BFE4 mov edi, [00756EF0]
    //     0052C0B0 mov ecx, [00756EEC]  ; CGuiManager::fun_52C0A0 (mouse click)
    //     0052C0BF mov esi, [00756EF0]
    // While the front end runs they read guiWidth / guiHeight instead
    struct SizeRead {
        uint32_t va;  // of the address operand
        uint32_t original;
        const uint32_t *replacement;
    };
    constexpr uint32_t ScreenWidthVa = 0x00756EEC;  // MyWindow_instance.dwWidth
    constexpr uint32_t ScreenHeightVa = 0x00756EF0;  // MyWindow_instance.dwHeight
    const SizeRead sizeReads[] = {
        {0x0052BC53 + 1, ScreenWidthVa, &guiWidth},
        {0x0052BC6E + 1, ScreenHeightVa, &guiHeight},
        {0x0052BFCB + 2, ScreenWidthVa, &guiWidth},
        {0x0052BFE4 + 2, ScreenHeightVa, &guiHeight},
        {0x0052C0B0 + 2, ScreenWidthVa, &guiWidth},
        {0x0052C0BF + 2, ScreenHeightVa, &guiHeight},
    };

    // Mouse positions are screen positions, the gui manager needs them for 640x480:
    //     0052BC99 call 005589E0  ; CGuiManager::sub_52BC50: MyWindow::getMousePos
    //     0052FE21 call 0052C0A0  ; mouse click of the front end: CGuiManager::fun_52C0A0
    // Text that is measured while it is drawn has to be measured with the font it is drawn with:
    //     0053027A call 0062CD80  ; CFrontEndComponent::renderInputField: MyTextRenderer::renderText2
    //     0053B196, 0053B263, 0053B300 call 0062CD80  ; CButton_sub_53AF80
    struct CallPatch {
        uint32_t va;  // of the rel32 operand
        const void *target;
        uint32_t original;
    };
    CallPatch callPatches[] = {
        {0x0052BC99 + 1, (const void *) &guiMousePosThunk, 0},
        {0x0052FE21 + 1, (const void *) &guiClickThunk, 0},
        {0x0053027A + 1, (const void *) &measureTextThunk, 0},
        {0x0053B196 + 1, (const void *) &measureTextThunk, 0},
        {0x0053B263 + 1, (const void *) &measureTextThunk, 0},
        {0x0053B300 + 1, (const void *) &measureTextThunk, 0},
    };
    bool guiPatched = false;

    void restoreGuiCode() {
        if (!guiPatched) return;
        for (const auto &read : sizeReads) {
            writeCode(read.va, read.original);
        }
        for (const auto &call : callPatches) {
            writeCode(call.va, call.original);
        }
        guiPatched = false;
    }

    bool patchGuiCode() {
        if (guiPatched) return true;
        // be sure the code is the expected one
        if ((uintptr_t) &dk2::MyWindow_instance.dwWidth != ScreenWidthVa) return false;
        if ((uintptr_t) &dk2::MyWindow_instance.dwHeight != ScreenHeightVa) return false;
        for (const auto &read : sizeReads) {
            if (readCode(read.va) != read.original) return false;
        }
        for (const auto &call : callPatches) {
            if (*(const uint8_t *) (uintptr_t) (call.va - 1) != 0xE8) return false;
        }
        for (const auto &read : sizeReads) {
            writeCode(read.va, (uint32_t) (uintptr_t) read.replacement);
        }
        for (auto &call : callPatches) {
            call.original = readCode(call.va);
            writeCode(call.va, (uint32_t) ((uintptr_t) call.target - (call.va + 4)));
        }
        guiPatched = true;
        return true;
    }

    // ---- fonts ----

    // Data/Text/Default/FONT_INGAME<size>.bf4 in residx.dat. The fonts FONT_FRONTEND<size> have
    // the same glyphs
    struct FontRes {
        int size;
        int resId;
        dk2::MyTextFont *font;
    };
    FontRes fontResources[] = {
        {10, 1095, nullptr}, {12, 1096, nullptr}, {14, 1097, nullptr}, {16, 1098, nullptr},
        {18, 1099, nullptr}, {20, 1100, nullptr}, {22, 1101, nullptr}, {24, 1102, nullptr},
        {26, 1103, nullptr}, {28, 1104, nullptr}, {36, 1105, nullptr}, {48, 1106, nullptr},
        {72, 1107, nullptr},
    };

    // How a text of a font of the front end is drawn:
    //  - in the "text space": positions of 640x480 times num / den, with the font `font`
    //  - direct: the text space is the screen, the text is drawn sharp but may be a bit smaller
    //    than it should be
    //  - else there is no font of the needed size: the text is drawn to a buffer and resized
    //    from the text space to the screen
    struct TextScale {
        dk2::MyTextFont *font = nullptr;  // nullptr: the original font
        int num = 1;
        int den = 1;
        bool direct = true;
        int size = 0;  // size of the font of the front end, 0: not a font of the front end
    };

    // fonts of the front end, see dk2::loadFonts (00552F10)
    struct MenuFont {
        dk2::MyTextFont **font;
        int size;
        TextScale scale;
    };
    MenuFont menuFonts[] = {
        {&dk2::g_pMyFontText1, 10, {}},  // FONT_FRONTEND10.bf4
        {&dk2::g_pMyFontText2, 12, {}},  // FONT_FRONTEND12.bf4
        {&dk2::g_pMyFontText3, 14, {}},  // FONT_FRONTEND14.bf4
        {&dk2::g_pMyFontText4, 16, {}},  // FONT_INGAME16.bf4
        {&dk2::g_pMyFontText5, 18, {}},  // FONT_INGAME18.bf4
        {&dk2::g_pMyFontText6, 20, {}},  // FONT_FRONTEND20.bf4
        {&dk2::g_pMyFontText7, 24, {}},  // FONT_INGAME24.bf4
        {&dk2::g_pMyFontText8, 28, {}},  // FONT_FRONTEND28.bf4
        {&dk2::g_pMyFontText9, 36, {}},  // FONT_FRONTEND36.bf4
    };

    bool isFontResource(int resId) {
        dk2::ResIdxMap *index = dk2::MyLangObj_lang_instance.resourceIndex;
        if (index == nullptr) return false;
        dk2::ResIdxMapEntry *entry = index->getResourceByIndex(resId);
        return dk2::ResIdxMapEntry_getTextType(entry) == ResType_Font;
    }

    dk2::MyTextFont *loadFont(FontRes &res) {
        if (res.font != nullptr) return res.font;
        if (!isFontResource(res.resId)) return nullptr;
        int status;
        dk2::MyTextFont *font = nullptr;
        if (*dk2::MyLangObj_lang_instance.resolveFont(&status, &font, res.resId) < 0) font = nullptr;
        if (font == nullptr) patch::log::dbg("[hires menu] failed to load font resource %d", res.resId);
        res.font = font;
        return font;
    }

    TextScale resolveTextScale(int size) {
        // wanted size = size * scaleNum / scaleDen
        int64_t wanted = (int64_t) size * scaleNum;
        auto isDirect = [&](int fontSize) {  // not more than 3% bigger and 13% smaller than wanted
            int64_t scaled = (int64_t) fontSize * scaleDen;
            return scaled * 100 <= wanted * 103 && scaled * 113 >= wanted * 100;
        };
        // the biggest font that can be drawn direct, else the smallest bigger one, else the biggest
        FontRes *direct = nullptr;
        FontRes *bigger = nullptr;
        FontRes *biggest = nullptr;
        for (auto &res : fontResources) {
            if (res.size <= size) continue;
            if (loadFont(res) == nullptr) continue;
            if (isDirect(res.size)) direct = &res;
            if (bigger == nullptr && (int64_t) res.size * scaleDen > wanted) bigger = &res;
            biggest = &res;
        }
        TextScale scale;
        scale.size = size;
        FontRes *res = direct != nullptr ? direct : (bigger != nullptr ? bigger : biggest);
        scale.direct = direct != nullptr;
        if (direct == nullptr && isDirect(size)) {  // the original font fits
            res = nullptr;
            scale.direct = true;
        }
        if (res != nullptr) {
            scale.font = res->font;
            scale.num = res->size;
            scale.den = size;
        }
        if (scale.direct) {
            scale.num = scaleNum;
            scale.den = scaleDen;
        }
        return scale;
    }

    void resolveFonts() {
        for (auto &menuFont : menuFonts) {
            menuFont.scale = resolveTextScale(menuFont.size);
        }
    }

    // the text scale of fonts that are not of the front end: resized from 640x480
    const TextScale unknownFontScale {nullptr, 1, 1, false, 0};

    const TextScale &findTextScale(const dk2::MyTextFont *font) {
        for (const auto &menuFont : menuFonts) {
            if (*menuFont.font == font) return menuFont.scale;
        }
        return unknownFontScale;
    }

    int mulFloor(int value, int num, int den) {
        int64_t scaled = (int64_t) value * num;
        int64_t result = scaled / den;
        if (scaled % den < 0) --result;
        return (int) result;
    }

    int mulCeil(int value, int num, int den) { return -mulFloor(-value, num, den); }

    int mulRound(int value, int num, int den) {
        int64_t scaled = (int64_t) value * num * 2 + den;
        int64_t den2 = (int64_t) den * 2;
        int64_t result = scaled / den2;
        if (scaled % den2 < 0) --result;
        return (int) result;
    }

    dk2::AABB mulAabb(const dk2::AABB &aabb, int num, int den) {
        return {
            mulRound(aabb.minX, num, den), mulRound(aabb.minY, num, den),
            mulRound(aabb.maxX, num, den), mulRound(aabb.maxY, num, den)
        };
    }

    // ---- pixels ----

    // bilinear, colors weighted with their alpha
    void resample(
        const void *src, int srcPitch, int srcW, int srcH, uint32_t *dst, int dstW, int dstH
    ) {
        auto pixel = [&](int x, int y) -> uint32_t {
            if (x < 0) x = 0; else if (x >= srcW) x = srcW - 1;
            if (y < 0) y = 0; else if (y >= srcH) y = srcH - 1;
            return ((const uint32_t *) ((const char *) src + y * srcPitch))[x];
        };
        for (int dy = 0; dy < dstH; ++dy) {
            // center of the destination pixel in source coordinates, 8 bit fraction
            int64_t sy = ((int64_t) (2 * dy + 1) * srcH * 256) / (2 * dstH) - 128;
            int y0 = (int) (sy >> 8);
            uint32_t fy = (uint32_t) (sy & 0xFF);
            for (int dx = 0; dx < dstW; ++dx) {
                int64_t sx = ((int64_t) (2 * dx + 1) * srcW * 256) / (2 * dstW) - 128;
                int x0 = (int) (sx >> 8);
                uint32_t fx = (uint32_t) (sx & 0xFF);
                uint32_t p[4] = {pixel(x0, y0), pixel(x0 + 1, y0), pixel(x0, y0 + 1), pixel(x0 + 1, y0 + 1)};
                uint32_t out = 0;
                if ((p[0] | p[1] | p[2] | p[3]) >> 24 != 0) {
                    uint32_t w[4] = {(256 - fx) * (256 - fy), fx * (256 - fy), (256 - fx) * fy, fx * fy};
                    uint64_t a = 0, c0 = 0, c1 = 0, c2 = 0;
                    for (int i = 0; i < 4; ++i) {
                        uint64_t wa = (uint64_t) w[i] * (p[i] >> 24);
                        a += wa;
                        c0 += wa * (p[i] & 0xFF);
                        c1 += wa * ((p[i] >> 8) & 0xFF);
                        c2 += wa * ((p[i] >> 16) & 0xFF);
                    }
                    if (a != 0) {
                        uint32_t alpha = (uint32_t) ((a + 32768) >> 16);
                        if (alpha > 255) alpha = 255;
                        out = (alpha << 24) | ((uint32_t) (c2 / a) << 16) | ((uint32_t) (c1 / a) << 8)
                            | (uint32_t) (c0 / a);
                    }
                }
                dst[(size_t) dy * dstW + dx] = out;
            }
        }
    }

    // average of the source pixels of each destination pixel, for making a picture smaller
    void shrink(const uint32_t *src, int srcW, int srcH, uint32_t *dst, int dstW, int dstH) {
        for (int dy = 0; dy < dstH; ++dy) {
            int y0 = (int) ((int64_t) dy * srcH / dstH);
            int y1 = (int) (((int64_t) (dy + 1) * srcH + dstH - 1) / dstH);
            if (y1 > srcH) y1 = srcH;
            if (y1 <= y0) y1 = y0 + 1;
            for (int dx = 0; dx < dstW; ++dx) {
                int x0 = (int) ((int64_t) dx * srcW / dstW);
                int x1 = (int) (((int64_t) (dx + 1) * srcW + dstW - 1) / dstW);
                if (x1 > srcW) x1 = srcW;
                if (x1 <= x0) x1 = x0 + 1;
                uint64_t a = 0, c0 = 0, c1 = 0, c2 = 0;
                for (int y = y0; y < y1; ++y) {
                    const uint32_t *line = src + (size_t) y * srcW;
                    for (int x = x0; x < x1; ++x) {
                        uint32_t p = line[x];
                        uint32_t pa = p >> 24;
                        a += pa;
                        c0 += (uint64_t) pa * (p & 0xFF);
                        c1 += (uint64_t) pa * ((p >> 8) & 0xFF);
                        c2 += (uint64_t) pa * ((p >> 16) & 0xFF);
                    }
                }
                uint32_t out = 0;
                if (a != 0) {
                    uint32_t count = (uint32_t) ((y1 - y0) * (x1 - x0));
                    uint32_t alpha = (uint32_t) ((a + count / 2) / count);
                    out = (alpha << 24) | ((uint32_t) (c2 / a) << 16) | ((uint32_t) (c1 / a) << 8) | (uint32_t) (c0 / a);
                }
                dst[(size_t) dy * dstW + dx] = out;
            }
        }
    }

    dk2::MySurface bufferSurface(uint32_t *pixels, int width, int height) {
        dk2::MySurface surf;
        dk2::Size2i size {width, height};
        surf.constructor(&size, &dk2::g_confSurfDesc_bgra32, pixels, width * 4);
        return surf;
    }

    // ---- target of the drawing functions ----

    struct DrawTarget {
        dk2::MySurface *surf;
        dk2::AABB surfAabb;
        dk2::AABB clip;
        void *pixels;

        DrawTarget() {
            surf = dk2::g_MyNBitTexture_myRenderSurface;
            surfAabb = dk2::g_surfAabb;
            clip = dk2::g_MyNBitTexture_renderSurfAabb;
            pixels = dk2::g_MyNBitTexture_lpSurface;
        }
        void restore() const {
            dk2::MyNBitTexture_initWithSurf(surf);
            if (surf == nullptr) return;
            dk2::g_surfAabb = surfAabb;
            dk2::g_MyNBitTexture_renderSurfAabb = clip;
            dk2::g_MyNBitTexture_lpSurface = pixels;
        }
    };

    // ---- text ----

    bool inTextCall = false;  // the text renderer is called by this file

    // Draws a text to a surface. Restores the target of the drawing functions
    void drawTextToSurface(
        dk2::MyTextRenderer *renderer, int *pstatus, dk2::MySurface &target, dk2::AABB box, const uint8_t *text,
        dk2::FontObj *font, dk2::MyTextFont *textFont, dk2::AABB *result
    ) {
        DrawTarget previous;
        dk2::MyNBitTexture_initWithSurf(&target);
        dk2::MyTextFont *originalFont = font->font;
        if (textFont != nullptr) font->font = textFont;
        bool wasInTextCall = inTextCall;
        inTextCall = true;
        renderer->renderText(pstatus, &box, (uint8_t *) text, font, result);
        inTextCall = wasInTextCall;
        font->font = originalFont;
        previous.restore();
    }

    // Fonts of different sizes do not have exactly the same proportions: a text that fits to
    // its box at 640x480 can need one more line with the font of the screen, and then it does not
    // fit to the layout. Such a text gets a text space with some more room (it is drawn a bit
    // smaller and resized), at last the original font.
    // Key: font, box, settings of the renderer and text. Value: index of the room
    std::unordered_map<uint64_t, uint8_t> fitCache;
    constexpr int FitRooms[] = {100, 102, 104, 106, 109, 112, 116};
    constexpr uint8_t FitOriginal = 255;
    constexpr size_t FitCacheLimit = 8192;

    int measureTextHeight(
        dk2::MyTextRenderer *renderer, const dk2::AABB &box, const uint8_t *text, dk2::FontObj *font,
        dk2::MyTextFont *textFont
    ) {
        dk2::AABB area = box;
        dk2::AABB region {0, 0, 0, 0};
        dk2::MyTextFont *originalFont = font->font;
        if (textFont != nullptr) font->font = textFont;
        int status;
        renderer->renderText2(&status, &area, (char *) text, font, &region);
        font->font = originalFont;
        return region.maxY - region.minY;
    }

    TextScale roomScale(const TextScale &scale, uint8_t fit) {
        if (fit == 0) return scale;
        if (fit == FitOriginal) return {nullptr, 1, 1, false, scale.size};
        TextScale result = scale;
        result.num = scale.num * FitRooms[fit];
        result.den = scale.den * 100;
        result.direct = false;
        return result;
    }

    // The text scale for a text in a box (640x480 units)
    TextScale fitTextScale(
        dk2::MyTextRenderer *renderer, const dk2::AABB &box, const uint8_t *text, dk2::FontObj *font
    ) {
        const TextScale &scale = findTextScale(font->font);
        if (scale.size == 0 || text == nullptr || *text == 0) return scale;
        if (scale.font == nullptr && scale.num == scale.den) return scale;  // the layout of 640x480

        uint64_t key = 14695981039346656037ull;
        auto mix = [&](uint64_t value) {
            for (int i = 0; i < 8; ++i) {
                key = (key ^ (value & 0xFF)) * 1099511628211ull;
                value >>= 8;
            }
        };
        mix((uintptr_t) font->font);
        mix((uint32_t) (box.maxX - box.minX));
        mix((uint32_t) (box.maxY - box.minY));
        mix((uintptr_t) renderer->myCR);
        mix((uintptr_t) renderer->myTR);
        mix((uintptr_t) renderer->myDR);
        mix(renderer->f64);
        mix(renderer->f68);
        mix((uint8_t) renderer->f74);
        for (const uint8_t *c = text; *c != 0; ++c) key = (key ^ *c) * 1099511628211ull;
        auto found = fitCache.find(key);
        if (found != fitCache.end()) return roomScale(scale, found->second);

        // one more line: about the size of the font higher
        int nominal = measureTextHeight(renderer, box, text, font, nullptr);
        uint8_t fit = FitOriginal;
        for (uint8_t i = 0; i < sizeof(FitRooms) / sizeof(FitRooms[0]); ++i) {
            TextScale room = roomScale(scale, i);
            int height = measureTextHeight(renderer, mulAabb(box, room.num, room.den), text, font, room.font);
            int64_t more = (int64_t) height * room.den - (int64_t) nominal * room.num;
            if (more * 10 <= (int64_t) scale.size * room.num * 6) {
                fit = i;
                break;
            }
        }
        if (fitCache.size() >= FitCacheLimit) fitCache.clear();
        fitCache[key] = fit;
        return roomScale(scale, fit);
    }

    std::vector<uint32_t> textBuffer;
    std::vector<uint32_t> matteBuffer;
    std::vector<uint32_t> resizeBuffer;

    // Draws a text to textBuffer (width x height), which is transparent where no text is, for
    // text that is drawn over the picture of the screen.
    // The text renderer either writes the coverage of a glyph to the alpha channel or blends the
    // glyph with what is there and keeps the alpha channel: draw on black and on white, the
    // difference tells how much of the background is left
    void drawTextLayer(
        dk2::MyTextRenderer *renderer, int *pstatus, int width, int height, const dk2::AABB &box,
        const uint8_t *text, dk2::FontObj *font, dk2::MyTextFont *textFont, dk2::AABB *result
    ) {
        size_t count = (size_t) width * height;
        textBuffer.assign(count, 0xFF000000u);
        matteBuffer.assign(count, 0xFFFFFFFFu);
        dk2::MySurface black = bufferSurface(textBuffer.data(), width, height);
        dk2::MySurface white = bufferSurface(matteBuffer.data(), width, height);
        int status;
        drawTextToSurface(renderer, &status, white, box, text, font, textFont, NULL);
        drawTextToSurface(renderer, pstatus, black, box, text, font, textFont, result);
        for (size_t i = 0; i < count; ++i) {
            uint32_t b = textBuffer[i];
            uint32_t w = matteBuffer[i];
            if (b == 0xFF000000u && w == 0xFFFFFFFFu) {
                textBuffer[i] = 0;
                continue;
            }
            int left = (int) (w & 0xFF) - (int) (b & 0xFF) + (int) ((w >> 8) & 0xFF) - (int) ((b >> 8) & 0xFF)
                + (int) ((w >> 16) & 0xFF) - (int) ((b >> 16) & 0xFF);
            int alpha = 255 - (left + 1) / 3;
            if (alpha <= 0) {
                textBuffer[i] = 0;
                continue;
            }
            if (alpha > 255) alpha = 255;
            uint32_t out = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                uint32_t c = ((b >> shift) & 0xFF) * 255 / (uint32_t) alpha;
                if (c > 255) c = 255;
                out |= c << shift;
            }
            uint32_t written = b >> 24;  // coverage, or 255 if the alpha channel was kept
            textBuffer[i] = out | (((uint32_t) alpha * written + 127) / 255) << 24;
        }
    }

    // Draws a text over the content of a buffer that shows the part `cover` (640x480 units) of
    // a surface in the resolution of the screen. box: text box on that surface
    void drawTextToBuffer(
        dk2::MyTextRenderer *renderer, const dk2::AABB &box, const uint8_t *text, dk2::FontObj *font,
        const dk2::AABB &cover, uint32_t *pixels, int width, int height
    ) {
        const TextScale scale = fitTextScale(renderer, box, text, font);
        int status;
        if (scale.direct) {
            dk2::MySurface target = bufferSurface(pixels, width, height);
            dk2::AABB textBox = patch::hires_menu::scaleAabb(box);
            int originX = scaleRound(cover.minX);
            int originY = scaleRound(cover.minY);
            textBox.minX -= originX;
            textBox.maxX -= originX;
            textBox.minY -= originY;
            textBox.maxY -= originY;
            drawTextToSurface(renderer, &status, target, textBox, text, font, scale.font, NULL);
            return;
        }
        // Draw in the text space and resize. The text renderer has modes that mix the text with
        // what is there, so it gets the content of the buffer to draw on
        int originX = mulFloor(cover.minX, scale.num, scale.den);
        int originY = mulFloor(cover.minY, scale.num, scale.den);
        int textW = mulCeil(cover.maxX, scale.num, scale.den) - originX;
        int textH = mulCeil(cover.maxY, scale.num, scale.den) - originY;
        if (textW < 1 || textH < 1 || (int64_t) textW * textH > 16 * 1024 * 1024) return;
        dk2::AABB textBox = mulAabb(box, scale.num, scale.den);
        textBox.minX -= originX;
        textBox.maxX -= originX;
        textBox.minY -= originY;
        textBox.maxY -= originY;
        textBuffer.resize((size_t) textW * textH);
        resample(pixels, width * 4, width, height, textBuffer.data(), textW, textH);
        dk2::MySurface target = bufferSurface(textBuffer.data(), textW, textH);
        drawTextToSurface(renderer, &status, target, textBox, text, font, scale.font, NULL);
        resample(textBuffer.data(), textW * 4, textW, textH, pixels, width, height);
    }

    // ---- scaled pictures ----

    // What is needed to draw a text again, see bakeText
    struct TextRecipe {
        std::vector<uint8_t> text;
        dk2::AABB box {};
        alignas(4) uint8_t font[sizeof(dk2::FontObj)] {};
        dk2::MyCRBase *cr = nullptr;
        dk2::MyTRBase *tr = nullptr;
        dk2::MyDRBase *dr = nullptr;
        uint32_t f64 = 0;
        uint32_t f68 = 0;
        char f74 = 0;
        bool glow = false;
        int glowSize = 0;
        dk2::Bgraf glowColor {};
    };

    // A part of a surface in the resolution of the screen: resized, or with a recipe the text
    // that was drawn to it (the pixels are made when they are needed)
    struct ScaledArt {
        const void *pixels;
        int pitch;
        int width;
        int height;
        dk2::AABB area;
        uint32_t hash;
        int scaledWidth;
        int scaledHeight;
        uint32_t lastUse;
        std::vector<uint32_t> scaled;
        std::unique_ptr<TextRecipe> recipe;
    };
    std::vector<ScaledArt> artCache;
    constexpr size_t ArtLimit = 512;  // resized pictures
    constexpr size_t RecipeLimit = 2048;
    constexpr size_t PixelBudget = 20u * 1024 * 1024;  // 80 MB
    size_t artCount = 0;
    size_t recipeCount = 0;
    size_t cachePixels = 0;
    uint32_t frame = 0;
    bool inScaledCopy = false;

    void clearArtCache() {
        artCache.clear();
        artCount = 0;
        recipeCount = 0;
        cachePixels = 0;
    }

    void eraseArt(const std::function<bool(const ScaledArt &)> &condition) {
        std::erase_if(artCache, [&](const ScaledArt &art) {
            if (!condition(art)) return false;
            cachePixels -= art.scaled.size();
            --(art.recipe ? recipeCount : artCount);
            return true;
        });
    }

    // removes what was not used for the longest time
    void trimCache() {
        if (artCount <= ArtLimit && recipeCount <= RecipeLimit && cachePixels <= PixelBudget) return;
        std::vector<uint32_t> uses;
        for (const auto &art : artCache) {
            if (art.lastUse != frame) uses.push_back(art.lastUse);
        }
        if (uses.empty()) return;
        std::sort(uses.begin(), uses.end());
        uint32_t limit = uses[uses.size() / 2];  // the older half
        if (artCount > ArtLimit) {
            eraseArt([&](const ScaledArt &art) { return !art.recipe && art.lastUse != frame && art.lastUse <= limit; });
        }
        if (recipeCount > RecipeLimit) {
            eraseArt([&](const ScaledArt &art) { return art.recipe && art.lastUse != frame && art.lastUse <= limit; });
        }
        if (cachePixels > PixelBudget) {
            eraseArt([&](const ScaledArt &art) { return !art.recipe && art.lastUse != frame && art.lastUse <= limit; });
            for (auto &art : artCache) {  // a text can be drawn again
                if (!art.recipe || art.lastUse == frame || art.lastUse > limit) continue;
                cachePixels -= art.scaled.size();
                art.scaled = {};
            }
        }
    }

    uint32_t hashArea(const dk2::MySurface &src, const dk2::AABB &area) {
        uint32_t hash = 2166136261u;
        for (int y = area.minY; y < area.maxY; ++y) {
            auto *line = (const uint32_t *) ((const char *) src.lpSurface + y * src.lPitch) + area.minX;
            for (int x = area.minX; x < area.maxX; ++x) {
                hash = (hash ^ *line++) * 16777619u;
            }
        }
        return hash;
    }

    ScaledArt &addScaledArt(const dk2::MySurface &src, const dk2::AABB &area, uint32_t hash) {
        ScaledArt &art = artCache.emplace_back();
        art.pixels = src.lpSurface;
        art.pitch = src.lPitch;
        art.width = src.size.w;
        art.height = src.size.h;
        art.area = area;
        art.hash = hash;
        art.lastUse = frame;
        art.scaledWidth = scaleRound(area.maxX) - scaleRound(area.minX);
        art.scaledHeight = scaleRound(area.maxY) - scaleRound(area.minY);
        if (art.scaledWidth < 1) art.scaledWidth = 1;
        if (art.scaledHeight < 1) art.scaledHeight = 1;
        return art;
    }

    void drawRecipe(ScaledArt &art) {
        TextRecipe &recipe = *art.recipe;
        int width = art.scaledWidth;
        int height = art.scaledHeight;
        art.scaled.assign((size_t) width * height, 0);
        cachePixels += art.scaled.size();
        uint32_t *pixels = art.scaled.data();
        auto *font = (dk2::FontObj *) recipe.font;
        const uint8_t *text = recipe.text.data();

        alignas(4) uint8_t rendererBuf[sizeof(dk2::MyTextRenderer)];
        auto *renderer = (dk2::MyTextRenderer *) rendererBuf;
        renderer->constructor();
        renderer->myCR = recipe.cr;
        renderer->myTR = recipe.tr;
        renderer->myDR = recipe.dr;
        renderer->f64 = recipe.f64;
        renderer->f68 = recipe.f68;
        renderer->f74 = recipe.f74;

        if (recipe.glow && frontEnd != nullptr) {
            // The glow is made from the plain text. It is a blur: make it at 640x480 with the
            // functions of the game from the text in the resolution of the screen, then it has
            // the look of the original and fits to the text
            uint32_t hasFlag8 = font->hasFlag8;
            font->hasFlag8 = 0;
            drawTextToBuffer(renderer, recipe.box, text, font, art.area, pixels, width, height);
            font->hasFlag8 = hasFlag8;
            int smallW = art.area.maxX - art.area.minX;
            int smallH = art.area.maxY - art.area.minY;
            std::vector<uint32_t> plain((size_t) smallW * smallH);
            std::vector<uint32_t> glow((size_t) smallW * smallH, 0);
            shrink(pixels, width, height, plain.data(), smallW, smallH);
            dk2::MySurface plainSurf = bufferSurface(plain.data(), smallW, smallH);
            dk2::MySurface glowSurf = bufferSurface(glow.data(), smallW, smallH);
            int status;
            frontEnd->cglow.sub_5524F0(&status, &glowSurf, &plainSurf, recipe.glowSize, &recipe.glowColor);
            frontEnd->cglow.sub_552620(&status, &plainSurf, &glowSurf, 1.0);
            resample(plain.data(), smallW * 4, smallW, smallH, pixels, width, height);
        }
        drawTextToBuffer(renderer, recipe.box, text, font, art.area, pixels, width, height);
        renderer->destructor();
    }

    ScaledArt &getScaledArt(const dk2::MySurface &src, const dk2::AABB &area) {
        uint32_t hash = hashArea(src, area);
        ScaledArt *found = nullptr;
        for (auto &art : artCache) {
            if (art.pixels != src.lpSurface || art.hash != hash) continue;
            if (art.pitch != src.lPitch || art.width != src.size.w || art.height != src.size.h) continue;
            if (memcmp(&art.area, &area, sizeof(area)) != 0) continue;
            found = &art;
            break;
        }
        if (found == nullptr) {
            found = &addScaledArt(src, area, hash);
            ++artCount;
        }
        found->lastUse = frame;
        if (found->scaled.empty()) {
            if (found->recipe) {
                drawRecipe(*found);
            } else {
                found->scaled.resize((size_t) found->scaledWidth * found->scaledHeight);
                cachePixels += found->scaled.size();
                resample(
                    (const char *) src.lpSurface + area.minY * src.lPitch + area.minX * 4, src.lPitch,
                    area.maxX - area.minX, area.maxY - area.minY,
                    found->scaled.data(), found->scaledWidth, found->scaledHeight);
            }
        }
        return *found;
    }

    bool getArea(const dk2::MySurface &surf, const dk2::AABB *area, dk2::AABB &result) {
        if (surf.lpSurface == nullptr || surf.size.w <= 0 || surf.size.h <= 0) return false;
        if (surf.desc.dwRGBBitCount != 32) return false;
        result = {0, 0, surf.size.w, surf.size.h};
        if (area == nullptr) return true;
        result = *area;
        if (result.minX < 0 || result.minY < 0 || result.maxX > surf.size.w || result.maxY > surf.size.h) return false;
        return result.minX < result.maxX && result.minY < result.maxY;
    }

    void addRecipe(
        dk2::MySurface *surf, const dk2::AABB *area_, dk2::MyTextRenderer *renderer, const dk2::AABB &textBox,
        const uint8_t *text, dk2::FontObj *font, bool glow, int glowSize, const dk2::Bgraf *glowColor
    ) {
        dk2::AABB area;
        if (!active || surf == nullptr || text == nullptr || font == nullptr || renderer == nullptr) return;
        if (!getArea(*surf, area_, area)) return;
        // an older text of this part of the surface is replaced
        eraseArt([&](const ScaledArt &art) {
            if (!art.recipe || art.pixels != surf->lpSurface) return false;
            if (art.area.minX >= area.maxX || area.minX >= art.area.maxX) return false;
            return art.area.minY < area.maxY && area.minY < art.area.maxY;
        });
        ScaledArt &art = addScaledArt(*surf, area, hashArea(*surf, area));
        ++recipeCount;
        art.recipe = std::make_unique<TextRecipe>();
        TextRecipe &recipe = *art.recipe;
        size_t length = strlen((const char *) text);
        recipe.text.assign(text, text + length + 1);
        recipe.box = textBox;
        memcpy(recipe.font, font, sizeof(recipe.font));
        recipe.cr = renderer->myCR;
        recipe.tr = renderer->myTR;
        recipe.dr = renderer->myDR;
        recipe.f64 = renderer->f64;
        recipe.f68 = renderer->f68;
        recipe.f74 = renderer->f74;
        recipe.glow = glow;
        recipe.glowSize = glowSize;
        if (glowColor != nullptr) recipe.glowColor = *glowColor;
        trimCache();
    }

}


void patch::hires_menu::patchMenuResolution(uint32_t &width, uint32_t &height) {
    if (!*o_menuFullRes) return;
    if (patch::screen_resolution::hasMenuResolution()) return;
    uint32_t gameWidth = 0;
    uint32_t gameHeight = 0;
    if (!patch::screen_resolution::getGameResolution(gameWidth, gameHeight)) {
        dk2::MyVideoSettings &settings = dk2::MyResources_instance.video_settings;
        if (settings.display_width <= 0 || settings.display_height <= 0) return;
        gameWidth = (uint32_t) settings.display_width;
        gameHeight = (uint32_t) settings.display_height;
    }
    if (gameWidth < (uint32_t) BaseWidth || gameHeight < (uint32_t) BaseHeight) return;
    width = gameWidth;
    height = gameHeight;
}

void patch::hires_menu::onFrontEndStart(dk2::CFrontEndComponent *frontEnd_, uint32_t width, uint32_t height) {
    frontEnd = frontEnd_;
    screenWidth = width;
    screenHeight = height;
    clearArtCache();
    fitCache.clear();
    patch::hires_camera::setFrontEnd(true);
    active = false;
    if (!*o_menuFullRes) return;
    if (width < (uint32_t) BaseWidth || height < (uint32_t) BaseHeight) return;
    if (width == (uint32_t) BaseWidth && height == (uint32_t) BaseHeight) return;
    // the biggest 4:3 part of the screen
    if ((uint64_t) width * BaseHeight <= (uint64_t) height * BaseWidth) {
        scaleNum = (int) width;
        scaleDen = BaseWidth;
    } else {
        scaleNum = (int) height;
        scaleDen = BaseHeight;
    }
    viewWidth = (int) ((int64_t) BaseWidth * scaleNum / scaleDen);
    viewHeight = (int) ((int64_t) BaseHeight * scaleNum / scaleDen);
    viewOffsetX = ((int) width - viewWidth) / 2;
    viewOffsetY = ((int) height - viewHeight) / 2;
    if (!patchGuiCode()) return;
    resolveFonts();
    active = true;
}

void patch::hires_menu::onFrontEndLeave() {
    inGuiDraw = false;
    restoreGuiCode();
    patch::hires_camera::setFrontEnd(false);
    active = false;
    frontEnd = nullptr;
    clearArtCache();
    artCache.shrink_to_fit();
    fitCache.clear();
    textBuffer = {};
    matteBuffer = {};
    resizeBuffer = {};
}

void patch::hires_menu::patchGuiSize(const dk2::CGuiManager *manager, uint32_t &width, uint32_t &height) {
    if (!active || frontEnd == nullptr) return;
    if (manager != &frontEnd->cgui_manager) return;
    width = guiWidth;
    height = guiHeight;
}

void patch::hires_menu::applyGuiView(dk2::MySurface &screen) {
    if (!active || screen.lpSurface == nullptr) return;
    if (screen.size.w != (int) screenWidth || screen.size.h != (int) screenHeight) return;
    int bytesPerPixel = (int) ((screen.desc.dwRGBBitCount + 7) / 8);
    screen.lpSurface = (char *) screen.lpSurface + viewOffsetY * screen.lPitch + viewOffsetX * bytesPerPixel;
    screen.size.w = viewWidth;
    screen.size.h = viewHeight;
    // text, lines and rectangles are drawn to the surface of the screen: use the same part
    dk2::MyNBitTexture_initWithSurf(&screen);
    if (!inGuiDraw) ++frame;
    inGuiDraw = true;
}

void patch::hires_menu::onScreenLock(dk2::MySurface &screen) {
    // a button that copies a picture with DirectDraw unlocks the screen and locks it again
    if (!active || !inGuiDraw || frontEnd == nullptr) return;
    frontEnd->surf65_btnRenderOut = screen;
    applyGuiView(frontEnd->surf65_btnRenderOut);
}

void patch::hires_menu::endGuiDraw() {
    inGuiDraw = false;
}

bool patch::hires_menu::scaledBlt(
    int *pstatus, dk2::MyDdSurfaceEx *dst, int x, int y, dk2::MyDdSurfaceEx *src, const long *srcRect, int trans
) {
    if (!active || inScaledBlt) return false;
    if (dst != dk2::MyWindow_instance.getCurOffScreenSurf() && dst != &dk2::g_primarySurf) return false;
    if (src == dst) return false;
    // the mouse cursor is drawn at its place on the screen
    for (auto &cursorSurf : dk2::CursorDrawer_getInstance()->cursorSurf) {
        if (src == &cursorSurf.ddSurfEx) return false;
    }
    RECT from {srcRect[0], srcRect[1], srcRect[2], srcRect[3]};
    LONG width = from.right - from.left;
    LONG height = from.bottom - from.top;
    if (width <= 0 || height <= 0) return false;
    // a picture in the size of the screen is not made for 640x480
    if (width > BaseWidth || height > BaseHeight) return false;

    RECT to {
        viewOffsetX + scaleRound(x), viewOffsetY + scaleRound(y),
        viewOffsetX + scaleRound(x + (int) width), viewOffsetY + scaleRound(y + (int) height)
    };
    // DirectDraw does not clip
    LONG toWidth = to.right - to.left;
    LONG toHeight = to.bottom - to.top;
    if (toWidth <= 0 || toHeight <= 0) return false;
    if (to.left < 0) { from.left += (-to.left * width + toWidth - 1) / toWidth; to.left = 0; }
    if (to.top < 0) { from.top += (-to.top * height + toHeight - 1) / toHeight; to.top = 0; }
    if (to.right > (LONG) screenWidth) {
        from.right -= ((to.right - (LONG) screenWidth) * width + toWidth - 1) / toWidth;
        to.right = (LONG) screenWidth;
    }
    if (to.bottom > (LONG) screenHeight) {
        from.bottom -= ((to.bottom - (LONG) screenHeight) * height + toHeight - 1) / toHeight;
        to.bottom = (LONG) screenHeight;
    }
    if (to.left >= to.right || to.top >= to.bottom || from.left >= from.right || from.top >= from.bottom) {
        *pstatus = 0;
        return true;
    }
    inScaledBlt = true;
    dk2::static_MyDdSurfaceEx_Blt(pstatus, dst, &to, src, &from, (trans & 1) != 0 ? 0x8000 : 0);  // 1: color key
    inScaledBlt = false;
    return true;
}

bool patch::hires_menu::isGuiTarget() {
    return active && frontEnd != nullptr
        && dk2::g_MyNBitTexture_myRenderSurface == &frontEnd->surf65_btnRenderOut;
}

int patch::hires_menu::scalePos(int value) { return scaleRound(value); }

int patch::hires_menu::unscalePos(int value) { return unscaleFloor(value); }

int patch::hires_menu::lineWidth() {
    int width = scaleRound(1);
    return width < 1 ? 1 : width;
}

dk2::AABB patch::hires_menu::scaleAabb(const dk2::AABB &aabb) {
    return {scaleRound(aabb.minX), scaleRound(aabb.minY), scaleRound(aabb.maxX), scaleRound(aabb.maxY)};
}

bool patch::hires_menu::scaledCopy(
    int *pstatus, dk2::MySurface *dst, int x, int y, dk2::MySurface *src, dk2::AABB *srcArea, int flags
) {
    if (!active || inScaledCopy || frontEnd == nullptr) return false;
    if (dst != &frontEnd->surf65_btnRenderOut) return false;
    dk2::AABB area;
    if (!getArea(*src, srcArea, area)) return false;
    ScaledArt &art = getScaledArt(*src, area);
    // A title that is wider than its button gets its position from an unsigned division of a
    // negative number by 2 (00536700). The original copy multiplies x with the size of a pixel,
    // there the high bit is lost and the title is at the right place
    if (dst->desc.dwRGBBitCount == 32) {
        x = (int) ((uint32_t) x << 2) >> 2;
    } else if (dst->desc.dwRGBBitCount == 16) {
        x = (int) ((uint32_t) x << 1) >> 1;
    }
    x = scaleRound(x);
    y = scaleRound(y);

    // the original copy does not clip
    dk2::AABB clip {0, 0, art.scaledWidth, art.scaledHeight};
    if (x < 0) { clip.minX = -x; x = 0; }
    if (y < 0) { clip.minY = -y; y = 0; }
    if (x + (clip.maxX - clip.minX) > dst->size.w) clip.maxX = clip.minX + dst->size.w - x;
    if (y + (clip.maxY - clip.minY) > dst->size.h) clip.maxY = clip.minY + dst->size.h - y;
    if (clip.minX >= clip.maxX || clip.minY >= clip.maxY) {
        *pstatus = 0;
        return true;
    }

    dk2::MySurface scaled = *src;
    scaled.lpSurface = art.scaled.data();
    scaled.lPitch = art.scaledWidth * 4;
    scaled.size.w = art.scaledWidth;
    scaled.size.h = art.scaledHeight;
    inScaledCopy = true;
    dk2::MySurface_static_copy(pstatus, dst, x, y, &scaled, &clip, flags);
    inScaledCopy = false;
    trimCache();
    return true;
}

void patch::hires_menu::bakeText(
    dk2::MySurface *surf, const dk2::AABB *area, dk2::MyTextRenderer *renderer, const dk2::AABB &textBox,
    const uint8_t *text, dk2::FontObj *font
) {
    addRecipe(surf, area, renderer, textBox, text, font, false, 0, nullptr);
}

void patch::hires_menu::bakeGlowText(
    dk2::MySurface *surf, const dk2::AABB *area, dk2::MyTextRenderer *renderer, const dk2::AABB &textBox,
    const uint8_t *text, dk2::FontObj *font, int glowSize, dk2::Bgraf *glowColor
) {
    addRecipe(surf, area, renderer, textBox, text, font, true, glowSize, glowColor);
}

bool patch::hires_menu::renderScaledText(
    dk2::MyTextRenderer *renderer, int *pstatus, dk2::AABB *textAabb, uint8_t *text, dk2::FontObj *font,
    dk2::AABB *result
) {
    if (inTextCall || !isGuiTarget() || textAabb == nullptr || font == nullptr) return false;
    const TextScale scale = fitTextScale(renderer, *textAabb, text, font);
    if (scale.direct) {
        ScaledText scaledText(renderer, textAabb, text, font, result);
        inTextCall = true;
        renderer->renderText(pstatus, textAabb, text, font, result);
        inTextCall = false;
        return true;
    }

    // Draw the text in the text space to a buffer, resize the buffer and copy it to the screen.
    // The part of the text space that is needed: where the text is, as far as it is visible
    dk2::AABB box = mulAabb(*textAabb, scale.num, scale.den);
    dk2::AABB region {0, 0, 0, 0};
    {
        dk2::MyTextFont *originalFont = font->font;
        if (scale.font != nullptr) font->font = scale.font;
        int status;
        renderer->renderText2(&status, &box, (char *) text, font, &region);
        font->font = originalFont;
    }
    int margin = scale.num / scale.den + 4;
    region.minX -= margin;
    region.minY -= margin;
    region.maxX += margin;
    region.maxY += margin;
    // text space -> screen: times scaleNum / scaleDen * scale.den / scale.num
    int64_t toScreenNum = (int64_t) scaleNum * scale.den;
    int64_t toScreenDen = (int64_t) scaleDen * scale.num;
    auto toScreen = [&](int value) {
        int64_t scaled = (int64_t) value * toScreenNum * 2 + toScreenDen;
        int64_t den = toScreenDen * 2;
        int64_t r = scaled / den;
        if (scaled % den < 0) --r;
        return (int) r;
    };
    auto toText = [&](int value, bool up) {
        int64_t scaled = (int64_t) value * toScreenDen;
        int64_t r = scaled / toScreenNum;
        if (scaled % toScreenNum < 0) --r;
        if (up && scaled % toScreenNum != 0) ++r;
        return (int) r;
    };
    const dk2::AABB clip = dk2::g_MyNBitTexture_renderSurfAabb;
    dk2::AABB clipText {toText(clip.minX, false), toText(clip.minY, false), toText(clip.maxX, true), toText(clip.maxY, true)};
    if (region.minX < clipText.minX) region.minX = clipText.minX;
    if (region.minY < clipText.minY) region.minY = clipText.minY;
    if (region.maxX > clipText.maxX) region.maxX = clipText.maxX;
    if (region.maxY > clipText.maxY) region.maxY = clipText.maxY;
    bool visible = region.minX < region.maxX && region.minY < region.maxY
        && (int64_t) (region.maxX - region.minX) * (region.maxY - region.minY) <= 16 * 1024 * 1024;
    if (!visible) region = {box.minX, box.minY, box.minX + 1, box.minY + 1};  // draw for the results only

    int textW = region.maxX - region.minX;
    int textH = region.maxY - region.minY;
    dk2::MySurface *screen = dk2::g_MyNBitTexture_myRenderSurface;
    dk2::AABB localBox {box.minX - region.minX, box.minY - region.minY, box.maxX - region.minX, box.maxY - region.minY};
    drawTextLayer(renderer, pstatus, textW, textH, localBox, text, font, scale.font, result);

    // results: buffer -> text space -> 640x480
    if (result != nullptr) {
        result->minX = mulFloor(result->minX + region.minX, scale.den, scale.num);
        result->minY = mulFloor(result->minY + region.minY, scale.den, scale.num);
        result->maxX = mulCeil(result->maxX + region.minX, scale.den, scale.num);
        result->maxY = mulCeil(result->maxY + region.minY, scale.den, scale.num);
    }
    renderer->curX = mulFloor(renderer->curX + region.minX, scale.den, scale.num);
    renderer->_end_f7C_curY = mulFloor(renderer->_end_f7C_curY + region.minY, scale.den, scale.num);
    if (renderer->f75 && renderer->pObj62C964 != nullptr && renderer->pObj62C964->buf != nullptr) {
        dk2::Obj62C964 *positions = renderer->pObj62C964;
        for (dk2::Pos2i *pos = positions->buf; pos < positions->pos; ++pos) {
            pos->x = mulFloor(pos->x + region.minX, scale.den, scale.num);
            pos->y = mulFloor(pos->y + region.minY, scale.den, scale.num);
        }
    }
    if (!visible) return true;

    dk2::AABB to {toScreen(region.minX), toScreen(region.minY), toScreen(region.maxX), toScreen(region.maxY)};
    int width = to.maxX - to.minX;
    int height = to.maxY - to.minY;
    if (width < 1 || height < 1) return true;
    resizeBuffer.resize((size_t) width * height);
    resample(textBuffer.data(), textW * 4, textW, textH, resizeBuffer.data(), width, height);
    dk2::AABB part {0, 0, width, height};
    int x = to.minX;
    int y = to.minY;
    if (x < clip.minX) { part.minX = clip.minX - x; x = clip.minX; }
    if (y < clip.minY) { part.minY = clip.minY - y; y = clip.minY; }
    if (to.maxX > clip.maxX) part.maxX -= to.maxX - clip.maxX;
    if (to.maxY > clip.maxY) part.maxY -= to.maxY - clip.maxY;
    if (part.minX >= part.maxX || part.minY >= part.maxY) return true;
    dk2::MySurface layer = bufferSurface(resizeBuffer.data(), width, height);
    int status;
    bool wasInScaledCopy = inScaledCopy;
    inScaledCopy = true;
    dk2::MySurface_static_copy(&status, screen, x, y, &layer, &part, 0);
    inScaledCopy = wasInScaledCopy;
    return true;
}

patch::hires_menu::ScaledText::ScaledText(
    dk2::MyTextRenderer *renderer_, dk2::AABB *&textAabb, const uint8_t *text, dk2::FontObj *font_,
    dk2::AABB *result_
) {
    if (inTextCall || !isGuiTarget() || textAabb == nullptr || font_ == nullptr) return;
    active = true;
    renderer = renderer_;
    font = font_;
    result = result_;
    const TextScale scale = fitTextScale(renderer, *textAabb, text, font);
    num = scale.num;
    den = scale.den;
    scaledAabb = mulAabb(*textAabb, num, den);
    textAabb = &scaledAabb;
    originalFont = font->font;
    if (scale.font != nullptr) font->font = scale.font;
}

patch::hires_menu::ScaledText::~ScaledText() {
    if (!active) return;
    font->font = originalFont;
    if (result != nullptr) {
        result->minX = mulFloor(result->minX, den, num);
        result->minY = mulFloor(result->minY, den, num);
        result->maxX = mulCeil(result->maxX, den, num);
        result->maxY = mulCeil(result->maxY, den, num);
    }
    renderer->curX = mulFloor(renderer->curX, den, num);
    renderer->_end_f7C_curY = mulFloor(renderer->_end_f7C_curY, den, num);
    if (renderer->f75 && renderer->pObj62C964 != nullptr) {  // positions of the characters
        dk2::Obj62C964 *positions = renderer->pObj62C964;
        if (positions->buf != nullptr) {
            for (dk2::Pos2i *pos = positions->buf; pos < positions->pos; ++pos) {
                pos->x = mulFloor(pos->x, den, num);
                pos->y = mulFloor(pos->y, den, num);
            }
        }
    }
}
