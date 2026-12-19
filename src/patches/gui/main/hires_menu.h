//
// Main menu in the game resolution, including wide screens
//

#ifndef FLAME_HIRES_MENU_H
#define FLAME_HIRES_MENU_H

#include <cstdint>
#include <dk2/utils/AABB.h>

namespace dk2 {
    struct CFrontEndComponent;
    struct MyDdSurfaceEx;
    struct Bgraf;
    struct CGuiManager;
    struct FontObj;
    struct MySurface;
    struct MyTextFont;
    struct MyTextRenderer;
}

namespace patch::hires_menu {

    // Resolution of the main menu. Keeps width and height if flame:menu-res is set or the fix is off
    void patchMenuResolution(uint32_t &width, uint32_t &height);

    // The front end starts with the given screen size / the front end has been left
    void onFrontEndStart(dk2::CFrontEndComponent *frontEnd, uint32_t screenWidth, uint32_t screenHeight);
    void onFrontEndLeave();

    // screen size the gui manager of the front end works with (640x480 while the fix is active)
    void patchGuiSize(const dk2::CGuiManager *manager, uint32_t &width, uint32_t &height);

    // Shrinks the surface of the locked screen to the part the 2d layer of the front end is
    // drawn to and makes it the target of the drawing functions
    void applyGuiView(dk2::MySurface &screen);

    // The screen got locked (again) while the 2d layer is drawn / the 2d layer is finished
    void onScreenLock(dk2::MySurface &screen);
    void endGuiDraw();

    // DirectDraw copy of a picture to the screen at a position given for 640x480: stretch it.
    // srcRect has the layout of a RECT. false: not handled, do the original copy
    bool scaledBlt(
        int *pstatus, dk2::MyDdSurfaceEx *dst, int x, int y, dk2::MyDdSurfaceEx *src, const long *srcRect, int trans);

    // true while the drawing functions (text, lines, rectangles) draw to the 2d layer of the
    // front end: positions and sizes are given for 640x480 and have to be scaled
    bool isGuiTarget();

    int scalePos(int value);  // 640x480 -> screen
    int unscalePos(int value);  // screen -> 640x480
    int lineWidth();  // of a line that is one pixel wide at 640x480
    dk2::AABB scaleAabb(const dk2::AABB &aabb);

    // Art copied to the 2d layer of the front end is made for 640x480: draw it scaled.
    // false: not handled, do the original copy
    bool scaledCopy(int *pstatus, dk2::MySurface *dst, int x, int y, dk2::MySurface *src, dk2::AABB *srcArea, int flags);

    // Text of buttons and titles is drawn to a surface once and copied to the 2d layer every
    // frame. bakeText draws such a text again in the resolution of the screen, the copy uses that
    // picture as long as the pixels of the surface stay the same
    //  surf, area: the part of the surface that gets copied to the 2d layer (NULL: all of it)
    //  textBox: where the text got drawn (on surf)
    void bakeText(
        dk2::MySurface *surf, const dk2::AABB *area, dk2::MyTextRenderer *renderer, const dk2::AABB &textBox,
        const uint8_t *text, dk2::FontObj *font);
    // the same for a text with a glow behind it (CFrontEndComponent::drawText)
    void bakeGlowText(
        dk2::MySurface *surf, const dk2::AABB *area, dk2::MyTextRenderer *renderer, const dk2::AABB &textBox,
        const uint8_t *text, dk2::FontObj *font, int glowSize, dk2::Bgraf *glowColor);

    // Text drawn to the 2d layer (MyTextRenderer::renderText): draws it scaled with a font of
    // the fitting size. The results of the text renderer are given for 640x480.
    // false: not handled, draw the text as usual
    bool renderScaledText(
        dk2::MyTextRenderer *renderer, int *pstatus, dk2::AABB *textAabb, uint8_t *text, dk2::FontObj *font,
        dk2::AABB *result);

    // A call of the text renderer for the 2d layer: scales the text box and replaces the font by
    // a bigger one for the time of the call. The results are converted back to 640x480
    struct ScaledText {
        ScaledText(
            dk2::MyTextRenderer *renderer, dk2::AABB *&textAabb, const uint8_t *text, dk2::FontObj *font,
            dk2::AABB *result);
        ~ScaledText();
        ScaledText(const ScaledText &) = delete;
        ScaledText &operator=(const ScaledText &) = delete;

    private:
        bool active = false;
        dk2::MyTextRenderer *renderer = nullptr;
        dk2::FontObj *font = nullptr;
        dk2::MyTextFont *originalFont = nullptr;
        dk2::AABB *result = nullptr;
        dk2::AABB scaledAabb {};
        int num = 1;
        int den = 1;
    };

}

#endif // FLAME_HIRES_MENU_H
