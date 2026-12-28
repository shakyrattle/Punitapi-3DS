#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Extracts graphics, palettes, tilemaps and sound from a Puni Tapi-chan flash dump.

Usage: python3 -I tools/extract.py DUMP.ic2 [OUTDIR=assets]      (standard library only)
The dump is only ever opened for reading. Formats are described in docs/FORMATS.md.
"""
import csv, os, struct, sys, wave, zlib
from concurrent.futures import ProcessPoolExecutor
from array import array

ARCHIVE = 0x70000
SIZES, BPP = (8, 16, 32, 64), (2, 4, 6, 8)
LIVE = {(8, 5): (8, 9), (8, 6): (8, 10), (30, 5): (30, 3), (30, 6): (30, 4)}  # palettes seen in use while the game runs

def walk(d, o, path=()):
    n = struct.unpack_from('<H', d, o + 8)[0]; base = o + 2 * struct.unpack_from('<I', d, o + 4)[0]
    for k in range(n):
        size, off = struct.unpack_from('<II', d, o + 10 + 8 * k); p = base + 2 * off
        if not size: continue
        if d[p:p + 4] == b'GARC': yield from walk(d, p, path + (k,))
        else: yield path + (k,), p, size

def words(d, p, n): return struct.unpack_from('<%dH' % n, d, p)

def sprite(w):
    """-> (frames, tile_words) where a frame is a list of (tile, x, y, attr); None if w is not a sprite."""
    n = w[0]
    if not 0 < n < 200 or len(w) < 1 + 2 * n: return None
    frames, top, used = [], 0, 0
    for i in range(n):
        o = 1 + (w[1 + 2 * i] | w[2 + 2 * i] << 16); f = []
        while True:
            if o + 5 > len(w): return None
            t, x, y, a = w[o] | w[o + 1] << 16, w[o + 2], w[o + 3], w[o + 4]; o += 5
            f.append((t, x - (x >> 15 << 16), y - (y >> 15 << 16), a))
            top = max(top, t * 8 + SIZES[a >> 4 & 3] * SIZES[a >> 6 & 3] * BPP[a & 3] // 16)
            if a & 0x8000: break
        frames.append(f); used = max(used, o)
    return (frames, top) if used == len(w) else None

def kind(w):
    if w[0] and (w[0] % 8 == 0 or w[0] == 4) and len(w) == w[0] + 1: return 'palette'
    if len(w) > 5 and len(w) == w[0] * w[1] + 2: return 'map'
    return 'sprite' if sprite(w) else 'raw'

def png(fn, w, h, px):
    raw = b''.join(b'\0' + bytes(px[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    ch = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
    os.makedirs(os.path.dirname(fn), exist_ok=True)
    with open(fn, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b''))

def rgba(pal, c):
    v = pal[c] if c < len(pal) else 0x7c1f
    return bytes(((v >> 10 & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v & 31) * 255 // 31, 255))

def blit(d, src, px, W, H, ox, oy, w, h, bpp, pal, flip=0):
    rb = w * bpp // 8; mask = (1 << bpp) - 1; col = [rgba(pal, c) for c in range(1 << bpp)]
    for y in range(h):
        v = int.from_bytes(d[src + y * rb:src + (y + 1) * rb], 'big'); yy = oy + (h - 1 - y if flip & 8 else y)
        if not 0 <= yy < H: continue
        for x in range(w):
            c = v >> (rb * 8 - bpp * (x + 1)) & mask; xx = ox + (w - 1 - x if flip & 4 else x)
            if c and 0 <= xx < W: px[(yy * W + xx) * 4:(yy * W + xx) * 4 + 4] = col[c]

def draw_sprite(d, fn, tiles, frames, pal):
    x0 = min(x for f in frames for _, x, _, _ in f); y0 = min(y for f in frames for _, _, y, _ in f)
    w = max(x + SIZES[a >> 4 & 3] for f in frames for _, x, _, a in f) - x0
    h = max(y + SIZES[a >> 6 & 3] for f in frames for _, _, y, a in f) - y0
    W = w * len(frames); px = bytearray(W * h * 4)
    for i, f in enumerate(frames):
        for t, x, y, a in f: blit(d, tiles + t * 16, px, W, h, i * w + x - x0, y - y0, SIZES[a >> 4 & 3], SIZES[a >> 6 & 3], BPP[a & 3], pal, a)
    png(fn, W, h, px); return '%dx%d, %d frame(s)' % (w, h, len(frames))

TILE = {64: (16, 4), 96: (16, 6), 256: (32, 4), 384: (32, 6), 512: (32, 8), 16: (8, 4), 24: (8, 6), 128: (32, 2)}

def coefficients():
    # two-tap predictor table of the sound unit, 1/64 units; see source/core/spu.c
    import re
    s = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'source', 'core', 'spu.c')).read()
    m = re.search(r'(?i)filt\w*\s*\[32\]\[2\]\s*=\s*\{(.*?)\};', s, re.S); v = [int(x) for x in re.findall(r'-?\d+', m.group(1))]
    return list(zip(v[::2], v[1::2]))

def clip(args):
    raw, fn, filt = args; w = array('H'); w.frombytes(raw)
    if sys.byteorder == 'big': w.byteswap()
    rate, end = w[8], w[10] | w[11] << 16; i, p1, p2, out = 20, 0, 0, array('h')
    t64 = lambda v: v // 64 if v >= 0 else -(-v // 64)
    while i < len(w) and w[i] != 0xffff:
        h = w[i]; i += 1; n = (h >> 9 & 31) + 1; a, b = filt[h >> 4 & 31]; sh = h & 15
        for k in range(n):
            q = w[i + (k >> 2)] >> 4 * (k & 3) & 15; q = q - 16 if q & 8 else q
            s = max(-32768, min(32767, ((q << 12) >> sh) + t64(p1 * a) + t64(p2 * b))); p2, p1 = p1, s; out.append(s)
        i += (n + 3) // 4
    os.makedirs(os.path.dirname(fn), exist_ok=True)
    with wave.open(fn, 'wb') as f: f.setnchannels(1); f.setsampwidth(2); f.setframerate(rate); f.writeframes(out.tobytes())
    return '%d Hz, %.2f s' % (rate, len(out) / rate), 0 <= 20 + end - i <= 2

def main():
    if len(sys.argv) < 2: sys.exit(__doc__)
    d = open(sys.argv[1], 'rb').read(); out = sys.argv[2] if len(sys.argv) > 2 else 'assets'
    if d[:14] != b'GP-SPIF-HEADER' or d[ARCHIVE:ARCHIVE + 4] != b'GARC': sys.exit('not a Puni Tapi-chan flash dump')
    leaves = {t: (p, n) for t, p, n in walk(d, ARCHIVE)}; W = {t: words(d, p, n) for t, (p, n) in leaves.items() if n < 20000}
    K = {t: kind(w) for t, w in W.items()}; rows = []; clips = []
    pal = lambda t: W[t][1:]
    def row(t, k, file, note, sure='yes'): p, n = leaves[t]; rows.append(['.'.join(map(str, t)), '0x%06x' % p, n * 2, k, file, note, sure])
    # --- shared character blob: runs of identical sprites, one palette each
    base = leaves[(0, 0)][0]; at = 0; g = lambda k: sorted(t for t in leaves if t[:2] == (0, k) and len(t) == 3)
    pals = lambda k, size: [t for t in g(k) if K.get(t) == 'palette' and W[t][0] == size]
    def run(name, sp, count, palettes, sure='yes'):
        nonlocal at; fr, top = sprite(W[sp])
        for i in range(count):
            pt = palettes[i] if i < len(palettes) else palettes[-1]; fn = 'sprites/%s/%03d.png' % (name, i)
            note = draw_sprite(d, os.path.join(out, fn), base + 2 * at, fr, pal(pt)); at += top
            row(pt if len(palettes) > 1 and i < len(palettes) else sp, 'sprite', fn, note + ', palette ' + '.'.join(map(str, pt)), sure)
    run('characters', (0, 1, 0), 107, g(1)[1:]); run('character_names', (0, 2, 0), 107, g(2)[1:])
    run('character_scenes', (0, 3, 0), 107, (lambda p: p[3:4] + p)(pals(3, 64) + pals(4, 64)))  # portrait 0 is a spare pig with no palette of its own
    d6, d4 = pals(6, 64), pals(7, 16); run('drinks_large', (0, 6, 0), 57, d6); run('drinks', (0, 7, 0), 57, d4)
    run('drink_names', (0, 8, 0), 58, g(8)[1:]); ing = pals(4, 16)
    run('ingredients', (0, 4, 33), 27, ing); run('ingredient_names', (0, 5, 0), 27, g(5)[1:])
    # --- screen packs
    packs = {}
    for t in leaves:
        if len(t) == 2 and t != (0, 0): packs.setdefault(t[0], []).append(t)
    for t in leaves:
        if t[:2] in ((0, 4), (0, 6)) and len(t) == 3 and K.get(t) in ('raw', 'map'): packs.setdefault('0_%d' % t[1], []).append(t)
    for t in sorted(leaves):
        if len(t) == 1: clips.append(t)
    blob_at = 0
    for name, ts in packs.items():
        ts.sort(); P = [t for t in ts if K.get(t) == 'palette']; S = [t for t in ts if K.get(t) == 'sprite']; raws = [t for t in ts if K.get(t, 'raw') == 'raw']; need = sum(sprite(W[t])[1] for t in S)
        if isinstance(name, str): P = [t for t in leaves if t[:2] == ts[0][:2] and K.get(t) == 'palette']
        nm = name if isinstance(name, str) else '%02d' % name
        blob = next((r for r in reversed(raws) if leaves[r][1] == need), None) if S else None; own = blob is not None
        big = [r for r in raws if leaves[r][1] > need and not any(leaves[r][1] % max(W[m][2:]) == 0 and leaves[r][1] // max(W[m][2:]) in TILE for m in ts if K.get(m) == 'map' and max(W[m][2:]))] if S and not own else []
        if own: raws.remove(blob); row(blob, 'sprite tiles', '', 'tiles for the sprites of pack ' + nm); o = leaves[blob][0]
        elif S:
            # Pack 8's blob is exactly the sprites of packs 8-13 in order. The other shared blobs are not laid
            # out in pack order and the firmware computes their offsets, so those sprites stay unresolved.
            for r in big: raws.remove(r); row(r, 'sprite tiles', '', 'shared by several packs')
            if name == 8: S.reverse()  # the menu icons come before the visitors, as the game's live sprite table shows
            if big and name == 8: blob_at = leaves[big[0]][0]
            if name in range(8, 14): o = blob_at; blob_at += 2 * need
            else:
                for t in S: row(t, 'sprite', '', '%d frame(s); tile offset not known' % len(sprite(W[t])[0]), 'unresolved')
                S = []
        for t in S:
            fr, top = sprite(W[t]); depth = 1 << BPP[fr[0][0][3] & 3]; c = [p for p in P if W[p][0] >= depth] or [p for p in P]
            c.sort(key=lambda p: (W[p][0] != max(16, depth), abs(p[-1] - t[-1])))
            if not c: row(t, 'sprite', '', 'no palette in pack', 'no'); o += 2 * top; continue
            live = LIVE.get(t); c = [live] if live else c
            fn = 'sprites/pack%s/%03d.png' % (nm, t[-1]); note = draw_sprite(d, os.path.join(out, fn), o, fr, pal(c[0])); o += 2 * top
            row(t, 'sprite', fn, note + ', palette ' + '.'.join(map(str, c[0])), 'yes' if len(c) == 1 else 'palette guessed')
        shown = []
        for t in sorted((t for t in ts if K.get(t) == 'map'), key=lambda t: -max(W[t][2:])):
            w = W[t]; mx = max(w[2:]); r = next((r for r in raws if mx and leaves[r][1] % mx == 0 and leaves[r][1] // mx in TILE), None)
            used = r is None
            if used: r = next((r for r, z in shown if leaves[r][1] // z >= mx), None)
            if r is None: row(t, 'map', '', '%dx%d, tiles not identified' % w[:2], 'no'); continue
            z = dict(shown)[r] if used else leaves[r][1] // mx; size, bpp = TILE[z]
            if not used: raws.remove(r); shown.append((r, z))
            c = [p for p in P if W[p][0] >= 1 << bpp] or P
            c = sorted(c, key=lambda p: W[p][0] != 1 << bpp); mw, mh = w[:2]; px = bytearray(mw * mh * size * size * 4)
            for i, v in enumerate(w[2:]):
                if v: blit(d, leaves[r][0] + (v - 1) * size * size * bpp // 8, px, mw * size, mh * size, i % mw * size, i // mw * size, size, size, bpp, pal(c[0]))
            fn = 'textures/pack%s/%03d.png' % (nm, t[-1]); png(os.path.join(out, fn), mw * size, mh * size, px)
            same = sum(W[p][0] == W[c[0]][0] for p in c); s = 'yes' if same == 1 else 'palette guessed'
            row(t, 'background', fn, '%dx%d px, %d-bit, palette %s' % (mw * size, mh * size, bpp, '.'.join(map(str, c[0]))), s)
            if not used: row(r, 'background tiles', '', 'tiles for ' + '.'.join(map(str, t)))
        for t in raws:
            fn = 'data/pack%s_%03d.bin' % (nm, t[-1]); os.makedirs(os.path.join(out, 'data'), exist_ok=True); p, n = leaves[t]
            open(os.path.join(out, fn), 'wb').write(d[p:p + 2 * n]); row(t, 'unidentified', fn, '%d words' % n, 'no')
    # --- palettes, as swatches in one table
    os.makedirs(os.path.join(out, 'data'), exist_ok=True)
    with open(os.path.join(out, 'data', 'palettes.txt'), 'w') as f:
        for t in sorted(W):
            if K[t] == 'palette' and len(t) > 1: f.write('%-10s %s\n' % ('.'.join(map(str, t)), ' '.join('%02x%02x%02x' % tuple(rgba(pal(t), c)[:3]) for c in range(W[t][0])))); row(t, 'palette', 'data/palettes.txt', '%d colours' % W[t][0])
    for t in leaves:
        if len(t) == 3 and t[2] < 2 and '.'.join(map(str, t)) not in {r[0] for r in rows}: row(t, 'sprite', '', 'frame layout shared by a run of sprites')
    row((0, 0), 'sprite tiles', '', 'characters, drinks, ingredients and shared screen sprites')
    # --- sound
    filt = coefficients(); snd = [t for t in clips if d[leaves[t][0]:leaves[t][0] + 7] == b'SPF2ALP']
    jobs = [(d[leaves[t][0]:leaves[t][0] + 2 * leaves[t][1]], os.path.join(out, 'audio/%02d.wav' % (t[0] - 46)), filt) for t in snd]; bad = 0
    with ProcessPoolExecutor(max_workers=max(1, (os.cpu_count() or 2) // 2)) as ex:
        for t, (note, ok) in zip(snd, ex.map(clip, jobs)): row(t, 'sound', 'audio/%02d.wav' % (t[0] - 46), note); bad += not ok
    with open(os.path.join(out, 'catalogue.csv'), 'w', newline='') as f: c = csv.writer(f); c.writerow('archive_path flash_offset bytes kind file details certain'.split()); c.writerows(rows)
    import collections
    print(dict(collections.Counter(r[3] for r in rows))); print(dict(collections.Counter((r[3], r[6]) for r in rows if r[6] != 'yes')))
    print('sounds with a length mismatch:', bad, '| leaves not catalogued:', len(set('.'.join(map(str, t)) for t in leaves) - {r[0] for r in rows}))
if __name__ == '__main__': main()
