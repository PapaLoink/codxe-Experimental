"""Merge the native additions into the TU7 image.
usage: python patch_native.py stock_tu7_image.bin out_image.bin

What it does
 1. copies the compiled code/data (native\\waw_native_image.bin) into the cave at CAVE (all zero before)
 2. for every hook in native\\nat_hooks.h: builds a trampoline at TRAMP_BASE+16*i (displaced first instruction + branch
    back) and puts a branch to hook_<name> at the engine function
 3. applies the static patches codxe used to apply at run time (signature checks, offline stats, ...)
 4. audits the cave code: no stores into the (read-only) cave."""
import struct, sys, re
from pathlib import Path
from capstone import Cs, CS_ARCH_PPC, CS_MODE_32, CS_MODE_BIG_ENDIAN

stock, out = map(Path, sys.argv[1:])
native = Path(__file__).resolve().parent / 'native'
BASE = 0x82000000
img = bytearray(stock.read_bytes())
nat = bytearray((native / 'waw_native_image.bin').read_bytes())
mp = (native / 'waw_native.map').read_text()
hk = (native / 'nat_hooks.h').read_text()

LINK_BASE = 0x82460000
CAVE = 0x82475000                 # first real byte of the compiled code (a 0x5000 padding object precedes it)
RVA0 = CAVE - LINK_BASE
TRAMP_BASE = int(re.search(r'#define TRAMP_BASE (0x[0-9A-Fa-f]+)u', hk).group(1), 16)
hooks = re.findall(r'X\((\w+),\s*(0x[0-9A-Fa-f]+)\)', hk)
syms = {m.group(1): int(m.group(2), 16) for m in re.finditer(r'\s(\S+)\s+([0-9a-f]{8})\s+f?\s*(?:i\s+)?\S*\.obj', mp)}
code_end_rva = 0
secs = re.findall(r'^ 0002:([0-9a-f]{8}) ([0-9a-f]{8})H (\S+)', mp, re.M)
for off, ln, name in secs:
    code_end_rva = max(code_end_rva, int(off, 16) + int(ln, 16))
code_end = (LINK_BASE + 0x10000 + code_end_rva + 0xF) & ~0xF
print('code %08x..%08x (%d bytes), %d hooks, trampolines at %08x' % (CAVE, code_end, code_end - CAVE, len(hooks), TRAMP_BASE))
assert CAVE < code_end <= TRAMP_BASE, 'code overlaps the trampoline area'
assert TRAMP_BASE + 16 * len(hooks) <= 0x8247FF00
sections = {name: (0x10000 + int(off, 16), int(length, 16)) for off, length, name in secs}
debug_rva, debug_size = sections['.rdata$debug']
directory_rva, directory_size = sections['.rdata']
# The linker's CodeView records are used by the debugger. The cave is injected
# into a different image and carries no reference to this PE debug directory.
_, _, _, _, kind, size, address, _ = struct.unpack_from('<IIHHIIII', nat, directory_rva)
if directory_size < 28 or kind != 2 or size != debug_size or address != debug_rva or nat[debug_rva:debug_rva + 4] != b'RSDS':
    raise ValueError('Unexpected linker debug layout. Inspect it before packaging.')
nat[directory_rva:directory_rva + 28] = bytes(28)
nat[debug_rva:debug_rva + debug_size] = bytes(debug_size)
blob = nat[RVA0:code_end - LINK_BASE]
# nat image layout: RVA = va - LINK_BASE
assert not any(img[CAVE - BASE:code_end - BASE]), 'cave not empty'
img[CAVE - BASE:code_end - BASE] = blob

def b(src, dst, link=False):
    off = dst - src
    assert -0x2000000 <= off < 0x2000000 and off % 4 == 0
    return struct.pack('>I', 0x48000000 | (off & 0x03FFFFFC) | (1 if link else 0))

def u32(a): return struct.unpack('>I', img[a - BASE:a - BASE + 4])[0]
def p32(a, v): img[a - BASE:a - BASE + 4] = struct.pack('>I', v)

for i, (name, addr) in enumerate(hooks):
    addr = int(addr, 16)
    hook = syms.get('hook_' + name)
    assert hook, 'hook_%s not found in the map' % name
    first = u32(addr)
    op = first >> 26
    assert op not in (16, 18, 19), 'first instruction of %s is a branch (%08x)' % (name, first)
    assert (first & 0xFC000000) != 0x48000000
    t = TRAMP_BASE + 16 * i
    assert not any(img[t - BASE:t - BASE + 16]), 'trampoline slot used'
    p32(t, first)
    img[t - BASE + 4:t - BASE + 8] = b(t + 4, addr + 4)
    img[addr - BASE:addr - BASE + 4] = b(addr, hook)
    print('hook %-22s %08x -> %08x  (orig via %08x, displaced %08x)' % (name, addr, hook, t, first))

# ---- static patches (what codxe's Patches module did at run time)
def patch_if(addr, expected, value, what):
    cur = u32(addr)
    assert cur == expected, '%s: %08x has %08x, expected %08x' % (what, addr, cur, expected)
    p32(addr, value)

# fastfile RSA / signature checks off (modified ui_mp.ff etc.)
for a in (0x821D7E9C, 0x821D7EB4, 0x821D7F94, 0x821D7FE4):
    p32(a, 0x60000000)
patch_if(0x8220D2E8, u32(0x8220D2E8), 0x60000000, 'explosive knockback')     # NOP replaces bnelr
patch_if(0x8225F98C, u32(0x8225F98C), 0x60000000, 'rocket jump 1')
patch_if(0x8225F990, u32(0x8225F990), 0x60000000, 'rocket jump 2')
patch_if(0x822EB9FC, 0x409A0070, 0x48000070, 'offline stats 1')
patch_if(0x822EBC88, 0x409A0034, 0x48000034, 'offline stats 2')
assert img[0x82292ABF - BASE] in (0, 1)
img[0x82292ABF - BASE] = 0                                                      # loc_warnings off

# The profile saver now sets the controller "stats ready" byte (+0x4219) so the stats sender (0x821B5918 via
# 0x822EB5B8) sends the real classes instead of zeros. These three readers of the same byte must keep behaving as
# they do with the byte at 0 (today's behaviour): no Xbox Live upload, no pending-stats submit, no backup task.
patch_if(0x822EB630, 0x419A00D8, 0x480000D8, 'stats ready: pending-stats submit stays off')   # beq -> b 0x822EB708
patch_if(0x822ED5B8, 0x419A0150, 0x48000150, 'stats ready: Live stats upload stays off')      # beq -> b 0x822ED708
patch_if(0x822EE100, 0x419A0074, 0x48000074, 'stats ready: stats backup task stays off')      # beq -> b 0x822EE174

# ---- audit: the cave is read-only, so no store may use a cave address as its base
md = Cs(CS_ARCH_PPC, CS_MODE_32 | CS_MODE_BIG_ENDIAN)
lo, hi = CAVE, code_end
known = {}      # register number -> constant (from lis/addi/ori chains)
bad = []
STORES = ('stw', 'stwu', 'stb', 'stbu', 'sth', 'sthu', 'stfs', 'stfsu', 'stfd', 'stfdu', 'std', 'stdu')
for a in range(lo, hi, 4):
    w = u32(a)
    ins = next(md.disasm(bytes(img[a - BASE:a - BASE + 4]), a), None)
    if ins is None:
        known.clear()      # data inside the code area
        continue
    mn = ins.mnemonic
    if mn in STORES:
        ra = (w >> 16) & 31
        if ra in known:
            d = w & 0xFFFF
            if d & 0x8000: d -= 0x10000
            addr = (known[ra] + d) & 0xFFFFFFFF
            if lo <= addr < hi + 0x1000:
                bad.append((a, addr))
    # update the constants
    newval = None
    rd = None
    if (w >> 26) == 15 and ((w >> 16) & 31) == 0:                 # lis
        rd, newval = (w >> 21) & 31, (w & 0xFFFF) << 16
    elif (w >> 26) == 14 and ((w >> 16) & 31) in known:            # addi from a known constant
        imm = w & 0xFFFF
        if imm & 0x8000: imm -= 0x10000
        rd, newval = (w >> 21) & 31, (known[(w >> 16) & 31] + imm) & 0xFFFFFFFF
    elif (w >> 26) == 24 and ((w >> 21) & 31) in known:            # ori rA, rS, imm
        rd, newval = (w >> 16) & 31, known[(w >> 21) & 31] | (w & 0xFFFF)
    # registers written by this instruction lose their constant (calls clobber the volatile ones)
    if mn in ('bl', 'bctrl', 'blrl'):
        for r in list(known):
            if r <= 12: del known[r]
    ops = [o.strip() for o in ins.op_str.split(',')]
    if mn not in STORES and not mn.startswith(('cmp', 'b', 'mt', 'td', 'tw', 'dcb', 'icb', 'sync', 'isync', 'eieio')):
        if ops and re.fullmatch(r'r\d+', ops[0]):
            known.pop(int(ops[0][1:]), None)
    if mn.endswith('u') and mn in STORES:                       # update forms change the base register
        m = re.search(r'\((r\d+)\)', ins.op_str)
        if m: known.pop(int(m.group(1)[1:]), None)
    if mn in ('mr', 'mflr', 'mfctr', 'mfcr') and ops and re.fullmatch(r'r\d+', ops[0]):
        known.pop(int(ops[0][1:]), None)
    if rd is not None:
        known[rd] = newval
    if mn in ('b', 'blr', 'bctr') or mn.startswith('b') and mn not in ('bl',):
        pass
print('audit: %d suspicious stores into the cave' % len(bad), [(hex(a), hex(x)) for a, x in bad[:10]])
assert not bad, 'native code stores into the read-only cave'
out.write_bytes(img)
print('wrote', out, len(img))
