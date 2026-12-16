// Artificial three-pixel example demonstrating quantized-alpha bound changes.
#include "sharpen.hpp"
#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

static float quantize(float x) { return std::round(x*255.0f)/255.0f; }

int main() {
    const std::vector<prototype::Pixel> original{
        {0,0,0,1}, {.5f,.5f,.5f,1}, {1,1,1,.001f}
    };
    auto quantized=original;
    for(auto& p:quantized) {
        p.r=quantize(p.r); p.g=quantize(p.g); p.b=quantize(p.b); p.a=quantize(p.a);
    }
    const auto full=prototype::sharpen(original,3,1,.35f);
    const auto unorm=prototype::sharpen(quantized,3,1,.35f);
    const float full_center=full[1].r, quant_center=quantize(unorm[1].r);
    if (!(original[2].a>0 && quantized[2].a==0 &&
          full_center>quant_center && full_center-quant_center>.04f)) return 1;
    std::cout << std::setprecision(9) << "PASS synthetic alpha-bound example: full_center="
              << full_center << " unorm_center=" << quant_center
              << " difference=" << full_center-quant_center << "\n";
}
