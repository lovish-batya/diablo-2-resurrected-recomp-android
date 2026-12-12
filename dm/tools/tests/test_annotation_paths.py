import tempfile
from pathlib import Path
import sys
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import annotation_paths
import annot_strings


class AnnotationPathsTests(unittest.TestCase):
    def test_current_legacy_and_conflicting_tables(self):
        with tempfile.TemporaryDirectory() as temp:
            dm = Path(temp)
            current = dm / 'tools/annot/oldnames.tsv'
            legacy = dm / 'ios/tools/annot/oldnames.tsv'
            current.parent.mkdir(parents=True)
            legacy.parent.mkdir(parents=True)
            with mock.patch.object(annotation_paths, 'DM', dm):
                self.assertEqual(annotation_paths.table_path('oldnames.tsv'), current)
                legacy.write_text('legacy fixture', encoding='utf-8')
                self.assertEqual(annotation_paths.table_path('oldnames.tsv'), legacy)
                current.write_text('current fixture', encoding='utf-8')
                with self.assertRaisesRegex(ValueError, 'both current and legacy'):
                    annotation_paths.table_path('oldnames.tsv')
                legacy.unlink()
                self.assertEqual(annotation_paths.table_path('oldnames.tsv'), current)

    def test_annotation_reader_uses_legacy_and_current_tables(self):
        with tempfile.TemporaryDirectory() as temp:
            dm = Path(temp)
            current = dm / 'tools/annot/oldnames.tsv'
            legacy = dm / 'ios/tools/annot/oldnames.tsv'
            current.parent.mkdir(parents=True)
            legacy.parent.mkdir(parents=True)
            header = '文件\t键\t原文校验\t旧译名\n'
            with mock.patch.object(annotation_paths, 'DM', dm):
                legacy.write_text(header + 'example\tkey\t12345678\tlegacy\n', encoding='utf-8')
                self.assertEqual(annot_strings.old_rows()[0]['旧译名'], 'legacy')
                legacy.unlink()
                current.write_text(header + 'example\tkey\t12345678\tcurrent\n', encoding='utf-8')
                self.assertEqual(annot_strings.old_rows()[0]['旧译名'], 'current')


if __name__ == '__main__':
    unittest.main()
