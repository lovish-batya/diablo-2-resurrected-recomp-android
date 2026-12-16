#include "../xbg_fsr_candidate.h"
#include <cassert>
#include <cstdint>
#include <limits>
#include <memory>

struct TestTexture {
    struct { int target=1,format=37; unsigned levels=1; } d;
    struct { unsigned layers=1; } L;
};
struct TestView {
    int set_levels=0,set_layers=0,set_format=0,set_target=0;
    int base_level=0,nlevels=1,min_layer=0,nlayers=1,format=37,target=1;
};

int main() {
    TestTexture texture;
    // Every combination of explicit identity and defaulted view fields.
    for(unsigned flags=0;flags<16;++flags) {
        TestView view;
        view.set_levels=flags&1;view.set_layers=flags&2;
        view.set_format=flags&4;view.set_target=flags&8;
        assert(xbg_fsr_identity_attachment_view(texture,view));
    }
    TestView v;
    // Inactive fields must not affect interpretation.
    v.base_level=-4;v.nlevels=0;v.min_layer=-1;v.nlayers=0;v.format=-1;v.target=-1;
    assert(xbg_fsr_identity_attachment_view(texture,v));
    v=TestView{};v.set_levels=1;v.base_level=1;assert(!xbg_fsr_identity_attachment_view(texture,v));
    v=TestView{};v.set_levels=1;v.nlevels=0;assert(!xbg_fsr_identity_attachment_view(texture,v));
    v.nlevels=2;assert(!xbg_fsr_identity_attachment_view(texture,v));
    v=TestView{};v.set_layers=1;v.min_layer=1;assert(!xbg_fsr_identity_attachment_view(texture,v));
    v=TestView{};v.set_layers=1;v.nlayers=0;assert(!xbg_fsr_identity_attachment_view(texture,v));
    v.nlayers=2;assert(!xbg_fsr_identity_attachment_view(texture,v));
    v=TestView{};v.set_format=1;v.format=63;assert(!xbg_fsr_identity_attachment_view(texture,v));
    v=TestView{};v.set_target=1;v.target=4;assert(!xbg_fsr_identity_attachment_view(texture,v));
    v=TestView{};texture.d.levels=2;assert(!xbg_fsr_identity_attachment_view(texture,v));
    texture.d.levels=1;texture.L.layers=2;assert(!xbg_fsr_identity_attachment_view(texture,v));
    texture.L.layers=1;texture.d.target=4;assert(!xbg_fsr_identity_attachment_view(texture,v));

    XbgFsrCandidate c;
    assert(!c.record(1,2,3,UINT64_MAX-2,8,4));
    assert(!c.record(1,2,3,0,8,4));
    assert(c.record(1,2,3,100,50,4));
    assert(c.matches(2,3,1,100,50,4));
    assert(!c.matches(3,3,1,100,50,4)); // next present
    assert(!c.matches(2,4,1,100,50,4)); // setting generation changed
    assert(!c.matches(2,3,2,100,50,4)); // different producer
    assert(!c.matches(2,3,1,100,50,5)); // later attachment write
    c.invalidate(150,1);assert(c.serial()==1); // half-open disjoint range
    c.invalidate(80,20);assert(c.serial()==1);
    c.invalidate(149,1);assert(!c.serial()); // overlap through any alias
    assert(c.record(1,2,3,100,50,4));
    c.invalidate(UINT64_MAX-1,4);assert(!c.serial()); // unknown range fails closed
    // A scoped resolve must not trip the renderer's partial-GPU-image merge
    // assertion; unknown ranges also fail closed.
    assert(XbgFsrCandidate::writeback_safe(50,50,100,50,true));
    assert(XbgFsrCandidate::writeback_safe(90,60,100,50,true));
    assert(!XbgFsrCandidate::writeback_safe(110,20,100,50,true));
    assert(!XbgFsrCandidate::writeback_safe(90,20,100,50,true));
    assert(XbgFsrCandidate::writeback_safe(110,20,100,50,false));
    assert(!XbgFsrCandidate::writeback_safe(UINT64_MAX-1,4,100,50,true));

    int resolve=0,pending=1,slot_generation=10;
    auto sync=[&]{++resolve;pending=0;++slot_generation;};
    auto empty=[&]{return pending==0;};
    assert(!xbg_fsr_draw_preflight(false,false,sync,empty));
    assert(resolve==0 && slot_generation==10);
    assert(xbg_fsr_draw_preflight(false,true,sync,empty));
    assert(resolve==1 && slot_generation==11);
    // Resources acquired after preflight reference the new, not retired slot.
    int acquired_slot=slot_generation;assert(acquired_slot==11);
    pending=1;
    assert(!xbg_fsr_draw_preflight(true,true,sync,empty));
    assert(resolve==1); // global preflight must already have resolved pending
    pending=0;
    assert(xbg_fsr_draw_preflight(true,false,sync,empty));
    assert(resolve==1);
    auto old_slot=std::make_shared<int>(10);
    std::weak_ptr<int> old_image=old_slot;
    pending=1;
    assert(xbg_fsr_draw_preflight(false,true,[&]{old_slot.reset();pending=0;},empty));
    assert(old_image.expired()); // do not reuse an image retired by preflight
    pending=1;
    assert(!xbg_fsr_draw_preflight(false,true,[&]{++resolve;},empty));
    // A writeback overlapping the producer can be applied by synchronization.
    // Its invalidation must win before the consumer is allowed to use it.
    assert(c.record(1,2,3,100,50,4));pending=1;
    assert(xbg_fsr_draw_preflight(false,true,[&]{
        c.invalidate(120,4);pending=0;
    },empty));
    assert(!c.request_matches(2,3));
    assert(c.record(1,2,3,100,50,4));pending=1;
    assert(xbg_fsr_draw_preflight(false,true,[&]{
        c.invalidate(200,4);pending=0;
    },empty));
    assert(c.request_matches(2,3)); // disjoint writeback keeps the producer
}
