# Synthetic FSR and sharpening research

These are disconnected experiments using generated images, not game content,
the game's upscaler, or an implementation intended for release. They retain
the synthetic source and sanitized measurements from earlier investigations;
machine-specific command transcripts, binaries, generated shaders, browser
profiles and device identifiers are intentionally excluded. The shader and
RCAS CPU wrappers use the identical AMD FSR headers vendored in the parent
directory, including their license notices. References to "session-only" in
the historical reports describe where the experiments originally lived.

The individual reports describe the synthetic setup and results. The short
FSR timing runs are not representative gameplay benchmarks and do not prove
visual quality, GPU support, or any game performance benefit. The alpha
experiment demonstrated that RCAS alpha pass-through does not make filtering
alpha-aware. Scene/UI boundaries and game format and transfer remain unknown.
For the actual fail-closed game prototype and the next required investigation,
see [FSR_TESTPROBE.md](../../engine/FSR_TESTPROBE.md).

The standalone sharpening filter assumes finite normalized straight-alpha
RGBA and strength in [0,1], uses alpha-weighted neighboring color differences,
clamps to visible local extrema, and preserves alpha. It does not convert color
space or support HDR, premultiplied alpha, or non-normalized inputs. Its
synthetic demo composites UI after filtering as an assumption, not as proof
that the game separates UI. A real zero-strength implementation must bypass
the entire shader, not just execute a load/store.

## Host checks

From this directory, with a C++17 compiler, Python 3 and Node.js or
JavaScriptCore's `jsc`, and Vulkan SDK or Android NDK shader tools:

```sh
c++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic test.cpp -o /tmp/sharpen_test
/tmp/sharpen_test
c++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic shader_model_test.cpp -o /tmp/shader_model_test
/tmp/shader_model_test
c++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic rcas_strength.cpp rcas_strength_test.cpp -o /tmp/rcas_strength_test
/tmp/rcas_strength_test
c++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic timestamp_math_test.cpp -o /tmp/timestamp_math_test
/tmp/timestamp_math_test
c++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic synthetic-demo-reference.cpp -o synthetic-demo-reference
python3 synthetic-demo-compare.py
```

The comparison script expects the reference executable in the current
directory; remove that generated executable after use. The browser demo
(`synthetic-demo.html`) runs CPU JavaScript with generated scene/UI content,
not the Vulkan shader or game assets.

Compile and validate the disconnected compute shaders using `glslc
--target-env=vulkan1.1 -fshader-stage=compute` and `spirv-val --target-env
vulkan1.1`. FP16 shaders require a device with enabled FP16 support; SPIR-V
validation alone is not device execution. The Android trials require an NDK
compiler and Vulkan loader, and require separate authorization and an
appropriate device for execution. Their preserved reports are historical
evidence, not a promise that device conditions can be reconstructed.
