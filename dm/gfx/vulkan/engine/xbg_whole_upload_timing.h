#pragma once
#include "xbg_compute_create_timing.h"
#include <type_traits>

// CPU-only fixed aggregates. No pointers to resources/content, no allocation.
// The caller owns gating and serializes access on the existing graphics path.
struct XbgWholeUploadTiming {
    using Stamp=XbgComputeCreateTiming::Stamp;
    enum Phase { Prepare, Allocate, Copy, Flush, PhaseCount };
    enum Representation { NativeBC, Other, RepresentationCount };
    struct Cell {
        uint64_t calls=0,bytes=0,samples=0,timed_bytes=0,sum_ns=0,max_ns=0,clock_errors=0;
    };
    Cell cells[RepresentationCount][PhaseCount]{};
    uint64_t coherent_skips[RepresentationCount]{};
    uint64_t reports=0;
    bool overflow=false;

    static Representation representation(bool decoded,uint32_t source_format){
        return !decoded && source_format>=0x41 && source_format<=0x50?NativeBC:Other;
    }
    void add(uint64_t &value,uint64_t amount=1){
        const uint64_t limit=std::numeric_limits<uint64_t>::max();
        if(amount>limit-value){value=limit;overflow=true;}else value+=amount;
    }
    void record(Representation rep,Phase phase,uint64_t bytes,Stamp a,Stamp b){
        Cell &c=cells[rep][phase];add(c.calls);add(c.bytes,bytes);
        uint64_t ns=0;
        if(!XbgComputeCreateTiming::elapsed(a,b,ns)){add(c.clock_errors);return;}
        add(c.samples);add(c.timed_bytes,bytes);add(c.sum_ns,ns);
        if(ns>c.max_ns)c.max_ns=ns;
    }
    template<class Clock,class Call>
    auto invoke(bool enabled,Representation rep,Phase phase,uint64_t bytes,Clock clock,Call call)->decltype(call()){
        if(!enabled)return call();
        Stamp a=clock();
        if constexpr(std::is_void_v<decltype(call())>){
            call();Stamp b=clock();record(rep,phase,bytes,a,b);
        }else{
            auto result=call();Stamp b=clock();record(rep,phase,bytes,a,b);return result;
        }
    }
};
