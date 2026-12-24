//
// Calm and sharp water and lava of the dungeon
//

#ifndef FLAME_WATER_H
#define FLAME_WATER_H

#include <dk2/utils/Color3f.h>
#include <dk2/utils/Uv2f.h>
#include <dk2/utils/Vec3f.h>
#include <cstdint>

namespace dk2 {
    struct Obj448C20;
}

namespace patch::water {

    // starts to compute the textures in the background
    void prepare();

    // the textures are on the graphics card and the water can be drawn with them. otherwise the
    // game draws it in its own way
    bool isReady();
    bool isLavaReady();

    // has to be called before the device is destroyed
    void release();

    // Render states and textures for the primitives with RenderState_water or RenderState_lava
    void enableStates(bool isLava);
    void disableStates();
    void bindTextures(uint32_t renderState);

    // the moving surface of the game changes in steps, this follows it smoothly.
    // idx is the index in the arrays of the surface, frame changes with every frame
    struct Point {
        float height;
        dk2::Vec3f normal;
    };
    void updateSurface(const dk2::Obj448C20 &surface, int frame);
    Point getPoint(int idx);

    // coordinates of the three textures for a corner of the tile. dx and dy are the distance to its origin
    void setUvs(dk2::Uv2f *uvs, float tileX, float tileY, float dx, float dy, const dk2::Vec3f &normal);
    void setLight(dk2::Color3f &color);

    // coordinates of the textures 1 and 2 of the lava
    void setLavaUvs(dk2::Uv2f *uvs, float tileX, float tileY, float dx, float dy);
    double getLavaPhase();  // of its wave, 0..1

}

#endif //FLAME_WATER_H
