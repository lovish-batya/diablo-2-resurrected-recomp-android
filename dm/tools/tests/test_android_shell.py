#!/usr/bin/env python3
"""#243：安卓导入包工具的 --shell。给了发布页同一版本的壳 zip，就用里面这个平台预编的着色器翻译工具与贴图解排布库，不再要求 .NET SDK 与 clang；
壳的产物代号与源码不一致时停下；壳里没有这个平台的翻译工具时照旧要 .NET。不碰游戏文件。运行：python3 dm/tools/tests/test_android_shell.py
| #243: --shell in the Android pack tool. With the shell zip of the same release, this platform's prebuilt shader translator inside it
and texture deswizzle library are used, and neither the .NET SDK nor clang is required; a shell whose product code differs from the source stops the tool; a shell without a
translator / library for this platform still needs .NET / clang. No game files are needed. Run: python3 dm/tools/tests/test_android_shell.py"""
import os
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest import mock
import warnings
import zipfile

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import d2rm_android as tool  # noqa: E402
import d2rm_common as d2rm_pack  # noqa: E402
import android_tools_bundle as bundle  # noqa: E402


def make_shell(path, product, with_xlate=True, with_dsw=True):
    """一个最小的壳 zip：Payload 里一个 App（manifest、shell_info），可选 Tools/dmsh_xlate/<本平台>/ 与 Tools/deswizzle/<本平台>/
    | A minimal shell zip: one App in Payload (manifest, shell_info), optionally Tools/dmsh_xlate/<this platform>/ and Tools/deswizzle/<this platform>/"""
    with zipfile.ZipFile(path, "w") as z:
        z.writestr("Payload/DmIOS.app/DmIOS", b"exe")
        z.writestr("Payload/DmIOS.app/dm/shell_manifest.txt", "dm/shell_info.txt\n")
        z.writestr("Payload/DmIOS.app/dm/shell_info.txt", "PRODUCT=%s\nKIND=ios\n" % product)
        if with_xlate:
            exe = "dmsh_xlate.exe" if d2rm_pack.plat().startswith("win-") else "dmsh_xlate"
            z.writestr(d2rm_pack.XLATE_IN_SHELL + d2rm_pack.plat() + "/" + exe, b"prebuilt translator")
        if with_dsw:
            lib = "deswizzle.dll" if os.name == "nt" else "deswizzle.dylib" if sys.platform == "darwin" else "deswizzle.so"
            z.writestr("Tools/deswizzle/" + d2rm_pack.plat() + "/" + lib, b"prebuilt library")


class AndroidShellTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.shell = os.path.join(self.tmp.name, "shell.zip")
        self.game = os.path.join(self.tmp.name, "game")
        for f in ("ExeFS/main", "ExeFS/sdk", "RomFS/data/build_manifest.psv"):
            p = os.path.join(self.game, f); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, "w").close()
        self.saved = (os.environ.pop("DM_XLATE_PREBUILT", None), shutil.which, os.environ.pop("DM_DESWIZZLE_LIB", None), os.environ.get("DM_ROOT"))
        os.environ["DM_ROOT"] = self.tmp.name
        d2rm_pack.ROOT = self.tmp.name

    def tearDown(self):
        prebuilt, which, dsw, root = self.saved
        if prebuilt is not None:
            os.environ["DM_XLATE_PREBUILT"] = prebuilt
        os.environ.pop("DM_DESWIZZLE_LIB", None)
        if dsw is not None:
            os.environ["DM_DESWIZZLE_LIB"] = dsw
        if root is None: os.environ.pop("DM_ROOT", None)
        else: os.environ["DM_ROOT"] = root
        shutil.which = which
        self.tmp.cleanup()

    def env_failure(self, z):
        """check_env 的报错文字（本机既没有 dotnet 也没有 clang 时）；全都齐了返回空串 | check_env's failure text (with neither dotnet nor clang on the machine); empty when nothing is missing"""
        real = self.saved[1]
        shutil.which = lambda name, *a, **k: None if name in ("dotnet", "clang") else real(name, *a, **k)
        home = os.environ.get("HOME"); os.environ["HOME"] = self.tmp.name
        try:
            tool.check_env(self.game, z)
            return ""
        except SystemExit as e:
            return str(e.code)
        finally:
            if home is not None: os.environ["HOME"] = home

    def test_mismatched_product_stops(self):
        make_shell(self.shell, "3.3.94012-r00")
        with self.assertRaises(SystemExit) as e:
            tool.open_shell_tools(self.shell, "3.3.94012-r45")
        self.assertIn("3.3.94012-r00", str(e.exception.code))

    def test_missing_shell_file_stops(self):
        with self.assertRaises(SystemExit):
            tool.open_shell_tools(os.path.join(self.tmp.name, "nope.zip"), "3.3.94012-r45")

    def test_matching_shell_with_translator_needs_no_dotnet(self):
        make_shell(self.shell, "3.3.94012-r45")
        z = tool.open_shell_tools(self.shell, "3.3.94012-r45")
        self.assertTrue(d2rm_pack.xlate_prebuilt(z))
        self.assertNotIn(".NET SDK", self.env_failure(z))

    def test_shell_without_translator_still_needs_dotnet(self):
        make_shell(self.shell, "3.3.94012-r45", with_xlate=False)
        z = tool.open_shell_tools(self.shell, "3.3.94012-r45")
        self.assertFalse(d2rm_pack.xlate_prebuilt(z))
        self.assertIn(".NET SDK", self.env_failure(z))

    def test_no_shell_needs_dotnet(self):
        self.assertIn(".NET SDK", self.env_failure(None))

    def test_prebuilt_env_needs_no_dotnet(self):
        os.environ["DM_XLATE_PREBUILT"] = self.tmp.name
        try:
            self.assertNotIn(".NET SDK", self.env_failure(None))
        finally:
            os.environ.pop("DM_XLATE_PREBUILT", None)

    def test_shell_with_both_tools_needs_neither(self):
        make_shell(self.shell, "3.3.94012-r45")
        z = tool.open_shell_tools(self.shell, "3.3.94012-r45")
        text = self.env_failure(z)
        self.assertNotIn(".NET SDK", text)
        self.assertNotIn("clang", text)
        self.assertTrue(os.path.isfile(os.environ.get("DM_DESWIZZLE_LIB", "")))

    def test_shell_without_library_needs_clang(self):
        make_shell(self.shell, "3.3.94012-r45", with_dsw=False)
        z = tool.open_shell_tools(self.shell, "3.3.94012-r45")
        self.assertIn("clang", self.env_failure(z))

    def test_no_shell_needs_clang(self):
        self.assertIn("clang", self.env_failure(None))

    def test_library_env_needs_no_clang(self):
        os.environ["DM_DESWIZZLE_LIB"] = os.path.join(self.tmp.name, "lib")
        self.assertNotIn("clang", self.env_failure(None))

    def test_translator_is_placed_from_the_shell(self):
        make_shell(self.shell, "3.3.94012-r45")
        z = tool.open_shell_tools(self.shell, "3.3.94012-r45")
        xl = os.path.join(self.tmp.name, "dmsh_xlate")
        self.assertTrue(d2rm_pack.place_xlate(xl, z))
        self.assertTrue(d2rm_pack.xlate_ready(xl, z))

    def test_legacy_shell_rejects_unsafe_translator_paths(self):
        prefix = d2rm_pack.XLATE_IN_SHELL + d2rm_pack.plat() + "/"
        for suffix in ("../outside", "nested/../../outside", r"..\outside"):
            with self.subTest(suffix=suffix):
                make_shell(self.shell, "3.3.94012-r45")
                with zipfile.ZipFile(self.shell, "a") as archive:
                    archive.writestr(prefix + suffix, b"unsafe")
                with self.assertRaisesRegex(SystemExit, "unsafe translator entry"):
                    tool.open_shell_tools(self.shell, "3.3.94012-r45")
                self.assertFalse((Path(self.tmp.name) / "outside").exists())

    def test_legacy_shell_rejects_duplicate_translator_entries(self):
        make_shell(self.shell, "3.3.94012-r45")
        name = d2rm_pack.XLATE_IN_SHELL + d2rm_pack.plat() + "/"
        name += "dmsh_xlate.exe" if d2rm_pack.plat().startswith("win-") else "dmsh_xlate"
        with warnings.catch_warnings(), zipfile.ZipFile(self.shell, "a") as archive:
            warnings.simplefilter("ignore", UserWarning)
            archive.writestr(name, b"duplicate")
        with self.assertRaisesRegex(SystemExit, "duplicate translator entry"):
            tool.open_shell_tools(self.shell, "3.3.94012-r45")

    def make_android_bundle(self):
        root = Path(self.tmp.name)
        mac, win = root / "mac-translator", root / "win-translator"
        sources = b"".join((bundle.DM / "gfx/tools/dmsh_xlate" / name).read_bytes()
                           for name in ("Program.cs", "dmsh_xlate.csproj"))
        mac.write_bytes(b"mac translator" + sources)
        win.write_bytes(b"windows translator" + sources)
        dsw = root / "deswizzle"
        for platform_name, filename in (("macos-arm64", "deswizzle.dylib"), ("win-x64", "deswizzle.dll")):
            path = dsw / platform_name / filename
            path.parent.mkdir(parents=True)
            path.write_bytes(b"deswizzle")
        translator, source = bundle.source_ids()
        (dsw / "source.sha256").write_text(source)
        with mock.patch.object(bundle.sys, "platform", "darwin"), \
             mock.patch.object(bundle.platform, "machine", return_value="arm64"), \
             mock.patch.object(bundle, "check_translator") as check:
            bundle.package(self.shell, mac, win, dsw)
        check.assert_called_once_with(mac, translator)
        return (bundle.DM / "PRODUCT").read_text().splitlines()[0].strip(), translator

    def test_android_bundle_can_supply_tools_without_ios_payload(self):
        product, source = self.make_android_bundle()
        host = "win-x64" if os.name == "nt" else "macos-arm64"
        host_os = "win32" if os.name == "nt" else "darwin"
        with mock.patch.object(d2rm_pack, "plat", return_value=host), \
             mock.patch.object(sys, "platform", host_os), tool.open_shell_tools(self.shell, product) as archive:
            self.assertEqual(archive.android_translator_source, source)
            self.assertTrue(d2rm_pack.xlate_prebuilt(archive))
            self.assertTrue(d2rm_pack.place_deswizzle(archive))
            self.assertTrue(d2rm_pack.place_xlate(os.path.join(self.tmp.name, "xlate"), archive))

    def test_android_bundle_rejects_wrong_product_and_changed_content(self):
        product, _ = self.make_android_bundle()
        with self.assertRaisesRegex(SystemExit, "product or format mismatch"):
            tool.open_shell_tools(self.shell, "wrong-product")
        with zipfile.ZipFile(self.shell) as archive:
            files = {name: archive.read(name) for name in archive.namelist()}
        key = "Tools/dmsh_xlate/win-x64/dmsh_xlate.exe"
        files[key] = b"changed"
        os.unlink(self.shell)
        with zipfile.ZipFile(self.shell, "w") as archive:
            for name, value in files.items():
                archive.writestr(name, value)
        with self.assertRaisesRegex(SystemExit, "digest mismatch"):
            tool.open_shell_tools(self.shell, product)

    def test_android_bundle_rejects_extra_or_missing_entries(self):
        product, _ = self.make_android_bundle()
        with zipfile.ZipFile(self.shell) as archive:
            files = {name: archive.read(name) for name in archive.namelist()}
        for name in ("Tools/../outside", "Tools/deswizzle/win-x64/deswizzle.dll"):
            with self.subTest(name=name):
                changed = dict(files)
                if name.startswith("Tools/.."):
                    changed[name] = b"unexpected"
                else:
                    del changed[name]
                os.unlink(self.shell)
                with zipfile.ZipFile(self.shell, "w") as archive:
                    for entry, value in changed.items():
                        archive.writestr(entry, value)
                with self.assertRaisesRegex(SystemExit, "Unexpected, duplicate, or missing"):
                    tool.open_shell_tools(self.shell, product)

    def test_android_bundle_rejects_duplicate_entries_and_wrong_source(self):
        product, _ = self.make_android_bundle()
        with zipfile.ZipFile(self.shell) as archive:
            files = {name: archive.read(name) for name in archive.namelist()}
        metadata = json.loads(files[bundle.METADATA])
        metadata["translator_source"] = "wrong"
        files[bundle.METADATA] = json.dumps(metadata)
        os.unlink(self.shell)
        with zipfile.ZipFile(self.shell, "w") as archive:
            for name, value in files.items():
                archive.writestr(name, value)
        with self.assertRaisesRegex(SystemExit, "source fingerprint mismatch"):
            tool.open_shell_tools(self.shell, product)
        with warnings.catch_warnings(), zipfile.ZipFile(self.shell, "a") as archive:
            warnings.simplefilter("ignore", UserWarning)
            archive.writestr(bundle.METADATA, files[bundle.METADATA])
        with self.assertRaisesRegex(SystemExit, "Unexpected, duplicate, or missing"):
            tool.open_shell_tools(self.shell, product)

    def test_bundle_producer_rejects_incompatible_inputs_and_preserves_output(self):
        self.make_android_bundle()
        root = Path(self.tmp.name)
        mac, win, dsw = root / "mac-translator", root / "win-translator", root / "deswizzle"
        original = Path(self.shell).read_bytes()
        with mock.patch.object(bundle.sys, "platform", "darwin"), \
             mock.patch.object(bundle.platform, "machine", return_value="arm64"), \
             mock.patch.object(bundle, "check_translator"):
            with self.assertRaises(FileExistsError):
                bundle.package(self.shell, mac, win, dsw)
            self.assertEqual(Path(self.shell).read_bytes(), original)
            win.write_bytes(b"translator from a different source")
            output = root / "rejected.zip"
            with self.assertRaisesRegex(ValueError, "does not embed the current source"):
                bundle.package(output, mac, win, dsw)
            self.assertFalse(output.exists())
            win.write_bytes(mac.read_bytes() + b"/Users/example/build")
            with self.assertRaisesRegex(ValueError, "local build path"):
                bundle.package(output, mac, win, dsw)
            self.assertFalse(output.exists())

    def test_translator_source_is_checked_before_use(self):
        with mock.patch.object(bundle.subprocess, "run") as run:
            run.return_value.returncode = 0
            run.return_value.stdout = b"expected\n"
            bundle.check_translator("tool", "expected")
            run.return_value.stdout = b"wrong\n"
            with self.assertRaisesRegex(ValueError, "does not match"):
                bundle.check_translator("tool", "expected")


if __name__ == "__main__":
    unittest.main()
