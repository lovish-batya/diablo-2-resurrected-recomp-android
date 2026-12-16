"""Divider offsets follow each options table's actual row height."""
import json
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
import touch_layout as layout

# The shared profile must not impose the touch row's divider on pad tables.
assert '"OptionsDividerRect"' not in layout.BIG_FONT[1]
src = '{"rowHeight": "$OptionsTableRowHeight", "rect": "$OptionsDividerRect"}'
out, count = layout._row_height(lambda s: (s, 0))(src)
assert count == 1
assert json.loads(out) == {"rowHeight": 180, "rect": {"x": 0, "y": 150}}

page, _ = layout._custom_page('"name": "VideoOptionsPanel", "name": "OptionsTable"')
page = json.loads(re.sub(r",\s*([}\]])", r"\1", page))
def walk(node):
    if isinstance(node, dict):
        yield node
        for value in node.values():
            yield from walk(value)
    elif isinstance(node, list):
        for value in node:
            yield from walk(value)
divider = next(n for n in walk(page) if n.get("name") == "Divider")
assert divider["fields"]["rect"] == {"x": 0, "y": 150}
print("PASS divider scope and custom title offset")
