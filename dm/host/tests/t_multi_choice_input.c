// Test the real composite widgets and the existing Custom pending transaction.
#define DM_FSR_CHOICE_TEST 1
#include "t_custom_fsr_probe.c"
#ifdef NDEBUG
// The implementation above was compiled as release; keep the tests active.
#undef NDEBUG
#include <assert.h>
#endif

static int multi_test_pump(uint64_t root, uint64_t page, int category) {
    if (g_multi_menu || g_choice_section >= 4) {
        if (custom_category_update(root, page) < 0) return 0;
        if (g_choice_section >= 4) { choice_page_pump(root, page, category, g_choice_section); return 1; }
    }
    return multi_choices_pump(root, page, category);
}
#define multi_choices_pump multi_test_pump

int main(void) {
    char dir[] = "/tmp/dm-multi-choice-XXXXXX";
    assert(mkdtemp(dir)); dm_custom_init(dir); load_once();
    uintptr_t base = (uintptr_t)calloc(1, 0x211e000); assert(base);
    g_nmod = 1; strcpy(g_mod[0].name, "main"); g_mod[0].base = (void *)base;
    *(uint64_t *)(base + 0x20b7b00 + 0x10) = (uintptr_t)mock_layout;
    *(uint64_t *)(base + 0x20b7b00 + 0x48) = (uintptr_t)mock_hit;
    *(uint64_t *)(base + 0x20ba4c8 + 0x10) = (uintptr_t)mock_layout;
    *(int32_t *)(base + 0x211da38) = 1600;
    *(int32_t *)(base + 0x211da3c) = 1400;
    uint64_t root[32] = {0}, page[64] = {0}, rows[32] = {0}, view[32] = {0};
    uint64_t scroll[32] = {0}, sections[11][32] = {{0}}, vt[96] = {0}, selector[32] = {0}, marker[32] = {0};
    uint64_t widgets[64][32] = {{0}}, graphics[64] = {0}, general[48] = {0};
    uint64_t choices[7][14] = {{0}}, values[20][32] = {{0}};
    char value_names[20][48]; int choice_count[7] = {0}, value_count = 0;
    char names[64][48]; int used = 0, gn = 0, hn = 0;
    uint64_t root_children[] = {(uintptr_t)page}, page_children[] = {(uintptr_t)rows};
    uint64_t row_children[] = {(uintptr_t)sections[0], (uintptr_t)sections[1],
                               (uintptr_t)sections[2], (uintptr_t)sections[3],
                               (uintptr_t)sections[4], (uintptr_t)sections[5], (uintptr_t)sections[6],
                               (uintptr_t)sections[7], (uintptr_t)sections[8], (uintptr_t)sections[9], (uintptr_t)sections[10],
                               (uintptr_t)selector, (uintptr_t)marker};
    const char *section_names[] = {"TouchCustomSectionGraphics", "TouchCustomSectionGameplay",
                                   "TouchCustomSectionInterface", "TouchCustomSectionGeneral",
                                   "TouchChoicePage0", "TouchChoicePage1", "TouchChoicePage2",
                                   "TouchChoicePage3", "TouchChoicePage4", "TouchChoicePage5", "TouchChoicePage6"};
    vt[2] = (uintptr_t)mock_layout; vt[9] = (uintptr_t)mock_hit;
    root[11] = (uintptr_t)root_children; root[12] = 1;
    page[0] = (uintptr_t)vt; page[1] = (uintptr_t)"VideoOptionsPanel";
    page[10] = 1; page[11] = (uintptr_t)page_children; page[12] = 1;
    rows[1] = (uintptr_t)"TouchCustomRows"; rows[6] = (uintptr_t)view;
    rows[10] = 1; rows[11] = (uintptr_t)row_children; rows[12] = 13;
    view[6] = (uintptr_t)scroll; view[10] = 1;
    scroll[0] = (uintptr_t)vt; scroll[1] = (uintptr_t)"ScrollView"; scroll[10] = 1;
    *(int32_t *)((char *)scroll + 0x78) = 1500;
    *(int32_t *)((char *)scroll + 0x7c) = 1200;
    for (int i = 0; i < 11; ++i) {
        sections[i][0] = (uintptr_t)vt; sections[i][1] = (uintptr_t)section_names[i];
        sections[i][6] = (uintptr_t)rows; sections[i][10] = 0x101;
        *(int32_t *)((char *)sections[i] + 0x70) = i ? 99999 : 0;
    }
    selector[0] = (uintptr_t)vt; selector[1] = (uintptr_t)"TouchCustomSel";
    selector[6] = (uintptr_t)rows; selector[10] = 1;
    marker[0] = (uintptr_t)vt; marker[1] = (uintptr_t)"TouchCustomCategoryActive";
    marker[6] = (uintptr_t)rows; marker[10] = 1;
    *(int32_t *)((char *)marker + 0x70) = 99999;
    *(int32_t *)((char *)marker + 0x78) = 772;
    *(int32_t *)((char *)marker + 0x7c) = 198;
    for (int kind = 0; kind <= 6; ++kind) {
        if (multi_key(kind) < 0) continue;
        int category = multi_category(kind), total = kind == 0 ? 4 : kind == 3 ? 6 : kind == 6 ? 2 : 3;
        int key = multi_key(kind);
        for (int i = -1; i < total * 2 + 1 + ((kind == 1 || kind == 2) ? total : 0); ++i) {
            assert(used < 64);
            int text = i < 0 || i >= total * 2 + 1;
            if (i < 0) snprintf(names[used], sizeof names[used], "TouchCustom_%s_Text", k_keys[key]);
            else if (i < total) snprintf(names[used], sizeof names[used], "TouchChoiceSelected%d%d", kind, i);
            else if (i < total * 2) snprintf(names[used], sizeof names[used], "TouchChoiceItem%d%d", kind, i - total);
            else if (i == total * 2) snprintf(names[used], sizeof names[used], "TouchChoiceClose%d", kind);
            else snprintf(names[used], sizeof names[used], "TouchChoiceHint%d%d", kind, i - total * 2 - 1);
            uint64_t *w = widgets[used];
            w[0] = base + (text ? 0x20ba4c8 : 0x20b7b00);
            int choice = i >= total && i <= total * 2;
            w[1] = (uintptr_t)names[used]; w[6] = (uintptr_t)sections[choice ? 4 + kind : category]; w[10] = 0x101;
            *(int32_t *)((char *)w + 0x70) = i < 0 ? 0 : 99999;
            *(int32_t *)((char *)w + 0x74) = i < 0 || i < total ? 100 :
                i < total * 2 ? 400 + ((i - total) / 2) * 160 : 900;
            *(int32_t *)((char *)w + 0x78) = 600;
            *(int32_t *)((char *)w + 0x7c) = 100;
            *(float *)((char *)w + 0x80) = choice ? 1.10f : 1.25f;
            if (choice) choices[kind][choice_count[kind]++] = (uintptr_t)w;
            else if (category == 0) graphics[gn++] = (uintptr_t)w; else general[hn++] = (uintptr_t)w;
            used++;
        }
    }
    sections[0][11] = (uintptr_t)graphics; sections[0][12] = gn;
    sections[3][11] = (uintptr_t)general; sections[3][12] = hn;
    for (int kind = 0; kind <= 6; ++kind) {
        if (multi_key(kind) < 0) continue;
        int total = kind == 0 ? 4 : kind == 3 ? 6 : kind == 6 ? 2 : 3;
        for (int i = 0; i < total; ++i) {
            uint64_t *v = values[value_count];
            snprintf(value_names[value_count], sizeof value_names[value_count], "TouchChoiceCurrent%d%d", kind, i);
            v[0] = base + 0x20ba4c8; v[1] = (uintptr_t)value_names[value_count++];
            v[6] = (uintptr_t)sections[kind + 4]; v[10] = 0x101;
            *(int32_t *)((char *)v + 0x70) = 99999;
            choices[kind][choice_count[kind]++] = (uintptr_t)v;
        }
        sections[kind + 4][11] = (uintptr_t)choices[kind];
        sections[kind + 4][12] = choice_count[kind];
    }
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    // Hidden FSR controls and legacy messages cannot activate a page.
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrOpenU");
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrChoiceS4");
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen4");
    assert(!g_fsr_menu && !g_fsr_choice_command && !g_multi_menu && !g_multi_command);
    assert(!*(uint8_t *)((char *)sections[8] + 0x50));
    assert(!*(uint8_t *)((char *)sections[9] + 0x50));
    custom_category_marker((uintptr_t)root, (uintptr_t)page, 0);
    assert(*(int32_t *)((char *)marker + 0x70) == 0);
    touch_busy = 1;
    custom_category_marker((uintptr_t)root, (uintptr_t)page, 3);
    assert(*(int32_t *)((char *)marker + 0x70) == 0);
    touch_busy = 0;
    custom_category_marker((uintptr_t)root, (uintptr_t)page, 3);
    assert(*(int32_t *)((char *)marker + 0x70) == 816 &&
           *(int32_t *)((char *)marker + 0x74) == 224);
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    // The guest hit test, not a comparison of differently scaled layout
    // rectangles, decides whether the selector is actually within the clip.
    *(int32_t *)((char *)scroll + 0x78) = 1000;
    mock_viewport_adjust = 500;
    assert(custom_choice_widget((uintptr_t)page, "TouchChoiceSelected02", 0));
    mock_viewport_adjust = 0;
    assert(!custom_choice_widget((uintptr_t)page, "TouchChoiceSelected02", 0));
    *(int32_t *)((char *)scroll + 0x78) = 1500;
    // A category click wins over a simultaneous request to open a choice.
    atomic_store(&g_multi_menu, 1);
    atomic_store(&g_category_request, 0);
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(!g_multi_menu && g_choice_section == 0);
    // FPS has 120 Hz only when the device refresh supports it.
    uint64_t fps120 = find_w((uintptr_t)page, "TouchChoiceItem03", 0);
    assert(fps120 && !*(uint8_t *)((char *)sections[4] + 0x50));
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    // A held touch or input lock defers the page swap without exposing it.
    touch_busy = 1;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(*(uint8_t *)((char *)sections[0] + 0x50) && !*(uint8_t *)((char *)sections[4] + 0x50));
    touch_busy = 0; input_busy = 1;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(*(uint8_t *)((char *)sections[0] + 0x50) && !*(uint8_t *)((char *)sections[4] + 0x50));
    input_busy = 0;
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_choice_section == 4 && *(uint8_t *)((char *)sections[4] + 0x50));
    assert(!*(uint8_t *)((char *)sections[0] + 0x50));
    assert(*(int32_t *)((char *)sections[0] + 0x70) == 99999);
    assert(*(int32_t *)((char *)sections[4] + 0x70) == 0);
    assert(!custom_choice_widget((uintptr_t)page, "TouchChoiceSelected02", 0));
    int item_width, item_height;
    assert(choice_scaled_size(find_w((uintptr_t)page, "TouchChoiceItem00", 0), &item_width, &item_height));
    assert(item_width < 700 && item_height < 160);
    uint64_t first_item = find_w((uintptr_t)page, "TouchChoiceItem00", 0);
    *(int32_t *)(first_item + 0x78) = 1000; // Unknown button geometry must not overlap-select.
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoicePick00");
    choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(g_multi_menu == 1 && atomic_load(&g_pend[K_FPS]) == -1);
    *(int32_t *)(first_item + 0x78) = 600;
    // Busy target and a separate malformed but inert item: preserve the
    // touch command and process it only once the target is visible again.
    uint64_t item1 = find_w((uintptr_t)page, "TouchChoiceItem01", 0);
    uint64_t item2 = find_w((uintptr_t)page, "TouchChoiceItem02", 0);
    uint64_t item2_class = *(uint64_t *)item2;
    *(uint8_t *)(item2 + 0x50) = 0;
    *(uint64_t *)item2 = (uintptr_t)vt;
    *(uint8_t *)(item1 + 0x50) = 0;
    input_busy = 1;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoicePick01");
    choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(g_multi_menu == 1 && atomic_load(&g_multi_command) == 101);
    assert(atomic_load(&g_pend[K_FPS]) == -1);
    input_busy = 0;
    choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(!g_multi_menu && atomic_load(&g_pend[K_FPS]) == 1);
    *(uint64_t *)item2 = item2_class;
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_choice_section == 4 && g_multi_menu == 1);
    // The corresponding controller edge is deferred, not replayed twice.
    pad_mode = 1; g_multi_item = 0;
    *(uint8_t *)(first_item + 0x50) = 0; input_busy = 1;
    pad_event = DM_BTN_A;
    choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(g_multi_menu == 1 && g_pad_choice.command == 100);
    input_busy = 0; choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(!g_multi_menu && !g_pad_choice.command && atomic_load(&g_pend[K_FPS]) == 0);
    pad_mode = 0;
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    // Back closes the page and cancels a deferred item press.
    pad_mode = 1; g_multi_item = 0;
    *(uint8_t *)(first_item + 0x50) = 0; input_busy = 1;
    pad_event = DM_BTN_A; choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(g_pad_choice.command == 100);
    pad_event = DM_BTN_B; choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(!g_multi_menu && !g_pad_choice.command);
    input_busy = 0; pad_mode = 0;
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(atomic_load(&g_pend[K_FPS]) == -1);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    // Controller focus requests bounded scroll toward an off-screen item.
    pad_mode = 1; *(int32_t *)((char *)view + 0x74) = -800;
    wheel_events = 0; mock_frame += 4;
    choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(wheel_events == 1 && wheel_direction == 1);
    pad_mode = 0; *(int32_t *)((char *)view + 0x74) = 0;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoicePick03");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_multi_menu == 1 && atomic_load(&g_pend[K_FPS]) == -1);
    mock_refresh = 120;
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(*(uint8_t *)(fps120 + 0x50));
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoicePick03");
    touch_busy = 1;
    choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, 4);
    assert(g_multi_menu == 1 && atomic_load(&g_pend[K_FPS]) == -1);
    touch_busy = 0;
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(multi_shown(0) == 3 && !g_multi_menu);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    mock_refresh = 60;
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    atomic_store(&g_val[K_Q3D], 1);
    for (int kind = 0; kind < 3; ++kind) {
        int old = multi_shown(kind), chosen = (old + 1) % multi_count(kind);
        char message[48];
        snprintf(message, sizeof message, "TouchChoiceOpen%d", kind);
        dm_custom_on_uimsg("PanelManager", "ClosePanel", message);
        assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
        assert(g_multi_menu == kind + 1);
        assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
        snprintf(message, sizeof message, "TouchChoicePick%d%d", kind, chosen);
        dm_custom_on_uimsg("PanelManager", "ClosePanel", message);
        assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
        assert(!g_multi_menu && multi_shown(kind) == chosen);
        dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
        assert(multi_shown(kind) == old);
        assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    }
    // Hide is presentation only: pending and committed scale survive mode
    // changes, including when a touch message arrives before mouse-up ends.
    int saved_scale = atomic_load(&g_val[K_SCALE3D]);
    atomic_store(&g_pend[K_SCALE3D], 0);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen6");
    touch_busy = 1;
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(g_multi_ready[6] == CHOICE_BUSY);
    assert(!g_multi_menu && atomic_load(&g_multi_command) == 16);
    touch_busy = 0;
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(g_multi_menu == 7);
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(g_choice_section == 10);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoicePick60");
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(!g_multi_menu && atomic_load(&g_pend[K_Q3D]) == 0);
    assert(atomic_load(&g_pend[K_SCALE3D]) == 0 && atomic_load(&g_val[K_SCALE3D]) == saved_scale);
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    uint64_t scale_label = find_w((uintptr_t)page, "TouchCustom_scale3d_Text", 0);
    uint64_t scale_button = find_w((uintptr_t)page, "TouchChoiceSelected10", 0);
    assert(!*(uint8_t *)(scale_label + 0x50) && !*(uint8_t *)(scale_button + 0x50));
    assert(custom_nav_step((uintptr_t)page, K_BRIGHT, 1) == K_BRIGHT);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen1");
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(!g_multi_menu && atomic_load(&g_pend[K_SCALE3D]) == 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    assert(atomic_load(&g_pend[K_Q3D]) == -1 && atomic_load(&g_pend[K_SCALE3D]) == -1);
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(*(uint8_t *)(scale_label + 0x50));
    assert(custom_nav_step((uintptr_t)page, K_BRIGHT, 1) == K_SCALE3D);
    assert(atomic_load(&g_val[K_SCALE3D]) == saved_scale);
    int lang_before_default = atomic_load(&g_val[0]);
    dm_custom_on_uimsg("OptionsPanelMessage", "ResetToDefaults", NULL);
    assert(atomic_load(&g_pend[K_FPS]) == fps_default());
    assert(atomic_load(&g_pend[K_SCALE3D]) == k_def[K_SCALE3D]);
    assert(atomic_load(&g_pend[K_Q3D]) == 0 && !scale3d_visible());
    assert(atomic_load(&g_pend[K_BRIGHT]) == k_def[K_BRIGHT]);
    assert(atomic_load(&g_pend[0]) == -1 && atomic_load(&g_val[0]) == lang_before_default);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    modal_blocked = 1;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    assert(!multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(!g_multi_menu && !atomic_load(&g_multi_command));
    modal_blocked = 0;
    g_game_rev = 33;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    assert(!multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(!g_multi_menu && !atomic_load(&g_multi_command));
    g_game_rev = 35;
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_multi_menu == 1);
    ui_generation++;
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(!g_multi_menu);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoicePick00");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(atomic_load(&g_pend[K_FPS]) == -1);
    // Controller opens FPS, moves between entries, and B dismisses without a
    // guest back press; a later B with no menu is forwarded.
    pad_mode = 1; ui_generation++;
    dm_custom_ui_pump((uintptr_t)root);
    // An unrelated bad hint must not disable either FPS input route.
    uint64_t hidden_hint = find_w((uintptr_t)page, "TouchChoiceHint10", 0);
    assert(hidden_hint && *(int32_t *)(hidden_hint + 0x70) == 99999);
    uint64_t saved_class = *(uint64_t *)hidden_hint;
    *(uint64_t *)hidden_hint = (uintptr_t)vt;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    dm_custom_ui_pump((uintptr_t)root);
    assert(g_multi_menu == 1 && !atomic_load(&g_multi_command));
    g_multi_menu = 0; dm_custom_ui_pump((uintptr_t)root);
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_multi_menu == 1 && !(pad_event & DM_BTN_A));
    g_multi_menu = 0; dm_custom_ui_pump((uintptr_t)root);
    *(uint64_t *)hidden_hint = saved_class;
    dm_custom_ui_pump((uintptr_t)root);

    // A command already received for FPS survives a transient lock when
    // that button's visibility is being restored; it must not activate it
    // while hidden.
    uint64_t fps_button = find_w((uintptr_t)page, "TouchChoiceSelected02", 0);
    *(uint8_t *)(fps_button + 0x50) = 0;
    input_busy = 1;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu && atomic_load(&g_multi_command) == 10);
    assert(!*(uint8_t *)(fps_button + 0x50));
    input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(g_multi_menu == 1 && !atomic_load(&g_multi_command) && *(uint8_t *)(fps_button + 0x50));
    g_multi_menu = 0; dm_custom_ui_pump((uintptr_t)root);

    // A controller press is retained as an edge, not repeated while held.
    *(uint8_t *)(fps_button + 0x50) = 0;
    input_busy = 1;
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu && g_pad_choice.command == 10 && !(pad_event & DM_BTN_A));
    dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu && g_pad_choice.command == 10);
    input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(g_multi_menu == 1 && !g_pad_choice.command);
    g_multi_menu = 0; dm_custom_ui_pump((uintptr_t)root);

    // Discard cancels deferred activations before a later retry.
    *(uint8_t *)(fps_button + 0x50) = 0;
    input_busy = 1;
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_pad_choice.command == 10);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_pad_choice.command && !g_multi_menu);
    // A visible malformed sibling can overlap the target: fail closed.
    uint64_t sibling = find_w((uintptr_t)page, "TouchChoiceSelected00", 0);
    uint64_t sibling_class = *(uint64_t *)sibling;
    *(uint64_t *)sibling = (uintptr_t)vt;
    *(int32_t *)(sibling + 0x70) = 700;
    *(uint8_t *)(sibling + 0x50) = *(uint8_t *)(sibling + 0x51) = 1;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen0");
    dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu && !atomic_load(&g_multi_command));
    *(uint64_t *)sibling = sibling_class;
    *(int32_t *)(sibling + 0x70) = 99999;
    *(uint8_t *)(sibling + 0x50) = *(uint8_t *)(sibling + 0x51) = 0;
    dm_custom_ui_pump((uintptr_t)root);
    // Navigation, modal presentation, and a UI generation change cancel
    // deferred presses instead of replaying them in a different context.
    *(uint8_t *)(fps_button + 0x50) = 0; input_busy = 1;
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_pad_choice.command);
    pad_event = DM_BTN_DOWN; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_pad_choice.command);
    input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu);
    pad_event = DM_BTN_UP; dm_custom_ui_pump((uintptr_t)root);
    *(uint8_t *)(fps_button + 0x50) = 0; input_busy = 1;
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_pad_choice.command);
    modal_blocked = 1; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_pad_choice.command);
    modal_blocked = 0; input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu);
    *(uint8_t *)(fps_button + 0x50) = 0; input_busy = 1;
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_pad_choice.command);
    ++ui_generation; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_pad_choice.command);
    input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu);
    // Apply and Default, like Discard, invalidate outstanding controller
    // edges; Default's pending values are then discarded by this fixture.
    const char *transactions[] = {"AcceptChanges", "ResetToDefaults"};
    for (unsigned i = 0; i < sizeof transactions / sizeof transactions[0]; ++i) {
        *(uint8_t *)(fps_button + 0x50) = 0; input_busy = 1;
        pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
        assert(g_pad_choice.command);
        dm_custom_on_uimsg("OptionsPanelMessage", transactions[i], NULL);
        input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
        assert(!g_pad_choice.command && !g_multi_menu);
        dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
        dm_custom_ui_pump((uintptr_t)root);
    }
    // A category request cancels deferred work even while the lock is busy.
    *(uint8_t *)(fps_button + 0x50) = 0; input_busy = 1;
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_pad_choice.command);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchCustomCategoryGameplay");
    dm_custom_ui_pump((uintptr_t)root);
    assert(!g_pad_choice.command && !g_multi_menu);
    input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(g_category_current == 1 && !g_multi_menu);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchCustomCategoryGraphics");
    dm_custom_ui_pump((uintptr_t)root);
    assert(g_category_current == 0);
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_multi_menu == 1);
    dm_custom_ui_pump((uintptr_t)root);
    pad_event = DM_BTN_LEFT; dm_custom_ui_pump((uintptr_t)root);
    pad_held = DM_BTN_B; pad_event = DM_BTN_B; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu && !pad_pulsed);
    // Keep B captured even if a different category becomes active before
    // the controller releases the press that dismissed the choice page.
    atomic_store(&g_category_request, 2);
    dm_custom_ui_pump((uintptr_t)root);
    assert((pad_mask & DM_BTN_B) && !pad_pulsed);
    pad_held = 0;
    atomic_store(&g_category_request, 0);
    dm_custom_ui_pump((uintptr_t)root);
    pad_event = DM_BTN_B; dm_custom_ui_pump((uintptr_t)root);
    assert(pad_pulsed == DM_BTN_B);
    // Navigate into the quality choice page using actual pad event handling.
    pad_pulsed = 0;
    uint64_t quality_button = find_w((uintptr_t)page, "TouchChoiceSelected61", 0);
    *(int32_t *)(quality_button + 0x74) = 300;
    pad_event = DM_BTN_DOWN; dm_custom_ui_pump((uintptr_t)root);
    // Focus must follow the newly selected row in the same frame, rather
    // than being overridden by the previous row's composite button.
    assert(*(int32_t *)((char *)selector + 0x74) == 290);
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_multi_menu == 7);
    dm_custom_ui_pump((uintptr_t)root);
    assert(g_choice_section == 10);
    pad_event = DM_BTN_LEFT; dm_custom_ui_pump((uintptr_t)root);
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_multi_menu && atomic_load(&g_pend[K_Q3D]) == 0);
    assert(atomic_load(&g_val[K_SCALE3D]) == saved_scale);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    // A rebuild/category transition cannot reuse an old click.
    atomic_store(&g_multi_command, 101);
    atomic_store(&g_category_request, 3);
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 3);
    assert(multi_choices_pump((uintptr_t)root, (uintptr_t)page, 3));
    assert(!atomic_load(&g_multi_command));
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen3");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 3);
    assert(g_multi_menu == 4);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 3);
    int lang = multi_shown(3), next = (lang + 1) % 6;
    char msg[48]; snprintf(msg, sizeof msg, "TouchChoicePick3%d", next);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", msg);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 3);
    assert(multi_shown(3) == next);
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    assert(multi_shown(3) == lang);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 3);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen3");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 3);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 3);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", msg);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 3);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(atomic_load(&g_lang_explicit) == next);
    atomic_store(&g_loaded, 0); load_once();
    assert(multi_shown(3) == next && atomic_load(&g_lang_explicit) == next);
    atomic_store(&g_category_request, 0);
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    for (int kind = 0; kind < 3; ++kind) {
        int chosen = (multi_shown(kind) + 1) % multi_count(kind);
        char command[48];
        snprintf(command, sizeof command, "TouchChoiceOpen%d", kind);
        dm_custom_on_uimsg("PanelManager", "ClosePanel", command);
        multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
        multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
        snprintf(command, sizeof command, "TouchChoicePick%d%d", kind, chosen);
        dm_custom_on_uimsg("PanelManager", "ClosePanel", command);
        multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
        dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
        assert(multi_shown(kind) == chosen);
        atomic_store(&g_loaded, 0); load_once();
        assert(multi_shown(kind) == chosen);
    }
    int scale_before_apply = atomic_load(&g_val[K_SCALE3D]);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoiceOpen6");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchChoicePick60");
    multi_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    dm_custom_on_uimsg("OptionsPanelMessage", "AcceptChanges", NULL);
    assert(atomic_load(&g_val[K_Q3D]) == 0 && atomic_load(&g_val[K_SCALE3D]) == scale_before_apply);
    atomic_store(&g_loaded, 0); load_once();
    assert(atomic_load(&g_val[K_Q3D]) == 0 && atomic_load(&g_val[K_SCALE3D]) == scale_before_apply);
    char path[1100]; snprintf(path, sizeof path, "%s/sw_custom.txt", dir);
    assert(unlink(path) == 0);
    free((void *)base); assert(rmdir(dir) == 0);
    puts("PASS FPS, resolution, brightness, language and quality choice routing");
    return 0;
}
