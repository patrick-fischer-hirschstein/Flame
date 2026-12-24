//
// Calm and sharp water and lava of the dungeon
//
// With bump mapping the game does not use its animated water texture. It draws a plain colour and adds a
// picture of a cave with a few torches (BumpWaterEnvMap0, 128x128 pixels for several tiles). The bump map
// should break this picture up into waves, but ddraw of wine offers no texture format for bump maps, so only
// the blurred picture is left. It is moved by the slope of the water surface, up to its whole size and
// in steps of 50 ms, so every splash makes the lights jump around.
//
// Here the water has three layers instead, all of them fixed to the world:
// - the colour of the water with a faint reflection of the torches, from the picture of the game
// - two different layers of wave crests that slide slowly over each other. Their product looks like moving
//   water. Only texture coordinates change with the time, so it is smooth with every frame rate
//
// The lava has the same problem: the picture that is added has two round glows (BumpLavaEnvMap0). A wave moves
// them, and it goes on with every frame and not with the time, so it is faster the faster the game is. Here the
// crust keeps its texture and two layers of heat slide slowly over it.
//
#include "water.h"
#include "texture_planes.h"
#include <dk2/MyCEngineSurfDesc.h>
#include <dk2/MySurface.h>
#include <dk2/Obj448C20.h>
#include <dk2/engine/scene/MyDirectDraw_flags.h>
#include <dk2/engine/scene/RenderState_flags.h>
#include <dk2/utils/Vec3i.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include <patches/logging.h>
#include <patches/opengl/opengl_patch.h>
#include <tools/flame_config.h>
#include <algorithm>
#include <cmath>
#include <future>
#include <vector>

using patch::texture_planes::Plane;
using patch::texture_planes::blur;
using patch::texture_planes::fractal;
using patch::texture_planes::toByte;

namespace {

    flame_config::define_flame_option<bool> o_calmWater(
        "flame:hires:calm-water", flame_config::OG_Config,
        "Sharp water with slow waves\n"
        "Is only used together with bump mapping (-EnableBumpMapping), where the water of the game is a\n"
        "blurred picture that jumps with every splash\n"
        "false: water of the game\n",
        true
    );

    flame_config::define_flame_option<bool> o_calmLava(
        "flame:hires:calm-lava", flame_config::OG_Config,
        "Lava with a slow glow\n"
        "Is only used together with bump mapping (-EnableBumpMapping), where two round glows jump over the\n"
        "lava of the game, faster with a higher frame rate\n"
        "false: lava of the game\n",
        true
    );

    constexpr int Size = 1024;
    constexpr int Heat_Size = 512;
    constexpr int Color_Size = 256;
    constexpr int Layers = 3;

    // tiles per repetition
    constexpr float Color_Tiles = 8;
    constexpr float Waves1_Tiles = 5;
    constexpr float Waves2_Tiles = 3.9f;
    constexpr float Cos2 = 0.8253356f, Sin2 = 0.5646425f;  // the second layer is turned

    using Pixels = std::vector<uint32_t>;

    std::future<Pixels> g_waves[2];
    Pixels g_pixels[Layers];
    struct Texture {
        IDirectDrawSurface4 *surface = nullptr;
        IDirect3DTexture2 *texture = nullptr;
    };
    std::future<Pixels> g_heat[2];
    Pixels g_heatPixels[2];
    Texture g_textures[Layers];
    Texture g_heatTextures[2];  // for the stages 1 and 2, stage 0 has the crust of the game
    bool g_isPrepared = false;
    bool g_isFailed = false;
    bool g_isLavaFailed = false;

    uint32_t gray(float v) {
        return toByte(v * 255) * 0x010101u;
    }

    float sample(const Plane &p, float x, float y) {
        const int x0 = (int) std::floor(x), y0 = (int) std::floor(y);
        const float fx = x - (float) x0, fy = y - (float) y0;
        const int mx = p.width - 1, my = p.height - 1;  // powers of 2
        auto at = [&](int ix, int iy) { return p.v[(size_t) (iy & my) * p.width + (ix & mx)]; };
        return (at(x0, y0) * (1 - fx) + at(x0 + 1, y0) * fx) * (1 - fy)
             + (at(x0, y0 + 1) * (1 - fx) + at(x0 + 1, y0 + 1) * fx) * fy;
    }

    // bright where the noise is close to 0, that are thin curved lines
    float crest(float v, float width) {
        return std::exp(-(std::sqrt(v * v + width * width) - width) * 2.6f);
    }

    Pixels makeWaves(uint32_t seed) {
        const Plane big = fractal(Size, Size, seed, 70, 260, 1.6f);
        const Plane bendX = fractal(Size, Size, seed + 1, 90, 400, 2.0f);
        const Plane bendY = fractal(Size, Size, seed + 2, 90, 400, 2.0f);
        const Plane little = fractal(Size, Size, seed + 3, 34, 120, 1.6f);
        const Plane fine = fractal(Size, Size, seed + 4, 5, 40, 1.4f);
        constexpr float Bend = 0.016f * Size;
        Pixels out((size_t) Size * Size);
        for (int y = 0; y < Size; ++y) {
            for (int x = 0; x < Size; ++x) {
                const size_t i = (size_t) y * Size + x;
                const float sx = (float) x + bendX.v[i] * Bend, sy = (float) y + bendY.v[i] * Bend;
                const float h = sample(big, sx, sy);
                const float crests = crest(h, 0.26f) + 0.3f * crest(sample(little, sx, sy), 0.3f);
                out[i] = gray(0.40f + 0.13f * std::pow(crests, 1.6f) + 0.035f * h + 0.016f * fine.v[i]);
            }
        }
        return out;
    }

    // a factor for the crust, the hot places are more yellow
    Pixels makeHeat(uint32_t seed) {
        const Plane heat = fractal(Heat_Size, Heat_Size, seed, 50, 220, 1.8f);
        Pixels out(heat.size());
        for (size_t i = 0; i < out.size(); ++i) {
            const float h = std::clamp(heat.v[i], -1.8f, 1.8f);
            out[i] = toByte((0.56f + 0.11f * h) * 255) << 16 | toByte((0.53f + 0.16f * h) * 255) << 8
                   | toByte((0.50f + 0.13f * h) * 255);
        }
        return out;
    }

    // the glow of the torches in the picture of the game over the colour of deep water
    Pixels makeColor() {
        constexpr float Water[3] = {27, 64, 70}, Rock[3] = {52, 40, 28}, Glow = 0.55f;
        Pixels out((size_t) Color_Size * Color_Size, 0x1B4046);
        dk2::MySurface *png = dk2::static_CBridge_loadPng("BumpWaterEnvMap0");
        if (png == nullptr || png->lpSurface == nullptr) return out;
        const dk2::MySurfDesc &desc = png->desc;
        const int bytes = (int) desc.dwRGBBitCount / 8;
        if (bytes != 3 && bytes != 4 || desc.isBytePerPixel || png->size.w != 128 || png->size.h != 128) return out;
        const uint32_t masks[3] = {desc.dwRBitMask, desc.dwGBitMask, desc.dwBBitMask};
        std::vector<Plane> channels;
        for (uint32_t mask : masks) {
            int shift = 0;
            while (shift < 24 && ((mask >> shift) & 1) == 0) ++shift;
            Plane plane(128, 128);
            for (int y = 0; y < 128; ++y) {
                auto *line = (const uint8_t *) png->lpSurface + y * png->lPitch;
                for (int x = 0; x < 128; ++x) plane.v[y * 128 + x] = (float) line[x * bytes + shift / 8];
            }
            channels.push_back(blur(plane, 1.2f, true));
        }
        for (int y = 0; y < Color_Size; ++y) {
            for (int x = 0; x < Color_Size; ++x) {
                uint32_t pixel = 0;
                for (int c = 0; c < 3; ++c) {
                    const float v = sample(channels[c], (float) x * 128 / Color_Size, (float) y * 128 / Color_Size);
                    pixel = pixel << 8 | toByte(Water[c] + Glow * std::max(v - Rock[c], 0.0f));
                }
                out[(size_t) y * Color_Size + x] = pixel;
            }
        }
        return out;
    }

    Pixels half(const Pixels &in, int size) {
        const int n = size / 2;
        Pixels out((size_t) n * n);
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                const uint32_t *p = in.data() + (size_t) (2 * y) * size + 2 * x;
                const uint32_t four[4] = {p[0], p[1], p[size], p[size + 1]};
                uint32_t pixel = 0;
                for (int shift = 0; shift < 24; shift += 8) {
                    uint32_t sum = 2;
                    for (uint32_t v : four) sum += v >> shift & 0xFF;
                    pixel |= (sum / 4) << shift;
                }
                out[(size_t) y * n + x] = pixel;
            }
        }
        return out;
    }

    void initDesc(DDSURFACEDESC2 &desc, int size) {
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
        desc.dwWidth = desc.dwHeight = size;
        desc.ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
        desc.ddpfPixelFormat.dwFlags = DDPF_RGB;
        desc.ddpfPixelFormat.dwRGBBitCount = 32;
        desc.ddpfPixelFormat.dwRBitMask = 0xFF0000;
        desc.ddpfPixelFormat.dwGBitMask = 0xFF00;
        desc.ddpfPixelFormat.dwBBitMask = 0xFF;
    }

    bool fillLevel(IDirectDrawSurface4 *level, const Pixels &pixels, int size) {
        DDSURFACEDESC2 desc;
        initDesc(desc, size);
        desc.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY;
        IDirectDrawSurface4 *source = nullptr;
        if (dk2::MyDirectDraw_instance_devTexture.dd4->CreateSurface(&desc, &source, nullptr) != DD_OK) return false;
        bool ok = false;
        DDSURFACEDESC2 locked;
        memset(&locked, 0, sizeof(locked));
        locked.dwSize = sizeof(locked);
        if (source->Lock(nullptr, &locked, DDLOCK_WAIT, nullptr) == DD_OK) {
            for (int y = 0; y < size; ++y)
                memcpy((uint8_t *) locked.lpSurface + y * locked.lPitch, pixels.data() + (size_t) y * size, size * 4);
            source->Unlock(nullptr);
            ok = level->BltFast(0, 0, source, nullptr, DDBLTFAST_WAIT) == DD_OK;
        }
        source->Release();
        return ok;
    }

    bool createTexture(Texture &out, Pixels pixels, int size) {
        DDSURFACEDESC2 desc;
        initDesc(desc, size);
        desc.dwFlags |= DDSD_MIPMAPCOUNT;
        desc.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
        int levels = 1;
        while (size >> levels >= 4) ++levels;
        desc.dwMipMapCount = levels;
        if (dk2::MyDirectDraw_instance_devTexture.dd4->CreateSurface(&desc, &out.surface, nullptr) != DD_OK) {
            out.surface = nullptr;
            return false;
        }
        if (out.surface->QueryInterface(IID_IDirect3DTexture2, (void **) &out.texture) != DD_OK) {
            out.texture = nullptr;
            return false;
        }
        IDirectDrawSurface4 *level = out.surface;
        level->AddRef();
        bool ok = true;
        for (int i = 0; ok; ++i, size /= 2) {
            ok = fillLevel(level, pixels, size);
            if (!ok || i + 1 == levels) break;
            pixels = half(pixels, size);
            DDSCAPS2 caps;
            memset(&caps, 0, sizeof(caps));
            caps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
            IDirectDrawSurface4 *next = nullptr;
            ok = level->GetAttachedSurface(&caps, &next) == DD_OK;
            level->Release();
            level = next;
        }
        if (level != nullptr) level->Release();
        return ok;
    }

    void releaseTextures(Texture *textures, int count) {
        for (int i = 0; i < count; ++i) {
            Texture &t = textures[i];
            if (t.texture != nullptr) t.texture->Release();
            if (t.surface != nullptr) t.surface->Release();
            t = Texture();
        }
    }

    // releases them if they are lost
    bool isUsable(Texture *textures, int count) {
        if (textures[0].surface == nullptr) return false;
        bool isLost = false;
        for (int i = 0; i < count; ++i) if (textures[i].surface->IsLost() != DD_OK) isLost = true;
        if (isLost) releaseTextures(textures, count);
        return !isLost;
    }

    bool createTextures(Texture *textures, const Pixels *pixels, const int *sizes, int count) {
        for (int i = 0; i < count; ++i) {
            if (createTexture(textures[i], pixels[i], sizes[i])) continue;
            patch::log::err("failed to create the textures of the water or lava");
            releaseTextures(textures, count);
            return false;
        }
        return true;
    }

    std::vector<patch::water::Point> g_points;
    DWORD g_pointsTime = 0;
    int g_pointsFrame = -1;

}

void patch::water::prepare() {
    if (g_isPrepared || patch::opengl_patch::enabled) return;
    if (dk2::MyDirectDraw_instance_triangles.texturesCount < Layers) return;  // no bump mapping
    if ((dk2::MyDirectDraw_instance_triangles.flags & MyDirectDraw_isSoftware3D_MMX) != 0) return;
    g_isPrepared = true;
    for (int i = 0; i < 2; ++i) {
        if (*o_calmWater) g_waves[i] = std::async(std::launch::async, makeWaves, i == 0 ? 11 : 47);
        if (*o_calmLava) g_heat[i] = std::async(std::launch::async, makeHeat, i == 0 ? 83 : 131);
    }
}

bool patch::water::isReady() {
    if (!g_isPrepared || g_isFailed || !*o_calmWater) return false;
    if (dk2::MyDirectDraw_instance_triangles.texturesCount < Layers) return false;
    if (isUsable(g_textures, Layers)) return true;
    if (g_pixels[0].empty()) {
        g_pixels[0] = makeColor();
        g_pixels[1] = g_waves[0].get();
        g_pixels[2] = g_waves[1].get();
    }
    const int sizes[Layers] = {Color_Size, Size, Size};
    g_isFailed = !createTextures(g_textures, g_pixels, sizes, Layers);
    return !g_isFailed;
}

bool patch::water::isLavaReady() {
    if (!g_isPrepared || g_isLavaFailed || !*o_calmLava) return false;
    if (dk2::MyDirectDraw_instance_triangles.texturesCount < Layers) return false;
    if (isUsable(g_heatTextures, 2)) return true;
    if (g_heatPixels[0].empty()) for (int i = 0; i < 2; ++i) g_heatPixels[i] = g_heat[i].get();
    const int sizes[2] = {Heat_Size, Heat_Size};
    g_isLavaFailed = !createTextures(g_heatTextures, g_heatPixels, sizes, 2);
    return !g_isLavaFailed;
}

void patch::water::release() {
    releaseTextures(g_textures, Layers);
    releaseTextures(g_heatTextures, 2);
}

void patch::water::enableStates(bool isLava) {
    IDirect3DDevice3 *dev = dk2::MyDirectDraw_instance_triangles.d3d3_halDevice;
    for (int i = 0; i < Layers; ++i) {
        // colour * light * 2 * waves * 2 * waves, with heat in place of the waves for the lava
        dev->SetTextureStageState(i, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        dev->SetTextureStageState(i, D3DTSS_COLORARG2, i == 0 ? D3DTA_DIFFUSE : D3DTA_CURRENT);
        dev->SetTextureStageState(i, D3DTSS_COLOROP, i == 0 ? D3DTOP_MODULATE : D3DTOP_MODULATE2X);
        dev->SetTextureStageState(i, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        dev->SetTextureStageState(i, D3DTSS_ALPHAARG2, i == 0 ? D3DTA_DIFFUSE : D3DTA_CURRENT);
        // the crust of the game has its own transparency
        dev->SetTextureStageState(i, D3DTSS_ALPHAOP, isLava && i == 0 ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
        if (!isLava || i != 0) dev->SetTextureStageState(i, D3DTSS_MIPFILTER, D3DTFP_LINEAR);
    }
}

void patch::water::disableStates() {
    IDirect3DDevice3 *dev = dk2::MyDirectDraw_instance_triangles.d3d3_halDevice;
    for (int i = 0; i < Layers; ++i) dev->SetTextureStageState(i, D3DTSS_MIPFILTER, D3DTFP_NONE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    // the game binds nothing if it has no bump map, so the lava would use what is left here
    for (int i = 1; i < Layers; ++i) dev->SetTexture(i, nullptr);
}

void patch::water::bindTextures(uint32_t renderState) {
    IDirect3DDevice3 *dev = dk2::MyDirectDraw_instance_triangles.d3d3_halDevice;
    if ((renderState & RenderState_water) != 0) {
        for (int i = 0; i < Layers; ++i) dev->SetTexture(i, g_textures[i].texture);
    } else if ((renderState & RenderState_lava) != 0) {
        for (int i = 1; i < Layers; ++i) dev->SetTexture(i, g_heatTextures[i - 1].texture);
    }
}

void patch::water::updateSurface(const dk2::Obj448C20 &surface, int frame) {
    const size_t count = (size_t) surface.f10 * surface.f14;
    const DWORD now = dk2::getTimeMs();
    const bool isNew = g_points.size() != count;
    if (isNew) g_points.resize(count);
    else if (frame == g_pointsFrame) return;
    g_pointsFrame = frame;
    const float elapsed = (float) (now - g_pointsTime);
    g_pointsTime = now;
    const float k = isNew ? 1 : 1 - std::exp(-elapsed / 180);
    for (size_t i = 0; i < count; ++i) {
        const dk2::Vec3i &n = surface.pVec3i_0[i];
        Point &p = g_points[i];
        p.height += k * ((float) surface.i16Arr[i] / 131072.0f - p.height);
        // the slope of a splash is much steeper than calm water ever gets
        p.normal.x += k * (std::clamp((float) n.x / 131072.0f, -0.5f, 0.5f) - p.normal.x);
        p.normal.y += k * (std::clamp((float) n.z / 131072.0f, -0.5f, 0.5f) - p.normal.y);
        p.normal.z = -1;
    }
}

patch::water::Point patch::water::getPoint(int idx) {
    return g_points[idx];
}

namespace {

    struct Mapping {
        float tiles, cos, sin;  // tiles per repetition and rotation
        double speedU, speedV;  // repetitions per second
        float push;  // by the slope of the surface
    };

    void setUv(dk2::Uv2f &uv, const Mapping &m, float tileX, float tileY, float dx, float dy, const dk2::Vec3f &normal) {
        const double time = dk2::getTimeMs() * 0.001;
        const float c = m.cos / m.tiles, s = m.sin / m.tiles;
        // the whole part is the same for all corners of the tile and only costs precision
        const double u = c * tileX - s * tileY + time * m.speedU;
        const double v = s * tileX + c * tileY + time * m.speedV;
        uv.u = (float) (u - std::floor(u)) + c * dx - s * dy + normal.x * m.push;
        uv.v = (float) (v - std::floor(v)) + s * dx + c * dy + normal.y * m.push;
    }

    constexpr Mapping Water_Mapping[] = {
        {Color_Tiles, 1, 0, 0, 0, 0.02f},
        {Waves1_Tiles, 1, 0, 0.010, 0.005, 0.04f},
        {Waves2_Tiles, Cos2, Sin2, -0.009, 0.007, 0.04f},
    };
    constexpr Mapping Heat_Mapping[] = {
        {6.0f, 1, 0, 0.012, 0.007, 0},
        {4.7f, Cos2, Sin2, -0.010, 0.013, 0},
    };

}

void patch::water::setUvs(dk2::Uv2f *uvs, float tileX, float tileY, float dx, float dy, const dk2::Vec3f &normal) {
    for (int i = 0; i < Layers; ++i) setUv(uvs[i], Water_Mapping[i], tileX, tileY, dx, dy, normal);
}

void patch::water::setLavaUvs(dk2::Uv2f *uvs, float tileX, float tileY, float dx, float dy) {
    for (int i = 1; i < Layers; ++i) setUv(uvs[i], Heat_Mapping[i - 1], tileX, tileY, dx, dy, dk2::Vec3f {0, 0, -1});
}

double patch::water::getLavaPhase() {
    return dk2::getTimeMs() % 10000 / 10000.0;
}

void patch::water::setLight(dk2::Color3f &color) {
    // the water of the game with bump mapping hardly depends on the light. a part of it is enough to fit in
    for (float *c : {&color.r, &color.g, &color.b}) *c = 120 + 0.6f * std::clamp(*c, 0.0f, 255.0f);
}
