//
// Calculations with one value per pixel, for the detail that is added to the upscaled textures
//

#ifndef FLAME_TEXTURE_PLANES_H
#define FLAME_TEXTURE_PLANES_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace patch::texture_planes {

    struct Plane {
        int width;
        int height;
        std::vector<float> v;

        Plane(int width, int height) : width(width), height(height), v((size_t) width * height) {}
        size_t size() const { return v.size(); }
    };

    // gauss. behind the edge the picture is mirrored, or it starts again from the other side
    Plane blur(const Plane &in, float sigma, bool isPeriodic = false);

    // Noise with structures between low and high pixels. The larger beta, the more the large ones prevail.
    // It is periodic if width and height are the same power of 2
    Plane fractal(int width, int height, uint32_t seed, float low, float high, float beta);

    inline uint8_t toByte(float v) {
        return (uint8_t) std::clamp(v + 0.5f, 0.0f, 255.0f);
    }

}

#endif //FLAME_TEXTURE_PLANES_H
