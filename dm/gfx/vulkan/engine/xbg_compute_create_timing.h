#pragma once
#include <cstdint>
#include <limits>

// Graphics-thread-owned aggregate. A sample covers only the supplied call.
struct XbgComputeCreateTiming {
    struct Stamp { int64_t sec=0, nsec=0; bool ok=false; };
    uint64_t attempts=0, successes=0, failures=0, samples=0, clock_errors=0;
    uint64_t sum_ns=0, max_ns=0;
    bool overflow=false;

    void add(uint64_t &value,uint64_t amount=1){
        const uint64_t limit=std::numeric_limits<uint64_t>::max();
        if(amount>limit-value){value=limit;overflow=true;}else value+=amount;
    }
    static bool elapsed(Stamp a,Stamp b,uint64_t &ns){
        if(!a.ok || !b.ok || a.sec<0 || b.sec<0 || a.nsec<0 || a.nsec>=1000000000 ||
           b.nsec<0 || b.nsec>=1000000000 || b.sec<a.sec ||
           (b.sec==a.sec && b.nsec<a.nsec))return false;
        uint64_t sec=uint64_t(b.sec)-uint64_t(a.sec);
        int64_t nano=b.nsec-a.nsec;
        if(nano<0){--sec;nano+=1000000000;}
        const uint64_t limit=std::numeric_limits<uint64_t>::max();
        if(sec>(limit-uint64_t(nano))/1000000000)return false;
        ns=sec*1000000000+uint64_t(nano);return true;
    }
    template<class Clock,class Call>
    auto invoke(bool enabled,Clock clock,Call call)->decltype(call()){
        if(!enabled)return call();
        Stamp a=clock();
        auto result=call();
        Stamp b=clock();
        add(attempts);add(result==0?successes:failures);
        uint64_t ns;
        if(!elapsed(a,b,ns)){add(clock_errors);return result;}
        add(samples);add(sum_ns,ns);if(ns>max_ns)max_ns=ns;
        return result;
    }
};
