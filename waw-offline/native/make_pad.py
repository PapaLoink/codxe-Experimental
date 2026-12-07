import struct
data = bytes(0x5000)
raw_off = 60
hdr = struct.pack('<HHIIIHH', 0x01F2, 1, 0, raw_off + len(data), 0, 0, 0)
sec = struct.pack('<8sIIIIIIHHI', b'.data', 0, 0, len(data), raw_off, 0, 0, 0, 0, 0xC0400040)
open('pad.obj', 'wb').write(hdr + sec + data + struct.pack('<I', 4))
