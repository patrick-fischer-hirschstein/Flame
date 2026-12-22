//
// Textures with more than 128x128 pixels
//

#ifndef FLAME_LARGE_TEXTURES_H
#define FLAME_LARGE_TEXTURES_H

namespace dk2 {
    struct RenderStageTex;
    struct MyCEngineSurfDesc;
}

namespace patch::large_textures {

    // the stage texture was filled. if it holds a single texture with a large file, the
    // graphics card gets that file instead
    void attach(dk2::RenderStageTex *stageTex, dk2::MyCEngineSurfDesc *desc);

    // gives the stage texture its own surface back. has to be called before it is filled or destroyed
    void detach(dk2::RenderStageTex *stageTex);

}

#endif //FLAME_LARGE_TEXTURES_H
