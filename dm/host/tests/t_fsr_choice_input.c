// Actual host choice routing against a synthetic game-widget tree.
#define DM_FSR_CHOICE_TEST 1
#include "t_custom_fsr_probe.c"

static int fsr_test_pump(uint64_t root, uint64_t page, int category) {
    if (g_fsr_menu || g_choice_section >= 4) {
        if (custom_category_update(root, page) < 0) return 0;
        if (g_choice_section >= 4) { choice_page_pump(root, page, category, g_choice_section); return 1; }
    }
    return fsr_choices_pump(root, page, category);
}
#define fsr_choices_pump fsr_test_pump

int main(void) {
    char dir[] = "/tmp/dm-fsr-choice-XXXXXX";
    assert(mkdtemp(dir));
    dm_custom_init(dir);
    load_once();
    uintptr_t base = (uintptr_t)calloc(1, 0x211e000);
    assert(base);
    g_nmod = 1; strcpy(g_mod[0].name, "main"); g_mod[0].base = (void *)base;
    uint64_t root[32] = {0}, page[64] = {0}, rows[32] = {0}, view[32] = {0};
    uint64_t scroll[32] = {0}, sections[11][32] = {{0}}, vt[96] = {0};
    uint64_t buttons[17][32] = {{0}}, selector[32] = {0};
    uint64_t fsr_text[32] = {0}, sharp_title[32] = {0};
    uint64_t root_children[] = {(uintptr_t)page};
    uint64_t page_children[] = {(uintptr_t)rows};
    uint64_t row_children[] = {(uintptr_t)sections[0], (uintptr_t)sections[1],
                               (uintptr_t)sections[2], (uintptr_t)sections[3],
                               (uintptr_t)sections[4], (uintptr_t)sections[5], (uintptr_t)sections[6],
                               (uintptr_t)sections[7], (uintptr_t)sections[8], (uintptr_t)sections[9], (uintptr_t)sections[10],
                               (uintptr_t)selector};
    uint64_t graphics_children[10], up_children[5], sharp_children[12], values[8][32] = {{0}};
    char value_names[8][48];
    const char *sections_n[] = {"TouchCustomSectionGraphics", "TouchCustomSectionGameplay",
                                "TouchCustomSectionInterface", "TouchCustomSectionGeneral",
                                "TouchChoicePage0", "TouchChoicePage1", "TouchChoicePage2",
                                "TouchChoicePage3", "TouchChoicePage4", "TouchChoicePage5", "TouchChoicePage6"};
    const char *buttons_n[] = {"TouchFsrUpscaleButton0", "TouchFsrUpscaleButton1",
        "TouchFsrSharpButton0", "TouchFsrSharpButton1", "TouchFsrSharpButton2",
        "TouchFsrSharpButton3", "TouchFsrSharpButton4", "TouchFsrSharpButton5",
        "TouchFsrChoiceU0", "TouchFsrChoiceU1", "TouchFsrCloseU",
        "TouchFsrChoiceS0", "TouchFsrChoiceS1", "TouchFsrChoiceS2",
        "TouchFsrChoiceS3", "TouchFsrChoiceS4", "TouchFsrCloseS"};
    vt[2] = (uintptr_t)mock_layout; vt[9] = (uintptr_t)mock_hit;
    *(uint64_t *)(base + 0x20b7b00 + 0x10) = (uintptr_t)mock_layout;
    *(uint64_t *)(base + 0x20b7b00 + 0x48) = (uintptr_t)mock_hit;
    *(uint64_t *)(base + 0x20ba4c8 + 0x10) = (uintptr_t)mock_layout;
    *(int32_t *)(base + 0x211da38) = 1600;
    *(int32_t *)(base + 0x211da3c) = 1400;
    root[11] = (uintptr_t)root_children; root[12] = 1;
    page[0] = (uintptr_t)vt; page[1] = (uintptr_t)"VideoOptionsPanel";
    page[10] = 1; page[11] = (uintptr_t)page_children; page[12] = 1;
    rows[1] = (uintptr_t)"TouchCustomRows"; rows[6] = (uintptr_t)view;
    rows[10] = 1; rows[11] = (uintptr_t)row_children; rows[12] = 12;
    view[6] = (uintptr_t)scroll; view[10] = 1;
    scroll[0] = (uintptr_t)vt; scroll[1] = (uintptr_t)"ScrollView"; scroll[10] = 1;
    *(int32_t *)((char *)scroll + 0x78) = 1500;
    *(int32_t *)((char *)scroll + 0x7c) = 1200;
    for (int i = 0; i < 11; ++i) {
        sections[i][0] = (uintptr_t)vt; sections[i][1] = (uintptr_t)sections_n[i];
        sections[i][6] = (uintptr_t)rows; sections[i][10] = 0x101;
        *(int32_t *)((char *)sections[i] + 0x70) = i ? 99999 : 0;
    }
    sections[0][11] = (uintptr_t)graphics_children; sections[0][12] = 10;
    sections[8][11] = (uintptr_t)up_children; sections[8][12] = 5;
    sections[9][11] = (uintptr_t)sharp_children; sections[9][12] = 12;
    graphics_children[8] = (uintptr_t)fsr_text;
    graphics_children[9] = (uintptr_t)sharp_title;
    fsr_text[0] = base + 0x20ba4c8; fsr_text[1] = (uintptr_t)"TouchCustom_fsr_upscale_Text";
    fsr_text[6] = (uintptr_t)sections[0]; fsr_text[10] = 1;
    *(int32_t *)((char *)fsr_text + 0x7c) = 100;
    sharp_title[0] = base + 0x20ba4c8; sharp_title[1] = (uintptr_t)"TouchFsrSharpTitle";
    sharp_title[6] = (uintptr_t)sections[0]; sharp_title[10] = 0x101;
    *(int32_t *)((char *)sharp_title + 0x70) = 99999;
    selector[0] = (uintptr_t)vt; selector[1] = (uintptr_t)"TouchCustomSel";
    selector[6] = (uintptr_t)rows; selector[10] = 1;
    for (int i = 0; i < 17; ++i) {
        if (i < 8) graphics_children[i] = (uintptr_t)buttons[i];
        else if (i < 11) up_children[i - 8] = (uintptr_t)buttons[i];
        else sharp_children[i - 11] = (uintptr_t)buttons[i];
        buttons[i][0] = base + 0x20b7b00; buttons[i][1] = (uintptr_t)buttons_n[i];
        buttons[i][6] = (uintptr_t)sections[i < 8 ? 0 : i < 11 ? 8 : 9]; buttons[i][10] = 0x101;
        *(int32_t *)((char *)buttons[i] + 0x70) = 99999;
        *(int32_t *)((char *)buttons[i] + 0x74) = i < 2 ? 100 : i < 8 ? 250 :
            i < 11 ? 400 : 400 + ((i - 11) / 2) * 160;
        *(int32_t *)((char *)buttons[i] + 0x78) = 600;
        *(int32_t *)((char *)buttons[i] + 0x7c) = 100;
        *(float *)((char *)buttons[i] + 0x80) = i < 8 ? 1.25f : 1.10f;
    }
    for (int i = 0; i < 8; ++i) {
        int kind = i < 2 ? 4 : 5, n = i < 2 ? i : i - 2;
        snprintf(value_names[i], sizeof value_names[i], "TouchChoiceCurrent%d%d", kind, n);
        values[i][0] = base + 0x20ba4c8; values[i][1] = (uintptr_t)value_names[i];
        values[i][6] = (uintptr_t)sections[kind + 4]; values[i][10] = 0x101;
        *(int32_t *)((char *)values[i] + 0x70) = 99999;
        if (kind == 4) up_children[3 + n] = (uintptr_t)values[i];
        else sharp_children[6 + n] = (uintptr_t)values[i];
    }
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
#if CUSTOM_FSR_CONTROLS_VISIBLE
    assert(fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(!buttons[0][10] && buttons[1][10] && buttons[4][10]);
    // An unrelated inactive invalid sharpness button must not block the
    // upscaler; an upscaler target waiting on the UI lock must be retried.
    uint64_t saved_class = buttons[2][0];
    buttons[2][0] = (uintptr_t)vt;
    *(uint8_t *)((char *)buttons[1] + 0x50) = 0;
    input_busy = 1;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrOpenU");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(!g_fsr_menu && atomic_load(&g_fsr_choice_command) == 1);
    input_busy = 0; fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_fsr_menu == 1 && !atomic_load(&g_fsr_choice_command));
    g_fsr_menu = 0; buttons[2][0] = saved_class;
    assert(custom_category_update((uintptr_t)root, (uintptr_t)page) == 0);
    assert(fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    int before = calls;
    *(int32_t *)((char *)scroll + 0x78) = 1440; // 1300 unscaled fits; 1450 scaled does not.
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrOpenS");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(!g_fsr_menu);
    *(int32_t *)((char *)scroll + 0x78) = 1500;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrChoiceS3");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(atomic_load(&g_fsr_sharp5_pending) == -1 && calls == before);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrOpenS");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_fsr_menu == 2);
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(buttons[11][10] && !*(uint8_t *)((char *)sections[8] + 0x50));
    *(int32_t *)((char *)scroll + 0x7c) = 500;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrChoiceS4");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_fsr_menu == 2 && atomic_load(&g_fsr_sharp5_pending) == -1);
    *(int32_t *)((char *)scroll + 0x7c) = 1200;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrChoiceS3");
    touch_busy = 1;
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(atomic_load(&g_fsr_sharp5_pending) == -1);
    touch_busy = 0;
    *(uint8_t *)((char *)buttons[14] + 0x50) = 0;
    input_busy = 1;
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(atomic_load(&g_fsr_choice_command) == 23 && g_fsr_menu == 2);
    input_busy = 0;
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(g_fsr_menu == 0 && atomic_load(&g_fsr_sharp5_pending) == 3 && calls == before);
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(buttons[5][10] && !buttons[4][10] && !*(uint8_t *)((char *)sections[9] + 0x50));
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(buttons[4][10] && !buttons[5][10]);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrOpenU");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrChoiceU0");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(!fsr_shown() && buttons[0][10] && !buttons[4][10]);
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrOpenS");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(!g_fsr_menu && !fsr_select_five(1));
    // Unknown versions, hidden categories and modal input cannot select.
    atomic_store(&g_fsr_choice_command, 21);
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 1);
    assert(!atomic_load(&g_fsr_choice_command));
    modal_blocked = 1;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrOpenU");
    fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0);
    assert(!g_fsr_menu && !atomic_load(&g_fsr_choice_command));
    modal_blocked = 0;
    g_game_rev = 33;
    dm_custom_on_uimsg("PanelManager", "ClosePanel", "TouchFsrOpenU");
    assert(!fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(!g_fsr_menu && !atomic_load(&g_fsr_choice_command));
    g_game_rev = 35;
    dm_custom_on_uimsg("OptionsPanelMessage", "CancelChanges", NULL);
    pad_mode = 1; ui_generation++;
    dm_custom_ui_pump((uintptr_t)root);
    *(uint8_t *)((char *)buttons[1] + 0x50) = 0;
    input_busy = 1;
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_fsr_menu && g_pad_choice.command == 1);
    input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(g_fsr_menu == 1 && !g_pad_choice.command);
    dm_custom_ui_pump((uintptr_t)root); // publish the opened list
    pad_event = DM_BTN_RIGHT; dm_custom_ui_pump((uintptr_t)root);
    assert(g_fsr_item == 1);
    pad_event = DM_BTN_B; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_fsr_menu && !pad_pulsed);
    pad_event = DM_BTN_B; dm_custom_ui_pump((uintptr_t)root);
    assert(pad_pulsed == DM_BTN_B);
    pad_event = DM_BTN_DOWN; dm_custom_ui_pump((uintptr_t)root);
    assert(g_fsr_focus == 1);
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_fsr_menu == 2 && g_fsr_item == 2);
    dm_custom_ui_pump((uintptr_t)root);
    pad_event = DM_BTN_RIGHT; dm_custom_ui_pump((uintptr_t)root);
    assert(g_fsr_item == 3);
    *(uint8_t *)((char *)buttons[14] + 0x50) = 0;
    input_busy = 1;
    pad_event = DM_BTN_A; dm_custom_ui_pump((uintptr_t)root);
    assert(g_fsr_menu == 2 && g_pad_choice.command == 23);
    input_busy = 0; dm_custom_ui_pump((uintptr_t)root);
    assert(!g_fsr_menu && atomic_load(&g_fsr_sharp5_pending) == 3);
    page[10] = 0;
    dm_custom_ui_pump((uintptr_t)root);
    assert(atomic_load(&g_fsr_sharp5_pending) == -1);
#else
    // Even a stale overlay/widget or fabricated message must not reactivate
    // hidden controls or change pending, saved, or renderer state.
    int saved = atomic_load(&g_val[K_FSR]), before = calls;
    const char *messages[] = {"TouchFsrOpenU", "TouchFsrOpenS", "TouchFsrChoiceU0",
                              "TouchFsrChoiceS3", "TouchFsrCloseU", "TouchFsrCloseS"};
    for (unsigned i = 0; i < sizeof messages / sizeof messages[0]; ++i) {
        dm_custom_on_uimsg("PanelManager", "ClosePanel", messages[i]);
        assert(!atomic_load(&g_fsr_choice_command));
    }
    for (int command = 1; command <= 31; ++command)
        assert(!fsr_choice_action((uintptr_t)page, command));
    atomic_store(&g_fsr_menu, 1); atomic_store(&g_fsr_choice_command, 1);
    assert(!fsr_choices_pump((uintptr_t)root, (uintptr_t)page, 0));
    assert(!g_fsr_menu && !g_fsr_choice_command);
    pad_mode = 1; pad_event = DM_BTN_A;
    for (int section = 8; section <= 9; ++section) {
        atomic_store(&g_fsr_menu, section - 7);
        choice_page_pump((uintptr_t)root, (uintptr_t)page, 0, section);
        assert(!g_fsr_menu && !g_pad_choice.command);
    }
    assert(calls == before && atomic_load(&g_val[K_FSR]) == saved &&
           atomic_load(&g_pend[K_FSR]) == -1 && atomic_load(&g_fsr_sharp5_pending) == -1);
#endif
    free((void *)base);
    assert(rmdir(dir) == 0);
    puts("PASS actual FSR choice widget routing");
    return 0;
}
