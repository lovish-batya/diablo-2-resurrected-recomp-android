#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <sys/types.h>

// Graphics warm-list framing only. No Vulkan, shader semantics or format change.
namespace xbg_warm_list {
constexpr size_t FileLimit = size_t(64) << 20; // exclusive, matching the old loader
constexpr uint32_t MaxWords = 4096;
// Optional startup materialization, not on-disk framing limits. Resource
// exhaustion must never be treated as permission to truncate a valid file.
constexpr size_t MaxRetainedRecords = 65536;
constexpr size_t MaxRetainedBytes = FileLimit;
struct Record {
    std::vector<std::string> keys;
    std::vector<uint32_t> words;
};
struct Scan {
    size_t valid_bytes = 0;
    size_t framed_records = 0;
    int error = 0; // EFBIG/ENOMEM: materialization failed, not a corrupt suffix
    std::vector<Record> records;
};
Scan scan(const std::vector<uint8_t> &bytes);

// Virtual only at filesystem boundaries, so fault tests exercise production code.
struct Io {
    virtual ~Io() = default;
    virtual int open(const char *path, int flags, mode_t mode);
    virtual int close(int fd);
    virtual int stat(int fd, struct stat *out);
    virtual int path_stat(const char *path, struct stat *out);
    virtual int lock(int fd);
    virtual ssize_t read(int fd, void *data, size_t size, off_t offset);
    virtual ssize_t write(int fd, const void *data, size_t size, off_t offset);
    virtual int sync(int fd);
    virtual int truncate(int fd, off_t size);
};
struct Result {
    enum Code { idle, ready, repaired, written, retry, blocked } code = idle;
    const char *stage = "idle";
    int error = 0;
    size_t original_bytes = 0, valid_bytes = 0;
    bool failed() const { return code == retry || code == blocked; }
};

// All calls belong to the existing graphics executor/mutex. flock excludes a
// second cooperating writer; the live inode is never renamed by this helper.
class Store {
public:
    explicit Store(Io *io = nullptr);
    ~Store();
    Store(const Store &) = delete;
    Store &operator=(const Store &) = delete;
    Result start(const std::string &path, const std::string &seed, Scan &loaded);
    Result flush(std::vector<uint8_t> &pending);
    Result finish();
    bool writable() const { return writable_; }
    size_t in_flight_bytes() const { return batch_.size(); }
private:
    Io defaults_;
    Io &io_;
    std::string path_;
    int fd_ = -1;
    dev_t dev_ = 0;
    ino_t ino_ = 0;
    size_t end_ = 0;
    bool writable_ = false, retrying_ = false;
    std::vector<uint8_t> batch_;
    Result fail(const char *stage, int error, bool retryable = false);
    bool read_all(int fd, std::vector<uint8_t> &bytes, size_t size);
    bool write_all(int fd, const uint8_t *bytes, size_t size, size_t offset);
    bool identity(struct stat &st);
    bool sync_directory();
};
} // namespace xbg_warm_list
