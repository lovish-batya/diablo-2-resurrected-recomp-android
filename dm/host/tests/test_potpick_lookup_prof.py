"""Production lookup ordering and nested profiler tests; no game assets required."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent


class PlayerLookupProfilerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        out = Path(cls.temp.name)
        common = ["clang", "-std=c11", "-O2", "-D_DARWIN_C_SOURCE",
                  "-D_POSIX_C_SOURCE=200809L", "-Wall", "-Wextra", "-Werror"]
        objects = []
        for source, extra in [
            (HERE / "../dm_potpick.c", []),
            (HERE / "../dm_prof.c", ["-Dclock_gettime=dm_test_clock",
                                    "-Dthread_selfcounts=dm_test_selfcounts"]),
            (HERE / "t_potpick_lookup_prof.c", []),
        ]:
            obj = out / (source.stem + ".o")
            subprocess.run(common + extra + ["-c", str(source), "-o", str(obj)], check=True)
            objects.append(str(obj))
        cls.exe = out / "test"
        subprocess.run(["clang", *objects, "-o", str(cls.exe)], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def run_case(self, case, **flags):
        env = os.environ.copy()
        for key in ("DM_PUMP_PROF", "DM_PUMP_TIME_PROF", "DM_POT_PICK",
                    "DM_TEST_POTPICK_FROM", "DM_TEST_POTPICK_BURST"):
            env.pop(key, None)
        env["DM_POT_PICK"] = "0" if case == "disabled-pickup" else "1"
        if case in ("not-due", "one-pick"):
            env["DM_TEST_POTPICK_FROM"] = "1"
        env.update(flags)
        return subprocess.run([str(self.exe), case], env=env, capture_output=True,
                              text=True, check=True).stderr

    def test_off_does_not_read_clocks(self):
        self.assertEqual(self.run_case("off"), "")

    def test_time_and_nested_denominator(self):
        line = self.run_case("time", DM_PUMP_TIME_PROF="1")
        for scope in ("w.player.loot 1.000", "w.player.buff 1.000",
                      "w.player.pick 1.000", "w.potpick 7.000"):
            self.assertIn(scope, line)
        self.assertIn("sum 10.000 us/read", line)
        self.assertIn("600 controller reads", line)
        self.assertIn("nested pumps overlap", line)

    def test_pickup_gates_do_not_move_or_add_lookup(self):
        for case in ("disabled-pickup", "not-due"):
            with self.subTest(case=case):
                line = self.run_case(case, DM_PUMP_TIME_PROF="1")
                self.assertIn("w.player.loot 1.000", line)
                self.assertIn("w.player.buff 1.000", line)
                self.assertNotIn("w.player.pick", line)

    def test_clock_failure_discards_then_recovers(self):
        for case in ("fault-start", "fault-end"):
            with self.subTest(case=case):
                lines = self.run_case(case, DM_PUMP_TIME_PROF="1").splitlines()
                self.assertEqual(len(lines), 2)
                self.assertIn("unavailable", lines[0])
                self.assertIn("w.player.pick 1.000", lines[1])

    def test_one_gated_lookup_is_averaged_over_all_reads(self):
        line = self.run_case("one-pick", DM_PUMP_TIME_PROF="1")
        self.assertIn("w.player.pick 0.002", line)
        self.assertIn("w.player.loot 1.000", line)

    def test_null_player_return_reaches_hooks_unchanged(self):
        line = self.run_case("zero", DM_PUMP_TIME_PROF="1")
        self.assertIn("w.player.pick 1.000", line)

    def test_instruction_mode_preserves_errno_at_lookup_boundaries(self):
        line = self.run_case("instr", DM_PUMP_PROF="1")
        self.assertIn("w.player.loot 1.0k", line)
        self.assertIn("w.player.buff 1.0k", line)
        self.assertIn("w.player.pick 1.0k", line)


if __name__ == "__main__":
    unittest.main()
