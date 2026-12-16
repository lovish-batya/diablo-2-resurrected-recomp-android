// Synthetic-only integration harness. Links the real renderer and NVN replay
// entry points; it must never be pointed at game data. Each mode is a separate
// process because capture is configured before the first submission.
#include "../xbg_game_internal.h"
#include <vulkan/vulkan.h>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>
#include <unistd.h>

// Host hooks used by the engine's null texture and command-cloning code.
// The harness submits its own complete command list and must not clone it.
extern "C" uint64_t nvn_new_serial(void) {
    static std::atomic<uint64_t> next{1};
    return next.fetch_add(1);
}
extern "C" void xbg_record_command(cmd_t *, const void *, uint32_t) {
    std::fputs("Unexpected command clone\n", stderr);
    std::abort();
}
static std::atomic<unsigned> validation_errors{0};
static VKAPI_ATTR VkBool32 VKAPI_CALL validation_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
        VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT *data, void *) {
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        ++validation_errors;
        std::fprintf(stderr, "VALIDATION ERROR: %s\n", data->pMessage);
    }
    return VK_FALSE;
}

static void check(VkResult result, const char *what) {
    if (result != VK_SUCCESS) {
        std::fprintf(stderr, "%s: VkResult=%d\n", what, int(result));
        std::exit(2);
    }
}

static std::vector<uint8_t> read_file(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "Cannot read synthetic fixture %s\n", path.c_str());
        std::exit(2);
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

static std::vector<uint8_t> control(const std::string &dir, const char *name) {
    auto bytes = read_file(dir + "/" + name + ".control");
    const std::string prefix = std::string("synthetic-capture-retirement-") + name;
    if (bytes.size() != 0x880 || std::memcmp(bytes.data(), prefix.data(), prefix.size())) {
        std::fputs("Refusing non-synthetic control\n", stderr);
        std::exit(2);
    }
    for (size_t i = prefix.size(); i < bytes.size(); ++i)
        if (bytes[i]) {
            std::fputs("Refusing non-synthetic control padding\n", stderr);
            std::exit(2);
        }
    return bytes;
}

static bool captured_pixel(const std::string &dir, const std::string &trace,
                           const char *role, bool zero) {
    std::istringstream lines(trace);
    std::string line, prefix = std::string("f1-e1-") + role + "-s";
    while (std::getline(lines, line)) {
        char name[256]{};
        size_t bytes = 0, requested = 0;
        int closed = -1;
        if (std::sscanf(line.c_str(), "FILE name=%255s bytes=%zu requested=%zu closed=%d",
                        name, &bytes, &requested, &closed) != 4 ||
            std::string(name).find(prefix) != 0) continue;
        if (std::strchr(name, '/') || bytes != 4 || requested != 4 || closed != 0) return false;
        auto pixel = read_file(dir + "/" + name);
        if (pixel.size() != 4) return false;
        if (zero) return pixel[0] == 0 && pixel[1] == 0 && pixel[2] == 0 && pixel[3] == 0;
        // UNORM conversions may round either way at half integer values.
        return pixel[0] >= 63 && pixel[0] <= 64 && pixel[1] >= 127 && pixel[1] <= 128 &&
               pixel[2] >= 191 && pixel[2] <= 192 && pixel[3] == 255;
    }
    return false;
}
static bool unexpected_skip(const std::string &trace, bool alias, bool generation) {
    std::istringstream lines(trace);
    std::string line;
    while (std::getline(lines, line))
        if (line.find("SKIP ") == 0 &&
            line.find("reason=buffer-input-may-be-gpu-pending") == std::string::npos &&
            !(alias && line == "SKIP role=st4-bind1-el0-input reason=aliases-pending-writeback") &&
            !(generation && line == "SKIP role=st4-bind1-el0-input reason=image-generation-changed")) return true;
    return false;
}

struct Records {
    std::vector<uint8_t> bytes;
    void add(uint32_t op, const void *payload, size_t size) {
        size_t padded = (sizeof(op_hdr) + size + 7) & ~size_t(7);
        size_t at = bytes.size();
        bytes.resize(at + padded, 0);
        op_hdr header{op, uint32_t(padded)};
        std::memcpy(bytes.data() + at, &header, sizeof(header));
        if (size) std::memcpy(bytes.data() + at + sizeof(header), payload, size);
    }
    template<class T> void add(uint32_t op, const T &payload) {
        add(op, &payload, sizeof(payload));
    }
};

int main(int argc, char **argv) {
    if (argc != 3 || (std::strcmp(argv[2], "off") &&
                      std::strcmp(argv[2], "capture-writer") &&
                      std::strcmp(argv[2], "capture-reader") &&
                      std::strcmp(argv[2], "off-order") &&
                      std::strcmp(argv[2], "capture-order") &&
                      std::strcmp(argv[2], "capture-alias") &&
                      std::strcmp(argv[2], "capture-generation") &&
                      std::strcmp(argv[2], "capture-io-failure") &&
                      std::strcmp(argv[2], "capture-open-failure") &&
                      std::strcmp(argv[2], "shutdown-armed"))) {
        std::fprintf(stderr, "Usage: %s SYNTHETIC_ROOT off|capture-writer|capture-reader|off-order|capture-order|capture-alias|capture-generation|capture-io-failure|capture-open-failure|shutdown-armed\n", argv[0]);
        return 2;
    }
    const std::string root = argv[1], shaders = root + "/shaders";
    auto marker = read_file(root + "/synthetic-capture-retirement.marker");
    const std::string expected_marker = "synthetic-capture-retirement-v1\n";
    if (std::string(marker.begin(), marker.end()) != expected_marker) {
        std::fputs("Refusing directory without synthetic marker\n", stderr);
        return 2;
    }
    const bool open_failure = !std::strcmp(argv[2], "capture-open-failure");
    const bool io_failure = !std::strcmp(argv[2], "capture-io-failure");
    const bool shutdown_armed = !std::strcmp(argv[2], "shutdown-armed");
    const bool alias = !std::strcmp(argv[2], "capture-alias");
    const bool generation = !std::strcmp(argv[2], "capture-generation");
    const bool ordered = !std::strcmp(argv[2], "off-order") || !std::strcmp(argv[2], "capture-order");
    const bool capture = std::strcmp(argv[2], "off") != 0 && std::strcmp(argv[2], "off-order") != 0 && !open_failure;
    const bool writer = std::strcmp(argv[2], "capture-reader") != 0;
    auto vs = control(shaders, "vertex");
    auto fs = control(shaders, ordered ? "order" : writer ? "writer" : "reader");
    std::vector<uint8_t> cs;
    if (ordered) {
        cs = control(shaders, "compute");
        // Exercise the diagnostic's preflight even when the host disables it.
        if (setenv("DM_GFX_READ_PREFLIGHT", "0", 1)) return 2;
    }

    VkInstance instance{};
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "synthetic-capture-retirement";
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    const bool validation = std::getenv("XBG_TEST_SYNC_VALIDATION") != nullptr;
    const char *layer = "VK_LAYER_KHRONOS_validation";
    const char *extensions[] = {VK_EXT_DEBUG_UTILS_EXTENSION_NAME, VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME};
    VkValidationFeatureEnableEXT feature = VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT features{VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT};
    VkDebugUtilsMessengerCreateInfoEXT debug{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    debug.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debug.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debug.pfnUserCallback = validation_message;
    if (validation) {
        uint32_t n = 0;
        check(vkEnumerateInstanceLayerProperties(&n, nullptr), "enumerate layers");
        std::vector<VkLayerProperties> layers(n);
        check(vkEnumerateInstanceLayerProperties(&n, layers.data()), "enumerate layers");
        bool found = false;
        for (const auto &item : layers) if (!std::strcmp(item.layerName, layer)) found = true;
        if (!found) {
            std::fputs("SKIP: VK_LAYER_KHRONOS_validation is unavailable\n", stderr);
            return 77;
        }
        bool supported[2]{};
        for (const char *name : {static_cast<const char *>(nullptr), layer}) {
            uint32_t count = 0;
            check(vkEnumerateInstanceExtensionProperties(name, &count, nullptr), "enumerate validation extensions");
            std::vector<VkExtensionProperties> available(count);
            check(vkEnumerateInstanceExtensionProperties(name, &count, available.data()), "enumerate validation extensions");
            for (const auto &ext : available)
                for (int i = 0; i < 2; ++i) if (!std::strcmp(ext.extensionName, extensions[i])) supported[i] = true;
        }
        if (!supported[0] || !supported[1]) {
            std::fputs("SKIP: debug utils or synchronization validation features unavailable\n", stderr);
            return 77;
        }
        features.enabledValidationFeatureCount = 1;
        features.pEnabledValidationFeatures = &feature;
        features.pNext = &debug;
        ci.pNext = &features;
        ci.enabledLayerCount = 1;
        ci.ppEnabledLayerNames = &layer;
        ci.enabledExtensionCount = 2;
        ci.ppEnabledExtensionNames = extensions;
    }
    check(vkCreateInstance(&ci, nullptr, &instance), "vkCreateInstance");
    VkDebugUtilsMessengerEXT messenger{};
    PFN_vkDestroyDebugUtilsMessengerEXT destroy_messenger = nullptr;
    if (validation) {
        auto create = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
        destroy_messenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
        if (!create || !destroy_messenger) {
            std::fputs("FAIL: validation debug messenger entry points missing\n", stderr);
            return 2;
        }
        check(create(instance, &debug, nullptr, &messenger), "create validation messenger");
    }
    uint32_t count = 0;
    check(vkEnumeratePhysicalDevices(instance, &count, nullptr), "enumerate devices");
    std::vector<VkPhysicalDevice> devices(count);
    check(vkEnumeratePhysicalDevices(instance, &count, devices.data()), "enumerate devices");
    VkPhysicalDevice physical{};
    uint32_t family = 0;
    for (auto candidate : devices) {
        VkPhysicalDeviceProperties props{};
        VkPhysicalDeviceFeatures available{};
        VkFormatProperties format{};
        vkGetPhysicalDeviceProperties(candidate, &props);
        vkGetPhysicalDeviceFeatures(candidate, &available);
        vkGetPhysicalDeviceFormatProperties(candidate, VK_FORMAT_R8G8B8A8_UNORM, &format);
        const VkFormatFeatureFlags needed = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
                                            VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
                                            VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
                                            VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        if (props.apiVersion < VK_API_VERSION_1_1 || !available.fragmentStoresAndAtomics ||
            (format.optimalTilingFeatures & needed) != needed) continue;
        uint32_t n = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &n, nullptr);
        std::vector<VkQueueFamilyProperties> queues(n);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &n, queues.data());
        for (uint32_t i = 0; i < n; ++i) {
            const VkQueueFlags required = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
            if (queues[i].queueCount && (queues[i].queueFlags & required) == required) {
                physical = candidate;
                family = i;
                break;
            }
        }
        if (physical) break;
    }
    if (!physical) {
        std::fputs("SKIP: Vulkan 1.1 graphics+compute queue and fragment atomics required\n", stderr);
        if (messenger) destroy_messenger(instance, messenger, nullptr);
        vkDestroyInstance(instance, nullptr);
        return 77;
    }
    float priority = 1;
    VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qi.queueFamilyIndex = family;
    qi.queueCount = 1;
    qi.pQueuePriorities = &priority;
    VkPhysicalDeviceFeatures enabled{};
    enabled.fragmentStoresAndAtomics = VK_TRUE;
    VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    di.queueCreateInfoCount = 1;
    di.pQueueCreateInfos = &qi;
    di.pEnabledFeatures = &enabled;
    VkDevice device{};
    check(vkCreateDevice(physical, &di, nullptr, &device), "vkCreateDevice");
    VkQueue queue{};
    vkGetDeviceQueue(device, family, 0, &queue);
    xbg_game_config config{};
    config.size = sizeof(config);
    config.physical = physical;
    config.device = device;
    config.queue = queue;
    config.queue_family = family;
    config.enabled_core = enabled;
    config.fence_timeout_ns = 10000000000ull;
    config.shader_directory = shaders.c_str();
    char error[512]{};
    if (xbg_game_initialize(&config, error, sizeof(error))) {
        std::fprintf(stderr, "Renderer initialization: %s\n", error);
        return 2;
    }
    if (open_failure && xbg_game_capture_frame((root + "/does-not-exist").c_str(), 1) != -2) {
        std::fputs("FAIL: invalid capture directory was not rejected\n", stderr);
        return 2;
    }
    std::string capture_dir;
    if (capture) {
        std::string name = root + "/synthetic-capture-XXXXXX";
        std::vector<char> writable(name.begin(), name.end());
        writable.push_back('\0');
        char *created = mkdtemp(writable.data());
        if (!created) {
            std::fprintf(stderr, "mkdtemp: %s\n", std::strerror(errno));
            return 2;
        }
        capture_dir = created;
        if (xbg_game_capture_frame(capture_dir.c_str(), 1)) {
            std::fputs("Could not arm synthetic capture\n", stderr);
            return 2;
        }
        if (io_failure && mkdir((capture_dir + "/f1-e1-rt0-output-s1-m0-l0.bin").c_str(), 0700)) {
            std::fprintf(stderr, "Cannot arrange synthetic output failure: %s\n", std::strerror(errno));
            return 2;
        }
    }
    if (shutdown_armed) {
        bool ok = xbg_game_shutdown() == 0;
        auto trace = read_file(capture_dir + "/capture.txt");
        ok = ok && std::string(trace.begin(), trace.end()).find(
            "STOP reason=SHUTDOWN frameEnded=0 priorIo=OK") != std::string::npos;
        vkDestroyDevice(device, nullptr);
        if (messenger) destroy_messenger(instance, messenger, nullptr);
        vkDestroyInstance(instance, nullptr);
        ok = ok && validation_errors.load() == 0;
        std::printf("shutdown-armed: %s\n", ok ? "PASS" : "FAIL");
        return ok ? 0 : 1;
    }

    tex_t target{};
    target.magic = MAGIC('T', 'E', 'X', 0);
    target.serial = nvn_new_serial();
    target.d.target = NVN_TEXTURE_TARGET_2D;
    target.d.format = NVN_FORMAT_RGBA8;
    target.d.width = target.d.height = target.d.depth = target.d.levels = 1;
    nvn_tex_layout(&target.d, &target.L);
    prog_t program{};
    program.magic = MAGIC('P', 'R', 'O', 'G');
    program.serial = nvn_new_serial();
    program.nstage = 2;
    program.sd[0].control = vs.data();
    program.sd[1].control = fs.data();
    prog_t compute{};
    if (ordered) {
        compute.magic = MAGIC('P', 'R', 'O', 'G');
        compute.serial = nvn_new_serial();
        compute.nstage = 1;
        compute.sd[0].control = cs.data();
    }
    alignas(16) uint32_t guest[128]{};
    alignas(16) uint8_t image_backing[512]{};
    pool_t descriptor_memory{};
    uint8_t pool_key_memory{};
    descriptor_memory.mem = &pool_key_memory;
    dpool_t texture_pool{&descriptor_memory, 0, generation ? 3 : 2};
    tex_t sampled{};
    if (alias || generation) {
        sampled.magic = MAGIC('T', 'E', 'X', 0);
        sampled.serial = nvn_new_serial();
        sampled.d = target.d;
        nvn_tex_layout(&sampled.d, &sampled.L);
        if (sampled.L.size != sizeof(guest)) {
            std::fputs("SKIP: unexpected synthetic texture layout size\n", stderr);
            return 77;
        }
        sampled.mem = alias ? reinterpret_cast<uint8_t *>(guest) : image_backing;
        xbg_register_texture(&texture_pool, 1, &sampled, nullptr);
        if (generation) {
            view_t srgb{};
            srgb.set_format = 1;
            srgb.format = NVN_FORMAT_RGBA8_SRGB;
            xbg_register_texture(&texture_pool, 2, &sampled, &srgb);
        }
    }

    p_set_rt rt{};
    rt.n = 1;
    rt.color[0] = &target;
    p_viewports vp{};
    vp.n = 1;
    vp.v[0][2] = vp.v[0][3] = 1;
    p_scissor sc{0, 0, 1, 1};
    p_bind_program bind{&program, NVN_SHADER_STAGE_VERTEX_BIT | NVN_SHADER_STAGE_FRAGMENT_BIT};
    p_bind_buf storage{NVN_SHADER_STAGE_FRAGMENT, 0, uint64_t(uintptr_t(guest)), alias ? sizeof(guest) : sizeof(guest[0])};
    p_draw draw{NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3};
    Records records;
    if (ordered) {
        p_bind_program compute_bind{&compute, NVN_SHADER_STAGE_COMPUTE_BIT};
        p_bind_buf compute_storage{NVN_SHADER_STAGE_COMPUTE, 0, uint64_t(uintptr_t(guest)), sizeof(guest[0])};
        p_dispatch dispatch{1, 1, 1, 0};
        records.add(OP_BIND_PROGRAM, compute_bind);
        records.add(OP_BIND_SSBO, compute_storage);
        records.add(OP_DISPATCH, dispatch);
    }
    records.add(OP_SET_RT, rt);
    records.add(OP_VIEWPORTS, vp);
    records.add(OP_SCISSOR, sc);
    records.add(OP_BIND_PROGRAM, bind);
    if (alias || generation) {
        p_set_pool pool{&texture_pool};
        p_bind_handles handles{};
        handles.stage = NVN_SHADER_STAGE_FRAGMENT;
        handles.n = generation ? 2 : 1;
        handles.h[0] = 1;
        handles.h[1] = 2;
        records.add(OP_SET_TEX_POOL, pool);
        records.add(OP_BIND_TEX, handles);
    }
    records.add(OP_BIND_SSBO, storage);
    records.add(OP_DRAW, draw);
    records.add(OP_END, nullptr, 0);
    xbg_legacy_pool_add(records.bytes.data(), records.bytes.size());
    uint64_t handle = uint64_t(uintptr_t(records.bytes.data()));
    xbg_submit(1, &handle);
    xbg_legacy_finish(); // Force actual submission, fence wait, and slot retirement.
    xbg_game_stats stats{};
    xbg_game_get_stats(&stats);
    bool ok = stats.draws == 1 && stats.submissions == 1 && stats.dispatches == unsigned(ordered);
    if (writer && guest[0] != (ordered ? 0x1234abcdu : 0x51a7b00bu)) {
        std::fprintf(stderr, "FAIL: guest storage writeback = %#x\n", guest[0]);
        ok = false;
    }
    if (capture) {
        auto trace = read_file(capture_dir + "/capture.txt");
        std::string text(trace.begin(), trace.end());
        if (!io_failure && !captured_pixel(capture_dir, text, "rt0-output", false)) {
            std::fputs("FAIL: synthetic raster output missing, corrupt or draw did not execute\n", stderr);
            ok = false;
        }
        bool first_input = captured_pixel(capture_dir, text, "st4-bind1-el0-input", true);
        if (((alias || generation) ? first_input || text.find(alias
                     ? "SKIP role=st4-bind1-el0-input reason=aliases-pending-writeback"
                     : "SKIP role=st4-bind1-el0-input reason=image-generation-changed") == std::string::npos
                   : !first_input) ||
            !captured_pixel(capture_dir, text, "st4-bind2-el0-input", true) ||
            (text.find("IO_ERROR") != std::string::npos) != io_failure ||
            unexpected_skip(text, alias, generation)) {
            std::fputs("FAIL: synthetic input pixels missing, corrupt, skipped or I/O failed\n", stderr);
            ok = false;
        }
        // No real presentation is faked just to close the frame.
    }
    xbg_legacy_pool_del(records.bytes.data());
    if (xbg_game_shutdown()) ok = false;
    if (capture) {
        auto trace = read_file(capture_dir + "/capture.txt");
        std::string text(trace.begin(), trace.end());
        const char *end = io_failure ? "STOP reason=SHUTDOWN frameEnded=0 priorIo=FAIL"
                                     : "STOP reason=SHUTDOWN frameEnded=0 priorIo=OK";
        if (text.find(end) == std::string::npos) {
            std::fputs("FAIL: missing clean incomplete-shutdown marker\n", stderr);
            ok = false;
        }
    }
    vkDestroyDevice(device, nullptr);
    if (messenger) destroy_messenger(instance, messenger, nullptr);
    vkDestroyInstance(instance, nullptr);
    if (validation_errors.load()) {
        std::fprintf(stderr, "FAIL: %u validation errors\n", validation_errors.load());
        ok = false;
    }
    std::printf("%s: %s (draws=%llu submissions=%llu)\n", argv[2], ok ? "PASS" : "FAIL",
                (unsigned long long)stats.draws, (unsigned long long)stats.submissions);
    return ok ? 0 : 1;
}
