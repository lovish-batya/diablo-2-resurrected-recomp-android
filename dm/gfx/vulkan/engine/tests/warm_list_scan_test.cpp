#include "../xbg_warm_list.h"

#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <set>
#include <unistd.h>

#ifdef NDEBUG
#error Tests require assertions
#endif

// Single-threaded allocation instrumentation, enabled only around scan().
// Input/fixture allocation is deliberately excluded from the measurement.
static bool tracking = false;
static size_t allocation_calls = 0, allocation_bytes = 0, fail_call = 0;
void *operator new(size_t size) {
    if (tracking) {
        ++allocation_calls;
        if (fail_call && allocation_calls == fail_call) throw std::bad_alloc();
        allocation_bytes += size;
    }
    if (void *p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, size_t) noexcept { std::free(p); }
void *operator new[](size_t size) { return ::operator new(size); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete[](void *p, size_t) noexcept { std::free(p); }

using namespace xbg_warm_list;
using Bytes = std::vector<uint8_t>;
// Linked from the unchanged production renderer function, extracted by runner.
extern bool depth16_as_d24;
void remap_depth24(std::vector<uint32_t> &words);

static void put(Bytes &b, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8*i)));
}
static Bytes encode(const Record &r) {
    Bytes b;
    put(b, 0x57504c58); put(b, uint32_t(r.keys.size()));
    for (const auto &key : r.keys) {
        put(b, uint32_t(key.size())); b.insert(b.end(), key.begin(), key.end());
    }
    put(b, uint32_t(r.words.size()));
    for (uint32_t word : r.words) put(b, word);
    return b;
}
static void append(Bytes &a, const Bytes &b) { a.insert(a.end(), b.begin(), b.end()); }
static void save(const std::string &p, const Bytes &b) {
    std::ofstream out(p, std::ios::binary);
    out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
    out.close(); assert(out);
}
static Bytes load(const std::string &p) {
    std::ifstream in(p, std::ios::binary); assert(in);
    return Bytes(std::istreambuf_iterator<char>(in), {});
}
static std::vector<Record> normalize_first(const std::vector<Record> &input, bool remap) {
    // Baseline selection operation on known fixtures, not a second file parser.
    std::vector<Record> out;
    std::set<std::vector<uint32_t>> known;
    for (Record r : input) {
        if (remap) remap_depth24(r.words);
        if (known.insert(r.words).second) out.push_back(std::move(r));
    }
    return out;
}
static std::vector<uint32_t> depth_words(uint32_t format) {
    std::vector<uint32_t> words(14, 0);
    words[0] = 1; words[2] = 11; words[4] = 1; words[6] = format;
    return words;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    // Nearly 64 MiB, 5,592,405 complete tiny records. A final size-only assertion
    // would miss "materialize all, then compact": count actual allocations too.
    {
        const Bytes tiny = encode({{}, {}});
        Bytes raw((FileLimit - 1) / tiny.size() * tiny.size());
        for (size_t i = 0; i < raw.size(); i += tiny.size())
            std::memcpy(raw.data() + i, tiny.data(), tiny.size());
        allocation_calls = allocation_bytes = 0; tracking = true;
        Scan result = scan(raw);
        tracking = false;
        assert(!result.error && result.valid_bytes == raw.size());
        assert(result.framed_records == raw.size() / tiny.size() && result.records.size() == 1);
        assert(result.records[0].keys.empty() && result.records[0].words.empty());
        assert(allocation_calls < 32 && allocation_bytes < 4096);
        std::printf("PASS near-limit duplicate scan: bytes=%zu framed=%zu retained=%zu allocations=%zu requested_bytes=%zu\n",
                    raw.size(), result.framed_records, result.records.size(), allocation_calls, allocation_bytes);
    }
    // No per-duplicate key/string/vector allocation, even with differing keys.
    const Record first{{std::string(256, 'a')}, {1,2,3}};
    const Record same_words{{std::string(256, 'b'), std::string(256, 'c')}, first.words};
    {
        Bytes raw = encode(first);
        for (unsigned i = 0; i < 1000; ++i) append(raw, encode(same_words));
        allocation_calls = allocation_bytes = 0; tracking = true;
        Scan result = scan(raw);
        tracking = false;
        assert(!result.error && result.framed_records == 1001 && result.records.size() == 1);
        assert(result.records[0].keys == first.keys && result.records[0].words == first.words);
        assert(allocation_calls < 32 && allocation_bytes < 4096);
    }
    // Inject failure at every allocation site used by one materialized record.
    {
        const Bytes raw = encode(first);
        allocation_calls = 0; tracking = true;
        Scan measured = scan(raw);
        tracking = false;
        assert(!measured.error);
        const size_t sites = allocation_calls;
        assert(sites > 0 && sites < 32);
        for (size_t site = 1; site <= sites; ++site) {
            allocation_calls = 0; fail_call = site; tracking = true;
            Scan result = scan(raw);
            tracking = false; fail_call = 0;
            assert(result.error == ENOMEM && result.valid_bytes == raw.size());
            assert(result.framed_records == 1 && result.records.size() <= 1);
        }
    }
    // Removing exact raw-word duplicates before deterministic remapping cannot
    // change the first representative selected AFTER remapping. Exercise the
    // actual renderer remapper, including depth16-as-D24's X8_D24 exception.
    const Record d24{{"first-d24"}, depth_words(129)};   // D24_UNORM_S8_UINT
    const Record d32s{{"first-d32s"}, depth_words(130)}; // D32_SFLOAT_S8_UINT
    const Record x24{{"first-x24"}, depth_words(125)};   // X8_D24_UNORM_PACK32
    const Record d32{{"first-d32"}, depth_words(126)};   // D32_SFLOAT
    const Record duplicate{{"different-stage-key"}, d24.words};
    for (const auto &fixture : {std::vector<Record>{d24, duplicate, d32s, x24, d32},
                               std::vector<Record>{d32s, d24, duplicate, d32, x24}}) {
        Bytes raw;
        for (const auto &r : fixture) append(raw, encode(r));
        Scan result = scan(raw);
        assert(!result.error && result.framed_records == fixture.size() && result.records.size() == 4);
        for (bool remap : {false, true}) for (bool depth16 : {false, true}) {
            depth16_as_d24 = depth16;
            const auto baseline = normalize_first(fixture, remap);
            const auto current = normalize_first(result.records, remap);
            assert(baseline.size() == (remap ? (depth16 ? 3 : 2) : 4));
            assert(baseline.size() == current.size());
            for (size_t i = 0; i < baseline.size(); ++i)
                assert(baseline[i].keys == current[i].keys && baseline[i].words == current[i].words);
        }
    }
    const std::string root = argv[1];
    // Fail raw-buffer allocation or the first scan allocation through actual
    // Store::start. Resource errors must be logged as errors, not repaired tails.
    for (bool at_scan : {false, true}) {
        struct AllocationFault : Io {
            bool at_scan, armed = false;
            explicit AllocationFault(bool scan) : at_scan(scan) {}
            void arm() {
                if (!armed) {
                    armed = true; allocation_calls = 0; fail_call = 1; tracking = true;
                }
            }
            int stat(int fd, struct stat *st) override {
                int rc = Io::stat(fd, st);
                if (!rc && !at_scan) arm();
                return rc;
            }
            int path_stat(const char *p, struct stat *st) override {
                int rc = Io::path_stat(p, st);
                if (!rc && at_scan) arm();
                return rc;
            }
        } io(at_scan);
        const Bytes raw = encode(first);
        const std::string p = root + (at_scan ? "/scan-oom" : "/read-oom");
        save(p, raw);
        Store store(&io); Scan loaded;
        auto result = store.start(p, "", loaded);
        tracking = false; fail_call = 0;
        assert(result.code == Result::blocked && result.error == ENOMEM && !store.writable());
        assert(!std::strcmp(result.stage, at_scan ? "scan-materialize" : "read"));
        assert(at_scan ? loaded.error == ENOMEM : loaded.records.empty());
        assert(load(p) == raw && access((p + ".unparsed").c_str(), F_OK) != 0);
    }
    // Dedup MUST NOT shorten the raw append/recovery boundary or rewrite bytes.
    {
        Bytes prefix = encode(first);
        for (unsigned i = 0; i < 1000; ++i) append(prefix, encode(same_words));
        const Record second{{"second"}, {4,5,6}};
        append(prefix, encode(second));
        Bytes raw = prefix; append(raw, Bytes{1,2,3});
        const std::string p = root + "/duplicate-torn";
        save(p, raw);
        Store store; Scan loaded;
        auto result = store.start(p, "", loaded);
        assert(result.code == Result::repaired && !loaded.error);
        assert(loaded.valid_bytes == prefix.size() && loaded.records.size() == 2);
        assert(loaded.records[0].keys == first.keys);
        assert(load(p) == prefix && load(p + ".unparsed") == raw);
        Bytes pending = encode({{"third"}, {7,8,9}});
        Bytes expected = prefix; append(expected, pending);
        assert(store.flush(pending).code == Result::written);
        assert(load(p) == expected); // not compacted or appended at the unique count
    }
    // Distinct-record resource limits are NOT malformed tails. Preserve every
    // byte (also with a genuinely torn suffix), report failure and never repair.
    {
        Bytes raw;
        for (uint32_t i = 0; i <= MaxRetainedRecords; ++i) append(raw, encode({{}, {i}}));
        for (bool torn : {false, true}) {
            const std::string p = root + (torn ? "/limited-torn" : "/limited");
            if (torn) append(raw, Bytes{1,2,3});
            save(p, raw);
            Store store; Scan loaded;
            auto result = store.start(p, "", loaded);
            assert(result.code == Result::blocked && result.error == EFBIG);
            assert(!std::strcmp(result.stage, "scan-materialize") && !store.writable());
            assert(loaded.error == EFBIG && loaded.records.size() == MaxRetainedRecords);
            assert(loaded.framed_records == MaxRetainedRecords + 1);
            assert(loaded.valid_bytes == raw.size() - (torn ? 3 : 0));
            assert(load(p) == raw && access((p + ".unparsed").c_str(), F_OK) != 0);
            Bytes pending = encode(first);
            assert(store.flush(pending).code == Result::blocked && !pending.empty());
        }
        const std::string p = root + "/limited-seeded", seed = p + ".seed";
        raw.resize(raw.size() - 3); save(seed, raw);
        Store store; Scan loaded;
        auto result = store.start(p, seed, loaded);
        assert(result.code == Result::blocked && result.error == EFBIG);
        assert(!std::strcmp(result.stage, "seed-scan-materialize"));
        assert(access(p.c_str(), F_OK) != 0 && load(seed) == raw);
    }
    // The logical decoded-byte budget also bounds wide, distinct records well
    // before the record-count cap; it is not just a tiny-record object cap.
    {
        Bytes wide;
        put(wide, 0x57504c58); put(wide, 0); put(wide, MaxWords);
        wide.resize(wide.size() + size_t(MaxWords) * 4);
        const size_t count = (FileLimit - 1) / wide.size();
        Bytes raw; raw.reserve(count * wide.size());
        for (uint32_t i = 0; i < count; ++i) {
            for (unsigned byte = 0; byte < 4; ++byte) wide[12 + byte] = uint8_t(i >> (8*byte));
            append(raw, wide);
        }
        Scan result = scan(raw);
        assert(result.error == EFBIG && result.valid_bytes == raw.size() && result.framed_records == count);
        assert(result.records.size() == MaxRetainedBytes / (sizeof(Record) + size_t(MaxWords) * 4));
        assert(result.records.size() < result.framed_records && result.records.size() < MaxRetainedRecords);
    }
    std::puts("PASS production scanner allocation bounds, allocation failures, first-word representative with actual depth remap, duplicate recovery and resource-error preservation");
}
