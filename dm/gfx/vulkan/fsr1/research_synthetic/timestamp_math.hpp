#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace timestamp_math {

// Host elapsed time bounds the entire submit/fence interval. If it is not
// shorter than a full counter wrap, modular timestamp deltas are ambiguous.
inline bool delta_ns(uint64_t begin, uint64_t end, uint32_t bits,
                     double period_ns, uint64_t host_elapsed_ns, double& out) {
    if (bits == 0 || bits > 64 || !std::isfinite(period_ns) || period_ns <= 0.0)
        return false;
    const long double wrap_ns = std::ldexp(static_cast<long double>(period_ns), int(bits));
    if (static_cast<long double>(host_elapsed_ns) >= wrap_ns) return false;
    const uint64_t mask = bits == 64 ? std::numeric_limits<uint64_t>::max()
                                     : (uint64_t(1) << bits) - 1;
    const uint64_t ticks = (end - begin) & mask;
    out = static_cast<double>(static_cast<long double>(ticks) * period_ns);
    return std::isfinite(out);
}

struct Stats { double min, median, p95; };
inline bool stats(std::vector<double> samples, Stats& out) {
    if (samples.empty() || samples.size() > 1000000) return false;
    for (double n : samples) if (!std::isfinite(n) || n < 0) return false;
    std::sort(samples.begin(),samples.end());
    const std::size_t rank95=(samples.size()*95+99)/100;
    const std::size_t n=samples.size();
    const double median=n%2 ? samples[n/2] : (samples[n/2-1]+samples[n/2])*0.5;
    out={samples.front(),median,samples[rank95-1]};
    return true;
}

} // namespace timestamp_math
