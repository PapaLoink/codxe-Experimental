"""COFF object with the engine's register save/restore millicode (copied from the TU7 image) so cl-generated code links."""
import struct
import sys
from pathlib import Path

img = Path(sys.argv[1]).read_bytes()
B = 0x82000000
def words(a, n): return img[a - B:a - B + 4 * n]
blocks = []   # (prefix, start address, number of words)
blocks.append(('__savegprlr_', 0x8243e600, 20))   # std r14..r31, stw r12,-8(r1), blr  (entry N at (N-14)*4)
blocks.append(('__restgprlr_', 0x8243e650, 21))   # ld r14..r31, lwz r12, mtlr, blr
blocks.append(('__savefpr_', 0x8243e6b0, 19))     # stfd f14..f31, blr
blocks.append(('__restfpr_', 0x8243e6fc, 19))     # lfd f14..f31, blr
code = b''
syms = []
for prefix, addr, n in blocks:
    base = len(code)
    code += words(addr, n)
    for r in range(14, 32): syms.append((prefix + str(r), base + 4 * (r - 14)))
strtab = b''
symtab = b''
for name, val in syms:
    off = 4 + len(strtab)
    strtab += name.encode() + b'\0'
    symtab += struct.pack('<4sIIHHBB', b'\0\0\0\0', 0, 0, 0, 0, 0, 0)[:0]  # placeholder
    symtab += b'\0\0\0\0' + struct.pack('<I', off) + struct.pack('<IHHBB', val, 1, 0x20, 2, 0)
strtab = struct.pack('<I', 4 + len(strtab)) + strtab
raw_off = 20 + 40
sym_off = raw_off + len(code)
hdr = struct.pack('<HHIIIHH', 0x01F2, 1, 0, sym_off, len(syms), 0, 0)
sec = struct.pack('<8sIIIIIIHHI', b'.text', 0, 0, len(code), raw_off, 0, 0, 0, 0, 0x60400020)
open('millicode.obj', 'wb').write(hdr + sec + code + symtab + strtab)
print('millicode.obj', len(hdr + sec + code + symtab + strtab))
