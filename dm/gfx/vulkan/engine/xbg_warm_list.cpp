#include "xbg_warm_list.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <new>
#include <string_view>
#include <sys/file.h>
#include <unordered_set>
#include <unistd.h>

namespace xbg_warm_list {
Scan scan(const std::vector<uint8_t> &b) {
    Scan out;
    size_t i = 0;
    size_t retained_bytes = 0;
    // Views live only during this call, into the immutable raw file. Exact
    // word-byte equality (not shader keys or hash-only equality) keeps the first
    // record, without allocating anything for each duplicate.
    std::unordered_set<std::string_view> seen;
    auto word_at = [&](size_t at) {
        return uint32_t(b[at]) | uint32_t(b[at+1]) << 8 |
               uint32_t(b[at+2]) << 16 | uint32_t(b[at+3]) << 24;
    };
    auto get = [&](uint32_t &v) {
        if (b.size() - i < 4) return false;
        v = word_at(i);
        i += 4;
        return true;
    };
    while (i < b.size()) {
        uint32_t magic, stages, count;
        if (!get(magic) || magic != 0x57504c58 || !get(stages) || stages > 5) break;
        struct KeySpan { size_t offset, size; } keys[5];
        bool good = true;
        size_t record_bytes = sizeof(Record) + size_t(stages) * sizeof(std::string);
        for (uint32_t s = 0; s < stages; ++s) {
            uint32_t len;
            if (!get(len) || len > 256 || len > b.size() - i) { good = false; break; }
            keys[s] = {i, len};
            record_bytes += len + 1;
            i += len;
        }
        if (!good || !get(count) || count > MaxWords || count > (b.size() - i) / 4) break;
        const size_t words_offset = i, word_bytes = size_t(count) * 4;
        const std::string_view words(reinterpret_cast<const char *>(b.data() + i), word_bytes);
        i += word_bytes;
        // Framing advances for EVERY complete record, independently of dedup or
        // retention budgets. In particular, duplicates are not corrupt tails.
        out.valid_bytes = i;
        ++out.framed_records;
        if (out.error) continue;
        if (seen.find(words) != seen.end()) continue;
        record_bytes += word_bytes;
        if (out.records.size() == MaxRetainedRecords ||
            record_bytes > MaxRetainedBytes - retained_bytes) {
            out.error = EFBIG;
            continue;
        }
        try {
            Record r;
            r.keys.reserve(stages);
            for (uint32_t s = 0; s < stages; ++s)
                r.keys.emplace_back(reinterpret_cast<const char *>(b.data() + keys[s].offset), keys[s].size);
            r.words.resize(count);
            for (uint32_t w = 0; w < count; ++w) r.words[w] = word_at(words_offset + size_t(w) * 4);
            out.records.push_back(std::move(r));
            seen.insert(words);
            retained_bytes += record_bytes;
        } catch (const std::bad_alloc &) {
            // Still finish the framing walk without further materialization.
            out.error = ENOMEM;
        }
    }
    return out;
}

int Io::open(const char *p, int f, mode_t m) { return ::open(p, f, m); }
int Io::close(int fd) { return ::close(fd); }
int Io::stat(int fd, struct stat *s) { return ::fstat(fd, s); }
int Io::path_stat(const char *p, struct stat *s) { return ::lstat(p, s); }
int Io::lock(int fd) { return ::flock(fd, LOCK_EX | LOCK_NB); }
ssize_t Io::read(int fd, void *p, size_t n, off_t o) { return ::pread(fd, p, n, o); }
ssize_t Io::write(int fd, const void *p, size_t n, off_t o) { return ::pwrite(fd, p, n, o); }
int Io::sync(int fd) { return ::fsync(fd); }
int Io::truncate(int fd, off_t n) { return ::ftruncate(fd, n); }

Store::Store(Io *io) : io_(io ? *io : defaults_) {}
Store::~Store() { if (fd_ >= 0) io_.close(fd_); }
Result Store::fail(const char *stage, int error, bool retryable) {
    if (!retryable) writable_ = false;
    return {retryable ? Result::retry : Result::blocked, stage, error};
}
bool Store::read_all(int fd, std::vector<uint8_t> &b, size_t n) {
    try { b.resize(n); }
    catch (const std::bad_alloc &) { errno = ENOMEM; return false; }
    size_t done = 0;
    while (done < n) {
        ssize_t got = io_.read(fd, b.data() + done, n - done, off_t(done));
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) { if (!got) errno = EIO; return false; }
        done += size_t(got);
    }
    return true;
}
bool Store::write_all(int fd, const uint8_t *b, size_t n, size_t offset) {
    size_t done = 0;
    while (done < n) {
        ssize_t put = io_.write(fd, b + done, n - done, off_t(offset + done));
        if (put < 0 && errno == EINTR) continue;
        if (put <= 0) { if (!put) errno = EIO; return false; }
        done += size_t(put);
    }
    return true;
}
bool Store::identity(struct stat &st) {
    struct stat named{};
    if (io_.stat(fd_, &st) || io_.path_stat(path_.c_str(), &named)) return false;
    if (!S_ISREG(st.st_mode) || !S_ISREG(named.st_mode) ||
        st.st_dev != dev_ || st.st_ino != ino_ ||
        named.st_dev != dev_ || named.st_ino != ino_) { errno = ESTALE; return false; }
    return true;
}
bool Store::sync_directory() {
    const size_t slash = path_.find_last_of('/');
    const std::string dir = slash == std::string::npos ? "." :
                            slash == 0 ? "/" : path_.substr(0, slash);
    int fd = io_.open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
    if (fd < 0) return false;
    int rc = io_.sync(fd), error = errno;
    if (io_.close(fd) && !rc) { rc = -1; error = errno; }
    errno = error;
    return rc == 0;
}
Result Store::start(const std::string &path, const std::string &seed, Scan &loaded) {
    // Explicit finish by the caller surfaces close errors; never reuse stale state.
    if (fd_ >= 0) return fail("already-open", EBUSY);
    loaded = {};
    batch_.clear(); end_ = 0; writable_ = false; retrying_ = false; path_ = path;
    std::vector<uint8_t> seed_bytes;
    Scan seed_records;
    fd_ = io_.open(path.c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0);
    int write_disabled_error = 0;
    if (fd_ < 0 && (errno == EACCES || errno == EROFS)) {
        write_disabled_error = errno;
        fd_ = io_.open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0);
        // A failed fallback is not evidence that creating/seeding is permitted.
        if (fd_ < 0) return fail("read-only-open", errno);
    }
    bool created = false;
    if (fd_ < 0 && errno == ENOENT) {
        // Validate an optional seed before creating anything at the live path.
        if (!seed.empty()) {
            int in = io_.open(seed.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0);
            if (in < 0) {
                if (errno != ENOENT) return fail("seed-open", errno);
            } else {
                struct stat ss{};
                bool ok = io_.stat(in, &ss) == 0;
                int error = errno;
                if (ok && (!S_ISREG(ss.st_mode) || ss.st_size < 0 || uint64_t(ss.st_size) >= FileLimit)) {
                    ok = false; error = EFBIG;
                }
                if (ok && !read_all(in, seed_bytes, size_t(ss.st_size))) { ok = false; error = errno; }
                if (io_.close(in) && ok) { ok = false; error = errno; }
                if (!ok) return fail("seed-read-close", error);
                seed_records = scan(seed_bytes);
                if (seed_records.error) return fail("seed-scan-materialize", seed_records.error);
                if (seed_records.valid_bytes != seed_bytes.size()) return fail("seed-framing", EINVAL);
            }
        }
        fd_ = io_.open(path.c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
        created = fd_ >= 0;
    }
    if (fd_ < 0) return fail("open", errno);
    if (io_.lock(fd_)) return fail("lock", errno);
    struct stat st{};
    if (io_.stat(fd_, &st)) return fail("stat", errno);
    dev_ = st.st_dev; ino_ = st.st_ino;
    if (!S_ISREG(st.st_mode)) return fail("not-regular", EINVAL);
    if (st.st_size < 0 || uint64_t(st.st_size) >= FileLimit) return fail("size-limit", EFBIG);
    std::vector<uint8_t> raw;
    if (!read_all(fd_, raw, size_t(st.st_size))) return fail("read", errno);
    struct stat after{};
    if (!identity(after)) return fail("read-identity", errno);
    if (after.st_size != st.st_size) return fail("changed-during-read", ESTALE);
    loaded = scan(raw);
    end_ = loaded.valid_bytes;
    if (loaded.error) return fail("scan-materialize", loaded.error);
    // Keep the original loader's read-only warming, but never repair or append.
    // blocked is a persistence diagnostic; callers still consume loaded records.
    if (write_disabled_error)
        return fail(end_ == raw.size() ? "read-only" : "read-only-unparsed", write_disabled_error);
    if (loaded.valid_bytes != raw.size()) {
        // A bounded, exclusive evidence slot. Never overwrite an earlier incident.
        // The source is not touched until the entire original AND its name sync.
        const std::string backup = path + ".unparsed";
        int copy = io_.open(backup.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (copy < 0) return fail("preserve-open", errno);
        bool ok = write_all(copy, raw.data(), raw.size(), 0);
        int error = errno;
        if (ok && io_.sync(copy)) { ok = false; error = errno; }
        if (io_.close(copy) && ok) { ok = false; error = errno; }
        if (!ok) return fail("preserve-write-sync-close", error);
        if (!sync_directory()) return fail("preserve-directory-sync", errno);
        if (!identity(after)) return fail("repair-identity", errno);
        if (after.st_size != st.st_size) return fail("changed-before-repair", ESTALE);
        if (io_.truncate(fd_, off_t(end_))) return fail("repair-truncate", errno);
        // Startup only. On failure evidence remains intact; no runtime appends.
        if (io_.sync(fd_)) return fail("repair-sync", errno);
        writable_ = true;
        return {Result::repaired, "repaired-preserved", 0, raw.size(), end_};
    }
    writable_ = true;
    if (created && !seed_bytes.empty()) {
        // A short seed write uses the same immutable retry batch as recording.
        loaded = std::move(seed_records);
        Result result = flush(seed_bytes);
        if (result.failed()) return result;
    }
    return {Result::ready, "ready", 0, end_, end_};
}
Result Store::flush(std::vector<uint8_t> &pending) {
    if (!writable_) return fail("disabled", EROFS);
    if (batch_.empty()) {
        if (pending.empty()) return {};
        if (pending.size() >= FileLimit - end_) return fail("size-limit", EFBIG);
        batch_.swap(pending); // immutable across failure, independent of newer records
    }
    struct stat st{};
    if (!identity(st)) return fail("write-identity", errno);
    if (st.st_size < off_t(end_) || uint64_t(st.st_size) > end_ + batch_.size() ||
        (!retrying_ && st.st_size != off_t(end_))) return fail("write-size", ESTALE);
    if (retrying_) {
        // Preserve unexplained content instead of overwriting it as "our retry".
        const size_t tail = size_t(st.st_size) - end_;
        uint8_t check[4096];
        size_t done = 0;
        while (done < tail) {
            const size_t n = std::min(sizeof check, tail - done);
            ssize_t got = io_.read(fd_, check, n, off_t(end_ + done));
            if (got < 0 && errno == EINTR) continue;
            if (got <= 0) return fail("retry-read", got ? errno : EIO);
            if (memcmp(check, batch_.data() + done, size_t(got))) return fail("retry-content", ESTALE);
            done += size_t(got);
        }
    }
    retrying_ = true;
    // NO O_APPEND, fflush or fsync here. A completed batch means kernel-written,
    // not power-loss durable; this intentionally preserves normal write policy.
    if (!write_all(fd_, batch_.data(), batch_.size(), end_)) {
        const int error = errno;
        return fail("write", error, error == ENOSPC || error == EDQUOT || error == EAGAIN);
    }
    end_ += batch_.size(); batch_.clear(); retrying_ = false;
    return {Result::written, "written-not-synced", 0, end_, end_};
}
Result Store::finish() {
    writable_ = false;
    int fd = fd_; fd_ = -1;
    const size_t abandoned = batch_.size();
    batch_.clear(); retrying_ = false;
    if (fd >= 0 && io_.close(fd)) return {Result::blocked, "close", errno, abandoned, 0};
    if (abandoned) return {Result::blocked, "unwritten-batch", ECANCELED, abandoned, 0};
    return {};
}
} // namespace xbg_warm_list
