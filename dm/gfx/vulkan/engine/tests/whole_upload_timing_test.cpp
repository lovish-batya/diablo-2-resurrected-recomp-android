#include "../xbg_whole_upload_timing.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <vector>
#ifdef NDEBUG
#error Tests require assertions
#endif

int main(){
    using T=XbgWholeUploadTiming;
    T t;unsigned clocks=0,calls=0;
    auto forbidden=[&](){++clocks;return T::Stamp{};};
    auto call=[&](){++calls;return -17;};
    assert(t.invoke(false,T::NativeBC,T::Allocate,64,forbidden,call)==-17);
    t.invoke(false,T::Other,T::Copy,32,forbidden,[&]{++calls;});
    assert(calls==2 && clocks==0 && !t.cells[0][T::Allocate].calls);
    assert(!t.cells[1][T::Copy].calls && !t.overflow);
    assert(T::representation(false,0x41)==T::NativeBC);
    assert(T::representation(false,0x50)==T::NativeBC);
    assert(T::representation(true,0x41)==T::Other);
    assert(T::representation(false,0x40)==T::Other);
    assert(T::representation(false,0x51)==T::Other);
    assert(T::representation(false,0x79)==T::Other); // ASTC is not BC

    std::vector<int> order;
    T::Stamp pair[]={{4,999999990,true},{5,20,true}};unsigned next=0;
    auto clock=[&]{order.push_back(1);return pair[next++];};
    assert(t.invoke(true,T::NativeBC,T::Allocate,256,clock,[&]{order.push_back(2);return 123;})==123);
    assert((order==std::vector<int>{1,2,1}));
    auto &a=t.cells[T::NativeBC][T::Allocate];
    assert(a.calls==1 && a.bytes==256 && a.samples==1 && a.timed_bytes==256);
    assert(a.sum_ns==30 && a.max_ns==30 && !a.clock_errors);
    next=0;t.invoke(true,T::Other,T::Copy,7,clock,[]{});
    assert(t.cells[T::Other][T::Copy].sum_ns==30);
    assert(!t.cells[T::NativeBC][T::Copy].calls);
    t.record(T::NativeBC,T::Prepare,10,{0,0,true},{0,0,true});
    assert(t.cells[0][T::Prepare].samples==1 && !t.cells[0][T::Prepare].sum_ns);

    T::Stamp good{10,0,true};
    const T::Stamp bads[]={ {},{-1,0,true},{10,-1,true},{10,1000000000,true} };
    for(auto bad:bads)t.record(T::Other,T::Flush,13,bad,good);
    t.record(T::Other,T::Flush,13,good,{9,999999999,true});
    t.record(T::Other,T::Flush,13,{10,9,true},{10,8,true});
    t.record(T::Other,T::Flush,13,{0,0,true},{std::numeric_limits<int64_t>::max(),0,true});
    t.record(T::Other,T::Flush,13,good,{});
    auto &f=t.cells[T::Other][T::Flush];
    assert(f.calls==8 && f.bytes==104 && f.clock_errors==8);
    assert(!f.samples && !f.timed_bytes && !f.sum_ns && !t.overflow);

    const uint64_t max=std::numeric_limits<uint64_t>::max();
    a.calls=max;a.bytes=max-1;a.samples=max;a.timed_bytes=max-1;a.sum_ns=max-1;
    t.record(T::NativeBC,T::Allocate,8,{0,0,true},{0,40,true});
    assert(t.overflow && a.calls==max && a.bytes==max && a.samples==max);
    assert(a.timed_bytes==max && a.sum_ns==max && a.max_ns==40);
    f.clock_errors=max;t.record(T::Other,T::Flush,1,{},good);
    assert(f.clock_errors==max);
    t.coherent_skips[0]=max;t.add(t.coherent_skips[0]);
    t.reports=max;t.add(t.reports);
    assert(t.coherent_skips[0]==max && t.reports==max);
    std::puts("PASS whole-upload aggregates: gating, classification, phases, clocks, saturation");
}
