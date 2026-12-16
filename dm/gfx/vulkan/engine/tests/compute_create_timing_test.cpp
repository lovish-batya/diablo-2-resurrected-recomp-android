#include "../xbg_compute_create_timing.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

#ifdef NDEBUG
#error Tests require assertions
#endif

int main(){
    using T=XbgComputeCreateTiming;
    T t;
    unsigned clocks=0,calls=0;
    auto forbidden_clock=[&](){++clocks;return T::Stamp{0,0,false};};
    auto failed=[&](){++calls;return -17;};
    assert(t.invoke(false,forbidden_clock,failed)==-17);
    assert(calls==1 && clocks==0 && t.attempts==0);

    std::vector<int> order;
    T::Stamp times[]={{4,999999990,true},{5,20,true},{8,10,true},{8,20,true}};
    unsigned i=0;
    auto clock=[&](){order.push_back(1);return times[i++];};
    auto create=[&](){order.push_back(2);return 0;};
    assert(t.invoke(true,clock,create)==0);
    assert((order==std::vector<int>{1,2,1}));
    assert(t.attempts==1 && t.successes==1 && t.failures==0);
    assert(t.samples==1 && t.sum_ns==30 && t.max_ns==30);
    assert(t.invoke(true,clock,failed)==-17 && calls==2);
    assert(t.attempts==2 && t.successes==1 && t.failures==1);
    assert(t.samples==2 && t.sum_ns==40 && t.max_ns==30);

    auto bad_sample=[&](T::Stamp a,T::Stamp b){
        unsigned j=0;T::Stamp pair[]={a,b};
        auto c=[&](){return pair[j++];};
        assert(t.invoke(true,c,failed)==-17 && j==2);
    };
    T::Stamp good{10,0,true};
    bad_sample({0,0,false},good); // clock syscall failure
    bad_sample(good,{0,0,false});
    bad_sample(good,{9,999999999,true}); // backwards
    bad_sample({10,99,true},{10,98,true});
    bad_sample({-1,0,true},good);
    bad_sample(good,{10,1000000000,true});
    bad_sample({0,0,true},{std::numeric_limits<int64_t>::max(),0,true});
    assert(t.clock_errors==7 && t.samples==2 && t.sum_ns==40 && t.max_ns==30);
    assert(t.attempts==9 && t.successes==1 && t.failures==8);
    assert(!t.overflow);

    // Saturation is reported; no wrapped counter or fabricated small sum.
    const uint64_t max=std::numeric_limits<uint64_t>::max();
    t.attempts=max;t.failures=max;t.samples=max;t.sum_ns=max-5;
    T::Stamp pair[]={{0,0,true},{0,10,true}};unsigned j=0;
    auto c=[&](){return pair[j++];};
    assert(t.invoke(true,c,failed)==-17);
    assert(t.overflow && t.attempts==max && t.failures==max &&
           t.samples==max && t.sum_ns==max && t.max_ns==30);
    t.clock_errors=max;
    bad_sample(good,{9,0,true});
    assert(t.clock_errors==max && t.overflow);

    uint64_t ns=999;
    assert(T::elapsed({0,0,true},{0,0,true},ns) && ns==0);
    assert(!T::elapsed({0,0,true},{-1,0,true},ns));
    std::puts("PASS compute create timing: gating, results, clock failures, ordering, overflow");
}
