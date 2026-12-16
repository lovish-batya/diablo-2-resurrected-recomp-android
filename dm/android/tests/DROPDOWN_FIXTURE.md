# Custom dropdown diagnostic

This is a **diagnostic**, not the requested settings dropdown implementation.
It targets only the Debug `com.lovish.d2rmobile.testprobe` package. Do not
install or use it until the backup preflight and deployment are coordinated.
The release app and its data must not be touched.

## Build and activation

Build the source JNI library with the exact testprobe ID and all of
`-PdmScaleProbe=1 -PdmDropdownProbe=1 -PdmDropdownRiskAck=1`. The last flag
explicitly acknowledges that guest input can change native settings; it does
not confer device permission. Release builds exclude the fixture. The matching
overlay is generated with `DM_OVERLAY_NO_ICLOUD=1`,
`DM_OVERLAY_FSR_TESTPROBE=1`, and `DM_OVERLAY_DROPDOWN_DIAGNOSTIC=1`.
Activation additionally requires `DM_SETTINGS_INPUT_PROBE=1` in the protected
Debug environment and an exact runtime process-name check. A scale-probe
protected-intent launch does not load that environment: use the ordinary
testprobe launch. The layout can still be visible if activation fails: do not
interact unless the guard-armed log appears. Only known game revisions 34/35
are supported.

## Scope and limitations

The fixture has independent, unsaved applied/pending/displayed values and four
mock controls. Set B only changes the embedded displayed text; it does not set
or prove a native selection index. Same-value selections are not observable
by text comparison.

The diagnostic overlay places the fixture before the real Graphics rows.
Its offline bounds use a conservative nominal viewport, not a measured
on-device viewport: actual visibility, clipping and popup/sentinel overlap
must still be checked. On controller entry or UI generation change, focus
starts at the fixture to avoid scrolling immediately to the lower FPS row.
Controller opening of the dropdown is blocked while popup isolation is
unverified; the bounded selection procedure below uses touch.

On a verified fixture page the host guard blocks host Custom Accept, Cancel
and Default callbacks **until process exit**, including after popup dismissal.
The host also skips polling real Custom widgets while the popup is open.
Closing the page may still discard pending host values. This does **not**
intercept native guest handlers or prevent navigation and saves. The diagnostic
must be used from frontend Options, not during gameplay.

`TouchDdpSentinel` is a harmless native `ButtonWidget`, using the same class
and artwork as the diagnostic's action buttons, placed below the dropdown.
Its `ClosePanel` target is an intentionally nonexistent name. The exact
popup placement and hit testing are unverified: visual/operational overlap
must be confirmed before treating a negative result as evidence. This button
does not recreate every native transaction handler or all underlying panels.
The original transaction button class/geometry has not been verified from a
local original layout, so "same class" here means `ButtonWidget`, not a claim
of identical action-button geometry.

The host logs `host-transaction-guard=armed until process exit` when ready.
A sentinel activation logs `sentinel popup_observed=0` when last sampled closed,
or `sentinel popup_observed=1 STOP` when last sampled open. The latter latches
the fixture fault and stops mock commands/host Custom polling, but cannot stop
guest input already in flight or force the user to stop touching the device.
Popup state is sampled per UI pump, not at event origin: a delayed activation
can be misclassified. Logs are bounded; absence of a log is not proof of no
activation. Stop all input immediately on STOP or any unexpected navigation,
transaction, or action.

The status initially says "Test not ready". Once the host reaches the fixture,
`readiness=16+mask` reports: bit 0 = embedded dropdown text has the expected
class; bit 1 = status has the expected class; bit 2 = status is fully inside
the viewport; bit 3 = dropdown is fully inside the viewport. Readiness codes
1–4 instead mean wrong category, wrong dropdown class, invalid ancestry, or
modal/fault respectively. Require `readiness=31` with a visible status before
testing selection; the status is deliberately paintable even if bit 0 fails.
These logs are bounded and do not prove native selection or event isolation.

## Preconditions before any device write

Separately coordinate device access and verify the device/user, installed
testprobe package and signing certificate, running process, storage and
effective paths. Do not install over a package until its identity is verified.
With testprobe quiescent, make new uniquely named verified full backups of both
`files/save` and `files/save.work`, plus `files/sw_custom.txt` and any other
relevant settings/configuration found in preflight. Compare complete inventories
and per-file SHA-256; reject links and record missing sources as absent. Back
up and hash-verify the active external testprobe bundle under a new no-clobber
name before replacing it. Preserve all earlier backups. Check for shared
fallback, import/export paths and inherited `DM_SAVE`/`DM_ROMFS` overrides;
stop if the effective locations or backup coverage cannot be established.
Use matching locally prepared runtime/game inputs and a matching APK/overlay.
No backup contents or private game inputs leave the local machine/device.

## Bounded procedure after separate coordinated deployment

1. Launch the testprobe normally, remain in frontend Options, open Custom
   Graphics, and wait for startup and `host-transaction-guard=armed`. Verify
   the visible dropdown, sentinel and mock controls. Once all are in view,
   verify `readiness=31` and a visible status rather than "Test not ready".
   Stop if anything is missing or a real setting or navigation changes
   unexpectedly.
2. With the popup closed, tap the sentinel once. Confirm exactly the expected
   `sentinel popup_observed=0` log; if missing, the sentinel is not calibrated.
   Record a post-startup baseline of relevant settings and save inventories;
   distinguish any normal startup seeding or commits.
3. Open the dropdown and wait for `popup_observed=1`. Visually confirm that a
   selectable row covers the sentinel's previously visible position; if it
   does not, stop and report the geometry inconclusive. Tap **one** overlapping
   row whose value differs from the displayed value. A
   `sentinel popup_observed=1 STOP` is evidence that this button received an
   event while the popup was last observed open. Stop immediately; do not
   attempt to undo it in the UI.
4. If there is no sentinel event, compare the selected/displayed mock values,
   native/host settings and saves against the settled baseline. The result is
   still inconclusive about other targets, guest handlers, internal index,
   focus, controller, keyboard, same-value selections and a supported setter.
   Do not interpret absence of a log as proof of exclusive delivery.

If anything unexpected happens, stop input and coordinate safe process
termination; preserve minimal local evidence and all backups. Do not clear
data, delete backups or restore over newer progress. No real-device result is
claimed yet.

## Focused offline checks

On macOS, the fixture's standalone sanitized model and real host routing tests
can be run without game inputs:

```
clang -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined dm/host/tests/t_dropdown_fixture_model.c -o /tmp/t_dropdown_fixture_model && /tmp/t_dropdown_fixture_model
clang -std=gnu11 -O1 -g -fsanitize=address,undefined -ffunction-sections -fdata-sections -Wno-macro-redefined -D__ANDROID__ -DDM_TESTPROBE_LAUNCH=1 -DDM_SETTINGS_INPUT_PROBE=1 -DDM_DROPDOWN_DIAGNOSTIC=1 -I dm/host -I dm/android/compat/include -I dm/gfx/nvn/include dm/host/tests/t_dropdown_fixture_routing.c -Wl,-dead_strip -o /tmp/t_dropdown_fixture_routing && /tmp/t_dropdown_fixture_routing
python3 dm/shared/tests/test_touch_layout_dropdown_diagnostic.py
python3 dm/i18n/dm_i18n.py --check
```

These are synthetic host/widget tests; they do not simulate guest dispatch.
