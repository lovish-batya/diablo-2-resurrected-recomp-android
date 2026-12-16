"""Offline contract checks for upgrade identity and startup wiring."""
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(root / "dm/shared"))
import overlay_contract

android = root / "dm/android"
activity = (android / "app/src/main/java/com/lovish/d2rmobile/DmActivity.java").read_text()
service = (android / "app/src/main/java/com/lovish/d2rmobile/PrepareService.java").read_text()
gradle = (android / "app/build.gradle").read_text()
start = activity[activity.index("private void startHost()"):activity.index("private void showStartError(")]
assert start.index("RuntimeImport.generationOverlay") < start.index("ensureImported(importSource")
assert start.index("RuntimeImport.generationOverlay") < start.index("System.loadLibrary")
assert start.index("RuntimeImport.generationOverlay") < start.index("transferSaves(")
assert "store.hasRecoveryData()" in start
assert "showUpgradeRequired();" in start
assert "(result == -9 || result == -10)" in start
assert "startActivity(new Intent(this, SetupActivity.class));" in activity
assert "libraryLoaded && !upgradePrompt && PadInput.onKey(e)" in activity
assert "libraryLoaded && !upgradePrompt && PadInput.onMotion(e)" in activity
assert "PrepareSteps.create(runtime, OverlayIdentity.expected(BuildConfig.DM_OVERLAY_VARIANT))" in service
assert "generateOverlayIdentity" in gradle and "overlayInputNames" in gradle
assert "verifyPrebuiltOverlay" in gradle

with tempfile.TemporaryDirectory(prefix="dm-upgrade-identity-") as temp:
    temp = Path(temp)
    output = temp / "OverlayIdentity.java"
    subprocess.run([sys.executable, str(android / "tools/gen_overlay_identity.py"),
                    "--output", str(output)], check=True)
    generated = output.read_text(encoding="utf-8")
    for variant in ("standard", "fsr-testprobe", "dropdown-diagnostic"):
        expected = overlay_contract.source_fingerprint(root, variant)
        assert f'case "{variant}": return "{expected}";' in generated
        header = temp / (variant + ".h")
        subprocess.run([sys.executable, str(root / "dm/shared/overlay_contract.py"),
                        "--repo-root", str(root), "--variant", variant,
                        "--header", str(header)], check=True, stdout=subprocess.DEVNULL)
        assert f'#define DM_OVERLAY_SOURCE_SHA256 "{expected}"' in header.read_text()
    copied = temp / "copied-source"
    for relative in overlay_contract.SOURCE_INPUTS:
        target = copied / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / relative, target)
    original = overlay_contract.source_fingerprint(copied)
    assert original == overlay_contract.source_fingerprint(root)
    layout = copied / "dm/tools/touch_layout.py"
    with layout.open("a", encoding="utf-8") as stream:
        stream.write("\n# identity change test\n")
    assert overlay_contract.source_fingerprint(copied) != original
    script = android / "tools/gen_strings.py"
    spec = importlib.util.spec_from_file_location("gen_strings", script)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.generate(temp / "res")
    for locale in ("values", "values-zh", "values-es", "values-pt", "values-ru", "values-ko"):
        document = ET.parse(temp / "res" / locale / "strings.xml")
        values = {row.attrib["name"]: row.text for row in document.getroot()}
        for key in ("dmAndroidUpgradeTitle", "dmAndroidUpgradeMessage", "dmAndroidUpgradePrepare"):
            assert values[key], (locale, key)
print("PASS generated identity variants, preflight wiring and localized recovery text")
