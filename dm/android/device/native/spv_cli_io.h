// Shared helpers for the minimal spirv-opt / spirv-val command-line tools.
#pragma once

#include <spirv-tools/libspirv.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace spvcli {

// Same shape as the upstream CLI consumer, but every level goes to stderr so
// stdout stays empty on success.
inline void Consumer(spv_message_level_t level, const char*, const spv_position_t& position, const char* message) {
    const char* tag = nullptr;
    switch (level) {
        case SPV_MSG_FATAL:
        case SPV_MSG_INTERNAL_ERROR:
        case SPV_MSG_ERROR: tag = "error"; break;
        case SPV_MSG_WARNING: tag = "warning"; break;
        case SPV_MSG_INFO: tag = "info"; break;
        default: return;
    }
    std::fprintf(stderr, "%s: line %zu: %s\n", tag, position.index, message);
}

inline bool ReadBinaryFile(const char* path, std::vector<uint32_t>* words) {
    if (!path) {
        std::fprintf(stderr, "error: no input file specified\n");
        return false;
    }
    FILE* f = std::strcmp(path, "-") == 0 ? stdin : std::fopen(path, "rb");
    if (!f) {
        std::fprintf(stderr, "error: file does not exist '%s'\n", path);
        return false;
    }
    std::vector<uint8_t> bytes;
    uint8_t buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) bytes.insert(bytes.end(), buf, buf + n);
    bool failed = std::ferror(f) != 0;
    if (f != stdin) std::fclose(f);
    if (failed) {
        std::fprintf(stderr, "error: failed to read input file: '%s'\n", path);
        return false;
    }
    if (bytes.size() % 4 != 0) {
        std::fprintf(stderr, "error: file size should be a multiple of 4; file '%s' corrupt\n", path);
        return false;
    }
    words->resize(bytes.size() / 4);
    if (!bytes.empty()) std::memcpy(words->data(), bytes.data(), bytes.size());
    return true;
}

}  // namespace spvcli
