# Vertex/index cache budget trial

Offline implementation only; no device or gameplay measurements were made.
The existing active-arena flush threshold is 64 MiB. This trial can change it
to 128 MiB only in a source-built Android Debug testprobe, in the exact
`com.lovish.d2rmobile.testprobe` process. Ordinary builds and Release remain
at 64 MiB. No setting or other cache is changed.

Build the test app (not run as part of this verification):

```sh
gradle --offline --no-daemon -p dm/android :app:assembleDebug \
  -PdmAppId=com.lovish.d2rmobile.testprobe -PdmScaleProbe=1 \
  -PdmGenDir=/absolute/path/to/generated/headers
```

That build opt-in also compiles the separate FSR probe. In the current Debug
testprobe, the settings host defaults a fresh or missing FSR choice to on at
50% RCAS, even without an FSR marker; a saved `fsr_upscale=0` remains off.
For this comparison, explicitly select and apply the original/off upscaler
before testing, and verify that it remains selected. Reset to Defaults stages
FSR on at 50%, not off. Ordinary and Release builds do not compile FSR.
Use the same test app for both conditions. Before startup, in the parent of
the configured `shaders` directory (normally the active app runtime `dm`
directory), use an absent `gfx-vcache-budget` file for 64 MiB, or a file
containing exactly ASCII `128`, optionally followed by one newline, for
128 MiB. Any other contents, failed read, or wrong process select 64 MiB.
Restart after changing the marker. Verify the startup log
`NVN vertex/index cache flush threshold=... MiB` and the existing
`NVN vertex/index cross-frame cache=1 tracker=1` line; the trial does not
enable the cache or tracker.

Existing `NVN PERF vcache` reports occur roughly every 60 presents while the
cache is enabled. `flushes` is cumulative: compare deltas over equal
intervals; hits/fills are per-frame averages, and `arena` is current used
bytes. These reports do not measure total allocated memory or retired arenas.
The `gfx-perf-sample` timing marker controls additional timing sampling, not
whether the cache counter line is emitted. Keep diagnostics identical in both
conditions and retain logs locally.

The comparison tests `used + next allocation > threshold` before allocation,
as before. A single oversized allocation can exceed the threshold; arena chunk
capacity and in-flight retired arenas can overlap. This is not a hard total
memory cap. Retirement, fences, cache invalidation and copies are unchanged.

For any separately authorized future gameplay comparison, use the same scene,
build, graphics settings, frame pacing, cache warmup and thermal conditions;
record frame-time distribution, flush deltas and memory pressure, and assess
CPU/GPU limits separately. No smoothness or memory outcome is established.

Offline policy test:

```sh
python3 dm/gfx/vulkan/engine/tests/test_vcache_budget.py
```

Android arm64 engine-only verification (no app packaging or private inputs):

```sh
SDK="$ANDROID_HOME"
"$SDK/cmake/3.31.6/bin/cmake" -S dm/gfx/vulkan -B /tmp/d2r-vcache-testprobe-engine -G Ninja \
  -DCMAKE_MAKE_PROGRAM="$SDK/cmake/3.31.6/bin/ninja" \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/ndk/29.0.14206865/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-31 \
  -DCMAKE_BUILD_TYPE=Debug -DDM_TESTPROBE_LAUNCH=ON
"$SDK/cmake/3.31.6/bin/cmake" --build /tmp/d2r-vcache-testprobe-engine --target dm_vulkan_engine -j 4
```

The standalone engine build does not verify the APK, integrated host, or
optional host-provided SPIR-V optimization target.
