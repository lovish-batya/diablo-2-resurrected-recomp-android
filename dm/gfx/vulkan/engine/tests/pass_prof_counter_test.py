"""Exercise the production GPU pass counter expression without Vulkan."""
import pathlib
import re
import subprocess
import tempfile
import unittest


class PassProfileCounterTest(unittest.TestCase):
    def test_draw_instance_counts_and_counter_wrap(self):
        source = (pathlib.Path(__file__).resolve().parents[1] / "xbg_game.cpp").read_text()
        match = re.search(r"pass_prof_verts\+=([^;]+);", source)
        self.assertIsNotNone(match)
        program = """
#include <cassert>
#include <cstdint>
struct Indexed { int instances; };
uint64_t contribution(int count, uint32_t instances, Indexed *indexed) {
    return EXPRESSION;
}
int main() {
    Indexed indexed{5};
    assert(contribution(12, 1, &indexed) == 60);
    indexed.instances = 1;
    assert(contribution(12, 5, &indexed) == 12);
    assert(contribution(12, 5, nullptr) == 60);
    assert(contribution(0, 5, nullptr) == 0);
    indexed.instances = INT32_MAX;
    assert(contribution(INT32_MAX, 1, &indexed) == uint64_t(INT32_MAX) * INT32_MAX);
    uint64_t start = UINT64_MAX - 9;
    uint64_t end = start + contribution(12, 5, nullptr);
    assert(end - start == 60);
}
""".replace("EXPRESSION", match.group(1))
        with tempfile.TemporaryDirectory(prefix="gpass-counter-") as directory:
            binary = str(pathlib.Path(directory) / "counter")
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 "-x", "c++", "-", "-o", binary],
                input=program, text=True, check=True,
            )
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
