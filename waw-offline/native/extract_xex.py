"""Decrypt (zero key) + expand a linker-made XEX into its memory image.  usage: extract_xex.py in.exe out.bin"""
import struct, sys
from Crypto.Cipher import AES

src, dst = sys.argv[1], sys.argv[2]
d = open(src, 'rb').read()
magic, flags, peoff, res, secoff, cnt = struct.unpack('>4sIIIII', d[:24])
assert magic == b'XEX2'
opt = {}
for i in range(cnt):
    k, v = struct.unpack('>II', d[24 + 8 * i:32 + 8 * i])
    opt[k] = v
o = opt[0x3ff]
size, enc, comp = struct.unpack('>IHH', d[o:o + 8])
file_key = d[secoff + 0x150:secoff + 0x160]
key = AES.new(bytes(16), AES.MODE_ECB).decrypt(file_key) if enc else None
data = d[peoff:]
if enc:
    data = AES.new(key, AES.MODE_CBC, bytes(16)).decrypt(data[:len(data) // 16 * 16])
print('enc', enc, 'comp', comp, 'fmt size', size)
if comp == 1:   # basic: (data size, zero size) pairs
    out = bytearray()
    pos = 0
    for i in range((size - 8) // 8):
        ds, zs = struct.unpack('>II', d[o + 8 + 8 * i:o + 16 + 8 * i])
        out += data[pos:pos + ds]
        pos += ds
        out += bytes(zs)
    data = bytes(out)
elif comp == 0:
    pass
else:
    raise SystemExit('unsupported compression %d' % comp)
open(dst, 'wb').write(data)
print('wrote', dst, len(data), data[:2])
