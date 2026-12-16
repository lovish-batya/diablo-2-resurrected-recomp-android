#!/usr/bin/env python3
"""Compile/run the production graphics warm-list parser/store, no Vulkan/assets."""
import os
from pathlib import Path
import subprocess
import tempfile

engine = Path(__file__).resolve().parents[1]
source = (engine / "xbg_game.cpp").read_text()
with tempfile.TemporaryDirectory(prefix="xbg-warm-list-") as directory:
    exe = str(Path(directory) / "test")
    command = [os.environ.get("CXX", "clang++"), "-std=c++17", "-Wall", "-Wextra",
               "-Werror", "-UNDEBUG"]
    if os.environ.get("WARM_LIST_SANITIZE") == "1":
        command += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    flags = command
    subprocess.run(flags + [str(engine / "xbg_warm_list.cpp"),
                            str(engine / "tests/warm_list_test.cpp"), "-o", exe], check=True)
    subprocess.run([exe, directory], check=True)

    # Read, do not edit, the actual renderer remapper. Compile it with only its
    # format constants/state, not Vulkan, private assets or a second remapper.
    begin = source.index("void remap_depth24(")
    end = source.index("\nvoid flush()", begin)
    remapper = r'''
#include <cstddef>
#include <cstdint>
#include <vector>
enum : uint32_t { VK_FORMAT_D24_UNORM_S8_UINT=129,
    VK_FORMAT_D32_SFLOAT_S8_UINT=130, VK_FORMAT_X8_D24_UNORM_PACK32=125,
    VK_FORMAT_D32_SFLOAT=126 };
bool depth16_as_d24=false;
size_t remapped_records=0;
''' + source[begin:end]
    scan_exe = str(Path(directory) / "scan-test")
    subprocess.run(flags + [str(engine / "xbg_warm_list.cpp"),
                            str(engine / "tests/warm_list_scan_test.cpp"),
                            "-x", "c++", "-", "-o", scan_exe],
                   input=remapper, text=True, check=True)
    subprocess.run([scan_exe, directory], check=True)

# Small integration guards; behavioral assertions above use production code.
start = source[source.index("namespace warm {"):source.index("// Diagnostic (marker gfx-pipe-stats")]
assert "list_store.start(" in start and "list_store.flush(" in start
assert 'fopen(list_path().c_str(),"ab")' not in start
assert "while(ok && i<b.size())" not in start  # no second runtime framing parser
assert "list_store.finish()" in start and "pending.clear()" in start
assert start.index("if(depth24_as_d32)remap_depth24(r.words);") < start.index(
    "if(known.insert(", start.index("void start(){"))
assert "if(stats.presents.load()%300==0)warm::flush();" in source
assert "xbg_warm_list.cpp" in (engine.parent / "CMakeLists.txt").read_text()
print("PASS warm-list runtime loading, flushing, shutdown and build wiring")
