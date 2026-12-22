//
// Preparation of the 3d map and of the main menu for the upscaler
//

#ifndef FLAME_MAP_TEXTURES_H
#define FLAME_MAP_TEXTURES_H

#include <cstdint>
#include <string>
#include <vector>

namespace patch::map_textures {

    struct Image {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> rgb;  // 3 bytes per pixel

        Image() = default;
        Image(int width, int height) : width(width), height(height), rgb((size_t) width * height * 3) {}
    };

    // neighbouring textures that are upscaled as one picture, so that there is no seam between them
    struct Sheet {
        std::string name;
        int columns = 0;
        int rows = 0;
        std::vector<std::string> tiles;  // row by row, names like 3dmap_top_left
        std::vector<std::string> fallbacks;  // used if the game does not have the tile
        bool hasWater = false;
    };

    const std::vector<Sheet> &sheets();

    // textures of the 3d map and the main menu, they are seen from close up
    bool isCloseUp(const std::string &flatName);

    // copies a tile into the sheet
    void putTile(Image &sheet, const Image &tile, int column, int row);

    // a tile with size x size pixels out of the upscaled sheet
    Image cutTile(const Image &sheet, int columns, int rows, int column, int row, int size);

    // The water around the land is chiselled stone, but in the texture it is only a blurred blue area.
    // This adds the relief to the upscaled sheet. Nothing is changed outside of the water
    void sharpenWater(Image &sheet);

}

#endif //FLAME_MAP_TEXTURES_H
