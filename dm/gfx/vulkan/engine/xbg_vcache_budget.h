#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace xbg_vcache_budget {
constexpr uint64_t normal = 64ull << 20;
constexpr uint64_t trial = 128ull << 20;

inline bool should_flush(uint64_t used, uint64_t bytes, uint64_t budget) {
    return used + bytes > budget;
}

inline uint64_t select(const char *process, const char *marker, size_t length) {
#if defined(__ANDROID__) && defined(XBG_VCACHE_TESTPROBE) && !defined(NDEBUG)
    if (process && !std::strcmp(process, "com.lovish.d2rmobile.testprobe") &&
        marker && (length == 3 || (length == 4 && marker[3] == '\n')) &&
        !std::memcmp(marker, "128", 3)) return trial;
#else
    (void)process; (void)marker; (void)length;
#endif
    return normal;
}
}
