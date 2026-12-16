"""FSR controls remain absent in standard and experimental overlays."""
import importlib
import json
import os
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
os.environ["DM_OVERLAY_NO_ICLOUD"] = "1"
import touch_layout as layout

source = '"name": "VideoOptionsPanel", "name": "OptionsTable"'
for probe in (False, True):
    for voice in (False, True):
        os.environ["DM_OVERLAY_FSR_TESTPROBE"] = "1" if probe else "0"
        os.environ["MOVIE_FFMPEG"] = "1" if voice else "0"
        layout = importlib.reload(layout)
        text = layout._custom_page(source)[0]
        page = json.loads(re.sub(r",\s*([}\]])", r"\1", text))
        scroll = next(n for n in page["children"] if n["name"] == "ScrollView")
        rows = next(n for n in scroll["children"] if n["name"] == "TouchCustomRows")
        assert "fsr_upscale" not in layout._CUSTOM_NAV
        assert "TouchCustom_fsr_upscale" not in text
        assert "TouchCustomFsrStatus" not in text
        assert "TouchFsr" not in text
        for kind in (4, 5):
            section = next(n for n in rows["children"] if n["name"] == f"TouchChoicePage{kind}")
            assert section["children"] == []
            assert section["fields"]["rect"] == {"x": 99999, "y": 0, "width": 0, "height": 0}
        assert layout._CUSTOM_NAV[-4:] == ("eco_fps", "q3d", "bright", "scale3d")
        for before, after in (("eco_fps", "q3d"), ("q3d", "bright"), ("bright", "scale3d")):
            i, j = layout._CUSTOM_INDEX[before], layout._CUSTOM_INDEX[after]
            assert layout._CUSTOM_Y[j] == layout._CUSTOM_Y[i] + layout._CUSTOM_ROW_H[i]
os.environ.update(DM_OVERLAY_FSR_TESTPROBE="1", DM_OVERLAY_DROPDOWN_DIAGNOSTIC="1")
layout = importlib.reload(layout)
diagnostic = layout._custom_page(source)[0]
assert "TouchDdp" in diagnostic and "TouchFsr" not in diagnostic
assert "TouchCustom_fsr_upscale" not in diagnostic and "TouchCustomFsrStatus" not in diagnostic
print("PASS hidden FSR controls in standard and probe layouts")
