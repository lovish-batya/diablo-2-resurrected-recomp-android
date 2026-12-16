#include "rcas_strength.hpp"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>

int main() {
    for (float s : {0.0f,.125f,.25f,.35f,.5f,1.0f}) {
        float factor=-1;
        if (!rcas_strength_factor(s,factor) || std::abs(factor-s)>2e-7f) return 1;
    }
    float f=0;
    if (rcas_strength_factor(-.1f,f) || rcas_strength_factor(1.1f,f) ||
        rcas_strength_factor(std::numeric_limits<float>::quiet_NaN(),f)) return 2;
    uint32_t c[16]{};
    if (!fsr_easu_constants(800,450,1600,900,c)) return 3;
    float scale=0,offset=0;
    std::memcpy(&scale,&c[0],sizeof scale);
    std::memcpy(&offset,&c[2],sizeof offset);
    if (scale!=.5f || offset!=-.25f ||
        fsr_easu_constants(0,450,1600,900,c) ||
        fsr_easu_constants(800,450,1601,900,c) ||
        fsr_easu_constants(800,450,799,900,c)) return 4;
    uint32_t rcas[4]{};
    if (!fsr_rcas_constants(1.0f,rcas) || rcas[1]!=0x3c003c00u ||
        !fsr_rcas_constants(.5f,rcas) || rcas[1]!=0x38003800u ||
        fsr_rcas_constants(0,rcas)) return 5;
    std::cout << "PASS official RCAS strength and EASU dimension setup checks\n";
}
