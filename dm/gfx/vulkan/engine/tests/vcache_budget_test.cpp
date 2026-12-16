#include "../xbg_vcache_budget.h"
#if defined(__ANDROID__) && defined(XBG_VCACHE_TESTPROBE) && !defined(NDEBUG)
#define TEST_EXPECT_TRIAL 1
#else
#define TEST_EXPECT_TRIAL 0
#endif
#undef NDEBUG
#include <cassert>
#include <cstring>
#include <initializer_list>

int main() {
    using namespace xbg_vcache_budget;
    const char *app="com.lovish.d2rmobile.testprobe";
#if TEST_EXPECT_TRIAL
    constexpr uint64_t expected=trial;
#else
    constexpr uint64_t expected=normal;
#endif
    assert(select(app,"128",3)==expected);
    assert(select(app,"128\n",4)==expected);
    assert(select(nullptr,"128",3)==normal);
    assert(select("com.lovish.d2rmobile", "128",3)==normal);
    assert(select("com.lovish.d2rmobile.testprobe:other", "128",3)==normal);
    assert(select(app,nullptr,0)==normal);
    for (const char *s : {"", "0", "64", "129", "128 ", "128\nx", "1280", " 128", "128\r\n"})
        assert(select(app,s,std::strlen(s))==normal);
    const char embedded[]={'1','2','8','\0'};
    assert(select(app,embedded,sizeof embedded)==normal);
    for (uint64_t threshold : {normal,trial}) {
        assert(!should_flush(0,threshold,threshold));
        assert(!should_flush(threshold-1,1,threshold));
        assert(should_flush(threshold,1,threshold));
        assert(should_flush(0,threshold+1,threshold));
    }
    assert(should_flush(normal,1,normal));
    assert(!should_flush(normal,1,trial));
    // Same sequence: exact equality stays; the following allocation flushes.
    for (uint64_t threshold : {normal,trial}) {
        uint64_t used=0;unsigned flushes=0;
        for (uint64_t bytes : {normal,normal,uint64_t(1)}) {
            if (should_flush(used,bytes,threshold)) { ++flushes; used=0; }
            used+=bytes;
        }
        assert(flushes==(threshold==normal?2u:1u));
        assert(used==1);
    }
}
