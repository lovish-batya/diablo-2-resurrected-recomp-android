#include "sharpen.hpp"

#include <array>
#include <iomanip>
#include <iostream>
#include <vector>

int main() {
    std::cout << std::setprecision(9);
    const std::array<std::array<int,2>,5> sizes = {{{1,1},{1,5},{5,1},{7,5},{13,11}}};
    for (const auto& size : sizes) {
        const int w=size[0], h=size[1];
        std::vector<prototype::Pixel> src(std::size_t(w*h));
        for (int p=0; p<w*h; ++p) {
            float v[4];
            for (int c=0; c<4; ++c) v[c]=float(((4*p+c)*13+7)%17)/16.0f;
            if (p%7==0) v[3]=0;
            src[std::size_t(p)]={v[0],v[1],v[2],v[3]};
        }
        for (float strength : {0.0f,0.35f,1.0f}) {
            const auto out=prototype::sharpen(src,std::size_t(w),std::size_t(h),strength);
            for (const auto& p : out)
                std::cout << "PIXEL " << p.r << ' ' << p.g << ' ' << p.b << ' ' << p.a << '\n';
        }
    }
}
