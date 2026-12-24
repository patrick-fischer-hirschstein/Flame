//
// Fine structure for the upscaled textures of the earth and of the dungeon heart
//

#ifndef FLAME_GROUND_TEXTURES_H
#define FLAME_GROUND_TEXTURES_H

#include <patches/map_textures.h>
#include <string>

namespace patch::ground_textures {

    // Pixels around the texture for the upscaler, so that it does not see an edge
    constexpr int Border = 16;

    // earth, gold, gems, claimed floor, tops of the walls and the dungeon heart. name of the png without .png
    bool isGround(const std::string &flatName);

    // the texture with a mirrored border
    map_textures::Image addBorder(const map_textures::Image &texture);

    // Adds the structure to the four times larger picture and cuts the border off.
    // The picture has to be a square of 4 * (128 + 2 * Border) pixels
    map_textures::Image addDetail(const map_textures::Image &large, const std::string &flatName);

}

#endif //FLAME_GROUND_TEXTURES_H
