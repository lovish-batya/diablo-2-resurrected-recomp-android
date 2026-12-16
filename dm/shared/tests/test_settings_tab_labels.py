"""Android tab labels stay short without changing settings navigation."""
import json
import os
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
sys.path.insert(0, str(root / "i18n"))
import dm_i18n
import touch_layout

source = json.dumps({
    "type": "TabBarWidget",
    "name": "OptionsTabs",
    "fields": {
        "tabCount": 5,
        "inactiveFrames": [0, 0, 0, 0, 0],
        "activeFrames": [1, 1, 1, 1, 1],
        "textStrings": ["@OptionsMenuVideo", "@Audio", "@Gameplay",
                        "@GameSettingsTab", "@Controls"],
        "tabMessages": ["SettingsPanelMessage:CheckChanges:" + p for p in
                        ("VideoOptionsPanel", "AudioPanel", "GameplayPanel",
                         "GameSettingsPanel", "KeyBindingMenu")],
    },
})

previous = os.environ.get("DM_OVERLAY_NO_ICLOUD")
try:
    os.environ["DM_OVERLAY_NO_ICLOUD"] = "1"
    pad = json.loads(touch_layout.pad_settings(source))["fields"]
    assert pad["textStrings"] == ["@dmTabCustom", "@Audio", "@dmTabGameplay",
                                  "@dmTabGameSettings", "@Controls"]
    original = json.loads(source)["fields"]
    assert pad["tabMessages"] == original["tabMessages"]
    assert pad["tabCount"] == original["tabCount"]
    touch, _ = touch_layout._settings_tabs(source)
    # The original generator intentionally emits a trailing comma in tabMessages.
    import re
    fields = json.loads(re.sub(r",\s*([}\]])", r"\1", touch))["fields"]
    assert fields["textStrings"] == ["@Audio", "@dmTabGameplay",
                                      "@dmTabGameSettings", "@dmTabCustom"]
    assert fields["tabCount"] == 4
    assert fields["tabMessages"] == original["tabMessages"][1:4] + [
        "SettingsPanelMessage:CheckChanges:VideoOptionsPanel"]
    for bad in (source.replace('"@Gameplay"', '"@Unknown"'),
                source.replace('"textStrings"', '"otherStrings"')):
        try:
            touch_layout.pad_settings(bad)
        except SystemExit:
            pass
        else:
            raise AssertionError("unexpected settings tab schema accepted")
    os.environ.pop("DM_OVERLAY_NO_ICLOUD")
    assert json.loads(touch_layout.pad_settings(source))["fields"]["textStrings"] == [
        "@KeyBindingTypeCustom", "@Audio", "@Gameplay", "@GameSettingsTab", "@Controls"]
    labels = dict((row[0], row[1:]) for row in dm_i18n.rows())
    assert all(labels["dmTabGameplay"])
    assert all("\n" not in label for label in labels["dmTabGameplay"])
finally:
    if previous is None:
        os.environ.pop("DM_OVERLAY_NO_ICLOUD", None)
    else:
        os.environ["DM_OVERLAY_NO_ICLOUD"] = previous
print("settings tab labels: ok")
