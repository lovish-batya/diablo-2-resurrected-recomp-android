"""Host execution of the production policy under each compile gate."""
from pathlib import Path
import subprocess
import tempfile

engine = Path(__file__).resolve().parent.parent
source = (engine / "xbg_game.cpp").read_text()
cmake = (engine.parent / "CMakeLists.txt").read_text()
assert "cfg=*c;vcache::configure_budget();" in source
assert "xbg_vcache_budget::should_flush(arena.used_total,bytes,budget)" in source
assert "retire_handle([old]()mutable" in source
assert "if(DM_TESTPROBE_LAUNCH)" in cmake
assert 'NOT ANDROID OR NOT CMAKE_BUILD_TYPE STREQUAL "Debug"' in cmake
assert "XBG_VCACHE_TESTPROBE=1" in cmake

with tempfile.TemporaryDirectory() as temp:
    for gates in ([], ["-D__ANDROID__"], ["-DXBG_VCACHE_TESTPROBE"],
                  ["-D__ANDROID__", "-DXBG_VCACHE_TESTPROBE"],
                  ["-D__ANDROID__", "-DXBG_VCACHE_TESTPROBE", "-DNDEBUG"]):
        exe = Path(temp) / "test"
        # Keep test assertions active when testing the production NDEBUG gate.
        cmd = ["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
               *gates, str(engine / "tests/vcache_budget_test.cpp"), "-o", str(exe)]
        subprocess.run(cmd, check=True)
        subprocess.run([str(exe)], check=True)
print("vcache budget policy and wiring: PASS")
