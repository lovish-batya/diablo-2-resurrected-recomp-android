#pragma once
#include "xbg_fsr_candidate.h"
#include <memory>

// Renderer-thread metadata only. Never owns an image or authorizes rendering.
template<class Image>
class XbgFsrShadow {
    XbgFsrCandidate identity_;
    std::weak_ptr<Image> image_;
    uint64_t draw_=0,backing_=0;
public:
    enum Mismatch : uint32_t {
        NoProducer=1, Expired=2, Frame=4, Generation=8, DifferentImage=16,
        ImageIndex=32, Range=64, Write=128, Backing=256
    };
    void clear() { identity_.clear();image_.reset();draw_=backing_=0; }
    bool record(const std::shared_ptr<Image> &image,uint64_t serial,uint64_t frame,
                uint64_t generation,uint64_t address,uint64_t bytes,uint64_t write,uint64_t draw,
                uint64_t backing) {
        clear();
        if(!image || !backing || !identity_.record(serial,frame,generation,address,bytes,write))return false;
        image_=image;draw_=draw;backing_=backing;return true;
    }
    void invalidate(uint64_t address,uint64_t bytes) {
        identity_.invalidate(address,bytes);
        if(!identity_.serial()){image_.reset();draw_=backing_=0;}
    }
    uint64_t serial() const { return identity_.serial(); }
    uint64_t frame() const { return serial()?identity_.frame():0; }
    uint64_t generation() const { return serial()?identity_.generation():0; }
    uint64_t draw() const { return serial()?draw_:0; }
    uint32_t mismatch(uint64_t frame,uint64_t generation,const Image *image,
                      bool indexed,uint64_t address,uint64_t bytes,uint64_t write,uint64_t backing) const {
        if(!serial())return NoProducer;
        uint32_t result=(identity_.frame()!=frame?Frame:0u) |
                        (identity_.generation()!=generation?Generation:0u);
        auto owner=image_.lock();
        if(!owner)return result|Expired;
        if(owner.get()!=image)return result|DifferentImage;
        if(!indexed)result|=ImageIndex;
        if(backing_!=backing)result|=Backing;
        const uint32_t bits=identity_.mismatch(frame,generation,serial(),address,bytes,write);
        if(bits&16)result|=Range;
        if(bits&32)result|=Write;
        return result;
    }
};
