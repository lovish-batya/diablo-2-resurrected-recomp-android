#!/usr/bin/env python3
"""Verify renderer wiring that the standalone selection-state test cannot see."""
from pathlib import Path

engine = Path(__file__).resolve().parents[1]
src = (engine / "xbg_game.cpp").read_text()
draw = src[src.index("void draw(int prim,int first,int count,"):
           src.index("    const int orig_count=count;")]

# The two source calls are mutually exclusive: debug-selected before preflight,
# or legacy after validation, never both for one invocation.
assert draw.index("provenance.selected && count>0") < draw.index("preflight_cpu_reads();")
assert draw.index("preflight_cpu_reads();") < draw.index("if(!provenance.selected)provenance_draw();")
assert draw.count("provenance_draw();") == 2  # legacy and non-window build
assert "provenance_draw(provenance.shader_selected && state.shader[4]?state.shader[4]->key.c_str():nullptr);" in draw
assert "#else\n    provenance_draw();\n#endif" in draw
assert "if(!count || (indexed && indexed->instances==0))return;" in draw
assert "return;" not in draw[:draw.index("preflight_cpu_reads();")]

log = src[src.index("void provenance_log("):src.index("void provenance_draw(")]
assert "if(!provenance.recording())return;" in log
close = src[src.index("void provenance_close("):src.index("void provenance_log(")]
for text in ('frameComplete=0', 'windowComplete=%u', '"END"', '"WINDOW_END"'):
    assert text in close

api = src[src.index('extern "C" int xbg_game_provenance_window('):
          src.index('extern "C" int xbg_game_capture_frame(')]
for text in ('fopen(path,"wx")', 'capture.trace', 'timing_active', 'timing_first',
             'provenance.arm_window', 'scope=WINDOW', 'frameComplete=0',
             'provenance.arm_shader_window', 'scope=SHADER_WINDOW', 'maxSearchDraws'):
    assert text in api
print("PASS: provenance window renderer wiring")

presenter = (engine.parents[2] / "android" / "vulkan_present.cpp").read_text()
wrapper = presenter[presenter.index("int provenance_present("):
                    presenter.index("#endif\n}", presenter.index("int provenance_present("))]
assert wrapper.index("int result=present(") < wrapper.index("if(!result)provenance_poll_request();")
poll = presenter[presenter.index("void provenance_poll_request()"):presenter.index("int provenance_present(")]
for text in ("provenance_private_files", "provenance_load_request",
             "if(!loaded)return;", "attempted=true;", "provenance-window.txt",
             "xbg_game_provenance_window", "xbg_game_provenance_shader_window"):
    assert text in poll
assert "#ifdef XBG_PROVENANCE_WINDOW\n    config.game.present=provenance_present;\n#endif" in presenter
print("PASS: debug trigger callback placement")
