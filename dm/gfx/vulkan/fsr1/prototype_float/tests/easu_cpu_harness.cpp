// Synthetic CPU adaptation: the test inserts AMD's actual FP32 EASU code.
// The gather implementation models clamp-to-edge, not hardware GPU behavior.
#include "constants.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>

using AF1=float;
using AF2=float __attribute__((ext_vector_type(2)));
using AF3=float __attribute__((ext_vector_type(3)));
using AF4=float __attribute__((ext_vector_type(4)));
using AU2=uint32_t __attribute__((ext_vector_type(2)));
using AU4=uint32_t __attribute__((ext_vector_type(4)));
using ASU2=int32_t __attribute__((ext_vector_type(2)));
using AP1=bool;
#define AF1_(x) float(x)
#define AF2_(x) ((AF2)float(x))
#define AF3_(x) ((AF3)float(x))
#define AF4_(x) ((AF4)float(x))
static AF2 vec2(float a,float b) { return AF2{a,b}; }
static AF2 vec2(AU2 v) { return __builtin_convertvector(v,AF2); }
static AF3 vec3(float a,float b,float c) { return AF3{a,b,c}; }
#define AF2(...) vec2(__VA_ARGS__)
#define AF3(...) vec3(__VA_ARGS__)
#define FSR_RCAS_PASSTHROUGH_ALPHA 1
#define FSR_RCAS_LIMIT (0.25f-(1.0f/16.0f))
static ASU2 asu2(AU2 v) { return __builtin_convertvector(v,ASU2); }
static ASU2 asu2(int x,int y) { return ASU2{x,y}; }
#define ASU2(...) asu2(__VA_ARGS__)
using std::abs;using std::min;using std::max;
static AF3 min(AF3 a,AF3 b) { return __builtin_elementwise_min(a,b); }
static AF3 max(AF3 a,AF3 b) { return __builtin_elementwise_max(a,b); }
static AF2 floor(AF2 v) { return AF2{std::floor(v.x),std::floor(v.y)}; }
static uint32_t bits(float v) { uint32_t u;std::memcpy(&u,&v,sizeof u);return u; }
static float value(uint32_t u) { float v;std::memcpy(&v,&u,sizeof v);return v; }
static AF2 AF2_AU2(AU2 v) { return AF2{value(v.x),value(v.y)}; }
static float ARcpF1(float a) { return 1.0f/a; }
static float APrxLoRcpF1(float a) { return value(uint32_t(0x7ef07ebb)-bits(a)); }
static float APrxLoRsqF1(float a) { return value(uint32_t(0x5f347d74)-(bits(a)>>1)); }
static float APrxMedRcpF1(float a) {
    float b=value(uint32_t(0x7ef19fff)-bits(a));return b*(-b*a+2.0f);
}
static float ASatF1(float x) { return min(max(x,0.0f),1.0f); }
static float AF1_AU1(uint32_t v) { return value(v); }
static float AMin3F1(float a,float b,float c) { return min(a,min(b,c)); }
static float AMax3F1(float a,float b,float c) { return max(a,max(b,c)); }
static AF3 AMin3F3(AF3 a,AF3 b,AF3 c) { return min(a,min(b,c)); }
static AF3 AMax3F3(AF3 a,AF3 b,AF3 c) { return max(a,max(b,c)); }
static AF3 pixels[9];static int width=3,height=3;
static AF3 load(int x,int y) {
    x=min(max(x,0),width-1);y=min(max(y,0),height-1);
    return pixels[y*width+x];
}
static AF4 gather(AF2 p,int channel) {
    int x=int(std::floor(p.x*width-0.5f)),y=int(std::floor(p.y*height-0.5f));
    return AF4{load(x,y+1)[channel],load(x+1,y+1)[channel],
               load(x+1,y)[channel],load(x,y)[channel]};
}
static AF4 FsrEasuRF(AF2 p) { return gather(p,0); }
static AF4 FsrEasuGF(AF2 p) { return gather(p,1); }
static AF4 FsrEasuBF(AF2 p) { return gather(p,2); }

// INJECT_AMD_EASU

static AF4 intermediate[25];
static AF4 FsrRcasLoadF(ASU2 p) {
    return intermediate[min(max(p.y,0),4)*5+min(max(p.x,0),4)];
}
static void FsrRcasInputF(float &,float &,float &) {}

// INJECT_AMD_RCAS

static AF3 run(unsigned x,unsigned y,unsigned dst_w,unsigned dst_h) {
    uint32_t c[16]{};
    assert(fsr1_experimental::easu_constants(width,height,dst_w,dst_h,c));
    AU4 c0{c[0],c[1],c[2],c[3]},c1{c[4],c[5],c[6],c[7]};
    AU4 c2{c[8],c[9],c[10],c[11]},c3{c[12],c[13],c[14],c[15]};
    AF3 out{};FsrEasuF(out,AU2{x,y},c0,c1,c2,c3);return out;
}
int main() {
    for(auto &p:pixels)p=AF3{0.25f,0.4f,0.7f};
    for(unsigned y=0;y<5;++y)for(unsigned x=0;x<5;++x) {
        AF3 p=run(x,y,5,5);
        assert(std::fabs(p.r-0.25f)<0.0001f && std::fabs(p.g-0.4f)<0.0001f);
        assert(std::fabs(p.b-0.7f)<0.0001f);
    }
    for(int y=0;y<height;++y)for(int x=0;x<width;++x)
        pixels[y*width+x]=AF3{0.1f+0.1f*x+0.05f*y,0.2f+0.07f*y,0.6f-0.08f*x};
    for(unsigned y=0;y<5;++y)for(unsigned x=0;x<5;++x) {
        AF3 p=run(x,y,5,5);
        const int fx=int(std::floor((float(x)+0.5f)*3.0f/5.0f-0.5f));
        const int fy=int(std::floor((float(y)+0.5f)*3.0f/5.0f-0.5f));
        AF3 lo=min(min(load(fx,fy),load(fx+1,fy)),min(load(fx,fy+1),load(fx+1,fy+1)));
        AF3 hi=max(max(load(fx,fy),load(fx+1,fy)),max(load(fx,fy+1),load(fx+1,fy+1)));
        for(unsigned c=0;c<3;++c)
            assert(std::isfinite(p[c]) && p[c]>=lo[c]-0.00001f && p[c]<=hi[c]+0.00001f);
        intermediate[y*5+x]=AF4{float((_Float16)p.r),float((_Float16)p.g),
                                  float((_Float16)p.b),1.0f};
    }
    float factor=0;assert(fsr1_experimental::rcas_factor(0.0f,factor)==fsr1_experimental::RcasMode::bypass);
    assert(fsr1_experimental::rcas_factor(0.5f,factor)==fsr1_experimental::RcasMode::dispatch);
    AU4 con{bits(factor),0,0,0};
    for(unsigned y=0;y<5;++y)for(unsigned x=0;x<5;++x) {
        float r=0,g=0,b=0,a=0;FsrRcasF(r,g,b,a,AU2{x,y},con);
        assert(std::isfinite(r) && std::isfinite(g) && std::isfinite(b) && a==1.0f);
        assert(r>=0 && r<=1 && g>=0 && g<=1 && b>=0 && b<=1);
        assert(std::isfinite(float((_Float16)r)));
    }
    width=height=1;pixels[0]=AF3{0.2f,0.5f,0.9f};
    for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x) {
        AF3 p=run(x,y,2,2);
        assert(std::fabs(p.r-0.2f)<0.0001f && std::fabs(p.b-0.9f)<0.0001f);
    }
}
