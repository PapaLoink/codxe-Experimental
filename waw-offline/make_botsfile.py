"""Make a botloader file from a stock image and a patched image (same base address).
usage: python make_botsfile.py stock.bin patched.bin base titleid timestamp out.bin
Each changed run becomes one record (runs closer than 16 bytes are merged)."""
import struct, sys, hashlib
stock = open(sys.argv[1], 'rb').read(); new = open(sys.argv[2], 'rb').read()
base, title, stamp = (int(x, 16) for x in sys.argv[3:6]); out = sys.argv[6]
assert len(stock) == len(new)
diff = [i for i in range(len(stock)) if stock[i] != new[i]] if False else None
# fast diff by 4K pages first
runs = []
for p in range(0, len(stock), 0x1000):
    if stock[p:p + 0x1000] == new[p:p + 0x1000]:
        continue
    for i in range(p, min(p + 0x1000, len(stock))):
        if stock[i] != new[i]:
            if runs and i - runs[-1][1] <= 16:
                runs[-1][1] = i + 1
            else:
                runs.append([i, i + 1])
body = b''
for a, b in runs:
    n = b - a
    rec = struct.pack('>II', base + a, n) + stock[a:b] + new[a:b]
    rec += bytes((-len(rec)) % 4)
    body += rec
size = 24 + len(body)
data = struct.pack('>4sIIIII', b'BOTS', 1, title, stamp, len(runs), size) + body
open(out, 'wb').write(data)
print('records', len(runs), 'bytes changed', sum(b - a for a, b in runs), 'file', size, 'sha1', hashlib.sha1(data).hexdigest())
for a, b in runs:
    print('  %08x +%x' % (base + a, b - a))
