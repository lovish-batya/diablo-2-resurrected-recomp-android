#include "../xbg_fsr_diagnostics.h"
#include "../xbg_fsr_candidate.h"
#include <cassert>
#include <cstring>

int main() {
    using D=XbgFsrDiagnostics;
    for(int count=0;count<2;++count)
    for(int color=0;color<2;++color)
    for(int view=0;view<2;++view)
    for(int mask=0;mask<2;++mask) {
        uint32_t expected=(count?0u:D::AttachmentCount) |
                          (color?0u:D::AttachmentMissing) |
                          (view?D::AttachmentView:0u) |
                          (mask?0u:D::AttachmentMask);
        assert(D::attachment_rejections(count?1:2,color,view,mask?15:7)==expected);
    }
    D d;
    // An initial menu sample cannot permanently suppress the same reason.
    assert(d.take(10,D::ProducerAttachment,D::AttachmentCount));
    assert(!d.take(10,D::ProducerAttachment,D::AttachmentView));
    assert(!d.take(309,D::ProducerAttachment,D::AttachmentView));
    assert(d.take(310,D::ProducerAttachment,D::AttachmentView)); // current gameplay sample
    assert(!d.take(310,D::ProducerAttachment,D::AttachmentCount));
    assert(d.take(310,D::ConsumerView)); // independent reason, no global starvation
    assert(!d.take(310,D::ProducerAttachment,0));
    assert(!d.take(310,D::Count));
    assert(d.take(0,D::ProducerAttachment,D::AttachmentMask)); // renderer counter reset
    assert(!d.take(0,D::ProducerAttachment,D::AttachmentMask)); // no present, no repeat

    // Even changing masks on every draw cannot bypass the per-reason rate.
    // Exercise all reasons and many periods, beyond the old lifetime quota.
    D bounded;
    unsigned emitted=0;
    for(uint64_t present=0;present<=3000;++present)
    for(unsigned reason=0;reason<D::Count;++reason)
    for(unsigned bit=0;bit<4;++bit)
        if(bounded.take(present,static_cast<D::Reason>(reason),1u<<bit)) {
            assert(present%D::RepeatPresents==0 && bit==0);
            ++emitted;
        }
    assert(emitted==11*D::Count && emitted>96);
    // Overflow-safe near UINT64_MAX: only a counter restart resets cooldown.
    D near_wrap;
    assert(near_wrap.take(UINT64_MAX-100,D::ConsumerView));
    assert(!near_wrap.take(UINT64_MAX,D::ConsumerView));
    assert(near_wrap.take(0,D::ConsumerView));
    const char *safe=nullptr;
    uint32_t a=D::failure_detail("FSR image allocation failed",&safe);
    assert(a && !std::strcmp(safe,"FSR image allocation failed"));
    uint32_t b=D::failure_detail("FSR descriptor pool failed",&safe);
    assert(b && a!=b);
    assert(D::failure_detail("untrusted string",&safe)==(1u<<31));
    assert(!std::strcmp(safe,"other"));
    assert(D::failure_detail(nullptr,&safe)==(1u<<31));
    XbgFsrCandidate candidate;
    assert(candidate.record(1,2,3,100,50,4));
    assert(candidate.mismatch(2,3,1,100,50,4)==0);
    assert(candidate.mismatch(3,3,1,100,50,4)==2);
    assert(candidate.mismatch(2,4,1,100,50,4)==4);
    assert(candidate.mismatch(2,3,2,100,50,4)==8);
    assert(candidate.mismatch(2,3,1,101,50,4)==16);
    assert(candidate.mismatch(2,3,1,100,51,4)==16);
    assert(candidate.mismatch(2,3,1,100,50,5)==32);
    candidate.clear();
    assert(candidate.mismatch(2,3,1,100,50,4)&1);
}
