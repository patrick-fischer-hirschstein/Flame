//
// Replacement of the HUD textures by upscaled png files
//

#ifndef FLAME_UPSCALED_TEXTURES_H
#define FLAME_UPSCALED_TEXTURES_H

namespace patch::upscaled_textures {

    // name of the png that replaces the texture, relative to data\EngineTextures and without
    // extension. NULL if there is none or the replacement is switched off
    const char *findReplacement(const char *textureName);

    // writes the HUD textures of the texture cache as png files, if flame:hires:export-hud-textures
    // asks for it. does it once, the first call has to come after the textures are opened
    void exportOnce();

}

#endif //FLAME_UPSCALED_TEXTURES_H
