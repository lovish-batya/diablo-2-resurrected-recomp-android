// Exercise the real grouped navigation and shared settings transaction.
#include "../dm_custom.c"
#include <assert.h>
#include <unistd.h>

const char *dm_save_commitdir(void) { return NULL; }
int dm_lang_group(void) { return DM_LG_EN; }
void dm_cam_set_mode(int mode) { (void)mode; }
void dm_3d_quality_mode_set(int mode) { (void)mode; }
void dm_3d_scale_level_set(int level) { (void)level; }
int dm_3d_quality_mode_get(void) { return 0; }
float dm_3d_scale_cur(void) { return 1; }
#if defined(__ANDROID__)
static double mock_refresh = 60;
double front_display_refresh(char *name, size_t n) { (void)name; (void)n; return mock_refresh; }
#endif

static const char *const expected[] = {
    "lang",
#if VOICE_ROW
    "voice",
#endif
    "icloud", "auto_mana", "merc_pot", "auto_buff", "pot_pick", "gem_pick", "loot_filter",
    "map_mark", "drop_light", "drop_haptic", "item_notes", "store_btn", "boss_pct",
    "touch_swap_above", "eco_fps", "q3d", "scale3d", "bright"
};
static void navigation(int missing) {
    uint64_t root[13] = {0}, widgets[NK][13] = {{0}}, children[NK];
    char names[NK][64];
    int indices[NK], count = 0;
    for (unsigned i = 0; i < sizeof expected / sizeof *expected; i++) {
        const char *key = expected[i];
        if ((missing & 1) && !strcmp(key, "icloud")) continue;
        if ((missing & 2) && !strcmp(key, "scale3d")) continue;
        if ((missing & 4) && !strcmp(key, "auto_buff")) continue;
        snprintf(names[count], sizeof names[count], "TouchCustom_%s", key);
        widgets[count][1] = (uint64_t)(uintptr_t)(i == 0 ? k_lang_box[LANG_N - 1] : names[count]);
        children[count] = (uint64_t)(uintptr_t)widgets[count];
        indices[count++] = key_index(key);
    }
    root[11] = (uint64_t)(uintptr_t)children;
    root[12] = count;
    uint64_t page = (uint64_t)(uintptr_t)root;
    for (int i = 0; i < count; i++) {
        assert(custom_nav_step(page, indices[i], 1) == indices[i + (i + 1 < count)]);
        assert(custom_nav_step(page, indices[i], -1) == indices[i - (i > 0)]);
        assert(custom_nav_step(page, indices[i], 0) == indices[i]);
    }
    assert(custom_nav_step(page, -1, 1) == -1);
}
#if !CUSTOM_FSR_PROBE
static int file_has(const char *path, const char *want) {
    char line[128]; FILE *f = fopen(path, "r"); assert(f);
    int found = 0;
    while (fgets(line, sizeof line, f)) if (!strcmp(line, want)) found = 1;
    assert(!ferror(f) && fclose(f) == 0);
    return found;
}
#endif
int main(void) {
#if !CUSTOM_FSR_PROBE
    // Neither ordinary Android nor non-Android builds expose the FSR probe.
    assert(key_index("fsr_upscale") == -1);
#endif
#if !CUSTOM_CHOICE_UI
    for (int i = 0; i < 8; i++) navigation(i);
#endif
    char dir[] = "/tmp/dm-custom-groups-XXXXXX";
    assert(mkdtemp(dir));
#if !CUSTOM_FSR_PROBE
    char fsr_path[1100]; snprintf(fsr_path, sizeof fsr_path, "%s/sw_custom.txt", dir);
    FILE *initial = fopen(fsr_path, "w");
    assert(initial && fputs("fsr_upscale=2\nfsr_sharpness=3\nfsr_sharpness5=4", initial) >= 0);
    assert(fclose(initial) == 0);
    FILE *sink = tmpfile(); assert(sink);
    assert(!save_preserved_fsr(sink, dir)); // unreadable source must fail closed
    assert(fclose(sink) == 0);
#endif
    dm_custom_init(dir);
    load_once();
    int game = key_index("auto_mana"), ui = key_index("item_notes");
    atomic_store(&g_pend[game], 0);
    atomic_store(&g_pend[ui], 0);
    atomic_store(&g_pend[K_Q3D], 1);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    assert(atomic_load(&g_val[game]) == 1 && atomic_load(&g_val[ui]) == 1);
    assert(atomic_load(&g_pend[game]) == -1 && atomic_load(&g_pend[K_Q3D]) == -1);
    atomic_store(&g_pend[0], 2);
#if VOICE_ROW
    atomic_store(&g_pend[K_VOICE], 0);
#endif
    dm_custom_on_uimsg("OptionsPanelMessage", "ResetToDefaults", NULL);
    assert(atomic_load(&g_pend[0]) == 2);
#if VOICE_ROW
    assert(atomic_load(&g_pend[K_VOICE]) == 0);
#endif
    assert(atomic_load(&g_pend[game]) == k_def[game]);
#if defined(__ANDROID__)
    assert(atomic_load(&g_pend[K_FPS]) == fps_default());
#endif
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    atomic_store(&g_pend[game], 0);
    atomic_store(&g_pend[ui], 0);
    atomic_store(&g_pend[K_Q3D], 1);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
#if !CUSTOM_FSR_PROBE
    assert(file_has(fsr_path, "fsr_upscale=2\n"));
    assert(file_has(fsr_path, "fsr_sharpness=3\n"));
    assert(file_has(fsr_path, "fsr_sharpness5=4\n"));
#endif
    atomic_store(&g_loaded, 0);
    load_once();
    assert(atomic_load(&g_val[game]) == 0 && atomic_load(&g_val[ui]) == 0);
    assert(atomic_load(&g_val[K_Q3D]) == 1);
    char path[1100];
    snprintf(path, sizeof path, "%s/sw_custom.txt", dir);
    for (int legacy = 1; legacy <= 2; ++legacy) {
        FILE *f = fopen(path, "w");
        assert(f && fprintf(f, "cam=%d\nauto_mana=0\n", legacy) > 0 && fclose(f) == 0);
        atomic_store(&g_loaded, 0);
        load_once();
        assert(dm_custom_get("cam") == 0 && dm_custom_get("auto_mana") == 0);
    }
    atomic_store(&g_pend[K_CAM], 2);  /* stale legacy caller */
    atomic_store(&g_pend[game], 1);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(dm_custom_get("cam") == 0 && dm_custom_get("auto_mana") == 1);
    atomic_store(&g_loaded, 0);
    load_once();
    assert(dm_custom_get("cam") == 0 && dm_custom_get("auto_mana") == 1);
    assert(unlink(path) == 0 && rmdir(dir) == 0);
    puts("PASS grouped settings transaction (non-Android navigation where applicable)");
    return 0;
}
