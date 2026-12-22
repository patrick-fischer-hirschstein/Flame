//
// Preparation of the 3d map and of the main menu for the upscaler
//
// The land of the 3d map consists of 3x3 textures. If they are upscaled one by one, then the edges do
// not fit together. So they are joined before and cut afterwards.
//
// see Upscaler in upscaled_textures.cpp
//
#include "map_textures.h"
#include <algorithm>
#include <cmath>
#include <random>

using patch::map_textures::Image;
using patch::map_textures::Sheet;

namespace {

    constexpr float Pi = 3.14159265358979f;

    struct Plane {
        int width;
        int height;
        std::vector<float> v;

        Plane(int width, int height) : width(width), height(height), v((size_t) width * height) {}
        size_t size() const { return v.size(); }
    };

    // gauss with mirrored edges
    Plane blur(const Plane &in, float sigma) {
        const int radius = std::max(1, (int) std::ceil(sigma * 3.5f));
        std::vector<float> kernel(radius + 1);
        float sum = 0;
        for (int i = 0; i <= radius; ++i) {
            kernel[i] = std::exp(-(float) (i * i) / (2 * sigma * sigma));
            sum += i == 0 ? kernel[i] : 2 * kernel[i];
        }
        for (float &k : kernel) k /= sum;
        auto mirror = [](int i, int n) {
            i %= 2 * n;
            if (i < 0) i += 2 * n;
            return i < n ? i : 2 * n - 1 - i;
        };

        const int w = in.width, h = in.height;
        Plane rows(w, h), out(w, h);
        std::vector<float> line(w + 2 * radius);
        for (int y = 0; y < h; ++y) {
            const float *src = in.v.data() + (size_t) y * w;
            float *dst = rows.v.data() + (size_t) y * w;
            for (int x = 0; x < (int) line.size(); ++x) line[x] = src[mirror(x - radius, w)];
            const float *mid = line.data() + radius;
            for (int x = 0; x < w; ++x) dst[x] = mid[x] * kernel[0];
            for (int i = 1; i <= radius; ++i) {
                const float k = kernel[i];
                for (int x = 0; x < w; ++x) dst[x] += k * (mid[x - i] + mid[x + i]);
            }
        }
        for (int y = 0; y < h; ++y) {
            float *dst = out.v.data() + (size_t) y * w;
            const float *mid = rows.v.data() + (size_t) y * w;
            for (int x = 0; x < w; ++x) dst[x] = mid[x] * kernel[0];
            for (int i = 1; i <= radius; ++i) {
                const float k = kernel[i];
                const float *a = rows.v.data() + (size_t) mirror(y - i, h) * w;
                const float *b = rows.v.data() + (size_t) mirror(y + i, h) * w;
                for (int x = 0; x < w; ++x) dst[x] += k * (a[x] + b[x]);
            }
        }
        return out;
    }

    // inverse fourier transform of n values, n is a power of 2
    void transform(float *re, float *im, int n, const std::vector<float> &cosines, const std::vector<float> &sines) {
        for (int i = 1, j = 0; i < n; ++i) {
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) {
                std::swap(re[i], re[j]);
                std::swap(im[i], im[j]);
            }
        }
        for (int half = 1; half < n; half *= 2) {
            const int step = n / (2 * half);
            for (int start = 0; start < n; start += 2 * half) {
                for (int k = 0; k < half; ++k) {
                    const float c = cosines[k * step], s = sines[k * step];
                    const int a = start + k, b = a + half;
                    const float r = re[b] * c - im[b] * s, i = re[b] * s + im[b] * c;
                    re[b] = re[a] - r;
                    im[b] = im[a] - i;
                    re[a] += r;
                    im[a] += i;
                }
            }
        }
    }

    // noise with structures between low and high pixels. the larger beta, the more the large ones prevail
    Plane fractal(int width, int height, uint32_t seed, float low, float high, float beta) {
        int n = 1;
        while (n < std::max(width, height)) n *= 2;
        std::vector<float> cosines(n / 2), sines(n / 2);
        for (int i = 0; i < n / 2; ++i) {
            cosines[i] = std::cos(2 * Pi * (float) i / (float) n);
            sines[i] = std::sin(2 * Pi * (float) i / (float) n);
        }
        // the distributions of the standard library differ between compilers, the generator does not
        std::mt19937 random(seed);
        auto uniform = [&random] { return ((float) (random() >> 8) + 0.5f) / 16777216.0f; };
        const size_t count = (size_t) n * n;
        std::vector<float> re(count), im(count);
        for (int y = 0; y < n; ++y) {
            const float fy = (float) (y <= n / 2 ? y : y - n) / (float) n;
            for (int x = 0; x < n; ++x) {
                const float fx = (float) (x <= n / 2 ? x : x - n) / (float) n;
                const float f = std::sqrt(fx * fx + fy * fy);
                if (f <= 1 / high || f >= 1 / low) continue;
                const float size = std::sqrt(-2 * std::log(uniform())) * std::pow(f, -beta);
                const float angle = 2 * Pi * uniform();
                re[(size_t) y * n + x] = size * std::cos(angle);
                im[(size_t) y * n + x] = size * std::sin(angle);
            }
        }
        for (int y = 0; y < n; ++y) transform(re.data() + (size_t) y * n, im.data() + (size_t) y * n, n, cosines, sines);
        std::vector<float> columnRe(n), columnIm(n);
        Plane out(width, height);
        for (int x = 0; x < width; ++x) {
            for (int y = 0; y < n; ++y) {
                columnRe[y] = re[(size_t) y * n + x];
                columnIm[y] = im[(size_t) y * n + x];
            }
            transform(columnRe.data(), columnIm.data(), n, cosines, sines);
            for (int y = 0; y < height; ++y) out.v[(size_t) y * width + x] = columnRe[y];
        }
        double sum = 0, squares = 0;
        for (float v : out.v) sum += v;
        const double mean = sum / (double) out.size();
        for (float v : out.v) squares += (v - mean) * (v - mean);
        const float scale = (float) (1 / std::sqrt(std::max(squares / (double) out.size(), 1e-30)));
        for (float &v : out.v) v = (v - (float) mean) * scale;
        return out;
    }

    uint8_t toByte(float v) {
        return (uint8_t) std::clamp(v + 0.5f, 0.0f, 255.0f);
    }

}

const std::vector<Sheet> &patch::map_textures::sheets() {
    static const std::vector<Sheet> all = [] {
        static const char *const rows[] = {"top", "middle", "bottom"};
        static const char *const columns[] = {"left", "middle", "right"};
        std::vector<Sheet> list;
        for (const char *state : {"", "_player", "_rival", "_selected", "_unexplored", "_secret", "_secret_defeated"}) {
            Sheet sheet;
            sheet.name = std::string("sheet_land") + state;
            sheet.columns = 3;
            sheet.rows = 3;
            sheet.hasWater = *state == 0;
            for (const char *row : rows) {
                for (const char *column : columns) {
                    std::string land = std::string("3dmap_") + row + "_" + column;
                    sheet.tiles.push_back(land + state);
                    sheet.fallbacks.push_back(land + "_selected");  // not all lands have a secret level
                }
            }
            list.push_back(sheet);
        }
        Sheet table;
        table.name = "sheet_table";
        table.columns = 3;
        table.rows = 1;
        for (const char *column : columns) {
            table.tiles.push_back(std::string("3dmaptable_") + column);
            table.fallbacks.push_back(table.tiles.back());
        }
        list.push_back(table);
        return list;
    }();
    return all;
}

bool patch::map_textures::isCloseUp(const std::string &flatName) {
    if (flatName.rfind("3dmap", 0) == 0 || flatName.rfind("3dfe", 0) == 0) return true;
    // the castles and gateways of the levels stand on the map
    return flatName.rfind("level", 0) == 0
        && (flatName.find("castle") != std::string::npos || flatName.find("gateway") != std::string::npos);
}

void patch::map_textures::putTile(Image &sheet, const Image &tile, int column, int row) {
    for (int y = 0; y < tile.height; ++y) {
        const uint8_t *src = tile.rgb.data() + (size_t) y * tile.width * 3;
        size_t pos = ((size_t) (row * tile.height + y) * sheet.width + (size_t) column * tile.width) * 3;
        std::copy(src, src + (size_t) tile.width * 3, sheet.rgb.data() + pos);
    }
}

// The engine leaves out half a pixel of the 128 at every edge of a texture. So the tile shows a bit more
// than its part of the sheet, and the picture goes on without a jump in the next tile
Image patch::map_textures::cutTile(const Image &sheet, int columns, int rows, int column, int row, int size) {
    const float partWidth = (float) sheet.width / (float) columns;
    const float partHeight = (float) sheet.height / (float) rows;
    struct Sample {
        int pos[4];
        float weight[4];
    };
    auto samples = [size](int index, float part, int limit) {
        const float border = part / 254;  // half a pixel of 127, the part between the borders
        std::vector<Sample> list(size);
        for (int i = 0; i < size; ++i) {
            const float at = (float) index * part - border + ((float) i + 0.5f) * (part + 2 * border) / (float) size - 0.5f;
            const int base = (int) std::floor(at);
            const float d = at - (float) base, d2 = d * d, d3 = d2 * d;
            const float weights[4] = {-0.5f * d + d2 - 0.5f * d3, 1 - 2.5f * d2 + 1.5f * d3, 0.5f * d + 2 * d2 - 1.5f * d3, -0.5f * d2 + 0.5f * d3};
            for (int k = 0; k < 4; ++k) {
                list[i].pos[k] = std::clamp(base - 1 + k, 0, limit - 1);
                list[i].weight[k] = weights[k];
            }
        }
        return list;
    };
    const std::vector<Sample> across = samples(column, partWidth, sheet.width);
    const std::vector<Sample> down = samples(row, partHeight, sheet.height);
    Image tile(size, size);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float value[3] = {};
            for (int j = 0; j < 4; ++j) {
                const uint8_t *line = sheet.rgb.data() + (size_t) down[y].pos[j] * sheet.width * 3;
                for (int i = 0; i < 4; ++i) {
                    const uint8_t *pixel = line + (size_t) across[x].pos[i] * 3;
                    const float weight = down[y].weight[j] * across[x].weight[i];
                    for (int c = 0; c < 3; ++c) value[c] += weight * (float) pixel[c];
                }
            }
            uint8_t *out = tile.rgb.data() + ((size_t) y * size + x) * 3;
            for (int c = 0; c < 3; ++c) out[c] = toByte(value[c]);
        }
    }
    return tile;
}

// The radii are made for the four times larger sheet
void patch::map_textures::sharpenWater(Image &sheet) {
    const int w = sheet.width, h = sheet.height;
    const size_t count = (size_t) w * h;

    Plane lum(w, h);
    for (size_t i = 0; i < count; ++i) lum.v[i] = (float) (sheet.rgb[i * 3] + sheet.rgb[i * 3 + 1] + sheet.rgb[i * 3 + 2]) / 3;
    const Plane lum3 = blur(lum, 3);

    // blue, but not the dark blue under the land
    Plane mask(w, h);
    {
        Plane channel(w, h);
        std::vector<Plane> soft;
        for (int c = 0; c < 3; ++c) {
            for (size_t i = 0; i < count; ++i) channel.v[i] = sheet.rgb[i * 3 + c];
            soft.push_back(blur(channel, 3));
        }
        for (size_t i = 0; i < count; ++i) {
            const float r = soft[0].v[i], g = soft[1].v[i], b = soft[2].v[i];
            mask.v[i] = b - r > 12 && b > g && b > 62 && lum3.v[i] > 58 ? 1.0f : 0.0f;
        }
        mask = blur(mask, 3);
        for (float &v : mask.v) v = std::clamp(v * 1.6f - 0.5f, 0.0f, 1.0f);
    }

    // lifts the pale parts, leaves the strong relief
    Plane detail(w, h), strength(w, h);
    {
        Plane fine(w, h);
        const Plane lum12 = blur(lum, 12), lum40 = blur(lum, 40);
        for (size_t i = 0; i < count; ++i) fine.v[i] = lum.v[i] - lum12.v[i] + 0.5f * (lum12.v[i] - lum40.v[i]);
        Plane energy(w, h);
        for (size_t i = 0; i < count; ++i) energy.v[i] = mask.v[i] * fine.v[i] * fine.v[i];
        energy = blur(energy, 14);
        const Plane weight = blur(mask, 14);  // only the water counts for the local contrast
        const Plane lum2 = blur(lum, 2.5f), lum7 = blur(lum, 7);
        for (size_t i = 0; i < count; ++i) {
            const float deviation = std::sqrt(std::max(energy.v[i] / (weight.v[i] + 1e-3f), 0.01f));
            const float gain = std::clamp(17.0f / deviation, 1.0f, 3.0f);
            strength.v[i] = std::clamp(15.0f - 0.4f * deviation * gain, 8.0f, 11.0f);
            detail.v[i] = fine.v[i] * (gain - 1) + 1.3f * (lum.v[i] - lum2.v[i]) + 0.5f * (lum2.v[i] - lum7.v[i]);
        }
    }

    // chiselled stone like the rest of the table: a height field that is lit from the upper left
    Plane relief = fractal(w, h, 3, 10, 160, 1.7f);
    {
        const Plane warp = blur(fractal(w, h, 7, 40, 400, 1.6f), 6);
        const Plane grain = fractal(w, h, 4, 3, 40, 1.3f);
        for (size_t i = 0; i < count; ++i) {
            relief.v[i] = -2.2f * std::min(std::fabs(relief.v[i] + 0.3f * warp.v[i]), 0.9f) + 0.8f * grain.v[i];
        }
        relief = blur(relief, 0.8f);
    }
    Plane light(w, h);
    double squares = 0;
    for (int y = 0; y < h; ++y) {
        const size_t next = (size_t) ((y + 1) % h) * w, last = (size_t) ((y + h - 1) % h) * w;
        for (int x = 0; x < w; ++x) {
            const float v = relief.v[next + (x + 1) % w] - relief.v[last + (x + w - 1) % w];
            light.v[(size_t) y * w + x] = v;
            squares += v * v;
        }
    }
    const float scale = (float) (1 / std::sqrt(std::max(squares / (double) count, 1e-30)));
    {
        const Plane rough = fractal(w, h, 5, 80, 500, 1.6f);
        const Plane shade = fractal(w, h, 6, 50, 300, 1.6f);
        for (size_t i = 0; i < count; ++i) {
            detail.v[i] += std::clamp(light.v[i] * scale, -2.6f, 2.6f)
                * std::clamp(0.6f + 0.45f * rough.v[i], 0.15f, 1.4f) * strength.v[i] + 4 * shade.v[i];
        }
    }

    for (size_t i = 0; i < count; ++i) {
        const float add = mask.v[i] * detail.v[i];
        for (int c = 0; c < 3; ++c) sheet.rgb[i * 3 + c] = toByte((float) sheet.rgb[i * 3 + c] + add);
    }
}
