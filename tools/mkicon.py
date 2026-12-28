#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Draws the app icon (original artwork: a simple bubble-tea cup). Usage: mkicon.py OUT.png"""
import struct, sys, zlib
N, S = 48, 4
def at(x, y):
    dx = (y - 14) / 28 * 4
    if 28 < x < 31 and 3 < y < 16: return (240, 90, 110)
    if 12 <= y < 16 and 11 < x < 37: return (150, 90, 80)
    if 16 <= y < 43 and 13 + dx < x < 35 - dx:
        if x < 14.5 + dx or x > 33.5 - dx or y > 41.5: return (150, 90, 80)
        for cx, cy in ((19, 37), (24, 38.5), (29, 37), (21.5, 32.5), (27, 32)):
            if (x - cx) ** 2 + (y - cy) ** 2 < 5.5: return (95, 55, 45)
        for cx in (20.5, 27.5):
            if (x - cx) ** 2 + (y - 23) ** 2 < 1.7: return (95, 55, 45)
        return (255, 205, 140) if y > 19 else (255, 240, 220)
    return (255, 200, 220)
raw = b''
for j in range(N):
    raw += b'\0'
    for i in range(N):
        p = [at(i + (a + .5) / S, j + (b + .5) / S) for a in range(S) for b in range(S)]
        raw += bytes(sum(c[k] for c in p) // len(p) for k in range(3))
ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', N, N, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 9)) + ch(b'IEND', b''))
