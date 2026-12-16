// Compiled by test_fsr_diagnostics.py after inserting the production function.
// Vulkan and renderer ownership are stubbed; no GPU work is performed.
#include "xbg_fsr_candidate.h"
#include "xbg_fsr_diagnostics.h"
#include "xbg_fsr_float_candidate.h"
#include <cassert>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using VkImageView=uintptr_t;
using VkCommandBuffer=uintptr_t;
constexpr unsigned VK_FORMAT_R8G8B8A8_UNORM=37, VK_FORMAT_B10G11R11_UFLOAT_PACK32=122,
                   VK_SAMPLE_COUNT_1_BIT=1;
struct TexDesc { int samples=1,target=1; uint32_t width=100,height=100; };
struct Tex { void *mem=(void*)uintptr_t(0x8000); struct { uint64_t size=4096; } L; TexDesc d; };
using tex_t=Tex;
struct Image {
    Tex source; uint64_t last_write=4;
    uintptr_t image=11;
    unsigned fmt=VK_FORMAT_R8G8B8A8_UNORM,levels=1,layers=1,depth=1,samples=1;
    uint32_t width=100,height=100;
};
struct RegisteredTexture { bool has_view=false; };
struct {
    struct { int n=1; Tex *color[8]{}; bool has_cview[8]{}; Tex *depth=nullptr; bool has_dview=false; } rt;
    struct { float x=0,y=0,width=100,height=100; } viewport;
    struct { struct { int32_t x=0,y=0; } offset; struct { uint32_t width=100,height=100; } extent; } scissor;
} state;
struct { struct { uint64_t value=8; uint64_t load() const { return value; } } presents; } stats;
std::vector<int> pending_writebacks,pending_reports;
struct Slot {} slots[3];
unsigned current_slot=0;
uint64_t slot_serial=1;
Slot &recording_slot() { return slots[current_slot]; }
Image *indexed_image=nullptr;
Image *find_image(uint64_t) { return indexed_image; }
bool xbg_wb_overlaps(uint64_t a,uint64_t n,uint64_t b,uint64_t m) {
    return a<b+m && b<a+n;
}
void end_open_pass() {}
void full_barrier(VkCommandBuffer) {}
struct XbgFsrControl { static float strength(int) { return .5f; } };
namespace xbg_fsr_probe {
using Context=std::shared_ptr<int>;
using Output=std::shared_ptr<int>;
enum class Format { Rgba8, PackedFloat };
bool create_ok=true,record_ok=true;
unsigned records=0;
Format created_format=Format::Rgba8;
Context create(int,int,Format format,const char **why) {
    if(!create_ok){*why="FSR pipeline creation failed";return {};}
    created_format=format;
    return std::make_shared<int>(1);
}
Output record(const Context &,VkCommandBuffer,VkImageView,uint32_t,uint32_t,uint32_t,uint32_t,float,const char **why) {
    ++records;if(!record_ok){*why="FSR image allocation failed";return {};}
    return std::make_shared<int>(1);
}
VkImageView view(const Output &) { return 9; }
}
void retire_object(const xbg_fsr_probe::Output &) {}
struct { int physical=1,device=1; } cfg;
namespace pipeguard {
bool skip=false;
std::string compute_key(const char *) { return {}; }
bool skipped(const std::string &) { return skip; }
void begin(const std::string &) {}
void end(const std::string &,bool) {}
void record(const std::string &,const char *) {}
}
namespace fsr_probe {
using Diag=XbgFsrDiagnostics;
XbgFsrCandidate producer;
std::weak_ptr<Image> producer_image;
uintptr_t producer_handle=0;
bool eligible=true,draw_used=false,draw_preflight_ready=true,input_seen=false,pool_ok=true,failed=false;
uint64_t slot_seen[2]{};
unsigned slot_runs[2]{};
struct { uint64_t generation=9; int level=1; } draw_request;
xbg_fsr_probe::Context context[2];
Diag::Reason emitted=Diag::Count;
uint32_t detail=0;
bool candidate() { return eligible; }
bool cpu_inaccessible(uint64_t,uint64_t) { return pool_ok; }
void input_diagnostic(Diag::Reason reason,const char *,const Image &,const RegisteredTexture &,
                      unsigned,unsigned,unsigned,uint32_t bits=1) { emitted=reason;detail=bits; }
}

// INJECT_PRODUCTION_FUNCTION

int main() {
    using D=fsr_probe::Diag;
    Tex output;
    auto im=std::make_shared<Image>();
    auto reset=[&] {
        *im=Image{}; im->source.mem=(void*)uintptr_t(0x1000);
        output=Tex{}; state.rt.n=1; state.rt.color[0]=&output; state.rt.color[1]=nullptr;
        state.rt.has_cview[0]=state.rt.has_cview[1]=false;state.rt.depth=nullptr;state.rt.has_dview=false;
        state.viewport={0,0,100,100};state.scissor={{0,0},{100,100}};
        stats.presents.value=8; fsr_probe::draw_request.generation=9;
        pending_writebacks.clear();pending_reports.clear();
        fsr_probe::producer.record(17,8,9,0x1000,4096,4);
        fsr_probe::producer_image=im;fsr_probe::producer_handle=im->image;indexed_image=im.get();
        fsr_probe::eligible=true;fsr_probe::draw_used=false;fsr_probe::draw_preflight_ready=true;
        fsr_probe::input_seen=false;fsr_probe::pool_ok=true;fsr_probe::failed=false;
        fsr_probe::emitted=D::Count;fsr_probe::detail=0;fsr_probe::context[0].reset();fsr_probe::context[1].reset();
        fsr_probe::slot_seen[0]=fsr_probe::slot_seen[1]=0;
        fsr_probe::slot_runs[0]=fsr_probe::slot_runs[1]=0;
        current_slot=0;pipeguard::skip=false;xbg_fsr_probe::create_ok=true;
        xbg_fsr_probe::record_ok=true;xbg_fsr_probe::records=0;
    };
    auto check=[&](D::Reason expected,auto change) {
        reset(); RegisteredTexture reg{}; change(reg);
        assert(fsr_probe_input(*im,reg,7,1,3,0,10)==7);
        assert(fsr_probe::emitted==expected);
        assert(xbg_fsr_probe::records==unsigned(expected==D::ConsumerRecord));
    };
    check(D::ConsumerPendingWriteback,[&](auto &){pending_writebacks.push_back(1);});
    check(D::ConsumerPendingReport,[&](auto &){pending_reports.push_back(1);});
    check(D::ConsumerProducerExpired,[&](auto &){fsr_probe::producer_image.reset();});
    check(D::ConsumerProducerIdentity,[&](auto &){static auto other=std::make_shared<Image>();fsr_probe::producer_image=other;});
    check(D::ConsumerImageIndex,[&](auto &){indexed_image=nullptr;});
    check(D::ConsumerProducerChanged,[&](auto &){stats.presents.value=9;});
    assert(fsr_probe::detail==2);
    check(D::ConsumerProducerChanged,[&](auto &){fsr_probe::draw_request.generation=10;});
    assert(fsr_probe::detail==4);
    check(D::ConsumerProducerChanged,[&](auto &){im->source.mem=(void*)uintptr_t(0x2000);});
    assert(fsr_probe::detail==16);
    check(D::ConsumerProducerChanged,[&](auto &){im->last_write=5;});
    assert(fsr_probe::detail==32);
    check(D::ConsumerProducerChanged,[&](auto &){im->image=12;});
    assert(fsr_probe::detail==64);
    check(D::ConsumerPool,[&](auto &){fsr_probe::pool_ok=false;});
    check(D::ConsumerView,[&](auto &r){r.has_view=true;});
    check(D::ConsumerBinding,[&](auto &){im->fmt=VK_FORMAT_B10G11R11_UFLOAT_PACK32;});
    check(D::ConsumerView,[&](auto &r){r.has_view=true;im->fmt=VK_FORMAT_B10G11R11_UFLOAT_PACK32;});
    check(D::ConsumerFormat,[&](auto &){im->fmt=42;});
    check(D::ConsumerLevels,[&](auto &){im->levels=2;});
    check(D::ConsumerLayers,[&](auto &){im->layers=2;});
    check(D::ConsumerDepth,[&](auto &){im->depth=2;});
    check(D::ConsumerSamples,[&](auto &){im->samples=2;});
    check(D::ConsumerTargetType,[&](auto &){im->source.d.target=2;});
    check(D::ConsumerOutputMissing,[&](auto &){state.rt.n=0;});
    check(D::ConsumerOutputView,[&](auto &){state.rt.has_cview[0]=true;});
    check(D::ConsumerOutputRange,[&](auto &){output.mem=nullptr;});
    check(D::ConsumerOutputOverlap,[&](auto &){output.mem=(void*)uintptr_t(0x1000);});
    check(D::ConsumerOutputOverlap,[&](auto &){static Tex second;second=Tex{};second.mem=(void*)uintptr_t(0x1000);state.rt.n=2;state.rt.color[1]=&second;});
    check(D::ConsumerOutputOverlap,[&](auto &){static Tex depth;depth=Tex{};depth.mem=(void*)uintptr_t(0x1000);state.rt.depth=&depth;});
    check(D::ConsumerOutputShape,[&](auto &){output.d.samples=2;});
    check(D::ConsumerOutputExtent,[&](auto &){output.d.width=201;});
    check(D::ConsumerSlot,[&](auto &){current_slot=2;});
    check(D::ConsumerSlotBudget,[&](auto &){fsr_probe::slot_seen[0]=slot_serial;fsr_probe::slot_runs[0]=2;});
    check(D::ConsumerPipelineGuard,[&](auto &){pipeguard::skip=true;});
    check(D::ConsumerPipelineCreate,[&](auto &){xbg_fsr_probe::create_ok=false;});
    check(D::ConsumerRecord,[&](auto &){xbg_fsr_probe::record_ok=false;});
    reset();RegisteredTexture reg{};
    assert(fsr_probe_input(*im,reg,7,1,3,0,10)==9);
    assert(fsr_probe::draw_used && xbg_fsr_probe::records==1 && fsr_probe::emitted==D::Count);
    reset();im->fmt=VK_FORMAT_B10G11R11_UFLOAT_PACK32;
    assert(fsr_probe_input(*im,reg,7,1,10,0,10)==9);
    assert(xbg_fsr_probe::created_format==xbg_fsr_probe::Format::PackedFloat);
    reset();im->fmt=VK_FORMAT_B10G11R11_UFLOAT_PACK32;state.viewport.width=99;
    assert(fsr_probe_input(*im,reg,7,1,10,0,10)==7);
    assert(fsr_probe::emitted==D::ConsumerViewport && !xbg_fsr_probe::records);
    reset();fsr_probe::draw_preflight_ready=false;
    assert(fsr_probe_input(*im,reg,7,1,3,0,10)==7);
    assert(fsr_probe::input_seen && fsr_probe::emitted==D::Count);
}
