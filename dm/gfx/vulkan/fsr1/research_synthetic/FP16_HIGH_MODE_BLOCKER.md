# FSR1 FP16 trial paused: High mode not independently verified

The feature-query-only executable reported Adreno 650, Vulkan 1.1.128,
`VK_KHR_shader_float16_int8=1`, `shaderFloat16=1`, `shaderInt8=1` and
`shaderInt16=1`. It also reported `VK_KHR_16bit_storage=1`,
`storageBuffer16BitAccess=1`, but `uniformAndStorageBuffer16BitAccess=0`,
`storagePushConstant16=0` and `storageInputOutput16=0`.

These are **reported capabilities**, not proof that the planned AMD packed
shader compiles or runs. The probe created only a Vulkan instance, not a
logical device, and enabled no FP16 device feature or extension. No FP16
shader was compiled, validated, run or timed; the new session-only FP16
wrapper drafts are incomplete and must not be used as tested code.

## Mode evidence and cleanup

Initial `settings get system performance_mode` returned `0`; the display
reported `mState=OFF` and `mScreenState=OFF`. A request to set the Android
system setting to `2` read back `2`. However, sampled idle kernel policy
limits were unchanged from the `0` baseline:

- GPU `max_gpuclk` / devfreq max: 670,000,000 Hz; devfreq min: 305,000,000 Hz;
  governor: `msm-adreno-tz`; min/max/thermal power levels: 6/0/0.
- CPU policy 0/4/7 maximums: 1,804,800 / 2,419,200 / 2,841,600 kHz.
  Their sampled minimums were 1,171,200 / 1,286,400 / 1,516,800 kHz.

The vendor performance service and power HAL exposed no independent active
profile through the queried read-only dumps. Static limits can remain equal
even when dynamic behavior changes, so unchanged limits do **not** prove
High mode failed; conversely, the setting readback alone does not prove it
took effect. No workload-based clock or performance calibration was run,
because benchmarking was explicitly paused until High mode is verified.
No prior Standard-mode timings were relabeled or used as High-mode data.

The setting was requested back to `0`, read back `0`, and sampled GPU/CPU
maximum limits matched the initial baseline; the display again reported
`mState=OFF` and `mScreenState=OFF`. This is a verified setting readback and
screen state, not independent proof of an effective vendor profile. The
unique feature-probe executable and its remote directory were removed and
their absence verified. No game or app was launched, and no game data,
captures, or other app files were used.

**Unblock:** supply a reliable independent signal of the vendor's effective
High profile, or separately authorize a short, synthetic load-and-clock
calibration before the comparison (and, if needed, explicitly authorize
brief screen wake to use the vendor tile). Restore `performance_mode=0`
and screen off afterward. Do not compare FP16 and FP32 until the active mode
is independently confirmed.

Machine-specific commands are omitted; see README.md for portable build guidance.
