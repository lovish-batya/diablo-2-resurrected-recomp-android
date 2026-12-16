#include "constants.hpp"
#include <cmath>
#include <cstring>
#include <stdlib.h>

// AMD's unchanged, MIT-licensed CPU constant constructors.
#define A_CPU 1
#define A_STATIC static inline
#define A_RESTRICT
#include "ffx_a.h"
#include "ffx_fsr1.h"

namespace fsr1_experimental {
RcasMode rcas_factor(float strength, float& factor) {
    if (!std::isfinite(strength) || strength < 0 || strength > 1)
        return RcasMode::invalid;
    if (strength == 0) {
        factor = 0;
        return RcasMode::bypass;
    }
    uint32_t con[4]{};
    FsrRcasCon(con, -std::log2(strength));
    float result;
    std::memcpy(&result, &con[0], sizeof result);
    if (!std::isfinite(result) || result <= 0 || result > 1)
        return RcasMode::invalid;
    factor = result;
    return RcasMode::dispatch;
}

bool easu_constants(uint32_t src_w, uint32_t src_h, uint32_t out_w,
                    uint32_t out_h, uint32_t constants[16]) {
    // Float constants must exactly represent the dimensions. The device's
    // image and dispatch limits are additional caller responsibilities.
    constexpr uint32_t max_exact = 1u << 24;
    if (!constants || !src_w || !src_h || !out_w || !out_h ||
        src_w > max_exact || src_h > max_exact ||
        out_w > max_exact || out_h > max_exact ||
        out_w < src_w || out_h < src_h ||
        uint64_t(out_w) > uint64_t(src_w) * 2 ||
        uint64_t(out_h) > uint64_t(src_h) * 2)
        return false;
    FsrEasuCon(constants, constants + 4, constants + 8, constants + 12,
               float(src_w), float(src_h), float(src_w), float(src_h),
               float(out_w), float(out_h));
    return true;
}
}
