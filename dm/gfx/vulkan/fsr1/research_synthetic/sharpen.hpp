#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

namespace prototype {

// Straight-alpha, finite, normalized RGBA. No transfer-function conversion.
struct Pixel {
    float r, g, b, a;
};

inline bool normalized(float v) {
    return std::isfinite(v) && v >= 0.0f && v <= 1.0f;
}

// The caller supplies scene pixels ONLY, before any UI is composited.
// This function does not identify a scene, inspect a UI mask, or perform I/O.
inline std::vector<Pixel> sharpen(const std::vector<Pixel>& scene,
                                  std::size_t width, std::size_t height,
                                  float strength) {
    if (!width || !height || width > std::numeric_limits<std::size_t>::max() / height ||
        scene.size() != width * height || !normalized(strength))
        throw std::invalid_argument("invalid image dimensions or strength");

    // Exact copy, without examining or modifying any pixel.
    if (strength == 0.0f) return scene;

    for (const Pixel& p : scene)
        if (!normalized(p.r) || !normalized(p.g) || !normalized(p.b) || !normalized(p.a))
            throw std::invalid_argument("expected finite normalized straight-alpha RGBA");

    std::vector<Pixel> result = scene;
    for (std::size_t y = 0; y < height; ++y) {
        for (std::size_t x = 0; x < width; ++x) {
            const std::size_t i = y * width + x;
            const Pixel& center = scene[i];
            // Hidden RGB is preserved, and transparent pixels do not contribute.
            if (center.a == 0.0f) continue;

            const Pixel* n[4] = {
                &scene[y * width + (x ? x - 1 : x)],
                &scene[y * width + (x + 1 < width ? x + 1 : x)],
                &scene[(y ? y - 1 : y) * width + x],
                &scene[(y + 1 < height ? y + 1 : y) * width + x]
            };
            const float c[3] = {center.r, center.g, center.b};
            float out[3];
            for (int k = 0; k < 3; ++k) {
                float delta = 0.0f, lo = c[k], hi = c[k];
                for (const Pixel* p : n) {
                    if (p->a == 0.0f) continue;
                    const float v = k == 0 ? p->r : k == 1 ? p->g : p->b;
                    const float weight = std::min(center.a, p->a);
                    delta += weight * (c[k] - v);
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                }
                // Clamp to visible local extrema: no new ringing or range overshoot.
                out[k] = std::clamp(c[k] + strength * 0.25f * delta, lo, hi);
            }
            result[i].r = out[0];
            result[i].g = out[1];
            result[i].b = out[2];
            // result[i].a remains bit-for-bit unchanged.
        }
    }
    return result;
}

} // namespace prototype
