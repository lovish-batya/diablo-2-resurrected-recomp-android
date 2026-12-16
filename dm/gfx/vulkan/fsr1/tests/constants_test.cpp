#include "../constants.hpp"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <limits>

using fsr1_experimental::RcasMode;
using fsr1_experimental::easu_constants;
using fsr1_experimental::rcas_factor;

int main() {
    float factor = -1;
    if (rcas_factor(0, factor) != RcasMode::bypass || factor != 0) return 1;
    for (float strength : {.125f, .25f, .35f, .5f, .75f, 1.0f}) {
        if (rcas_factor(strength, factor) != RcasMode::dispatch ||
            std::abs(factor - strength) > 2e-7f) return 2;
    }
    for (float strength : {-.1f, 1.1f, std::numeric_limits<float>::infinity(),
                           std::numeric_limits<float>::quiet_NaN()}) {
        factor = 42;
        if (rcas_factor(strength, factor) != RcasMode::invalid || factor != 42) return 3;
    }
    uint32_t c[16]{};
    if (!easu_constants(800, 450, 1600, 900, c)) return 4;
    float sx, sy, ox, oy;
    std::memcpy(&sx, &c[0], sizeof sx);
    std::memcpy(&sy, &c[1], sizeof sy);
    std::memcpy(&ox, &c[2], sizeof ox);
    std::memcpy(&oy, &c[3], sizeof oy);
    if (sx != .5f || sy != .5f || ox != -.25f || oy != -.25f) return 5;
    if (!easu_constants(801, 451, 1601, 901, c) ||
        !easu_constants(1600, 900, 1600, 900, c)) return 6;
    if (easu_constants(0, 450, 1600, 900, c) ||
        easu_constants(800, 450, 1601, 900, c) ||
        easu_constants(800, 450, 799, 900, c) ||
        easu_constants(1, 1, 1, 1, nullptr) ||
        easu_constants(0xffffffffu, 1, 0xffffffffu, 1, c)) return 7;
    std::cout << "PASS CPU FSR1 constant generation and bypass decisions\n";
}
