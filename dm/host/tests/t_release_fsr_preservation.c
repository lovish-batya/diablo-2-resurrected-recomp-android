// Compile with NDEBUG: exercise the actual standard/release save path.
#ifndef NDEBUG
#error "This regression must compile with NDEBUG"
#endif
#define main grouped_fixture_main
#include "t_custom_groups.c"
#undef main
#if CUSTOM_FSR_PROBE
#error "Release must not expose the FSR probe"
#endif
// Keep assertions active in this test even though the implementation above
// was compiled with the release preprocessor configuration.
#undef NDEBUG
#include <assert.h>

static void fsr_lines(const char *path, char *out, size_t capacity) {
    FILE *f = fopen(path, "r"); assert(f);
    char *line = NULL; size_t size = 0, used = 0; ssize_t n;
    while ((n = getline(&line, &size, f)) >= 0) {
        if (strncmp(line, "fsr_upscale=", 12) &&
            strncmp(line, "fsr_sharpness=", 14) &&
            strncmp(line, "fsr_sharpness5=", 15)) continue;
        assert(used + (size_t)n < capacity);
        memcpy(out + used, line, (size_t)n); used += (size_t)n;
    }
    assert(!ferror(f)); free(line); assert(fclose(f) == 0);
    out[used] = 0;
}

int main(void) {
    char dir[] = "/tmp/dm-release-fsr-XXXXXX";
    assert(mkdtemp(dir));
    char path[1100]; snprintf(path, sizeof path, "%s/sw_custom.txt", dir);
    const char *original =
        "fsr_upscale=3\nfsr_sharpness= 01 \nfsr_sharpness5=4\n"
        "fsr_sharpness=2\nfsr_upscale=0\n";
    FILE *f = fopen(path, "w"); assert(f);
    assert(fputs(original, f) >= 0 && fputs("auto_mana=1\n", f) >= 0);
    assert(fclose(f) == 0);
    dm_custom_init(dir); load_once();
    assert(key_index("fsr_upscale") == -1);
    atomic_store(&g_pend[key_index("auto_mana")], 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(dm_custom_get("auto_mana") == 0);
    char after[1024]; fsr_lines(path, after, sizeof after);
    assert(!strcmp(original, after));
    atomic_store(&g_loaded, 0); load_once();
    assert(dm_custom_get("auto_mana") == 0);
    assert(unlink(path) == 0 && rmdir(dir) == 0);
    puts("PASS NDEBUG release preserves FSR settings across unrelated save");
    return 0;
}
