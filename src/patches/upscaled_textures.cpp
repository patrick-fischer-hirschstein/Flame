//
// Replacement of the HUD textures by upscaled png files
//
// The textures of the HUD are small: an icon is 64x64 pixels and is drawn three times as big
// at 1080p, six times at 2160p. The engine can not use textures above 128x128, but a texture
// with twice the size and clean edges already looks a lot sharper.
// The game has no such textures and this patch does not bring them, they are made from the files
// of the own game. The button of the launcher does it in one go (Upscaler). The single steps are:
// - flame:hires:export-hud-textures writes the HUD textures that can be doubled as png files
//   into flame\texture-export
// - an upscaler of the user makes the doubled files, for example
//   waifu2x-ncnn-vulkan -i flame/texture-export -o Data/EngineTextures/upscaled -n 1 -s 2
// - flame:hires:upscaled-textures loads a png from data\EngineTextures\upscaled in place of
//   the texture of the same name
// The file of the texture GUI\Rooms\lair is gui~rooms~lair.png: lower case, ~ for the backslash.
// One flat folder is what the upscalers read and write.
// The button also makes larger files of the textures with 128x128 pixels, see large_textures.cpp:
// 256 pixels for the dungeon and the creatures, 512 for the 3d map and the main menu, see map_textures.cpp,
// and for the earth and the dungeon heart, see ground_textures.cpp
//
// see dk2/engine/scene/MyCESurfHandle.cpp
//
#include "upscaled_textures.h"
#include <dk2/resources/MyResources.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include <lodepng.h>
#include <patches/alternative_resources.h>
#include <patches/logging.h>
#include <patches/map_textures.h>
#include <patches/ground_textures.h>
#include <tools/flame_config.h>
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

    flame_config::define_flame_option<bool> o_upscaledTextures(
        "flame:hires:upscaled-textures", flame_config::OG_Config,
        "Load replacements of the textures from Data\\EngineTextures\\upscaled\n"
        "A png there is used in place of the texture of the same name\n"
        "Its width and height have to be 16, 32, 64 or 128 pixels\n"
        "For a texture with 128x128 pixels they can also be 256, 512 or 1024\n"
        "The file of the texture GUI\\Rooms\\lair is gui~rooms~lair.png\n"
        "The button of the launcher fills the folder\n"
        "Without the folder nothing changes\n",
        true
    );

    flame_config::define_flame_option<bool> o_exportHudTextures(
        "flame:hires:export-hud-textures", flame_config::OG_Config,
        "Write the HUD textures that can be doubled as png files into flame\\texture-export\n"
        "They are written once after the start of the game. Switch it off again afterwards\n",
        false
    );

    flame_config::define_flame_option<bool> o_exportFullTextures(
        "flame:hires:export-full-textures", flame_config::OG_Config,
        "Write all textures with 128x128 pixels as png files into flame\\texture-export-128\n"
        "A png with 256, 512 or 1024 pixels in Data\\EngineTextures\\upscaled replaces such a texture\n"
        "They are written once after the start of the game. Switch it off again afterwards\n",
        false
    );

    constexpr char Replacement_Dir[] = "upscaled";
    constexpr char Export_Dir[] = "flame\\texture-export";
    constexpr char ExportFull_Dir[] = "flame\\texture-export-128";
    constexpr char Texture_Prefix[] = "GUI\\";
    constexpr char Texture_Level0[] = "MM0";
    // the engine reduces a texture with more than 128 pixels, so only these can be doubled
    constexpr int Export_MaxSize = 64;
    constexpr int Full_Size = 128;

    // the upscaler for the button of the launcher, see HIRES.md for where it comes from
    constexpr char Program_Dir[] = "flame\\waifu2x";
    constexpr char Program_Name[] = "waifu2x-ncnn-vulkan.exe";
    constexpr char Log_Name[] = "texture-upscale.log";
    // folders inside of flame, they only exist while the upscaler runs
    constexpr char Work_Input[] = "texture-work-in";
    constexpr char Work_Output[] = "texture-work-out";
    constexpr char No_Vulkan[] = "The upscaler made no files. It needs a graphics card with Vulkan";
    constexpr DWORD Stall_Milliseconds = 300000;  // without a new file. the land of the 3d map takes 7 seconds
    // the two models of the upscaler. the first one removes the noise of the compression, the second one
    // keeps the fine structure of the water
    constexpr int Noise_Remove = 1;
    constexpr int Noise_Keep = -1;
    constexpr char Keep_Model[] = "models-cunet\\scale2.0x_model.bin";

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

    // more than the engine can use, a power of 2 because old graphics cards need it
    bool isLargeSize(uint32_t size) {
        return size == 256 || size == 512 || size == 1024;
    }

    bool readPngSize(const std::string &path, uint32_t &width, uint32_t &height) {
        static const uint8_t signature[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
        FILE *file = fopen(path.c_str(), "rb");
        if (file == nullptr) return false;
        uint8_t header[24];  // signature, length and type of IHDR, width, height
        bool usable = fread(header, 1, sizeof(header), file) == sizeof(header);
        fclose(file);
        if (!usable) return false;
        if (memcmp(header, signature, sizeof(signature)) != 0 || memcmp(header + 12, "IHDR", 4) != 0) return false;
        width = (uint32_t) header[16] << 24 | header[17] << 16 | header[18] << 8 | header[19];
        height = (uint32_t) header[20] << 24 | header[21] << 16 | header[22] << 8 | header[23];
        return true;
    }

    // a png with a size the engine can use. anything else would overflow the buffers of the scaler
    bool isUsablePng(const std::string &path) {
        uint32_t width, height;
        if (!readPngSize(path, width, height)) return false;
        if (isTextureSize(width) && isTextureSize(height)) return true;
        if (isLargeSize(width) && isLargeSize(height)) return false;  // one for findLarge
        patch::log::dbg("ignored %s: %ux%u is not a size of 16, 32, 64 or 128", path.c_str(), width, height);
        return false;
    }

    bool isLargePng(const std::string &path) {
        uint32_t width, height;
        return readPngSize(path, width, height) && isLargeSize(width) && isLargeSize(height);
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

    std::string cacheFile(const char *name) {
        std::string relative = std::string("DK2TextureCache\\") + name;
        char replaced[MAX_PATH];
        if (patch::alternative_resources::tryUse(replaced, sizeof(replaced), relative.c_str())) return replaced;
        return dk2::fs_getExeDir() + relative;
    }

    // The texture cache of the game. It is read here without the engine, because the launcher
    // needs it before the engine is started. Only the decoder of the game is used
    struct TextureCache {
        struct Entry {
            std::string name;  // without the level
            uint32_t offset;
            int width;
            int height;
            uint32_t size;
        };
        FILE *data = nullptr;
        std::vector<Entry> entries;  // HUD textures that can be doubled
        std::vector<Entry> fullEntries;  // all textures of 128x128, these can only be replaced by large ones

        TextureCache() = default;
        TextureCache(const TextureCache &) = delete;
        TextureCache &operator=(const TextureCache &) = delete;
        ~TextureCache() { if (data != nullptr) fclose(data); }

        bool open() {
            std::vector<uint8_t> dir;
            FILE *file = fopen(cacheFile("EngineTextures.dir").c_str(), "rb");
            if (file == nullptr) return false;
            uint8_t block[4096];
            for (size_t got; (got = fread(block, 1, sizeof(block), file)) > 0;) dir.insert(dir.end(), block, block + got);
            fclose(file);
            // TCHC, size, version, count, then name with a 0 at the end and offset for every texture
            constexpr size_t Header_Size = 16;
            if (dir.size() < Header_Size || memcmp(dir.data(), "TCHC", 4) != 0) return false;
            data = fopen(cacheFile("EngineTextures.dat").c_str(), "rb");
            if (data == nullptr) return false;

            const size_t prefixLength = strlen(Texture_Prefix);
            const size_t levelLength = strlen(Texture_Level0);
            for (size_t pos = Header_Size; pos < dir.size();) {
                const char *name = (const char *) dir.data() + pos;
                size_t length = strnlen(name, dir.size() - pos);
                pos += length + 1;
                if (pos + 4 > dir.size()) break;
                uint32_t offset;
                memcpy(&offset, dir.data() + pos, 4);
                pos += 4;
                if (length <= levelLength) continue;
                if (strcmp(name + length - levelLength, Texture_Level0) != 0) continue;
                uint32_t header[3];  // width, height, size of the compressed data
                if (fseek(data, (long) offset, SEEK_SET) != 0) continue;
                if (fread(header, 1, sizeof(header), data) != sizeof(header)) continue;
                if (header[2] < 9 || header[2] > 0x100000) continue;
                bool isFull = header[0] == Full_Size && header[1] == Full_Size;
                if (!isFull) {
                    if (header[0] == 0 || header[1] == 0 || header[0] > Export_MaxSize || header[1] > Export_MaxSize) continue;
                    if (length <= prefixLength + levelLength || _strnicmp(name, Texture_Prefix, prefixLength) != 0) continue;
                }
                (isFull ? fullEntries : entries).push_back({
                    std::string(name, length - levelLength), offset + (uint32_t) sizeof(header),
                    (int) header[0], (int) header[1], header[2]
                });
            }
            return !entries.empty();
        }

        // abgr, the lines have (width + 7) & ~7 pixels
        bool readPixels(const Entry &entry, std::vector<uint32_t> &pixels) {
            std::vector<uint8_t> packed(entry.size + 16);  // the decoder reads whole words
            if (fseek(data, (long) entry.offset, SEEK_SET) != 0) return false;
            if (fread(packed.data(), 1, entry.size, data) != entry.size) return false;
            // The decoder works in blocks of 8x8.
            // It keeps the masks of the last call and only compares red and green with them. Red and blue
            // are swapped here against the surfaces of the engine, so the engine sets its own masks again
            const int stride = (entry.width + 7) & ~7;
            const int lines = (entry.height + 7) & ~7;
            pixels.assign((size_t) stride * lines, 0);
            dk2::tqia_init(0x000000FF, 0x0000FF00, 0x00FF0000, (int) 0xFF000000);
            dk2::tqia_decompressJpeg(
                packed.data(), (uint16_t *) pixels.data(), stride * 4, (uint32_t) entry.width, (uint32_t) entry.height
            );
            return true;
        }

        bool readImage(const Entry &entry, patch::map_textures::Image &image) {
            std::vector<uint32_t> pixels;
            if (!readPixels(entry, pixels)) return false;
            const int stride = (entry.width + 7) & ~7;
            image = patch::map_textures::Image(entry.width, entry.height);
            uint8_t *out = image.rgb.data();
            for (int y = 0; y < entry.height; ++y) {
                for (int x = 0; x < entry.width; ++x) {
                    for (int c = 0; c < 3; ++c) *out++ = (uint8_t) (pixels[y * stride + x] >> (8 * c));
                }
            }
            return true;
        }

        bool writePng(const Entry &entry, const std::string &path) {
            std::vector<uint32_t> pixels;
            if (!readPixels(entry, pixels)) return false;
            const int stride = (entry.width + 7) & ~7;
            bool hasAlpha = false;
            for (int y = 0; y < entry.height && !hasAlpha; ++y) {
                for (int x = 0; x < entry.width; ++x) {
                    if ((pixels[y * stride + x] >> 24) != 0xFF) {
                        hasAlpha = true;
                        break;
                    }
                }
            }
            int channels = hasAlpha ? 4 : 3;
            std::vector<uint8_t> rows;
            rows.reserve((size_t) entry.height * (entry.width * channels + 1));
            for (int y = 0; y < entry.height; ++y) {
                rows.push_back(0);
                for (int x = 0; x < entry.width; ++x) {
                    uint32_t abgr = pixels[y * stride + x];
                    for (int c = 0; c < channels; ++c) rows.push_back((uint8_t) (abgr >> (8 * c)));
                }
            }
            PngWriter png;
            png.write(entry.width, entry.height, channels, rows);
            FILE *file = fopen(path.c_str(), "wb");
            if (file == nullptr) return false;
            bool written = fwrite(png.out.data(), 1, png.out.size(), file) == png.out.size();
            return fclose(file) == 0 && written;
        }
    };

    std::string pngName(const std::string &textureName) {
        return flatName(textureName.c_str(), textureName.size()) + ".png";
    }

    std::string replacementDir() {
        return std::string(dk2::fs_getExeDir()) + "Data\\EngineTextures\\" + Replacement_Dir;
    }

    bool fileExists(const std::string &path) {
        DWORD attributes = GetFileAttributesA(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
    }

    // removes the png files of a folder this patch made, and the folder if it is empty then
    void removePngDir(const std::string &dir) {
        WIN32_FIND_DATAA found;
        HANDLE find = FindFirstFileA((dir + "\\*.png").c_str(), &found);
        if (find != INVALID_HANDLE_VALUE) {
            do {
                if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) DeleteFileA((dir + "\\" + found.cFileName).c_str());
            } while (FindNextFileA(find, &found));
            FindClose(find);
        }
        RemoveDirectoryA(dir.c_str());
    }

    bool logTells(const std::string &path, std::initializer_list<const char *> texts) {
        FILE *file = fopen(path.c_str(), "rb");
        if (file == nullptr) return false;
        char content[4096];  // the problems with the driver come first
        size_t size = fread(content, 1, sizeof(content) - 1, file);
        fclose(file);
        content[size] = 0;
        for (const char *text : texts) if (strstr(content, text) != nullptr) return true;
        return false;
    }

    using KnownFiles = std::unordered_map<std::string, std::string>;  // empty value: no file

    const char *findFile(const char *textureName, KnownFiles &known, bool (*isUsable)(const std::string &)) {
        if (!*o_upscaledTextures) return nullptr;
        auto it = known.find(textureName);
        if (it == known.end()) {
            std::string name = std::string(Replacement_Dir) + "\\" + flatName(textureName, strlen(textureName));
            std::string path = std::string(dk2::MyResources_instance.executableDir) + "data\\EngineTextures\\" + name + ".png";
            it = known.emplace(textureName, isUsable(path) ? name : std::string()).first;
        }
        return it->second.empty() ? nullptr : it->second.c_str();
    }

    void exportTextures(TextureCache &cache, const std::vector<TextureCache::Entry> &entries, const char *relativeDir) {
        std::string dir = std::string(dk2::fs_getExeDir()) + relativeDir;
        CreateDirectoryA(dir.c_str(), nullptr);
        int count = 0;
        for (auto &entry : entries) {
            if (cache.writePng(entry, dir + "\\" + pngName(entry.name))) ++count;
        }
        patch::log::dbg("exported %d textures to %s", count, dir.c_str());
    }

    // the program may have been stopped while it was writing the file
    bool isCompletePng(const std::string &path) {
        static const uint8_t end[] = {'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82};
        FILE *file = fopen(path.c_str(), "rb");
        if (file == nullptr) return false;
        uint8_t tail[sizeof(end)];
        bool complete = fseek(file, -(long) sizeof(end), SEEK_END) == 0
            && fread(tail, 1, sizeof(tail), file) == sizeof(tail) && memcmp(tail, end, sizeof(end)) == 0;
        fclose(file);
        return complete;
    }

    bool readFile(const std::string &path, std::vector<uint8_t> &content) {
        FILE *file = fopen(path.c_str(), "rb");
        if (file == nullptr) return false;
        content.clear();
        uint8_t block[16384];
        for (size_t got; (got = fread(block, 1, sizeof(block), file)) > 0;) content.insert(content.end(), block, block + got);
        fclose(file);
        return true;
    }

    // The file appears under its name when it is complete
    bool writeImage(const patch::map_textures::Image &image, const std::string &tempPath, const std::string &path) {
        std::vector<uint8_t> png;
        if (lodepng::encode(png, image.rgb, image.width, image.height, LCT_RGB) != 0) return false;
        FILE *file = fopen(tempPath.c_str(), "wb");
        if (file == nullptr) return false;
        bool written = fwrite(png.data(), 1, png.size(), file) == png.size();
        written = fclose(file) == 0 && written;
        return written && MoveFileA(tempPath.c_str(), path.c_str());
    }

    // one run of the upscaler. all files of it get the same scale and model
    struct Job {
        struct File {
            std::string name;  // of the png
            int cost;  // for the progress
            const patch::map_textures::Sheet *sheet;  // null if the file is a texture
            bool isGround;  // the texture gets a border before and a structure afterwards

            bool needsWork() const { return sheet != nullptr || isGround; }
        };
        int scale;
        int noise;
        std::vector<File> files;

        // a unit is about the time for a 64x64 texture. the upscaler doubles twice for the scale of 4
        void add(const std::string &name, int width, int height, const patch::map_textures::Sheet *sheet = nullptr, bool isGround = false) {
            int cost = width * height / (Export_MaxSize * Export_MaxSize);
            if (cost < 1) cost = 1;
            files.push_back({name, scale == 4 ? cost * 5 : cost, sheet, isGround});
        }
    };

}

const char *patch::upscaled_textures::findReplacement(const char *textureName) {
    static KnownFiles known;
    return findFile(textureName, known, isUsablePng);
}

const char *patch::upscaled_textures::findLarge(const char *textureName) {
    static KnownFiles known;
    return findFile(textureName, known, isLargePng);
}

void patch::upscaled_textures::exportOnce() {
    static bool done = false;
    if (done) return;
    done = true;
    if (!*o_exportHudTextures && !*o_exportFullTextures) return;

    TextureCache cache;
    if (!cache.open()) {
        patch::log::err("failed to read the texture cache for the export");
        return;
    }
    if (*o_exportHudTextures) exportTextures(cache, cache.entries, Export_Dir);
    if (*o_exportFullTextures) exportTextures(cache, cache.fullEntries, ExportFull_Dir);
}

patch::upscaled_textures::Upscaler::Upscaler() {
    refresh();
}

patch::upscaled_textures::Upscaler::~Upscaler() {
    cancel();
    if (_worker.joinable()) _worker.join();
}

void patch::upscaled_textures::Upscaler::refresh() {
    total = 0;
    present = 0;
    TextureCache cache;
    if (cache.open()) {
        total = (int) (cache.entries.size() + cache.fullEntries.size());
        std::string dir = replacementDir() + "\\";
        for (auto *entries : {&cache.entries, &cache.fullEntries}) {
            for (auto &entry : *entries) {
                if (fileExists(dir + pngName(entry.name))) ++present;
            }
        }
    }
    hasProgram = fileExists(std::string(dk2::fs_getExeDir()) + Program_Dir + "\\" + Program_Name);
}

void patch::upscaled_textures::Upscaler::start() {
    if (_state == Running) return;
    if (_worker.joinable()) _worker.join();
    _cancel = false;
    _done = 0;
    _todo = 0;
    _error.clear();
    _state = Running;
    _worker = std::thread([this] {
        std::string error;
        try {
            error = run();
        } catch (const std::bad_alloc &) {
            error = "Not enough memory";
        }
        _error = error;
        _state = error.empty() ? Finished : _cancel ? Idle : Failed;
    });
}

void patch::upscaled_textures::Upscaler::cancel() {
    _cancel = true;
}

bool patch::upscaled_textures::Upscaler::isEnabled() {
    return *o_upscaledTextures;
}

void patch::upscaled_textures::Upscaler::setEnabled(bool value) {
    o_upscaledTextures.set(value);
    flame_config::save();
}

// Runs in the thread of the worker. The program gets paths relative to the flame folder, because it may
// not understand a game folder with letters outside of ascii
std::string patch::upscaled_textures::Upscaler::run() {
    using namespace patch::map_textures;
    using namespace patch::ground_textures;
    const std::string flameDir = std::string(dk2::fs_getExeDir()) + "flame";
    const std::string inputDir = flameDir + "\\" + Work_Input;
    const std::string outputDir = flameDir + "\\" + Work_Output;
    const std::string targetDir = replacementDir();
    const std::string logPath = flameDir + "\\" + Log_Name;
    const std::string program = std::string(dk2::fs_getExeDir()) + Program_Dir + "\\" + Program_Name;
    struct Cleanup {
        const std::string &input, &output;
        ~Cleanup() { removePngDir(input); removePngDir(output); }
    } cleanup{inputDir, outputDir};
    CreateDirectoryA((std::string(dk2::fs_getExeDir()) + "Data\\EngineTextures").c_str(), nullptr);
    CreateDirectoryA(targetDir.c_str(), nullptr);

    TextureCache cache;
    if (!cache.open()) return "The texture cache of the game was not found";

    // never replaces a file of the user
    auto isMissing = [&targetDir](const std::string &png) { return !fileExists(targetDir + "\\" + png); };
    std::unordered_map<std::string, const TextureCache::Entry *> textures;  // by the name of the png
    for (auto *entries : {&cache.entries, &cache.fullEntries}) {
        for (auto &entry : *entries) textures.emplace(pngName(entry.name), &entry);
    }

    // an older download only has one of the models
    const bool hasKeepModel = fileExists(std::string(dk2::fs_getExeDir()) + Program_Dir + "\\" + Keep_Model);
    Job hud{2, Noise_Remove}, water{4, hasKeepModel ? Noise_Keep : Noise_Remove}, closeUp{4, Noise_Remove}, ground{4, Noise_Remove}, dungeon{2, Noise_Remove};
    for (auto &entry : cache.entries) {
        if (isMissing(pngName(entry.name))) hud.add(pngName(entry.name), entry.width, entry.height);
    }
    std::unordered_map<std::string, bool> isTile;
    for (auto &sheet : sheets()) {
        bool isComplete = true;
        for (auto &tile : sheet.tiles) {
            isTile[tile + ".png"] = true;
            if (textures.count(tile + ".png") != 0 && isMissing(tile + ".png")) isComplete = false;
        }
        if (isComplete) continue;
        (sheet.hasWater ? water : closeUp).add(sheet.name + ".png", sheet.columns * Full_Size, sheet.rows * Full_Size, &sheet);
    }
    for (auto &entry : cache.fullEntries) {
        std::string name = pngName(entry.name);
        if (isTile.count(name) != 0 || !isMissing(name)) continue;
        if (isGround(name.substr(0, name.size() - 4))) {
            ground.add(name, entry.width + 2 * Border, entry.height + 2 * Border, nullptr, true);
        } else {
            (isCloseUp(name) ? closeUp : dungeon).add(name, entry.width, entry.height);
        }
    }
    int todo = 0;
    for (const Job *job : {&hud, &water, &closeUp, &ground, &dungeon}) for (auto &file : job->files) todo += file.cost;
    _todo = todo;

    auto writeRgb = [](const Image &image, const std::string &path) {
        std::vector<uint8_t> png;
        if (lodepng::encode(png, image.rgb, image.width, image.height, LCT_RGB) != 0) return false;
        FILE *out = fopen(path.c_str(), "wb");
        if (out == nullptr) return false;
        bool written = fwrite(png.data(), 1, png.size(), out) == png.size();
        return fclose(out) == 0 && written;
    };
    auto readRgb = [](const std::string &path, Image &image, int width, int height) {
        std::vector<uint8_t> png;
        unsigned w = 0, h = 0;
        if (!isCompletePng(path) || !readFile(path, png)) return false;
        if (lodepng::decode(image.rgb, w, h, png, LCT_RGB) != 0) return false;
        image.width = (int) w;
        image.height = (int) h;
        return image.width == width && image.height == height;
    };

    auto writeInput = [&](const Job::File &file) {
        const std::string path = inputDir + "\\" + file.name;
        if (file.isGround) {
            Image texture;
            return cache.readImage(*textures.at(file.name), texture) && writeRgb(addBorder(texture), path);
        }
        if (file.sheet == nullptr) return cache.writePng(*textures.at(file.name), path);
        const Sheet &sheet = *file.sheet;
        Image joined(sheet.columns * Full_Size, sheet.rows * Full_Size);  // black where a tile does not exist
        for (int i = 0; i < (int) sheet.tiles.size(); ++i) {
            auto it = textures.find(sheet.tiles[i] + ".png");
            if (it == textures.end()) it = textures.find(sheet.fallbacks[i] + ".png");
            if (it == textures.end() || it->second->width != Full_Size || it->second->height != Full_Size) continue;
            Image tile;
            if (!cache.readImage(*it->second, tile)) return false;
            putTile(joined, tile, i % sheet.columns, i / sheet.columns);
        }
        return writeRgb(joined, path);
    };

    // returns the number of textures that could not be made
    auto finishGround = [&](const std::string &name, const std::string &path) {
        const int size = (Full_Size + 2 * Border) * 4;
        Image large;
        if (!readRgb(path, large, size, size)) return 1;
        Image texture = addDetail(large, name.substr(0, name.size() - 4));
        return writeImage(texture, outputDir + "\\tile.png", targetDir + "\\" + name) ? 0 : 1;
    };

    // cuts the sheet into the tiles of the game. returns the number of tiles that could not be made
    auto cutSheet = [&](const Sheet &sheet, const std::string &path) {
        std::vector<int> missing;
        for (int i = 0; i < (int) sheet.tiles.size(); ++i) {
            if (textures.count(sheet.tiles[i] + ".png") != 0 && isMissing(sheet.tiles[i] + ".png")) missing.push_back(i);
        }
        const int size = Full_Size * 4;
        Image large;
        if (!readRgb(path, large, sheet.columns * size, sheet.rows * size)) return (int) missing.size();
        if (sheet.hasWater) sharpenWater(large);
        int failed = 0;
        for (int i : missing) {
            Image tile = cutTile(large, sheet.columns, sheet.rows, i % sheet.columns, i / sheet.columns, size);
            if (!writeImage(tile, outputDir + "\\tile.png", targetDir + "\\" + sheet.tiles[i] + ".png")) ++failed;
        }
        return failed;
    };

    int missing = 0;
    int doneBefore = 0;
    for (const Job *job : {&hud, &water, &closeUp, &ground, &dungeon}) {
        if (job->files.empty()) continue;
        removePngDir(inputDir);  // of the last job or of a run that was killed
        removePngDir(outputDir);
        CreateDirectoryA(inputDir.c_str(), nullptr);
        CreateDirectoryA(outputDir.c_str(), nullptr);
        for (auto &file : job->files) {
            if (_cancel) return "Cancelled";
            if (!writeInput(file)) return "Failed to write " + inputDir + "\\" + file.name;
        }

        SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
        HANDLE log = CreateFileA(
            logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr
        );
        STARTUPINFOA startup{};
        startup.cb = sizeof(startup);
        if (log != INVALID_HANDLE_VALUE) {
            startup.dwFlags = STARTF_USESTDHANDLES;
            startup.hStdOutput = log;
            startup.hStdError = log;
        }
        std::string command = "\"" + program + "\" -i " + Work_Input + " -o " + Work_Output
            + " -n " + std::to_string(job->noise) + " -s " + std::to_string(job->scale) + " -m waifu2x\\models-cunet";
        PROCESS_INFORMATION process{};
        // a missing vulkan driver should end up in the launcher and not in a message box
        UINT oldMode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        BOOL started = CreateProcessA(
            program.c_str(), command.data(), nullptr, nullptr, log != INVALID_HANDLE_VALUE,
            CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, flameDir.c_str(), &startup, &process
        );
        SetErrorMode(oldMode);
        if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
        if (!started) return "Failed to start " + program;
        struct ProcessGuard {
            PROCESS_INFORMATION &process;
            void stop() {
                if (WaitForSingleObject(process.hProcess, 0) != WAIT_TIMEOUT) return;
                TerminateProcess(process.hProcess, 1);
                WaitForSingleObject(process.hProcess, 5000);
            }
            ~ProcessGuard() {
                stop();
                CloseHandle(process.hThread);
                CloseHandle(process.hProcess);
            }
        } guard{process};
        // without vulkan the program crashes, and the crash dialog of wine keeps the process alive
        std::string failure;
        std::vector<const Job::File *> waiting;
        for (auto &file : job->files) waiting.push_back(&file);
        int doneNow = 0;
        int madeNow = 0;
        auto finishFile = [&](const Job::File &file) {
            const std::string result = outputDir + "\\" + file.name;
            int failed = file.isGround ? finishGround(file.name, result) : cutSheet(*file.sheet, result);
            missing += failed;
            if (failed == 0) ++madeNow;
        };
        DWORD lastProgress = GetTickCount();
        while (WaitForSingleObject(process.hProcess, 200) == WAIT_TIMEOUT) {
            const size_t before = waiting.size();
            std::erase_if(waiting, [&](const Job::File *file) {
                const std::string result = outputDir + "\\" + file->name;
                if (!fileExists(result)) return false;
                if (file->needsWork()) {
                    // a sheet takes long, so its tiles are saved at once and not lost by a cancel
                    if (_cancel || !isCompletePng(result)) return false;
                    finishFile(*file);
                }
                doneNow += file->cost;
                return true;
            });
            if (waiting.size() != before) lastProgress = GetTickCount();
            _done = doneBefore + doneNow;
            if (doneNow == 0 && logTells(logPath, {"vkCreateInstance failed", "invalid gpu device"})) failure = No_Vulkan;
            else if (GetTickCount() - lastProgress > Stall_Milliseconds) failure = "The upscaler stopped working";
            if (_cancel || !failure.empty()) {
                guard.stop();
                break;
            }
        }

        // the exit code is not enough: the program returns 0 for files it could not write.
        // the finished files are also kept after a cancel, the next start goes on with the rest
        for (const Job::File *file : waiting) if (file->needsWork() && !_cancel) finishFile(*file);
        for (auto &file : job->files) {
            doneBefore += file.cost;
            if (file.needsWork()) continue;
            const std::string result = outputDir + "\\" + file.name;
            const bool isGood = (isUsablePng(result) || isLargePng(result)) && isCompletePng(result);
            if (isGood && MoveFileA(result.c_str(), (targetDir + "\\" + file.name).c_str())) ++madeNow;
            else ++missing;
        }
        _done = doneBefore;
        if (_cancel) return "Cancelled";
        if (!failure.empty()) return failure + ". See flame\\" + Log_Name;
        if (madeNow == 0) return std::string(No_Vulkan) + ". See flame\\" + Log_Name;
    }
    if (missing != 0) return std::to_string(missing) + " textures could not be made. See flame\\" + Log_Name;
    return "";
}
