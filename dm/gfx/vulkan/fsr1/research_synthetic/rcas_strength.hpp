#pragma once
#include <cstdint>

// Returns false for invalid slider input. Zero denotes a host bypass.
bool rcas_strength_factor(float strength, float& factor);
bool fsr_rcas_constants(float strength, uint32_t constants[4]);
bool fsr_easu_constants(uint32_t src_w, uint32_t src_h, uint32_t out_w,
                         uint32_t out_h, uint32_t constants[16]);
