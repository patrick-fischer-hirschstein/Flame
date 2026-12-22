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
//
// see dk2/engine/scene/MyCESurfHandle.cpp
//
#include "upscaled_textures.h"
#include <dk2/resources/MyResources.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include <patches/alternative_resources.h>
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

    // the upscaler for the button of the launcher, see HIRES.md for where it comes from
    constexpr char Program_Dir[] = "flame\\waifu2x";
    constexpr char Program_Name[] = "waifu2x-ncnn-vulkan.exe";
    constexpr char Log_Name[] = "texture-upscale.log";
    // folders inside of flame, they only exist while the upscaler runs
    constexpr char Work_Input[] = "texture-work-in";
    constexpr char Work_Output[] = "texture-work-out";
    constexpr char No_Vulkan[] = "The upscaler made no files. It needs a graphics card with Vulkan";
    constexpr DWORD Stall_Milliseconds = 120000;  // without a new file. one takes less than a second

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
                if (length <= prefixLength + levelLength) continue;
                if (_strnicmp(name, Texture_Prefix, prefixLength) != 0) continue;
                if (strcmp(name + length - levelLength, Texture_Level0) != 0) continue;
                uint32_t header[3];  // width, height, size of the compressed data
                if (fseek(data, (long) offset, SEEK_SET) != 0) continue;
                if (fread(header, 1, sizeof(header), data) != sizeof(header)) continue;
                if (header[0] == 0 || header[1] == 0 || header[0] > Export_MaxSize || header[1] > Export_MaxSize) continue;
                if (header[2] < 9 || header[2] > 0x100000) continue;
                entries.push_back({
                    std::string(name, length - levelLength), offset + (uint32_t) sizeof(header),
                    (int) header[0], (int) header[1], header[2]
                });
            }
            return !entries.empty();
        }

        bool writePng(const Entry &entry, const std::string &path) {
            std::vector<uint8_t> packed(entry.size + 16);  // the decoder reads whole words
            if (fseek(data, (long) entry.offset, SEEK_SET) != 0) return false;
            if (fread(packed.data(), 1, entry.size, data) != entry.size) return false;
            // The decoder works in blocks of 8x8.
            // It keeps the masks of the last call and only compares red and green with them. Red and blue
            // are swapped here against the surfaces of the engine, so the engine sets its own masks again
            const int stride = (entry.width + 7) & ~7;
            const int lines = (entry.height + 7) & ~7;
            std::vector<uint32_t> pixels((size_t) stride * lines);
            dk2::tqia_init(0x000000FF, 0x0000FF00, 0x00FF0000, (int) 0xFF000000);
            dk2::tqia_decompressJpeg(
                packed.data(), (uint16_t *) pixels.data(), stride * 4, (uint32_t) entry.width, (uint32_t) entry.height
            );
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

    int countPngs(const std::string &dir) {
        int count = 0;
        WIN32_FIND_DATAA found;
        HANDLE find = FindFirstFileA((dir + "\\*.png").c_str(), &found);
        if (find == INVALID_HANDLE_VALUE) return 0;
        do ++count; while (FindNextFileA(find, &found));
        FindClose(find);
        return count;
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

    std::string dir = std::string(dk2::fs_getExeDir()) + Export_Dir;
    CreateDirectoryA(dir.c_str(), nullptr);
    TextureCache cache;
    if (!cache.open()) {
        patch::log::err("failed to read the texture cache for the export");
        return;
    }
    int count = 0;
    for (auto &entry : cache.entries) {
        if (cache.writePng(entry, dir + "\\" + pngName(entry.name))) ++count;
    }
    patch::log::dbg("exported %d HUD textures to %s", count, dir.c_str());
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
        total = (int) cache.entries.size();
        std::string dir = replacementDir() + "\\";
        for (auto &entry : cache.entries) {
            if (fileExists(dir + pngName(entry.name))) ++present;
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
        std::string error = run();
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
    const std::string flameDir = std::string(dk2::fs_getExeDir()) + "flame";
    const std::string inputDir = flameDir + "\\" + Work_Input;
    const std::string outputDir = flameDir + "\\" + Work_Output;
    const std::string targetDir = replacementDir();
    struct Cleanup {
        const std::string &input, &output;
        ~Cleanup() { removePngDir(input); removePngDir(output); }
    } cleanup{inputDir, outputDir};
    removePngDir(inputDir);  // rest of a run that was killed
    removePngDir(outputDir);
    CreateDirectoryA(inputDir.c_str(), nullptr);
    CreateDirectoryA(outputDir.c_str(), nullptr);
    CreateDirectoryA((std::string(dk2::fs_getExeDir()) + "Data\\EngineTextures").c_str(), nullptr);
    CreateDirectoryA(targetDir.c_str(), nullptr);

    std::vector<std::string> names;
    {
        TextureCache cache;
        if (!cache.open()) return "The texture cache of the game was not found";
        for (auto &entry : cache.entries) {
            if (_cancel) return "Cancelled";
            std::string name = pngName(entry.name);
            if (fileExists(targetDir + "\\" + name)) continue;  // never replaces a file of the user
            if (!cache.writePng(entry, inputDir + "\\" + name)) return "Failed to write " + inputDir + "\\" + name;
            names.push_back(name);
        }
    }
    if (names.empty()) return "";
    _todo = (int) names.size();

    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    HANDLE log = CreateFileA(
        (flameDir + "\\" + Log_Name).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr
    );
    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    if (log != INVALID_HANDLE_VALUE) {
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = log;
        startup.hStdError = log;
    }
    std::string program = std::string(dk2::fs_getExeDir()) + Program_Dir + "\\" + Program_Name;
    std::string command = "\"" + program + "\" -i " + Work_Input + " -o " + Work_Output + " -n 1 -s 2 -m waifu2x\\models-cunet";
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
    // without vulkan the program crashes, and the crash dialog of wine keeps the process alive
    const std::string logPath = flameDir + "\\" + Log_Name;
    std::string failure;
    DWORD lastProgress = GetTickCount();
    while (WaitForSingleObject(process.hProcess, 200) == WAIT_TIMEOUT) {
        int count = countPngs(outputDir);
        if (count != _done) {
            _done = count;
            lastProgress = GetTickCount();
        }
        if (count == 0 && logTells(logPath, {"vkCreateInstance failed", "invalid gpu device"})) failure = No_Vulkan;
        else if (GetTickCount() - lastProgress > Stall_Milliseconds) failure = "The upscaler stopped working";
        if (_cancel || !failure.empty()) {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 5000);
            break;
        }
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (_cancel) return "Cancelled";
    if (!failure.empty()) return failure + ". See flame\\" + Log_Name;

    // the exit code is not enough: the program returns 0 for files it could not write
    int missing = 0;
    for (auto &name : names) {
        std::string result = outputDir + "\\" + name;
        if (!isUsablePng(result) || !MoveFileA(result.c_str(), (targetDir + "\\" + name).c_str())) ++missing;
    }
    if (missing == (int) names.size()) {
        return std::string(No_Vulkan) + ". See flame\\" + Log_Name;
    }
    if (missing != 0) return std::to_string(missing) + " textures could not be made. See flame\\" + Log_Name;
    return "";
}
