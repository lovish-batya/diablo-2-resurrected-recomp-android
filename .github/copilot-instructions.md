For custom settings and the start/setup experience, use the existing Diablo II visual style as the design baseline. Design primarily for touch and gamepad, with appropriate on-screen cues and usable touch targets. Preserve readability, accessibility, localization, and keyboard support where applicable.

- Keep normal Android Custom settings organized into categories and choice
  pages, with selectors usable across supported inputs. Smoothness hides and
  disables 3D resolution without changing its stored or pending value; Quality
  reveals it. Test the actual release layout and input routing rather than
  assuming debug fixtures are equivalent.
- Avoid truncated long labels with appropriately sized buttons. Highlight the
  selected category and choice visibly rather than relying on “currently
  selected” text, while preserving accessible, localized selection cues.
- Only the original camera is supported. Preserve hidden sharpening/upscaler
  implementation and persisted values for future work, but do not expose the
  controls in the normal release until the feature is proven safe and usable.
- The original upscaler is the release fallback. FSR 1/RCAS is experimental,
  not production ready, and is the top priority for future work. The installed
  shadow diagnostic rejected the observed float producer on `view-format`;
  the newer, unshipped float/RGBA8 candidate fails closed because whole-image
  initialization of FXAA inputs is unproven. A shader output-write or viewport
  coverage proof alone is insufficient. See `dm/gfx/vulkan/engine/FSR_TESTPROBE.md`.
- Treat memory and pipeline warm-list changes as correctness-sensitive: retain
  resource ownership and fail safely on partial, malformed, or resource-limited
  data. Preserve recovery evidence and compatibility with existing lists; see
  `dm/gfx/vulkan/engine/WARM_LIST_RECOVERY.md` for the precise contract.
- Distinguish host/prototype checks from release-device validation. Do not claim
  performance or visual improvements without reproducible measurements.
  A successful signed build or host selector test does not verify release
  device visuals, guest hit-testing, input routing or Apply behavior.
  Prepared generations must match the APK's overlay source identity; preserve
  user data and fail safely on incompatibility. Explicit reprepare succeeded on
  one device, not as a general recovery proof. Reproducibly measure dynamic
  resolution's visual effect before claiming a failure or benefit.
  Keep private assets, keys, device identifiers, private paths and raw logs out
  of committed documentation.
