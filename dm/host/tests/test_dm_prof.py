"""Focused host pump profiling tests; no device or private inputs required."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent


class PumpProfilerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.exe = Path(cls.temp.name) / "t_dm_prof"
        subprocess.run([
            "clang", "-std=c11", "-D_DARWIN_C_SOURCE", "-D_POSIX_C_SOURCE=200809L",
            "-Wall", "-Wextra", "-Werror",
            "-Dclock_gettime=dm_test_clock",
            "-Dthread_selfcounts=dm_test_selfcounts",
            str(HERE / "../dm_prof.c"), str(HERE / "t_dm_prof.c"),
            "-o", str(cls.exe),
        ], check=True)
        cls.real_exe = Path(cls.temp.name) / "t_dm_prof_clock"
        subprocess.run([
            "clang", "-std=c11", "-D_DARWIN_C_SOURCE", "-D_POSIX_C_SOURCE=200809L",
            "-Wall", "-Wextra", "-Werror", str(HERE / "../dm_prof.c"),
            str(HERE / "t_dm_prof_clock.c"), "-o", str(cls.real_exe),
        ], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def run_case(self, case, **flags):
        env = os.environ.copy()
        env.pop("DM_PUMP_PROF", None)
        env.pop("DM_PUMP_TIME_PROF", None)
        env.update(flags)
        return subprocess.run(
            [str(self.exe), case], env=env, capture_output=True, text=True, check=True
        ).stderr

    def test_default_and_explicit_off(self):
        self.assertEqual(self.run_case("off"), "")
        self.assertEqual(self.run_case("off", DM_PUMP_PROF="0", DM_PUMP_TIME_PROF="0"), "")
        self.assertEqual(self.run_case("off", DM_PUMP_TIME_PROF="yes"), "")

    def test_time_units_tables_and_rollover(self):
        lines = self.run_case("time", DM_PUMP_TIME_PROF="1").splitlines()
        self.assertEqual(len(lines), 2)
        self.assertIn("main last 600 controller reads: inclusive pump sum 4.000 us/read", lines[0])
        self.assertIn("server last 600 ticks: inclusive pump sum 4.000 us/tick", lines[1])
        for line in lines:
            self.assertIn("alpha 2.000", line)
            self.assertIn("beta 2.000", line)
            self.assertIn("nested pumps overlap", line)

    def test_nested_is_inclusive(self):
        line = self.run_case("nested", DM_PUMP_TIME_PROF="1")
        self.assertIn("sum 8.000 us/read", line)
        self.assertIn("outer 6.000", line)
        self.assertIn("inner 2.000", line)

    def test_time_wins_when_both_enabled(self):
        lines = self.run_case("both", DM_PUMP_TIME_PROF="1", DM_PUMP_PROF="1").splitlines()
        self.assertEqual(len(lines), 3)
        self.assertIn("using per-thread CPU time", lines[0])
        self.assertIn("us/read", lines[1])

    def test_instruction_mode_preserved(self):
        line = self.run_case("instr", DM_PUMP_PROF="1")
        self.assertIn("6.0k", line)
        self.assertIn("alpha 3.0k", line)
        self.assertIn("beta 3.0k", line)
        self.assertNotIn("CPU time", line)

    def test_failed_or_nonmonotonic_window_then_recovery(self):
        for fault in range(1, 7):
            with self.subTest(fault=fault):
                lines = self.run_case(str(fault), DM_PUMP_TIME_PROF="1").splitlines()
                self.assertEqual(len(lines), 2)
                self.assertIn("unavailable", lines[0])
                self.assertIn("600 controller reads unavailable", lines[0])
                self.assertNotIn("us/read", lines[0])
                self.assertIn("sum 4.000 us/read", lines[1])

    def test_no_samples_not_reported_as_zero(self):
        line = self.run_case("empty", DM_PUMP_TIME_PROF="1")
        self.assertIn("unavailable", line)
        self.assertNotIn("us/read", line)

    def test_overflow_and_capacity_discard_window(self):
        for case in ("7", "8", "capacity"):
            with self.subTest(case=case):
                line = self.run_case(case, DM_PUMP_TIME_PROF="1")
                self.assertIn("unavailable", line)
                self.assertNotIn("us/read", line)

    def test_lower_thread_clock_after_window_boundary(self):
        for case in ("9", "10"):
            with self.subTest(case=case):
                lines = self.run_case(case, DM_PUMP_TIME_PROF="1").splitlines()
                self.assertEqual(len(lines), 2)
                if case == "10":
                    self.assertIn("unavailable", lines[0])
                else:
                    self.assertIn("sum 4.000 us/read", lines[0])
                self.assertIn("sum 4.000 us/read", lines[1])
                self.assertNotIn("unavailable", lines[1])

    def test_real_thread_clock(self):
        env = os.environ.copy()
        env.pop("DM_PUMP_PROF", None)
        env["DM_PUMP_TIME_PROF"] = "1"
        result = subprocess.run(
            [str(self.real_exe)], env=env, capture_output=True, text=True, check=True
        )
        self.assertIn("us/read", result.stderr)
        self.assertNotIn("unavailable", result.stderr)


if __name__ == "__main__":
    unittest.main()
