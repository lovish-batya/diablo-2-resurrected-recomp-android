#!/usr/bin/env python3
"""测试游戏包提取校验。 | Test game package extraction validation."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import extract_game


class ExtractionTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name) / "path with spaces"
        self.root.mkdir()

    def test_ticket_types_and_truncation(self):
        ticket = bytearray(0x140 + 0x170)
        ticket[:4] = (0x10001).to_bytes(4, "little")
        ticket[0x140 + 0x40:0x140 + 0x50] = bytes(range(16))
        ticket[0x140 + 0x160:0x140 + 0x170] = bytes(range(16, 32))
        self.assertEqual(extract_game.ticket_key(ticket), (bytes(range(16, 32)).hex(), bytes(range(16)).hex()))
        ticket[0x140 + 0x141] = 1
        self.assertIsNone(extract_game.ticket_key(ticket))
        with self.assertRaisesRegex(ValueError, "Truncated"):
            extract_game.ticket_key(ticket[:10])

    def test_extraction_selects_supported_update_and_preserves_input(self):
        base = self.root / "base.nsp"
        keys = self.root / "prod.keys"
        base.write_bytes(b"package")
        keys.write_bytes(b"key material")
        workspace, output = self.root / "work", self.root / "output"
        main_hash = next(iter(extract_game.SUPPORTED))

        def fake_hactool(args, **kwargs):
            private_keys = Path(args[args.index("-k") + 1])
            self.assertNotEqual(private_keys, keys.resolve())
            self.assertEqual(private_keys.read_bytes(), b"key material")
            for arg in args:
                if arg.startswith("--outdir="):
                    folder = Path(arg.split("=", 1)[1])
                    (folder / "base.nca").touch()
                    (folder / "update.nca").touch()
                if arg.startswith("--exefsdir="):
                    folder = Path(arg.split("=", 1)[1])
                    folder.mkdir(parents=True)
                    for name in ("main", "sdk", "subsdk0"):
                        (folder / name).write_bytes(name.encode())
                if arg.startswith("--romfsdir="):
                    folder = Path(arg.split("=", 1)[1]) / "data"
                    folder.mkdir(parents=True)
                    (folder / "build_manifest.psv").touch()
            name = Path(args[-1]).name
            text = b"Content Type: Program\nTitle ID: 0100726014352000\n"
            if name == "update.nca":
                text += b"BKTR\n"
            return subprocess.CompletedProcess(args, 0, stdout=text)

        def fake_digest(path):
            return main_hash if path.name == "main" else extract_game.MODULES[path.name]

        with mock.patch.object(extract_game.subprocess, "run", side_effect=fake_hactool), \
             mock.patch.object(extract_game, "digest", side_effect=fake_digest), \
             mock.patch.object(extract_game.Path, "home", return_value=self.root):
            extract_game.extract([base], keys, output, workspace, "hactool")
        self.assertTrue((output / "RomFS/data/build_manifest.psv").exists())
        self.assertEqual(keys.read_bytes(), b"key material")
        self.assertFalse(any(workspace.glob("keys-*")))

    def test_hactool_failure_never_exposes_key_output(self):
        package, keys = self.root / "base.nsp", self.root / "prod.keys"
        package.touch()
        keys.touch()
        failure = subprocess.CompletedProcess([], 1, stdout=b"secret key value")
        with mock.patch.object(extract_game.subprocess, "run", return_value=failure), \
             mock.patch.object(extract_game.Path, "home", return_value=self.root):
            with self.assertRaises(RuntimeError) as error:
                extract_game.extract([package], keys, self.root / "out", self.root / "work", "hactool")
        self.assertNotIn("secret", str(error.exception))
        self.assertFalse(any((self.root / "work").glob("keys-*")))

    def test_malformed_master_kek_sources_are_dropped_and_other_lines_kept(self):
        good = "00" * 16
        data = ("header_key = " + "11" * 32 + "\r\n"
                "master_kek_source_05 = " + good + "\n"
                "master_kek_source_06 = " + "22" * 17 + "\n"
                "mariko_master_kek_source_0a=" + "33" * 17 + "\r\n"
                "mariko_master_kek_source_0b = " + good + "\n"
                "master_key_00 = " + "44" * 16 + "\n"
                "master_kek_source_zz = " + "55" * 17 + "\n"
                "not a key line\n").encode()
        result = extract_game.normalize_keys(data)
        self.assertEqual(result, ("header_key = " + "11" * 32 + "\r\n"
                                  "master_kek_source_05 = " + good + "\n"
                                  "mariko_master_kek_source_0b = " + good + "\n"
                                  "master_key_00 = " + "44" * 16 + "\n"
                                  "master_kek_source_zz = " + "55" * 17 + "\n"
                                  "not a key line\n").encode())
        self.assertEqual(extract_game.normalize_keys(b""), b"")
        self.assertEqual(extract_game.normalize_keys(b"key material"), b"key material")

    def test_staged_key_copy_is_normalized_and_source_is_unchanged(self):
        package, keys = self.root / "base.nsp", self.root / "prod.keys"
        package.touch()
        original = ("master_key_00 = " + "44" * 16 + "\nmaster_kek_source_06 = " + "22" * 17 + "\n").encode()
        keys.write_bytes(original)
        seen = []

        def fake_hactool(args, **kwargs):
            seen.append(Path(args[args.index("-k") + 1]).read_bytes())
            return subprocess.CompletedProcess(args, 1, stdout=b"")

        with mock.patch.object(extract_game.subprocess, "run", side_effect=fake_hactool):
            with self.assertRaises(RuntimeError):
                extract_game.extract([package], keys, self.root / "out", self.root / "work", "hactool",
                                     use_default_title_keys=False)
        self.assertEqual(seen, [("master_key_00 = " + "44" * 16 + "\n").encode()])
        self.assertEqual(keys.read_bytes(), original)

    def test_oversized_key_file_is_rejected(self):
        package, keys = self.root / "base.nsp", self.root / "prod.keys"
        package.touch()
        keys.write_bytes(b"a" * (extract_game.KEY_LIMIT + 1))
        with self.assertRaisesRegex(ValueError, "too large"):
            extract_game.extract([package], keys, self.root / "out", self.root / "work", "hactool",
                                 use_default_title_keys=False)
        self.assertFalse(any((self.root / "work").glob("keys-*")))

    def test_key_diagnostic_reports_name_without_value(self):
        keys = self.root / "prod.keys"
        keys.write_text("bad_entry = 11223344\n")
        hint = extract_game.key_error_hint(b"Key (11223344) must be 16 bytes", keys)
        self.assertIn("bad_entry", hint)
        self.assertNotIn("11223344", hint)

    def test_selected_title_keys_override_default_and_are_removed_after_failure(self):
        package, keys = self.root / "base.nsp", self.root / "prod.keys"
        selected = self.root / "selected.keys"
        default = self.root / ".switch" / "title.keys"
        package.touch()
        keys.touch()
        selected.write_bytes(b"selected title key\n")
        default.parent.mkdir()
        default.write_bytes(b"default title key\n")
        workspace = self.root / "work"

        def fake_hactool(args, **kwargs):
            staged = Path(args[args.index("-k") + 1]).parent / "title.keys"
            self.assertEqual(staged.read_bytes(), b"selected title key\n")
            return subprocess.CompletedProcess(args, 1, stdout=b"selected title key")

        with mock.patch.object(extract_game.subprocess, "run", side_effect=fake_hactool), \
             mock.patch.object(extract_game.Path, "home", return_value=self.root):
            with self.assertRaises(RuntimeError) as error:
                extract_game.extract([package], keys, self.root / "out", workspace, "hactool",
                                     title_keys=selected)
        self.assertNotIn("selected title key", str(error.exception))
        self.assertEqual(selected.read_bytes(), b"selected title key\n")
        self.assertFalse(any(workspace.glob("keys-*")))

    def test_default_title_keys_can_be_disabled(self):
        package, keys = self.root / "base.nsp", self.root / "prod.keys"
        default = self.root / ".switch" / "title.keys"
        package.touch()
        keys.touch()
        default.parent.mkdir()
        default.write_bytes(b"default title key\n")

        def fake_hactool(args, **kwargs):
            staged = Path(args[args.index("-k") + 1]).parent / "title.keys"
            self.assertEqual(staged.read_bytes(), b"")
            return subprocess.CompletedProcess(args, 1, stdout=b"")

        with mock.patch.object(extract_game.subprocess, "run", side_effect=fake_hactool), \
             mock.patch.object(extract_game.Path, "home", return_value=self.root):
            with self.assertRaises(RuntimeError):
                extract_game.extract([package], keys, self.root / "out", self.root / "work",
                                     "hactool", use_default_title_keys=False)

    def test_default_title_keys_remain_available(self):
        package, keys = self.root / "base.nsp", self.root / "prod.keys"
        default = self.root / ".switch" / "title.keys"
        package.touch()
        keys.touch()
        default.parent.mkdir()
        default.write_bytes(b"default title key\n")

        def fake_hactool(args, **kwargs):
            staged = Path(args[args.index("-k") + 1]).parent / "title.keys"
            self.assertEqual(staged.read_bytes(), b"default title key\n")
            return subprocess.CompletedProcess(args, 1, stdout=b"")

        with mock.patch.object(extract_game.subprocess, "run", side_effect=fake_hactool), \
             mock.patch.object(extract_game.Path, "home", return_value=self.root):
            with self.assertRaises(RuntimeError):
                extract_game.extract([package], keys, self.root / "out", self.root / "work",
                                     "hactool")

    def test_missing_selected_title_keys_are_rejected_before_staging(self):
        package, keys = self.root / "base.nsp", self.root / "prod.keys"
        package.touch()
        keys.touch()
        workspace = self.root / "work"
        with self.assertRaisesRegex(ValueError, "selected title.keys"):
            extract_game.extract([package], keys, self.root / "out", workspace, "hactool",
                                 title_keys=self.root / "missing.keys")
        self.assertFalse(workspace.exists())

    def test_selected_title_keys_disappearing_does_not_fall_back(self):
        package, keys, selected = (self.root / name for name in
                                   ("base.nsp", "prod.keys", "selected.keys"))
        for path in (package, keys, selected):
            path.touch()
        workspace = self.root / "work"
        with mock.patch.object(extract_game.Path, "read_bytes", side_effect=FileNotFoundError), \
             mock.patch.object(extract_game.subprocess, "run") as hactool:
            with self.assertRaises(FileNotFoundError):
                extract_game.extract([package], keys, self.root / "out", workspace, "hactool",
                                     title_keys=selected)
        hactool.assert_not_called()
        self.assertFalse(any(workspace.glob("keys-*")))

    def test_existing_output_is_not_modified(self):
        package, keys, output = self.root / "base.nsp", self.root / "prod.keys", self.root / "out"
        package.touch()
        keys.touch()
        output.mkdir()
        (output / "keep").touch()
        with self.assertRaises(FileExistsError):
            extract_game.extract([package], keys, output, self.root / "work", "hactool")
        self.assertTrue((output / "keep").exists())


if __name__ == "__main__":
    unittest.main()
