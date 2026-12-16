# Debug settings input-order shadow probe

This is an opt-in observation in the **ordinary Debug build**. Normal crash
recovery and existing diagnostics remain unchanged. Existing app logs can
contain touch or game coordinates and must stay local; do not share them.

Only the process named `com.lovish.d2rmobile.testprobe` can activate the
probe. In its private `files/dm/android-debug.env`, set
`DM_SETTINGS_INPUT_PROBE=1`; absence, `0`, an invalid debug file, an unreadable
process name, a different process name, or a Release build leaves it off.
The existing debug-env parser applies to the whole file. Restart the isolated
app after configuring it. No device operation is performed by these tests.

Once on the desired screen, background and resume the app using its normal
lifecycle; this arms the observer without synthesizing input. The first queued
touch event or physical pad update after resuming starts a bounded window of
2048 observations. A first dequeued touch-down or pad update arms a
**synthetic** shadow attempt; the next processed touch batch or pad sample
records a boundary. This does not identify a settings page or a category
switch and does not change navigation, widgets, pending values, or input.
The next app pause emits at most one aggregate `dm-settings-probe` logcat line.
No report is guaranteed after process death or if the app never pauses.

In the Android Debug testprobe, the same opt-in also enables a separate,
bounded `dm-dropdown-observer` line when the existing Chronicle boss-board
sort dropdown changes. `present` and `popup` are booleans; `displayed` is
0, 1 or 2 for the three known sort labels, or -1 when unrecognized. A separate
`widget-message` line records a generic dropdown message while the board is
open; it is not proof that this particular dropdown sent it. Each kind is
limited to 96 lines, never text, coordinates, addresses or character data.
It only reads the established dropdown/text widget types on game revisions
34 and 35. This observer is not the aggregate input-order report described
below; existing application logs may still contain private information.

For a separately coordinated local diagnostic, open the Chronicle boss
board on the isolated testprobe, note the current sort, open and close its
dropdown, choose each item by touch, and compare the popup highlight with
the displayed choice after the board's controller sort command. Record whether
reselecting the displayed item produces an update. Restore the original sort.
Observe controller and keyboard operation where available. Do not apply game
settings or copy logs off-device. The observer only reports displayed text
classification and popup visibility; it does not identify the widget's
internal selected index or prove focus, clipping, or transaction correctness.

The line contains only aggregate event counts, a synthetic boundary count,
aggregate host-dispatch counts before/at that boundary, and loss/coverage
flags. It contains no coordinates, text, key values, widget identifiers, or
game content. The probe does not retain an event trace. Counters saturate;
`budget_drop` and `contention_drop` report unobserved instrumentation events,
and `queue_drop` is a lower bound if instrumentation itself lost events.
`snapshot_busy=1` means no count snapshot was available. `incomplete=1`
includes observed queue drops, instrumentation loss, or unmatched/open
dispatch. A zero value never implies complete coverage.

Events before the first touch enqueue/pad update are unobserved. Raw touch
batches and pad updates are counted without their values. Touch phases are
counted after dequeue, but finger identities and active-finger state are not
tracked. `dispatch_begin/end` cover only the host's `ui_send_mouse_arg`
guest call, not all guest input dispatch. A sample is not proof the game
consumed a pad event. Cancellation and focus/resize/scene queue flushes are
counted where observed. Reports explicitly mark these coverage gaps. The
nonblocking observer can affect timing and cannot prove input quiescence,
category-switch safety, or race freedom.

Host checks:

```sh
clang -std=gnu17 -Wall -Wextra -Werror -DDM_SETTINGS_INPUT_PROBE=1 -DDM_SETTINGS_PROBE_TEST=1 dm/android/tests/test_settings_input_probe.c dm/android/settings_input_probe.c -pthread -o /tmp/dm-settings-input-probe-test
/tmp/dm-settings-input-probe-test
clang -std=gnu17 -Wall -Wextra -Werror dm/android/tests/test_debug_env.c -o /tmp/dm-debug-env-test
/tmp/dm-debug-env-test
clang -std=gnu11 -O2 -ffunction-sections -fdata-sections -I . -DDM_SETTINGS_INPUT_PROBE=1 dm/android/tests/test_settings_input_probe_touch.c dm/android/settings_input_probe.c -Wl,-dead_strip -lm -o /tmp/dm-settings-input-probe-touch-test
/tmp/dm-settings-input-probe-touch-test
python3 dm/android/tests/test_settings_input_probe_wiring.py
```
