// Synthetic CPU adaptation: the test inserts AMD's actual RCAS function.
// This models its arithmetic, not GPU precision, sampling, or execution.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>

using AF1=float;
using AF2=float __attribute__((ext_vector_type(2)));
using AF3=float __attribute__((ext_vector_type(3)));
using AF4=float __attribute__((ext_vector_type(4)));
using ASU2=int32_t __attribute__((ext_vector_type(2)));
using AU2=uint32_t __attribute__((ext_vector_type(2)));
using AU4=uint32_t __attribute__((ext_vector_type(4)));
#define AF1_(x) float(x)
#define AF2(...) AF2{__VA_ARGS__}
#define FSR_RCAS_PASSTHROUGH_ALPHA 1
#define FSR_RCAS_LIMIT (0.25f-(1.0f/16.0f))
using std::abs;using std::min;using std::max;
static ASU2 asu2(AU2 v) { return __builtin_convertvector(v,ASU2); }
static ASU2 asu2(int x,int y) { return ASU2{x,y}; }
#define ASU2(...) asu2(__VA_ARGS__)
static uint32_t bits(float v) { uint32_t u;std::memcpy(&u,&v,sizeof u);return u; }
static float value(uint32_t u) { float v;std::memcpy(&v,&u,sizeof v);return v; }
static float AF1_AU1(uint32_t u) { return value(u); }
static float ARcpF1(float a) { return 1.0f/a; }
static float APrxMedRcpF1(float a) {
    float b=value(uint32_t(0x7ef19fff)-bits(a));return b*(-b*a+2.0f);
}
static float AMin3F1(float a,float b,float c) { return min(a,min(b,c)); }
static float AMax3F1(float a,float b,float c) { return max(a,max(b,c)); }
static float ASatF1(float x) { return min(max(x,0.0f),1.0f); }
static AF4 pixels[9];
static AF4 FsrRcasLoadF(ASU2 p) {
    return pixels[min(max(p.y,0),2)*3+min(max(p.x,0),2)];
}
static void FsrRcasInputF(float &,float &,float &) {}

// INJECT_AMD_RCAS

static AF4 run(unsigned x,unsigned y,float strength) {
    float r=0,g=0,b=0,a=0;AU4 con{bits(strength),0,0,0};
    FsrRcasF(r,g,b,a,AU2{x,y},con);
    return AF4{r,g,b,a};
}
int main() {
    for(auto &p:pixels)p=AF4{0.25f,0.4f,0.7f,1.0f};
    for(unsigned y=0;y<3;++y)for(unsigned x=0;x<3;++x) {
        AF4 p=run(x,y,0.5f);
        assert(std::fabs(p.r-0.25f)<0.002f && std::fabs(p.g-0.4f)<0.002f);
        assert(std::fabs(p.b-0.7f)<0.002f && p.a==1.0f);
    }
    for(auto &p:pixels)p=AF4{0.4f,0.4f,0.4f,1.0f};
    pixels[4]=AF4{0.6f,0.6f,0.6f,1.0f};
    AF4 center=run(1,1,1.0f);
    assert(std::isfinite(center.r) && center.r>0.6f && center.r<1.0f);
    assert(center.r==center.g && center.g==center.b && center.a==1.0f);
    // Half storage preserves these computed outputs to FP16 precision, rather
    // than imposing an eight-bit UNORM quantization step.
    float half_value=float((_Float16)center.r);
    assert(std::fabs(half_value-center.r)<0.001f);
}
