//
// Textures with more than 128x128 pixels
//
// The engine keeps the size of a texture in a byte, scales everything in 128x128 buffers and packs
// the textures into stage textures of 128x128. A texture of 128x128 fills a whole stage texture, and
// the vertices only have coordinates from 0 to 1 in it. So nothing in the engine has to know about a
// larger texture: it goes on working with the 128x128 one, only the surface of the graphics card
// behind the stage texture is exchanged by a larger one.
//
// The files are in the same folder and have the same names as the ones of upscaled_textures.cpp,
// they only have more pixels.
//
// see SurfHashList2::_probablySort
//
#include "large_textures.h"
#include <dk2/CEngineDDSurface.h>
#include <dk2/CEngineSurface.h>
#include <dk2/CEngineSurfaceBase.h>
#include <dk2/MyCESurfHandle.h>
#include <dk2/MyStringHashMap_MyCESurfHandle_entry.h>
#include <dk2/MySurface.h>
#include <dk2/RenderStageTex.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include <patches/logging.h>
#include <patches/upscaled_textures.h>
#include <cstdint>
#include <unordered_map>

namespace {

    constexpr int Stage_Size = 128;

    // the surfaces of the engine while a large one is in their place
    std::unordered_map<dk2::RenderStageTex *, dk2::CEngineSurfaceBase *> g_replaced;

    dk2::CEngineDDSurface *createSurface(int width, int height, dk2::MyCEngineSurfDesc *desc, int useVideoMemory) {
        auto *surf = (dk2::CEngineDDSurface *) dk2::MyHeap_alloc(sizeof(dk2::CEngineDDSurface));
        if (surf == nullptr) return nullptr;
        surf->constructor(width, height, desc, useVideoMemory);
        if (surf->createError) {
            surf->v_scalar_destructor(1);
            return nullptr;
        }
        return surf;
    }

    struct Channel {
        uint32_t mask;
        int shift = 0;

        explicit Channel(uint32_t mask) : mask(mask) {
            if (mask != 0) while (((mask >> shift) & 1) == 0) ++shift;
        }
        bool isByteOrNone() const { return mask == 0 || (mask >> shift) == 0xFF; }
        uint32_t get(uint32_t pixel) const { return mask == 0 ? 0xFF : (pixel & mask) >> shift; }
        uint32_t put(uint32_t value) const { return mask == 0 ? 0 : value << shift; }
    };

    bool copyPixels(dk2::CEngineDDSurface *dst, const dk2::MySurface *src) {
        const dk2::MySurfDesc &from = src->desc;
        const dk2::MyCEngineSurfDesc *to = dst->fC_desc;
        const int srcBytes = (int) from.dwRGBBitCount / 8;
        const Channel srcCh[4] = {
            Channel(from.dwRBitMask), Channel(from.dwGBitMask), Channel(from.dwBBitMask), Channel(from.dwRGBAlphaBitMask)
        };
        const Channel dstCh[4] = {Channel(to->_rmask), Channel(to->_gmask), Channel(to->_bmask), Channel(to->_amask)};
        if ((srcBytes != 3 && srcBytes != 4) || from.isBytePerPixel || to->bytesPerPixel != 4) return false;
        for (int c = 0; c < 4; ++c) if (!srcCh[c].isByteOrNone() || !dstCh[c].isByteOrNone()) return false;

        auto *dstLine = (uint8_t *) dst->v_lockBuf();
        if (dstLine == nullptr) return false;
        auto *srcLine = (const uint8_t *) src->lpSurface;
        for (int y = 0; y < src->size.h; ++y) {
            auto *out = (uint32_t *) dstLine;
            const uint8_t *in = srcLine;
            for (int x = 0; x < src->size.w; ++x, in += srcBytes) {
                uint32_t pixel = in[0] | in[1] << 8 | in[2] << 16;
                if (srcBytes == 4) pixel |= (uint32_t) in[3] << 24;
                uint32_t value = 0;
                for (int c = 0; c < 4; ++c) value |= dstCh[c].put(srcCh[c].get(pixel));
                out[x] = value;
            }
            dstLine += dst->pitch;
            srcLine += src->lPitch;
        }
        dst->v_unlockBuf(nullptr);
        return true;
    }

    dk2::CEngineDDSurface *loadSurface(const char *file, dk2::MyCEngineSurfDesc *desc) {
        dk2::MySurface *png = dk2::static_CBridge_loadPng(file);
        if (png == nullptr || png->lpSurface == nullptr) return nullptr;
        // the graphics card only takes the pixels from a surface in the system memory
        dk2::CEngineDDSurface *source = createSurface(png->size.w, png->size.h, desc, 0);
        if (source == nullptr) return nullptr;
        dk2::CEngineDDSurface *video = nullptr;
        if (copyPixels(source, png)) {
            video = createSurface(png->size.w, png->size.h, desc, 1);
            if (video != nullptr && !video->v_paintSurf(source, 0, 0)) {
                video->v_scalar_destructor(1);
                video = nullptr;
            }
        }
        source->v_scalar_destructor(1);
        return video;
    }

}

void patch::large_textures::attach(dk2::RenderStageTex *stageTex, dk2::MyCEngineSurfDesc *desc) {
    if (desc != &dk2::MyCEngineSurfDesc_bgra32_instance) return;  // bump maps
    dk2::MyCESurfHandle *surfh = stageTex->surfh_first;
    if (surfh == nullptr || surfh->nextByHolder != nullptr) return;
    if (surfh->surfWidth8 != Stage_Size || surfh->surfHeight8 != Stage_Size) return;
    if ((surfh->reductionLevel_andFlags & 7) != 0) return;  // the user wants smaller textures

    const char *name = dk2::MyStringHashMap_MyCESurfHandle_instance.entries.buf[surfh->mapIdx].name;
    const char *file = patch::upscaled_textures::findLarge(name);
    if (file == nullptr) return;
    dk2::CEngineDDSurface *large = loadSurface(file, desc);
    if (large == nullptr) {
        patch::log::err("failed to use the large texture %s", file);
        return;
    }
    g_replaced[stageTex] = stageTex->surf;
    stageTex->surf = (dk2::CEngineSurfaceBase *) large;
}

void patch::large_textures::detach(dk2::RenderStageTex *stageTex) {
    auto it = g_replaced.find(stageTex);
    if (it == g_replaced.end()) return;
    stageTex->surf->v_scalar_destructor(1);
    stageTex->surf = it->second;
    g_replaced.erase(it);
}
