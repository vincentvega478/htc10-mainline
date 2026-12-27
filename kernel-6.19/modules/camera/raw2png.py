#!/usr/bin/env python3
"""Turns a raw test picture into a small PNG: raw2png.py IN OUT.png WIDTH HEIGHT BITS(10|12) ORDER(RGGB..) STEP [ROTATE] [raw]
One pixel per STEP x STEP block; grey-world white balance unless 'raw' is given. Prints the averages."""
import sys, struct, zlib
a = sys.argv; d = open(a[1], 'rb').read(); W, H, B, O, S = int(a[3]), int(a[4]), int(a[5]), a[6], int(a[7])
rot = int(a[8]) if len(a) > 8 and a[8].isdigit() else 0
g, n = (5, 4) if B == 10 else (3, 2)            # bytes per group, pixels per group; the high 8 bits come first
stride = len(d) // H
black = 64 if B == 10 else 200
def px(x, y):
    o = y * stride + x // n * g; lo = d[o + g - 1]
    return (d[o + x % n] << 2 | lo >> 2 * (x % 4) & 3) if B == 10 else (d[o + x % n] << 4 | lo >> 4 * (x % 2) & 15)
pos = {}
for i, c in enumerate(O): pos.setdefault(c, []).append((i % 2, i // 2))
rows = []
for y in range(0, H - 1, S):
    row = []
    for x in range(0, W - 1, S):
        row.append(tuple(sum(px(x + i, y + j) for i, j in pos[c]) / len(pos[c]) for c in 'RGB'))
    rows.append(row)
N = sum(map(len, rows)); avg = [sum(p[c] for r in rows for p in r) / N for c in range(3)]
allv = sorted(p[1] for r in rows for p in r)
print('average R G B: %.0f %.0f %.0f; green 1%% %.0f, middle %.0f, 99%% %.0f of %d' % (*avg, allv[N // 100], allv[N // 2], allv[N * 99 // 100], 2 ** B - 1))
if 'raw' in a: gain, black, top = [1, 1, 1], 0, 2 ** B - 1
else: gain = [(avg[1] - black) / max(avg[c] - black, 1) for c in range(3)]; top = max(allv[N * 99 // 100] - black, 1)
if rot == 90: rows = [list(r) for r in zip(*rows[::-1])]
elif rot == 270: rows = [list(r) for r in zip(*rows)][::-1]
elif rot == 180: rows = [r[::-1] for r in rows[::-1]]
gm = 1 if 'raw' in a else 1 / 2.2
out = b''.join(b'\0' + bytes(int(255 * min(1, max(0, (p[c] - black) * gain[c] / top)) ** gm) for p in r for c in range(3)) for r in rows)
def chunk(t, b): return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
open(a[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', len(rows[0]), len(rows), 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(out)) + chunk(b'IEND', b''))
