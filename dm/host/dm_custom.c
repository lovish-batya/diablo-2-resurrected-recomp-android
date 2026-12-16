// 「自定义」设置：我们自己加的功能的启停开关。接口见 dm_custom.h。
// 存储：存档提交目录旁的 sw_custom.txt（iOS 上在 Documents 里，升级包不丢），一行一个「键=0/1」；没有这个文件 / 没写的键 = 各键缺省（省电模式关，其余开）；不认识的行（旧版的 drop_filter、ver）读时跳过。
// 掉落筛选照红叶 mod 一件都不藏，整块拆掉，drop_filter 键与它的 ver=2 迁移一起删了
// 不写进游戏自己的设置存档：不依赖它的格式与写盘时机，应用 / 放弃 / 默认由我们自己按原版选项页的语义做。
// 界面：选项面板「自定义」页（借原版视频页 VideoOptionsPanel），每行一个原版勾选框，控件名 TouchCustom_<键>（布局 touch_layout.py 的 _custom_page）。勾选只记成待定值，
// 「应用」（OptionsPanelMessage:AcceptChanges）才生效并存盘，「放弃」（CancelChanges）丢掉待定值，「默认」（ResetToDefaults）待定值回各键缺省（省电模式关、其余开；还要点应用）
// 「自定义」(Custom) settings: on/off switches for the features we added ourselves. For the interface see dm_custom.h.
// Storage: sw_custom.txt next to the save commit directory (on iOS it is in Documents and survives app upgrades), one 'key=0/1' per line; without this file / for keys not written = each key's default (power-saving mode off, the rest on); unrecognized lines (drop_filter and ver from old versions) are skipped when reading.
// Drop filtering follows the Hongye community mod and hides nothing, so the whole block was removed, and the drop_filter key was deleted together with its ver=2 migration
// Not written into the game's own settings save: no dependence on its format or on when it writes to disk; apply / discard / default are done by ourselves following the semantics of the original game's options page.
// UI: the 「自定义」(Custom) page of the options panel (borrowing the original game's video page VideoOptionsPanel), one original-game checkbox per row, widget name TouchCustom_<key> (_custom_page in the layout touch_layout.py). Checking only records a pending value;
// only 「应用」(Apply) (OptionsPanelMessage:AcceptChanges) makes it take effect and saves to disk, 「放弃」(Discard) (CancelChanges) throws away the pending values, and 「默认」(Default) (ResetToDefaults) sets the pending values back to each key's default (power-saving mode off, the rest on; Apply still has to be tapped)
#include "dm_custom.h"
#include "dm_port.h"
#include "dm_widget.h"
#include "dm_cursor.h"
#include "hle.h"
#include "dm_input.h"
#include "dm_i18n.h"
#include "dm_fps_options.h"
#include <stdatomic.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 「配音」单选（voice：0 中文配音 / 1 English voice，公开）只在编进过场解码（DM_MOVIE_FFMPEG，Makefile 的 MOVIE_FFMPEG=1）的包里有：
// 布局侧 touch_layout.py 的 _CUSTOM_KEYS 按同一个开关（环境变量 MOVIE_FFMPEG=1）加这一行。缺省包键表、行序、存盘内容与原来一字不差
#ifdef DM_MOVIE_FFMPEG
#define VOICE_ROW 1
#else
#define VOICE_ROW 0
#endif
// Choice-page UI is supported on Android independently of debug FSR.
#if defined(__ANDROID__)
#define CUSTOM_CHOICE_UI 1
#else
#define CUSTOM_CHOICE_UI 0
#endif
// The renderer bridge remains restricted to the Android Debug probe.
#if defined(__ANDROID__) && defined(DM_TESTPROBE_LAUNCH) && !defined(NDEBUG)
#define CUSTOM_FSR_PROBE 1
#else
#define CUSTOM_FSR_PROBE 0
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC) && (!CUSTOM_FSR_PROBE || !defined(DM_SETTINGS_INPUT_PROBE))
#error "Dropdown diagnostic requires Android Debug testprobe and settings probe"
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
#include "dm_dropdown_fixture_model.h"
#include "../android/settings_input_probe.h"
static _Atomic int g_ddf_command;
static _Atomic int g_ddf_guard_armed, g_ddf_popup_observed, g_ddf_fault;
static int ddf_block_host_transaction(void);
#endif
// Storage/default order is kept stable. Controller display order is separate below.
static const char *const k_keys[] = { "lang",
#if VOICE_ROW
    "voice",
#endif
    "auto_mana", "merc_pot", "drop_light", "map_mark", "item_notes", "icloud", "pot_pick", "drop_haptic", "gem_pick", "store_btn", "eco_fps", "q3d", "loot_filter", "auto_buff", "touch_swap_above", "cam", "bright", "scale3d", "boss_pct"
#if CUSTOM_FSR_PROBE
    , "fsr_upscale"
#endif
};
#define NK (int)(sizeof k_keys / sizeof *k_keys)
// 缺省值：省电模式（30 帧）缺省关、3D 画质缺省流畅优先（q3d=0），换组默认在传送门左侧，其余缺省开（voice 的缺省不用：读盘时按当前语言定、「默认」不管它）
// Defaults: power-saving mode (30 fps) off, 3D quality smoothness first (q3d=0), the swap group left of the portal, the rest on (voice's default is unused:
// on load it follows the current language, and Default leaves it alone)
#if defined(__ANDROID__)
#define SCALE3D_DEFAULT 2
#define FPS_DEFAULT 2
#else
#define SCALE3D_DEFAULT 1
#define FPS_DEFAULT 0
#endif
static const int k_def[NK] = { 0,
#if VOICE_ROW
    1,
#endif
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, FPS_DEFAULT, 0, 1, 1, 0, 0, 2, SCALE3D_DEFAULT, 1
#if CUSTOM_FSR_PROBE
    // Testprobe only: FSR enabled with legacy level 2 (50% RCAS).
    , 3
#endif
};
#if CUSTOM_FSR_PROBE
// 0 = original; 1..4 = experimental FSR with RCAS levels 0..3.
// Fail closed if the optional engine is absent.
#include "../gfx/vulkan/engine/xbg_fsr_control.h"
#include "dm_fsr_settings_model.h"
#define K_FSR (NK - 1)
#else
// No FSR setting or renderer bridge exists in production.
#define K_FSR (-1)
#endif
#if CUSTOM_CHOICE_UI
#define CUSTOM_FSR_CONTROLS_VISIBLE 0
static const char *const k_categories[] = { "Graphics", "Gameplay", "Interface", "General" };
static _Atomic int g_category_request = -1;
// Commands are queued by the existing widget-message hook and consumed only
// on the matching stable, visible category or dedicated choice page.
static _Atomic int g_fsr_choice_command;
static _Atomic int g_fsr_menu;
static int g_fsr_focus, g_fsr_item;
static _Atomic int g_multi_menu, g_multi_command;
static int g_multi_item;
static _Atomic uint32_t g_choice_epoch;
static struct {
    uint64_t page;
    uint32_t generation, open_id, epoch;
    int section, category, key, fsr;
    _Atomic int command;
} g_pad_choice;
#if CUSTOM_FSR_PROBE
extern int dm_fsr_testprobe_set(int requested, int level) __attribute__((weak));
extern int dm_fsr_testprobe_get(int *requested, int *level, int *status) __attribute__((weak));
extern int dm_fsr_testprobe_set5(int requested, int level) __attribute__((weak));
extern int dm_fsr_testprobe_get5(int *requested, int *level, int *status) __attribute__((weak));
// -1 preserves the exact legacy level, including the nonrepresentable 20%.
static _Atomic int g_fsr_sharp5 = -1;
static _Atomic int g_fsr_sharp5_pending = -1;
static void fsr_apply(int mode) {
    int enabled, level;
    int five = atomic_load(&g_fsr_sharp5);
    if (!dm_fsr_mode_decode(mode, &enabled, &level) ||
        (five >= 0 ? (!dm_fsr_testprobe_set5 || dm_fsr_testprobe_set5(enabled, five) != 0) :
         (!dm_fsr_testprobe_set || dm_fsr_testprobe_set(enabled, level) != 0))) {
        if (dm_fsr_testprobe_set) dm_fsr_testprobe_set(0, 0);
        LOG("Experimental FSR settings unavailable; original renderer fallback");
    }
}
#endif
#endif
// q3d（3D 画质）：0 = 流畅优先（掉帧就自动降 3D 比例）、1 = 画质优先（不自动降）。生效 = 调 hle_oe.c 的 dm_3d_quality_mode_set，读盘与点「应用」时当场调，下一帧控制器就按新档走。
// 页上是上下两项单选（同语言行）：TouchCustom_q3d 是「画质优先」那格（勾上 = 1），TouchCustom_q3d_smooth 是它的反面
// q3d (3D quality): 0 = smoothness first (automatically lowers the 3D scale on frame drops), 1 = quality first (no automatic lowering). Applied by calling hle_oe.c's dm_3d_quality_mode_set, immediately on load and on tapping "Apply", so the controller follows the new setting from the next frame.
// On the page it is a stacked two-option radio (like the language row): TouchCustom_q3d is the "Quality first" cell (checked = 1), TouchCustom_q3d_smooth is its inverse
#define K_VOICE (VOICE_ROW ? 1 : -2)   // 缺省包没有这一行：-2 不等于任何行号（也不等于 key_index 认不出时的 -1）
#define K_MERC (2 + VOICE_ROW)
#define K_FPS (11 + VOICE_ROW)
#if defined(__ANDROID__)
#define FPS_N 4
static const char *const k_fps_box[FPS_N] = { "TouchCustom_eco_fps", "TouchCustom_eco_fps_40", "TouchCustom_eco_fps_60", "TouchCustom_eco_fps_120" };
static const char *const k_fps_name[FPS_N] = { "30 FPS", "40 FPS", "60 FPS", "120 FPS" };
double front_display_refresh(char *name, size_t n);
static int fps_default(void) { return dm_fps_default_index(front_display_refresh(NULL, 0)); }
static int fps_effective(int index) { return dm_fps_effective_index(index, front_display_refresh(NULL, 0)); }
#endif
#define K_Q3D (12 + VOICE_ROW)
#define K_TOUCH_SWAP (15 + VOICE_ROW)
// Retain the old storage slot for compatibility, but always use original view.
#define K_CAM (16 + VOICE_ROW)
// bright（暗处加亮，#149）：三项单选 0 原版亮度 / 1 适度（最多 2 倍）/ 2 加亮（最多 4 倍，缺省 = 原来的做法），勾选框 TouchCustom_bright / _mid / _full 互斥（同镜头行）；
// dm_bright.c 每帧按它缩放曝光目标（dm_custom_get），点「应用」后下一帧就按新档平滑过去
// bright (brightening of dark places, #149): three-option radio 0 original brightness / 1 moderate (up to 2x) / 2 brightened (up to 4x, the default =
// the previous behaviour), checkboxes TouchCustom_bright / _mid / _full mutually exclusive (like the camera row); dm_bright.c scales its exposure target
// by it every frame (dm_custom_get), so after Apply the next frames ease to the new level
#define K_BRIGHT (17 + VOICE_ROW)
#define BRIGHT_N 3
static const char *const k_bright_box[BRIGHT_N] = { "TouchCustom_bright", "TouchCustom_bright_mid", "TouchCustom_bright_full" };
static const char *const k_bright_name[BRIGHT_N] = { "original", "moderate", "brightened" };   // 只进日志 | Log only
// scale3d（3D 清晰度，#149）：三项单选 0 省电（3D 比例 0.60）/ 1 均衡（0.75，缺省 = 手机上原来的配置值）/ 2 清晰（1.00），勾选框 TouchCustom_scale3d / _mid / _full
// 互斥（同暗处加亮）；读盘与点「应用」时交给 hle_oe.c 的 dm_3d_scale_level_set（只手机生效、DM_3D_SCALE 优先），动态降档从新配置值往下走。Mac App 不出这一行
// scale3d (3D resolution, #149): three-option radio 0 power saver (3D scale 0.60) / 1 balanced (0.75, the default = the configured value phones had) / 2 sharp (1.00),
// checkboxes TouchCustom_scale3d / _mid / _full mutually exclusive (like brightening); handed to hle_oe.c's dm_3d_scale_level_set on load and on Apply (phones only,
// DM_3D_SCALE wins), and the dynamic lowering steps down from the new configured value. The Mac App does not show this row
#define K_SCALE3D (18 + VOICE_ROW)
#define SCALE3D_N 3
static const char *const k_scale3d_box[SCALE3D_N] = { "TouchCustom_scale3d", "TouchCustom_scale3d_mid", "TouchCustom_scale3d_full" };
// 只进日志
// Log only
static const char *const k_scale3d_name[SCALE3D_N] = { "power saver 60%", "balanced (platform default)", "sharp 100%" };
void dm_3d_scale_level_set(int level);
void dm_cam_set_mode(int m);
void dm_3d_quality_mode_set(int mode);
static const char *rev_box(int i) { return i == K_VOICE ? "TouchCustom_voice_zh" : i == K_Q3D ? "TouchCustom_q3d_smooth" : i == K_TOUCH_SWAP ? "TouchCustom_touch_swap_above_near" : NULL; }   // 单选行「反面那一项」的勾选框 | Checkbox of the radio row's "inverse option"
static _Atomic int g_val[NK];        // 已生效：1 开 / 0 关 | In effect: 1 on / 0 off
static _Atomic int g_pend[NK];       // 选项页上改了还没应用：-1 = 没改 | Changed on the options page but not applied yet: -1 = not changed
static _Atomic int g_loaded;         // 0 没读盘 / 1 已读 | 0 not read from disk / 1 read
#if CUSTOM_FSR_PROBE
// Whether the player explicitly saved the combined legacy setting.
static _Atomic int g_fsr_explicit;
// Separate remembered sharpness survives selecting the original upscaler.
// The combined fsr_upscale key remains authoritative for old clients.
static _Atomic int g_fsr_sharp = 2;
static _Atomic int g_fsr_sharp_pending = -1;
static _Atomic int g_fsr_sharp_explicit;
#endif
#if defined(__ANDROID__)
static _Atomic int g_fps_auto;
#endif
// lang（语言开关，自定义页第一行）：六项单选 0 中文 / 1 English / 2 Español / 3 Русский / 4 한국어 / 5 Português（勾选框 TouchCustom_lang_zh / _en / _es / _ru / _ko / _pt 互斥）。它不是功能开关，生效方式不同——
// 下次启动挂存档时由 hle_fs.c 按它改写原版设置文件的 Language / VoiceLanguage（游戏运行中自己会把内存里的语言写回设置文件，所以只能在游戏读设置之前改；
// 见 dm_custom_lang_explicit）。文件里没有这个键（还没点过应用；旧版本写的布尔键 lang_en 不再读——原版设置文件里本来就记着上次选的语言）
// = 不动原版设置，勾选框按当前实际语言显示；「默认」不改它（按一下默认把语言切了不合适）
#define LANG_N 6
static const char *const k_lang_box[LANG_N] = { "TouchCustom_lang_zh", "TouchCustom_lang_en", "TouchCustom_lang_es", "TouchCustom_lang_ru", "TouchCustom_lang_ko", "TouchCustom_lang_pt" };
static const char *const k_lang_hint[LANG_N] = { "TouchCustomLangHintZh", "TouchCustomLangHintEn", "TouchCustomLangHintEs", "TouchCustomLangHintRu", "TouchCustomLangHintKo", "TouchCustomLangHintPt" };
static const char *const k_lang_name[LANG_N] = { "zh", "en", "es", "ru", "ko", "pt" };   // 只进日志 | Log only
static _Atomic int g_lang_explicit = -1;   // 文件里写着的 lang：-1 没写 / 0 中文 / 1 English / 2 Español / 3 Русский / 4 한국어 / 5 Português
static int g_lang_test;   // 测试开关 DM_TEST_LANG=<0–5>：当作玩家选了这一项并应用（走 hle_fs.c 挂存档时的真实改写），但不写回 sw_custom.txt（容器各局共用）
static int lang_running(void) { int g = dm_lang_group(); return g == DM_LG_ZH ? 0 : g == DM_LG_ES || g == DM_LG_MX ? 2 : g == DM_LG_RU ? 3 : g == DM_LG_KO ? 4 : g == DM_LG_PT ? 5 : 1; }   // 此刻实际在跑的语言落在哪一项 | Which option the currently running language falls into
static _Atomic int g_voice_explicit = -1;   // 文件里写着的 voice：-1 没写 / 0 中文配音 / 1 英文配音
static int g_voice_test;   // 测试开关 DM_TEST_VOICE=0|1；只用于真机回归，不写回文件
#if VOICE_ROW
static int voice_running(void) { return lang_running() == 0 ? 0 : 1; }   // 没单独选过时，按原来的「中文配中文、其余英文」显示
#endif
// merc_pot（佣兵自动喂药）原先缺省关、现在缺省开。旧文件每次存盘都把全部键写一遍，里面的 merc_pot=0 分不出「没动过」还是「自己关的」，
// 所以另记一行 merc_pot_v2：只有在缺省改成开之后玩家自己在页上改过这一项才写。读盘时有 merc_pot_v2 以它为准；没有 = 没在新缺省下动过 → 开
// （旧文件里的 merc_pot=1 也是开，结果一样）。merc_pot 那一行照旧写当前值，旧版本的包读它不出错
// merc_pot (mercenary auto-feed potions) used to be off by default and is now on by default. Old files write all keys on every save, and the merc_pot=0 in them cannot tell "never touched" from "turned off by the player",
// so a separate line merc_pot_v2 is recorded: it is written only when the player has changed this item on the page after the default was changed to on. On load, if merc_pot_v2 exists it is authoritative; absent = never touched under the new default → on
// (merc_pot=1 in an old file is also on, the same result). The merc_pot line is still written with the current value, so packages of older versions read it without error
static _Atomic int g_merc_explicit = -1;   // 文件里写着的 merc_pot_v2：-1 没写 / 0 / 1 | merc_pot_v2 as written in the file: -1 not written / 0 / 1
static _Atomic int g_repaint;        // 默认 / 放弃之后：页上的勾选框按待定值 / 生效值重摆一遍 | After default / discard: lay out the checkboxes on the page again according to pending values / effective values
#if CUSTOM_FSR_PROBE
static int custom_pending_dirty(void) {
    for (int i = 0; i < NK; ++i) {
        int pending = atomic_load(&g_pend[i]);
        if (pending >= 0 && pending != atomic_load(&g_val[i])) return 1;
    }
    int sharp = atomic_load(&g_fsr_sharp_pending);
    if (sharp >= 0 && sharp != atomic_load(&g_fsr_sharp)) return 1;
    sharp = atomic_load(&g_fsr_sharp5_pending);
    if (sharp >= 0 && sharp != atomic_load(&g_fsr_sharp5)) return 1;
    return 0;
}
#endif

const char *dm_save_commitdir(void);
static int key_index(const char *k) { if (k) for (int i = 0; i < NK; i++) if (!strcmp(k, k_keys[i])) return i; return -1; }
static char g_dir[1024];   // iOS 外壳启动时给的 Documents（main.m）：启动期（存档挂上之前）就要能读，覆盖层选择用 | Documents given by the iOS shell at startup (main.m): must be readable already during startup (before the save is mounted), used for overlay selection
void dm_custom_init(const char *dir) { if (dir) strlcpy(g_dir, dir, sizeof g_dir); }
static int file_path(char *p, size_t n) {
    if (g_dir[0]) { snprintf(p, n, "%s/sw_custom.txt", g_dir); return 1; }
    const char *c = dm_save_commitdir(); if (!c) return 0; snprintf(p, n, "%s/../sw_custom.txt", c); return 1; }

static void load_once(void) {
    if (atomic_load(&g_loaded)) return;
    char p[1100]; if (!file_path(p, sizeof p)) return;   // 存档还没挂上：先按缺省开答，挂上后再读 | The save is not mounted yet: answer with the default (on) for now, and read again after it is mounted
    int v[NK]; for (int i = 0; i < NK; i++) v[i] = k_def[i];
    FILE *f = fopen(p, "r"); int open_error = f ? 0 : errno; char ln[128];
    int lang = -1, voice = -1, merc = -1;
#if CUSTOM_FSR_PROBE
    int fsr_explicit = 0;
    int fsr_sharp = -1;
    int fsr_sharp5 = -1;
    int fsr_sharp5_invalid = 0;
#endif
#if defined(__ANDROID__)
    int fps = -1, eco = -1;
#endif
    while (f && fgets(ln, sizeof ln, f)) { char *eq = strchr(ln, '='); if (!eq) continue; *eq = 0; int i = key_index(ln); if (i > 0) v[i] = eq[1] != '0';
        if (i == 0) { int l = atoi(eq + 1); if (l >= 0 && l < LANG_N) lang = v[0] = l; }
        if (i == K_CAM) v[K_CAM] = 0;
#if CUSTOM_FSR_PROBE
        if (i == K_FSR) {
            fsr_explicit = 1;
            char *end; long c = strtol(eq + 1, &end, 10);
            int parsed = end != eq + 1;
            while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') ++end;
            v[K_FSR] = parsed && !*end && c >= 0 && c <= 4 ? (int)c : 0;
        }
        if (!strcmp(ln, "fsr_sharpness")) {
            char *end; long c = strtol(eq + 1, &end, 10);
            int parsed = end != eq + 1;
            while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') ++end;
            if (parsed && !*end && c >= 0 && c <= 3) fsr_sharp = (int)c;
        }
        if (!strcmp(ln, "fsr_sharpness5")) {
            char *end; long c = strtol(eq + 1, &end, 10);
            int parsed = end != eq + 1;
            while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') ++end;
            fsr_sharp5_invalid = !(parsed && !*end && c >= 0 && c <= 4);
            fsr_sharp5 = fsr_sharp5_invalid ? -1 : (int)c;
        }
#endif
        if (i == K_BRIGHT) { int c = atoi(eq + 1); v[K_BRIGHT] = c >= 0 && c < BRIGHT_N ? c : k_def[K_BRIGHT]; }
        if (i == K_SCALE3D) { int c = atoi(eq + 1); v[K_SCALE3D] = c >= 0 && c < SCALE3D_N ? c : k_def[K_SCALE3D]; }
#if defined(__ANDROID__)
        if (i == K_FPS) eco = eq[1] != '0';
        if (!strcmp(ln, "fps_cap")) { fps = dm_fps_index_parse(eq + 1); if (fps < 0) LOG("【红】自定义设置：fps_cap 无效，使用旧的 eco_fps 或屏幕缺省值"); }
#endif
#if VOICE_ROW
        if (i == K_VOICE) { int x = atoi(eq + 1); if (x == 0 || x == 1) voice = v[K_VOICE] = x; }
#endif
        if (!strcmp(ln, "merc_pot_v2")) merc = eq[1] != '0'; }
#if CUSTOM_FSR_PROBE
    // An unreadable or partially read file might contain a saved opt-out.
    // Unlike a genuinely absent file, it must never enable FSR by default.
    if ((!f && open_error != ENOENT) || (f && ferror(f)) || fsr_sharp5_invalid) {
        fsr_explicit = 1;
        fsr_sharp = -1;
        fsr_sharp5 = -1;
        v[K_FSR] = 0;
    }
#else
    (void)open_error;
#endif
    if (f) fclose(f);
#if defined(__ANDROID__)
    v[K_FPS] = fps >= 0 ? fps : eco >= 0 ? dm_fps_index_from_legacy(eco) : fps_default();
    atomic_store(&g_fps_auto, fps < 0 && eco < 0);
#endif
    { const char *tl = getenv("DM_TEST_LANG"); if (tl && *tl >= '0' && *tl < '0' + LANG_N) { lang = v[0] = *tl - '0'; g_lang_test = 1; LOG("自定义设置：测试开关 DM_TEST_LANG=%d（当作语言行选了 %s 并应用，不写回文件）", lang, k_lang_name[lang]); } }
#if VOICE_ROW
    { const char *tv = getenv("DM_TEST_VOICE"); if (tv && *tv >= '0' && *tv <= '1') { voice = v[K_VOICE] = *tv - '0'; g_voice_test = 1; LOG("自定义设置：测试开关 DM_TEST_VOICE=%d（当作配音行选了 %s 并应用，不写回文件）", voice, voice ? "English" : "中文"); } }
#endif
    if (lang < 0) v[0] = lang_running();   // 没写过：按当前实际语言显示 | Never written: display according to the current actual language
#if VOICE_ROW
    if (voice < 0) v[K_VOICE] = voice_running();
    char vlog[32]; snprintf(vlog, sizeof vlog, " voice=%d%s", v[K_VOICE], voice < 0 ? "(auto)" : "");   // (auto) = 文件里没写、按当前语言显示
#else
    const char *vlog = "";
#endif
    atomic_store(&g_lang_explicit, lang);
    atomic_store(&g_voice_explicit, voice);
    v[K_MERC] = merc < 0 ? k_def[K_MERC] : merc; atomic_store(&g_merc_explicit, merc);
    for (int i = 0; i < NK; i++) { atomic_store(&g_val[i], v[i]); atomic_store(&g_pend[i], -1); }
#if CUSTOM_FSR_PROBE
    atomic_store(&g_fsr_explicit, fsr_explicit);
    atomic_store(&g_fsr_sharp_explicit, fsr_sharp >= 0);
    atomic_store(&g_fsr_sharp, v[K_FSR] > 0 ? v[K_FSR] - 1 : fsr_sharp >= 0 ? fsr_sharp : 2);
    atomic_store(&g_fsr_sharp_pending, -1);
    atomic_store(&g_fsr_sharp5, fsr_sharp5);
    atomic_store(&g_fsr_sharp5_pending, -1);
    fsr_apply(v[K_FSR]);
#endif
    dm_cam_set_mode(v[K_CAM]);
    dm_3d_quality_mode_set(v[K_Q3D]); LOG("自定义设置：3D 画质读盘为%s（q3d=%d，已交给 3D 比例控制）", v[K_Q3D] ? "画质优先" : "流畅优先", v[K_Q3D]);
    LOG("自定义设置：暗处加亮读盘为 %s（bright=%d）", k_bright_name[v[K_BRIGHT]], v[K_BRIGHT]);
    dm_3d_scale_level_set(v[K_SCALE3D]); LOG("自定义设置：3D 清晰度读盘为 %s（scale3d=%d）", k_scale3d_name[v[K_SCALE3D]], v[K_SCALE3D]);
#if defined(__ANDROID__)
    int fps_hz = dm_fps_from_index(v[K_FPS]);
#else
    int fps_hz = v[K_FPS] ? 30 : 60;
#endif
    if (!atomic_exchange(&g_loaded, 1)) LOG("自定义设置：读盘 %s%s lang=%d%s%s auto_mana=%d merc_pot=%d drop_light=%d map_mark=%d item_notes=%d icloud=%d pot_pick=%d drop_haptic=%d gem_pick=%d store_btn=%d fps_cap=%d", p, f ? "" : "（没有文件，全按缺省）", v[0], lang < 0 ? "（没写，按当前语言）" : "", vlog, v[1 + VOICE_ROW], v[2 + VOICE_ROW], v[3 + VOICE_ROW], v[4 + VOICE_ROW], v[5 + VOICE_ROW], v[6 + VOICE_ROW], v[7 + VOICE_ROW], v[8 + VOICE_ROW], v[9 + VOICE_ROW], v[10 + VOICE_ROW], fps_hz);
}
int dm_custom_get(const char *key) {
    load_once(); int i = key_index(key); if (i < 0) return 1;
    if (atomic_load(&g_loaded)) {
#if defined(__ANDROID__)
        if (i == K_FPS && atomic_load(&g_fps_auto)) return fps_default();
#endif
        return atomic_load(&g_val[i]);
    }
#if defined(__ANDROID__)
    if (i == K_FPS) return fps_default();
#endif
    return k_def[i];
}
int dm_custom_lang_explicit(void) { load_once(); return atomic_load(&g_loaded) ? atomic_load(&g_lang_explicit) : -1; }
int dm_custom_voice_explicit(void) { load_once(); return atomic_load(&g_loaded) ? atomic_load(&g_voice_explicit) : -1; }
int dm_fps_setting(void) {
#if defined(__ANDROID__)
    return dm_fps_from_index(fps_effective(dm_custom_get("eco_fps")));
#else
    return dm_custom_get("eco_fps") ? 30 : 60;
#endif
}
// Hidden FSR fields are copied verbatim when saving unrelated settings.
static int save_preserved_fsr(FILE *out, const char *path) {
    FILE *in = fopen(path, "r");
    if (!in) return errno == ENOENT;
    char *line = NULL; size_t cap = 0; ssize_t n; int ok = 1;
    while ((n = getline(&line, &cap, in)) >= 0) {
        if (strncmp(line, "fsr_upscale=", 12) &&
            strncmp(line, "fsr_sharpness=", 14) &&
            strncmp(line, "fsr_sharpness5=", 15)) continue;
        if (fwrite(line, 1, (size_t)n, out) != (size_t)n ||
            (n && line[n - 1] != '\n' && fputc('\n', out) == EOF)) { ok = 0; break; }
    }
    if (ferror(in) || !feof(in)) ok = 0;
    free(line);
    if (fclose(in) != 0) ok = 0;
    return ok;
}
static void save(int fsr_changed) {
#if !CUSTOM_FSR_PROBE
    (void)fsr_changed;
#endif
    char p[1100], t[1120]; if (!file_path(p, sizeof p)) { LOG("【红】自定义设置：存档目录没挂上，没存盘"); return; }
    snprintf(t, sizeof t, "%s.tmp", p); FILE *f = fopen(t, "w"); int ok = f != NULL;
    for (int i = 0; ok && i < NK; i++) { if (i == 0 && (atomic_load(&g_lang_explicit) < 0 || g_lang_test)) continue; if (i == K_VOICE && (atomic_load(&g_voice_explicit) < 0 || g_voice_test)) continue;
#if CUSTOM_FSR_PROBE
        if (i == K_FSR && (!fsr_changed || !atomic_load(&g_fsr_explicit))) continue;
#endif
        int value = atomic_load(&g_val[i]);
#if defined(__ANDROID__)
        if (i == K_FPS) value = value == 0;
#endif
        ok = fprintf(f, "%s=%d\n", k_keys[i], value) > 0; }
#if defined(__ANDROID__)
    if (ok) ok = fprintf(f, "fps_cap=%d\n", dm_fps_from_index(atomic_load(&g_val[K_FPS]))) > 0;
#endif
#if CUSTOM_FSR_PROBE
    if (ok && fsr_changed && atomic_load(&g_fsr_sharp_explicit))
        ok = fprintf(f, "fsr_sharpness=%d\n", atomic_load(&g_fsr_sharp)) > 0;
    if (ok && fsr_changed && atomic_load(&g_fsr_sharp5) >= 0)
        ok = fprintf(f, "fsr_sharpness5=%d\n", atomic_load(&g_fsr_sharp5)) > 0;
    if (ok && !fsr_changed) ok = save_preserved_fsr(f, p);
#else
    if (ok) ok = save_preserved_fsr(f, p);
#endif
    if (ok && atomic_load(&g_merc_explicit) >= 0) ok = fprintf(f, "merc_pot_v2=%d\n", atomic_load(&g_merc_explicit)) > 0;
    if (f) ok = fclose(f) == 0 && ok;
    if (ok) ok = rename(t, p) == 0;   // 先写临时文件再换名：写到一半被杀也不会留下半个文件 | Write a temporary file first and then rename: being killed halfway through the write does not leave half a file behind
#if defined(__ANDROID__)
    if (ok) atomic_store(&g_fps_auto, 0);
#endif
    LOG("自定义设置：存盘%s", ok ? "" : "【红】失败");
}
void dm_custom_on_uimsg(const char *cat, const char *act, const char *arg) {
#if defined(DM_DROPDOWN_DIAGNOSTIC)
    if (cat && act && arg && !strcmp(cat, "PanelManager") && !strcmp(act, "ClosePanel") &&
        dm_settings_probe_configured()) {
        if (!strcmp(arg, "TouchDdpSentinel") && atomic_load(&g_ddf_guard_armed)) {
            static _Atomic unsigned sentinel_logs;
            int open = atomic_load(&g_ddf_popup_observed);
            if (open) atomic_store(&g_ddf_fault, 1);
            unsigned n = atomic_fetch_add(&sentinel_logs, 1);
            if (n < 32)
                LOG("dm-dropdown-fixture sentinel popup_observed=%d%s",
                    open, open ? " STOP" : "");
            return;
        }
        static const char *const names[] = { "", "TouchDdpSetB", "TouchDdpApply", "TouchDdpDiscard", "TouchDdpDefault" };
        for (int i = 1; i <= 4; ++i) if (!strcmp(arg, names[i])) {
            int empty = 0;
            atomic_compare_exchange_strong(&g_ddf_command, &empty, i);
            return;
        }
    }
#endif
#if CUSTOM_CHOICE_UI
    if (cat && act && arg && !strcmp(cat, "PanelManager") && !strcmp(act, "ClosePanel")) {
        int multi = 0;
        if (!strncmp(arg, "TouchChoiceOpen", 15) && ((arg[15] >= '0' && arg[15] <= '3') || arg[15] == '6') && !arg[16])
            multi = 10 + arg[15] - '0';
        else if (!strncmp(arg, "TouchChoicePick", 15) && ((arg[15] >= '0' && arg[15] <= '3') || arg[15] == '6') &&
                 arg[16] >= '0' && arg[16] <= '5' && !arg[17])
            multi = 100 + 10 * (arg[15] - '0') + arg[16] - '0';
        else if (!strncmp(arg, "TouchChoiceClose", 16) && ((arg[16] >= '0' && arg[16] <= '3') || arg[16] == '6') && !arg[17])
            multi = 20 + arg[16] - '0';
        if (multi) {
            int empty = 0;
            atomic_compare_exchange_strong(&g_multi_command, &empty, multi);
            return;
        }
        // FSR controls are temporarily hidden, including from stale messages.
        if (!CUSTOM_FSR_CONTROLS_VISIBLE && !strncmp(arg, "TouchFsr", 8)) return;
        int command = 0;
        if (!strcmp(arg, "TouchFsrOpenU")) command = 1;
        else if (!strcmp(arg, "TouchFsrOpenS")) command = 2;
        else if (!strncmp(arg, "TouchFsrChoiceU", 15) && arg[15] >= '0' && arg[15] <= '1' && !arg[16])
            command = 10 + arg[15] - '0';
        else if (!strncmp(arg, "TouchFsrChoiceS", 15) && arg[15] >= '0' && arg[15] <= '4' && !arg[16])
            command = 20 + arg[15] - '0';
        else if (!strcmp(arg, "TouchFsrCloseU")) command = 30;
        else if (!strcmp(arg, "TouchFsrCloseS")) command = 31;
        if (command) {
            int empty = 0;
            atomic_compare_exchange_strong(&g_fsr_choice_command, &empty, command);
            return;
        }
        static const char prefix[] = "TouchCustomCategory";
        if (!strncmp(arg, prefix, sizeof prefix - 1)) {
            for (int i = 0; i < 4; ++i)
                if (!strcmp(arg + sizeof prefix - 1, k_categories[i]))
                    atomic_store(&g_category_request, i);
            return;
        }
    }
#endif
    (void)arg; if (!cat || !act || strcmp(cat, "OptionsPanelMessage")) return;
#if defined(DM_DROPDOWN_DIAGNOSTIC)
    if ((!strcmp(act, "AcceptChanges") || !strcmp(act, "CancelChanges") ||
         !strcmp(act, "ResetToDefaults")) && ddf_block_host_transaction())
        return;
#endif
#if CUSTOM_CHOICE_UI
    if (!strcmp(act, "AcceptChanges") || !strcmp(act, "CancelChanges") ||
        !strcmp(act, "ResetToDefaults")) {
        atomic_fetch_add(&g_choice_epoch, 1);
        g_pad_choice.command = 0;
        atomic_store(&g_fsr_menu, 0);
        atomic_store(&g_fsr_choice_command, 0);
        atomic_store(&g_multi_menu, 0);
        atomic_store(&g_multi_command, 0);
    }
#endif
    load_once();
    if (!strcmp(act, "AcceptChanges")) { int ch = 0;
        // Even a stale widget or caller cannot commit an obsolete camera mode.
        if (atomic_load(&g_pend[K_CAM]) >= 0) atomic_store(&g_pend[K_CAM], 0);
#if defined(__ANDROID__)
        if (atomic_load(&g_fps_auto)) {
            atomic_store(&g_val[K_FPS], fps_default());
            if (atomic_load(&g_pend[K_FPS]) >= 0) { atomic_store(&g_fps_auto, 0); ch = 1; }
        }
#endif
#if CUSTOM_FSR_PROBE
        int fsr_previous = atomic_load(&g_val[K_FSR]);
        int fsr_pending = atomic_load(&g_pend[K_FSR]);
        int fsr_was_explicit = atomic_load(&g_fsr_explicit);
        int sharp5_pending = atomic_exchange(&g_fsr_sharp5_pending, -1);
        int sharp5_changed = sharp5_pending >= 0 && sharp5_pending != atomic_load(&g_fsr_sharp5);
        if (sharp5_pending >= 0) {
            if (sharp5_changed) ch = 1;
            atomic_store(&g_fsr_sharp5, sharp5_pending);
        }
        int sharp_pending = atomic_exchange(&g_fsr_sharp_pending, -1);
        if (sharp_pending >= 0) {
            if (sharp_pending != atomic_load(&g_fsr_sharp) || !atomic_load(&g_fsr_sharp_explicit)) ch = 1;
            atomic_store(&g_fsr_sharp, sharp_pending);
            atomic_store(&g_fsr_sharp_explicit, 1);
        }
        if (fsr_pending >= 0 && !fsr_was_explicit) {
            atomic_store(&g_fsr_explicit, 1);
            ch = 1;
        }
#endif
        for (int i = 0; i < NK; i++) { int pd = atomic_exchange(&g_pend[i], -1); if (pd >= 0 && pd != atomic_load(&g_val[i])) { atomic_store(&g_val[i], pd); ch = 1; if (i == K_CAM) dm_cam_set_mode(pd); if (i == K_BRIGHT) LOG("自定义设置：暗处加亮 → %s（应用）", k_bright_name[pd]); if (i == K_SCALE3D) { dm_3d_scale_level_set(pd); LOG("自定义设置：3D 清晰度 → %s（应用）", k_scale3d_name[pd]); } if (i == K_Q3D) { int dm_3d_quality_mode_get(void); float dm_3d_scale_cur(void); dm_3d_quality_mode_set(pd); LOG("自定义设置：3D 画质 → %s（已交给 3D 比例控制，读回模式 %d，此刻 3D 比例 %.2f）", pd ? "画质优先" : "流畅优先", dm_3d_quality_mode_get(), dm_3d_scale_cur()); } if (i == 0) atomic_store(&g_lang_explicit, pd); if (i == K_VOICE) atomic_store(&g_voice_explicit, pd); if (i == K_MERC) atomic_store(&g_merc_explicit, pd); if (i == 0) LOG("自定义设置：语言 → %s（应用；下次启动生效）", k_lang_name[pd]); else if (i == K_VOICE) LOG("自定义设置：配音 → %s（应用；下次启动生效）", pd ? "English" : "中文");
#if defined(__ANDROID__)
            else if (i == K_FPS) LOG("自定义设置：帧率 → %s（应用）", k_fps_name[pd]);
#endif
            else LOG("自定义设置：%s → %s（应用）", k_keys[i], pd ? "开" : "关"); } }
#if CUSTOM_FSR_PROBE
        if (sharp5_changed || (fsr_pending >= 0 && (!fsr_was_explicit || fsr_previous != atomic_load(&g_val[K_FSR]))))
            fsr_apply(atomic_load(&g_val[K_FSR]));
#endif
        if (ch) save(
#if CUSTOM_FSR_PROBE
            fsr_pending >= 0 || sharp_pending >= 0 || sharp5_pending >= 0
#else
            0
#endif
            ); }
    else if (!strcmp(act, "CancelChanges")) {
#if CUSTOM_FSR_PROBE
        if (custom_pending_dirty()) LOG("Custom testprobe: pending changes cleared by CancelChanges");
#endif
        for (int i = 0; i < NK; i++) atomic_store(&g_pend[i], -1);
#if CUSTOM_FSR_PROBE
        atomic_store(&g_fsr_sharp_pending, -1);
        atomic_store(&g_fsr_sharp5_pending, -1);
#endif
#if CUSTOM_CHOICE_UI
        atomic_store(&g_fsr_choice_command, 0);
        g_fsr_menu = 0;
        atomic_store(&g_multi_command, 0);
        g_multi_menu = 0;
#endif
        atomic_store(&g_repaint, 1); }
    else if (!strcmp(act, "ResetToDefaults")) { for (int i = 1 + VOICE_ROW; i < NK; i++) {
#if CUSTOM_FSR_PROBE
        if (i == K_FSR) continue;
#endif
        atomic_store(&g_pend[i], k_def[i]); }
#if defined(__ANDROID__)
        atomic_store(&g_pend[K_FPS], fps_default());
#endif
        atomic_store(&g_repaint, 1); }   // 从 1 起（有配音行时从 2 起）：语言与单独配音不归「默认」管 | Start at 1 (2 with a voice row): language and separate voice are not reset by Default.
}

// ---- 选项页上的勾选框
// ---- Checkboxes on the options page
static uint8_t *main_base(void) { static uint8_t *b; if (!b) for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i].name, "main")) b = (uint8_t *)g_mod[i].base; return b; }
static uint64_t find_w(uint64_t w, const char *name, int dep) {   // 按名字找控件：名字 +8、子控件数组 +0x58、个数 +0x60 | find a widget by name: name +8, child widget array +0x58, count +0x60
    if (!w || dep > 14) return 0; const char *nm = (const char *)*(uint64_t *)(w + 8); if (nm && !strcmp(nm, name)) return w;
    uint64_t ch = *(uint64_t *)(w + 0x58), n = *(uint64_t *)(w + 0x60); if (!ch || n > 256) return 0;
    for (uint64_t i = 0; i < n; i++) { uint64_t r = find_w(*(uint64_t *)(ch + 8 * i), name, dep + 1); if (r) return r; }
    return 0;
}
#if defined(__ANDROID__)
// Frame the last visible FPS label, not just its checkbox: the number is to
// the right of that checkbox and otherwise falls outside the focus frame.
static uint64_t fps_focus_target(uint64_t sp, int count) {
    if (count < 1 || count > FPS_N) return 0;
    char name[64];
    snprintf(name, sizeof name, "%s_Label", k_fps_box[count - 1]);
    uint64_t label = find_w(sp, name, 0);
    return label && *(uint8_t *)(label + 0x50) ? label :
           find_w(sp, k_fps_box[count - 1], 0);
}
#endif
#if CUSTOM_CHOICE_UI
static dm_wref g_category_page;
static int g_category_current, g_category_ready;
static int g_choice_section = -1;
static uint32_t g_choice_open_id;
static int g_choice_back_latched;
static uint32_t g_category_gen;
int dm_android_touch_ui_change_begin(void);
void dm_android_touch_ui_change_end(void);
int dm_ui_custom_category_blocked(uint64_t root);
#if defined(DM_DROPDOWN_DIAGNOSTIC)
static int ddf_popup_open(uint64_t root) {
    uint64_t popup = find_w(root, "DropdownListContents", 0);
    return popup && *(uint8_t *)(popup + 0x50);
}
#endif
static int custom_category_update(uint64_t root, uint64_t sp) {
    if (g_game_rev != 34 && g_game_rev != 35) return -1;
    uint64_t rows = find_w(sp, "TouchCustomRows", 0), section[11];
    if (!rows || !*(uint8_t *)(rows + 0x50)) return -1;
    for (int i = 0; i < 11; ++i) {
        char name[64];
        if (i < 4) snprintf(name, sizeof name, "TouchCustomSection%s", k_categories[i]);
        else snprintf(name, sizeof name, "TouchChoicePage%d", i - 4);
        section[i] = find_w(rows, name, 0);
        if (!section[i] || *(uint64_t *)(section[i] + 0x30) != rows || !*(uint64_t *)section[i]) return -1;
    }
    int new_page = dm_wref_get(&g_category_page) != sp;
    if (new_page || g_category_gen != dm_ui_gen()) {
        g_pad_choice.command = 0;
        dm_wref_set(&g_category_page, sp);
        if (new_page) g_category_current = 0;
        g_category_ready = 0; g_choice_section = -1;
        g_category_gen = dm_ui_gen();
        atomic_store(&g_category_request, -1);
        atomic_store(&g_fsr_menu, 0); atomic_store(&g_multi_menu, 0);
        atomic_store(&g_fsr_choice_command, 0); atomic_store(&g_multi_command, 0);
    }
#if defined(DM_DROPDOWN_DIAGNOSTIC)
    if (dm_settings_probe_configured() && ddf_popup_open(root)) {
        atomic_store(&g_category_request, -1);
        return g_category_ready ? g_category_current : -1;
    }
#endif
    if (dm_ui_custom_category_blocked(root)) {
        g_pad_choice.command = 0;
        return g_category_ready ? g_category_current : -1;
    }
    int want = atomic_load(&g_category_request);
    int category_requested = want >= 0 && want < 4;
    if (category_requested) g_pad_choice.command = 0;
    if (dm_ui_touch_active())
        return !category_requested && g_category_ready ? g_category_current : -1;
    int base_target = category_requested ? want : g_category_current;
    if (!CUSTOM_FSR_CONTROLS_VISIBLE) atomic_store(&g_fsr_menu, 0);
    int multi = atomic_load(&g_multi_menu), fsr = atomic_load(&g_fsr_menu);
    int target = category_requested ? base_target : ((multi >= 1 && multi <= 4) || multi == 7) ? 3 + multi :
                 fsr >= 1 && fsr <= 2 ? 7 + fsr : g_category_current;
    if (g_category_ready && g_choice_section == target) {
        if (category_requested) {
            g_pad_choice.command = 0;
            atomic_store(&g_fsr_menu, 0); atomic_store(&g_multi_menu, 0);
            atomic_store(&g_fsr_choice_command, 0); atomic_store(&g_multi_command, 0);
            atomic_compare_exchange_strong(&g_category_request, &want, -1);
        }
        return g_category_current;
    }
    if (dm_ui_custom_category_blocked(root) || dm_ui_touch_active() ||
        !dm_android_touch_ui_change_begin())
        return !category_requested && g_category_ready ? g_category_current : -1;
    // Hide every section before moving anything; this avoids input to both
    // the old and new page even while a layout call is in progress.
    for (int i = 0; i < 11; ++i) {
        *(uint8_t *)(section[i] + 0x50) = 0;
        *(uint8_t *)(section[i] + 0x51) = 0;
    }
    g_category_ready = 0;
    dm_android_touch_ui_change_end();
    for (int i = 0; i < 11; ++i) {
        if (dm_ui_touch_active() || dm_ui_custom_category_blocked(root)) return -1;
        int32_t *rect = (int32_t *)(section[i] + 0x70), x = i == target ? 0 : 99999;
        if (rect[0] != 0 && rect[0] != 99999) return -1;
        if (rect[0] != x) {
            uint64_t fn = *(uint64_t *)(*(uint64_t *)section[i] + 0x10);
            if (!fn) return -1;
            rect[0] = x;
            ((void (*)(uint64_t))fn)(section[i]); // guest code outside touch lock
        }
    }
    if (!dm_android_touch_ui_change_begin()) return -1;
    if (!dm_ui_touch_active() && !dm_ui_custom_category_blocked(root)) {
        *(uint8_t *)(section[target] + 0x50) = 1;
        *(uint8_t *)(section[target] + 0x51) = 1;
        if (target >= 4) ++g_choice_open_id;
        g_category_current = base_target;
        if (category_requested) {
            g_pad_choice.command = 0;
            atomic_store(&g_fsr_menu, 0); atomic_store(&g_multi_menu, 0);
            atomic_store(&g_fsr_choice_command, 0); atomic_store(&g_multi_command, 0);
            atomic_compare_exchange_strong(&g_category_request, &want, -1);
        }
        g_choice_section = target; g_category_ready = 1;
    }
    dm_android_touch_ui_change_end();
    if (!g_category_ready) return -1;
    return g_category_current;
}
static void custom_category_marker(uint64_t root, uint64_t sp, int category) {
    uint64_t rows = find_w(sp, "TouchCustomRows", 0);
    uint64_t marker = find_w(rows, "TouchCustomCategoryActive", 0);
    uint64_t focus = find_w(rows, "TouchCustomSel", 0);
    if (category < 0 || category >= 4 || !marker || !focus ||
        *(uint64_t *)(marker + 0x30) != rows || *(uint64_t *)(focus + 0x30) != rows ||
        !*(uint64_t *)marker || *(uint64_t *)marker != *(uint64_t *)focus ||
        dm_ui_touch_active() || dm_ui_custom_category_blocked(root)) return;
    int32_t *r = (int32_t *)(marker + 0x70);
    int x = (category & 1) ? 816 : 0, y = category >= 2 ? 224 : 0;
    if (r[2] != 772 || r[3] != 198 || (r[0] != 99999 && r[0] != 0 && r[0] != 816) ||
        (r[1] != 0 && r[1] != 224) || (r[0] == x && r[1] == y)) return;
    uint64_t fn = *(uint64_t *)(*(uint64_t *)marker + 0x10);
    if (!fn || !dm_android_touch_ui_change_begin()) return;
    int safe = !dm_ui_touch_active() && !dm_ui_custom_category_blocked(root);
    if (safe) { r[0] = x; r[1] = y; }
    dm_android_touch_ui_change_end();
    if (safe) ((void (*)(uint64_t))fn)(marker);
}
#endif
#if CUSTOM_CHOICE_UI
// The selector uses native toggle widgets. A newly toggled option is accepted
// only if that whole option is inside the scroll viewport.
static int fsr_inside_view(int y, int h, int offset, int height) {
    return h > 0 && height > 0 && offset >= 0 &&
        (int64_t)y >= offset && (int64_t)y + h <= (int64_t)offset + height;
}
static int custom_choice_row_visible(uint64_t sp, uint64_t row, int category) {
    uint64_t rows = find_w(sp, "TouchCustomRows", 0);
    uint64_t view = rows ? *(uint64_t *)(rows + 0x30) : 0;
    uint64_t sv = view ? *(uint64_t *)(view + 0x30) : 0;
    const char *name = sv ? *(const char **)(sv + 8) : NULL;
    uint64_t section = row ? *(uint64_t *)(row + 0x30) : 0;
    const char *sn = section ? *(const char **)(section + 8) : NULL;
    char page_name[32];
    if (category >= 4 && category < 11)
        snprintf(page_name, sizeof page_name, "TouchChoicePage%d", category - 4);
    const char *want = category == 0 ? "TouchCustomSectionGraphics" :
                       category == 3 ? "TouchCustomSectionGeneral" :
                       category >= 4 && category < 11 ? page_name : NULL;
    if (!want || !row || !rows || !section || !sn || strcmp(sn, want) ||
        *(uint64_t *)(section + 0x30) != rows || !*(uint8_t *)(section + 0x50) ||
        *(int32_t *)(section + 0x70) != 0 || *(int32_t *)(section + 0x74) != 0 ||
        !*(uint8_t *)(rows + 0x50) ||
        !view || !sv || !name || strcmp(name, "ScrollView") ||
        !*(uint8_t *)(row + 0x50) || !*(uint8_t *)(view + 0x50) ||
        !*(uint8_t *)(sv + 0x50)) return 0;
    int32_t *r = (int32_t *)(row + 0x70);
    int vy = *(int32_t *)(view + 0x74), height = *(int32_t *)(sv + 0x7c);
    if (vy > 0 || vy == INT32_MIN) return 0;
    return fsr_inside_view(r[1], r[3], -vy, height);
}
#if defined(DM_DROPDOWN_DIAGNOSTIC) || defined(DM_LEGACY_FSR_TEST)
static int fsr_row_visible(uint64_t sp, uint64_t row) {
    return custom_choice_row_visible(sp, row, 0);
}
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
static dm_dropdown_fixture g_ddf;
static dm_wref g_ddf_page;
static const char *const g_ddf_focus_names[] = {
    "TouchDdpDropdown", "TouchDdpSetB", "TouchDdpApply", "TouchDdpDiscard", "TouchDdpDefault"
};
static uint64_t ddf_focus_target(uint64_t sp, int focus) {
    if (focus < 0 || focus > 4) return 0;
    uint64_t row = find_w(sp, g_ddf_focus_names[focus], 0);
    uint64_t section = row ? *(uint64_t *)(row + 0x30) : 0;
    uint64_t rows = find_w(sp, "TouchCustomRows", 0);
    if (!row || !section || section != find_w(rows, "TouchCustomSectionGraphics", 0) ||
        *(uint64_t *)(section + 0x30) != rows || !*(uint8_t *)(section + 0x50) ||
        *(int32_t *)(section + 0x70) != 0 || !*(uint8_t *)(row + 0x50) ||
        !dm_widget_is(main_base(), row, focus ? DM_VT_BUTTON : DA(0x20baff8))) return 0;
    return row;
}
static int ddf_block_host_transaction(void) {
    if (atomic_load(&g_ddf_guard_armed)) return 1;
    if (!dm_settings_probe_configured() || (g_game_rev != 34 && g_game_rev != 35)) return 0;
    uint8_t *base = main_base();
    uint64_t root = base ? *(uint64_t *)(base + DA(0x2f05458)) : 0;
    uint64_t sp = root ? dm_ui_top(root, "VideoOptionsPanel") : 0;
    int custom_open = sp && *(uint8_t *)(sp + 0x50) && ddf_focus_target(sp, 0);
    return dm_ddf_block_real_transaction(0, 1, custom_open, root && ddf_popup_open(root));
}
static void ddf_arm_host_guard(void) {
    if (!atomic_exchange(&g_ddf_guard_armed, 1))
        LOG("dm-dropdown-fixture host-transaction-guard=armed until process exit");
}
// Bounded, value-only readiness classification; no widget addresses or text.
// 1 category, 2 dropdown class, 3 ancestry, 4 modal/fault;
// 16+mask: bit 0 embedded text class, bit 1 status class,
// bit 2 status in viewport, bit 3 dropdown in viewport.
static int g_ddf_readiness = -1;
static void ddf_report_readiness(int code) {
    static unsigned logs;
    if (g_ddf_readiness == code) return;
    g_ddf_readiness = code;
    if (logs++ < 32) LOG("dm-dropdown-fixture readiness=%d", code);
}
static const char *const g_ddf_options[] = {
    "dmDdpOptionA", "dmDdpOptionB", "dmDdpOptionC", "dmDdpOptionD", "dmDdpOptionE"
};
static int ddf_displayed(uint8_t *base, uint64_t text) {
    if (!dm_widget_is(base, text, DM_VT_TEXT)) return -1;
    const char *s = *(const char **)(text + 0x88);
    size_t n = *(uint64_t *)(text + 0x90);
    if (!s || n > 128) return -1;
    for (int i = 0; i < 5; ++i) {
        const char *v = dm_str(base, g_ddf_options[i]);
        if (v && strlen(v) == n && !memcmp(s, v, n)) return i;
    }
    return -1;
}
static void ddf_text(uint8_t *base, uint64_t text, const char *value) {
    if (!value || !dm_widget_is(base, text, DM_VT_TEXT)) return;
    size_t n = strlen(value);
    const char *old = *(const char **)(text + 0x88);
    if (old && *(uint64_t *)(text + 0x90) == n && !memcmp(old, value, n)) return;
    ((void *(*)(uint64_t, const char *, uint64_t))(base + DA(0x136e5c)))(text + 0x88, value, n);
    ((void (*)(uint64_t))(base + DA(0xadc434)))(text);
}
static void ddf_pump(uint64_t root, uint64_t sp, int category) {
    static unsigned logs;
    int command = atomic_exchange(&g_ddf_command, 0);
    if (!dm_settings_probe_configured() || (g_game_rev != 34 && g_game_rev != 35)) return;
    if (dm_wref_get(&g_ddf_page) != sp) {
        dm_wref_set(&g_ddf_page, sp); dm_ddf_init(&g_ddf); command = 0;
    }
    uint64_t dd = find_w(sp, "TouchDdpDropdown", 0);
    uint8_t *base = main_base();
    if (category != 0) { ddf_report_readiness(1); return; }
    if (!dm_widget_is(base, dd, DA(0x20baff8))) { ddf_report_readiness(2); return; }
    if (!ddf_focus_target(sp, 0)) { ddf_report_readiness(3); return; }
    ddf_arm_host_guard();
    if (atomic_load(&g_ddf_fault) || dm_ui_custom_category_blocked(root)) {
        ddf_report_readiness(4); return;
    }
    int open = ddf_popup_open(root);
    if (command >= 1 && command <= 4 && !open) {
        static const char *const names[] = { "", "TouchDdpSetB", "TouchDdpApply", "TouchDdpDiscard", "TouchDdpDefault" };
        uint64_t button = find_w(sp, names[command], 0);
        if (dm_widget_is(base, button, DM_VT_BUTTON) && fsr_row_visible(sp, button)) {
            dm_ddf_command(&g_ddf, command);
            if (logs < 96) { LOG("dm-dropdown-fixture command=%d", command); ++logs; }
        }
    }
    uint64_t text = dd + 0x718;
    int text_ok = dm_widget_is(base, text, DM_VT_TEXT);
    int dd_visible = fsr_row_visible(sp, dd);
    if (text_ok && dd_visible) {
        if (g_ddf.sync_display && !open) {
            ddf_text(base, text, dm_str(base, g_ddf_options[g_ddf.pending]));
            dm_ddf_synced(&g_ddf, ddf_displayed(base, text));
        } else {
            dm_ddf_observe(&g_ddf, ddf_displayed(base, text));
        }
    }
    uint64_t status = find_w(sp, "TouchDdpStatus", 0);
    int status_ok = dm_widget_is(base, status, DM_VT_TEXT);
    int status_visible = status_ok && fsr_row_visible(sp, status);
    ddf_report_readiness(16 + text_ok + 2 * status_ok + 4 * status_visible + 8 * dd_visible);
    // The status remains useful even when the embedded native text is not
    // the expected class. Never read or write that text unless validated.
    if (status_visible) {
        char line[256];
        snprintf(line, sizeof line, "%s %c  %s %c  %s %c",
                 dm_str(base, "dmDdpApplied"), 'A' + g_ddf.applied,
                 dm_str(base, "dmDdpPending"), 'A' + g_ddf.pending,
                 dm_str(base, "dmDdpDisplay"), g_ddf.displayed < 0 ? '?' : 'A' + g_ddf.displayed);
        ddf_text(base, status, line);
    }
    static int last_applied = -1, last_pending = -1, last_display = -2, last_open = -1;
    if (logs < 96 && (last_applied != g_ddf.applied || last_pending != g_ddf.pending ||
                      last_display != g_ddf.displayed || last_open != open)) {
        LOG("dm-dropdown-fixture applied=%d pending=%d displayed=%d popup=%d",
            g_ddf.applied, g_ddf.pending, g_ddf.displayed, open);
        ++logs; last_applied = g_ddf.applied; last_pending = g_ddf.pending;
        last_display = g_ddf.displayed; last_open = open;
    }
}
#endif
#if CUSTOM_FSR_PROBE
static int fsr_backend(int *requested, int *level, int *status) {
    if (!dm_fsr_testprobe_set || !dm_fsr_testprobe_get || !dm_fsr_testprobe_set5 ||
        !dm_fsr_testprobe_get5 ||
        dm_fsr_testprobe_get(requested, level, status) != 0 ||
        (*requested != 0 && *requested != 1) || *level < -1 || *level > 3) return 0;
    int requested5, level5, status5;
    return dm_fsr_testprobe_get5(&requested5, &level5, &status5) == 0 &&
        requested5 == *requested && level5 >= -1 && level5 <= 4 &&
        (*level >= 0 || level5 >= 0);
}
static void fsr_sync(void) {
    int requested, level, status;
    if (!atomic_load(&g_fsr_explicit) && atomic_load(&g_pend[K_FSR]) < 0 &&
        fsr_backend(&requested, &level, &status)) {
        if (level < 0) return; // A five-stop value must never be quantized.
        atomic_store(&g_val[K_FSR], requested ? level + 1 : 0);
        if (!atomic_load(&g_fsr_sharp_explicit) && atomic_load(&g_fsr_sharp_pending) < 0)
            atomic_store(&g_fsr_sharp, level);
    }
}
static int fsr_shown(void) {
    int pd = atomic_load(&g_pend[K_FSR]);
    return pd >= 0 ? pd : atomic_load(&g_val[K_FSR]);
}
static int fsr_sharp_shown(void) {
    int pd = atomic_load(&g_fsr_sharp_pending);
    return pd >= 0 ? pd : atomic_load(&g_fsr_sharp);
}
static int fsr_select_upscaler(int enabled) {
    int requested, level, status;
    if ((enabled != 0 && enabled != 1) || !fsr_backend(&requested, &level, &status)) return 0;
    int shown = fsr_shown();
    if (shown < 0 || shown > 4) return 0;
    int sharp = shown ? shown - 1 : fsr_sharp_shown();
    int mode = dm_fsr_mode_encode(enabled, sharp);
    if (mode < 0) return 0;
    if (shown != mode) {
        atomic_store(&g_fsr_sharp_pending, sharp);
        atomic_store(&g_pend[K_FSR], mode);
    }
    return 1;
}
#if defined(DM_LEGACY_FSR_TEST)
static int fsr_select_sharp(int sharp) {
    int requested, level, status;
    int shown = fsr_shown();
    if (shown < 1 || shown > 4 || sharp < 0 || sharp > 3 ||
        !fsr_backend(&requested, &level, &status)) return 0;
    atomic_store(&g_fsr_sharp_pending, sharp);
    atomic_store(&g_pend[K_FSR], sharp + 1);
    return 1;
}
#endif
static int fsr_five_shown(void) {
    int five = atomic_load(&g_fsr_sharp5_pending);
    if (five < 0) five = atomic_load(&g_fsr_sharp5);
    if (five >= 0 && five <= 4) return five;
    int legacy = fsr_shown() ? fsr_shown() - 1 : fsr_sharp_shown();
    return legacy == 0 ? 0 : legacy == 1 ? 5 : legacy == 2 ? 2 : 4;
}
static int fsr_select_five(int five) {
    int requested, level, status;
    if (five < 0 || five > 4 || !fsr_shown() ||
        !fsr_backend(&requested, &level, &status)) return 0;
    atomic_store(&g_fsr_sharp5_pending, five);
    return 1;
}
#else
// Production has no FSR bridge; shared UI logic cannot open those pages.
static int fsr_backend(int *requested, int *level, int *status) {
    (void)requested; (void)level; (void)status; return 0;
}
static int fsr_shown(void) { return 0; }
static int fsr_five_shown(void) { return 0; }
#endif

// The original guest button class supplies hit testing and artwork. Widgets
// are shown only inside their validated category or dedicated choice page.
enum { CHOICE_INVALID = -1, CHOICE_BUSY = 0, CHOICE_READY = 1 };
static void choice_invalid(const char *name, const char *reason) {
    // Report each invalid generated widget once per UI generation, without
    // flooding the log on every frame.
    static char seen[64][48];
    static unsigned used;
    static uint32_t generation;
    if (generation != dm_ui_gen()) { generation = dm_ui_gen(); used = 0; }
    for (unsigned i = 0; i < used; ++i) if (!strcmp(seen[i], name)) return;
    if (used < 64) {
        snprintf(seen[used++], sizeof seen[0], "%s", name);
        LOG("Custom settings: invalid widget %s (%s)", name, reason);
    }
}
static int choice_inert(uint64_t sp, const char *name, int category) {
    char page_name[32];
    if (category >= 4 && category < 11)
        snprintf(page_name, sizeof page_name, "TouchChoicePage%d", category - 4);
    const char *section_name = category == 0 ? "TouchCustomSectionGraphics" :
                               category == 3 ? "TouchCustomSectionGeneral" :
                               category >= 4 && category < 11 ? page_name : "";
    uint64_t section = find_w(sp, section_name, 0), w = find_w(sp, name, 0);
    if (!w || !*(uint8_t *)(w + 0x50)) return 1;
    return section && *(uint64_t *)(w + 0x30) == section &&
           *(int32_t *)(w + 0x70) == 99999;
}
static int choice_widget_set(uint64_t root, uint64_t sp, const char *name, int on,
                             int x, uint64_t expected_class, int category) {
    char page_name[32];
    if (category >= 4 && category < 11)
        snprintf(page_name, sizeof page_name, "TouchChoicePage%d", category - 4);
    uint64_t section = find_w(sp, category == 0 ? "TouchCustomSectionGraphics" :
                                  category == 3 ? "TouchCustomSectionGeneral" :
                                  category >= 4 && category < 11 ? page_name : "", 0);
    uint64_t widget = find_w(section, name, 0);
    if (!widget || *(uint64_t *)(widget + 0x30) != section ||
        !dm_widget_is(main_base(), widget, expected_class)) {
        choice_invalid(name, "missing, wrong parent, or wrong class");
        return CHOICE_INVALID;
    }
    int32_t *r = (int32_t *)(widget + 0x70);
    if (r[0] != x && r[0] != 99999) {
        choice_invalid(name, "unexpected position");
        return CHOICE_INVALID;
    }
    if ((r[0] == x) == !!on && !!*(uint8_t *)(widget + 0x50) == !!on &&
        !!*(uint8_t *)(widget + 0x51) == !!on) return 1;
    uint64_t fn = *(uint64_t *)(*(uint64_t *)widget + 0x10);
    if (!fn) { choice_invalid(name, "layout callback unavailable"); return CHOICE_INVALID; }
    if (dm_ui_touch_active() || dm_ui_custom_category_blocked(root) ||
        !dm_android_touch_ui_change_begin()) return CHOICE_BUSY;
    *(uint8_t *)(widget + 0x50) = 0;
    *(uint8_t *)(widget + 0x51) = 0;
    dm_android_touch_ui_change_end();
    if (dm_ui_touch_active() || dm_ui_custom_category_blocked(root)) return 0;
    if (r[0] != (on ? x : 99999)) {
        r[0] = on ? x : 99999;
        ((void (*)(uint64_t))fn)(widget);
    }
    if (!on) return 1;
    if (!dm_android_touch_ui_change_begin()) return 0;
    int safe = !dm_ui_touch_active() && !dm_ui_custom_category_blocked(root);
    if (safe) { *(uint8_t *)(widget + 0x50) = 1; *(uint8_t *)(widget + 0x51) = 1; }
    dm_android_touch_ui_change_end();
    return safe;
}
static int choice_scaled_size(uint64_t w, int *out_w, int *out_h) {
    if (!dm_widget_is(main_base(), w, DM_VT_BUTTON)) return 0;
    int32_t *r = (int32_t *)(w + 0x70);
    float scale = *(float *)(w + 0x80);
    if (r[2] <= 0 || r[3] <= 0 || r[2] > 10000 || r[3] > 10000 ||
        !(scale > 0 && scale <= 4)) return 0;
    float wf = r[2] * scale, hf = r[3] * scale;
    *out_w = (int)wf + ((float)(int)wf < wf);
    *out_h = (int)hf + ((float)(int)hf < hf);
    return 1;
}
static uint64_t custom_choice_reject(const char *reason) {
    LOG("Custom settings: selector rejected (%s)", reason);
    return 0;
}
static uint64_t custom_choice_widget(uint64_t sp, const char *name, int category) {
    uint64_t w = find_w(sp, name, 0), rows = find_w(sp, "TouchCustomRows", 0);
    uint64_t section = w ? *(uint64_t *)(w + 0x30) : 0;
    char page_name[32];
    if (category >= 4 && category < 11)
        snprintf(page_name, sizeof page_name, "TouchChoicePage%d", category - 4);
    const char *want = category == 0 ? "TouchCustomSectionGraphics" :
                       category == 3 ? "TouchCustomSectionGeneral" :
                       category >= 4 && category < 11 ? page_name : NULL;
    const char *sn = section ? *(const char **)(section + 8) : NULL;
    if (!want || !dm_widget_is(main_base(), w, DM_VT_BUTTON) || !rows ||
        !section || !sn || strcmp(sn, want) ||
        *(uint64_t *)(section + 0x30) != rows ||
        !*(uint8_t *)(w + 0x50) || !*(uint8_t *)(w + 0x51) || !*(uint8_t *)(section + 0x50) ||
        !*(uint8_t *)(rows + 0x50) ||
        *(int32_t *)(section + 0x70) != 0 || *(int32_t *)(section + 0x74) != 0)
        return custom_choice_reject("widget or section");
    // The game can insert an inner scrolling view. Rectangles at different
    // levels need not share a scale; use the game's own screen-space hit
    // tests (as dm_ui_wheel_on does) rather than comparing their raw fields.
    uint64_t scroll = 0, parent = *(uint64_t *)(rows + 0x30);
    for (int depth = 0; parent && depth < 4; ++depth) {
        const char *n = *(const char **)(parent + 8);
        if (!*(uint8_t *)(parent + 0x50)) return custom_choice_reject("hidden ancestor");
        if (n && !strcmp(n, "ScrollView")) { scroll = parent; break; }
        parent = *(uint64_t *)(parent + 0x30);
    }
    if (!scroll || !*(uint64_t *)w || !*(uint64_t *)scroll)
        return custom_choice_reject("scroll ancestor");
    uint64_t button_hit = *(uint64_t *)(*(uint64_t *)w + 0x48);
    uint64_t scroll_hit = *(uint64_t *)(*(uint64_t *)scroll + 0x48);
    uint8_t *base = main_base();
    int W = *(int32_t *)(base + DA(0x211da38)), H = *(int32_t *)(base + DA(0x211da3c));
    if (!button_hit || !scroll_hit || W <= 0 || H <= 0 || W > 16384 || H > 16384)
        return custom_choice_reject("hit-test unavailable");
    int found = 0;
    for (int y = 8; y < H; y += 16) for (int x = 8; x < W; x += 16) {
        uint64_t xy = (uint32_t)x | ((uint64_t)(uint32_t)y << 32);
        if (((int (*)(uint64_t, uint64_t))button_hit)(w, xy) & 1) {
            if (!(((int (*)(uint64_t, uint64_t))scroll_hit)(scroll, xy) & 1))
                return custom_choice_reject("clipped");
            found = 1;
        }
    }
    return found ? w : custom_choice_reject("offscreen");
}
static uint64_t fsr_choice_widget(uint64_t sp, const char *name) {
    return custom_choice_widget(sp, name, 0);
}
static int choice_merge(int status, int update, uint64_t sp, const char *name,
                        int category, int on) {
    if (update == CHOICE_READY || (!on && choice_inert(sp, name, category))) return status;
    if (update == CHOICE_INVALID || status == CHOICE_INVALID) return CHOICE_INVALID;
    return CHOICE_BUSY;
}
static int g_fsr_ready[2], g_multi_ready[7];
#if CUSTOM_FSR_PROBE
static int fsr_choice_action(uint64_t sp, int command) {
    // Keep the implementation and values, but reject hidden controls.
    if (!CUSTOM_FSR_CONTROLS_VISIBLE) return 0;
    if (g_game_rev != 34 && g_game_rev != 35) return 0;
    char name[48];
    if (command == 30 || command == 31) {
        int menu = command - 29;
        snprintf(name, sizeof name, "TouchFsrClose%c", menu == 1 ? 'U' : 'S');
        if (g_fsr_menu != menu || !custom_choice_widget(sp, name, menu == 1 ? 8 : 9)) return 0;
        g_fsr_menu = 0;
        return 1;
    }
    if (command == 1 || command == 2) {
        int index = command == 1 ? !!fsr_shown() : fsr_five_shown();
        if (command == 2 && !fsr_shown()) return 0;
        snprintf(name, sizeof name, command == 1 ? "TouchFsrUpscaleButton%d" : "TouchFsrSharpButton%d", index);
        if (!fsr_choice_widget(sp, name)) return 0;
        atomic_store(&g_multi_menu, 0);
        g_fsr_menu = g_fsr_menu == command ? 0 : command;
        g_fsr_focus = command - 1;
        g_fsr_item = command == 1 ? !!fsr_shown() : (index == 5 ? 1 : index);
        return 1;
    }
    int menu = command >= 20 && command <= 24 ? 2 : command >= 10 && command <= 11 ? 1 : 0;
    int item = menu == 2 ? command - 20 : command - 10;
    if (!menu || menu != g_fsr_menu || (menu == 2 && !fsr_shown())) return 0;
    snprintf(name, sizeof name, "TouchFsrChoice%c%d", menu == 1 ? 'U' : 'S', item);
    if (!custom_choice_widget(sp, name, menu == 1 ? 8 : 9)) return 0;
    int ok = menu == 1 ? fsr_select_upscaler(item) : fsr_select_five(item);
    if (ok) g_fsr_menu = 0;
    return ok;
}
static int fsr_choices_pump(uint64_t root, uint64_t sp, int category) {
    static dm_wref page;
    static uint32_t generation;
    g_fsr_ready[0] = g_fsr_ready[1] = CHOICE_INVALID;
    if (!CUSTOM_FSR_CONTROLS_VISIBLE) {
        atomic_store(&g_fsr_menu, 0);
        atomic_store(&g_fsr_choice_command, 0);
        return 0;
    }
    if (!atomic_load(&g_loaded) || (g_game_rev != 34 && g_game_rev != 35)) {
        g_fsr_menu = 0;
        atomic_store(&g_fsr_choice_command, 0);
        return 0;
    }
    if (dm_wref_get(&page) != sp || generation != dm_ui_gen() || category != 0) {
        dm_wref_set(&page, sp);
        generation = dm_ui_gen();
        g_fsr_menu = 0; g_fsr_focus = 0; g_fsr_item = 0;
        atomic_store(&g_fsr_choice_command, 0);
    }
    if (category != 0) return 0;
    int requested, level, status;
    if (!fsr_backend(&requested, &level, &status) || dm_ui_custom_category_blocked(root)) {
        g_fsr_menu = 0;
        atomic_store(&g_fsr_choice_command, 0);
    }
    if (dm_ui_custom_category_blocked(root)) return 0;
    if (dm_ui_touch_active()) {
        int available = fsr_backend(&requested, &level, &status);
        g_fsr_ready[0] = available ? CHOICE_BUSY : CHOICE_INVALID;
        g_fsr_ready[1] = available && fsr_shown() ? CHOICE_BUSY : CHOICE_INVALID;
        return available;
    }
    int available = fsr_backend(&requested, &level, &status);
    int shown = fsr_shown(), five = fsr_five_shown();
    if (!shown) { g_fsr_focus = 0; if (g_fsr_menu == 2) g_fsr_menu = 0; }
    int up_ready = CHOICE_READY, sharp_ready = CHOICE_READY;
    for (int i = 0; i < 2; ++i) {
        char name[32]; snprintf(name, sizeof name, "TouchFsrUpscaleButton%d", i);
        int on = available && !!shown == i;
        int s = choice_widget_set(root, sp, name, on, 700, DM_VT_BUTTON, 0);
        up_ready = choice_merge(up_ready, s, sp, name, 0, on);
    }
    for (int i = 0; i < 6; ++i) {
        char name[32]; snprintf(name, sizeof name, "TouchFsrSharpButton%d", i);
        int on = available && shown && five == i;
        int s = choice_widget_set(root, sp, name, on, 700, DM_VT_BUTTON, 0);
        sharp_ready = choice_merge(sharp_ready, s, sp, name, 0, on);
    }
    int title = choice_widget_set(root, sp, "TouchFsrSharpTitle", available && shown, 0, DM_VT_TEXT, 0);
    if (title == CHOICE_INVALID && !choice_inert(sp, "TouchFsrSharpTitle", 0))
        sharp_ready = CHOICE_INVALID;
    g_fsr_ready[0] = available ? up_ready : CHOICE_INVALID;
    g_fsr_ready[1] = available && shown ? sharp_ready : CHOICE_INVALID;
    int command = atomic_load(&g_fsr_choice_command);
    if (command) {
        g_pad_choice.command = 0;
        int status = command == 1 || command == 2 ? g_fsr_ready[command - 1] : CHOICE_INVALID;
        if (status != CHOICE_BUSY && atomic_compare_exchange_strong(&g_fsr_choice_command, &command, 0)) {
            int accepted = status == CHOICE_READY && fsr_choice_action(sp, command);
            LOG("Custom testprobe: FSR command=%d status=%d accepted=%d", command, status, accepted);
        }
    }
    return available;
}
#else
static int fsr_choice_action(uint64_t sp, int command) {
    (void)sp; (void)command; return 0;
}
static int fsr_choices_pump(uint64_t root, uint64_t sp, int category) {
    (void)root; (void)sp; (void)category;
    g_fsr_ready[0] = g_fsr_ready[1] = CHOICE_INVALID;
    atomic_store(&g_fsr_menu, 0); atomic_store(&g_fsr_choice_command, 0);
    return 0;
}
#endif
static int multi_key(int kind) {
    static const int keys[] = { K_FPS, K_SCALE3D, K_BRIGHT, 0 };
    return kind == 6 ? K_Q3D : kind >= 0 && kind < 4 ? keys[kind] : -1;
}
static int multi_count(int kind) {
    return kind == 0 ? (fps_default() == 3 ? 4 : 3) : kind == 3 ? LANG_N : kind == 6 ? 2 : 3;
}
static int multi_category(int kind) { return kind == 3 ? 3 : 0; }
static int scale3d_visible(void) {
    int pending = atomic_load(&g_pend[K_Q3D]);
    return (pending >= 0 ? pending : atomic_load(&g_val[K_Q3D])) == 1;
}
static int multi_shown(int kind) {
    int key = multi_key(kind);
    if (key < 0) return -1;
    int value = atomic_load(&g_pend[key]);
    if (value < 0) value = atomic_load(&g_val[key]);
    return kind == 0 ? fps_effective(value) : value;
}
static int multi_action(uint64_t sp, int category, int command) {
    if (!atomic_load(&g_loaded) || (g_game_rev != 34 && g_game_rev != 35)) return 0;
    int kind = command >= 100 ? (command - 100) / 10 :
               command >= 20 ? command - 20 : command - 10;
    if (multi_key(kind) < 0 || multi_category(kind) != category ||
        (kind == 1 && !scale3d_visible())) return 0;
    int count = multi_count(kind), shown = multi_shown(kind);
    if (shown < 0 || shown >= count) return 0;
    char name[48];
    if ((command >= 10 && command < 14) || command == 16) {
        snprintf(name, sizeof name, "TouchChoiceSelected%d%d", kind, shown);
        if (!custom_choice_widget(sp, name, category)) return 0;
        atomic_store(&g_fsr_menu, 0);
        g_multi_menu = g_multi_menu == kind + 1 ? 0 : kind + 1;
        g_multi_item = shown;
        return 1;
    }
    if ((command >= 20 && command < 24) || command == 26) {
        snprintf(name, sizeof name, "TouchChoiceClose%d", kind);
        if (g_multi_menu != kind + 1 || !custom_choice_widget(sp, name, kind + 4)) return 0;
        g_multi_menu = 0;
        return 1;
    }
    int item = (command - 100) % 10;
    if (command < 100 || item < 0 || item >= count || g_multi_menu != kind + 1) return 0;
    snprintf(name, sizeof name, "TouchChoiceItem%d%d", kind, item);
    if (!custom_choice_widget(sp, name, kind + 4)) return 0;
    if (item != shown) atomic_store(&g_pend[multi_key(kind)], item);
    g_multi_menu = 0;
    return 1;
}
static void pad_choice_defer(uint64_t sp, int section, int category, int key,
                             int fsr, int command) {
    uint32_t epoch = atomic_load(&g_choice_epoch);
    g_pad_choice.page = sp;
    g_pad_choice.generation = dm_ui_gen();
    g_pad_choice.open_id = g_choice_open_id;
    g_pad_choice.section = section;
    g_pad_choice.category = category;
    g_pad_choice.key = key;
    g_pad_choice.fsr = fsr;
    g_pad_choice.epoch = epoch;
    g_pad_choice.command = command;
    if (epoch != atomic_load(&g_choice_epoch)) g_pad_choice.command = 0;
}
static void pad_choice_retry(uint64_t root, uint64_t sp, int section, int category,
                             int key, int status) {
    if (!g_pad_choice.command) return;
    if (g_pad_choice.page != sp || g_pad_choice.generation != dm_ui_gen() ||
        g_pad_choice.open_id != g_choice_open_id || g_pad_choice.epoch != atomic_load(&g_choice_epoch) ||
        g_pad_choice.section != section ||
        g_pad_choice.category != category || g_pad_choice.key != key) {
        g_pad_choice.command = 0;
        return;
    }
    if (dm_ui_touch_active() || dm_ui_custom_category_blocked(root) || status == CHOICE_BUSY) return;
    int command = g_pad_choice.command, fsr = g_pad_choice.fsr;
    g_pad_choice.command = 0;
    if (status == CHOICE_READY) {
        if (fsr) fsr_choice_action(sp, command);
        else multi_action(sp, category, command);
    }
}
static int multi_choices_pump(uint64_t root, uint64_t sp, int category) {
    static dm_wref page;
    static uint32_t generation;
    static int last_category = -1;
    for (int i = 0; i < 7; ++i) g_multi_ready[i] = CHOICE_INVALID;
    if (dm_wref_get(&page) != sp || generation != dm_ui_gen() || category != last_category) {
        dm_wref_set(&page, sp); generation = dm_ui_gen(); last_category = category;
        g_multi_menu = 0;
        atomic_store(&g_multi_command, 0);
    }
    if (!atomic_load(&g_loaded) || (g_game_rev != 34 && g_game_rev != 35) || (category != 0 && category != 3) ||
        dm_ui_custom_category_blocked(root)) {
        g_multi_menu = 0; atomic_store(&g_multi_command, 0); return 0;
    }
    if (dm_ui_touch_active()) {
        for (int kind = 0; kind <= 6; ++kind)
            if (multi_key(kind) >= 0 && multi_category(kind) == category &&
                (kind != 1 || scale3d_visible()))
                g_multi_ready[kind] = CHOICE_BUSY;
        return 1;
    }
    for (int kind = 0; kind <= 6; ++kind) {
        if (multi_key(kind) < 0) continue;
        if (multi_category(kind) != category) continue;
        int total = kind == 0 ? 4 : kind == 3 ? LANG_N : kind == 6 ? 2 : 3;
        int count = multi_count(kind), shown = multi_shown(kind);
        if (shown < 0 || shown >= count) continue;
        int enabled = kind != 1 || scale3d_visible();
        int status = enabled ? CHOICE_READY : CHOICE_INVALID;
        if (kind == 1) {
            int s = choice_widget_set(root, sp, "TouchCustom_scale3d_Text", enabled, 0, DM_VT_TEXT, category);
            if (s == CHOICE_INVALID && !choice_inert(sp, "TouchCustom_scale3d_Text", category))
                status = CHOICE_INVALID;
        }
        for (int i = 0; i < total; ++i) {
            char name[48];
            snprintf(name, sizeof name, "TouchChoiceSelected%d%d", kind, i);
            int on = enabled && i == shown;
            int s = choice_widget_set(root, sp, name, on, 700, DM_VT_BUTTON, category);
            if (enabled) status = choice_merge(status, s, sp, name, category, on);
            if (kind == 1 || kind == 2) {
                snprintf(name, sizeof name, "TouchChoiceHint%d%d", kind, i);
                s = choice_widget_set(root, sp, name, on, 0, DM_VT_TEXT, category);
                if (s == CHOICE_INVALID && !choice_inert(sp, name, category))
                    status = CHOICE_INVALID;
            }
        }
        g_multi_ready[kind] = status;
    }
    int command = atomic_load(&g_multi_command);
    if (command) {
        g_pad_choice.command = 0;
        int kind = command >= 100 ? (command - 100) / 10 :
                   command >= 20 ? command - 20 : command - 10;
        int status = kind >= 0 && kind < 7 ? g_multi_ready[kind] : CHOICE_INVALID;
        if (status != CHOICE_BUSY && atomic_compare_exchange_strong(&g_multi_command, &command, 0)) {
            int accepted = status == CHOICE_READY && multi_action(sp, category, command);
#if CUSTOM_FSR_PROBE
            LOG("Custom testprobe: choice command=%d status=%d accepted=%d", command, status, accepted);
#else
            (void)accepted;
#endif
        }
    }
    return 1;
}

// Dedicated pages replace (rather than overlay) the active category.  All
// their actions are validated against the visible section and scroll clip.
static void choice_page_pump(uint64_t root, uint64_t sp, int category, int page) {
    int dm_padmode_current(void);
    uint64_t dm_padmode_page_keys(uint64_t);
    uint64_t dm_guest_frame(void);
    void dm_ui_wheel_on(uint64_t, int);
    if (!CUSTOM_FSR_CONTROLS_VISIBLE && (page == 8 || page == 9)) {
        g_pad_choice.command = 0;
        atomic_store(&g_fsr_menu, 0);
        atomic_store(&g_fsr_choice_command, 0);
        dm_padmode_page_keys(0);
        return;
    }
    static int previous = -1, home, last_off, last_dir, last_item, stuck;
    static uint32_t previous_gen, previous_open;
    static uint64_t last_scroll_frame;
    if (previous != page || previous_gen != dm_ui_gen() || previous_open != g_choice_open_id) {
        previous = page; previous_gen = dm_ui_gen(); home = 1; stuck = 0;
        previous_open = g_choice_open_id; last_dir = 0; last_item = -1;
        last_off = -1; last_scroll_frame = 0;
    }
    if (dm_ui_custom_category_blocked(root)) {
        g_pad_choice.command = 0; dm_padmode_page_keys(0); return;
    }
    int pad = dm_padmode_current();
    if (!pad) g_pad_choice.command = 0;
    uint64_t keys = pad ? dm_padmode_page_keys(DM_BTN_UP | DM_BTN_DOWN | DM_BTN_LEFT |
                                                DM_BTN_RIGHT | DM_BTN_A | DM_BTN_B) : 0;
    int kind = page - 4, is_multi = multi_key(kind) >= 0;
    int total = kind == 0 ? 4 : kind == 3 ? LANG_N : kind == 4 || kind == 6 ? 2 : kind == 5 ? 5 : 3;
    if (kind == 1 && !scale3d_visible()) {
        g_pad_choice.command = 0;
        atomic_store(&g_multi_menu, 0); atomic_store(&g_multi_command, 0);
        return;
    }
    if (keys & DM_BTN_B) {
        g_pad_choice.command = 0;
        g_choice_back_latched = 1;
        if (is_multi) atomic_store(&g_multi_menu, 0); else atomic_store(&g_fsr_menu, 0);
        return;
    }
    int count = is_multi ? multi_count(kind) : total;
    int requested, level, status;
    if (!is_multi && (!fsr_backend(&requested, &level, &status) || (kind == 5 && !fsr_shown()))) {
        g_pad_choice.command = 0;
        atomic_store(&g_fsr_menu, 0); return;
    }
    if (is_multi && multi_category(kind) != category) {
        g_pad_choice.command = 0; atomic_store(&g_multi_menu, 0); return;
    }
    int *item = is_multi ? &g_multi_item : &g_fsr_item;
    if (*item < 0 || *item >= count) *item = 0;
    if (keys & (DM_BTN_UP | DM_BTN_DOWN | DM_BTN_LEFT | DM_BTN_RIGHT))
        g_pad_choice.command = 0;
    if (atomic_load(is_multi ? &g_multi_command : &g_fsr_choice_command)) {
        g_pad_choice.command = 0;
        keys &= ~DM_BTN_A;
    }
    if (dm_ui_touch_active()) {
        if ((keys & DM_BTN_A) && !g_pad_choice.command &&
            !(keys & (DM_BTN_UP | DM_BTN_DOWN | DM_BTN_LEFT | DM_BTN_RIGHT)))
            pad_choice_defer(sp, page, category, *item, !is_multi,
                             is_multi ? 100 + 10 * kind + *item : (kind == 4 ? 10 : 20) + *item);
        return;
    }
    int geometry_ok = 1, item_status[6];
    for (int i = 0; i < 6; ++i) item_status[i] = CHOICE_INVALID;
    int current = is_multi ? multi_shown(kind) : kind == 4 ? !!fsr_shown() : fsr_five_shown();
    int current_count = kind == 5 ? 6 : total;
    if (current < 0 || current >= current_count) return;
    for (int i = 0; i < current_count; ++i) {
        char name[48]; snprintf(name, sizeof name, "TouchChoiceCurrent%d%d", kind, i);
        int state = choice_widget_set(root, sp, name, i == current, 700, DM_VT_TEXT, page);
        if (state == CHOICE_INVALID && !choice_inert(sp, name, page)) geometry_ok = 0;
    }
    for (int i = 0; i < total; ++i) {
        char name[48];
        if (is_multi) snprintf(name, sizeof name, "TouchChoiceItem%d%d", kind, i);
        else snprintf(name, sizeof name, "TouchFsrChoice%c%d", kind == 4 ? 'U' : 'S', i);
        int state = choice_widget_set(root, sp, name, i < count, (i % 2) * 700, DM_VT_BUTTON, page);
        if (i < count) item_status[i] = state;
        if (state == CHOICE_INVALID && !choice_inert(sp, name, page))
            geometry_ok = 0;
        if (i < count) {
            int width, height; uint64_t button = find_w(sp, name, 0);
            if (!choice_inert(sp, name, page) &&
                (!choice_scaled_size(button, &width, &height) || width > 700 || height > 160))
                geometry_ok = 0;
        }
    }
    char close[48];
    if (is_multi) snprintf(close, sizeof close, "TouchChoiceClose%d", kind);
    else snprintf(close, sizeof close, "TouchFsrClose%c", kind == 4 ? 'U' : 'S');
    int close_status = choice_widget_set(root, sp, close, 1, 700, DM_VT_BUTTON, page);
    if (close_status == CHOICE_INVALID && !choice_inert(sp, close, page)) geometry_ok = 0;
    {
        int width, height; uint64_t button = find_w(sp, close, 0);
        if (!choice_inert(sp, close, page) &&
            (!choice_scaled_size(button, &width, &height) || width > 700 || height > 160))
            geometry_ok = 0;
    }
    if (!geometry_ok) {
        int command = is_multi ? atomic_exchange(&g_multi_command, 0) :
                                 atomic_exchange(&g_fsr_choice_command, 0);
        if (command) LOG("Custom settings: choice page command rejected (button geometry)");
        g_pad_choice.command = 0;
        if (is_multi) atomic_store(&g_multi_command, 0);
        else atomic_store(&g_fsr_choice_command, 0);
        if (close_status == CHOICE_READY && is_multi && command == 20 + kind) multi_action(sp, category, command);
        else if (close_status == CHOICE_READY && !is_multi && command == (kind == 4 ? 30 : 31)) fsr_choice_action(sp, command);
        g_pad_choice.command = 0;
        return;
    }
    {
        int delta = (keys & DM_BTN_DOWN) ? 2 : (keys & DM_BTN_UP) ? -2 :
                    (keys & DM_BTN_RIGHT) ? 1 : (keys & DM_BTN_LEFT) ? -1 : 0;
        if (*item + delta >= 0 && *item + delta < count) *item += delta;
        int had_pending = g_pad_choice.command;
        if (!delta) pad_choice_retry(root, sp, page, category, *item, item_status[*item]);
        if ((keys & DM_BTN_A) && !delta && !had_pending) {
            int command = is_multi ? 100 + 10 * kind + *item : (kind == 4 ? 10 : 20) + *item;
            if (item_status[*item] == CHOICE_BUSY)
                pad_choice_defer(sp, page, category, *item, !is_multi, command);
            else if (item_status[*item] == CHOICE_READY) {
                if (is_multi) multi_action(sp, category, command);
                else fsr_choice_action(sp, command);
            }
        }
    }
    _Atomic int *queue = is_multi ? &g_multi_command : &g_fsr_choice_command;
    int command = atomic_load(queue);
    if (command) {
        int selected = is_multi ? command - 100 - 10 * kind :
                       command - (kind == 4 ? 10 : 20);
        int is_close = is_multi ? command == 20 + kind : command == (kind == 4 ? 30 : 31);
        int status = is_close ? close_status :
                     selected >= 0 && selected < count ? item_status[selected] : CHOICE_INVALID;
        if (status != CHOICE_BUSY && atomic_compare_exchange_strong(queue, &command, 0) &&
            status == CHOICE_READY) {
            if (is_multi) multi_action(sp, category, command);
            else fsr_choice_action(sp, command);
        }
    }

    char name[48];
    if (is_multi) snprintf(name, sizeof name, "TouchChoiceItem%d%d", kind, *item);
    else snprintf(name, sizeof name, "TouchFsrChoice%c%d", kind == 4 ? 'U' : 'S', *item);
    uint64_t focus = find_w(sp, name, 0), frame = find_w(sp, "TouchCustomSel", 0);
    if (frame) {
        int32_t *r = (int32_t *)(frame + 0x70), want[4] = {99999, 0, r[2], r[3]};
        int width, height;
        if (pad && item_status[*item] == CHOICE_READY &&
            focus && choice_scaled_size(focus, &width, &height)) {
            int32_t *f = (int32_t *)(focus + 0x70);
            want[0] = f[0] - 30; want[1] = f[1] - 10;
            want[2] = width + 60; want[3] = height + 20;
        }
        if (memcmp(r, want, sizeof want)) {
            memcpy(r, want, sizeof want);
            ((void (*)(uint64_t))*(uint64_t *)(*(uint64_t *)frame + 0x10))(frame);
        }
    }
    uint64_t rows = find_w(sp, "TouchCustomRows", 0), view = rows ? *(uint64_t *)(rows + 0x30) : 0;
    uint64_t sv = view ? *(uint64_t *)(view + 0x30) : 0;
    uint64_t target = pad ? focus : home ? find_w(sp, "TouchChoicePageTitle0", 0) : 0;
    if (!pad && home) {
        snprintf(name, sizeof name, "TouchChoicePageTitle%d", kind);
        target = find_w(sp, name, 0);
    }
    uint64_t now = dm_guest_frame();
    if (target && view && sv && now - last_scroll_frame >= 4) {
        int32_t *r = (int32_t *)(target + 0x70);
        int off = -*(int32_t *)(view + 0x74), height = *(int32_t *)(sv + 0x7c);
        int w, h = r[3];
        if (pad && choice_scaled_size(target, &w, &h)) (void)w;
        if (off >= 0 && height > 0) {
            int direction = r[1] < off ? 1 : r[1] + h > off + height ? -1 : 0;
            if (!direction) { home = 0; stuck = 0; }
            else {
                if (off == last_off && direction == last_dir && *item == last_item) ++stuck;
                else stuck = 0;
                last_off = off; last_dir = direction; last_item = *item;
                if (stuck < 2) { last_scroll_frame = now; dm_ui_wheel_on(sv, direction); }
                else home = 0;
            }
        }
    }
}
#if CUSTOM_FSR_PROBE && defined(DM_LEGACY_FSR_TEST)
// Compatibility regression for the retired combined prototype.
static int fsr_cycle(void) {
    int requested, level, status, shown = fsr_shown();
    if (!fsr_backend(&requested, &level, &status) || shown < 0 || shown > 4) return 0;
    int next = (shown + 1) % 5;
    atomic_store(&g_pend[K_FSR], next);
    if (next) atomic_store(&g_fsr_sharp_pending, next - 1);
    else if (shown) atomic_store(&g_fsr_sharp_pending, shown - 1);
    return 1;
}
static void fsr_show_options(uint64_t sp, int shown);
static int fsr_controller(uint64_t sp, uint64_t row) {
    if ((g_game_rev != 34 && g_game_rev != 35) ||
        !dm_widget_is(main_base(), row, DM_VT_TEXT) || !fsr_row_visible(sp, row))
        return 0;
    if (!fsr_cycle()) return 0;
    fsr_show_options(sp, atomic_load(&g_pend[K_FSR]));
    return 1;
}
#endif
#if CUSTOM_FSR_PROBE
static const char *fsr_status_key(int available, int shown, int pending, int applied,
                                  int requested, int level, int status) {
    if (!available) return "dmCustomFsrUnavailable";
    if (pending >= 0 && pending != applied) return "dmCustomFsrPending";
    if (!shown) return NULL;
    if (!requested || level != shown - 1) return "dmCustomFsrWaiting";
    if (status == DM_FSR_TESTPROBE_ENCODED) return "dmCustomFsrEncoded";
    if (status == DM_FSR_TESTPROBE_FALLBACK) return "dmCustomFsrFallback";
    return "dmCustomFsrWaiting";
}
static void fsr_paint(uint64_t row) {
    if (!dm_widget_is(main_base(), row, DM_VT_TEXT)) return;
    int requested = 0, level = 0, status = 0, pd = atomic_load(&g_pend[K_FSR]);
    int shown = pd >= 0 ? pd : atomic_load(&g_val[K_FSR]);
    if (shown < 0 || shown > 4) shown = 0;
    int available = fsr_backend(&requested, &level, &status);
    int five_pending = atomic_load(&g_fsr_sharp5_pending);
    int five = atomic_load(&g_fsr_sharp5);
    const char *detail_key;
    if ((pd >= 0 && pd != atomic_load(&g_val[K_FSR])) ||
        (five_pending >= 0 && five_pending != five)) detail_key = "dmCustomFsrPending";
    else if (available && five >= 0 && shown) {
        int req5, lev5, state5;
        if (dm_fsr_testprobe_get5(&req5, &lev5, &state5) != 0 || !req5 || lev5 != five)
            detail_key = "dmCustomFsrWaiting";
        else detail_key = state5 == DM_FSR_TESTPROBE_ENCODED ? "dmCustomFsrEncoded" :
                          state5 == DM_FSR_TESTPROBE_FALLBACK ? "dmCustomFsrFallback" :
                          "dmCustomFsrWaiting";
    } else detail_key = fsr_status_key(available, shown, pd, atomic_load(&g_val[K_FSR]),
                                        requested, level, status);
    const char *detail = detail_key ? dm_ui(detail_key) : "";
    char text[1024]; snprintf(text, sizeof text, "%s", detail);
    size_t n = strlen(text);
    if (*(uint64_t *)(row + 0x90) == n && !memcmp(*(const char **)(row + 0x88), text, n)) return;
    uint8_t *b = main_base();
    ((void *(*)(uint64_t, const char *, uint64_t))(b + DA(0x136e5c)))(row + 0x88, text, n);
    ((void (*)(uint64_t))(b + DA(0xadc434)))(row);
}
#endif
#endif
// Must match touch_layout.py _CUSTOM_GROUPS. Keep platform-hidden keys here:
// navigation skips widgets absent from this particular overlay.
static const char *const k_nav_keys[] = {
    "lang",
#if VOICE_ROW
    "voice",
#endif
    "icloud",
    "auto_mana", "merc_pot", "auto_buff", "pot_pick", "gem_pick", "loot_filter",
    "map_mark", "drop_light", "drop_haptic", "item_notes", "store_btn", "boss_pct", "touch_swap_above",
    "eco_fps", "q3d", "scale3d", "bright"
};
#if CUSTOM_CHOICE_UI
static const char *custom_nav_key(int i) {
    static const char *const graphics[] = { "eco_fps", "q3d", "bright", "scale3d" };
    int n = (int)(sizeof k_nav_keys / sizeof *k_nav_keys);
    return i >= n - 4 ? graphics[i - (n - 4)] : k_nav_keys[i];
}
static int custom_key_category(int k) {
    if (k < 0 || k >= NK) return -1;
    const char *s = k_keys[k];
    static const char *const graphics[] = { "eco_fps", "q3d", "scale3d", "bright", "fsr_upscale" };
    static const char *const gameplay[] = { "auto_mana", "merc_pot", "auto_buff", "pot_pick", "gem_pick", "loot_filter" };
    static const char *const interface[] = { "map_mark", "drop_light", "drop_haptic", "item_notes", "store_btn", "boss_pct", "touch_swap_above" };
    for (unsigned i = 0; i < sizeof graphics / sizeof *graphics; ++i) if (!strcmp(s, graphics[i])) return 0;
    for (unsigned i = 0; i < sizeof gameplay / sizeof *gameplay; ++i) if (!strcmp(s, gameplay[i])) return 1;
    for (unsigned i = 0; i < sizeof interface / sizeof *interface; ++i) if (!strcmp(s, interface[i])) return 2;
    return 3;
}
static int custom_category_first(uint64_t sp, int category) {
    for (unsigned i = 0; i < sizeof k_nav_keys / sizeof *k_nav_keys; ++i) {
        int k = key_index(custom_nav_key((int)i)); char name[64];
        if (custom_key_category(k) != category) continue;
        if (k == K_SCALE3D && !scale3d_visible()) continue;
        int composite = k == K_FSR || k == K_FPS || k == K_Q3D || k == K_SCALE3D || k == K_BRIGHT || k == 0;
        snprintf(name, sizeof name, "TouchCustom_%s%s", k_keys[k], composite ? "_Text" : "");
        if (find_w(sp, name, 0)) return k;
    }
    return -1;
}
#endif
static int custom_nav_step(uint64_t sp, int sel, int dir) {
    int n = (int)(sizeof k_nav_keys / sizeof *k_nav_keys), at = -1;
    if (dir != -1 && dir != 1) return sel;
    for (int i = 0; i < n; i++) if (key_index(
#if CUSTOM_CHOICE_UI
        custom_nav_key(i)
#else
        k_nav_keys[i]
#endif
    ) == sel) { at = i; break; }
    if (at < 0) return sel;
    for (int i = at + dir; i >= 0 && i < n; i += dir) {
        int k = key_index(
#if CUSTOM_CHOICE_UI
            custom_nav_key(i)
#else
            k_nav_keys[i]
#endif
        ); char name[64];
        if (k < 0) continue;
#if CUSTOM_CHOICE_UI
        if (g_category_ready && custom_key_category(k) != g_category_current) continue;
        if (k == K_SCALE3D && !scale3d_visible()) continue;
#endif
        snprintf(name, sizeof name, "TouchCustom_%s%s", k_keys[k],
#if CUSTOM_CHOICE_UI
                 (k == K_FSR || k == K_FPS || k == K_Q3D || k == K_SCALE3D || k == K_BRIGHT || k == 0) ? "_Text" :
#endif
                 "");
        if (find_w(sp,
#if CUSTOM_CHOICE_UI
                   name,
#else
                   k == 0 ? k_lang_box[LANG_N - 1] : name,
#endif
                   0)) return k;
    }
    return sel;
}
// 勾选框的状态（本机逐字节差分，点一下只变这几处）：+0xa88 是它自己的「勾上」标志（点击按它翻转）；
// +0x6e8..+0x6f4 是「常态 / 按下 / 悬停 / 禁用」四个帧号，勾上 = 4 5 6 -1、没勾 = 0 1 3 2（= 布局里 toggled* / untoggled* 那几项）；+0x610 是此刻画的帧
// 读写这几处之前核控件是勾选框那个类（dm_widget.h）：不是就当没勾、不写，并记红
// Checkbox state (byte-by-byte diff on this machine; one tap changes only these places): +0xa88 is its own "checked" flag (a click toggles it);
// +0x6e8..+0x6f4 are the four frame ids "normal / pressed / hover / disabled", checked = 4 5 6 -1, unchecked = 0 1 3 2 (= the toggled* / untoggled* entries in the layout); +0x610 is the frame drawn right now
// Before reading or writing these, check the widget is of the checkbox class (dm_widget.h): if not, treat it as unchecked, do not write, and log a failure
DM_WIDGET_RED_DEF
#define TOGGLED(w) (dm_widget_is(main_base(), (w), DM_VT_TOGGLE) && *(uint8_t *)((w) + 0xa88) != 0)
static void set_toggle(uint64_t w, int on) {
    if (!DM_WIDGET_OK(main_base(), w, DM_VT_TOGGLE, "自定义页")) return;
    static const int32_t fr[2][4] = { { 0, 1, 3, 2 }, { 4, 5, 6, -1 } };
    *(uint8_t *)(w + 0xa88) = on != 0; memcpy((void *)(w + 0x6e8), fr[on != 0], sizeof fr[0]); *(int32_t *)(w + 0x610) = fr[on != 0][0];
}
#if CUSTOM_FSR_PROBE && defined(DM_LEGACY_FSR_TEST)
static void fsr_show_options(uint64_t sp, int shown) {
    uint64_t box[5];
    if (shown < 0 || shown > 4) return;
    for (int i = 0; i < 5; ++i) {
        char name[40]; snprintf(name, sizeof name, "TouchCustomFsrOption%d", i);
        box[i] = find_w(sp, name, 0);
        if (!dm_widget_is(main_base(), box[i], DM_VT_TOGGLE)) return;
    }
    for (int i = 0; i < 5; ++i) if (TOGGLED(box[i]) != (i == shown)) set_toggle(box[i], i == shown);
}
static void fsr_radio_pump(uint64_t root, uint64_t sp, dm_wref *seen) {
    uint64_t box[5];
    for (int i = 0; i < 5; ++i) {
        char name[40]; snprintf(name, sizeof name, "TouchCustomFsrOption%d", i);
        box[i] = find_w(sp, name, 0);
        if (!dm_widget_is(main_base(), box[i], DM_VT_TOGGLE)) return;
    }
    int pd = atomic_load(&g_pend[K_FSR]);
    int shown = pd >= 0 ? pd : atomic_load(&g_val[K_FSR]);
    int requested, level, status;
    if (shown < 0 || shown > 4) return;
    if (dm_wref_get(seen) != box[0]) dm_wref_set(seen, box[0]);
    else if (!dm_ui_custom_category_blocked(root) && fsr_backend(&requested, &level, &status)) {
        for (int i = 0; i < 5; ++i) {
            if (i != shown && TOGGLED(box[i]) && fsr_row_visible(sp, box[i])) {
                if (i) atomic_store(&g_fsr_sharp_pending, i - 1);
                else if (shown) atomic_store(&g_fsr_sharp_pending, shown - 1);
                shown = i; atomic_store(&g_pend[K_FSR], i); break;
            }
        }
    }
    for (int i = 0; i < 5; ++i) if (TOGGLED(box[i]) != (i == shown)) set_toggle(box[i], i == shown);
}
#endif
// 多项单选行（语言六项、镜头视角三项）：几个勾选框互斥、存一个键 i（值 = 选中第几项）。页刚出现（布局里一律没勾）先摆成该显示的值、这一帧不当玩家点了；
// 之后点没选中的那一项 = 选它，点已选中的那一项不变（摆回勾上）。改了只记待定值，点「应用」才生效
// Multi-option radio rows (language: six, camera view: three): the checkboxes are mutually exclusive and store one key i (value = which option is selected).
// When the page has just appeared (everything unchecked in the layout), first set what should show and do not treat this frame as a tap; after that,
// tapping an unselected option = select it, tapping the selected one changes nothing (it is re-checked). A change only records the pending value; Apply makes it take effect
static void radio_pump(uint64_t sp, int i, const char *const *box, const char *const *name, int n, dm_wref *seen) {
    uint64_t bx[8]; int ok = n <= 8; for (int k = 0; ok && k < n; k++) { bx[k] = find_w(sp, box[k], 0); ok &= bx[k] && *(uint8_t *)(bx[k] + 0x50); }
    if (!ok) return;
    int pd0 = atomic_load(&g_pend[i]), shown = pd0 >= 0 ? pd0 : dm_custom_get(k_keys[i]), to = shown;
#if defined(__ANDROID__)
    if (i == K_FPS) to = shown = fps_effective(shown);
#endif
    if (dm_wref_get(seen) != bx[0]) dm_wref_set(seen, bx[0]);
    else for (int k = 0; k < n; k++) if (k != shown && TOGGLED(bx[k])) { to = k; break; }
    if (to != shown) { atomic_store(&g_pend[i], to); LOG("自定义设置：%s → %s（点「应用」生效）", k_keys[i], name[to]); }
    for (int k = 0; k < n; k++) if (TOGGLED(bx[k]) != (k == to)) set_toggle(bx[k], k == to);
}
void dm_custom_ui_pump(unsigned long long root) {
    // A mode switch temporarily detaches and recreates the page.  Do not
    // interpret that transient absence as a user closing the settings page.
    if (!root || dm_ui_unstable() || !main_base()) {
#if CUSTOM_CHOICE_UI
        g_pad_choice.command = 0;
#endif
        return;
    }
    static dm_wref seen[NK];   // 每行最近见到的勾选框（带界面代号：重建后取到 0 = 页刚出现） | Most recently seen checkbox of each row (with UI generation: 0 after a rebuild = page just appeared)
    static uint32_t seen_gen;
    uint64_t sp = dm_ui_top(root, "VideoOptionsPanel"); if (!sp || !*(uint8_t *)(sp + 0x50)) {   // 「自定义」页 = 借来的视频页（界面根的直接子，与设置页并列）。页不在屏上：没点「应用」的勾选作废（同原版不应用就离开），下次出现重摆 | The 「自定义」(Custom) page = the borrowed video page (a direct child of the UI root, alongside the settings page). Page not on screen: checkbox changes without tapping 「应用」(Apply) are discarded (same as leaving without applying in the original game), and it is laid out again the next time it appears
        int was = 0; for (int i = 0; i < NK; i++) was |= seen[i].w != 0;
        if (was) {
#if CUSTOM_FSR_PROBE
            if (custom_pending_dirty()) LOG("Custom testprobe: pending changes cleared because VideoOptionsPanel is hidden or absent");
#endif
            for (int i = 0; i < NK; i++) atomic_store(&g_pend[i], -1);
#if CUSTOM_FSR_PROBE
            atomic_store(&g_fsr_sharp_pending, -1);
            atomic_store(&g_fsr_sharp5_pending, -1);
#endif
        }
        memset(seen, 0, sizeof seen);
#if CUSTOM_CHOICE_UI
        dm_wref_set(&g_category_page, 0); g_category_ready = 0; g_choice_section = -1;
        g_pad_choice.command = 0;
        g_choice_back_latched = 0;
        atomic_store(&g_category_request, -1); atomic_store(&g_fsr_menu, 0);
        atomic_store(&g_multi_menu, 0); atomic_store(&g_fsr_choice_command, 0);
        atomic_store(&g_multi_command, 0);
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
        dm_wref_set(&g_ddf_page, 0); atomic_store(&g_ddf_command, 0);
#endif
        return; }
    // A recreated checkbox may reuse the same address, so wref revalidation
    // alone cannot establish that its contents still represent our pending
    // value. Repaint on generation change rather than reading a false tap.
    uint32_t gen = dm_ui_gen();
    if (seen_gen != gen) { memset(seen, 0, sizeof seen); seen_gen = gen; }
#if CUSTOM_CHOICE_UI
#if defined(DM_DROPDOWN_DIAGNOSTIC)
    if (dm_settings_probe_configured() && (g_game_rev == 34 || g_game_rev == 35)) {
        int open = ddf_popup_open(root);
        int previous = atomic_exchange(&g_ddf_popup_observed, open);
        if (previous != open && atomic_load(&g_ddf_guard_armed))
            LOG("dm-dropdown-fixture popup_observed=%d", open);
    }
#endif
    int category = custom_category_update(root, sp);
    if (category < 0) { g_pad_choice.command = 0; return; }
    custom_category_marker(root, sp, category);
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
    ddf_pump(root, sp, category);
    // The host must not turn a popup click leaking through into pending Custom
    // changes. Repaint from the already-pending state after the popup closes.
    // This does not intercept the guest's own transaction buttons.
    static int ddf_was_open;
    int ddf_open = ddf_popup_open(root);
    if ((dm_settings_probe_configured() && ddf_open) || atomic_load(&g_ddf_fault)) {
        uint64_t dm_padmode_page_keys(uint64_t);
        dm_padmode_page_keys(0);
#if CUSTOM_FSR_PROBE
        g_pad_choice.command = 0;
#endif
        ddf_was_open = 1;
        return;
    }
    if (ddf_was_open) { memset(seen, 0, sizeof seen); ddf_was_open = 0; }
#endif
    load_once(); if (atomic_exchange(&g_repaint, 0)) memset(seen, 0, sizeof seen);
#if CUSTOM_CHOICE_UI
    if (g_choice_section >= 4 && g_choice_section < 11) {
        choice_page_pump(root, sp, category, g_choice_section);
        return;
    }
    int fsr_choices_ready = 0;
    int multi_choices_ready = 0;
    if (g_game_rev == 34 || g_game_rev == 35) {
#if CUSTOM_FSR_PROBE
        uint64_t row = find_w(sp, "TouchCustomFsrStatus", 0);
        if (dm_widget_is(main_base(), row, DM_VT_TEXT)) {
            fsr_sync();
            fsr_paint(row);
        }
#endif
        fsr_choices_ready = fsr_choices_pump(root, sp, category);
        multi_choices_ready = multi_choices_pump(root, sp, category);
#if CUSTOM_FSR_PROBE
        if (fsr_choices_ready) {
            uint64_t marker = find_w(sp, "TouchCustom_fsr_upscale_Text", 0);
            if (dm_widget_is(main_base(), marker, DM_VT_TEXT)) dm_wref_set(&seen[K_FSR], marker);
        }
#endif
        if (multi_choices_ready) {
            for (int kind = 0; kind <= 6; ++kind) if (multi_key(kind) >= 0 && multi_category(kind) == category) {
                char name[64]; int key = multi_key(kind);
                snprintf(name, sizeof name, "TouchCustom_%s_Text", k_keys[key]);
                uint64_t marker = find_w(sp, name, 0);
                if (dm_widget_is(main_base(), marker, DM_VT_TEXT)) dm_wref_set(&seen[key], marker);
            }
        }
    }
#endif
#if defined(__ANDROID__)
    int fps_count = fps_default() == 3 ? FPS_N : FPS_N - 1;
    static int fps_last_count;
    if (fps_last_count != fps_count) { memset(&seen[K_FPS], 0, sizeof seen[K_FPS]); fps_last_count = fps_count; }
    for (int k = 0; k < 2; k++) {
        uint64_t w = find_w(sp, k ? "TouchCustom_eco_fps_120_Label" : k_fps_box[3], 0);
        if (w) {
            int32_t *r = (int32_t *)(w + 0x70), x = fps_count == FPS_N ? (k ? 1300 : 1220) : 99999;
            if (r[0] != x) { r[0] = x; ((void (*)(uint64_t))*(uint64_t *)(*(uint64_t *)w + 0x10))(w); }
        }
    }
#endif
    if (atomic_load(&g_lang_explicit) < 0) atomic_store(&g_val[0], lang_running());   // 语言那一格没点过应用：生效值 = 此刻实际在跑的语言（读盘时游戏还没设语言，那时取到的不准） | Apply never tapped for the language cell: effective value = the language actually running right now (when read from disk the game has not set the language yet, so the value fetched then is not accurate)
#if VOICE_ROW
    if (atomic_load(&g_voice_explicit) < 0) atomic_store(&g_val[K_VOICE], voice_running());
#endif
    // 手柄模式：原版选项页的焦点只认表格里它自己的行，够不着我们的勾选框——十字键上下选行（原版手柄选中框 TouchCustomSel 框住这一行）、A 翻勾选（下面照「玩家点了」处理），其余键照旧归原版
    // Controller mode: the original options page's focus only recognizes its own rows in the table and cannot reach our checkboxes. D-pad up/down selects a row
    // (the original controller selection frame TouchCustomSel frames that row), A toggles the checkbox (handled below as "the player tapped it"), and all other
    // buttons go to the original as before
    { int dm_padmode_current(void); uint64_t dm_padmode_page_keys(uint64_t); static int sel; static dm_wref sel_sp; int pad = dm_padmode_current();
#if CUSTOM_CHOICE_UI
      static int sel_category = -1;
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
      static int ddf_focus = -1;
      static uint32_t ddf_focus_gen;
      int ddf_entered = 0;
#endif
      { uint64_t cm = find_w(root, "ConfirmationModal", 1); if (cm && *(uint8_t *)(cm + 0x50)) pad = 0; }   // 原版「设定已更改，应用 / 放弃」确认框开着：键全还给它（实测：不让的话 A 落在我们这一行上、点不到「应用」） | The original "Settings changed, Apply / Discard" confirmation box is open: hand all keys back to it (measured: otherwise A lands on our row and "Apply" cannot be reached)
#if CUSTOM_CHOICE_UI
      if (!pad) g_pad_choice.command = 0;
#endif
      if (dm_wref_get(&sel_sp) != sp) { dm_wref_set(&sel_sp, sp); sel = 0;
#if defined(DM_DROPDOWN_DIAGNOSTIC)
          ddf_focus = -1;
          ddf_entered = 1;
#endif
      }
#if CUSTOM_CHOICE_UI
      if (sel == K_FSR) {
          int first = custom_category_first(sp, category);
          if (first >= 0) sel = first;
      }
      if (sel_category != category || custom_key_category(sel) != category) {
          int first = custom_category_first(sp, category);
          if (first >= 0) sel = first;
          sel_category = category;
#if defined(DM_DROPDOWN_DIAGNOSTIC)
          ddf_focus = -1;
          ddf_entered = 1;
#endif
      }
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
      if (ddf_focus_gen != gen) { ddf_focus_gen = gen; ddf_entered = 1; }
      // The diagnostic sits before the real Graphics rows. Start focus there
      // after a page rebuild so controller auto-scroll cannot hide it.
      if (ddf_entered && pad && category == 0 && dm_settings_probe_configured() &&
          ddf_focus_target(sp, 0)) ddf_focus = 0;
#endif
#if CUSTOM_CHOICE_UI
      if (pad && g_fsr_menu && category == 0) sel = K_FSR;
      if (pad && g_multi_menu) sel = multi_key(g_multi_menu - 1);
      if (sel == K_SCALE3D && !scale3d_visible()) sel = K_Q3D;
      if (sel < 0 || sel >= NK) { g_pad_choice.command = 0; return; }
#endif
      uint64_t dm = find_w(sp, "TouchCustomSel", 0), tw = 0, cw = 0; char nm[64];
      if (pad) {
#if CUSTOM_CHOICE_UI
          uint64_t dm_padmode_page_held(void);
          if (g_choice_back_latched && !(dm_padmode_page_held() & DM_BTN_B))
              g_choice_back_latched = 0;
#endif
          uint64_t ev = dm_padmode_page_keys(DM_BTN_UP | DM_BTN_DOWN | DM_BTN_A
#if CUSTOM_CHOICE_UI
                                                    | DM_BTN_LEFT | DM_BTN_RIGHT
                                                    | ((g_choice_back_latched || sel == K_FSR || sel == K_FPS || sel == K_SCALE3D ||
                                                        sel == K_BRIGHT || sel == K_Q3D || sel == 0) ? DM_BTN_B : 0)
#endif
                                                    );
#if CUSTOM_CHOICE_UI
          if (ev & (DM_BTN_UP | DM_BTN_DOWN | DM_BTN_LEFT | DM_BTN_RIGHT | DM_BTN_B))
              g_pad_choice.command = 0;
          if (g_pad_choice.command) {
              int pending = g_pad_choice.command;
              int status = g_pad_choice.fsr ?
                  (fsr_choices_ready ? g_fsr_ready[g_fsr_focus] : CHOICE_BUSY) :
                  (multi_choices_ready && g_pad_choice.key >= 0 && g_pad_choice.key < 7 ?
                   g_multi_ready[g_pad_choice.key] : CHOICE_BUSY);
              int key = g_pad_choice.fsr ? sel : (sel == K_FPS ? 0 : sel == K_SCALE3D ? 1 :
                         sel == K_BRIGHT ? 2 : sel == 0 ? 3 : sel == K_Q3D ? 6 : -1);
              pad_choice_retry(root, sp, g_choice_section, category, key, status);
              if (pending && !g_pad_choice.command) ev &= ~DM_BTN_A;
          }
          if ((ev & DM_BTN_B) && !g_fsr_menu && !g_multi_menu && !g_choice_back_latched) {
              void dm_padmode_page_pulse(uint64_t);
              dm_padmode_page_pulse(DM_BTN_B);
              ev &= ~DM_BTN_B;
          }
          if (!g_fsr_menu && !g_multi_menu && (ev & (DM_BTN_LEFT | DM_BTN_RIGHT))) {
              int next = (category + ((ev & DM_BTN_RIGHT) ? 1 : 3)) % 4;
              atomic_store(&g_category_request, next);
#if defined(DM_DROPDOWN_DIAGNOSTIC)
              ddf_focus = -1;
#endif
              ev = 0;
          }
#endif
          // 上下键跳过页上没有的行（安卓导入包不出 iCloud 行，touch_layout.py _CUSTOM_HIDDEN）：停在没有的行上，选中框会消失，A 也没处落
          // Up / down skip rows the page does not have (the Android import pack has no iCloud row, touch_layout.py _CUSTOM_HIDDEN): stopping on a missing row would hide the selection frame and leave A nowhere to land
          int d = (ev & DM_BTN_DOWN) ? 1 : (ev & DM_BTN_UP) ? -1 : 0;
#if CUSTOM_CHOICE_UI
          if (sel == K_FSR && fsr_choices_ready) {
              if (g_fsr_menu) {
                  if (ev & DM_BTN_B) { g_fsr_menu = 0; ev = 0; }
                  else {
                      int count = g_fsr_menu == 1 ? 2 : 5;
                      int delta = d ? d * 2 : (ev & DM_BTN_RIGHT) ? 1 : (ev & DM_BTN_LEFT) ? -1 : 0;
                      if (delta) {
                          int next = g_fsr_item + delta;
                          if (next >= 0 && next < count) g_fsr_item = next;
                      }
                      if ((ev & DM_BTN_A) && !delta)
                          fsr_choice_action(sp, (g_fsr_menu == 1 ? 10 : 20) + g_fsr_item);
                      ev = 0;
                  }
                  d = 0;
              } else if (d && (g_fsr_focus || d > 0) && fsr_shown()) {
                  g_fsr_focus = d > 0 ? 1 : 0; d = 0; ev &= ~DM_BTN_A;
              }
              if ((ev & DM_BTN_A) && !d) {
                  int status = g_fsr_ready[g_fsr_focus];
                  if (status == CHOICE_BUSY && !g_pad_choice.command)
                      pad_choice_defer(sp, g_choice_section, category, sel, 1, 1 + g_fsr_focus);
                  else if (status == CHOICE_READY)
                      fsr_choice_action(sp, 1 + g_fsr_focus);
                  ev &= ~DM_BTN_A;
              }
          }
          int multi_kind = sel == K_FPS ? 0 : sel == K_SCALE3D ? 1 :
                           sel == K_BRIGHT ? 2 : sel == 0 ? 3 : sel == K_Q3D ? 6 : -1;
          if (multi_kind >= 0 && multi_choices_ready) {
              if (g_multi_menu == multi_kind + 1) {
                  if (ev & DM_BTN_B) { g_multi_menu = 0; ev = 0; }
                  else {
                      int delta = d ? d * 2 : (ev & DM_BTN_RIGHT) ? 1 : (ev & DM_BTN_LEFT) ? -1 : 0;
                      if (delta) {
                          int next = g_multi_item + delta;
                          if (next >= 0 && next < multi_count(multi_kind)) g_multi_item = next;
                      }
                      if ((ev & DM_BTN_A) && !delta)
                          multi_action(sp, category, 100 + 10 * multi_kind + g_multi_item);
                      ev = 0;
                  }
                  d = 0;
              } else if ((ev & DM_BTN_A) && !d) {
                  int status = g_multi_ready[multi_kind];
                  if (status == CHOICE_BUSY && !g_pad_choice.command)
                      pad_choice_defer(sp, g_choice_section, category, multi_kind, 0, 10 + multi_kind);
                  else if (status == CHOICE_READY)
                      multi_action(sp, category, 10 + multi_kind);
                  ev &= ~DM_BTN_A;
              }
          }
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
          if (!dm_settings_probe_configured() || category != 0) ddf_focus = -1;
          if (ddf_focus >= 0) {
              if (!ddf_focus_target(sp, ddf_focus)) ddf_focus = -1;
              else if (d) { ddf_focus = dm_ddf_focus_step(ddf_focus, d); ev &= ~DM_BTN_A; }
          } else if (sel == K_FPS && d == -1 && dm_settings_probe_configured() &&
                     ddf_focus_target(sp, 0)) {
              ddf_focus = 4; ev &= ~DM_BTN_A;
          } else
#endif
          sel = custom_nav_step(sp, sel, d);
#if CUSTOM_CHOICE_UI
          multi_kind = sel == K_FPS ? 0 : sel == K_SCALE3D ? 1 :
                       sel == K_BRIGHT ? 2 : sel == 0 ? 3 : sel == K_Q3D ? 6 : -1;
#endif
          snprintf(nm, sizeof nm, "TouchCustom_%s", k_keys[sel]); cw = find_w(sp, sel == 0 ? k_lang_box[LANG_N - 1] : nm, 0); snprintf(nm, sizeof nm, "TouchCustom_%s_Text", k_keys[sel]); tw = find_w(sp, nm, 0);   // 语言行：框住标签到最右那一格 | Language row: box from the label to the rightmost cell
#if CUSTOM_CHOICE_UI
          if (sel == K_FSR && fsr_choices_ready) {
              char focus_name[48];
              if (g_fsr_menu)
                  snprintf(focus_name, sizeof focus_name, "TouchFsrChoice%c%d", g_fsr_menu == 1 ? 'U' : 'S', g_fsr_item);
              else
                  snprintf(focus_name, sizeof focus_name, g_fsr_focus ? "TouchFsrSharpButton%d" : "TouchFsrUpscaleButton%d",
                           g_fsr_focus ? fsr_five_shown() : !!fsr_shown());
              cw = tw = find_w(sp, focus_name, 0);
          }
          if (multi_kind >= 0 && multi_choices_ready) {
              char focus_name[48];
              if (g_multi_menu == multi_kind + 1)
                  snprintf(focus_name, sizeof focus_name, "TouchChoiceItem%d%d", multi_kind, g_multi_item);
              else
                  snprintf(focus_name, sizeof focus_name, "TouchChoiceSelected%d%d", multi_kind, multi_shown(multi_kind));
              cw = tw = find_w(sp, focus_name, 0);
          }
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
          if (ddf_focus >= 0) {
              tw = cw = ddf_focus_target(sp, ddf_focus);
              if ((ev & DM_BTN_A) && cw && fsr_row_visible(sp, cw) &&
                  !dm_ui_custom_category_blocked(root) && !dm_ui_touch_active()) {
                  if (ddf_focus > 0) {
                      int empty = 0;
                      atomic_compare_exchange_strong(&g_ddf_command, &empty, ddf_focus);
                  } else {
                      static int warned;
                      if (!warned++) LOG("dm-dropdown-fixture controller open blocked: unverified popup isolation");
                  }
              }
              // Never let a fixture activation fall through to the real FSR row.
              ev &= ~DM_BTN_A;
          }
#endif
          if ((ev & DM_BTN_A) && cw && (dm_wref_get(&seen[sel]) == cw
#if CUSTOM_CHOICE_UI
                                         || (sel == K_FSR && dm_wref_get(&seen[sel]))
#endif
                                         )) {
#if CUSTOM_CHOICE_UI
              if (sel == K_FSR) { /* choice activation is handled above */ }
              else
#endif
              if (sel == K_VOICE || sel == K_Q3D || sel == K_TOUCH_SWAP) { int p0 = atomic_load(&g_pend[sel]), sh = p0 >= 0 ? p0 : atomic_load(&g_val[sel]); atomic_store(&g_pend[sel], !sh); set_toggle(cw, !sh); { uint64_t z = find_w(sp, rev_box(sel), 0); if (z) set_toggle(z, sh); }
                  LOG("自定义设置：%s → %d（手柄 A 在两项间切换；点「应用」生效）",k_keys[sel],!sh); }
#if defined(__ANDROID__)
              else if (sel == K_FPS) { int p0 = atomic_load(&g_pend[K_FPS]), sh = fps_effective(p0 >= 0 ? p0 : dm_custom_get("eco_fps")), to = (sh + 1) % fps_count; atomic_store(&g_pend[K_FPS], to);
                  for (int k = 0; k < FPS_N; k++) { uint64_t z = find_w(sp, k_fps_box[k], 0); if (z) set_toggle(z, k == to); }
                  LOG("自定义设置：帧率 → %s（点应用生效）", k_fps_name[to]); }
#endif
              else if (sel == K_BRIGHT) { int p0 = atomic_load(&g_pend[K_BRIGHT]), sh = p0 >= 0 ? p0 : atomic_load(&g_val[K_BRIGHT]), to = (sh + 1) % BRIGHT_N; atomic_store(&g_pend[K_BRIGHT], to);   // 暗处加亮三项：A 依次轮换 | brightening: A cycles through the three
                  for (int k = 0; k < BRIGHT_N; k++) { uint64_t z = find_w(sp, k_bright_box[k], 0); if (z) set_toggle(z, k == to); }
                  LOG("自定义设置：暗处加亮 → %s（手柄 A 在三项间轮换；点「应用」生效）", k_bright_name[to]); }
              else if (sel == K_SCALE3D) { int p0 = atomic_load(&g_pend[K_SCALE3D]), sh = p0 >= 0 ? p0 : atomic_load(&g_val[K_SCALE3D]), to = (sh + 1) % SCALE3D_N; atomic_store(&g_pend[K_SCALE3D], to);
                  for (int k = 0; k < SCALE3D_N; k++) { uint64_t z = find_w(sp, k_scale3d_box[k], 0); if (z) set_toggle(z, k == to); }
                  LOG("自定义设置：3D 清晰度 → %s（手柄 A 在三项间轮换；点「应用」生效）", k_scale3d_name[to]); }
              else if (sel == 0) { int p0 = atomic_load(&g_pend[0]), sh = p0 >= 0 ? p0 : atomic_load(&g_val[0]), to = (sh + 1) % LANG_N; atomic_store(&g_pend[0], to);   // 语言行是单选的六项：A 依次轮换，六个框当场摆好
                  for (int k = 0; k < LANG_N; k++) { uint64_t z = find_w(sp, k_lang_box[k], 0); if (z) set_toggle(z, k == to); }
                  LOG("自定义设置：语言 → %s（手柄 A 在六项间轮换；点「应用」生效）", k_lang_name[to]); }
              else set_toggle(cw, !TOGGLED(cw)); }
#if defined(__ANDROID__)
          if (sel == K_FPS
#if defined(DM_DROPDOWN_DIAGNOSTIC)
              && ddf_focus < 0
#endif
#if CUSTOM_CHOICE_UI
              && !multi_choices_ready
#endif
              ) cw = fps_focus_target(sp, fps_count);
#endif
      }
      if (dm) { int32_t *r = (int32_t *)(dm + 0x70), want[4] = { 99999, 0, r[2], r[3] };   /* 不用时只把 x 挪出屏：它在滚动区里，y 放远了会撑大可滚范围 | when unused only x is moved off screen: it is inside the scroll area, and a far-away y would enlarge the scrollable range */
          if (dm_padmode_current() && tw && cw) { int32_t *t = (int32_t *)(tw + 0x70), *c = (int32_t *)(cw + 0x70); int top = t[1] < c[1] ? t[1] : c[1], bot = t[1] + t[3] > c[1] + c[3] ? t[1] + t[3] : c[1] + c[3];   // 框住整行：文字与勾选框两者的上下沿取并，再各放 10 单位（原先只按文字框的高度算，文字框比字矮，框成了横穿文字中线的一条） | Frame the whole row: take the union of the top and bottom edges of the text and the checkbox, then pad 10 units on each side (previously computed from the text box height only; the text box is shorter than the glyphs, so the frame became a strip cutting across the middle of the text)
              want[0] = t[0] - 30; want[1] = top - 10; want[2] = c[0] + c[2] + 30 - want[0]; want[3] = bot - top + 20;
#if CUSTOM_CHOICE_UI
              int scaled_w, scaled_h;
              if (tw == cw && choice_scaled_size(cw, &scaled_w, &scaled_h)) {
                  want[2] = scaled_w + 60; want[3] = scaled_h + 20;
              }
#endif
              { static int lg; if (lg++ < 2) LOG("自定义设置：手柄选中框 文字框 %d,%d %dx%d 勾选框 %d,%d %dx%d → 框 %d,%d %dx%d", t[0], t[1], t[2], t[3], c[0], c[1], c[2], c[3], want[0], want[1], want[2], want[3]); } }
          if (memcmp(r, want, sizeof want)) { memcpy(r, want, sizeof want); ((void (*)(uint64_t))*(uint64_t *)(*(uint64_t *)dm + 0x10))(dm); } }
      // 这页可以滚（各行在原版滚动区里，touch_layout.py _custom_page）：手柄选到列表框外的行时，让原版滚动区自己滚到位——发滚轮，每 4 帧一格，直到这一行整行在框内。
      // 已滚的量 = 内层视图（行容器的父控件）矩形 y 的相反数；框高 = 滚动区（再上一级）的高。只读这两个数，不写原版控件
      // This page can scroll (the rows are in the original scroll area, touch_layout.py _custom_page): when the controller selects a row outside the list box, let the original scroll area scroll into place by itself -- send wheel events, one notch every 4 frames, until the whole row is inside the box.
      // Amount scrolled = the negative of the rect y of the inner view (the parent widget of the row container); box height = the height of the scroll area (one level further up). Only these two numbers are read; the original game's widgets are not written
      if (pad && tw && cw) { uint64_t rw = find_w(sp, "TouchCustomRows", 0), view = rw ? *(uint64_t *)(rw + 0x30) : 0, sv = view ? *(uint64_t *)(view + 0x30) : 0; static uint64_t lf; uint64_t dm_guest_frame(void); uint64_t f = dm_guest_frame();
          if (sv && f - lf >= 4) { int32_t *t = (int32_t *)(tw + 0x70), *c = (int32_t *)(cw + 0x70); int top = (t[1] < c[1] ? t[1] : c[1]) - 10, bot = (t[1] + t[3] > c[1] + c[3] ? t[1] + t[3] : c[1] + c[3]) + 10;
#if CUSTOM_CHOICE_UI
              int scaled_w, scaled_h;
              if (tw == cw && choice_scaled_size(cw, &scaled_w, &scaled_h))
                  bot = c[1] + scaled_h + 10;
#endif
              int off = -*(int32_t *)(view + 0x74), vh = *(int32_t *)(sv + 0x7c); if (vh <= 0) vh = 1260; void dm_ui_wheel_on(uint64_t, int);
              if (sel == 0
#if CUSTOM_CHOICE_UI
                  && !g_multi_menu
#endif
                  ) top = 0;   /* Return to the top only when the language list is closed. */
              // 滚到头了还差一点（最后一行「暗处加亮」整行比滚动区最底还低 24 单位）：同方向连着两格已滚量都没变就停，换行再算。不停的话每 4 帧发一次鼠标移动 + 滚轮，
              // iPhone 上把原版页面搅得自己往下滚、在暂停菜单和选项之间来回跳
              // Scrolled to the end and still a little short (the last row "Brighten dark places" ends 24 units below the bottom of the scroll area): stop once two notches in a row in the same
              // direction leave the scrolled amount unchanged; start again on another row. Otherwise a mouse move + wheel goes out every 4 frames, which on iPhone made the original page scroll by itself and jump between the pause menu and the options
              static int lo, ldir, lsel = -1, stuck; int dir = top < off ? 1 : bot > off + vh ? -1 : 0;
              int scroll_sel = sel;
#if CUSTOM_CHOICE_UI
              if (g_fsr_menu) scroll_sel = NK + 8 + 5 * g_fsr_menu + g_fsr_item;
              if (g_multi_menu) scroll_sel = NK + 32 + 6 * g_multi_menu + g_multi_item;
#endif
#if defined(DM_DROPDOWN_DIAGNOSTIC)
              if (ddf_focus >= 0) scroll_sel = NK + ddf_focus;
#endif
              if (scroll_sel != lsel || dir != ldir || off != lo) stuck = 0; else if (dir) stuck++;
              lsel = scroll_sel; ldir = dir; lo = off;
              if (dir && stuck < 2) { lf = f; dm_ui_wheel_on(sv, dir); } } } }
    radio_pump(sp, 0, k_lang_box, k_lang_name, LANG_N, &seen[0]);   // 语言行：六项单选，存一个键 lang | language row: six-option radio, one key lang
#if defined(__ANDROID__)
    radio_pump(sp, K_FPS, k_fps_box, k_fps_name, fps_count, &seen[K_FPS]);
#endif
    radio_pump(sp, K_BRIGHT, k_bright_box, k_bright_name, BRIGHT_N, &seen[K_BRIGHT]);   // 暗处加亮：三项单选，存一个键 bright | brightening: three-option radio, one key bright
    // 3D 清晰度：三项单选，存一个键 scale3d（Mac App 没有这一行：radio_pump 找不到勾选框就不动）
    // 3D resolution: three-option radio, one key scale3d (the Mac App has no such row: radio_pump does nothing when it finds no checkbox)
    radio_pump(sp, K_SCALE3D, k_scale3d_box, k_scale3d_name, SCALE3D_N, &seen[K_SCALE3D]);
    for (int i = 1; i < NK; i++) { if (i == K_CAM || i == K_BRIGHT || i == K_SCALE3D
#if CUSTOM_FSR_PROBE
        || i == K_FSR
#endif
#if defined(__ANDROID__)
        || i == K_FPS
#endif
        ) continue;
        char nm[48]; snprintf(nm, sizeof nm, "TouchCustom_%s", k_keys[i]);
        uint64_t w = find_w(sp, nm, 0); if (!w || !*(uint8_t *)(w + 0x50)) continue;
        int pd0 = atomic_load(&g_pend[i]), want = pd0 >= 0 ? pd0 : atomic_load(&g_val[i]);
        uint64_t z = rev_box(i) ? find_w(sp, rev_box(i), 0) : 0;   // 两项单选行（3D 画质：上下的「流畅优先」「画质优先」；换组位置）：存的仍是一个键，反面那一项是它的反面 | Two-option radio rows (3D quality: "Smoothness first" / "Quality first" stacked; swap-group position): still stores one key, the other option is its negation
        if (dm_wref_get(&seen[i]) != w) { dm_wref_set(&seen[i], w); set_toggle(w, want); if (z) set_toggle(z, !want); continue; }   // 页刚出现（布局里一律是没勾）：先摆成该显示的值，这一帧不当玩家点了 | The page has just appeared (in the layout everything is unchecked): first set it to the value it should show, and do not treat this frame as a player tap
        int on = TOGGLED(w), pd = atomic_load(&g_pend[i]), shown = pd >= 0 ? pd : atomic_load(&g_val[i]);
        if (z) {   // 点没选中的那一项 = 选它；点已选中的那一项不变（摆回勾上） | Tapping the item that is not selected = select it; tapping the one already selected changes nothing (it is put back to checked)
            int zon = TOGGLED(z), to = on != shown ? (on ? 1 : shown) : zon != !shown ? (zon ? 0 : shown) : shown;
            if (to != shown) { atomic_store(&g_pend[i], to); LOG("自定义设置：%s → %d（点「应用」生效）",k_keys[i],to); }
            if (TOGGLED(w) != to) set_toggle(w, to); if (TOGGLED(z) != !to) set_toggle(z, !to); continue; }
        if (on != shown) { atomic_store(&g_pend[i], on); LOG("自定义设置：%s 勾选框 → %s（点「应用」生效）", k_keys[i], on ? "勾上" : "取消"); } }
    // 语言那一行下面的「点应用后把 App 关掉重开」提示（TouchCustomLangHint，布局里先放在屏外）：勾选框此刻显示的值与正在跑的语言不一致时挪到标签正下方（横坐标取标签的）
    // The "tap Apply, then close and reopen the app" hint under the language row (TouchCustomLangHint, placed off screen in the layout): moved right under the label (taking the label's x) when the value the checkboxes currently show differs from the language now running
    { uint64_t lw = find_w(sp, "TouchCustom_lang_Text", 0); int pd = atomic_load(&g_pend[0]), shown = pd >= 0 ? pd : atomic_load(&g_val[0]), diff = shown != lang_running();
      for (int k = 0; k < LANG_N && lw; k++) { uint64_t hw = find_w(sp, k_lang_hint[k], 0); if (!hw) continue;   // 提示用「选中的那种语言」写：选了哪种语言就显示哪种语言的那句 | Write the hint in "the selected language": whichever language is selected, show that language's sentence
          int x = diff && shown == k ? ((int32_t *)(lw + 0x70))[0] : 99999; int32_t *r = (int32_t *)(hw + 0x70);
          if (r[0] != x) { r[0] = x; ((void (*)(uint64_t))*(uint64_t *)(*(uint64_t *)hw + 0x10))(hw); } } }
    // 「应用 / 放弃」亮不亮（自定义页改了勾选，「应用」仍是灰的）：原版各选项子页的每帧更新 main+0xae5f28 把自己 +0x1a0「有未应用的改动」
    // 交给 main+0xaed9e4(设置页, 亮否)，按钮 +0x57a 是灰的标志；原版的勾选框一改就由面板置 +0x1a0，我们的勾选框原版面板不认识，这一位一直是 0。
    // 按待定值与生效值比（改回原样 = 没改动 = 灭）写这一位，走原版自己的亮灭与「有改动离开要确认」。只在面板虚表里确有 0xae5f28 时写（确认 +0x1a0 是这个意思）
    // Whether 「应用 / 放弃」(Apply / Discard) light up (a checkbox on the custom page was changed, yet 「应用」(Apply) is still gray): the per-frame update main+0xae5f28 of each original-game option subpage passes its own +0x1a0 'has unapplied changes'
    // to main+0xaed9e4(settings page, lit or not), and button +0x57a is the gray flag; an original-game checkbox has +0x1a0 set by the panel as soon as it changes, but the original panel does not know our checkboxes, so this bit stays 0.
    // Write this bit by comparing pending values with effective values (changed back to the original = no change = off), using the original game's own lit / unlit behavior and its 'confirm when leaving with changes'. Written only when the panel vtable really contains 0xae5f28 (confirming that +0x1a0 has this meaning)
    static uint64_t vt_ok_for; static int vt_ok; if (vt_ok_for != *(uint64_t *)sp) { vt_ok_for = *(uint64_t *)sp; vt_ok = 0;
        for (int k = 0; k < 96 && !vt_ok; k++) vt_ok = *(uint64_t *)(vt_ok_for + 8 * k) == (uint64_t)main_base() + DA(0xae5f28);
        if (!vt_ok) LOG("【红】自定义设置：借来的视频页虚表里没有 main+0xae5f28，不写「有改动」位（原版版本变了？）"); }
    if (vt_ok) { int dirty = 0; for (int i = 0; i < NK; i++) { int pd = atomic_load(&g_pend[i]); dirty |= pd >= 0 && pd != atomic_load(&g_val[i]); }
#if CUSTOM_FSR_PROBE
        { int sharp = atomic_load(&g_fsr_sharp_pending); dirty |= sharp >= 0 && sharp != atomic_load(&g_fsr_sharp); }
        { int sharp = atomic_load(&g_fsr_sharp5_pending); dirty |= sharp >= 0 && sharp != atomic_load(&g_fsr_sharp5); }
#endif
        if (*(uint8_t *)(sp + 0x1a0) != dirty) { *(uint8_t *)(sp + 0x1a0) = (uint8_t)dirty; LOG("自定义设置：有未应用的改动 → %d（「应用 / 放弃」%s）", dirty, dirty ? "点亮" : "变灰"); } }
}
