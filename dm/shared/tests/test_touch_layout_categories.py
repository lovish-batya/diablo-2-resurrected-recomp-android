"""Android release and probe category navigation and setting coverage."""
import importlib
import itertools
import csv
import json
import os
from pathlib import Path
import re
import sys
import unicodedata

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
os.environ["DM_OVERLAY_NO_ICLOUD"] = "1"
os.environ["DM_OVERLAY_FSR_TESTPROBE"] = "1"
import touch_layout as layout

source = '"name": "VideoOptionsPanel", "name": "OptionsTable"'
for probe, voice in itertools.product((False, True), repeat=2):
    if probe:
        os.environ["DM_OVERLAY_FSR_TESTPROBE"] = "1"
    else:
        os.environ.pop("DM_OVERLAY_FSR_TESTPROBE", None)
    if voice:
        os.environ["MOVIE_FFMPEG"] = "1"
    else:
        os.environ.pop("MOVIE_FFMPEG", None)
    layout = importlib.reload(layout)
    page = json.loads(re.sub(r",\s*([}\]])", r"\1", layout._custom_page(source)[0]))
    scroll = next(n for n in page["children"] if n["name"] == "ScrollView")
    rows = next(n for n in scroll["children"] if n["name"] == "TouchCustomRows")
    children = rows["children"]
    sections = {n["name"]: n for n in children if n["name"].startswith("TouchCustomSection")}
    buttons = {n["name"]: n for n in children
               if n["name"].startswith("TouchCustomCategory") and n["type"] == "ButtonWidget"}
    assert len(sections) == len(buttons) == 4
    marker = next(n for n in children if n["name"] == "TouchCustomCategoryActive")
    assert marker["type"] == "NineTileImageWidget"
    assert marker["fields"]["rect"] == {"x": 99999, "y": 0, "width": 772, "height": 198}
    assert "onClickMessage" not in marker["fields"]
    assert children.index(marker) < min(children.index(b) for b in buttons.values())
    # Geometry uses the estimated native artwork size observed on the trial
    # device; it is not a substitute for guest typography/rendering tests.
    width = layout._CUSTOM_CATEGORY_BUTTON_W * layout._CUSTOM_CATEGORY_SCALE
    height = layout._CUSTOM_CATEGORY_BUTTON_H * layout._CUSTOM_CATEGORY_SCALE
    assert width < layout._CUSTOM_CATEGORY_COL_PITCH
    assert height < layout._CUSTOM_CATEGORY_ROW_PITCH
    assert layout._CUSTOM_CATEGORY_COL_PITCH + width <= rows["fields"]["rect"]["width"]
    assert (layout._CUSTOM_CATEGORY_COL_PITCH + width) / rows["fields"]["rect"]["width"] > 0.95
    assert layout._CUSTOM_CATEGORY_ROW_PITCH + height <= layout._CUSTOM_CATEGORY_CONTENT_Y
    all_names = set()
    positions = {"Graphics": (0, 0), "Gameplay": (1, 0),
                 "Interface": (0, 1), "General": (1, 1)}
    for group, keys in layout._CUSTOM_GROUPS:
        section = sections["TouchCustomSection" + group]
        assert section["fields"]["rect"]["x"] == (0 if group == "Graphics" else 99999)
        button = buttons["TouchCustomCategory" + group]
        assert button["type"] == "ButtonWidget"
        fields = button["fields"]
        assert fields["textString"] == "@dmCustomGroup" + group
        assert fields["onClickMessage"].endswith(button["name"])
        assert set(fields["rect"]) == {"x", "y", "scale"}  # use native sprite size
        assert fields["rect"]["scale"] == layout._CUSTOM_CATEGORY_SCALE
        col, row = positions[group]
        assert fields["rect"]["x"] == col * layout._CUSTOM_CATEGORY_COL_PITCH
        assert fields["rect"]["y"] == row * layout._CUSTOM_CATEGORY_ROW_PITCH
        assert fields["text/style"] == "$StyleFEButtonText"
        assert fields["text/style/alignment"] == {"h": "center", "v": "center"}
        assert fields["textMargin"] == {"left": 12, "right": 12}
        assert fields["text/truncateWithEllipsis"] is True
        assert fields["pointSize"] == 19
        nodes = {n["name"]: n for n in section["children"]}
        assert len(nodes) == len(section["children"])
        for key in keys:
            name = "TouchCustom_" + key + "_Text"
            if key in layout._CUSTOM_HIDDEN:
                assert name not in nodes
                continue
            assert name in nodes and name not in all_names
            all_names.add(name)
            rect = nodes[name]["fields"]["rect"]
            assert rect["y"] >= layout._CUSTOM_CATEGORY_CONTENT_Y
            assert rect["y"] + rect["height"] <= rows["fields"]["rect"]["height"]
    assert len(all_names) == sum(key not in layout._CUSTOM_HIDDEN for key, _ in layout._CUSTOM_ALL)
    assert layout.pad_custom_page(source) == layout._custom_page(source)[0]

# Conservative character-cell estimate catches unexpectedly long translations.
# Actual glyph widths and ellipsis behavior still require device verification.
with (root / "i18n" / "ui_text.tsv").open(encoding="utf-8", newline="") as f:
    translations = {row[0]: row[1:8] for row in csv.reader(f, delimiter="\t") if row}
for group in ("Graphics", "Gameplay", "Interface", "General"):
    for text in translations["dmCustomGroup" + group]:
        if not text:
            continue
        cells = sum(2 if unicodedata.east_asian_width(c) in "WF" else 1 for c in text)
        assert cells * 19 <= layout._CUSTOM_CATEGORY_BUTTON_W - 24, (group, text)

print("PASS release and probe category pages, native buttons, and option coverage")
