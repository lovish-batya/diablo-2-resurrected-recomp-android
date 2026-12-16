"""Grouped Custom page geometry, platform variants and controller order."""
import importlib
import itertools
import json
import os
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools'))
import touch_layout as layout

src = (root / 'host/dm_custom.c').read_text()
nav_src = re.search(r'k_nav_keys\[\]\s*=\s*\{(.*?)\};', src, re.S)[1]
original = '"name": "VideoOptionsPanel", "name": "OptionsTable"'

for voice, android, mac in itertools.product((False, True), repeat=3):
    for key, enabled in (('MOVIE_FFMPEG', voice), ('DM_OVERLAY_NO_ICLOUD', android),
                         ('DM_OVERLAY_MAC', mac)):
        if enabled:
            os.environ[key] = '1'
        else:
            os.environ.pop(key, None)
    os.environ['DM_CUSTOM_TEST_ROWS'] = '2'
    layout = importlib.reload(layout)
    nav = re.sub(r'#if VOICE_ROW\n(.*?)#endif\n',
                 (lambda m: m[1]) if voice else '', nav_src, flags=re.S)
    nav = re.sub(r'#if CUSTOM_FSR_PROBE\n(.*?)#endif\n', '', nav, flags=re.S)
    keys = re.findall(r'"([a-z_0-9]+)"', nav)
    if layout._CUSTOM_CHOICE_UI:
        assert keys[:-4] == list(layout._CUSTOM_NAV[:-4])
        assert re.findall(r'"([a-z_0-9]+)"', re.search(
            r'graphics\[\]\s*=\s*\{(.*?)\}', src, re.S)[1]) == list(layout._CUSTOM_NAV[-4:])
    else:
        assert keys == list(layout._CUSTOM_NAV)
    page = json.loads(re.sub(r',\s*([}\]])', r'\1', layout._custom_page(original)[0]))
    scroll = next(n for n in page['children'] if n['name'] == 'ScrollView')
    container = next(n for n in scroll['children'] if n['name'] == 'TouchCustomRows')
    children = container['children']
    names = [n['name'] for n in children]
    assert len(names) == len(set(names))
    nodes = {n['name']: n for n in children}
    assert 'cam' in layout._CUSTOM_HIDDEN and 'cam' not in layout._CUSTOM_NAV
    assert 'TouchCustom_cam' not in nodes and 'TouchCustom_cam_Text' not in nodes
    if layout._CUSTOM_CHOICE_UI:
        assert all('TouchCustomSection' + group in nodes for group, _ in layout._CUSTOM_GROUPS)
        assert layout.pad_custom_page(original) == layout._custom_page(original)[0]
        continue  # Category/choice geometry is covered by its dedicated contracts.
    expected_order = []
    last_end = layout._CUSTOM_TITLE_H
    for group, keys in layout._CUSTOM_GROUPS:
        heading = nodes['TouchCustomGroup' + group]
        assert heading['type'] == 'TextBoxWidget'
        assert heading['fields']['text'] == '@dmCustomGroup' + group
        assert heading['fields']['style'] == '$StyleSettingsTitle'
        assert 'onClickMessage' not in heading['fields']
        rect = heading['fields']['rect']
        assert rect['y'] == last_end
        last_end = rect['y'] + rect['height']
        expected_order.append(heading['name'])
        for key in keys:
            name = 'TouchCustom_' + key + '_Text'
            if key in layout._CUSTOM_HIDDEN:
                assert name not in nodes
                continue
            expected_order.append(name)
            rect = nodes[name]['fields']['rect']
            assert rect['y'] == last_end
            last_end += layout._CUSTOM_ROW_H[layout._CUSTOM_INDEX[key]]
            assert rect['height'] == layout._CUSTOM_ROW_H[layout._CUSTOM_INDEX[key]]
            if key != 'lang':
                assert nodes['TouchCustom_' + key]['type'] == 'ToggleButtonWidget'
    assert [name for name in names if name in expected_order] == expected_order
    for i in range(2):
        rect = nodes['TouchCustomTest%d_Text' % i]['fields']['rect']
        assert rect['y'] == last_end
        last_end += rect['height']
    assert container['fields']['rect']['height'] == last_end
    assert layout.PRESENT['controller/console/videooptionspanelhd.json'] is layout._custom_page
    assert layout.pad_custom_page(original) == layout._custom_page(original)[0]

print('PASS grouped Custom layout: 8 platform/voice variants, row geometry and controller order')
