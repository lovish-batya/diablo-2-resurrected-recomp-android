#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>

// CPU-only aggregate; caller must protect the allocator for the entire walk.
struct XbgImageSlabSnapshot {
    static constexpr size_t Types=32, Invalid=Types;
    static constexpr size_t SlabLimit=4096, RangeLimit=16384;
    struct Bucket { uint64_t slabs=0, allocated=0, free=0; bool overflow=false, inconsistent=false; };
    Bucket buckets[Types+1]{};
    bool overflow=false, inconsistent=false, truncated=false;

    static void add(uint64_t &a,uint64_t b,bool &overflow){
        if(b>std::numeric_limits<uint64_t>::max()-a){a=std::numeric_limits<uint64_t>::max();overflow=true;}
        else a+=b;
    }

    template<class Slabs>
    static XbgImageSlabSnapshot collect(const Slabs &slabs,uint32_t type_count,
                                        size_t slab_limit=SlabLimit,size_t range_limit=RangeLimit){
        XbgImageSlabSnapshot out;
        if(type_count>Types)out.inconsistent=true;
        const size_t count=slabs.size()<slab_limit?slabs.size():slab_limit;
        if(slabs.size()>count)out.truncated=true;
        size_t ranges=0;
        for(size_t i=0;i<count;++i){
            const auto &ptr=slabs[i];
            if(!ptr){out.inconsistent=true;continue;}
            const auto &s=*ptr;
            const size_t type=s.mem_type<Types && s.mem_type<type_count?s.mem_type:Invalid;
            Bucket &b=out.buckets[type];
            if(type==Invalid)b.inconsistent=true;
            add(b.slabs,1,b.overflow);
            add(b.allocated,s.size,b.overflow);
            if(!s.size)b.inconsistent=true;
            uint64_t free=0,previous_end=0;bool free_overflow=false,previous=false,complete=true;
            for(const auto &range:s.free_list){
                if(ranges==range_limit){out.truncated=true;complete=false;break;}
                ++ranges;
                const uint64_t offset=range.first,length=range.second;
                add(free,length,free_overflow);
                if(!length || offset>s.size || length>s.size-offset ||
                   (previous && offset<previous_end))b.inconsistent=true;
                if(offset<=s.size && length<=s.size-offset){previous_end=offset+length;previous=true;}
                else previous=false;
            }
            add(b.free,free,b.overflow);
            if(free_overflow)b.overflow=true;
            if(complete && !free_overflow &&
               (free>s.size || (!s.live && free!=s.size) || (s.live && free==s.size)))b.inconsistent=true;
            if(!complete)break;
        }
        for(const Bucket &b:out.buckets){out.overflow|=b.overflow;out.inconsistent|=b.inconsistent;}
        return out;
    }
};
