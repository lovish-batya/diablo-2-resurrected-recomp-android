#pragma once
#include "xbg_fsr_control.h"
#include <atomic>
#include <cstddef>
#include <cstdint>

// One atomic word prevents settings/status tearing. A generation token stops
// a late renderer update from publishing status for a superseded request.
class XbgFsrControl {
    // Codes 0..3 retain the legacy mapping; 4 and 5 add .25 and .75.
    // Three code bits are required: status must not overlap code bit 2.
    static constexpr uint64_t enable_bit=1, level_shift=1, status_shift=4;
    static constexpr uint64_t level_mask=7;
    static constexpr uint64_t applied_bit=1ull<<6, generation_step=1ull<<7;
    static constexpr uint64_t low_mask=generation_step-1;
    std::atomic<uint64_t> word{uint64_t(1)<<level_shift}; // off, level 1
    static uint64_t next_generation(uint64_t old) {
        return (old & ~low_mask)+generation_step;
    }
    int set_code(int requested,int code,bool valid) {
        if(!valid){requested=0;code=1;}
        uint64_t old=word.load(std::memory_order_relaxed),next;
        do {
            next=next_generation(old)|applied_bit|uint64_t(requested)|
                 (uint64_t(code)<<level_shift)|
                 (uint64_t(requested?DM_FSR_TESTPROBE_WAITING:DM_FSR_TESTPROBE_OFF)<<status_shift);
        } while(!word.compare_exchange_weak(old,next,std::memory_order_acq_rel,std::memory_order_relaxed));
        return valid?0:-2;
    }
public:
    // level is an internal strength code, not necessarily a public API index.
    struct Snapshot { uint64_t generation; int requested,level,status; };
    Snapshot get() const {
        uint64_t v=word.load(std::memory_order_acquire);
        return {v & ~low_mask,int(v&enable_bit),int((v>>level_shift)&level_mask),int((v>>status_shift)&3)};
    }
    int set(int requested,int level) {
        bool valid=(requested==0 || requested==1) && level>=0 && level<=3;
        return set_code(requested,level,valid);
    }
    int set5(int requested,int level) {
        constexpr int codes[5]={0,4,2,5,3};
        bool valid=(requested==0 || requested==1) && level>=0 && level<5;
        return set_code(requested,valid?codes[level]:1,valid);
    }
    static int legacy_level(int code) {
        return code>=0 && code<=3 ? code : -1;
    }
    static int level5(int code) {
        constexpr int levels[6]={0,-1,2,4,1,3};
        return code>=0 && code<6 ? levels[code] : -1;
    }
    // A missing, malformed, or oversized strength file uses the original
    // marker-only default. Accept only a single digit, optionally with LF.
    static int marker_level(const char *data,std::size_t length) {
        return data && (length==1 || (length==2 && data[1]=='\n')) &&
               data[0]>='0' && data[0]<='3' ? data[0]-'0' : 1;
    }
    bool seed_marker(int level=1) {
        if(level<0 || level>3)level=1;
        uint64_t old=word.load(std::memory_order_acquire),next;
        do {
            if(old&applied_bit)return false;
            next=next_generation(old)|enable_bit|(uint64_t(level)<<level_shift)|
                 (uint64_t(DM_FSR_TESTPROBE_WAITING)<<status_shift);
        } while(!word.compare_exchange_weak(old,next,std::memory_order_acq_rel,std::memory_order_acquire));
        return true;
    }
    bool publish(uint64_t generation,int status) {
        if(status!=DM_FSR_TESTPROBE_ENCODED && status!=DM_FSR_TESTPROBE_FALLBACK)return false;
        uint64_t old=word.load(std::memory_order_acquire),next;
        do {
            if((old&~low_mask)!=generation || !(old&enable_bit))return false;
            next=(old&~(uint64_t(3)<<status_shift))|(uint64_t(status)<<status_shift);
        } while(!word.compare_exchange_weak(old,next,std::memory_order_acq_rel,std::memory_order_acquire));
        return true;
    }
    void invalidate() {
        uint64_t old=word.load(std::memory_order_relaxed),next;
        do {
            next=next_generation(old)|(old&(applied_bit|enable_bit|(level_mask<<level_shift)))|
                (uint64_t((old&enable_bit)?DM_FSR_TESTPROBE_WAITING:DM_FSR_TESTPROBE_OFF)<<status_shift);
        } while(!word.compare_exchange_weak(old,next,std::memory_order_acq_rel,std::memory_order_relaxed));
    }
    static float strength(int level) {
        constexpr float values[6]={0.0f,0.2f,0.5f,1.0f,0.25f,0.75f};
        return level>=0 && level<6?values[level]:0.0f;
    }
};
