#!/usr/bin/env python3
"""测试隔离的安卓壳 APK 构建。 | Test isolated Android shell APK builds."""
import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest import mock
import zipfile


SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "shell_apk.py"
spec = importlib.util.spec_from_file_location("shell_apk", SCRIPT)
shell_apk = importlib.util.module_from_spec(spec)
spec.loader.exec_module(shell_apk)


class ShellApkTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)

    def test_release_signing_settings_are_read_and_validated(self):
        keystore = self.root / "release.p12"
        keystore.write_bytes(b"x")
        env = self.root / "release.env"
        env.write_text("# comment\nexport DM_ANDROID_KEYSTORE='%s'\nDM_ANDROID_KEY_ALIAS=dm\nDM_ANDROID_KEY_PASS=secret\n" % keystore)
        settings = shell_apk.read_release_env(env)
        self.assertEqual(settings["DM_ANDROID_KEY_ALIAS"], "dm")
        self.assertEqual(settings["DM_ANDROID_KEYSTORE"], str(keystore))
        env.write_text("DM_ANDROID_KEYSTORE=%s\nDM_ANDROID_KEY_ALIAS=dm\n" % keystore)
        with self.assertRaisesRegex(ValueError, "DM_ANDROID_KEY_PASS"):
            shell_apk.read_release_env(env)
        env.write_text("DM_ANDROID_KEYSTORE=%s/missing.p12\nDM_ANDROID_KEY_ALIAS=dm\nDM_ANDROID_KEY_PASS=x\n" % self.root)
        with self.assertRaisesRegex(ValueError, "keystore not found"):
            shell_apk.read_release_env(env)

    def test_copy_source_includes_worktree_and_rejects_generated_headers(self):
        source = self.root / "source"
        target = self.root / "target"
        file = source / "dm" / "android" / "example.txt"
        file.parent.mkdir(parents=True)
        file.write_text("local changes")
        git = subprocess.CompletedProcess([], 0, b"dm/android/example.txt\0")
        with mock.patch.object(shell_apk.subprocess, "run", return_value=git):
            shell_apk.copy_source(source, target)
        self.assertEqual((target / "dm/android/example.txt").read_text(), "local changes")
        generated = source / "dm/host/dm_hud_exp.h"
        generated.parent.mkdir()
        generated.write_text("generated")
        git.stdout = b"dm/host/dm_hud_exp.h\0"
        with mock.patch.object(shell_apk.subprocess, "run", return_value=git):
            with self.assertRaisesRegex(ValueError, "shadow"):
                shell_apk.copy_source(source, self.root / "other")

    def test_apk_rejects_derived_data_and_unexpected_assets(self):
        derived = self.root / "derived.tsv"
        derived.write_text("".join(
            "VTROW\t1\t2\t3\t4\t5\t6\tgame-key-%03d\tgame-icon-%03d\n" % (i, i)
            for i in range(60)
        ))
        apk = self.root / "test.apk"

        def make_apk(library, extra=None):
            with zipfile.ZipFile(apk, "w") as archive:
                archive.writestr("lib/arm64-v8a/libdm.so", library)
                if extra:
                    archive.writestr(extra, b"content")

        missing = subprocess.CompletedProcess([], 1)
        with mock.patch.object(shell_apk.subprocess, "run", return_value=missing):
            make_apk(b"clean binary")
            shell_apk.check_apk(apk, derived, self.root)
            make_apk(b"binary with game-key-000")
            with self.assertRaisesRegex(ValueError, "game-derived"):
                shell_apk.check_apk(apk, derived, self.root)
            make_apk(b"clean binary", "assets/game.data")
            with self.assertRaisesRegex(ValueError, "game content"):
                shell_apk.check_apk(apk, derived, self.root)

    def test_apk_allows_only_the_device_tool_assets_and_checks_the_script_archive(self):
        derived = self.root / "derived.tsv"
        derived.write_text("".join(
            "VTROW\t1\t2\t3\t4\t5\t6\tgame-key-%03d\tgame-icon-%03d\n" % (i, i)
            for i in range(60)
        ))
        apk = self.root / "tools.apk"

        def scripts(*names):
            import io
            buffer = io.BytesIO()
            with zipfile.ZipFile(buffer, "w") as inner:
                for name in names:
                    inner.writestr(name, b"x")
            return buffer.getvalue()

        def make_apk(assets):
            with zipfile.ZipFile(apk, "w") as archive:
                archive.writestr("lib/arm64-v8a/libdm.so", b"clean binary")
                for name, content in assets.items():
                    archive.writestr(name, content)

        missing = subprocess.CompletedProcess([], 1)
        with mock.patch.object(shell_apk.subprocess, "run", return_value=missing):
            make_apk({"assets/stdlib.zip": scripts("os.py"), "assets/mappings.json": b"{}",
                      "assets/dm-src.zip": scripts("dm/tools/d2rm_android.py", "dm/shared/overlay_contract.py")})
            shell_apk.check_apk(apk, derived, self.root)
            make_apk({"assets/stdlib.zip": b"not a zip"})
            with self.assertRaisesRegex(ValueError, "not a valid archive"):
                shell_apk.check_apk(apk, derived, self.root)
            make_apk({"assets/other.bin": b"x"})
            with self.assertRaisesRegex(ValueError, "game content"):
                shell_apk.check_apk(apk, derived, self.root)
            make_apk({"assets/dm-src.zip": scripts("dm/tools/x.py", "dm/overlay/00-00000007.data")})
            with self.assertRaisesRegex(ValueError, "dm-src.zip"):
                shell_apk.check_apk(apk, derived, self.root)
            make_apk({"assets/dm-src.zip": scripts("dm/overlay_variants/item_notes/a.png")})
            with self.assertRaisesRegex(ValueError, "dm-src.zip"):
                shell_apk.check_apk(apk, derived, self.root)

    def test_tracked_private_annotation_is_rejected(self):
        for path in (b"dm/tools/annot/oldnames.tsv\0", b"dm/tools/annot/comments.tsv\0"):
            with self.subTest(path=path):
                git = subprocess.CompletedProcess([], 0, path)
                with mock.patch.object(shell_apk.subprocess, "run", return_value=git):
                    with self.assertRaisesRegex(ValueError, "Private annotation"):
                        shell_apk.copy_source(self.root, self.root / "target")

    def test_missing_manifest_fails_before_creating_workspace(self):
        workspace = self.root / "workspace"
        with self.assertRaisesRegex(ValueError, "manifest"):
            shell_apk.build(self.root, self.root / "missing", workspace, "gradle")
        self.assertFalse(workspace.exists())

    def test_application_id_is_passed_to_gradle_only_when_given(self):
        romfs = self.root / "romfs"
        (romfs / "data").mkdir(parents=True)
        (romfs / "data" / "build_manifest.psv").write_text("manifest")
        for application_id in (None, "org.example.sidebyside"):
            commands = []

            def fake_run(args, **kwargs):
                commands.append(list(map(str, args)))
                if kwargs.get("stdout"):
                    kwargs["stdout"].write(b"x")

            workspace = self.root / ("ws-%s" % (application_id or "default"))
            with mock.patch.object(shell_apk, "run", side_effect=fake_run), \
                 mock.patch.object(shell_apk, "copy_source"), \
                 mock.patch.object(shell_apk, "check_apk"), \
                 mock.patch.object(shell_apk.shutil, "copy2"):
                shell_apk.build(self.root, romfs, workspace, "gradle", application_id=application_id)
            gradle = next(c for c in commands if c[0] == "gradle")
            ids = [a for a in gradle if a.startswith("-PdmAppId=")]
            self.assertEqual(ids, [] if application_id is None else ["-PdmAppId=" + application_id])

    def test_old_python_fails_before_creating_workspace(self):
        workspace = self.root / "workspace"
        with mock.patch.object(shell_apk.sys, "version_info", (3, 9)):
            with self.assertRaisesRegex(ValueError, "Python 3.10"):
                shell_apk.build(self.root, self.root, workspace, "gradle")
        self.assertFalse(workspace.exists())


if __name__ == "__main__":
    unittest.main()
