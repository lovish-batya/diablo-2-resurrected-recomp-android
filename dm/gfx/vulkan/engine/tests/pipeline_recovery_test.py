#!/usr/bin/env python3
"""Exercise the actual ordinary pipeguard with synthetic crash markers."""
from pathlib import Path
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / "xbg_game.cpp").read_text()
start = source.index("\nnamespace pipeguard{\n")
end = source.index("\nvoid pipeline_lookup(", start)
block = source[start:end]
harness = r'''
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>
#include <unistd.h>
struct Config { const char *shader_directory; } cfg;
bool inline_helpers = false;
void xbg_logf(const char *, ...) {}
@BLOCK@
int main(int argc, char **argv) {
    if (argc != 3) return 1;
    std::string shaders = std::string(argv[1]) + "/shaders";
    cfg.shader_directory = shaders.c_str();
    const std::string key = "g:0123456789abcdef";
    if (!strcmp(argv[2], "crash")) { pipeguard::begin(key); _exit(17); }
    if (!strcmp(argv[2], "verify")) { pipeguard::load(); return pipeguard::skipped(key) ? 0 : 2; }
    if (!strcmp(argv[2], "success")) { pipeguard::begin(key); pipeguard::end(key, true); return 0; }
    return 3;
}
'''.replace("@BLOCK@", block)

with tempfile.TemporaryDirectory(prefix="dm-pipeline-recovery-") as tmp:
    root = Path(tmp)
    cpp, exe = root / "test.cpp", root / "test"
    cpp.write_text(harness)
    subprocess.run(["clang++", "-std=c++17", str(cpp), "-pthread", "-o", str(exe)], check=True)
    clean = root / "clean"
    clean.mkdir()
    subprocess.run([str(exe), str(clean), "success"], check=True, env={})
    assert not (clean / "gfx-pipe-inflight.0").exists()
    crashed = root / "crashed"
    crashed.mkdir()
    for attempt in range(2):
        result = subprocess.run([str(exe), str(crashed), "crash"], env={})
        assert result.returncode == 17
        assert (crashed / "gfx-pipe-inflight.0").is_file()
        if attempt:
            assert (crashed / "gfx-pipe-suspect").is_file()
    subprocess.run([str(exe), str(crashed), "verify"], check=True, env={})
    assert (crashed / "gfx-pipe-skip").is_file()
print("PASS ordinary pipeguard success and synthetic two-crash recovery")
