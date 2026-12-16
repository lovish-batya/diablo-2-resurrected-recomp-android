#!/usr/bin/env python3
"""Compare synthetic JS output against the original C++ filter, locally."""
import math
import os
import shutil
import subprocess

runtime = (shutil.which("node") or shutil.which("jsc") or
           "/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/Helpers/jsc")
if not os.path.isfile(runtime):
    raise SystemExit("Install Node.js or JavaScriptCore's jsc to run this comparison")
js = subprocess.check_output([runtime, "synthetic-demo-tests.js"], text=True).splitlines()
cpp = subprocess.check_output(["./synthetic-demo-reference"], text=True).splitlines()
assert js[0] == "PASS synthetic JS edge/alpha/bypass checks", js[:1]
js_pixels = [line.split()[1:] for line in js[1:]]
cpp_pixels = [line.split()[1:] for line in cpp]
assert len(js_pixels) == len(cpp_pixels) == 567
max_error = 0.0
for j, c in zip(js_pixels, cpp_pixels):
    assert len(j) == len(c) == 4
    for channel, (a, b) in enumerate(zip(j, c)):
        af, bf = float(a), float(b)
        assert math.isfinite(af) and math.isfinite(bf)
        error = abs(af - bf)
        assert error <= 1e-6, (a, b, error)
        if channel == 3:
            assert error == 0, (a, b)
        max_error = max(max_error, error)
print(f"PASS JavaScript vs C++: {len(js_pixels)} synthetic pixels, "
      f"max absolute error {max_error:.9g}, alpha exact")
