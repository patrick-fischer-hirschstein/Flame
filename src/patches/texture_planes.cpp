#include "texture_planes.h"
#include <cmath>
#include <random>

using patch::texture_planes::Plane;

namespace {

    constexpr float Pi = 3.14159265358979f;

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

}

Plane patch::texture_planes::blur(const Plane &in, float sigma, bool isPeriodic) {
    const int radius = std::max(1, (int) std::ceil(sigma * 3.5f));
    std::vector<float> kernel(radius + 1);
    float sum = 0;
    for (int i = 0; i <= radius; ++i) {
        kernel[i] = std::exp(-(float) (i * i) / (2 * sigma * sigma));
        sum += i == 0 ? kernel[i] : 2 * kernel[i];
    }
    for (float &k : kernel) k /= sum;
    auto mirror = [isPeriodic](int i, int n) {
        if (isPeriodic) return (i % n + n) % n;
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

Plane patch::texture_planes::fractal(int width, int height, uint32_t seed, float low, float high, float beta) {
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
