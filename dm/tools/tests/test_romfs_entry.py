import hashlib
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from romfs_entry import read_entry


class RomfsEntryTest(unittest.TestCase):
    def test_reads_raw_and_compressed_entries_and_checks_digest(self):
        data = b'private resource fixture'
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'data').mkdir()
            for kind, raw in [('n', data), ('z', zlib.compress(data))]:
                with self.subTest(kind=kind):
                    (root / 'data/00-00000000.data').write_bytes(b'prefix' + raw)
                    key = bytearray(16)
                    key[11:16] = (6).to_bytes(5, 'big')
                    fields = ['', '', '', '', hashlib.md5(data).hexdigest(), '',
                              key.hex(), str(len(raw)), kind, 'fixture']
                    self.assertEqual(read_entry(root, fields), data)
                    fields[4] = '0' * 32
                    with self.assertRaises(AssertionError):
                        read_entry(root, fields)

    def test_reads_mixed_chunked_entry(self):
        blocks = [b'Nfirst ', b'Z' + zlib.compress(b'second')]
        header = bytearray(12 + 24 * len(blocks))
        struct.pack_into('>I', header, 4, len(header))
        header[9:12] = len(blocks).to_bytes(3, 'big')
        for index, block in enumerate(blocks):
            struct.pack_into('>II', header, 12 + index * 24, len(block), 0)
        raw = bytes(header) + b''.join(blocks)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'data').mkdir()
            (root / 'data/00-00000000.data').write_bytes(raw)
            fields = ['', '', '', '', hashlib.md5(b'first second').hexdigest(), '',
                      bytes(16).hex(), str(len(raw)), 'chunked', 'fixture']
            self.assertEqual(read_entry(root, fields), b'first second')


if __name__ == '__main__':
    unittest.main()
