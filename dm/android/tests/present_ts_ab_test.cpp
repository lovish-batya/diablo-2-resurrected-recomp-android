#include "../present_ts_ab.h"
#include <cassert>
#include <cstring>
#include <limits>

using namespace present_ts_ab;
static MarkerResult parse(const char *s) { return parse_marker(s, unsigned(strlen(s))); }

struct FakeIO {
    const char *text = "10\n";
    int open_error = 0, read_error = 0, close_error = 0;
    bool read_failed = false, close_failed = false;
    int reads = 0, closes = 0;
} fake;
static FILE *fake_open(const char *, const char *mode) {
    assert(!strcmp(mode, "rb"));
    if (fake.open_error) { errno = fake.open_error; return nullptr; }
    return reinterpret_cast<FILE *>(uintptr_t(1));
}
static size_t fake_read(void *dst, size_t size, size_t count, FILE *) {
    assert(size == 1); ++fake.reads;
    size_t n = strlen(fake.text);
    if (n > count) n = count;
    memcpy(dst, fake.text, n);
    errno = fake.read_error;
    return n;
}
static int fake_error(FILE *) { errno = EINVAL; return fake.read_failed; }
static int fake_close(FILE *) { ++fake.closes; errno = fake.close_error; return fake.close_failed ? EOF : 0; }
static MarkerResult read_fake() {
    const MarkerIO io{fake_open, fake_read, fake_error, fake_close};
    return read_marker("unused", io);
}

int main() {
    assert(parse("5").period == 5 && parse("3600\n").period == 3600 && parse("010 \r\n").period == 10);
    assert(parse("").status == MarkerStatus::malformed && parse(" 5").status == MarkerStatus::malformed);
    assert(parse("-5").status == MarkerStatus::malformed && parse("5 x").status == MarkerStatus::malformed);
    assert(parse("999999x").status == MarkerStatus::malformed);
    assert(parse("0").status == MarkerStatus::out_of_range && parse("4").status == MarkerStatus::out_of_range);
    assert(parse("3601").status == MarkerStatus::out_of_range && parse("42949672960000").status == MarkerStatus::out_of_range);
    assert(parse("00000000000000005").status == MarkerStatus::too_long);
    const char embedded_nul[] = {'1','0','\0'};
    assert(parse_marker(embedded_nul, sizeof embedded_nul).status == MarkerStatus::malformed);

    fake = {}; fake.open_error = ENOENT;
    auto result = read_fake();
    assert(result.status == MarkerStatus::absent && !result.period && !fake.reads && !fake.closes);
    fake = {}; fake.open_error = EACCES; result = read_fake();
    assert(result.status == MarkerStatus::open_error && result.open_errno == EACCES && !fake.closes);
    fake = {}; result = read_fake();
    assert(result.status == MarkerStatus::valid && result.period == 10 && fake.reads == 1 && fake.closes == 1);
    fake = {}; fake.text = "bad"; result = read_fake();
    assert(result.status == MarkerStatus::malformed && !result.period && fake.closes == 1);
    fake = {}; fake.text = "3601"; result = read_fake();
    assert(result.status == MarkerStatus::out_of_range && !result.period);
    fake = {}; fake.text = "12345678901234567"; result = read_fake();
    assert(result.status == MarkerStatus::too_long && !result.period);
    fake = {}; fake.read_failed = true; fake.read_error = EIO; result = read_fake();
    assert(result.status == MarkerStatus::read_error && result.read_failed && result.read_errno == EIO && !result.period && fake.closes == 1);
    fake = {}; fake.close_failed = true; fake.close_error = EBADF; result = read_fake();
    assert(result.status == MarkerStatus::close_error && result.close_failed && result.close_errno == EBADF && !result.period);
    fake = {}; fake.read_failed = fake.close_failed = true; fake.read_error = EIO; fake.close_error = EBADF; result = read_fake();
    assert(result.status == MarkerStatus::read_error && result.read_failed && result.close_failed);
    assert(result.read_errno == EIO && result.close_errno == EBADF && !result.period);
    fake = {}; fake.read_failed = true; result = read_fake();
    assert(result.status == MarkerStatus::read_error && result.read_errno == 0 && !result.period);
    assert(eligible(10, true, true));
    assert(!eligible(10, false, true) && !eligible(10, true, false) && !eligible(0, true, true));
    assert(fixed_60_period(1.0 / 60.0) && !fixed_60_period(1.0 / 40.0));
    assert(!fixed_60_period(0) && !fixed_60_period(std::numeric_limits<double>::quiet_NaN()));

    Phase p; p.period_ns = 5 * ns_per_second;
    assert(p.update(123) && p.on);
    assert(!p.update(123 + p.period_ns - 1) && p.on);
    assert(p.update(123 + p.period_ns) && !p.on);
    // A long gap starts one new phase, not parity-based skipped phases.
    assert(p.update(123 + 100 * p.period_ns) && p.on);
    assert(p.update(1) && p.on && p.start_ns == 1); // rollback while on
    assert(p.update(1 + p.period_ns) && !p.on);
    assert(p.update(0) && p.on); // rollback while off
    Phase near_max; near_max.period_ns = 5 * ns_per_second;
    assert(near_max.update(UINT64_MAX - near_max.period_ns));
    assert(near_max.update(UINT64_MAX) && !near_max.on);
    assert(near_max.update(0) && near_max.on);

    IdRange ids;
    assert(!ids.contains(1));
    ids.add(12); ids.add(14);
    assert(!ids.contains(11) && ids.contains(12) && ids.contains(14) && !ids.contains(15));
    ids.reset(); ids.add(15);
    assert(!ids.contains(14) && ids.contains(15));
    ids.add(UINT32_MAX); ids.add(1);
    assert(!ids.contains(UINT32_MAX) && ids.contains(1));
}
