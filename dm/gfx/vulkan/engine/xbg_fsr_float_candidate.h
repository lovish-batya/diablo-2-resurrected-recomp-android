#pragma once
#include <cstdint>

// Exact active rectangle only: no padding, viewport offsets or implicit
// scissor clipping. This does not prove that the draw covers the rectangle.
inline bool xbg_fsr_full_rectangle(float x,float y,float width,float height,
                                   int32_t sx,int32_t sy,uint32_t sw,uint32_t sh,
                                   uint32_t image_width,uint32_t image_height) {
    return image_width && image_height && x==0.0f && y==0.0f &&
        width==float(image_width) && height==float(image_height) &&
        sx==0 && sy==0 && sw==image_width && sh==image_height;
}

// Observed testprobe shader binding, not a generic shader-key contract.
inline bool xbg_fsr_float_binding(unsigned binding,unsigned element,unsigned slot) {
    return binding==10 && element==0 && slot==10;
}

// Geometry, viewport, and a declared fragment output do not prove every
// fragment writes that output. Until a complete write/initialization proof is
// available, neither input format is safe for neighborhood filtering.
inline bool xbg_fsr_source_fully_defined(bool geometric_coverage) {
    (void)geometric_coverage;
    return false;
}
