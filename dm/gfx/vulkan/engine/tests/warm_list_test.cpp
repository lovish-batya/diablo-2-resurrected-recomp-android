#include "../xbg_warm_list.h"

#include <algorithm>
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <string>
#include <unistd.h>

#ifdef NDEBUG
#error Tests require assertions
#endif

using namespace xbg_warm_list;
using Bytes = std::vector<uint8_t>;
static void put(Bytes &b, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8*i)));
}
static Bytes record(char key, uint32_t word) {
    Bytes b;
    put(b, 0x57504c58); put(b, 1); put(b, 16);
    b.insert(b.end(), 16, uint8_t(key));
    put(b, 3); put(b, 1); put(b, word); put(b, 3);
    return b;
}
static Bytes join(Bytes a, const Bytes &b) { a.insert(a.end(), b.begin(), b.end()); return a; }
static void save(const std::string &p, const Bytes &b) {
    std::ofstream out(p, std::ios::binary);
    out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
    out.close(); assert(out);
}
static Bytes load(const std::string &p) {
    std::ifstream in(p, std::ios::binary); assert(in);
    return Bytes(std::istreambuf_iterator<char>(in), {});
}
static bool exists(const std::string &p) { return access(p.c_str(), F_OK) == 0; }

struct Faults : Io {
    enum Kind { main_file, backup, seed, directory };
    std::map<int, Kind> kinds;
    std::vector<std::string> events;
    std::string main_path, seed_path;
    bool read_error = false, read_eof = false, stat_error = false, oversized = false;
    bool backup_open_error = false, backup_write_error = false, backup_close_error = false;
    bool truncate_error = false, main_sync_error = false, backup_sync_error = false;
    bool main_close_error = false, seed_read_error = false, write_eintr = false, write_zero = false;
    bool changed_identity = false;
    int directory_sync_error = 0;
    int main_rdwr_error = 0, main_rdonly_error = 0;
    unsigned readonly_opens = 0, main_create_opens = 0, main_reads = 0, backup_opens = 0;
    ssize_t budget = -1;
    size_t max_write = std::numeric_limits<size_t>::max(), max_read = std::numeric_limits<size_t>::max();
    unsigned main_writes = 0, main_syncs = 0, backup_syncs = 0, directory_syncs = 0, truncates = 0;
    int open(const char *p, int flags, mode_t mode) override {
        assert(!(flags & O_APPEND));
        Kind k = flags & O_DIRECTORY ? directory :
                 std::string(p) == main_path ? main_file :
                 std::string(p) == seed_path ? seed : backup;
        if (k == main_file) {
            if (flags & O_CREAT) ++main_create_opens;
            if ((flags & O_ACCMODE) == O_RDWR && main_rdwr_error) {
                errno = main_rdwr_error; return -1;
            }
            if ((flags & O_ACCMODE) == O_RDONLY) {
                ++readonly_opens;
                assert((flags & O_NOFOLLOW) && (flags & O_CLOEXEC) && (flags & O_NONBLOCK));
                assert(!(flags & (O_CREAT | O_TRUNC)));
                if (main_rdonly_error) { errno = main_rdonly_error; return -1; }
            }
        }
        if (k == backup) ++backup_opens;
        if (k == backup && backup_open_error) { errno = EACCES; return -1; }
        int fd = Io::open(p, flags, mode);
        if (fd >= 0) kinds[fd] = k;
        return fd;
    }
    int close(int fd) override {
        Kind k = kinds.at(fd); kinds.erase(fd);
        int rc = Io::close(fd);
        if ((k == backup && backup_close_error) || (k == main_file && main_close_error)) {
            errno = EIO; return -1;
        }
        return rc;
    }
    int stat(int fd, struct stat *st) override {
        if (kinds.at(fd) == main_file && stat_error) { errno = EIO; return -1; }
        int rc = Io::stat(fd, st);
        if (!rc && kinds.at(fd) == main_file && oversized) st->st_size = off_t(FileLimit);
        return rc;
    }
    int path_stat(const char *p, struct stat *st) override {
        int rc = Io::path_stat(p, st);
        if (!rc && changed_identity && std::string(p) == main_path) ++st->st_ino;
        return rc;
    }
    ssize_t read(int fd, void *p, size_t n, off_t off) override {
        Kind k = kinds.at(fd);
        if (k == main_file) ++main_reads;
        if ((k == main_file && read_error) || (k == seed && seed_read_error)) { errno = EIO; return -1; }
        if (k == main_file && read_eof) return 0;
        return Io::read(fd, p, std::min(n, max_read), off);
    }
    ssize_t write(int fd, const void *p, size_t n, off_t off) override {
        Kind k = kinds.at(fd);
        if (k == backup && backup_write_error) { errno = ENOSPC; return -1; }
        if (k == main_file) {
            ++main_writes;
            if (write_eintr) { write_eintr = false; errno = EINTR; return -1; }
            if (write_zero) return 0;
            if (!budget) { errno = ENOSPC; return -1; }
            n = std::min(n, max_write);
            if (budget > 0) n = std::min(n, size_t(budget));
        }
        ssize_t rc = Io::write(fd, p, n, off);
        if (k == main_file && rc > 0 && budget > 0) budget -= rc;
        return rc;
    }
    int sync(int fd) override {
        Kind k = kinds.at(fd);
        if (k == directory) {
            ++directory_syncs; events.push_back("directory-sync");
            if (directory_sync_error) { errno = directory_sync_error; return -1; }
        } else if (k == backup) {
            ++backup_syncs; events.push_back("backup-sync");
            if (backup_sync_error) { errno = EIO; return -1; }
        } else {
            ++main_syncs; events.push_back("main-sync");
            if (main_sync_error) { errno = EIO; return -1; }
        }
        return Io::sync(fd);
    }
    int truncate(int fd, off_t n) override {
        ++truncates; events.push_back("truncate");
        if (truncate_error) { errno = EIO; return -1; }
        return Io::truncate(fd, n);
    }
};

int main(int argc, char **argv) {
    assert(argc == 2);
    unsigned serial = 0;
    auto path = [&] { return std::string(argv[1]) + "/" + std::to_string(++serial); };
    const Bytes a = record('a', 11), b = record('b', 22), c = record('c', 33);
    const Bytes healthy = join(a, b);
    assert(scan({}).valid_bytes == 0);
    auto parsed = scan(healthy);
    assert(parsed.valid_bytes == healthy.size() && parsed.records.size() == 2);
    assert(parsed.records[0].keys == std::vector<std::string>{std::string(16, 'a')});
    assert((parsed.records[1].words == std::vector<uint32_t>{1,22,3}));

    // Every byte boundary in a record, including headers/keys/count/payload.
    for (size_t cut = 1; cut < b.size(); ++cut) {
        const std::string p = path();
        const Bytes raw = join(a, Bytes(b.begin(), b.begin() + cut));
        save(p, raw);
        Faults io; io.main_path = p;
        Store s(&io); Scan loaded;
        auto result = s.start(p, "", loaded);
        assert(result.code == Result::repaired && s.writable());
        assert(loaded.valid_bytes == a.size() && loaded.records.size() == 1);
        assert(load(p) == a && load(p + ".unparsed") == raw);
        assert((io.events == std::vector<std::string>{"backup-sync","directory-sync","truncate","main-sync"}));
        Bytes pending = b;
        assert(s.flush(pending).code == Result::written && pending.empty());
        assert(load(p) == healthy);
        assert(io.main_syncs == 1 && io.directory_syncs == 1); // no hot-path fsync
        assert(!s.finish().failed());
        Store restart; Scan again;
        assert(restart.start(p, "", again).code == Result::ready);
        assert(again.records.size() == 2 && load(p + ".unparsed") == raw);
    }
    // Healthy files, including unknown payload semantics, are not rewritten.
    Bytes parseable_corruption = a; parseable_corruption.back() ^= 0x80;
    for (Bytes raw : {Bytes{}, healthy, parseable_corruption}) {
        const std::string p = path(); save(p, raw);
        struct stat before{}, after{}; assert(::stat(p.c_str(), &before) == 0);
        Faults io; io.main_path = p;
        Store s(&io); Scan loaded;
        assert(s.start(p, "", loaded).code == Result::ready);
        Bytes empty; assert(s.flush(empty).code == Result::idle);
        assert(::stat(p.c_str(), &after) == 0);
        assert(load(p) == raw && before.st_ino == after.st_ino && before.st_size == after.st_size);
#ifdef __APPLE__
        assert(before.st_mtimespec.tv_sec == after.st_mtimespec.tv_sec &&
               before.st_mtimespec.tv_nsec == after.st_mtimespec.tv_nsec);
#else
        assert(before.st_mtim.tv_sec == after.st_mtim.tv_sec &&
               before.st_mtim.tv_nsec == after.st_mtim.tv_nsec);
#endif
        assert(io.main_writes == 0 && io.truncates == 0 && io.main_syncs == 0 &&
               io.directory_syncs == 0 && !exists(p + ".unparsed"));
    }
    // Regression: the original rb loader could warm readable, non-writable lists.
    // Injection makes this reliable even when the host can bypass chmod permissions.
    for (int open_error : {EACCES, EROFS}) {
        for (unsigned kind = 0; kind < 4; ++kind) {
            const Bytes raw = kind == 0 ? healthy :
                              kind == 1 ? join(a, Bytes{1,2,3}) :
                              kind == 2 ? Bytes{9,8,7} : Bytes{};
            const std::string p = path(); save(p, raw);
            Faults io; io.main_path = p; io.main_rdwr_error = open_error;
            Store s(&io); Scan loaded;
            auto result = s.start(p, "", loaded);
            assert(result.code == Result::blocked && result.failed() && result.error == open_error);
            assert(!strcmp(result.stage, kind == 1 || kind == 2 ? "read-only-unparsed" : "read-only"));
            assert(!s.writable() && io.readonly_opens == 1);
            assert(loaded.valid_bytes == (kind == 0 ? healthy.size() : kind == 1 ? a.size() : 0));
            assert(loaded.records.size() == (kind == 0 ? 2 : kind == 1 ? 1 : 0));
            if (!loaded.records.empty())
                assert((loaded.records[0].words == std::vector<uint32_t>{1,11,3}));
            Bytes pending = b;
            assert(s.flush(pending).code == Result::blocked && pending == b);
            assert(io.main_create_opens == 0 && io.backup_opens == 0 &&
                   io.main_writes == 0 && io.truncates == 0 && io.main_syncs == 0 &&
                   io.backup_syncs == 0 && io.directory_syncs == 0);
            assert(load(p) == raw && !exists(p + ".unparsed"));
            assert(!s.finish().failed());
        }
        // Successful O_RDONLY open does not excuse read/stat/size/identity errors.
        for (unsigned fault = 0; fault < 5; ++fault) {
            const std::string p = path(); save(p, healthy);
            Faults io; io.main_path = p; io.main_rdwr_error = open_error;
            io.read_error = fault == 0; io.read_eof = fault == 1;
            io.stat_error = fault == 2; io.oversized = fault == 3;
            io.changed_identity = fault == 4;
            Store s(&io); Scan loaded;
            auto result = s.start(p, "", loaded);
            const char *stages[] = {"read","read","stat","size-limit","read-identity"};
            assert(result.code == Result::blocked && !strcmp(result.stage, stages[fault]));
            assert(result.error == (fault == 3 ? EFBIG : fault == 4 ? ESTALE : EIO));
            assert(loaded.records.empty() && loaded.valid_bytes == 0 && !s.writable());
            assert(io.readonly_opens == 1 && io.main_create_opens == 0 && io.backup_opens == 0 &&
                   io.main_writes == 0 && io.truncates == 0 && io.main_syncs == 0);
            assert(load(p) == healthy && !exists(p + ".unparsed"));
        }
    }
    // A failed fallback never turns into permission to create or seed.
    for (int fallback_error : {ENOENT, EIO}) {
        const std::string p = path(); save(p, healthy);
        Faults io; io.main_path = p; io.main_rdwr_error = EACCES; io.main_rdonly_error = fallback_error;
        Store s(&io); Scan loaded;
        auto result = s.start(p, p + ".seed", loaded);
        assert(result.code == Result::blocked && !strcmp(result.stage, "read-only-open"));
        assert(result.error == fallback_error && loaded.records.empty() && !s.writable());
        assert(io.readonly_opens == 1 && io.main_create_opens == 0 && io.main_reads == 0);
        assert(load(p) == healthy && !exists(p + ".unparsed"));
    }
    // Neither arbitrary open errors nor symlinks bypass the normal protections.
    {
        const std::string p = path(); save(p, healthy);
        Faults io; io.main_path = p; io.main_rdwr_error = EIO;
        Store s(&io); Scan loaded;
        auto result = s.start(p, "", loaded);
        assert(result.code == Result::blocked && result.error == EIO && io.readonly_opens == 0);
        assert(loaded.records.empty() && load(p) == healthy);
    }
    {
        const std::string p = path(), target = p + ".target"; save(target, healthy);
        assert(symlink(target.c_str(), p.c_str()) == 0);
        Faults io; io.main_path = p; io.main_rdwr_error = EACCES;
        Store s(&io); Scan loaded;
        auto result = s.start(p, "", loaded);
        assert(result.code == Result::blocked && result.error == ELOOP);
        assert(io.readonly_opens == 1 && loaded.records.empty() && io.main_reads == 0);
        assert(load(target) == healthy && !exists(p + ".unparsed"));
    }
    // Keep writer exclusion in both directions, including on an O_RDONLY fd.
    {
        const std::string p = path(); save(p, healthy);
        Store writer; Scan loaded;
        assert(writer.start(p, "", loaded).code == Result::ready);
        {
            Faults io; io.main_path = p; io.main_rdwr_error = EROFS;
            Store reader(&io);
            auto result = reader.start(p, "", loaded);
            assert(result.code == Result::blocked && !strcmp(result.stage, "lock"));
            assert(loaded.records.empty() && io.readonly_opens == 1 && io.main_reads == 0);
        }
        assert(!writer.finish().failed());
        Faults io; io.main_path = p; io.main_rdwr_error = EACCES;
        Store reader(&io);
        auto result = reader.start(p, "", loaded);
        assert(!strcmp(result.stage, "read-only") && loaded.records.size() == 2);
        Store excluded_writer;
        result = excluded_writer.start(p, "", loaded);
        assert(result.code == Result::blocked && !strcmp(result.stage, "lock"));
        assert(loaded.records.empty() && load(p) == healthy);
    }
    // Framing errors are preserved, not reinterpreted or scanned past.
    for (unsigned kind = 0; kind < 4; ++kind) {
        Bytes bad = b;
        if (kind == 0) bad[0] ^= 1;
        if (kind == 1) bad[4] = 6;
        if (kind == 2) { bad[8] = 1; bad[9] = 1; } // key length 257
        if (kind == 3) { bad[28] = 1; bad[29] = 16; } // word count 4097
        const Bytes raw = join(a, join(bad, c));
        assert(scan(raw).valid_bytes == a.size());
        const std::string p = path(); save(p, raw);
        Store s; Scan loaded;
        assert(s.start(p, "", loaded).code == Result::repaired);
        assert(load(p) == a && load(p + ".unparsed") == raw);
    }
    // Partial write + ENOSPC, later records, repeated failures, identical retries.
    const Bytes batch = join(b, c), newer = record('d', 44);
    for (size_t cut = 0; cut < batch.size(); ++cut) {
        const std::string p = path(); save(p, a);
        Faults io; io.main_path = p;
        Store s(&io); Scan loaded; assert(s.start(p, "", loaded).code == Result::ready);
        io.budget = ssize_t(cut);
        Bytes pending = batch;
        assert(s.flush(pending).code == Result::retry && pending.empty());
        assert(s.in_flight_bytes() == batch.size());
        assert(load(p) == join(a, Bytes(batch.begin(), batch.begin() + cut)));
        pending = newer;
        assert(s.flush(pending).code == Result::retry && pending == newer);
        io.budget = -1; io.max_write = 3; io.max_read = 2; io.write_eintr = true;
        assert(s.flush(pending).code == Result::written && pending == newer);
        assert(load(p) == join(a, batch)); // no duplicate complete records or newer interleaving
        assert(s.flush(pending).code == Result::written && pending.empty());
        assert(load(p) == join(join(a, batch), newer));
        assert(io.main_syncs == 0 && io.directory_syncs == 0);
    }
    // Read/stat/oversize failures must not become empty successful loads.
    for (unsigned fault = 0; fault < 4; ++fault) {
        const std::string p = path(); save(p, healthy);
        Faults io; io.main_path = p;
        io.read_error = fault == 0; io.read_eof = fault == 1;
        io.stat_error = fault == 2; io.oversized = fault == 3;
        Store s(&io); Scan loaded;
        assert(s.start(p, "", loaded).code == Result::blocked && !s.writable());
        assert(loaded.records.empty() && load(p) == healthy && io.truncates == 0);
        assert(!exists(p + ".unparsed"));
    }
    // Failure at every preservation/repair barrier never reports success.
    for (unsigned fault = 0; fault < 8; ++fault) {
        const std::string p = path(); const Bytes raw = join(a, Bytes{1,2,3}); save(p, raw);
        Faults io; io.main_path = p;
        io.backup_open_error = fault == 0; io.backup_write_error = fault == 1;
        io.backup_sync_error = fault == 2; io.backup_close_error = fault == 3;
        io.directory_sync_error = fault == 4 ? EIO : fault == 5 ? EINVAL : 0;
        io.truncate_error = fault == 6; io.main_sync_error = fault == 7;
        Store s(&io); Scan loaded;
        auto result = s.start(p, "", loaded);
        assert(result.code == Result::blocked && result.error && !s.writable());
        assert(loaded.valid_bytes == a.size() && loaded.records.size() == 1);
        assert(load(p) == (fault == 7 ? a : raw));
        if (fault >= 2) assert(load(p + ".unparsed") == raw);
        Bytes pending = b;
        assert(s.flush(pending).code == Result::blocked && pending == b);
    }
    // Existing evidence is never overwritten, even for an all-unknown file.
    {
        const std::string p = path(); const Bytes raw{1,2,3}; save(p, raw);
        Store s; Scan loaded;
        assert(s.start(p, "", loaded).code == Result::repaired);
        assert(loaded.records.empty() && load(p).empty() && load(p + ".unparsed") == raw);
        Bytes pending = a;
        assert(s.flush(pending).code == Result::written && load(p) == a);
    }
    {
        const std::string p = path(); const Bytes raw{1,2,3}, evidence{4,5,6};
        save(p, raw); save(p + ".unparsed", evidence);
        Store s; Scan loaded; auto r = s.start(p, "", loaded);
        assert(r.code == Result::blocked && r.error == EEXIST);
        assert(load(p) == raw && load(p + ".unparsed") == evidence);
    }
    // An observed tail that is not our frozen batch is preserved, not overwritten.
    {
        const std::string p = path(); save(p, a);
        Faults io; io.main_path = p; Store s(&io); Scan loaded;
        assert(s.start(p, "", loaded).code == Result::ready);
        Bytes pending = b; io.budget = 3;
        assert(s.flush(pending).code == Result::retry);
        Bytes unexpected = join(a, Bytes{9,9,9}); save(p, unexpected);
        io.budget = -1;
        assert(s.flush(pending).code == Result::blocked && !s.writable());
        assert(load(p) == unexpected);
    }
    // A retry-read failure also preserves the partial file and blocks writes.
    {
        const std::string p = path(); save(p, a);
        Faults io; io.main_path = p; Store s(&io); Scan loaded;
        assert(s.start(p, "", loaded).code == Result::ready);
        Bytes pending = b; io.budget = 7;
        assert(s.flush(pending).code == Result::retry);
        const Bytes partial = load(p);
        io.read_error = true; io.budget = -1;
        auto result = s.flush(pending);
        assert(result.code == Result::blocked && !strcmp(result.stage, "retry-read"));
        assert(load(p) == partial && !s.writable());
    }
    // A restart after a failed partial batch uses the same production recovery.
    {
        const std::string p = path(); save(p, a);
        Faults io; io.main_path = p;
        {
            Store s(&io); Scan loaded; assert(s.start(p, "", loaded).code == Result::ready);
            Bytes pending = b; io.budget = 7; assert(s.flush(pending).code == Result::retry);
        }
        const Bytes torn = load(p);
        Store restart; Scan loaded;
        assert(restart.start(p, "", loaded).code == Result::repaired);
        assert(load(p) == a && load(p + ".unparsed") == torn);
    }
    // Cooperating writer exclusion, replaced path, zero-write and close errors.
    {
        const std::string p = path(); save(p, a);
        Store first, second; Scan loaded;
        assert(first.start(p, "", loaded).code == Result::ready);
        assert(second.start(p, "", loaded).code == Result::blocked);
        const std::string moved = p + ".old"; assert(rename(p.c_str(), moved.c_str()) == 0);
        save(p, c); Bytes pending = b;
        assert(first.flush(pending).code == Result::blocked);
        assert(load(p) == c && load(moved) == a);
    }
    {
        const std::string p = path(); save(p, a);
        Faults io; io.main_path = p; Store s(&io); Scan loaded;
        assert(s.start(p, "", loaded).code == Result::ready);
        io.write_zero = true; Bytes pending = b;
        assert(s.flush(pending).code == Result::blocked && load(p) == a);
        io.main_close_error = true;
        assert(s.finish().code == Result::blocked);
    }
    // Missing-file seed path: validate before create, retry partial writes safely.
    {
        const std::string p = path(), seed = p + ".seed"; save(seed, healthy);
        Faults io; io.main_path = p; io.seed_path = seed; io.seed_read_error = true;
        Store s(&io); Scan loaded;
        assert(s.start(p, seed, loaded).code == Result::blocked && !exists(p));
        assert(!s.finish().failed());
        io.seed_read_error = false; io.budget = 7;
        assert(s.start(p, seed, loaded).code == Result::retry);
        assert(loaded.records.size() == 2);
        Bytes pending = c; io.budget = -1;
        assert(s.flush(pending).code == Result::written && pending == c);
        assert(s.flush(pending).code == Result::written && load(p) == join(healthy, c));
        assert(load(seed) == healthy && io.main_syncs == 0);
    }
    {
        const std::string p = path(), seed = p + ".seed"; save(seed, Bytes{1,2,3});
        Store s; Scan loaded;
        assert(s.start(p, seed, loaded).code == Result::blocked && !exists(p));
    }
    std::puts("PASS production warm-list scanner/store: torn records, preserved evidence, retry ordering, read/repair failures, read-only warming, healthy no-op, seed, exclusion, no runtime fsync");
}
