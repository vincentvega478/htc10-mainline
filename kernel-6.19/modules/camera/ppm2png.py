#!/usr/bin/env python3
"""ppm2png.py IN.ppm OUT.png STEP [90|180|270]: smaller PNG of a processed test picture, with averages."""
import sys, zlib, struct, re
a = sys.argv; d = open(a[1], 'rb').read(); m = re.search(rb'P6\s+(\d+) (\d+)\s+255\n', d); w, h, o, s = int(m[1]), int(m[2]), m.end(), int(a[3])
rows = [[tuple(d[o + (y * w + x) * 3:o + (y * w + x) * 3 + 3]) for x in range(0, w, s)] for y in range(0, h, s)]
n = sum(map(len, rows)); print(w, h, 'average R G B', *[round(sum(p[c] for r in rows for p in r) / n) for c in range(3)])
rot = int(a[4]) if len(a) > 4 else 0
if rot == 90: rows = [list(r) for r in zip(*rows[::-1])]
elif rot == 270: rows = [list(r) for r in zip(*rows)][::-1]
elif rot == 180: rows = [r[::-1] for r in rows[::-1]]
raw = b''.join(b'\0' + bytes(c for p in r for c in p) for r in rows)
ch = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
open(a[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', len(rows[0]), len(rows), 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b''))
