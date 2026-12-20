//
// Replacement of the HUD textures by upscaled png files
//
// The textures of the HUD are small: an icon is 64x64 pixels and is drawn three times as big
// at 1080p, six times at 2160p. The engine can not use textures above 128x128, but a texture
// with twice the size and clean edges already looks a lot sharper.
// The game has no such textures and this patch does not bring them. It gives the two parts
// that are needed to make them from the files of the own game:
// - flame:hires:export-hud-textures writes the HUD textures that can be doubled as png files
//   into flame\texture-export
// - an upscaler of the user makes the doubled files, for example
//   waifu2x-ncnn-vulkan -i flame/texture-export -o Data/EngineTextures/upscaled -n 1 -s 2
// - flame:hires:upscaled-textures loads a png from data\EngineTextures\upscaled in place of
//   the texture of the same name
// The file of the texture GUI\Rooms\lair is gui~rooms~lair.png: lower case, ~ for the backslash.
// One flat folder is what the upscalers read and write.
//
// see dk2/engine/scene/MyCESurfHandle.cpp
//
#include "upscaled_textures.h"
#include <dk2/CEngineSurface.h>
#include <dk2/CEngineSurfaceBase.h>
#include <dk2/CEngineSurfaceScaler.h>
#include <dk2/MyStringHashMap_entry.h>
#include <dk2/MyTextures.h>
#include <dk2/resources/MyResources.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include <patches/logging.h>
#include <tools/flame_config.h>
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

    flame_config::define_flame_option<bool> o_upscaledTextures(
        "flame:hires:upscaled-textures", flame_config::OG_Config,
        "Load replacements of the HUD textures from Data\\EngineTextures\\upscaled\n"
        "A png there is used in place of the texture of the same name\n"
        "Its width and height have to be 16, 32, 64 or 128 pixels\n"
        "The file of the texture GUI\\Rooms\\lair is gui~rooms~lair.png\n"
        "The folder is filled by an upscaler from the files of flame:hires:export-hud-textures\n"
        "Without the folder nothing changes\n",
        true
    );

    flame_config::define_flame_option<bool> o_exportHudTextures(
        "flame:hires:export-hud-textures", flame_config::OG_Config,
        "Write the HUD textures that can be doubled as png files into flame\\texture-export\n"
        "They are written once after the start of the game. Switch it off again afterwards\n",
        false
    );

    constexpr char Replacement_Dir[] = "upscaled";
    constexpr char Export_Dir[] = "flame\\texture-export";
    constexpr char Texture_Prefix[] = "GUI\\";
    constexpr char Texture_Level0[] = "MM0";
    // the engine reduces a texture with more than 128 pixels, so only these can be doubled
    constexpr int Export_MaxSize = 64;
    constexpr int Scratch_Width = 128;  // width of the 8a8r8g8b surfaces of the scaler

    // gui~rooms~lair for GUI\Rooms\lair
    std::string flatName(const char *textureName, size_t length) {
        std::string flat(textureName, length);
        for (char &c : flat) {
            if (c == '\\' || c == '/') c = '~';
            else if (c >= 'A' && c <= 'Z') c = (char) (c - 'A' + 'a');
        }
        return flat;
    }

    // the engine keeps a texture in a 128x128 buffer and stores its size in a byte
    bool isTextureSize(uint32_t size) {
        return size == 16 || size == 32 || size == 64 || size == 128;
    }

    // a png with a size the engine can use. anything else would overflow the buffers of the scaler
    bool isUsablePng(const std::string &path) {
        static const uint8_t signature[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
        FILE *file = fopen(path.c_str(), "rb");
        if (file == nullptr) return false;
        uint8_t header[24];  // signature, length and type of IHDR, width, height
        bool usable = fread(header, 1, sizeof(header), file) == sizeof(header);
        fclose(file);
        if (!usable) return false;
        if (memcmp(header, signature, sizeof(signature)) != 0 || memcmp(header + 12, "IHDR", 4) != 0) return false;
        uint32_t width = (uint32_t) header[16] << 24 | header[17] << 16 | header[18] << 8 | header[19];
        uint32_t height = (uint32_t) header[20] << 24 | header[21] << 16 | header[22] << 8 | header[23];
        if (isTextureSize(width) && isTextureSize(height)) return true;
        patch::log::dbg("ignored %s: %ux%u is not a size of 16, 32, 64 or 128", path.c_str(), width, height);
        return false;
    }

    // png with stored, not compressed, data
    struct PngWriter {
        std::vector<uint8_t> out;

        static uint32_t crc(const uint8_t *data, size_t size) {
            static uint32_t table[256];
            if (table[1] == 0) {
                for (uint32_t n = 0; n < 256; ++n) {
                    uint32_t c = n;
                    for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                    table[n] = c;
                }
            }
            uint32_t c = 0xFFFFFFFFu;
            for (size_t i = 0; i < size; ++i) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
            return ~c;
        }
        void be32(uint32_t value) {
            for (int shift = 24; shift >= 0; shift -= 8) out.push_back((uint8_t) (value >> shift));
        }
        void chunk(const char *type, const std::vector<uint8_t> &data) {
            be32((uint32_t) data.size());
            size_t start = out.size();
            out.insert(out.end(), type, type + 4);
            out.insert(out.end(), data.begin(), data.end());
            be32(crc(out.data() + start, out.size() - start));
        }
        // rows: one filter byte 0 and width * channels bytes per row
        void write(int width, int height, int channels, const std::vector<uint8_t> &rows) {
            static const uint8_t signature[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
            out.assign(signature, signature + sizeof(signature));
            std::vector<uint8_t> header;
            for (int value : {width, height}) {
                for (int shift = 24; shift >= 0; shift -= 8) header.push_back((uint8_t) (value >> shift));
            }
            header.push_back(8);  // bits per channel
            header.push_back(channels == 4 ? 6 : 2);  // rgba or rgb
            header.insert(header.end(), {0, 0, 0});
            chunk("IHDR", header);

            std::vector<uint8_t> data{0x78, 0x01};
            uint32_t a = 1, b = 0;
            for (uint8_t value : rows) {
                a = (a + value) % 65521;
                b = (b + a) % 65521;
            }
            for (size_t pos = 0; pos < rows.size();) {
                size_t size = rows.size() - pos;
                if (size > 0xFFFF) size = 0xFFFF;
                data.push_back(pos + size == rows.size() ? 1 : 0);
                data.push_back((uint8_t) size);
                data.push_back((uint8_t) (size >> 8));
                data.push_back((uint8_t) ~size);
                data.push_back((uint8_t) (~size >> 8));
                data.insert(data.end(), rows.begin() + pos, rows.begin() + pos + size);
                pos += size;
            }
            for (int shift = 24; shift >= 0; shift -= 8) data.push_back((uint8_t) (((b << 16) | a) >> shift));
            chunk("IDAT", data);
            chunk("IEND", {});
        }
    };

    bool exportTexture(const char *cacheName, const std::string &path) {
        using namespace dk2;
        auto *surf = (CEngineSurface *) MyTextures_instance.loadCompressed((char *) cacheName);
        if (surf == nullptr) return false;
        int width = surf->width;
        int height = surf->height;
        bool written = false;
        if (width > 0 && height > 0 && width <= Export_MaxSize && height <= Export_MaxSize) {
            auto *scratch = (CEngineSurfaceBase *) CEngineSurfaceScaler_instance.orig_128x128_8a8r8g8b;
            scratch->paintSurf(surf, 0, 0);
            auto *pixels = (const uint32_t *) scratch->v_lockBuf();
            bool hasAlpha = false;
            for (int y = 0; y < height && !hasAlpha; ++y) {
                for (int x = 0; x < width; ++x) {
                    if ((pixels[y * Scratch_Width + x] >> 24) != 0xFF) {
                        hasAlpha = true;
                        break;
                    }
                }
            }
            int channels = hasAlpha ? 4 : 3;
            std::vector<uint8_t> rows;
            rows.reserve((size_t) height * (width * channels + 1));
            for (int y = 0; y < height; ++y) {
                rows.push_back(0);
                for (int x = 0; x < width; ++x) {
                    uint32_t argb = pixels[y * Scratch_Width + x];
                    rows.push_back((uint8_t) (argb >> 16));
                    rows.push_back((uint8_t) (argb >> 8));
                    rows.push_back((uint8_t) argb);
                    if (hasAlpha) rows.push_back((uint8_t) (argb >> 24));
                }
            }
            PngWriter png;
            png.write(width, height, channels, rows);
            FILE *file = fopen(path.c_str(), "wb");
            if (file != nullptr) {
                written = fwrite(png.out.data(), 1, png.out.size(), file) == png.out.size();
                fclose(file);
            }
        }
        surf->v_scalar_destructor(1);
        return written;
    }

}

const char *patch::upscaled_textures::findReplacement(const char *textureName) {
    if (!*o_upscaledTextures) return nullptr;
    static std::unordered_map<std::string, std::string> known;  // empty value: no replacement
    auto it = known.find(textureName);
    if (it == known.end()) {
        std::string name = std::string(Replacement_Dir) + "\\" + flatName(textureName, strlen(textureName));
        std::string path = std::string(dk2::MyResources_instance.executableDir) + "data\\EngineTextures\\" + name + ".png";
        it = known.emplace(textureName, isUsablePng(path) ? name : std::string()).first;
    }
    return it->second.empty() ? nullptr : it->second.c_str();
}

void patch::upscaled_textures::exportOnce() {
    static bool done = false;
    if (done) return;
    done = true;
    if (!*o_exportHudTextures) return;

    std::string dir = std::string(dk2::MyResources_instance.executableDir) + Export_Dir;
    CreateDirectoryA(dir.c_str(), nullptr);
    auto &entries = dk2::MyTextures_instance.texNameToFileOffsetMap.entries;
    const size_t prefixLength = strlen(Texture_Prefix);
    const size_t levelLength = strlen(Texture_Level0);
    int count = 0;
    for (uint32_t i = 0; i < entries.maxCount; ++i) {
        const char *name = entries.buf[i].name;
        if (name == nullptr) continue;
        size_t length = strlen(name);
        if (length <= prefixLength + levelLength) continue;
        if (_strnicmp(name, Texture_Prefix, prefixLength) != 0) continue;
        if (strcmp(name + length - levelLength, Texture_Level0) != 0) continue;
        std::string path = dir + "\\" + flatName(name, length - levelLength) + ".png";
        if (exportTexture(name, path)) ++count;
    }
    patch::log::dbg("exported %d HUD textures to %s", count, dir.c_str());
}
