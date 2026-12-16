# FSR 1 testprobe experiment

This is not a production upscaler. `DM_TESTPROBE_LAUNCH=ON` compiles the
EASU/RCAS path only for Android Debug. The existing Gradle
`-PdmScaleProbe=1 -PdmAppId=com.lovish.d2rmobile.testprobe` configuration
passes that native option; it requires source-built JNI. Release and normal
builds do not compile the path.

**Fail-closed revision:** neither float nor RGBA8 producers are currently
admitted, so the original upscaler remains in use and this revision cannot
encode FSR. The existing geometry test does not establish that the fragment
shader writes its declared output on every path. A complete source
initialization/write proof is required before either path can be enabled.
The metadata-only shadow tracker remains active.

## Next investigation and reproducibility

The installed shadow diagnostic rejected the observed float producer on
`view-format`. The newer float/RGBA8 candidate in this branch was not installed
or run on a GPU; it deliberately calls `note_fxaa(false)` and cannot encode
FSR. The shadow's observed association is metadata evidence, not proof of
sampled pixels, correct color or a scene-only boundary.

1. Trace the FXAA input images from their actual allocation, uploads, clears,
   attachment load/store operations and prior GPU writes through the matching
   draw, including subresources, aliases, invalidation and synchronization.
   Establish which texels the FXAA shader can sample and whether all of them
   are initialized for each supported viewport and dynamic-resolution state.
   Format, a full viewport, an output store, or a `LOAD` alone is not proof.
2. If a durable invariant cannot be proved, retain fallback and investigate a
   safe alternative that does not read undefined pixels. Do not remove the
   source-definedness gate or assume values, RGB range, transfer, alpha, UI
   separation or consumer coordinates from metadata alone.
3. Before any device trial, add positive and negative host cases for the
   chosen invariant and its invalidation paths. Then separately validate
   Vulkan synchronization, image lifetime, output/color/UI behavior and
   performance on representative gameplay, resolution and loading scenes.
   An encoded-command log or a host test is not GPU or visual validation.

For offline tests, use Python 3, a sanitizer-capable C++ compiler, Android NDK
headers and the NDK or Vulkan SDK `glslc`, `spirv-val` and `spirv-dis`.
Pass tool paths for the current host; do not copy private SDK paths into docs.
The disconnected earlier synthetic FSR and sharpening sources and sanitized
results are preserved in [research_synthetic](../fsr1/research_synthetic/README.md);
they are not game integration or game performance evidence.
From the repository root:

```sh
python3 -B dm/gfx/vulkan/engine/tests/test_fsr_output_wiring.py
python3 -B dm/gfx/vulkan/engine/tests/test_fsr_preflight_guard.py
python3 -B dm/gfx/vulkan/engine/tests/test_fsr_output_proof.py --glslc <glslc> --spirv-val <spirv-val>
python3 -B dm/gfx/vulkan/engine/tests/test_fsr_probe_mock.py --ndk <android-ndk> --glslc <glslc>
python3 -B dm/gfx/vulkan/fsr1/prototype_float/tests/test_float_prototype.py --glslc <glslc> --spirv-val <spirv-val>
FSR_TEST_SANITIZE=1 CXX=clang++ python3 -B dm/gfx/vulkan/engine/tests/test_fsr_diagnostics.py
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer dm/gfx/vulkan/engine/tests/fsr_float_candidate_test.cpp -o <scratch-executable>
<scratch-executable>
```

These are synthetic/host checks, not a game, GPU or device test. A future
testprobe build additionally needs the player's own game inputs and a matching
testprobe overlay; keep keys, game-derived files, signing material, private
captures and raw logs outside the repository. See [the change trace](../../../../CHANGE_TRACE.md)
for the recorded 0.3.0 and shadow-test evidence.

For the matched FXAA fragment shader only, Debug testprobe shader loading
caches a conservative SPIR-V definite-output result (including the prepared
shader path). It requires all four location-0 components on every reachable
return, rejecting loops, calls, discard/termination, unrecognized pointer
forms and unsupported instructions. It proves assignment, **not** the values
assigned, initialization of FXAA inputs, or overall full-image coverage.
Actual FXAA acceptance by this analyzer is unknown. The source-definedness
gate remains closed even if the analyzer succeeds.

The renderer's attachment path obtains targets without a mandatory upload,
transitions a newly allocated image from UNDEFINED, and marks it GPU-written
at attachment preparation. LOAD preserves previous defined contents; it
does not initialize new or previously undefined texels. The uploaded and
GPU-written flags do not establish whole-image initialization, and optional
load elision can discard earlier contents. In particular no present invariant
establishes that all FXAA sampled input texels were initialized. Enabling FSR
requires a separately validated initialization/value provenance proof, or a
safe implementation that doesn't expose undefined input to extra filtering;
an output-store proof alone is not enough.

The testprobe uses a distinct `fsr-testprobe` overlay source identity and
requires a separately generated matching overlay. A standard or older
overlay is rejected; changing its manifest alone is not a valid conversion.
The experimental overlay generator uses `DM_OVERLAY_FSR_TESTPROBE=1` and
`DM_OVERLAY_NO_ICLOUD=1`. This change does not generate or deploy an overlay.

At runtime it additionally checks the exact testprobe process name. The
applied controls use the C API in `xbg_fsr_control.h`; other builds must use
weak references and check the symbols. The renderer starts off, but the
current Debug testprobe settings host applies FSR on at 50% RCAS when no FSR
choice was saved. An explicitly saved original/off choice (`fsr_upscale=0`,
including an older saved "Default") remains off. The current testprobe's
Reset to Defaults instead stages on at 50%; it takes effect when applied.
Ordinary and Release builds do not compile this experimental path.

The historical marker-only path places `1` in `gfx-fsr1-probe` in the parent
of the configured shader directory before startup. On the first renderer
draw, it seeds a request only if the host has not already applied one. The
host's loaded or subsequently applied setting takes precedence, including a
saved off choice. The marker is not required for the current host default.
An already recording draw or submitted frame may still use the previous
setting.

The new `dm_fsr_testprobe_set5`/`get5` API uses five indices 0–4 for
RCAS 0 (bypassed), 0.25, 0.5, 0.75, and 1.0. Zero still runs EASU.
The original `set`/`get` API remains unchanged for existing callers: levels
0–3 select 0, 0.2, 0.5, and 1.0. Legacy persisted settings must be decoded
using that API until explicitly changed, so the former 0.2 is not rounded.
Getters return level -1 for a current value not representable in that API:
0.2 in `get5`, or 0.25/0.75 in legacy `get`. This is not an error return;
requested and status still describe the same atomic snapshot.
For a marker-only trial, optional `gfx-fsr1-strength` in the same directory
contains exactly one digit `0`–`3`, optionally followed by a newline.
Missing or invalid contents use level 1 (0.2). This file alone does not
enable FSR; changes require a restart. A host-applied setting takes precedence
over both markers. These markers are not in-game controls. Invalid API inputs
fail closed to the original upscaler. The atomic status is OFF, WAITING,
ENCODED, or FALLBACK. WAITING follows a settings change until a successful
present resolves it; OFF does not imply old GPU work retired. ENCODED means
the substitution and guest draw were recorded in the latest successful
present interval for the current request, not that GPU work completed or
that pixels are correct. FALLBACK means no such draw was encoded in that
interval. If presentation stops, the last status can be stale. The engine
logs a first `NVN FSR1 probe ENCODED` or a specific `fallback` when available;
absence of a log is not proof of success.

The candidate is the checked-in shader-map association for FXAA
`ebcfcd1fa0a77dbc` followed by `ps_upsample_p` `52aac1f2306b8fc5`.
The code requires a bound image recorded as the current-frame FXAA output
for the same settings generation, image identity, storage range and
`last_write` value. Range-overlapping renderer writes, pool changes and
texture invalidation discard the candidate. The producer's storage must be
unambiguously registered as CPU-inaccessible, and must not overlap the first
target. Unknown pool flags and unsupported cases fall back. These safeguards
do not establish the gameplay image or visual contract. It leaves
the guest upsample/composition draw, MRT state, masks, and original image
untouched. The candidate must be a single-sample, one-level/layer 2D image:
either RGBA8 UNORM or, experimentally, packed B10G11R11 unsigned float.
Its FXAA attachment may use an explicit identity view: base
mip/layer 0, count 1, same format and 2D target, or the equivalent unset
fields. The actual renderer image must also match the attachment shape and
format. The packed-float producer must use the observed NVN format 63
identity view and a full viewport/scissor. Geometry alone cannot prove
fully defined source pixels: output declarations are not definite writes.
Both formats therefore currently fail the separate source-definedness gate,
even when geometry covers the target. The sampled
float image must be unviewed at binding 10, element 0, slot 10, with unchanged
Vulkan backing; the output viewport and scissor must cover the whole target.
The consumer's sampled image and
first target must still be unviewed; the target must be 2D, at most 4,194,304
pixels, and 1x–2x in each dimension. Additional color and depth attachments
must be unviewed, match its shape and not overlap the input. All other cases
fall back. Identity does not prove the color, alpha, sampling, or scene/UI
contract. At most two successful substitutions are recorded per fenced
command slot. The descriptor fast caches are bypassed for the candidate.

Android normally sets `DM_GFX_READ_PREFLIGHT=0`. For this testprobe only,
an enabled, matching consumer with a recorded current-frame producer performs
a scoped pending-work preflight before acquiring draw resources. This can
synchronize and retire slots. Pending partial writebacks that the existing
renderer cannot safely merge cause fallback instead. A settings change or
overlapping write during preflight also causes fallback. This does not change
the global preflight policy. Synchronization cost and whether the game's
actual producer pool satisfies these guards have not been measured on device.
The earlier generic startup fallback does not identify which conditions failed.

### Metadata-only rejection diagnostics

The Debug testprobe reports `NVN FSR1 diag` only for requested FXAA producer
draws or the selected consumer draw. Each line carries its own present number,
one-based draw ordinal and settings generation; it does not reuse an earlier
producer's rejection as the consumer's current reason. Consumer preflight
lines include the preflight request and producer frame/generation snapshots,
pending-work counts, and the current producer frame/generation. If
`preflight_valid=0` (for example a request arrived after preflight), its
resource snapshot fields are zero and must not be interpreted as observations.
The original
fallback, synchronization and resource checks are unchanged.

* `stage=producer reason=attachment`: `bits` is a mask: `0x1` color target
  count differs from one, `0x2` target 0 missing, `0x4` unsupported attachment
  view, `0x8` incomplete RGBA mask. View flags are levels/layers/format/target;
  fields whose flags are unset are printed as zero. Other reasons identify
  missing image, identity-view/renderer-image mismatch (`view-image`),
  unsupported backing format (`view-format`), unproven pool or invalid
  candidate record. A float producer can also fail the `viewport` or
  `coverage-unproven` guard (also used for RGBA8); an identity view alone is
  not sufficient. Earlier failures may prevent that reason from being logged.
* `stage=consumer` identifies the preflight or consumer eligibility gate,
  including a request changed since preflight, no sampled binding, or a draw
  for which attempted substitution was not encoded.
* `stage=invalidation` records when a tracked producer is discarded by a
  write or lifecycle range event. Its `completed_draws` is a counter, not a
  claim that the event itself was a draw.
* `stage=input` identifies the first failing guard for a sampled binding,
  including its binding/element/slot, format, dimensions, view, output and
  viewport/scissor metadata. A `different-image` line can describe a
  non-producer binding even if another binding subsequently succeeds; it
  alone is not proof of a draw-level fallback.
* `stage=shadow` observes already-resolved upsample descriptors independently
  of the rendering candidate. The shadow is recorded only for an FXAA draw
  with an identity attachment view and matching renderer image, including a
  float image rejected by the FSR path. It owns no image and does not resolve
  pending work, add GPU barriers, read pixels, or replace a binding.
  `reason=match` means the same live renderer image, producer index, storage
  range, write sequence, Vulkan backing handle, present and setting generation
  were observed.
  It does not prove that the sampled view selects the same subresource or
  format, nor that the shader executed. The line includes both draw ordinals
  and sampled binding/view/shape/format metadata (`format` and
  `effective_format` are Vulkan values; `view_format` is NVN).
  `reason=other` reports
  mismatch bits: no producer `0x1`, expired image `0x2`, present `0x4`,
  settings generation `0x8`, different renderer image `0x10`, producer index
  `0x20`, storage range `0x40`, write sequence `0x80`, changed backing handle
  `0x100`. Handles, storage ranges and write sequences are not logged.
  Two different renderer images
  can alias the same storage; `other` does not prove disjoint storage.
  `reason=no-sampled-binding` means no eligible sampled descriptor was
  observed. Matching and nonmatching bindings have separate rate limits;
  later bindings of the same kind can still be suppressed. Direct CPU writes
  outside the existing invalidation tracking may not change these metadata;
  a match does not establish unchanged contents or GPU synchronization.
  The shadow logger
  is gated by the existing eligible-consumer test, so pipeline-disabled,
  capture and provenance cases are not observed.
* `producer-changed` bits are no producer `0x1`, frame `0x2`, generation
  `0x4`, image identity `0x8`, storage range `0x10`, write sequence `0x20`,
  changed Vulkan backing `0x40`.
  The values of addresses, storage ranges and write sequences are never logged.
* `pool_status` is NVN pool flags when nonnegative; negative values mean
  missing pool API (`-1`), invalid range (`-2`), size unsupported (`-3`), or
  unregistered/unknown flags (`-4`).

Each rejection reason is sampled independently at most once per 300
successful presents, even across setting changes and differing detail bits.
There is no lifetime quota; a persistent rejection can be sampled again after
the menu closes. There are at most `Count` diagnostic lines (currently fewer
than 64) in any 300-present interval while the counter increases, with an
initial burst possible. A renderer counter restart begins a new cooldown.
A stopped
present counter stops repeat samples; 300 presents is not a fixed wall-clock
interval. Each emitted line reflects the current observation, not accumulated
bits. Changes and short-lived failures within the cooldown may be missed, and
the first matching binding or menu draw can still consume a sample. Later
guard failures are not visible when an earlier guard returns first. Thus this
is sampled metadata, not a complete per-frame trace or a guarantee of
gameplay-specific observations.
No guest addresses, image pixels, asset contents or raw captures are logged.
The previously installed shadow diagnostic build does not contain this float
candidate; testing this revision requires a separately authorized build and run.

The packed-float path samples the RGB-only source with implicit alpha 1 and
uses RGBA16F intermediates for EASU and RCAS. It requires sampled and linear
format features for the source, sampled/linear/storage features and combined
image-usage/size support for the intermediates, and adequate compute and
descriptor limits. Unsupported capabilities or failed setup fall back.
This avoids an RGBA8 intermediate's clamping and quantization; it does not
make FSR suitable for arbitrary float input.

EASU/RCAS assume finite display-like RGB in [0,1] and the entire source as the
active viewport. The packed source's implicit alpha is 1. Neither the RGB
range/transfer nor semantic opacity has been established from metadata; these
are experimental assumptions, not facts about the game. Marker-seeded RCAS
strength defaults to 0.2. Dynamic resolution remains controlled by the game.
The two shader names,
formats, relationship and dimensions do **not** prove a version identity,
scene-only content, alpha/color contract or a pre-UI boundary. The guest
upscaler may sharpen or resample again or depend on original texture size or
texel coordinates; those operations have not been verified. UI, loading
screens, colors and retained scenes may look wrong. Success logs indicate
encoded commands, not GPU completion or correct visual results.

Intermediate images, descriptor pools and their pipeline owner survive until
the recording slot's fence retires. Compute barriers separate EASU, RCAS and
the guest fragment read; original image preparation and render-pass closure
remain in the renderer. Failed preparation leaves the original binding in
place. Shadow-only metadata correlated the same FXAA image to binding 10
across several dynamic extents; it does not establish actual sampling or
pixel behavior. This float candidate has not run on a GPU or device.
FSR GPU output and visual correctness remain unverified.
See `../fsr1/README.md` for the upstream license and standalone shader tests.
