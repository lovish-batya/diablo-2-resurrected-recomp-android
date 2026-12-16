#!/usr/bin/env python3
"""Verify the FXAA-only Debug analyzer wiring and independent fail-closed gate."""
from pathlib import Path
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "xbg_game.cpp"


class OutputProofWiring(unittest.TestCase):
    def test_shader_paths_and_gate(self):
        source = SOURCE.read_text()
        guard = "#if defined(XBG_FSR_TESTPROBE) && !defined(NDEBUG)"
        for result, words in (("p", "words"), ("ps", "w")):
            target = f"{result}->fsr_output_written=" if result == "p" else "ps.fsr_output_written="
            start = source.index(target)
            begin = source.rfind(guard, 0, start)
            end = source.find("#endif", begin)
            self.assertLess(begin, start)
            self.assertLess(start, end)
            self.assertIn('h.stage==4 && key.compare(0,16,"ebcfcd1fa0a77dbc")==0', source[begin:end])
            self.assertIn(f"xbg_fsr_definite_output({words}.data(),{words}.size())", source[begin:end])
        self.assertIn("out.fsr_output_written=ps.fsr_output_written;", source)
        start = source.index("void note_fxaa(")
        end = source.index("void draw_recorded()", start)
        body = source[start:end]
        self.assertLess(body.index("!state.shader[4]->fsr_output_written"), body.index("producer.record("))
        self.assertLess(body.index("!xbg_fsr_source_fully_defined(covered)"), body.index("producer.record("))
        self.assertIn("fsr_probe::note_fxaa(false);", source)


if __name__ == "__main__":
    unittest.main()
