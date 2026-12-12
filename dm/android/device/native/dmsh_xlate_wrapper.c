/* Command-line wrapper around the NativeAOT shader translator library: `dmsh_xlate <jobs.json> <output dir>`.
 * The libraries sit beside this executable in the app's native library directory. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef int (*translate_fn)(const char *, const char *);

static void *open_beside(const char *dir, const char *name, int flags) {
    char path[PATH_MAX];
    if (snprintf(path, sizeof(path), "%s/%s", dir, name) >= (int)sizeof(path)) return NULL;
    void *handle = dlopen(path, flags);
    if (!handle) fprintf(stderr, "cannot load %s: %s\n", name, dlerror());
    return handle;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: dmsh_xlate <jobs.json> <output directory>\n");
        return 2;
    }
    char self[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", self, sizeof(self) - 1);
    if (length <= 0) return 2;
    self[length] = 0;
    char *slash = strrchr(self, '/');
    if (!slash) return 2;
    *slash = 0;
    if (!open_beside(self, "libcrypto.so", RTLD_NOW | RTLD_GLOBAL) ||
            !open_beside(self, "libssl.so", RTLD_NOW | RTLD_GLOBAL)) return 2;
    void *library = open_beside(self, "libtranslator.so", RTLD_NOW);
    if (!library) return 2;
    translate_fn translate = (translate_fn)dlsym(library, "dmsh_translate_files");
    if (!translate) {
        fprintf(stderr, "missing translator export\n");
        return 2;
    }
    int result = translate(argv[1], argv[2]);
    fflush(stdout);
    fflush(stderr);
    return result == 0 ? 0 : (result == 1 ? 1 : 2);
}
