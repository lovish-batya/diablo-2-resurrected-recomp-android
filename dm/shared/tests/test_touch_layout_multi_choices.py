"""Android release and probe compact rows and isolated choice pages."""
import importlib
import itertools
import json
import os
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
os.environ.update(DM_OVERLAY_NO_ICLOUD="1", DM_OVERLAY_FSR_TESTPROBE="1")
import touch_layout as layout

original = '"name": "VideoOptionsPanel", "name": "OptionsTable"'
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
    page = json.loads(re.sub(r",\s*([}\]])", r"\1", layout._custom_page(original)[0]))
    scroll = next(w for w in page["children"] if w["name"] == "ScrollView")
    rows = next(w for w in scroll["children"] if w["name"] == "TouchCustomRows")
    sections = {w["name"]: w for w in rows["children"] if w["name"].startswith("TouchCustomSection")}
    choice_pages = {w["name"]: w for w in rows["children"] if w["name"].startswith("TouchChoicePage")}
    assert len(choice_pages) == 7
    for kind, key, count, section in ((0, "eco_fps", 4, "Graphics"),
                                       (1, "scale3d", 3, "Graphics"),
                                       (2, "bright", 3, "Graphics"),
                                       (3, "lang", 6, "General"),
                                       (6, "q3d", 2, "Graphics")):
        children = {w["name"]: w for w in sections["TouchCustomSection" + section]["children"]}
        y = layout._CUSTOM_Y[layout._CUSTOM_INDEX[key]]
        assert layout._CUSTOM_ROW_H[layout._CUSTOM_INDEX[key]] == (300 if kind == 3 else 180)
        choice = choice_pages[f"TouchChoicePage{kind}"]
        assert choice["fields"]["rect"]["x"] == 99999
        choices = {w["name"]: w for w in choice["children"]}
        assert children["TouchCustom_" + key + "_Text"]["fields"]["text"].startswith("@")
        for i in range(count):
            selected = children[f"TouchChoiceSelected{kind}{i}"]
            item = choices[f"TouchChoiceItem{kind}{i}"]
            assert selected["fields"]["rect"]["x"] == item["fields"]["rect"]["x"] == 99999
            assert item["fields"]["rect"]["scale"] == 1.10
            assert selected["fields"]["onClickMessage"].endswith(f"TouchChoiceOpen{kind}")
            assert item["fields"]["onClickMessage"].endswith(f"TouchChoicePick{kind}{i}")
            assert layout._CUSTOM_CATEGORY_CONTENT_Y + 160 <= item["fields"]["rect"]["y"] <= layout._CUSTOM_CATEGORY_CONTENT_Y + 480
            if kind in (1, 2):
                hint = children[f"TouchChoiceHint{kind}{i}"]
                assert hint["fields"]["text"] == ""
            if kind == 3:
                assert item["fields"]["text/style/fontFace"] == "BlizzardGlobal"
        close = choices[f"TouchChoiceClose{kind}"]
        assert close["fields"]["rect"]["y"] == layout._CUSTOM_CATEGORY_CONTENT_Y + 640
        assert close["fields"]["onClickMessage"].endswith(f"TouchChoiceClose{kind}")
    assert all("TouchCustomLangHint" + suffix in
               {w["name"] for w in sections["TouchCustomSectionGeneral"]["children"]}
               for suffix in ("Zh", "En", "Es", "Ru", "Ko", "Pt"))

print("PASS Android release and probe FPS, resolution, brightness, language and quality choices")
