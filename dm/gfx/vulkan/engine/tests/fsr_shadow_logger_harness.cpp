// The test runner inserts the production logger. No Vulkan or game data.
#include "xbg_fsr_shadow.h"
#include "xbg_fsr_diagnostics.h"
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct view_t {
    bool set_levels=true,set_layers=true,set_format=true,set_target=true;
    int base_level=0,nlevels=1,min_layer=0,nlayers=1,format=63,target=1;
};
struct RegisteredTexture { bool has_view=true; view_t view; };
struct Image {
    struct {
        void *mem=(void*)uintptr_t(4096);
        struct { uint64_t size=4096; } L;
        struct { int target=1; } d;
    } source;
    uintptr_t image=7;
    uint64_t last_write=5;
    unsigned fmt=122,levels=1,layers=1,depth=1,samples=1,width=960,height=540;
    unsigned view_format(const view_t *) const { return fmt; }
};
struct Counter { uint64_t value=0; uint64_t load() const { return value; } };
struct { Counter presents,draws; } stats;
std::map<uint64_t,std::shared_ptr<Image>> images;
std::vector<std::string> lines;
void xbg_logf(const char *format,...) __attribute__((format(printf,1,2)));
void xbg_logf(const char *format,...) {
    char buffer[2048];
    va_list args;va_start(args,format);
    int n=vsnprintf(buffer,sizeof(buffer),format,args);va_end(args);
    assert(n>=0 && static_cast<size_t>(n)<sizeof(buffer));
    lines.emplace_back(buffer);
}
namespace fsr_probe {
using Diag=XbgFsrDiagnostics;
Diag diagnostics;
XbgFsrShadow<Image> shadow;
bool shadow_input_seen=false,eligible=true;
struct { uint64_t generation=128; } draw_request;
bool candidate() { return eligible; }
bool diagnostic_allowed(Diag::Reason reason) { return diagnostics.take(stats.presents.load(),reason); }

// INJECT_PRODUCTION_SHADOW_LOGGER
}

int main() {
    using namespace fsr_probe;
    auto image=std::make_shared<Image>();
    auto other=std::make_shared<Image>();
    RegisteredTexture reg{};
    stats.presents.value=8;stats.draws.value=142;
    eligible=false;shadow_binding(*image,reg,4,0,10);
    assert(lines.empty() && !shadow_input_seen);
    eligible=true;shadow_binding(*image,reg,4,0,10);
    assert(lines.size()==1 && lines[0].find("reason=other bits=0x1")!=std::string::npos);
    images.emplace(17,image);
    assert(shadow.record(image,17,8,128,4096,4096,5,141,7));
    shadow_binding(*image,reg,4,0,10);
    assert(lines.size()==2);
    const auto &line=lines.back();
    assert(line.find("reason=match bits=0")!=std::string::npos);
    assert(line.find("present=8 draw=143 generation=128")!=std::string::npos);
    assert(line.find("producer_present=8 producer_draw=141 producer_generation=128")!=std::string::npos);
    assert(line.find("binding=4 element=0 slot=10 format=122 effective_format=122 target=1 extent=960x540")!=std::string::npos);
    assert(line.find("view_flags=1/1/1/1 view_levels=0/1 view_layers=0/1 view_format=63 view_target=1")!=std::string::npos);
    assert(line.find("0x1000")==std::string::npos);
    shadow_binding(*image,reg,4,0,10);
    assert(lines.size()==2); // duplicate cooldown
    stats.presents.value=308;
    assert(shadow.record(image,17,308,128,4096,4096,5,141,7));
    shadow_binding(*other,reg,5,0,11);
    assert(lines.size()==3 && lines.back().find("reason=other bits=0x10")!=std::string::npos);
}
