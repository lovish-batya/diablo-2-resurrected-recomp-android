#include "rcas_strength.hpp"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdlib.h>

// Use AMD's unchanged MIT-licensed CPU constant setup from the pinned source.
#define A_CPU 1
#define A_STATIC static inline
#define A_RESTRICT
#include "../ffx_a.h"
#include "../ffx_fsr1.h"

bool fsr_rcas_constants(float strength, uint32_t constants[4]) {
    if (!std::isfinite(strength) || strength <= 0 || strength > 1 || !constants) return false;
    const float stops=-std::log2(strength);
    FsrRcasCon(constants,stops);
    return true;
}
bool rcas_strength_factor(float strength, float& factor) {
    if (!std::isfinite(strength) || strength < 0 || strength > 1) return false;
    if (strength == 0) { factor=0; return true; }
    uint32_t con[4]{};
    if(!fsr_rcas_constants(strength,con)) return false;
    std::memcpy(&factor,&con[0],sizeof factor);
    return std::isfinite(factor) && factor>0 && factor<=1;
}
bool fsr_easu_constants(uint32_t src_w, uint32_t src_h, uint32_t out_w,
                        uint32_t out_h, uint32_t constants[16]) {
    if (!src_w || !src_h || !out_w || !out_h || !constants ||
        out_w<src_w || out_h<src_h ||
        uint64_t(out_w)>uint64_t(src_w)*2 || uint64_t(out_h)>uint64_t(src_h)*2)
        return false;
    FsrEasuCon(constants,constants+4,constants+8,constants+12,
               float(src_w),float(src_h),float(src_w),float(src_h),
               float(out_w),float(out_h));
    return true;
}
