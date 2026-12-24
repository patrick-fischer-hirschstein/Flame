//
// Fine structure for the upscaled textures of the earth and of the dungeon heart
//
// These textures cover most of the screen and are seen from close up, but a texture of 128x128 pixels has
// no grain that could be enlarged. The upscaler only makes smooth areas out of it. So they get 512 pixels
// and a relief of crumbs and grains, like the water of the 3d map. The relief is the same in all textures and
// periodic, so it goes on in the next tile.
//
// see Upscaler in upscaled_textures.cpp
//
#include "ground_textures.h"
#include "texture_planes.h"
#include <algorithm>
#include <cmath>

using patch::map_textures::Image;
using patch::texture_planes::Plane;
using patch::texture_planes::blur;
using patch::texture_planes::fractal;
using patch::texture_planes::toByte;

namespace {

    constexpr int Texture_Size = 512;
    constexpr int Margin = patch::ground_textures::Border * 4;

    enum Kind {
        None,
        Earth,  // only the brown parts, not the gold, the gems or the stones
        Tagged,  // the blue variants of the earth that is marked for digging
        Rock,  // everything
        Slab,  // everything but the coloured gem of the owner
        Stone,  // chiselled stone, the brown parts are earth
        Flesh,
    };

    struct Style {
        Kind kind = None;
        float strength = 1;
    };

    bool startsWith(const std::string &name, const char *text) {
        return name.rfind(text, 0) == 0;
    }

    Style findStyle(const std::string &name) {
        auto isOneOf = [&name](std::initializer_list<const char *> names) {
            return std::any_of(names.begin(), names.end(), [&name](const char *other) { return name == other; });
        };
        if (isOneOf({"t_rock_tagged", "t_gold_tagged", "t_gems_tagged"})) return {Tagged};
        if (startsWith(name, "t_impen_rock")) return {Rock};
        if (startsWith(name, "t_claimed_top")) return {Earth};
        if (startsWith(name, "t_claimed_path") || isOneOf({"t_claimed_good", "t_claimed_neutral", "herofloor", "hero_outpost"})) return {Slab, 0.6f};
        if (isOneOf({"t_rock_wall", "t_rock_wall2", "t_gold_wall", "t_gems_wall", "d heart wall", "dheartrubble"})) return {Earth, 0.7f};
        if (startsWith(name, "dheart wall_destroyed")) return {Earth, 0.7f};
        if (startsWith(name, "t_rock_") || startsWith(name, "t_gold_top") || startsWith(name, "t_water_bed")) return {Earth};
        if (isOneOf({"t_gems_top", "herotop", "brick capstone"})) return {Earth};
        if (name == "dheart" || startsWith(name, "dheartdecay")) return {Flesh};
        if (startsWith(name, "d heart ") || isOneOf({"dheartflr", "dheartflrcorner", "dheartstep"})) return {Stone};
        if (isOneOf({"arch", "arch2", "gargoyle"})) return {Stone, 0.5f};
        return {};
    }

    float smooth(float v, float from, float to) {
        const float t = std::clamp((v - from) / (to - from), 0.0f, 1.0f);
        return t * t * (3 - 2 * t);
    }

    // the light from the upper left on a periodic height field
    Plane relief(const Plane &height) {
        const int n = Texture_Size;
        Plane light(n, n);
        double squares = 0;
        for (int y = 0; y < n; ++y) {
            const size_t next = (size_t) ((y + 1) % n) * n, last = (size_t) ((y + n - 1) % n) * n;
            for (int x = 0; x < n; ++x) {
                const float v = height.v[next + (x + 1) % n] - height.v[last + (x + n - 1) % n];
                light.v[(size_t) y * n + x] = v;
                squares += v * v;
            }
        }
        const float scale = (float) (1 / std::sqrt(std::max(squares / (double) light.size(), 1e-30)));
        for (float &v : light.v) v = std::clamp(v * scale, -2.8f, 2.8f);
        return light;
    }

    struct Reliefs {
        Plane earth{Texture_Size, Texture_Size};
        Plane stone{Texture_Size, Texture_Size};
        Plane flesh{Texture_Size, Texture_Size};

        Reliefs() {
            const int n = Texture_Size;
            auto noise = [](uint32_t seed, float low, float high, float beta) { return fractal(n, n, seed, low, high, beta); };
            Plane grain = noise(3, 2.5f, 24, 1.5f), crumb = noise(8, 7, 26, 1.0f);
            const Plane cracks = noise(4, 6, 60, 1.6f), rough = noise(5, 60, 300, 1.6f);
            Plane chisel = noise(11, 2.2f, 14, 1.0f), chips = noise(12, 5, 40, 1.7f), veins = noise(13, 5, 48, 1.5f);
            for (size_t i = 0; i < grain.size(); ++i) {
                grain.v[i] -= 1.8f * std::min(std::fabs(cracks.v[i]), 0.8f);
                crumb.v[i] = std::max(crumb.v[i], 0.6f);
                chips.v[i] = std::max(chips.v[i], 0.2f);
                veins.v[i] = -std::fabs(veins.v[i]);
            }
            grain = relief(blur(grain, 0.7f, true));
            crumb = relief(crumb);
            chisel = relief(blur(chisel, 0.6f, true));
            chips = relief(chips);
            veins = relief(blur(veins, 0.9f, true));
            for (size_t i = 0; i < grain.size(); ++i) {
                const float local = std::clamp(0.75f + 0.35f * rough.v[i], 0.3f, 1.3f);
                earth.v[i] = local * (8.0f * grain.v[i] + 4.5f * crumb.v[i]);
                stone.v[i] = local * 7.5f * (0.8f * chisel.v[i] + 0.7f * chips.v[i]);
                flesh.v[i] = 1.6f * veins.v[i];
            }
        }
    };

}

bool patch::ground_textures::isGround(const std::string &flatName) {
    return findStyle(flatName).kind != None;
}

Image patch::ground_textures::addBorder(const Image &texture) {
    Image out(texture.width + 2 * Border, texture.height + 2 * Border);
    auto mirror = [](int i, int n) { return i < 0 ? -1 - i : i < n ? i : 2 * n - 1 - i; };
    uint8_t *pixel = out.rgb.data();
    for (int y = 0; y < out.height; ++y) {
        const uint8_t *line = texture.rgb.data() + (size_t) mirror(y - Border, texture.height) * texture.width * 3;
        for (int x = 0; x < out.width; ++x, pixel += 3) {
            const uint8_t *from = line + (size_t) mirror(x - Border, texture.width) * 3;
            std::copy(from, from + 3, pixel);
        }
    }
    return out;
}

Image patch::ground_textures::addDetail(const Image &large, const std::string &flatName) {
    static const Reliefs reliefs;
    const Style style = findStyle(flatName);
    const int w = large.width, h = large.height;
    const size_t count = (size_t) w * h;

    Plane lum(w, h);
    for (size_t i = 0; i < count; ++i) lum.v[i] = (float) (large.rgb[i * 3] + large.rgb[i * 3 + 1] + large.rgb[i * 3 + 2]) / 3;

    // where the structure belongs to
    Plane mask(w, h), brown(w, h);
    {
        Plane channel(w, h);
        std::vector<Plane> soft;
        for (int c = 0; c < 3; ++c) {
            for (size_t i = 0; i < count; ++i) channel.v[i] = large.rgb[i * 3 + c];
            soft.push_back(blur(channel, 3));
        }
        for (size_t i = 0; i < count; ++i) {
            const float r = soft[0].v[i], g = soft[1].v[i], b = soft[2].v[i];
            brown.v[i] = smooth(r - b, 18, 40) * smooth(r - g, 4, 14);
            switch (style.kind) {
                case Earth: mask.v[i] = brown.v[i]; break;
                case Tagged: mask.v[i] = smooth(b - r, 30, 60); break;
                case Slab: mask.v[i] = 1 - smooth(std::max({r, g, b}) - std::min({r, g, b}), 70, 100); break;
                default: mask.v[i] = 1; break;
            }
        }
        mask = blur(mask, 2);
    }

    const Plane fine = blur(lum, 2.2f), local = blur(lum, 8);
    const float sharpness = style.kind == Flesh ? 1.3f : 0.9f;
    Image out(w - 2 * Margin, h - 2 * Margin);
    uint8_t *pixel = out.rgb.data();
    for (int y = Margin; y < h - Margin; ++y) {
        for (int x = Margin; x < w - Margin; ++x, pixel += 3) {
            const size_t i = (size_t) y * w + x;
            const size_t tile = (size_t) ((y - Margin) % Texture_Size) * Texture_Size + (x - Margin) % Texture_Size;
            float structure = mask.v[i] * reliefs.earth.v[tile];
            if (style.kind == Stone) structure = reliefs.stone.v[tile] * (1 - brown.v[i]) + 0.45f * reliefs.earth.v[tile] * brown.v[i];
            if (style.kind == Flesh) structure = reliefs.flesh.v[tile];
            const float level = std::clamp(local.v[i] / 80, 0.35f, 1.5f);  // dark parts get less
            const float add = sharpness * (lum.v[i] - fine.v[i]) + structure * level * style.strength;
            const float gain = 1 + 0.85f * add / std::max(lum.v[i], 8.0f);
            for (int c = 0; c < 3; ++c) pixel[c] = toByte((float) large.rgb[i * 3 + c] * gain + 0.15f * add);
        }
    }
    return out;
}
