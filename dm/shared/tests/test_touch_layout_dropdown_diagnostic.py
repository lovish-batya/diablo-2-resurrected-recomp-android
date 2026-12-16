"""Fixture is confined to the explicitly selected diagnostic overlay."""
import importlib
import json
import os
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
os.environ["DM_OVERLAY_NO_ICLOUD"] = "1"
os.environ["DM_OVERLAY_FSR_TESTPROBE"] = "1"
os.environ["DM_OVERLAY_DROPDOWN_DIAGNOSTIC"] = "1"
import touch_layout as layout

original = '"name": "VideoOptionsPanel", "name": "OptionsTable"'
for voice in (False, True):
    if voice:
        os.environ["MOVIE_FFMPEG"] = "1"
    else:
        os.environ.pop("MOVIE_FFMPEG", None)
    layout = importlib.reload(layout)
    page = json.loads(re.sub(r",\s*([}\]])", r"\1", layout._custom_page(original)[0]))
    scroll = next(n for n in page["children"] if n["name"] == "ScrollView")
    rows = next(n for n in scroll["children"] if n["name"] == "TouchCustomRows")
    graphics = next(n for n in rows["children"] if n["name"] == "TouchCustomSectionGraphics")
    widgets = {n["name"]: n for n in graphics["children"]}
    dd = widgets["TouchDdpDropdown"]
    assert dd["type"] == "DropdownListWidget"
    assert dd["fields"]["states"] == ["@dmDdpOption" + c for c in "ABCDE"]
    assert dd["fields"]["onUpdateMessage"] == "TouchDropdownFixtureMessage:Select"
    sentinel = widgets["TouchDdpSentinel"]
    assert sentinel["type"] == "ButtonWidget"
    assert sentinel["fields"]["filename"] == widgets["TouchDdpApply"]["fields"]["filename"]
    assert sentinel["fields"]["onClickMessage"] == "PanelManager:ClosePanel:TouchDdpSentinel"
    assert sentinel["fields"]["textString"] == "@dmDdpSentinel"
    assert sentinel["fields"]["rect"]["x"] == dd["fields"]["rect"]["x"]
    assert sentinel["fields"]["rect"]["y"] >= dd["fields"]["rect"]["y"] + dd["fields"]["rect"]["height"]
    status = widgets["TouchDdpStatus"]
    assert status["fields"]["text"] == "@dmDdpWaiting"
    assert status["fields"]["rect"]["x"] == 750
    assert status["fields"]["rect"]["x"] + status["fields"]["rect"]["width"] <= 1500
    assert layout._CUSTOM_DDP_Y == layout._CUSTOM_CATEGORY_CONTENT_Y
    assert layout._CUSTOM_Y[layout._CUSTOM_INDEX["eco_fps"]] == layout._CUSTOM_DDP_Y + layout._CUSTOM_DDP_H
    # Conservative nominal viewport: actual guest clipping and popup placement
    # still have to be verified on device. Buttons use measured native art size.
    for name in ("TouchDdpTitle", "TouchDdpDropdown", "TouchDdpSentinel",
                 "TouchDdpStatus", "TouchDdpSetB", "TouchDdpApply",
                 "TouchDdpDiscard", "TouchDdpDefault"):
        rect = widgets[name]["fields"]["rect"]
        width = rect.get("width", 468 * rect.get("scale", 1))
        height = rect.get("height", 120 * rect.get("scale", 1))
        assert 0 <= rect["x"] and rect["x"] + width <= 1500, name
        assert layout._CUSTOM_CATEGORY_CONTENT_Y <= rect["y"], name
        assert rect["y"] + height <= 1260, name
    for name in ("SetB", "Apply", "Discard", "Default"):
        button = widgets["TouchDdp" + name]
        assert button["fields"]["onClickMessage"] == "PanelManager:ClosePanel:TouchDdp" + name
        assert button["fields"]["rect"]["y"] + 168 <= layout._CUSTOM_H
    assert all(not n["name"].startswith("TouchDdp") for section in rows["children"]
               if section.get("name", "").startswith("TouchCustomSection") and section is not graphics
               for n in section["children"])
    diagnostic_y = dict(zip((key for key, _ in layout._CUSTOM_ALL), layout._CUSTOM_Y))
    os.environ.pop("DM_OVERLAY_DROPDOWN_DIAGNOSTIC")
    ordinary = importlib.reload(layout)
    ordinary_y = dict(zip((key for key, _ in ordinary._CUSTOM_ALL), ordinary._CUSTOM_Y))
    graphics_keys = dict(ordinary._CUSTOM_GROUPS)["Graphics"]
    for key in ordinary_y:
        assert diagnostic_y[key] == ordinary_y[key] + (ordinary._CUSTOM_DDP_H if key in graphics_keys else 0)
    os.environ["DM_OVERLAY_DROPDOWN_DIAGNOSTIC"] = "1"

os.environ.pop("DM_OVERLAY_DROPDOWN_DIAGNOSTIC")
layout = importlib.reload(layout)
assert "TouchDdp" not in layout._custom_page(original)[0]
os.environ.pop("DM_OVERLAY_FSR_TESTPROBE")
layout = importlib.reload(layout)
assert "TouchDdp" not in layout._custom_page(original)[0]
os.environ["DM_OVERLAY_DROPDOWN_DIAGNOSTIC"] = "1"
try:
    importlib.reload(layout)
    raise AssertionError("diagnostic without testprobe was accepted")
except ValueError:
    pass
print("PASS dropdown diagnostic layout and variant exclusion")
