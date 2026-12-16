// Exercise the actual diagnostic widget ancestry, clipping and category guards.
#include "../dm_custom.c"
#include <assert.h>

#if !defined(DM_DROPDOWN_DIAGNOSTIC) || !CUSTOM_FSR_PROBE
#error "compile as a diagnostic Android Debug testprobe"
#endif

module_t g_mod[MAX_MOD];
int g_nmod, g_game_rev = 35;
uint64_t dm_ga(uint64_t off) { return off; }
static uint32_t ui_generation = 1;
uint32_t dm_ui_gen(void) { return ui_generation; }
uint64_t dm_wref_get(dm_wref *r) { return r->w; }
int dm_ui_unstable(void) { return 0; }
static uint64_t pad_event;
static int pad_mode, wheel_events;
int dm_padmode_current(void) { return pad_mode; }
uint64_t dm_padmode_page_keys(uint64_t keys) {
    uint64_t event = pad_event & keys; pad_event = 0; return event;
}
void dm_padmode_page_pulse(uint64_t keys) { (void)keys; }
uint64_t dm_padmode_page_held(void) { return 0; }
uint64_t dm_guest_frame(void) { return 100; }
void dm_ui_wheel_on(uint64_t w, int direction) { (void)w; (void)direction; wheel_events++; }
static int locked, modal, touch;
static int configured = 1;
int dm_settings_probe_configured(void) { return configured; }
const char *dm_str(uint8_t *base, const char *key) { (void)base; return key; }
const char *dm_ui(const char *key) { return key; }
int dm_ui_top_chk_on(void) { return 0; }
void dm_ui_top_chk(uint64_t root, const char *name, uint64_t got) {
    (void)root; (void)name; (void)got;
}
const char *dm_save_commitdir(void) { return NULL; }
int dm_lang_group(void) { return DM_LG_EN; }
void dm_cam_set_mode(int mode) { (void)mode; }
void dm_3d_quality_mode_set(int mode) { (void)mode; }
void dm_3d_scale_level_set(int level) { (void)level; }
int dm_3d_quality_mode_get(void) { return 0; }
float dm_3d_scale_cur(void) { return 1; }
double front_display_refresh(char *name, size_t n) { (void)name; (void)n; return 60; }
int dm_fsr_testprobe_set(int requested, int level) { (void)requested; (void)level; return 0; }
int dm_fsr_testprobe_get(int *requested, int *level, int *status) {
    *requested = 0; *level = 0; *status = DM_FSR_TESTPROBE_OFF; return 0;
}
int dm_fsr_testprobe_set5(int requested, int level) { (void)requested; (void)level; return 0; }
int dm_fsr_testprobe_get5(int *requested, int *level, int *status) {
    *requested = 0; *level = 0; *status = DM_FSR_TESTPROBE_OFF; return 0;
}
int dm_android_touch_ui_change_begin(void) { if (locked) return 0; locked = 1; return 1; }
void dm_android_touch_ui_change_end(void) { assert(locked); locked = 0; }
int dm_ui_custom_category_blocked(uint64_t root) { (void)root; return modal; }
int dm_ui_touch_active(void) { return touch; }
static void layout(uint64_t w) { (void)w; assert(!locked); }

int main(void) {
    uint64_t root[32] = {0}, page[32] = {0}, rows[32] = {0}, view[32] = {0};
    uint64_t scroll[32] = {0}, popup[32] = {0}, section[10][32] = {{0}}, vt[96] = {0};
    uint64_t dropdown[300] = {0}, button[32] = {0}, status[32] = {0};
    uint64_t selector[32] = {0}, fps[400] = {0}, fps_text[32] = {0}, fps_label[32] = {0};
    uint64_t mocks[3][32] = {{0}};
    const char status_line[] = "dmDdpApplied A  dmDdpPending A  dmDdpDisplay ?";
    uint64_t root_children[] = {(uintptr_t)page, (uintptr_t)popup};
    uint64_t page_children[] = {(uintptr_t)rows};
    uint64_t row_children[] = {(uintptr_t)section[0], (uintptr_t)section[1],
                               (uintptr_t)section[2], (uintptr_t)section[3],
                               (uintptr_t)section[4], (uintptr_t)section[5], (uintptr_t)section[6],
                               (uintptr_t)section[7], (uintptr_t)section[8], (uintptr_t)section[9],
                               (uintptr_t)selector};
    uint64_t graphic_children[] = {(uintptr_t)dropdown, (uintptr_t)button, (uintptr_t)status,
                                   (uintptr_t)fps, (uintptr_t)fps_text, (uintptr_t)fps_label,
                                   (uintptr_t)mocks[0], (uintptr_t)mocks[1], (uintptr_t)mocks[2]};
    const char *names[] = {"TouchCustomSectionGraphics", "TouchCustomSectionGameplay",
                           "TouchCustomSectionInterface", "TouchCustomSectionGeneral",
                           "TouchChoicePage0", "TouchChoicePage1", "TouchChoicePage2",
                           "TouchChoicePage3", "TouchChoicePage4", "TouchChoicePage5"};
    g_nmod = 1; strcpy(g_mod[0].name, "main");
    g_mod[0].base = calloc(1, 0x2f05460);
    assert(g_mod[0].base);
    uintptr_t base = (uintptr_t)g_mod[0].base;
    *(uint64_t *)(base + 0x2f05458) = (uintptr_t)root;
    vt[2] = (uintptr_t)layout;
    root[11] = (uintptr_t)root_children; root[12] = 2;
    page[0] = (uintptr_t)vt; page[1] = (uintptr_t)"VideoOptionsPanel"; page[10] = 1;
    page[11] = (uintptr_t)page_children; page[12] = 1;
    rows[1] = (uintptr_t)"TouchCustomRows"; rows[6] = (uintptr_t)view;
    rows[10] = 1; rows[11] = (uintptr_t)row_children; rows[12] = 11;
    view[6] = (uintptr_t)scroll; view[10] = 1;
    scroll[1] = (uintptr_t)"ScrollView"; scroll[10] = 1;
    *(int32_t *)((char *)scroll + 0x7c) = 500;
    popup[1] = (uintptr_t)"DropdownListContents";
    for (int i = 0; i < 10; ++i) {
        section[i][0] = (uintptr_t)vt; section[i][1] = (uintptr_t)names[i];
        section[i][6] = (uintptr_t)rows; section[i][10] = 0x101;
        *(int32_t *)((char *)section[i] + 0x70) = i ? 99999 : 0;
    }
    section[0][11] = (uintptr_t)graphic_children; section[0][12] = 9;
    dropdown[0] = base + 0x20baff8; dropdown[1] = (uintptr_t)"TouchDdpDropdown";
    dropdown[6] = (uintptr_t)section[0]; dropdown[10] = 1;
    *(int32_t *)((char *)dropdown + 0x74) = 100;
    *(int32_t *)((char *)dropdown + 0x78) = 610;
    *(int32_t *)((char *)dropdown + 0x7c) = 100;
    button[0] = base + 0x20b7b00; button[1] = (uintptr_t)"TouchDdpSetB";
    button[6] = (uintptr_t)section[0]; button[10] = 1;
    *(int32_t *)((char *)button + 0x74) = 250;
    *(int32_t *)((char *)button + 0x7c) = 100;
    status[0] = base + 0x20ba4c8; status[1] = (uintptr_t)"TouchDdpStatus";
    status[6] = (uintptr_t)section[0]; status[10] = 1;
    *(int32_t *)((char *)status + 0x74) = 350;
    *(int32_t *)((char *)status + 0x7c) = 80;
    status[17] = (uintptr_t)status_line; status[18] = strlen(status_line);
    selector[0] = (uintptr_t)vt; selector[1] = (uintptr_t)"TouchCustomSel";
    selector[6] = (uintptr_t)rows; selector[10] = 1;
    fps[0] = base + 0x20bc110; fps[1] = (uintptr_t)"TouchCustom_eco_fps";
    fps[6] = (uintptr_t)section[0]; fps[10] = 1;
    fps_text[1] = (uintptr_t)"TouchCustom_eco_fps_Text";
    fps_text[6] = (uintptr_t)section[0]; fps_text[10] = 1;
    fps_label[1] = (uintptr_t)"TouchCustom_eco_fps_60_Label";
    fps_label[6] = (uintptr_t)section[0]; fps_label[10] = 1;
    *(int32_t *)((char *)fps_text + 0x74) = 1248;
    *(int32_t *)((char *)fps_text + 0x7c) = 180;
    *(int32_t *)((char *)fps_label + 0x74) = 1303;
    *(int32_t *)((char *)fps_label + 0x78) = 120;
    *(int32_t *)((char *)fps_label + 0x7c) = 70;
    const char *mock_names[] = {"TouchDdpApply", "TouchDdpDiscard", "TouchDdpDefault"};
    for (int i = 0; i < 3; ++i) {
        mocks[i][0] = base + 0x20b7b00; mocks[i][1] = (uintptr_t)mock_names[i];
        mocks[i][6] = (uintptr_t)section[0]; mocks[i][10] = 1;
        *(int32_t *)((char *)mocks[i] + 0x74) = 280 + 30 * i;
        *(int32_t *)((char *)mocks[i] + 0x7c) = 30;
    }

    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(ddf_focus_target((uintptr_t)page, 0) == (uintptr_t)dropdown);
    assert(ddf_focus_target((uintptr_t)page, 1) == (uintptr_t)button);
    assert(ddf_focus_target((uintptr_t)page, 2) == (uintptr_t)mocks[0]);
    assert(fsr_row_visible((uintptr_t)page, (uintptr_t)dropdown));
    *(int32_t *)((char *)view + 0x74) = -101;
    assert(!fsr_row_visible((uintptr_t)page, (uintptr_t)dropdown));
    *(int32_t *)((char *)view + 0x74) = -100;
    assert(fsr_row_visible((uintptr_t)page, (uintptr_t)dropdown));
    *(int32_t *)((char *)view + 0x74) = 0;
    dropdown[0] = base + 1;
    assert(!ddf_focus_target((uintptr_t)page, 0));
    dropdown[0] = base + 0x20baff8;
    button[6] = (uintptr_t)section[1];
    assert(!ddf_focus_target((uintptr_t)page, 1));
    button[6] = (uintptr_t)section[0];
    popup[10] = 1;
    assert(ddf_block_host_transaction());
    atomic_store(&g_loaded, 1);
    for (int i = 0; i < NK; ++i) { atomic_store(&g_val[i], 0); atomic_store(&g_pend[i], -1); }
    int setting = key_index("auto_mana");
    atomic_store(&g_val[setting], 1); atomic_store(&g_pend[setting], 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(atomic_load(&g_val[setting]) == 1 && atomic_load(&g_pend[setting]) == 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    assert(atomic_load(&g_pend[setting]) == 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "ResetToDefaults", NULL);
    assert(atomic_load(&g_pend[setting]) == 0);
    configured = 0;
    assert(!ddf_block_host_transaction());
    configured = 1; g_game_rev = 33;
    assert(!ddf_block_host_transaction());
    g_game_rev = 35; page[10] = 0;
    assert(!ddf_block_host_transaction());
    page[10] = 1;
    popup[10] = 0;
    assert(!ddf_block_host_transaction());
    configured = 0;
    ddf_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(!atomic_load(&g_ddf_guard_armed));
    configured = 1; g_game_rev = 33;
    ddf_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(!atomic_load(&g_ddf_guard_armed));
    g_game_rev = 35;
    ddf_pump((uintptr_t)root, (uintptr_t)page, 1);
    assert(!atomic_load(&g_ddf_guard_armed));
    assert(g_ddf_readiness == 1);
    ddf_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(atomic_load(&g_ddf_guard_armed));
    // The dropdown lacks a valid embedded text widget in this synthetic tree.
    // A valid in-view status is still processed; native text stays untouched.
    assert(g_ddf_readiness == 30); // text=0, status=1, status-in-view=1, dropdown-in-view=1
    assert(g_ddf.sync_display && g_ddf.displayed == -1);
    *(int32_t *)((char *)status + 0x74) = 480;
    ddf_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_ddf_readiness == 26); // status is clipped
    *(int32_t *)((char *)status + 0x74) = 350;
    status[0] = base + 1;
    ddf_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_ddf_readiness == 24); // wrong status class
    status[0] = base + 0x20ba4c8;
    assert(ddf_block_host_transaction());
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchDdpSentinel");
    assert(!atomic_load(&g_ddf_fault));
    atomic_store(&g_ddf_popup_observed, 1);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchDdpSentinel");
    assert(atomic_load(&g_ddf_fault));
    configured = 0; page[10] = 0; g_game_rev = 33;
    assert(ddf_block_host_transaction());
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    dm_custom_on_uimsg("OptionsPanelMessage", "ResetToDefaults", NULL);
    assert(atomic_load(&g_val[setting]) == 1 && atomic_load(&g_pend[setting]) == 0);
    configured = 1; page[10] = 1; g_game_rev = 35;
    atomic_store(&g_ddf_guard_armed, 0); atomic_store(&g_ddf_fault, 0);
    popup[10] = 1;
    atomic_store(&g_category_request, 1);
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(atomic_load(&g_category_request) == -1);
    popup[10] = 0;
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    assert(atomic_load(&g_pend[setting]) == -1);
    atomic_store(&g_category_request, 1);
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 1);
    assert(!ddf_focus_target((uintptr_t)page, 0));
    configured = 0; popup[10] = 1;
    atomic_store(&g_category_request, 0);
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(atomic_load(&g_category_request) == -1);
    // On a controller rebuild the real FPS row is below the fixture. The
    // actual pump must frame the dropdown without scrolling toward FPS, and
    // must not activate it when A is pressed.
    configured = 1; popup[10] = 0; pad_mode = 1; ui_generation++;
    atomic_store(&g_pend[K_FPS], -1);
    dm_custom_ui_pump((uintptr_t)root);
    assert(*(int32_t *)((char *)selector + 0x74) == 90);
    assert(wheel_events == 0);
    pad_event = DM_BTN_A;
    dm_custom_ui_pump((uintptr_t)root);
    assert(!atomic_load(&g_ddf_command) && atomic_load(&g_pend[K_FPS]) == -1);
    assert(wheel_events == 0);
    for (int i = 0; i < 4; ++i) {
        pad_event = DM_BTN_DOWN;
        dm_custom_ui_pump((uintptr_t)root);
    }
    assert(*(int32_t *)((char *)selector + 0x74) == 330);
    assert(wheel_events == 0);
    pad_event = DM_BTN_DOWN;
    dm_custom_ui_pump((uintptr_t)root);
    assert(*(int32_t *)((char *)selector + 0x74) == 1238);
    assert(wheel_events == 1);
    pad_event = DM_BTN_UP;
    dm_custom_ui_pump((uintptr_t)root);
    assert(*(int32_t *)((char *)selector + 0x74) == 330);
    free((void *)base);
    puts("dropdown fixture routing: ok");
    return 0;
}
