#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>

// Exact whole-image identity attachment view for the consumer's supported
// single-level, single-layer 2D case. Unset view fields have NVN defaults.
// This does not establish a color, alpha, viewport, or scene/UI contract.
template<class Texture,class View>
bool xbg_fsr_identity_attachment_view(const Texture &texture,const View &view) {
    return texture.d.target==1 && texture.d.levels==1 && texture.L.layers==1 &&
        (!view.set_levels || (view.base_level==0 && view.nlevels==1)) &&
        (!view.set_layers || (view.min_layer==0 && view.nlayers==1)) &&
        (!view.set_format || view.format==texture.d.format) &&
        (!view.set_target || view.target==texture.d.target);
}

// Renderer-thread only. A producer is invalidated by any overlapping write,
// including writes through a different guest image alias.
class XbgFsrCandidate {
    uint64_t serial_=0, frame_=0, generation_=0, address_=0, bytes_=0, write_=0;
public:
    static bool valid_range(uint64_t address,uint64_t bytes) {
        return address && bytes && address<=std::numeric_limits<uint64_t>::max()-bytes;
    }
    // Mirrors invalidate_cpu_range's GPU-image merge restriction.
    static bool writeback_safe(uint64_t address,uint64_t bytes,
                               uint64_t image,uint64_t image_bytes,bool gpu_written) {
        if(!valid_range(address,bytes) || !valid_range(image,image_bytes))return false;
        const bool overlap=address<image+image_bytes && image<address+bytes;
        return !overlap || !gpu_written || (address<=image && address+bytes>=image+image_bytes);
    }
    void clear() { serial_=0; }
    bool record(uint64_t serial,uint64_t frame,uint64_t generation,
                uint64_t address,uint64_t bytes,uint64_t write) {
        clear();
        if(!serial || !valid_range(address,bytes))return false;
        serial_=serial;frame_=frame;generation_=generation;
        address_=address;bytes_=bytes;write_=write;return true;
    }
    void invalidate(uint64_t address,uint64_t bytes) {
        if(!serial_)return;
        if(!valid_range(address,bytes) ||
           (address<address_+bytes_ && address_<address+bytes))clear();
    }
    bool request_matches(uint64_t frame,uint64_t generation) const {
        return serial_ && frame_==frame && generation_==generation;
    }
    bool matches(uint64_t frame,uint64_t generation,uint64_t serial,
                 uint64_t address,uint64_t bytes,uint64_t write) const {
        return request_matches(frame,generation) && serial_==serial &&
               address_==address && bytes_==bytes && write_==write;
    }
    // Diagnostic bits only: never expose guest storage addresses in logs.
    uint32_t mismatch(uint64_t frame,uint64_t generation,uint64_t serial,
                      uint64_t address,uint64_t bytes,uint64_t write) const {
        return (!serial_?1u:0u) | (frame_!=frame?2u:0u) |
               (generation_!=generation?4u:0u) | (serial_!=serial?8u:0u) |
               ((address_!=address || bytes_!=bytes)?16u:0u) | (write_!=write?32u:0u);
    }
    uint64_t serial() const { return serial_; }
    uint64_t frame() const { return frame_; }
    uint64_t generation() const { return generation_; }
};

// Called before obtaining command, descriptor, image, or slot references.
// Resolving pending work may submit and retire slots. A request that arrives
// after this check must fail closed for that draw, not reuse an old result.
template<class Resolve,class Empty>
bool xbg_fsr_draw_preflight(bool global_preflight,bool candidate,
                            Resolve resolve,Empty empty) {
    if(!global_preflight && !candidate)return false;
    if(!global_preflight)resolve();
    return empty();
}
