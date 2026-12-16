#pragma once

#include <stdint.h>
#include <cmath>
#include <cerrno>
#include <cstdio>

// Separate from the engine's gfx-ab-toggle: only the present pNext is tested.
namespace present_ts_ab {
constexpr uint32_t min_seconds = 5, max_seconds = 3600;
constexpr uint64_t ns_per_second = 1000000000ull;

enum class MarkerStatus { absent, valid, open_error, read_error, close_error, malformed, out_of_range, too_long };
struct MarkerResult {
    MarkerStatus status = MarkerStatus::absent;
    uint32_t period = 0;
    bool read_failed = false, close_failed = false;
    int open_errno = 0, read_errno = 0, close_errno = 0;
};

inline MarkerResult parse_marker(const char *text, unsigned length) {
    MarkerResult result;
    if (!length || length > 16) {
        result.status = length ? MarkerStatus::too_long : MarkerStatus::malformed;
        return result;
    }
    uint32_t n = 0;
    bool out_of_range = false;
    unsigned i = 0;
    for (; i < length && text[i] >= '0' && text[i] <= '9'; ++i) {
        unsigned digit = unsigned(text[i] - '0');
        if (n > (max_seconds - digit) / 10) out_of_range = true;
        else if (!out_of_range) n = n * 10 + digit;
    }
    if (!i) { result.status = MarkerStatus::malformed; return result; }
    for (; i < length; ++i)
        if (text[i] != ' ' && text[i] != '\t' && text[i] != '\r' && text[i] != '\n') {
            result.status = MarkerStatus::malformed; return result;
        }
    if (out_of_range || n < min_seconds) result.status = MarkerStatus::out_of_range;
    else { result.status = MarkerStatus::valid; result.period = n; }
    return result;
}

// Injectable stdio operations let host tests exercise independent read and close failures.
struct MarkerIO {
    FILE *(*open)(const char *, const char *);
    size_t (*read)(void *, size_t, size_t, FILE *);
    int (*error)(FILE *);
    int (*close)(FILE *);
};
inline MarkerResult read_marker(const char *path, const MarkerIO &io) {
    MarkerResult result;
    errno = 0;
    FILE *file = io.open(path, "rb");
    if (!file) {
        result.open_errno = errno;
        if (result.open_errno != ENOENT) result.status = MarkerStatus::open_error;
        return result;
    }
    char text[17];
    errno = 0;
    size_t len = io.read(text, 1, sizeof text, file);
    int read_errno = errno;
    result.read_failed = io.error(file) != 0;
    if (result.read_failed) result.read_errno = read_errno;
    errno = 0;
    result.close_failed = io.close(file) != 0;
    if (result.close_failed) result.close_errno = errno;
    if (result.read_failed) result.status = MarkerStatus::read_error;
    else if (result.close_failed) result.status = MarkerStatus::close_error;
    else return parse_marker(text, unsigned(len));
    return result;
}
inline MarkerResult read_marker(const char *path) {
    const MarkerIO io{std::fopen, std::fread, std::ferror, std::fclose};
    return read_marker(path, io);
}

inline bool eligible(uint32_t seconds, bool startup_enabled, bool extension_available) {
    return seconds >= min_seconds && seconds <= max_seconds && startup_enabled && extension_available;
}
inline bool fixed_60_period(double seconds) {
    return std::isfinite(seconds) && std::fabs(seconds - 1.0 / 60.0) <= 0.000001;
}

struct Phase {
    uint64_t start_ns = 0, last_ns = 0, period_ns = 0;
    bool started = false, on = true;

    // At most one transition per present. A stalled/lost surface cannot silently skip phases.
    // A clock rollback reseeds an on phase, even when it was already on.
    bool update(uint64_t now) {
        if (!started || now < last_ns) {
            started = true; on = true; start_ns = last_ns = now; return true;
        }
        last_ns = now;
        if (now - start_ns < period_ns) return false;
        start_ns = now; on = !on; return true;
    }
};

struct IdRange {
    uint32_t first = 0, last = 0;
    void reset() { first = last = 0; }
    void add(uint32_t id) {
        // On wrap, discard old-epoch feedback rather than admitting ambiguous IDs.
        if (!first || id < last) first = id;
        last = id;
    }
    bool contains(uint32_t id) const { return first && id >= first && id <= last; }
};
}
