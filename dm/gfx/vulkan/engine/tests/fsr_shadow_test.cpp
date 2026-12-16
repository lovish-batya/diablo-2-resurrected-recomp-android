#include "../xbg_fsr_shadow.h"
#include <cassert>
#include <cstdint>
#include <memory>

struct Image {};

int main() {
    using S=XbgFsrShadow<Image>;
    S shadow;
    auto image=std::make_shared<Image>();
    auto alias=image; // two registrations sharing the same renderer image
    auto other=std::make_shared<Image>();
    assert(shadow.mismatch(8,9,image.get(),true,100,50,4,7)==S::NoProducer);
    assert(!shadow.record(image,17,8,9,100,50,4,141,0));
    assert(shadow.record(image,17,8,9,100,50,4,141,7));
    assert(shadow.serial()==17 && shadow.frame()==8 && shadow.generation()==9 && shadow.draw()==141);
    assert(shadow.mismatch(8,9,alias.get(),true,100,50,4,7)==0);
    assert(shadow.mismatch(8,9,other.get(),false,100,50,4,7)==S::DifferentImage);
    assert(shadow.mismatch(9,9,image.get(),true,100,50,4,7)==S::Frame);
    assert(shadow.mismatch(8,10,image.get(),true,100,50,4,7)==S::Generation);
    assert(shadow.mismatch(8,9,image.get(),false,100,50,4,7)==S::ImageIndex);
    assert(shadow.mismatch(8,9,image.get(),true,101,50,4,7)==S::Range);
    assert(shadow.mismatch(8,9,image.get(),true,100,51,4,7)==S::Range);
    assert(shadow.mismatch(8,9,image.get(),true,100,50,5,7)==S::Write);
    assert(shadow.mismatch(8,9,image.get(),true,100,50,4,8)==S::Backing);
    shadow.invalidate(150,1);
    assert(shadow.mismatch(8,9,image.get(),true,100,50,4,7)==0);
    shadow.invalidate(149,1); // overlapping alias write
    assert(shadow.mismatch(8,9,image.get(),true,100,50,4,7)==S::NoProducer);
    assert(shadow.record(image,17,8,9,100,50,4,141,7));
    shadow.invalidate(UINT64_MAX-1,4); // unknown range fails closed
    assert(!shadow.serial());
    assert(!shadow.record(image,17,8,9,0,50,4,141,7));
    assert(shadow.record(image,17,8,9,100,50,4,141,7));
    std::weak_ptr<Image> lifetime=image;
    image.reset();alias.reset();
    assert(lifetime.expired()); // shadow does not extend lifetime
    assert(shadow.mismatch(8,9,other.get(),false,100,50,4,7)==S::Expired);
    shadow.clear();
    assert(shadow.mismatch(8,9,other.get(),false,100,50,4,7)==S::NoProducer);
}
