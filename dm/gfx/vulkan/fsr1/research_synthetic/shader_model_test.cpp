#include "sharpen.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>

using prototype::Pixel;

// CPU model of the GLSL, not shader execution or a GLSL compiler.
static std::vector<Pixel> shader_model(const std::vector<Pixel>& src,
                                       int w, int h, float strength) {
    std::vector<Pixel> dst = src;
    const int dx[4] = {-1,1,0,0}, dy[4] = {0,0,-1,1};
    for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
        const Pixel c=src[std::size_t(y*w+x)];
        if (strength==0 || c.a==0) continue;
        const float cc[3]={c.r,c.g,c.b};
        float delta[3]={},lo[3]={c.r,c.g,c.b},hi[3]={c.r,c.g,c.b};
        for(int i=0;i<4;++i) {
            const int nx=std::clamp(x+dx[i],0,w-1);
            const int ny=std::clamp(y+dy[i],0,h-1);
            const Pixel n=src[std::size_t(ny*w+nx)];
            if(n.a<=0) continue;
            const float nc[3]={n.r,n.g,n.b}, weight=std::min(c.a,n.a);
            for(int k=0;k<3;++k) {
                delta[k]+=weight*(cc[k]-nc[k]);
                lo[k]=std::min(lo[k],nc[k]);
                hi[k]=std::max(hi[k],nc[k]);
            }
        }
        Pixel& out=dst[std::size_t(y*w+x)];
        out.r=std::clamp(cc[0]+strength*.25f*delta[0],lo[0],hi[0]);
        out.g=std::clamp(cc[1]+strength*.25f*delta[1],lo[1],hi[1]);
        out.b=std::clamp(cc[2]+strength*.25f*delta[2],lo[2],hi[2]);
    }
    return dst;
}

int main() {
    std::mt19937 gen(81623);
    std::uniform_real_distribution<float> d(0,1);
    std::size_t pixels=0;
    float max_error=0;
    for(int h=1;h<=8;++h) for(int w=1;w<=8;++w)
        for(int trial=0;trial<20;++trial) {
            std::vector<Pixel> src(std::size_t(w*h));
            for(auto& p:src) p={d(gen),d(gen),d(gen),gen()%7==0?0.0f:d(gen)};
            const float strength=trial%4==0?0.0f:trial%4==1?1.0f:d(gen);
            const auto ref=prototype::sharpen(src,w,h,strength);
            const auto actual=shader_model(src,w,h,strength);
            for(std::size_t i=0;i<src.size();++i) {
                const float a[3]={ref[i].r,ref[i].g,ref[i].b};
                const float b[3]={actual[i].r,actual[i].g,actual[i].b};
                for(int k=0;k<3;++k) max_error=std::max(max_error,std::abs(a[k]-b[k]));
                if(std::memcmp(&ref[i].a,&actual[i].a,sizeof(float))!=0) {
                    std::cerr << "FAIL: alpha mismatch\n"; return 1;
                }
                ++pixels;
            }
        }
    if(max_error>1e-6f) { std::cerr << "FAIL: model mismatch " << max_error << "\n"; return 1; }
    std::cout << "CPU shader model: " << pixels
              << " synthetic pixels, maximum RGB difference " << max_error << "\n";
    return 0;
}
