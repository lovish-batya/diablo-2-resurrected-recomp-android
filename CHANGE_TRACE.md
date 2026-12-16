# Change trace

## 2026-12-17 — FSR continuation

- The float/RGBA8 testprobe candidate and its synthetic tests are retained for
  follow-up, not release. It still fails closed on unproven whole-image FXAA
  input initialization. The installed shadow diagnostic was an older build;
  its `view-format` rejection is not a test of this candidate.
- Re-ran the output-proof, producer-guard, preflight, diagnostic, Vulkan mock
  and synthetic FP16 shader/CPU tests on a macOS host. These do not execute
  game shaders on a GPU or establish pixel correctness or a performance gain.
  The mock now locates NDK headers without assuming a macOS host directory;
  other host operating systems have not been tested.
- The next evidence requirement and portable host test commands are recorded
  in `dm/gfx/vulkan/engine/FSR_TESTPROBE.md`. Private game inputs, keys,
  signing material, captures and raw logs are not part of this source record.
- Preserved the disconnected synthetic FSR and sharpening trials, sources and
  sanitized reports in `dm/gfx/vulkan/fsr1/research_synthetic/`. The retained
  CPU and JavaScript checks passed, six shaders compiled and validated, and
  the FP32/FP16 Android trial programs cross-compiled. No device execution
  was performed for this preservation check; historical timing results remain
  synthetic and are not gameplay performance measurements.

## 2026-12-17 — device follow-up

- The release owner identifies the tested 0.3.0/code 300 candidate by SHA-256
  `24015558e0b3287397362da23e0fd88065bddfd91868e406da076a30aca9b1af`.
  Its v2 signature and 16 KiB alignment passed; standard overlay identity
  matched native and both base manifests. Probe builds were disabled, and
  focused recovery, packaging, localization and settings host tests passed.
- After explicit reprepare on one device, the native overlay verification
  succeeded. The user reports the upgraded game started, Custom touch/gamepad
  categories and choice pages worked, Smoothness/Quality resolution visibility
  and Apply passed, and the setup appearance was acceptable. This is not a
  general recovery or cross-device validation.
- The user reports some long labels are truncated and wants longer buttons and
  visible selected-category and selected-choice highlights instead of
  “currently selected” text. Whether dynamic resolution visibly changes is
  uncertain and needs reproducible measurement; no failure or benefit is claimed.
  FSR 1 is the top future priority, subject to the safety blocker below.
- The FSR APK verifier was updated to require the three preserved settings
  keys without inferring control visibility from them. It passes against the
  tested signed APK; separate layout checks cover hidden release controls.
  Synthetic negative cases reject missing keys and an unexpected probe marker.

## 2026-12-16 — 0.3.0 preparation

- Set Android version name 0.3.0 and version code 300. No 0.3.0 publication
  is claimed here; the later device follow-up is limited to the checks above.
- An earlier offline signed 0.3.0 APK passed signature, nondebuggable, 16 KiB
  alignment and proprietary-content checks, with the 0.2.0 signing certificate
  and all probe flags off. It was rejected and superseded because it lacked the
  requested settings redesign; it is not the final release. Its generated
  standard and item-notes base overlay manifests matched its native
  fingerprint, but are not a deployable game bundle; all 99 setup tool
  payloads matched 0.2.0. It was not deployed or published.
- The release owner reports a fresh redesigned normal-release APK built
  offline, package `com.lovish.d2rmobile` version 0.3.0/code 300, SHA-256
  `cba178b746d021ad8b4957ccbaf9b50387bf4fa1ec38932092d4b1b1977bc7b9`.
  Clean Gradle `assembleRelease`, build-script content screening, v2 signature
  verification against the 0.2.0 certificate and 16 KiB zip alignment passed.
  The earlier rejected APK remains preserved. At the time of those offline
  checks, neither APK had been deployed or published.
- For the fresh APK, the release owner verified NDEBUG with testprobe,
  dropdown and provenance options off; no probe dynamic symbols/native
  markers or compiled EASU/RCAS shader bytes; and all three hidden FSR keys
  retained. All 99 setup runtime files matched the validated tools. The 50
  embedded overlay source inputs and native, standard and item-notes base
  manifest fingerprints matched
  `1e48511d75a10ad7d2d2631c7d4115c5a63c2ddf12377ef275976e5b4e352036`;
  base overlays are not a deployable game bundle.
- At that time the stock FSR APK verifier failed its stale assertion that
  `fsr_upscale` is absent; the release owner reports the corrected expectation
  passed when applied in memory.
- The fresh candidate was later installed over 0.2.0 with data preserved, but
  native startup rejected the existing generation with a source fingerprint
  mismatch or malformed-header error. The published 0.2.0 identity differs
  from the candidate identity above; the installed generation's actual
  private header was not inspected. The candidate is blocked. Subsequent
  localization changes supersede the listed source identities for current
  source. At that point, explicit reprepare was under source-only testing and
  had not been validated on device; the subsequent one-device follow-up is
  recorded above. No commit, tag, push or publication is claimed.
- In the source-only recovery work, prebuilt JNI packaging remains supported
  when the library exports the identity used by native validation and it
  matches the current overlay sources. Older prebuilts lacking the symbol
  require a rebuild; this is a compatibility check, not authentication.
  Generation retention keeps the current and one app-recorded previous
  generation, removing an older recorded previous only after a later
  successful commit; unknown/interrupted generations are not pruned.
- Source-only reprepare checks available space before tool preparation and at
  job start using an estimate of twice the selected known package bytes plus
  9 GiB and 64 MiB. Unknown sizes fail closed, overflow saturates, and changed
  sizes abort staging. The localized recovery panel displays the estimate and
  available space; 25 GiB is not assumed sufficient. Generation warnings are
  sanitized, pruning is skipped after previous-pointer sync failure, and
  imported archive/external-pack identity is checked read-only.
- The release owner reports source-only host checks passed for generation store
  (110), preparation job (62, including overflow), preparation steps (40),
  runtime import, overlay contract (19), localization (575), generated/prebuilt
  identity, Android resource linking and offline Java compilation. These were
  source-only checks, preceding the later device follow-up.
- Inspection of that superseded APK found no FSR probe symbols, shaders, known
  debug markers or debug activities, while preserving the three saved FSR keys.
  The existing `verify_fsr_probe_apk.py --enabled no --controls no` check fails its
  outdated expectation that `fsr_upscale` is absent; the earlier checks and a
  direct retained-key check passed. The APK's source archive retains eight
  dormant public FSR source files, not compiled or enabled; it excludes the
  unfinished float/proof prototype. The verifier was subsequently updated as
  described in the device follow-up.
- Retain the original upscaler. Experimental FSR is unavailable in the normal
  release; the unfinished float/proof prototype is excluded from its build.
- Production Android Custom settings integrate Graphics, Gameplay, Interface
  and General categories, plus choice pages, without FSR controls. This
  supersedes the earlier candidate's flat grouped layout and the preliminary
  conclusion that category/choice pages were absent from the normal release.
  Smoothness hides and disables 3D resolution while retaining its value; Quality
  reveals it. Over-the-shoulder and first-person cameras remain unavailable.
  Sharpening/upscaler code and persisted values remain retained.
- Android setup was restyled with grouped input and package sections, a panel
  constrained to its available width, focus and accessibility cues, and 48 dp
  minimum package-checkbox targets. Existing strings and preparation logic
  remain. Settings and setup source handoffs were frozen before the later
  limited device follow-up above.
- Settings owner reports Android NDEBUG ASan/UBSan host routing, modal and
  FSR-value persistence tests passed, along with layout, overlay contract and
  localization checks. Setup owner reports SDK 36 Java compilation against
  existing debug artifacts, preparation-job, extraction and assembly tests
  passed. These host checks do not establish device input, visuals or setup
  flow; the Java check was not a clean full build.
- The release owner independently passed the updated source's layout,
  localization, overlay, NDEBUG sanitizer routing/modal/persistence, Android
  touch quiescence, extraction, assembly, runtime import and preparation-job
  host checks. Those checks did not use a device.
- Earlier isolated-source checks passed for grouped/probe focus, layout
  contracts, labels and localization generation. Android and non-Android
  NDEBUG host tests also passed under ASan/UBSan for retaining FSR values
  across an unrelated settings save. Those checks do not establish device
  behavior or validate the updated release candidate.
- FSR 1/RCAS is research, not a functional release feature. The installed
  shadow diagnostic rejected the observed float producer on `view-format`;
  it did not contain the newer float candidate. The unshipped float/RGBA8
  candidate fails closed because whole-image initialization of sampled FXAA
  input is unproven. Output-write and viewport coverage checks alone do not
  prove input definedness. The original upscaler remains the fallback; no
  visual or performance improvement is claimed.
- Granny and TACT predecode now reserve staging payload before allocation,
  including in-flight work, and retain charges through ownership and cleanup.
  Granny releases temporary-pass capacity as part of READY publication after
  the temporary allocations are freed;
  TACT permits one oversized block when no other reservation exists. These
  separate budgets are not process or GPU memory caps. Synthetic host tests,
  including sanitizer runs, and Android source compilation are documented in
  `dm/host/tests/README-granny-budget.md`; game equivalence and device memory
  or performance benefit remain unmeasured.
- Profiling work added opt-in host-pump CPU timing and Debug-only Vulkan
  attribution for compute creation and whole-image uploads. These measurements
  have different scopes and instrumentation overhead; they are not GPU timing
  or evidence of an improvement. A 128 MiB vertex/index cache threshold is
  a testprobe-only trial; the normal release threshold remains 64 MiB, and no
  device comparison has established a benefit.
- Graphics warm-list recovery was hardened to bound optional retained records
  and preserve evidence on malformed input; resource errors disable persistence
  rather than authorize repair. The warm-list notes report passing host fault
  and sanitizer tests and an Android engine compile, not device filesystem,
  power-loss, memory or frame-time validation. See
  `dm/gfx/vulkan/engine/WARM_LIST_RECOVERY.md`.
- The release owner independently passed isolated-source warm-list sanitizer,
  pickup profiler and synthetic Granny staging-budget sanitizer regressions,
  plus import, shell APK, tool assembly, overlay contract and touch asset
  suites. These do not measure device memory or gameplay performance.
- With user consent, five identified older test backup/diagnostic archives
  were removed, freeing about 25 GiB. Original inputs and the current release
  candidate were preserved.
- With user approval, four identified old test-app backup ZIPs were removed
  from the device; free space rose from 3.4 GiB to 25 GiB. The current bundle
  and installed apps were untouched.

## 2026-12-11

- Verified that the repository is on `main` and matches `origin/main` at
  `a885d8a5e8055301b7fdb7b026dfa492d2e94a2c`.
- Created this file to track changes made during this session.
- Confirmed GitHub has only the `main` branch, with no releases or remote tags;
  deleted the inherited local `v2.3.8` tag.
- Reset the Android version to 0.1.0 (version code 100) and documented the
  compatibility implications for existing installations.
- Started the Android-only cleanup: captured the Android native source list
  independently of the macOS Makefile and redirected release installation to
  this fork. The wider platform cleanup and import-pack migration remain pending.
- Verified the new native list matches all 55 entries in the previous list;
  Android debug assembly and lint passed with existing generated headers.
  Android Python tests passed with Python 3.13 and the configured JDK, as did
  the targeted installer tests. The baseline localization literal scan reported
  28 existing findings, and tool-suite discovery hit an existing test that exits
  during import.
- Extracted game inputs were not found in the known local workspaces; import-pack
  regeneration and device acceptance have not been performed.
- Moved the shared touch implementation and headers from the iOS source tree to
  `dm/shared/touch`, updating Android, host and remaining platform references.
  Added an Android-owned copy of the existing launcher icon so Gradle no longer
  needs the iOS asset catalog; the copy is byte-for-byte identical.
- Re-ran Android debug assembly and lint, 15 Android Python tests, 16 installer
  tests, shared touch tests, and host touch/HID tests successfully. The host touch
  test requires its own test directory as the working directory.
- The standalone Android touch snapshot harness does not link on the host due to
  missing haptic/weak-symbol stubs already absent before this migration. It has
  not been counted as a passing test.
- Generator migration, Android-native prebuilt-tool bundle production and
  non-Android product removal remain pending. Real import and device validation
  were blocked by missing extracted inputs and insufficient free space for the
  documented extraction; no device data was modified.
- After space was freed, approximately 34 GiB was available. The previously
  identified original game packages and a complete extracted update were not
  found in the known workspace. The remaining private bundle lacks the original
  executable modules and resource manifest, so it cannot substitute for them.
  The existing legacy-shell compatibility suite passed all 11 tests; no device
  data was modified.
- Located the original base and update packages on the user-provided volume and
  extracted the supported 1.0.35.0 update into a private session workspace.
  Extraction initially failed on malformed key-source entries; a temporary key
  copy omitted those entries, while the original keys and packages were left
  unchanged. Temporary unpacked archive copies were removed after verification.
- Moved the shared localization generator to `dm/i18n`, updating consumers,
  source fingerprinting, the generated header, tests and documentation.
  Android lint, 15 Android Python tests, localization/layout checks and 16
  overlay-contract tests passed. The literal scan still reports the 28 baseline
  findings.
- Generated real baseline and post-migration Android import packs and debug
  APKs in the private workspace. The updated APK and pack have matching product
  and overlay fingerprints; both generated overlays validate, and their payloads
  and derived tables match the baseline. The native validator accepts the
  updated overlays and rejects the previous fingerprint. The APK content checks
  passed. Device installation and gameplay remain untested.
- Added an experimental Android-only prebuilt-tools bundle producer and reader.
  Existing iOS shell ZIPs remain accepted. The new format checks product,
  source fingerprints, a strict inventory and per-file hashes, and runs the
  local translator's source check before use. Local archive hashes are not
  publisher authentication; release asset digest checks remain separate.
- Produced a private tools bundle from existing macOS and Windows binaries,
  verified its allowlist and absence of an iOS payload, and passed 37 Android
  installer/shell tests. macOS translator execution was checked; Windows
  execution was not. Added known Ryujinx, Khronos and deko3d notices, but the
  full transitive license/notice closure must be audited before distribution.
- The macOS bundle generated a real 6,931-shader import pack. Compared with the
  previous pack, the overlays and derived tables match except for ten PNGs with
  different encoded bytes but identical decoded RGBA pixels; their manifests
  correctly record the different file hashes. All shader bundles match
  byte-for-byte. No release was published.
- Moved the overlay integrity contract into `dm/shared`, preserving strict
  manifest and fingerprint checks. The new source fingerprint differs, so
  existing import packs must be regenerated for the matching APK. Overlay
  contract and Android asset staging tests passed. A native APK build succeeded;
  its embedded fingerprint matches both newly generated overlays, which the
  native validator accepts while rejecting the preceding fingerprint. The
  wider generator migration and non-Android platform removal remain incomplete.
- Moved the vault and experience table generators into `dm/tools` and updated
  their Android, iOS and host build callers. On real inputs the experience
  table matched byte-for-byte, and the vault table differed only in its
  generator-path comment. An isolated current-source snapshot produced the
  same tables and included the newly shared inputs.
- Moved the shared shell data/stub generator to `dm/tools`. Real derived data
  and generated stub code match the previous implementation apart from the
  generator-path comments; Android and legacy shell callers were updated.
- Added targeted Git LF attributes for the six byte-fingerprinted translator
  and texture-library inputs. Verified their checkout bytes remain LF with
  `core.autocrlf=true`; Windows binary execution remains untested.
- Hardened legacy shell translator extraction against duplicate and unsafe
  paths while retaining valid legacy archives. The Android installer/shell
  regression suite now passes 39 tests.
- Copied the existing project-owned socket artwork into Android's assets and
  switched staging to that copy. The overlay fingerprint now includes its exact
  binary bytes, preventing a changed socket from silently accepting a stale
  pack. Moved the overlay contract tests beside the shared contract; 18 tests
  and the 15 Android Python tests passed. Android assembly and lint passed.
  A regenerated 6,931-shader pack matches the APK's new fingerprint and
  contains the socket; native validation accepts both overlays and rejects the
  preceding fingerprint. Shader bundles and derived data match the previous
  validated import.
- Extracted common installer/packer helpers to `dm/tools/d2rm_common.py`;
  the legacy packer retains compatible exports and Android no longer imports
  the iOS packer. Targeted Android, translator, patched-output, legacy pack,
  and host dependency-closure tests passed.
- Moved the native-art generator and implementation into `dm/tools/native_art`
  and updated its callers and source fingerprint. Generator-cache invalidation
  now includes the relocated files; generator and shared overlay contract
  tests (32) and Android installer/shell tests (39) passed. This changes the
  overlay fingerprint again: matching APKs and packs still need rebuilding and
  real-input verification. Generator metadata and other dependencies remain
  under iOS pending further extraction.
- The translator's Ryujinx Common project also declares
  `Microsoft.IO.RecyclableMemoryStream`, `MsgPack.Cli`, `Humanizer`, and
  `Gommon`; their resolved dependencies and any linked .NET runtime notices
  still need a distribution audit. The current notices are not a claim that
  the bundled binaries' complete license closure has been verified.
- Built and content-checked an isolated debug APK and regenerated a real import
  pack from a fresh source snapshot after the native-art move. Android lint
  passed; the APK embeds the same source fingerprint as both overlays. The
  native and Python validators accept both overlays, and the native validator
  rejects the preceding fingerprint. All 6,931 shader bundles and the derived
  table match the previous pack byte-for-byte. The 15 Android tests, 13 host
  dependency/translator/patch tests, and standalone touch-layout checks passed.
  Windows/Linux execution, device acceptance, the license audit, remaining
  generator extraction and non-Android product removal are still outstanding.
- Moved the native-art provenance metadata, RomFS image reader and entry reader
  into shared/tool locations. The real skill index and experience table match
  the preceding output; native-art capture checks pass on the supplied inputs.
  Generator-cache keys now include the relocated source and metadata. Moved
  the project-owned close-button artwork and included its exact bytes in the
  overlay fingerprint; matching APKs and packs must again be regenerated.
- Explicitly Git-ignored the two optional private annotation tables. APK source
  snapshots reject tracked copies; source-mode imports retain user-supplied
  tables only in the local working snapshot. Synthetic regression tests cover
  both behaviors. No private tables were present or copied during validation.
- Rebuilt and content-checked an isolated APK and regenerated a real pack after
  the metadata, reader and artwork moves. Android lint passed; both overlay
  variants match the APK and pass native/Python validation, while the native
  validator rejects the previous fingerprint. The 6,931 shader bundles and
  derived table match the prior pack. The localization table check passed;
  the literal scan still fails on 26 existing findings.
- Moved the generated-asset path helper and touch-layout generator into
  `dm/tools`, updating their callers, localization and cache fingerprints.
  Targeted generator, installer, overlay and touch-layout tests pass. These
  path changes alter the overlay fingerprint; the most recently validated APK
  and pack precede this step and must be regenerated after further extraction.
- Generated real base and item-notes overlays from a fresh isolated snapshot
  after the layout move. Both pass Python and native validation, and the native
  validator rejects the previous fingerprint. The APK and complete pack have
  not yet been rebuilt for this latest source fingerprint.
- Relocated the layout patcher and its metadata, plus the touch-string,
  mercenary, pouch, stash and drop-light modules, to shared locations. Updated
  their callers, documentation, localization scan and generator cache inputs.
  The 59 targeted generator, reader, contract and installer tests and the
  standalone touch-layout and vault checks pass. The localization table check
  passes; the literal scan still reports 26 pre-existing findings. A fresh
  isolated snapshot generated both real overlay variants; Python and native
  validation passed, the actual previous fingerprint was rejected, and both
  payloads matched the preceding variants byte-for-byte. The APK and complete
  pack still require regeneration for the new fingerprint.
- Relocated the stash, trove, mercenary, vault-cover and pouch art generators
  to `dm/tools`, including their dynamic dependencies and cache inputs.
  Isolated layout regressions, 59 targeted tests, and both real overlay
  variants passed; payloads are byte-identical to the previous variants and
  the native validator rejected the actual previous fingerprint. The
  localization scan still has the same 26 existing findings.
- Moved the front-panel and HUD generators and HUD design module to
  `dm/tools`, updating their callers, documentation, cache and fingerprint.
  The 60 targeted tests and standalone layout checks passed. Fresh real-input
  generation produced byte-identical base and item-notes payloads, and native
  validation rejected the preceding fingerprint. Overlay-only HUD generation
  also matched the full generation for all 97 non-silhouette assets.
- Rechecked both real overlays against the current source fingerprint after
  the generator documentation update; both validate and match the previous
  payloads. Compiling the relocated stash generator's native deswizzle
  fallback from source also passed. The current APK and full import pack have
  not been regenerated; older artifacts must not be used as matching builds.
- Moved the annotation, map-art, asset and overlay generators into `dm/tools`.
  Optional private tables are still accepted at the legacy path or the new
  `dm/tools/annot/` path; duplicate locations are rejected, both locations are
  ignored by Git, APK snapshots reject tracked tables, and source imports copy
  them only into the local working snapshot. Cache keys include their content.
  Android now keeps generated art in its external workspace rather than the iOS
  tree. With the iOS tree unavailable in an isolated source snapshot, real
  base and item-notes overlays passed Python and native validation, rejected
  the preceding fingerprint and matched the previous payloads byte-for-byte.
  Targeted generator, installer, contract and acceptance-harness tests pass;
  final matching APK/pack, Windows and device verification remain outstanding.
- Built and content-checked a clean Android APK from a source snapshot without
  the iOS tree; Android lint passed. Generated a real import pack from another
  no-iOS snapshot: both overlays pass Python/native validation, the old
  fingerprint is rejected, and the APK embeds the matching fingerprint. All
  6,931 shader bundles and the derived table match the prior pack. The full
  Android Python suite (16 tests), 23 bundle/patch tests and 76 targeted
  generator, installer and acceptance-harness tests passed. Windows/Linux,
  device acceptance and the tools-bundle license closure remain unverified.
- Relocated the shared generator-contract, touch-layout and vault tests out of
  the iOS test tree. The 78 targeted tests and all three standalone layout
  checks passed from their new locations; the legacy test runner uses them.
- Restored the current translator dependency graph into an isolated audit
  workspace. Its resolved packages include Gommon 2.8.1.2, Humanizer 3.0.10
  and locale packages, Microsoft.IO.RecyclableMemoryStream 3.0.1, MsgPack.Cli
  1.0.1 and System.CodeDom 4.4.0. Gommon includes an MIT license, MsgPack.Cli
  declares Apache-2.0, and System.CodeDom includes a third-party notice file.
  This does not establish which dependencies or runtime notices are in the
  existing prebuilt binaries; distribution remains blocked pending provenance
  and the complete notice audit.
- An isolated macOS NativeAOT restore selected Microsoft.DotNet.ILCompiler
  10.0.5 and reported the high-severity advisory GHSA-p3jp-9v83-76w9.
  Restoring and publishing with RuntimeFrameworkVersion 10.0.14 succeeded
  without that advisory. This was an isolated experiment, not a repository
  build-policy change, and does not establish the version or vulnerability
  status of existing prebuilt binaries.
- The restored Humanizer and Microsoft.IO.RecyclableMemoryStream packages
  declare MIT licenses; the NativeAOT runtime package also declares MIT and
  includes third-party notices. These findings do not establish which files
  are incorporated into either existing translator binary, nor complete its
  required attribution and notice inventory. The experimental tools bundle
  must not be distributed until its provenance and full notice closure are
  verified; the Windows binary has not been executed on Windows.
- Updated the bilingual NativeAOT bundle-build guidance to require NuGet
  audit availability and treat high/critical advisories as errors. In an
  isolated macOS build, restore with ILCompiler 10.0.5 failed as expected
  on NU1903; restore and publish using 10.0.14 and the documented warning
  policy succeeded. Windows behavior and existing binary provenance remain
  unverified; this is not a complete license or security audit.
- Checked the supplied tools and common local virtualization locations for a
  Windows execution environment; none was found. The Windows build and
  execution gate therefore remains blocked. No platform product trees were
  removed and no release or tools bundle was published.
- Fixed the standalone Android touch test's missing haptic and scene host
  boundaries. On macOS the real touch bridge and shared state machine passed
  16 cases and 6,777 assertions; the NDK also compiled and linked the test
  for Android arm64. The Android binary was not run on a device, and these
  host-stubbed tests do not validate Java UI, game behavior or haptics.
- Ran additional Mac-hosted Android regressions: the lifecycle dispatcher,
  debug environment parser, fixed/default resolution paths, Java input rules
  (12 cases), synthetic save transfer (71 checks) and synthetic save summary
  reader (27 checks) all passed. These checks do not replace device testing.
- The target workflow is now an Android APK that prepares the runtime on the
  device from the user's own NSP packages and keys. Supporting tools may be
  unpacked or downloaded on demand into temporary storage; remove temporary
  tools after success unless the user explicitly chooses to keep them. Keys
  and game data must remain private. The current APK still requires a
  computer-generated import pack and does not implement this workflow.
- As a portability experiment, cross-compiled a private copy of the supplied
  extractor for Android arm64 after replacing its non-portable fake-base
  pointer increment in that copy. The compiler emitted warnings; the resulting
  executable was not run on Android, integrated into the APK, or distributed.
  The original extractor source was not modified. Runtime packaging, security,
  license closure and end-to-end device validation remain outstanding.
- Android targets API 36. Android's API-29-and-later execution restrictions
  mean an executable copied into the writable app home cannot simply be run;
  tool delivery must use a supported packaging/in-process approach, and its
  device behavior remains to be verified. The current pipeline also invokes
  Python subprocesses, native Python packages and a .NET shader translator,
  so cross-compiling the extractor alone is not an on-device implementation.
- Reviewed Peanuts Native at upstream commit
  `0aa7a8dbda9d9314033239b3be1ef3b5f0c78775` as an architectural reference:
  its on-device packer embeds CPython through JNI, runs Python tools in-process,
  builds Android-native Capstone and lz4, and uses shared-library forms of its
  NativeAOT shader translator and SPIR-V validator. Its native packer documents
  a separate process and explicitly disallows fork/exec. The project claims
  on-device preparation, but it was not independently run or tested here.
  Its `Nsp.java` reader specifically accepts plaintext NSPs and rejects
  encrypted ones; this alone does not establish how its other import paths
  handle encrypted packages and keys. Our extractor, shader optimizer and
  validator currently invoke subprocesses, and our art generators also need
  Pillow and NumPy, so the reference is not a drop-in replacement. Upstream's
  Android notice identifies GPL components including its translator; assess
  each component and its provenance before any reuse or distribution. No
  upstream code or binaries were imported.
- The package extractor now accepts an explicitly selected optional title-key
  file and can disable discovery of default title keys. A selected missing file
  is an error, and temporary copies are removed when extraction fails. The
  existing default behavior is preserved. This prepares an input boundary;
  Android selection and on-device extraction are not yet implemented.
- The isolated extractor source contains process-terminating error paths in
  22 source files; it cannot safely be loaded into the main app process
  unchanged. No Android device was listed by adb, so the required device
  feasibility and end-to-end gates have not been run.
- In isolated experiments, an Android arm64 JNI probe and a shared SPIR-V
  optimizer/validator library cross-compiled. Four project-owned query kernels
  passed host-side generation and validation, and a synthetic shader translated
  and validated in a host-side shared-library test. No Android runtime or
  device execution was established. Initial Android NativeAOT translator
  attempts failed; a patched, audited Android-compatible build remains a gate.
  The extractor tests (10), installer tests (18), Android host tests (16),
  overlay contract tests (18), and localization table check passed.
- Added an opt-in exact shader comparison that rejects missing or extra
  bundles and an empty reference, while preserving the original comparison
  mode. Synthetic inventory tests passed, and two existing private host-built
  packs matched exactly across all 6,931 bundles. The new mode has not yet
  been used to validate an on-device shader build.
- Built an isolated, separately named debug APK containing a checksum-verified
  Android CPython runtime and a minimal standard-library smoke test. Its APK
  signature and native-library alignment checks passed. It contains no game
  files or keys and is not the game APK; installation and execution had not
  yet been tested on an Android device at that point.
- With the user's permission, installed and launched the isolated CPython
  smoke-test APK on an Android 13 arm64 device with 4 KiB pages. The user
  reported PASS; automated screen reading was unavailable. This verifies
  only the minimal Python standard-library test, not the extractor, third-
  party Python modules, translator, game preparation, or 16 KiB devices.
  The test app was left installed; no existing app or data was removed.
- A separate minimal NativeAOT arm64 shared library built against the Bionic
  runtime with compiler/runtime 10.0.14 and strict advisory checks. ELF
  inspection found 16 KiB segment alignment, but Android execution and
  translation of real shaders remain unverified; this is not yet a translator.
- Linked the isolated experimental extractor objects as an Android arm64 shared
  library; ELF segment alignment is 16 KiB, but the library has not been
  loaded or tested. Its process-exit behavior and package path/header handling
  require review before integration; a separate process alone does not protect
  other files owned by the app.
- The pinned extractor experiment includes mbed TLS 2.6.1 and additional
  separately licensed components. Their maintenance, security applicability
  and complete notice obligations remain to be reviewed before any
  distribution; the successful link is not a license or security clearance.
- With permission, installed a separate synthetic LZ4/Capstone Python dependency
  smoke-test APK on the Android 13 arm64 device. The user reported PASS;
  Android's accessibility reader could not capture the screen. The test app
  remains installed. This is not a full pipeline, binding compatibility or
  16 KiB page-size validation. Capstone's 5.0.9 source distribution reports
  its Python binding as 5.0.7; that discrepancy remains under review.
- An isolated shader translator experiment built against NativeAOT 10.0.16
  and passed synthetic host validation, but the SDK's separately installed
  host runtime has advisory matches and Android OpenSSL/ICU dependencies are
  unresolved. No translator APK was built or run; clean toolchain provenance
  and Android execution remain gates.
- A later isolated experiment installed a checksum-verified .NET 10.0.405
  SDK with 10.0.16 host runtimes; point-in-time runtime and package advisory
  checks, host synthetic translation and SPIR-V validation passed. It built
  Android OpenSSL 3.5.10 and an invariant-globalization translator test APK,
  with verified signatures and 16 KiB ELF alignment. The separately installed
  test APK was reported PASS on the authorized Android 13 device; its
  synthetic SPIR-V independently matched the host output. The display could
  not be independently captured. Invariant-globalization compatibility,
  full dependency and notice audits, 16 KiB-page execution and actual
  game-shader parity remain unverified.
- Android Pillow and NumPy feasibility identified missing build dependencies,
  including Android FreeType for the project's font rendering. Neither
  library has been cross-built or tested on Android.
- In a subsequent isolated experiment, NumPy 2.5.5 cross-built for Android
  ARM64 without external BLAS/LAPACK. A separately installed diagnostic APK
  passed synthetic array, einsum, norm and buffer tests on the authorized
  Android 13 device; its private result file independently recorded PASS.
  APK signature and 16 KiB ELF alignment checks passed. Real asset parity,
  performance, 16 KiB-page execution and full dependency/notice audits
  remain unverified; Pillow and FreeType remain outstanding.
- In a later isolated experiment, FreeType 2.15.0 and Pillow 13.0.0
  cross-built for Android ARM64/API 31. A separately named, permission-free
  diagnostic independently recorded PASS on the authorized Android 13
  device for FreeType-backed test-font drawing, PNG pixel round trip,
  synthetic DXT5 DDS decoding and NumPy operations. Its signature and
  16 KiB ELF alignment checks passed. Three separately named diagnostic
  packages remain installed; none replaced an existing app. The diagnostic
  is based in part on the work of the FreeType Team. Real fonts and assets,
  text shaping, exact asset parity, 16 KiB-page execution, performance,
  integration and complete dependency/notice audits remain open. The
  experimental build disables RAQM and several optional image/font formats;
  those exclusions are not yet production decisions.
- Prepared an isolated Android texture-pipeline diagnostic using the project's
  actual DXT5 encoder, sprite packer, deswizzler and two decoding paths.
  Three synthetic cases passed on the host and authorized Android 13 device,
  including known compressed blocks, pixels and exact packed-sprite hashes.
  Android library compilation, APK signature and 16 KiB ELF alignment passed.
  The separately named test app remains installed; no other app was replaced.
  Real-asset parity, malformed-input safety, 16 KiB-page execution and
  integration remain open.
- Prepared a separately named synthetic SPIR-V optimizer/validator diagnostic.
  Four query-kernel tests and malformed-input rejection passed on the host and
  authorized Android 13 device, including exact host-reference output.
  Android APK signature and 16 KiB ELF alignment passed. The diagnostic
  remains installed; no other app was replaced. GPU behavior, representative
  game-shader parity, 16 KiB-page execution and production integration remain
  open.
- At the user's request, removed the nine previously installed diagnostic
  APKs after checking each installed APK against its recorded SHA-256. Their
  diagnostic app-private data was removed with them. No unrelated app was
  uninstalled or cleared.
- An isolated, bounded PFS0/NSP outer-container reader passed eight synthetic
  host and Android 13 tests, including malformed inputs, collisions, symlinks
  and extraction rollback. Its separate test APK was verified and removed
  after use at the user's request. The prototype is not integrated and does
  not decrypt or validate NCA data; real package compatibility, input
  immutability, extractor safety and full on-device preparation remain open.
- A separate local, read-only metadata check accepted the outer PFS0 indexes
  of three user-provided NSP files. No package payloads or keys were read for
  this check. It does not validate game content, decryption or full extraction.
- An isolated, permission-free synthetic diagnostic on the authorized Android
  13 device observed a distinct service UID, an unavailable owner-private path
  (`ENOENT`), and successful Binder-passed input/output descriptors. A native
  `_exit` after a partial write produced a detected Binder death; the owner
  deleted the partial output, rebound and repeated the descriptor test.
  The diagnostic APK was checksum-verified and removed after use. This is
  limited feasibility evidence, not proof of sandbox security, safe hactool
  integration, real extraction, or 16 KiB-page device execution.
- A host-only synthetic comparison of the experimental PFS0 reader against
  the existing hactool matched three extracted files, including empty,
  large, noncontiguous and out-of-order payloads. Nine related host tests
  passed. This does not establish real-package extraction parity.
- A follow-up isolated-service test read a passed private-file descriptor
  using native `fdopen`, but reopening it through `/proc/self/fd` failed with
  `EACCES` on the test device. Path-based hactool calls therefore cannot be
  assumed to work merely by substituting descriptor paths. The verified
  synthetic test APK was removed after use.
- A follow-up isolated diagnostic loaded the actual Android hactool library
  and inspected a synthetic PFS0 via a passed descriptor. Its process exited
  on an invalid header; the owner detected the death, rebound and repeated
  the valid test. The verified test APK and synthetic data were removed.
  This does not establish safety for untrusted PFS0/NCA/RomFS, decryption,
  safe output brokering, complete licensing, or real-game compatibility.
- An experimental native output broker passed focused host tests and an
  Android isolated-worker test for nested output descriptors, traversal
  rejection and symlink rejection. The worker did not receive a staging
  directory descriptor. The verified diagnostic was removed; caller
  authentication, quotas, revocation, complete lifecycle handling, nested
  extractor validation and production integration remain open.
- A follow-up combined hactool's synthetic PFS0 parser with the experimental
  broker: a JNI bridge copied a known entry through an owner-created file
  descriptor and three device outputs matched. A malformed input caused
  worker death and the incomplete output was removed. The test did not use
  hactool's path-based save routine or real data; the verified APK was removed.
- The unchanged project rewriter ran on Android against a compressed synthetic
  NSO covering five instruction-site types; its eight output files matched a
  host reference by SHA-256. Unsupported synthetic main builds and truncated
  compressed input were rejected without output. The verified diagnostic APK
  was removed. Supported-game rules, real-module parity and performance remain
  unverified.
- A host-only rewrite of the previously authorized user-owned main module,
  using the Android target and touch rules, matched ten existing local patched
  image copies byte-for-byte. The owned module was not transferred to the
  device; real-module Android parity remains unverified.
- With separate permission, a temporary Android 13 debug diagnostic rewrote
  the user's supported 1.0.35.0 main module. All ten resulting files matched
  the private host reference by independently checked SHA-256. The verified
  diagnostic and its app-private game-derived data were removed. No keys,
  NSPs, game app or saves were touched. SDK-module parity and end-to-end
  preparation and gameplay remain open.
- With separate permission, an Android 13 diagnostic rewrote the companion
  1.0.35.0 SDK module. All eight output files independently matched the
  private host reference by SHA-256. The verified diagnostic and temporary
  private test outputs were removed; keys, NSPs, game app and saves were not
  touched. End-to-end preparation, gameplay and 16 KiB-page execution remain
  unverified.
- The experimental outer-container reader gained an optional per-container
  output-byte preflight. Ten synthetic tests passed on host and Android 13,
  alongside a host hactool comparison. The verified diagnostic was removed.
  A metadata-only check found no repeated names across the three supplied NSP
  indexes. The byte limit is not a disk reservation or a production quota;
  encrypted extraction and integration remain open.
- Synthetic bounded-pipe experiments passed on host and Android 13: the owner
  accepted an eight-byte isolated-worker output, rejected overflow and removed
  partial output after worker death. A separate Python pump passed nine pipe
  tests on both platforms. Verified diagnostic APKs were removed. These are
  separate prototypes, not hactool integration or a complete quota, security
  or lifecycle implementation.
- An isolated Android diagnostic decrypted a host-generated synthetic NCA
  header with the hactool library and rejected a wrong synthetic key and
  truncated header. Host hactool recognized the same fixture but returned exit
  status zero for the wrong key, so status alone does not establish validity.
  The verified diagnostic was removed; no user keys or game data were used.
  Section decryption, extraction, input safety and integration remain open.
- A host-generated synthetic NCA section was decrypted on Android in an
  isolated worker and its seven-byte payload passed through a bounded pipe.
  Wrong synthetic key material and tampering produced no accepted output.
  Host hactool reported a failed section hash on the tampered fixture but
  still exited zero and wrote output; the experimental bridge checks both
  hash validities before copying. The verified diagnostic was removed.
  Real NCA authentication, RomFS/BKTR, safety and integration remain open.
- A synthetic encrypted RomFS with six IVFC levels was verified on Android;
  its payload passed through the bounded pipe, while wrong synthetic key
  material and a modified payload left no accepted output. Host hactool
  reported the synthetic IVFC failure but still wrote the modified output.
  The diagnostic was removed; arbitrary RomFS safety and BKTR remain open.
- A synthetic encrypted BKTR update merged data from a synthetic base NCA
  inside an Android isolated worker and passed the updated payload through a
  bounded pipe. A modified update and a different independently valid base
  failed IVFC checks and produced no accepted output. The verified diagnostic
  was removed. Real updates, untrusted BKTR safety and integration remain open.
- A separate experimental BKTR table preflight passed six synthetic tests on
  host and Android and accepted the decrypted synthetic update tables. It is
  not connected to the native parser, assumes bounded immutable decrypted
  tables, and is not a security audit or proof of real-package compatibility.
  The verified diagnostic was removed.
- A C version of the experimental BKTR table guard matched the Python
  prototype on 500 deterministic mutations on host and Android. A separate
  isolated-worker diagnostic applied it to the fixed synthetic encrypted
  update before hactool, accepted the expected output, and rejected wrong
  synthetic key material and a malformed table. Modified update and alternate
  base cases also left no accepted output. The verified diagnostics and their
  synthetic data were removed. This is not a generic NCA safety check: inputs
  must remain immutable and headers, authentication, other parser assumptions,
  real-package compatibility and production integration remain unresolved.
- Reviewing the prototype hactool BKTR parser found overlapping `memcpy`
  ranges during ordinary multi-bucket repacking. This undefined behavior was
  not exercised by the single-bucket Android fixture; it must be corrected
  and independently tested before considering native parser integration.
- In the session-only hactool copy, both overlapping BKTR bucket copies were
  changed to `memmove`. A two-bucket synthetic update passed host extraction
  under AddressSanitizer and Android 13 isolated-worker extraction, producing
  the independently checked expected bytes. The original and a partially
  fixed host build each reproduced the respective overlapping-copy error
  under AddressSanitizer. The verified Android diagnostic and synthetic data
  were removed. This is not yet a production patch, a general input-safety
  guarantee, content authentication, or a real-package compatibility test.
- The experimental C table validator ran 200,000 deterministic mutations of
  synthetic tables under AddressSanitizer and UndefinedBehaviorSanitizer with
  no reported errors; the eight host guard tests passed again. Only synthetic
  data was used, no diagnostic package remained on the device, and temporary
  sanitizer binaries were removed. This does not cover hactool's parser.
- Added `GenerationStore.java` (plain Java, no Android classes) for the
  planned whole-generation installation: staging, a strict manifest check
  (hashes, sizes, path rules, no extra files, links or case collisions), an
  atomic pointer switch and start-up recovery; saves live outside its root.
  `GenerationStoreTest` (82 checks, host only, temporary directory) covers
  tampered staging, damaged installed generations, cancellation, and an
  injected crash at each of five commit boundaries, each followed by a
  simulated restart, recovery and a later install. A deliberately reordered
  commit (deleting the old generation early) was caught by the crash cases.
  It is not yet wired into `DmActivity`, the native runtime path or any
  preparation job; its fsync of directories is best effort; Android device
  behaviour of the atomic renames has not been exercised.
- Added `PreparationJob.java` (plain Java): one job at a time, no Activity
  ownership, inputs staged into a private work directory, a size-limited
  owner-only key copy, pluggable steps, cancellation, storage preflight,
  sanitized error text (arbitrary exception messages are dropped), and an
  install through `GenerationStore`. The key copy is overwritten with zeros
  (best effort on flash) and deleted on success, failure and cancellation,
  and `recover()` removes leftovers after a killed process. Only tools can be
  kept on request, never a directory holding key-named files.
  `PreparationJobTest` (60 checks, dummy key text, fake steps, host only)
  scans the whole root for key text after every outcome. Mutants that
  leaked exception text and skipped the work wipe were each caught. No real
  steps, picker, service or Android execution exist yet; a process killed
  mid-job can leave a key copy until the next start's `recover()`.
- A separately named, permission-free Android 13 diagnostic ran the same two
  classes (byte-identical to the repository copies) with dummy key text.
  Success, cancellation, and real process kills at each of the five commit
  boundaries plus during a running step all ended with exactly one whole
  generation active, the key copy left by a killed process removed by
  `recover()`, a sample save untouched, and a later job installing. The
  APK identity was verified, and the diagnostic was uninstalled. Not
  covered: a foreground service, pickers, power loss, 16 KiB pages.
- First extraction from the player's real packages on the device, with
  explicit permission (prod.keys, the base NSP and the update NSP, staged
  only in a temporary probe app's storage). The unchanged
  `dm/tools/extract_game.py` ran inside the embedded CPython against an
  Android-built, `memmove`-patched hactool executed from the native library
  directory: it selected update 1.0.35.0 and produced 51 files (about 9.0 GB)
  whose path/size/SHA-256 manifest is byte-identical to a host reference
  (device 431 s including hashing, host 547 s). The user's key dump has 33
  `master_kek_source` entries of 17 bytes, which hactool rejects; the
  extractor now drops only malformed-length entries of that name from its
  private key copy (with tests; the source file is untouched). Peak
  workspace was about 17 GB plus packages, and picker-chosen packages must be
  copied into private storage (about 9 GB) while hactool needs paths. hactool
  ran as an ordinary child process, so there was no isolation; memory was
  not measured; shaders, assets, gameplay and 16 KiB pages remain untested.
  The probe was uninstalled (its private storage went with it) and temporary
  host extraction data was deleted.
- Full on-device preparation from the player's real NSPs and prod.keys
  (explicitly authorized; debug probe app, foreground, screen on):
  extraction, program rewrite, asset/overlay generation and all 6,931
  shaders ran as subprocesses of packaged tools (a small CPython launcher,
  the translator wrapper, thin spirv-opt / spirv-val CLIs over the vendored
  SPIRV-Tools, a deswizzle library, precompiled query kernels checked against
  the kernel source hash). It finished in 3,407 s with 7,074 files. Against
  the earlier host pack of the same product revision: all shaders, rewritten
  programs and `derived.tsv` byte-identical; overlay PNGs pixel-identical
  except one small HUD image with rounding-level differences (Pillow 13 /
  NumPy 2.5 on the device versus 11.3 / 2.0 on the host), which makes the
  overlay data pack and manifests differ because they embed PNG bytes. Small
  script changes: `DM_XLATE_EXE`, `DM_QUERY_SPV_DIR` (with tests). Not yet
  tested: running the game with this pack, the product UI/service, hactool
  isolation, 16 KiB pages, and the license audit of bundled binaries.
- The game itself then ran from that on-device-generated pack. A bundle built
  on the phone (617 s) was imported by a separately named side-by-side debug
  build of the current sources (`org.example.d2rsidebyside`, via the new
  `--application-id` option of `shell_apk.py`; the user's installed game was
  untouched). The engine's overlay check accepted the pack
  (`boot: overlay verified`), shaders from the pack loaded, audio started, and a
  screenshot showed the Select Hero Class screen rendering all heroes. The
  display had to be woken by hand (it dozes and ignores `adb` wake commands),
  and the stay-awake setting used for screenshots was restored. Not yet
  covered: entering a world, input, performance, saves, the product UI,
  16 KiB pages. The pipeline probe was uninstalled; the side-by-side game
  remains on the device for inspection.
- Integrated the on-device preparation into the app itself (no desktop step):
  `SetupActivity` (document pickers for `prod.keys` and the package folder,
  package checklist, storage check, progress, cancel, retry, Play),
  `PrepareService` (data-sync foreground service, notification with Cancel,
  wake lock, timeout handling), `PreparationJob`/`PrepareSteps` (stage,
  extract, pack, assemble; the key copy is wiped on every exit),
  `GenerationStore` (whole-generation atomic install and crash recovery),
  `DeviceRuntime`/`ToolProcess` (packaged tools run as cancellable
  subprocesses), and the native helpers plus `assemble_tools.py` that build
  and validate the tools directory (arm64, 16 KiB alignment, manifest, build
  paths scrubbed). `shell_apk.py` gained `--tools-dir`/`--application-id` and
  an allow-list based content check. `DmActivity` now opens setup when no
  generation or legacy pack exists. 24 setup strings added to `ui_text.tsv`.
  Documented in `dm/android/device/README.md`. Host tests pass (store 82,
  job 60, steps 19 checks; Python tool tests).
- Real-device run of the integrated app (`org.example.d2rnative`, authorized
  inputs staged with `adb`, debug launch extras instead of the pickers): the
  app routed to setup, the foreground service ran, and the job finished and
  installed generation g1 (7,094 files, 5.8 GB) with the work and key
  directories removed and the service stopped. A plain relaunch (no extras)
  skipped setup, logged `boot: overlay verified` and rendered the Select Hero
  Class screen. Afterwards the staged keys/NSPs were deleted, the stay-awake
  setting was restored to 0, and the older side-by-side test app was
  uninstalled. The integrated test app remains installed for inspection.
  Still open: cancel / kill mid-job in the real app, the real picker UI,
  foreground-service timeout, Android 15/16 and 16 KiB-page devices, hactool
  isolation, third-party license audit, Android-only tree cleanup.
- Setup screen polish: the intro text is hidden while a preparation job runs
  and after it finishes (not yet built or checked on a device). On request,
  the integrated test app `org.example.d2rnative` was uninstalled and its
  partly staged inputs deleted; only the user's `com.xiaoboluo.d2r` remains
  among third-party packages. The cancel / kill / recovery test in the real
  app is postponed until a temporary test install is wanted again.
- Application ID changed to `com.lovish.d2rmobile` (default in
  `dm/android/app/build.gradle`; `-PdmAppId` still overrides it), plus the
  defaults in `dm/tools/android_device.py` and `dm/android/tools/art_compare.sh`
  and the appops line in the Linux build notes. The Java package and build
  namespace stay `com.xiaoboluo.d2r` (upstream attribution, no rename churn);
  the log-share provider authority follows the application ID. The new ID
  installs as a separate app beside the user's existing `com.xiaoboluo.d2r`
  (own data and prepared game; saves are not shared or touched). Not yet built
  or installed under the new ID.
- Cancel / kill / recovery tests in the real app (installed as the new
  `com.lovish.d2rmobile`, authorized inputs staged with `adb`, debug launch
  extras; the updated setup screen showed no intro text while running):
  1. Cancel button during the package copy: work and key directories removed,
     service stopped, screen showed "Preparation was cancelled", 14 KB left.
  2. `kill -9` of only the app process during extraction (hactool running):
     Android took the tool processes down with it, but the job directory
     (staged packages, key copy, ~10 GB) stayed until the next job start.
     Fix: `PrepareService.recoverIfIdle` runs when the setup screen opens
     (skipped while a job runs; a starting job waits for it), serialized with
     the job's own recovery. Verified: a plain relaunch then freed the 10 GB and
     removed the key copy.
  3. `am force-stop` during the pack stage (translator-side scripts running):
     no stray processes; a fresh job start purged the old work and began again.
  4. Cancel from the notification action (after granting the notification
     permission; the debug start path skips the permission prompt that the
     real Start button shows): job cancelled and cleaned like (1).
  Afterwards the test app was uninstalled (its staged keys/NSPs went with it),
  the stay-awake setting was restored to 0, and only `com.xiaoboluo.d2r`
  remains. Not covered: the real document picker, foreground-service timeout
  (Android 15+), 16 KiB-page devices, a completed run under the new ID.
- Java package and Gradle namespace renamed from `com.xiaoboluo.d2r` to
  `com.lovish.d2rmobile` (source directory moved; package declarations, imports,
  the JNI function names in `jni_android.c`, manifest class names, tests, scripts
  and docs updated; the Harmony tree and its vendor field were left alone). Done
  mechanically, then checked by three parallel low-cost agents: APK build with the
  package, launchable activity and 22 JNI symbols all on the new name and no old
  name in dex or manifest; Java host tests 269 checks passed (store 82, job 60,
  steps 19, save 71, summary 27, text input 12); Python tests 88 passed; no
  leftover old name anywhere outside Harmony and this trace.
- Smoke test of the renamed build on the phone, the whole first-run path through
  the real system pickers (inputs placed in shared Download storage): fresh
  install opened setup; the keys picker and tree picker worked (the Downloads
  view lists only media-indexed files, so the device root view was used); the
  folder showed two preselected packages and "needs about 27.78 GB free; 50.32 GB
  available"; Start raised the notification permission prompt and the job ran
  as a foreground service to completion in about 12 minutes (generation g1,
  7,094 files, 5.8 GB, work and key directories removed). A plain relaunch
  skipped setup, logged `boot: overlay verified`, and showed Select Hero Class;
  tapping Create reached Select game modes. Afterwards the inputs in shared
  storage were deleted and the stay-awake setting restored. The renamed app
  (`com.lovish.d2rmobile`, prepared game inside) was left installed beside
  `com.xiaoboluo.d2r`. Not covered: entering a world, saves, performance.
- At the user's request the previously installed game `com.xiaoboluo.d2r` was
  uninstalled (nothing of value in its saves, per the user) together with its
  5.8 GB imported pack in `Download/S2X/D2R Mobile`. The renamed app
  `com.lovish.d2rmobile` is now the only copy on the phone and still starts
  from its own prepared generation.
- Setup screen restyled to match the game's menus: new `SetupTheme` (gold small-caps
  serif headings, dark translucent panel with bronze frame, stone-grey buttons,
  gold checkboxes and progress bar, red error text, all drawn in code), a
  centred panel (max 560 dp) over a generated background picture
  (`res/drawable-nodpi/setup_background.jpg`, 1536x1024, 157 KB, original dark-gothic
  ruin scene with campfire, no text/characters/third-party art), NoActionBar theme,
  empty status lines collapsed, heading centred. The art was produced by a
  sub-agent with the image tool; both Copilot Fusion models (`hydrafusion`,
  `hydrafusion-max`) were rejected as unavailable in this session, so with the
  user's choice it ran on the default sub-agent model. A debug-only
  `debugSetup` launch extra opens the screen over an installed game. Checked on the
  phone: idle, running (copying) and failed states (using a dummy keys file and a
  3 GB zero-filled "package" that fails extraction with a readable message); the
  prepared game was untouched and still launched afterwards (`boot: overlay
  verified`). Dummy files removed, stay-awake setting restored.
- Uninstall safety check on the phone (throwaway copy of the app under
  `org.example.d2runin`, so the real app and its prepared game were not involved):
  inputs (`prod.keys` and the update NSP) were put in `Download/d2runin`, their
  SHA-256, sizes and modification times recorded, and a snapshot of every file on
  shared storage, free space and the package list taken. The inputs were picked
  through the real document pickers and a first job ran to a (expected) failure;
  it removed its own work and key copy. A second job (real keys, the update and a
  9 GB zero-filled dummy package, started by the debug extras) was then
  uninstalled while copying, with the key copy and 1.4 GB of staged data in
  private storage. Result: package, processes, `/sdcard/Android/{data,obb,media}`
  entries, private data and package records all gone; the inputs afterwards had
  identical SHA-256, size and modification time; after deleting my test inputs
  the shared-storage file listing (7,019 files) matched the snapshot exactly,
  the package list was identical, and free space differed by about 11 MB.
  Why it holds by design: the app only reads picked files (read-only URI grants;
  copies go to private storage and the key copy is wiped on every exit), and
  Android deletes private storage and persisted grants with the app. Not
  covered: an uninstall on other Android versions or devices.
- Removed the desktop-side installers for Android (superseded by the on-device
  setup): `install-android-bundle.py`, `install-android-release.py`,
  `install-android-source.py`, `dm/tools/android_installer.py`,
  `dm/tools/android_device.py`, `dm/android/tools/package_installer.py`,
  `dm/android/tools/package_test_bundle.py`, the workflow
  `.github/workflows/android-installer-release.yml` (and the now empty workflows
  folder), and their tests (`test_android_installer`, `test_android_device`,
  `test_package_installer`, `test_package_test_bundle`). All were tracked in git
  and nothing else imported them (`android_tools_bundle.py` stays: the pack
  generator uses it). `docs/ANDROID.md` and `docs/ANDROID.zh-CN.md` now describe
  the in-app setup first and keep the computer-side import-pack steps as the
  older developer route. Left in place on purpose: `dm/android/tools/deploy_private_bundle.py`
  (developer adb push of a private bundle, own test), `setup.sh` and the macOS /
  iOS tooling (a wider Android-only cleanup, not part of this step). Checks: a
  search for the removed names finds nothing outside this trace; Android tests
  16 OK; tools tests 70 OK (the one error is the script-style `test_port_addrs`
  that exits when the game binaries are absent).
- Deleted four untracked FreeType build leftovers in the repository root
  (`Makefile`, `config.mk`, `modules.cfg`, `ftmodule.h`): output of a FreeType
  setup run from an earlier imaging probe, with paths into the session folder;
  not part of the project and not referenced by any build.
- Android-only cleanup, middle tier (measured first: about 231 tracked files to
  delete, about 25 kept files needing real edits, 31 Markdown files with
  platform text; chosen by the user, with a follow-up tier left for later).
  Removed: `dm/ios` (138 tracked files), `dm/tvos`, `dm/harmony`,
  `dm/gfx/metal`, the macOS host/tools files (`app_mac*`, `front_mac.m`,
  `touch_mac.c`, `mac_app.sh`, `mac_bundle.py` and their tests), the Android
  iOS-comparison tools `art_compare.sh` / `art_ref.m`, `setup.sh`, and the
  docs MAC, HARMONYOS, NO_XCODE, OLDER_SYSTEMS, LEGACY_DEVICES, S2ARM (both
  languages). A backup of everything removed (221 existing files plus a manifest)
  is in the session files (`removed-platforms-backup.tgz`,
  `removed-platforms-manifest.txt`), outside the repository. Fixes: Android
  build lists in `shell_apk.py` / `shell_apk.sh` / `test_shell_apk.py`;
  `dmsh_build.py` (the removed `IOSOUT` option now exits with a clear message)
  and `dmsh_chain.py` (hash input list); `extract_game.sh` closing message;
  the macOS-only targets trimmed from `dm/host/Makefile` and
  `dm/host/tests/Makefile` (plus `mode_scan.py`). Mistake caught by the build
  gate: `dm/host/touch_mac.h` is a nine-line shared header (included by
  `dm_world.c`) and was restored from the backup; only the Mac implementation
  `touch_mac.c` stays deleted. Docs: 31 Markdown files edited by low-cost agents
  and reviewed (platform sections and dead links removed; the READMEs and
  `docs/ANDROID.md` now describe the on-phone setup; a wrongly dropped
  `qa-rift-pet-life` row restored in all three READMEs; broken relative links
  fixed; a wrong "setup.sh still in use" note corrected). Gates: Android
  tests 16 OK, tools 70 OK (+ script-style `test_port_addrs`), shared 38 OK,
  gfx 8 OK, verify 12 OK (+2 that need the missing `unicorn` module), Java
  host tests 82 / 60 / 19 checks, a full APK build, `libdm.so` loads on the
  phone, and the unchanged source fingerprint (`9ae0b940...`) means the
  existing prepared game was accepted without re-preparing
  (`boot: overlay verified`, Select Hero Class on screen). Deliberately left
  for the next tier: the three fingerprinted files that mention other platforms
  (`ui_text.tsv`, `gen_assets.py`, `kbd_glyphs.py`: editing them needs an APK
  rebuild and a re-prepare on the phone), the Switch-route acceptance gate
  (`dm/verify/accept.sh`, its test and `namematch_scan.py`), Metal-chain tools
  in `dm/gfx` (`dmsh_build.py`, `dmsh_chain.py`, `aot_run.py`, `nometal_run.py`,
  `nvn_mtl.m`, ...), the iOS packer `dm/tools/d2rm_pack.py` and its S2Arm
  tests, and stale comments in engine sources.
- Release preparation for 0.2.0: version name 0.2.0 / version code 200; the in-app
  "preparing" text now says 15-20 minutes in all six languages (the generated
  `dm/host/dm_i18n_tab.h` was stale after that change and was regenerated with
  `dm/i18n/dm_i18n.py --header`; this text change moves the source fingerprint
  to `f2b69a13...`, so a prepared game from an older build must be prepared
  again). `shell_apk.py --release` builds the signed APK: the signing settings
  come   from the owner's signing configuration outside the repository, the
  build verifies that the APK carries the keystore's certificate (subject
  `CN=D2R Mobile, O=D2R Mobile`) and is not debuggable. A release keystore
  (PKCS12, RSA 4096, valid to 2126) was created outside the repository with a
  random password written only into `release.env`; certificate SHA-256
  `CE:5D:C2:B1:86:D2:0B:3E:E8:A2:86:3B:86:58:21:CA:57:6F:5F:84:57:48:40:36:84:4A:71:AF:E6:82:97:55`.
  The keystore and `release.env` must be backed up by the owner: losing them
  means installed apps can no longer be updated. Debug-signed builds cannot be
  upgraded to release-signed ones (uninstall first).
- New launcher icon so the app no longer resembles the original project's:
  an original AI-generated emblem (a gothic stone gateway with ember light in a
  bronze ring, no text) made by a sub-agent; `dm/android/tools/make_icon.py`
  derives the adaptive icon (foreground, monochrome themed layer, background
  colour) into `app/src/main/res`; the old copy-the-bitmap Gradle task was
  removed and the previous artwork is kept only in the session files.
- Committed locally in two commits (code/assets, then docs and this trace),
  grouped by area because the package rename touches the same files as the new
  features; not pushed.
- Release build installed and prepared on the phone through the real pickers:
  the signed 0.2.0 APK (certificate matches the release keystore, not
  debuggable, 16 KiB zip alignment ok, 39 MB) replaced the debug app (so the
  earlier prepared data was removed with it), then setup ran from "Select
  prod.keys" / "Select game folder" to "The game is ready." in about 12
  minutes, and "Start game" logged `boot: overlay verified` with the new source
  fingerprint and showed Select Hero Class. The staged inputs in
  `Download/d2rtest` were deleted afterwards and the stay-awake setting restored.
  The play-through (world, saves) is left to the user.
- Published 0.2.0: added `NOTICE` (third-party components bundled in the APK, with
  versions, licences and sources) and an "About this fork" section at the top of
  the three READMEs (based on release 2.3.8 of jhaizhou-ops/d2r-mobile, what
  changed, a short how-to, tested-on status; the setup-screen screenshot is not
  included yet because the earlier temporary screenshots were deleted and the
  phone was unplugged). Pushed `main` (fast-forward from `d39440a` to the
  Notice/README commit), created the annotated tag `v0.2.0` and the GitHub
  release `v0.2.0` with `D2RMobile-0.2.0.apk` (40,906,138 bytes, SHA-256
  `07fa24f1...0544`, GitHub's stored digest matches) and a `.sha256` file, notes
  listing the known limits. The repository's About text and topics were updated.
  The repository is private, so the release is visible only to its owner until
  the visibility is changed. The APK was built from the working tree whose `dm/`
  content equals commit `add78a8`; a build from a clean clone of the tag has not
  been done.
