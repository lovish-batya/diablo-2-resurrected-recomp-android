// The real Custom transaction with a mock renderer; no UI or device required.
#include <sys/stat.h>
#define DM_LEGACY_FSR_TEST 1
#define main grouped_original_main
#include "t_custom_groups.c"
#undef main

#if !CUSTOM_CHOICE_UI
#error Compile this fixture for Android choice UI.
#endif
#if !CUSTOM_FSR_PROBE
#include "../../gfx/vulkan/engine/xbg_fsr_control.h"
#endif

static int calls, requested, level, result, five_domain, five_level;
module_t g_mod[MAX_MOD];
int g_nmod, g_game_rev = 35;
static int input_busy, modal_blocked, touch_busy, locked, layouts, unstable;
static int pad_mode;
static uint64_t pad_event, pad_pulsed, pad_held, pad_mask;
static uint64_t mock_frame = 100;
static int wheel_events, wheel_direction;
static uint32_t ui_generation = 1;
uint64_t dm_ga(uint64_t off) { return off; }
uint32_t dm_ui_gen(void) { return ui_generation; }
uint64_t dm_wref_get(dm_wref *r) { return r->w; }
int dm_ui_unstable(void) { return unstable; }
int dm_padmode_current(void) { return pad_mode; }
uint64_t dm_padmode_page_keys(uint64_t keys) {
    pad_mask = keys;
    uint64_t event = pad_event & keys; pad_event &= ~keys; return event;
}
uint64_t dm_padmode_page_held(void) { return pad_held; }
void dm_padmode_page_pulse(uint64_t keys) { pad_pulsed |= keys; }
uint64_t dm_guest_frame(void) { return mock_frame; }
void dm_ui_wheel_on(uint64_t w, int direction) { (void)w; wheel_events++; wheel_direction = direction; }
const char *dm_str(uint8_t *base, const char *key) { (void)base; return key; }
const char *dm_ui(const char *key) { return key; }
int dm_android_touch_ui_change_begin(void) { if (input_busy || locked) return 0; locked = 1; return 1; }
void dm_android_touch_ui_change_end(void) { assert(locked); locked = 0; }
int dm_ui_custom_category_blocked(uint64_t root) { (void)root; return modal_blocked; }
int dm_ui_touch_active(void) { return touch_busy; }
int dm_ui_top_chk_on(void) { return 0; }
void dm_ui_top_chk(uint64_t root, const char *name, uint64_t got) {
    (void)root; (void)name; (void)got;
}
int dm_fsr_testprobe_set(int r, int l) {
    calls++;
    requested = r;
    level = l;
    five_domain = 0;
    return result;
}
int dm_fsr_testprobe_set5(int r, int l) {
    calls++; requested = r; five_domain = 1; five_level = l;
    level = l == 0 ? 0 : l == 2 ? 2 : l == 4 ? 3 : -1;
    return result;
}
int dm_fsr_testprobe_get5(int *r, int *l, int *s) {
    if (result) return result;
    *r = requested;
    *l = five_domain ? five_level : level == 0 ? 0 : level == 1 ? -1 : level == 2 ? 2 : 4;
    *s = requested ? DM_FSR_TESTPROBE_WAITING : DM_FSR_TESTPROBE_OFF;
    return 0;
}
int dm_fsr_testprobe_get(int *r, int *l, int *s) {
    if (result) return result;
    *r = requested;
    *l = level;
    *s = requested ? DM_FSR_TESTPROBE_WAITING : DM_FSR_TESTPROBE_OFF;
    return 0;
}

static void mock_layout(uint64_t w) { (void)w; assert(!locked); layouts++; }
static int mock_viewport_adjust;
static int mock_hit(uint64_t w, uint64_t xy) {
    int x = (int)(uint32_t)xy, y = (int)(uint32_t)(xy >> 32);
    int32_t *r = (int32_t *)(w + 0x70);
    const char *name = *(const char **)(w + 8);
    if (name && !strcmp(name, "ScrollView")) return x < r[2] + mock_viewport_adjust && y < r[3];
    uint64_t section = *(uint64_t *)(w + 0x30);
    uint64_t rows = section ? *(uint64_t *)(section + 0x30) : 0;
    uint64_t view = rows ? *(uint64_t *)(rows + 0x30) : 0;
    int offset = view ? *(int32_t *)(view + 0x74) : 0;
    float scale = *(float *)(w + 0x80);
    return x >= r[0] && x < r[0] + r[2] * scale &&
           y >= r[1] + offset && y < r[1] + offset + r[3] * scale;
}
#if CUSTOM_FSR_PROBE
static void touch_tests(void) {
    uint64_t root[32] = {0}, page[32] = {0}, rows[32] = {0}, view[32] = {0};
    uint64_t scroll[32] = {0}, row[32] = {0}, sections[11][32] = {{0}}, rebuilt[11][32] = {{0}}, vt[96] = {0};
    uint64_t boxes[5][400] = {{0}};
    uint64_t toggle[400] = {0};
    uint64_t root_children[] = { (uintptr_t)page };
    uint64_t page_children[] = { (uintptr_t)rows };
    uint64_t section_children[] = { (uintptr_t)row, (uintptr_t)boxes[0], (uintptr_t)boxes[1], (uintptr_t)boxes[2], (uintptr_t)boxes[3], (uintptr_t)boxes[4] };
    uint64_t gameplay_children[] = { (uintptr_t)toggle };
    uint64_t row_children[] = { (uintptr_t)sections[0], (uintptr_t)sections[1], (uintptr_t)sections[2], (uintptr_t)sections[3],
                                (uintptr_t)sections[4], (uintptr_t)sections[5], (uintptr_t)sections[6],
                                (uintptr_t)sections[7], (uintptr_t)sections[8], (uintptr_t)sections[9], (uintptr_t)sections[10] };
    const char *names[] = { "TouchCustomSectionGraphics", "TouchCustomSectionGameplay", "TouchCustomSectionInterface", "TouchCustomSectionGeneral",
                            "TouchChoicePage0", "TouchChoicePage1", "TouchChoicePage2", "TouchChoicePage3", "TouchChoicePage4", "TouchChoicePage5", "TouchChoicePage6" };
    const char *box_names[] = { "TouchCustomFsrOption0", "TouchCustomFsrOption1", "TouchCustomFsrOption2", "TouchCustomFsrOption3", "TouchCustomFsrOption4" };
    vt[2] = (uintptr_t)mock_layout;
    g_nmod = 1;
    strcpy(g_mod[0].name, "main");
    g_mod[0].base = (uint8_t *)((uintptr_t)vt - 0x20ba4c8);
    root[11] = (uintptr_t)root_children; root[12] = 1;
    page[1] = (uintptr_t)"VideoOptionsPanel";
    page[0] = (uintptr_t)vt;
    page[10] = 1; page[11] = (uintptr_t)page_children; page[12] = 1;
    rows[1] = (uintptr_t)"TouchCustomRows"; rows[6] = (uintptr_t)view;
    rows[10] = 1; rows[11] = (uintptr_t)row_children; rows[12] = 11;
    view[6] = (uintptr_t)scroll; view[10] = 1;
    scroll[1] = (uintptr_t)"ScrollView"; scroll[10] = 1;
    *(int32_t *)((char *)scroll + 0x7c) = 360;
    for (int i = 0; i < 11; ++i) {
        sections[i][0] = (uintptr_t)vt; sections[i][1] = (uintptr_t)names[i];
        sections[i][6] = (uintptr_t)rows; sections[i][10] = 0x101;
        *(int32_t *)((char *)sections[i] + 0x70) = i ? 99999 : 0;
    }
    sections[0][11] = (uintptr_t)section_children; sections[0][12] = 6;
    sections[1][11] = (uintptr_t)gameplay_children; sections[1][12] = 1;
    toggle[0] = (uintptr_t)g_mod[0].base + 0x20bc110;
    toggle[1] = (uintptr_t)"TouchCustom_auto_mana";
    toggle[6] = (uintptr_t)sections[1]; toggle[10] = 1;
    row[0] = (uintptr_t)vt; row[1] = (uintptr_t)"TouchCustom_fsr_upscale_Text";
    row[6] = (uintptr_t)sections[0]; row[10] = 1;
    *(int32_t *)((char *)row + 0x7c) = 360;
    for (int i = 0; i < 5; ++i) {
        boxes[i][0] = (uintptr_t)g_mod[0].base + 0x20bc110;
        boxes[i][1] = (uintptr_t)box_names[i]; boxes[i][6] = (uintptr_t)sections[0]; boxes[i][10] = 1;
        *(int32_t *)((char *)boxes[i] + 0x7c) = 70;
    }
    input_busy = 1;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == -1);
    input_busy = 0;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(*(uint8_t *)((char *)sections[0] + 0x50) && !*(uint8_t *)((char *)sections[1] + 0x50));
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchCustomCategoryGameplay");
    input_busy = 1;
    // While the requested category is waiting, no input may run against the
    // old category even though it remains visible.
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == -1 && layouts == 0);
    assert(!*(uint8_t *)((char *)sections[1] + 0x50));
    input_busy = 0; modal_blocked = 1;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    modal_blocked = 0;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 1);
    assert(!*(uint8_t *)((char *)sections[0] + 0x50) && *(uint8_t *)((char *)sections[1] + 0x50));
    // A rebuild can reuse the page and child addresses.  Recreate the section
    // layout at those same addresses while the UI generation changes.
    for (int i = 0; i < 11; ++i) {
        sections[i][10] = 0x101;
        *(int32_t *)((char *)sections[i] + 0x70) = i ? 99999 : 0;
    }
    ui_generation++;
    atomic_store(&g_pend[key_index("auto_mana")], 0);
    input_busy = 1;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == -1);
    assert(*(int32_t *)((char *)sections[1] + 0x70) == 99999);
    input_busy = 0;
    modal_blocked = 1;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == -1);
    modal_blocked = 0;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 1);
    assert(*(int32_t *)((char *)sections[1] + 0x70) == 0);
    assert(*(uint8_t *)((char *)sections[1] + 0x50));
    assert(!*(uint8_t *)((char *)sections[0] + 0x50));
    assert(atomic_load(&g_pend[key_index("auto_mana")]) == 0);
    // Also cover newly allocated children under the same surviving page.
    for (int i = 0; i < 11; ++i) {
        memcpy(rebuilt[i], sections[i], sizeof rebuilt[i]);
        rebuilt[i][10] = 0x101;
        *(int32_t *)((char *)rebuilt[i] + 0x70) = i ? 99999 : 0;
        row_children[i] = (uintptr_t)rebuilt[i];
    }
    ui_generation++;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 1);
    assert(*(int32_t *)((char *)rebuilt[1] + 0x70) == 0);
    assert(*(uint8_t *)((char *)rebuilt[1] + 0x50));
    assert(!*(uint8_t *)((char *)rebuilt[0] + 0x50));
    for (int i = 0; i < 11; ++i) row_children[i] = (uintptr_t)sections[i];
    ui_generation++;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 1);
    // Exercise the real pump with a pending edit through a mode rebuild.
    // Both the page and its checkbox are deliberately reused at the same
    // addresses, matching dm_wref_get's live-widget revalidation behavior.
    int mana = key_index("auto_mana");
    atomic_store(&g_val[mana], 1); atomic_store(&g_pend[mana], -1);
    dm_custom_ui_pump((uintptr_t)root);
    assert(TOGGLED((uintptr_t)toggle));
    atomic_store(&g_pend[mana], 0);
    atomic_store(&g_pend[K_FSR], 2);
    atomic_store(&g_fsr_sharp_pending, 1);
    set_toggle((uintptr_t)toggle, 0);
    unstable = 1; page[10] = 0;
    dm_custom_ui_pump((uintptr_t)root);
    assert(atomic_load(&g_pend[mana]) == 0);
    assert(atomic_load(&g_pend[K_FSR]) == 2 && atomic_load(&g_fsr_sharp_pending) == 1);
    ui_generation++;
    for (int i = 0; i < 11; ++i) {
        sections[i][10] = 0x101;
        *(int32_t *)((char *)sections[i] + 0x70) = i ? 99999 : 0;
    }
    set_toggle((uintptr_t)toggle, 1); // freshly recreated widget default
    page[10] = 1; unstable = 0;
    dm_custom_ui_pump((uintptr_t)root);
    assert(atomic_load(&g_pend[mana]) == 0);
    assert(atomic_load(&g_pend[K_FSR]) == 2 && atomic_load(&g_fsr_sharp_pending) == 1);
    assert(!TOGGLED((uintptr_t)toggle));
    assert(*(uint8_t *)((char *)sections[1] + 0x50));
    page[10] = 0;
    dm_custom_ui_pump((uintptr_t)root);
    assert(atomic_load(&g_pend[mana]) == -1); // ordinary close still discards
    assert(atomic_load(&g_pend[K_FSR]) == -1 && atomic_load(&g_fsr_sharp_pending) == -1);
    page[10] = 1;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(custom_key_category(key_index("auto_mana")) == 1);
    assert(custom_key_category(key_index("map_mark")) == 2);
    assert(custom_key_category(key_index("lang")) == 3);
    assert(custom_key_category(K_FSR) == 0);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchCustomCategoryGraphics");
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    atomic_store(&g_fsr_explicit, 1);
    atomic_store(&g_val[K_FSR], 0);
    atomic_store(&g_pend[K_FSR], -1);
    assert(custom_nav_step((uintptr_t)page, key_index("bright"), 1) == key_index("bright"));
    for (unsigned i = 0; i < sizeof k_nav_keys / sizeof *k_nav_keys; ++i)
        assert(key_index(custom_nav_key((int)i)) != K_FSR);
    dm_wref seen = {0};
    fsr_radio_pump((uintptr_t)root, (uintptr_t)page, &seen);
    assert(TOGGLED((uintptr_t)boxes[0]));
    set_toggle((uintptr_t)boxes[2], 1);
    fsr_radio_pump((uintptr_t)root, (uintptr_t)page, &seen);
    assert(atomic_load(&g_pend[K_FSR]) == 2 && TOGGLED((uintptr_t)boxes[2]));
    *(int32_t *)((char *)view + 0x74) = -1;
    set_toggle((uintptr_t)boxes[3], 1);
    fsr_radio_pump((uintptr_t)root, (uintptr_t)page, &seen);
    assert(atomic_load(&g_pend[K_FSR]) == 2 && !TOGGLED((uintptr_t)boxes[3]));
    *(int32_t *)((char *)view + 0x74) = 0;
    modal_blocked = 1; set_toggle((uintptr_t)boxes[3], 1);
    fsr_radio_pump((uintptr_t)root, (uintptr_t)page, &seen);
    assert(atomic_load(&g_pend[K_FSR]) == 2 && !TOGGLED((uintptr_t)boxes[3]));
    modal_blocked = 0; result = -1; set_toggle((uintptr_t)boxes[3], 1);
    fsr_radio_pump((uintptr_t)root, (uintptr_t)page, &seen);
    assert(atomic_load(&g_pend[K_FSR]) == 2 && !TOGGLED((uintptr_t)boxes[3]));
    result = 0; atomic_store(&g_pend[K_FSR], -1);
    assert(fsr_controller((uintptr_t)page, (uintptr_t)row));
    assert(atomic_load(&g_pend[K_FSR]) == 1);
    assert(TOGGLED((uintptr_t)boxes[1]) && !TOGGLED((uintptr_t)boxes[0]));
    fsr_radio_pump((uintptr_t)root, (uintptr_t)page, &seen);
    assert(atomic_load(&g_pend[K_FSR]) == 1 && TOGGLED((uintptr_t)boxes[1]));
    *(int32_t *)((char *)view + 0x74) = -1;
    assert(!fsr_controller((uintptr_t)page, (uintptr_t)row));
    assert(atomic_load(&g_pend[K_FSR]) == 1);
    *(int32_t *)((char *)view + 0x74) = 0;
    g_game_rev = 36;
    assert(!fsr_controller((uintptr_t)page, (uintptr_t)row));
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == -1);
    g_game_rev = 35;
    g_category_ready = 0;
    atomic_store(&g_pend[K_FSR], -1);
    atomic_store(&g_fsr_explicit, 0);
}
static void input_tests(void) {
    assert(!strcmp(fsr_status_key(0, 0, -1, 0, 0, 0, 0), "dmCustomFsrUnavailable"));
    assert(!fsr_status_key(1, 0, -1, 0, 0, 0, DM_FSR_TESTPROBE_OFF));
    assert(!strcmp(fsr_status_key(1, 2, 2, 0, 0, 0, 0), "dmCustomFsrPending"));
    assert(!strcmp(fsr_status_key(1, 2, -1, 2, 1, 1, DM_FSR_TESTPROBE_FALLBACK), "dmCustomFsrFallback"));
    assert(!strcmp(fsr_status_key(1, 2, -1, 2, 1, 1, DM_FSR_TESTPROBE_ENCODED), "dmCustomFsrEncoded"));
    assert(!strcmp(fsr_status_key(1, 2, -1, 2, 1, 0, DM_FSR_TESTPROBE_ENCODED), "dmCustomFsrWaiting"));
    assert(fsr_inside_view(0, 180, 0, 180));
    assert(!fsr_inside_view(-1, 180, 0, 180));
    assert(!fsr_inside_view(1, 180, 0, 180));
    assert(!fsr_inside_view(0, 0, 0, 180));
    assert(!fsr_inside_view(0, 180, -1, 180));
    assert(!fsr_inside_view(INT32_MAX, INT32_MAX, 0, 180));
    touch_tests();
    atomic_store(&g_val[K_FSR], 0);
    atomic_store(&g_pend[K_FSR], -1);
    for (int i = 1; i <= 5; i++) {
        assert(fsr_cycle());
        assert(atomic_load(&g_pend[K_FSR]) == i % 5);
    }
    result = -1;
    assert(!fsr_cycle());
    assert(atomic_load(&g_pend[K_FSR]) == 0);
    result = 0;
    atomic_store(&g_pend[K_FSR], -1);
    atomic_store(&g_fsr_sharp_pending, -1);
}

static void write_setting(const char *dir, const char *value) {
    char path[1100];
    snprintf(path, sizeof path, "%s/sw_custom.txt", dir);
    FILE *f = fopen(path, "w");
    assert(f && fprintf(f, "fsr_upscale=%s\n", value) > 0);
    assert(fclose(f) == 0);
}

static void write_sharp_setting(const char *dir, const char *value) {
    char path[1100];
    snprintf(path, sizeof path, "%s/sw_custom.txt", dir);
    FILE *f = fopen(path, "w");
    assert(f && fprintf(f, "fsr_upscale=0\nfsr_sharpness=%s\n", value) > 0);
    assert(fclose(f) == 0);
}

static int has_fsr_key(const char *dir) {
    char path[1100], line[128];
    snprintf(path, sizeof path, "%s/sw_custom.txt", dir);
    FILE *f = fopen(path, "r");
    assert(f);
    int found = 0;
    while (fgets(line, sizeof line, f))
        if (!strncmp(line, "fsr_upscale=", 12)) found = 1;
    assert(fclose(f) == 0);
    return found;
}

#ifndef DM_FSR_CHOICE_TEST
int main(void) {
    char dir[] = "/tmp/dm-custom-fsr-XXXXXX";
    assert(mkdtemp(dir));
    dm_custom_init(dir);
    load_once();
    assert(calls == 1 && requested == 1 && level == 2);
    assert(atomic_load(&g_val[K_FSR]) == 3 && !atomic_load(&g_fsr_explicit));
    input_tests();
    calls = 0;
    assert(calls == 0 && !atomic_load(&g_fsr_explicit));
    atomic_store(&g_pend[key_index("auto_mana")], 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(calls == 0 && !has_fsr_key(dir));
    atomic_store(&g_loaded, 0);
    load_once();
    assert(calls == 1 && requested == 1 && level == 2 && !atomic_load(&g_fsr_explicit));
    calls = 0;
    // Explicitly choosing Default must override the marker, even from 0.
    atomic_store(&g_pend[K_FSR], 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(calls == 1 && requested == 0 && level == 0 && has_fsr_key(dir));
    atomic_store(&g_pend[K_FSR], 2);
    assert(calls == 1 && custom_pending_dirty());
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    assert(calls == 1 && atomic_load(&g_val[K_FSR]) == 0 && !custom_pending_dirty());
    atomic_store(&g_pend[K_FSR], 2);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(calls == 2 && requested == 1 && level == 1);
    assert(atomic_load(&g_val[K_FSR]) == 2);
    atomic_store(&g_loaded, 0);
    load_once();
    assert(calls == 3 && requested == 1 && level == 1);
    dm_custom_on_uimsg("OptionsPanelMessage", "ResetToDefaults", NULL);
    assert(calls == 3 && atomic_load(&g_pend[K_FSR]) == -1);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    assert(calls == 3 && atomic_load(&g_val[K_FSR]) == 2);
    dm_custom_on_uimsg("OptionsPanelMessage", "ResetToDefaults", NULL);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(calls == 3 && requested == 1 && level == 1 && atomic_load(&g_val[K_FSR]) == 2);
    const char *invalid[] = { "-1", "5", "2x", "", "99999999999999999999999" };
    for (unsigned i = 0; i < sizeof invalid / sizeof *invalid; i++) {
        write_setting(dir, invalid[i]);
        atomic_store(&g_loaded, 0);
        load_once();
        assert(atomic_load(&g_val[K_FSR]) == 0 && requested == 0 && level == 0);
    }
    result = -1;
    write_setting(dir, "3");
    atomic_store(&g_loaded, 0);
    load_once();
    assert(requested == 0 && level == 0); // A rejected renderer call fails closed.
    result = 0;
    const char *bad_sharp[] = { "", "  ", "-1", "4", "2x", "99999999999999999999999" };
    for (unsigned i = 0; i < sizeof bad_sharp / sizeof *bad_sharp; ++i) {
        write_sharp_setting(dir, bad_sharp[i]);
        atomic_store(&g_loaded, 0);
        load_once();
        assert(fsr_shown() == 0 && fsr_sharp_shown() == 2);
        assert(!atomic_load(&g_fsr_sharp_explicit));
    }
    const char *bad_five[] = { "", "-1", "5", "2x", "99999999999999999999999" };
    for (unsigned i = 0; i < sizeof bad_five / sizeof *bad_five; ++i) {
        char path[1100]; snprintf(path, sizeof path, "%s/sw_custom.txt", dir);
        FILE *f = fopen(path, "w");
        assert(f && fprintf(f, "fsr_upscale=3\nfsr_sharpness5=%s\n", bad_five[i]) > 0);
        assert(fclose(f) == 0);
        atomic_store(&g_loaded, 0); load_once();
        assert(!requested && !fsr_shown() && atomic_load(&g_fsr_sharp5) == -1);
    }
    for (int sharp = 0; sharp < 4; ++sharp) {
        char legacy[2] = { (char)('1' + sharp), 0 };
        write_setting(dir, legacy);
        atomic_store(&g_loaded, 0);
        load_once();
        assert(fsr_shown() == sharp + 1 && fsr_sharp_shown() == sharp);
        int before = calls;
        assert(fsr_select_upscaler(0));
        assert(fsr_shown() == 0 && fsr_sharp_shown() == sharp && calls == before);
        assert(!fsr_select_sharp(2));
        assert(fsr_select_upscaler(1));
        assert(fsr_shown() == sharp + 1 && fsr_sharp_shown() == sharp);
        assert(fsr_select_sharp((sharp + 1) % 4));
        dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
        assert(fsr_shown() == sharp + 1 && fsr_sharp_shown() == sharp && calls == before);
        assert(fsr_select_upscaler(0));
        dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
        assert(calls == before + 1 && requested == 0);
        atomic_store(&g_loaded, 0);
        load_once();
        assert(fsr_shown() == 0 && fsr_sharp_shown() == sharp);
        before = calls;
        assert(fsr_select_upscaler(1) && fsr_shown() == sharp + 1);
        assert(calls == before);
        dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
        assert(calls == before + 1 && requested == 1 && level == sharp);
        dm_custom_on_uimsg("OptionsPanelMessage", "ResetToDefaults", NULL);
        assert(fsr_shown() == sharp + 1 && fsr_sharp_shown() == sharp && calls == before + 1);
        dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
        assert(fsr_shown() == sharp + 1 && fsr_sharp_shown() == sharp);
    }
    // The old 20% strength must remain exact until a five-stop value is
    // explicitly picked; each new value then survives apply and restart.
    for (int five = 0; five < 5; ++five) {
        write_setting(dir, "2");
        atomic_store(&g_loaded, 0); load_once();
        assert(!five_domain && level == 1 && fsr_five_shown() == 5);
        assert(fsr_select_five(five) && custom_pending_dirty());
        dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
        assert(!five_domain && level == 1 && fsr_five_shown() == 5);
        assert(fsr_select_five(five));
        dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
        assert(five_domain && requested && five_level == five);
        atomic_store(&g_loaded, 0); load_once();
        assert(five_domain && requested && five_level == five && fsr_five_shown() == five);
        assert(fsr_select_upscaler(0));
        assert(!fsr_select_five((five + 1) % 5));
        dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
        atomic_store(&g_loaded, 0); load_once();
        assert(five_domain && !requested && five_level == five);
        assert(fsr_select_upscaler(1));
        dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
        assert(five_domain && requested && five_level == five);
    }
    char path[1100];
    snprintf(path, sizeof path, "%s/sw_custom.txt", dir);
    // A prior marker may already have enabled FSR; saved Default must win.
    write_setting(dir, "0");
    requested = 1; level = 1;
    atomic_store(&g_loaded, 0);
    load_once();
    assert(requested == 0 && atomic_load(&g_val[K_FSR]) == 0);
    assert(atomic_load(&g_fsr_explicit));
    fsr_sync();
    assert(atomic_load(&g_val[K_FSR]) == 0);
    // Reset and applying an unrelated setting cannot change hidden values.
    FILE *saved = fopen(path, "w");
    assert(saved && fputs("fsr_upscale=3\nfsr_sharpness=1\nfsr_sharpness5=4\n", saved) >= 0);
    assert(fclose(saved) == 0);
    atomic_store(&g_loaded, 0); load_once();
    int saved_calls = calls;
    dm_custom_on_uimsg("OptionsPanelMessage", "ResetToDefaults", NULL);
    assert(atomic_load(&g_pend[K_FSR]) == -1 &&
           atomic_load(&g_fsr_sharp_pending) == -1 &&
           atomic_load(&g_fsr_sharp5_pending) == -1);
    atomic_store(&g_pend[key_index("auto_mana")], 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(calls == saved_calls);
    char persisted[2048];
    saved = fopen(path, "r"); assert(saved);
    size_t read = fread(persisted, 1, sizeof persisted - 1, saved);
    assert(!ferror(saved) && fclose(saved) == 0);
    persisted[read] = 0;
    assert(strstr(persisted, "fsr_upscale=3\n") &&
           strstr(persisted, "fsr_sharpness=1\n") &&
           strstr(persisted, "fsr_sharpness5=4\n"));
    atomic_store(&g_loaded, 0); load_once();
    assert(atomic_load(&g_val[K_FSR]) == 3 && atomic_load(&g_fsr_sharp) == 2 &&
           atomic_load(&g_fsr_sharp5) == 4);
    // A non-file settings path fails closed rather than treating it as absent.
    assert(unlink(path) == 0 && mkdir(path, 0700) == 0);
    requested = 1;
    atomic_store(&g_loaded, 0);
    load_once();
    assert(requested == 0 && atomic_load(&g_val[K_FSR]) == 0);
    assert(atomic_load(&g_fsr_explicit));
    assert(rmdir(path) == 0 && rmdir(dir) == 0);
    puts("PASS experimental FSR settings transaction and mock renderer");
    return 0;
}
#endif
#endif
