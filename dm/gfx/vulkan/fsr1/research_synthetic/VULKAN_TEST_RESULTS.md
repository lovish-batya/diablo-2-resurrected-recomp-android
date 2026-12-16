# Synthetic Vulkan execution — 2026-12-15

The disconnected compute shader executed on the connected Retroid Pocket
Flip 2, Adreno 650, Vulkan 1.1.128. The display reported `OFF` before and
after. Standard mode was supplied as the starting context; it was not
independently verified or changed. No game or app was launched, and no
game data, captures, settings, or other app files were used. The only Vulkan
readback was this test's own generated synthetic output.

## Result

- 4,578,699 synthetic pixels compared to the C++ reference at an absolute
  tolerance of `2e-6`; maximum observed difference `5.96046e-8`.
- Flat, RGB/alpha (including alpha-zero hidden colors), soft edges,
  single-row/column boundaries, 7×5, 13×11, 128×72 and 960×540 tested at
  strengths `0`, `0.35` and `1`. Additional 1280×720 color/alpha and
  1920×1080 edge cases were tested at `0.35` only.
- Alpha matched bit-for-bit. The defensive zero-strength shader dispatch
  had zero bit mismatches for these synthetic inputs. This is **not** a
  true original-render-path bypass; a future host must skip dispatch at zero.
- CPU reference: 243,037 checks over 40,500 random pixels passed; separate
  CPU shader model: 25,920 pixels, maximum difference zero. The actual
  Vulkan comparison above is separate from that CPU-only model.

This is not evidence of a scene/UI boundary or valid game integration.
Only normalized straight-alpha RGBA32F synthetic images were tested, not
HDR, premultiplied images, game formats, in-game transitions, or motion.
No GPU/CPU timing, frame-rate, power, or thermal measurements were made;
runtime and performance costs remain unknown. No production settings or
game renderer files were changed.

Machine-specific commands are omitted; see README.md for portable build guidance.
