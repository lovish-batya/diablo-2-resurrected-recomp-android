"""Read and validate one resource entry from a user's extracted RomFS."""
import hashlib
import os
import struct
import zlib


def read_entry(romfs, fields):
    ek = bytes.fromhex(fields[6]); raw_len = int(fields[7])
    with open(os.path.join(romfs, 'data', '%02d-%08d.data' % (ek[9], ek[10])), 'rb') as stream:
        stream.seek(int.from_bytes(ek[11:16], 'big')); raw = stream.read(raw_len)
    if fields[8] == 'z': data = zlib.decompress(raw)
    elif fields[8] == 'n': data = raw
    else:
        hs = struct.unpack('>I', raw[4:8])[0]; pos = hs; data = b''
        for i in range(int.from_bytes(raw[9:12], 'big')):
            size, _ = struct.unpack('>II', raw[12 + i * 24:20 + i * 24])
            block = raw[pos:pos + size]; data += block[1:] if block[:1] == b'N' else zlib.decompress(block[1:]); pos += size
    assert hashlib.md5(data).hexdigest() == fields[4], fields[9]
    return data
