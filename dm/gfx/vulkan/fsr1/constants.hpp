#pragma once
#include <cstdint>

namespace fsr1_experimental {
// A bypass is a host decision: do not bind or dispatch RCAS in that case.
enum class RcasMode { invalid, bypass, dispatch };
RcasMode rcas_factor(float strength, float& factor);
// 16 words are laid out as four consecutive uvec4 push constants.
// Only tightly packed source images and output scaling in [1x, 2x] are supported.
bool easu_constants(uint32_t src_w, uint32_t src_h, uint32_t out_w,
                    uint32_t out_h, uint32_t constants[16]);
}
