#!/usr/bin/env python3
"""Static release-exclusion and aggregate-only wiring tripwires."""
from pathlib import Path

android = Path(__file__).resolve().parents[1]
cmake = (android / "CMakeLists.txt").read_text()
jni = (android / "jni_android.c").read_text()
probe = (android / "settings_input_probe.c").read_text()
header = (android / "settings_input_probe.h").read_text()
touch = (android / "touch_android.c").read_text()
cursor = (android.parent / "host/dm_cursor.c").read_text()

assert '$<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/settings_input_probe.c>' in cmake
assert cmake.count('$<$<CONFIG:Debug>:DM_SETTINGS_INPUT_PROBE=1>') == 2
assert '#if !defined(DM_SETTINGS_INPUT_PROBE) || defined(NDEBUG)' in probe
assert '#if defined(DM_SETTINGS_PROBE_TEST) && defined(__ANDROID__)' in probe
assert 'settings_probe_requested && settings_probe_test_process()' in jni
assert 'dm_android_debug_load(path,&values)' in jni
assert '"/proc/self/cmdline"' in jni
assert '"com.lovish.d2rmobile.testprobe"' in header
report = jni[jni.index('static void settings_probe_report('):jni.index('\n#endif', jni.index('static void settings_probe_report('))]
assert '%s' not in report and '%f' not in report and '%p' not in report
assert 'guest_dispatch_partial=1' in report and 'pretrigger_unobserved=1' in report
assert 'pad_delivery_unobserved=1' in report and 'snapshot_busy=' in report
assert 'dm_settings_probe_focus(ev, &report)' in jni
assert 'dm_settings_probe_event(DM_SP_PAD_UPDATE, 1)' in jni
assert 'dm_settings_probe_event(DM_SP_RAW_TOUCH, 1)' in jni
assert 'dm_settings_probe_event(events[e.phase], 1)' in touch
assert 'dm_settings_probe_event(DM_SP_DISPATCH_BEGIN, 1)' in cursor
assert 'dm_settings_probe_event(DM_SP_DISPATCH_END, 1)' in cursor
print("PASS Debug-only isolated activation and aggregate-only wiring")
