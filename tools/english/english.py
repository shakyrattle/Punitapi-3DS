#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Draws the English text of 3DS mode. The toy has no font: every word is a picture, so each one is redrawn here, in place,
with the same size, depth and palette. The dump is only read; the result is a list of changed words for source/core/mods.c.

Usage: python3 -I tools/english/english.py DUMP.ic2 GLYPHS OUT.bin [PREVIEW_DIR]     (standard library only)
GLYPHS is made from Google Fonts' Cherry Bomb One by glyphs.swift.
"""
import importlib.util, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('extract', os.path.join(HERE, '..', 'extract.py'))
ex = importlib.util.module_from_spec(spec); spec.loader.exec_module(ex)

# --- the translation -------------------------------------------------------------------------------------------------
TAPI = 'Tapi-chan'
CHARACTERS = '''|Cat|Rabbit|Lion|Pig|Panda|Monkey|Cow|Tiger|Chick|Chicken|Penguin|Fish|Jellyfish|Bee|Butterfly|Strawberry|Watermelon|Orange
Apple|Melon|Peach|Pineapple|Lemon|Cassava|Easter|Pumpkin|Spiky|Diamond|Emerald|Coffee|Jumbo|Tiny|Boy|Music Note|Glasses|Doctor|Baby
Macho|Light Bulb|Twin|Sushi|Gentleman|Heart|Mushroom|Brown Sugar|Fake|UFO|Ice Cream|Double Scoop|Candy|Chef|Birthday|Frog|Meat Bun
Pizza|Teru Teru|Fiery|Knit Hat|Hula|Samba|DJ|Maiko|Moon|Cactus|Lolita|Witch|Gal|Celeb|Sailor|Rainbow|Kawaii|8-Bit|Snowman|Devil|Hero
Pirate|Mermaid|Santa|Ballerina|Cheer|King|Princess|Cupcake|Angel|Unicorn|Star|Rainbow Star|Idol|Wedding|Fairy|Present|Pearl|Actress
Miss Tapioca|Liberty|Dango|Cupid|Sakura|Twin Outfit|Afro|Gold Medal|Waon Dog|Heroine|Dog|Mt. Fuji|'''.replace('\n', '|').split('|')
DRINKS = '''????|Rabbit|Panda|Penguin|Bee|Melon|Pineapple|Strawberry|Orange|Diamond|Cat|Jumbo|Doctor|Baby|Snowman|Sushi|Angel
Brown Sugar|UFO|Pumpkin|Rainbow|Coffee|Knit Hat|Moon|Easter|Present|Liberty|Sailor|Heart|Maiko|Princess|Unicorn|Rainbow Star|Wedding
Fairy|Pearl|Heroine|Devil|Hero|Cupid|Santa|Samba|Kawaii|Birthday|Hula|Mermaid|Ballerina|Cheer|Candy|Miss Tapioca|Cupcake|Gold Medal
Cup|Bag|Glass|Carton|DX Glass|Failed'''.replace('\n', '|').split('|')
INGREDIENTS = '''Milk|Cotton Candy|Jelly|Soda|Syrup|Cookies|Whipped Cream|Ice Cream|Mixed Juice|Green Tea|Coffee|Cola|Jasmine Tea|Water
Orange Juice|Marshmallow|Chocolate|Cinnamon|Black Tea|Mug|Ribbon|Gummies|Eggs|Flower|Gold Leaf|Sugar Pearls|Chili Pepper'''.replace('\n', '|').split('|')

# --- labels drawn as sprites: depth, palette, pieces (word offset in the dump, width, height, x, y) -----------------------
LABELS = {
    'drinkq': (4, (17, 9), [(0x14703e,64,16,0,0)]),
    'iceq': (4, (17, 9), [(0x14713e,64,16,0,0)]),
    'sugarq': (4, (17, 9), [(0x14723e,64,16,0,0)]),
    'start': (4, (18, 8), [(0x147eee,64,32,0,0), (0x1480ee,32,32,64,0), (0x1481ee,16,32,96,0)]),
    'cancel0': (4, (24, 5), [(0x15b596,64,32,0,0)]),
    'cancel1': (4, (24, 5), [(0x15b796,64,32,0,0)]),
    'buy0': (4, (24, 5), [(0x15b996,64,32,0,0)]),
    'buy1': (4, (24, 5), [(0x15bb96,64,32,0,0)]),
    'thanks': (4, (24, 5), [(0x15bd96,64,32,0,0), (0x15bf96,64,32,64,0)]),
    'mixing': (4, (28, 6), [(0x15d4f6,64,64,0,0), (0x15d8f6,64,64,64,0)]),
    'rank1': (4, (39, 3), [(0x164816,32,32,0,0), (0x164916,8,32,32,0)]),
    'rank2': (4, (39, 3), [(0x1649a6,32,32,0,0)]),
    'rank3': (4, (39, 3), [(0x164ae6,32,32,0,0)]),
    'rank4': (4, (39, 3), [(0x164c26,32,32,0,0)]),
    'rank5': (4, (39, 3), [(0x164d66,32,32,0,0)]),
    'special': (4, (39, 3), [(0x164ea6,32,32,0,0)]),
    'menu': (4, (40, 2), [(0x1664f6,64,16,0,0), (0x1665f6,64,16,64,0)]),
    'mytapi': (4, (41, 7), [(0x166c46,64,16,0,0), (0x166d46,8,16,64,0)]),
    'remove': (4, (41, 7), [(0x166d86,32,16,0,0), (0x166e06,16,16,32,0)]),
    'love': (4, (6, 6), [(0x16cb76,64,32,0,0), (0x16cd76,64,32,64,0)]),
    'kitchen': (2, (25, 4), [(0x1bfca4,64,32,0,0), (0x1bfda4,64,32,64,0), (0x1bfea4,64,16,0,32), (0x1bff24,64,16,64,32)]),
    'ok0': (4, (27, 1), [(0x1c2c25,64,32,0,0)]),
    'ok1': (4, (27, 1), [(0x1c2e25,64,32,0,0)]),
    'nothing': (4, (27, 4), [(0x1c32c5,64,16,0,0), (0x1c33c5,16,16,64,0)]),
    'tut1': (6, (31, 17), [(0x1d428d,64,64,0,0), (0x1d488d,64,64,64,0), (0x1d4e8d,64,64,0,64), (0x1d548d,64,64,64,64)]),
    'tut2': (6, (31, 18), [(0x1d5a8d,64,64,0,0), (0x1d608d,64,64,64,0), (0x1d668d,64,64,0,64), (0x1d6c8d,64,64,64,64)]),
    'tut3': (6, (31, 19), [(0x1d728d,64,64,0,0), (0x1d788d,64,64,64,0), (0x1d7e8d,64,64,0,64), (0x1d848d,64,64,64,64)]),
    'tut4': (6, (31, 20), [(0x1d8a8d,64,64,0,0), (0x1d908d,64,64,64,0), (0x1d968d,64,64,0,64), (0x1d9c8d,64,64,64,64)]),
    'tut5': (6, (31, 21), [(0x1da28d,64,64,0,0), (0x1da88d,64,64,64,0), (0x1dae8d,64,64,0,64), (0x1db48d,64,64,64,64)]),
    'tut6': (6, (31, 18), [(0x1dba8d,64,64,0,0), (0x1dc08d,64,64,64,0), (0x1dc68d,64,64,0,64), (0x1dcc8d,64,64,64,64)]),
    'nice': (4, (35, 12), [(0x1ed3bd,64,32,0,0), (0x1ed5bd,16,32,64,0), (0x1ed63d,8,32,80,0)]),
    'miss': (4, (35, 12), [(0x1ed67d,64,32,0,0), (0x1ed87d,32,32,64,0), (0x1ed97d,8,32,96,0)]),
    'go': (4, (35, 12), [(0x1ed9bd,64,32,0,0), (0x1edbbd,32,32,64,0)]),
    'memorize': (4, (35, 12), [(0x1edcbd,64,32,0,0), (0x1edebd,64,32,64,0)]),
    'birthday': (6, (43, 13), [(0x211880,64,32,0,0), (0x211b80,64,32,64,0)]),
    'reset': (6, (43, 13), [(0x211e80,64,32,0,0), (0x212180,8,32,64,0)]),
    'no0': (6, (43, 13), [(0x2123c0,64,32,0,0)]),
    'no1': (6, (43, 13), [(0x2126c0,64,32,0,0)]),
    'yes0': (6, (43, 13), [(0x2129c0,64,32,0,0)]),
    'yes1': (6, (43, 13), [(0x212cc0,64,32,0,0)]),
    'okq': (6, (43, 13), [(0x212fc0,64,16,0,0), (0x213140,16,16,64,0)]),
    'hundred': (4, (7, 4), [(0x18dd83,64,32,0,0), (0x18df83,32,32,64,0), (0x18e083,64,16,0,32), (0x18e183,32,16,64,32), (0x18e203,8,32,96,16)]),
}

def rgb(v): return (v >> 10 & 31, v >> 5 & 31, v & 31)
def hexc(s): return tuple(int(s[i:i + 2], 16) * 31 / 255 for i in (0, 2, 4))

class Font:
    def __init__(self, fn):
        b = open(fn, 'rb').read(); p = 0; self.g = {}
        while p < len(b):
            c, a, x, y, w, h = struct.unpack_from('<HhhhHH', b, p); p += 12; self.g[chr(c)] = (a, x, y, w, h, b[p:p + w * h]); p += w * h
    def width(self, s, em): return sum(56 if c == ' ' else self.g[c][0] for c in s) * em / 256
    def rows(self, s, em, q, W, H, x, base, sx=1.0):
        """bit rows (bit k = column k) of the text at q samples per pixel; x, base in pixels"""
        out = [0] * (H * q); f = 256 / (em * q); fx = f / sx
        for c in s:
            if c == ' ': x += 56 * em / 256 * sx; continue
            a, gx, gy, w, h, d = self.g[c]
            for r in range(max(0, int((base - gy * em / 256) * q)), min(H * q, int((base - (gy - h) * em / 256) * q) + 1)):
                v = int(gy - (base * q - r - .5) * f)
                if not 0 <= v < h: continue
                c0 = int((x + gx * em / 256 * sx) * q); bits = 0
                for k in range(max(0, c0), min(W * q, c0 + int(w / fx) + 2)):
                    u = int((k + .5 - x * q) * fx - gx)
                    if 0 <= u < w and d[v * w + u] > 127: bits |= 1 << k
                out[r] |= bits
            x += a * em / 256 * sx
        return out

def grow(rows, r, w):
    """dilate by a disc of radius r samples"""
    n = int(r); full = (1 << w) - 1; spread = {}
    def sp(row, k):
        if (row, k) not in spread:
            v = row
            for i in range(1, k + 1): v |= row << i | row >> i
            spread[row, k] = v & full
        return spread[row, k]
    out = [0] * len(rows)
    for dy in range(-n, n + 1):
        k = int((r * r - dy * dy) ** .5)
        for y in range(len(rows)):
            if 0 <= y + dy < len(rows) and rows[y + dy]: out[y] |= sp(rows[y + dy], k)
    return out

class Canvas:
    """a picture made of pieces of the dump; pixels are palette numbers"""
    def __init__(self, dump, pieces, bpp, pal, opaque0=False):
        self.d, self.p, self.b = dump, pieces, bpp; self.pal = [rgb(v) for v in pal[:1 << bpp]]; self.op0 = opaque0
        self.w = max(x + w for _, w, _, x, _ in pieces); self.h = max(y + h for _, _, h, _, y in pieces)
        self.px = [[None] * self.w for _ in range(self.h)]
        for a, w, h, x, y in pieces:
            rb = w * bpp // 8; m = (1 << bpp) - 1
            for r in range(h):
                v = int.from_bytes(dump[2 * a + r * rb:2 * a + (r + 1) * rb], 'big')
                self.px[y + r][x:x + w] = [v >> (rb * 8 - bpp * (c + 1)) & m for c in range(w)]
        self.cache = {}
    def near(self, c):
        if c not in self.cache:
            self.cache[c] = min(range(0 if self.op0 else 1, len(self.pal)), key=lambda i: sum((a - b) ** 2 for a, b in zip(self.pal[i], c)))
        return self.cache[c]
    def clear(self, x=0, y=0, w=999, h=999, to=0):
        for r in range(max(y, 0), min(y + h, self.h)):
            for c in range(max(x, 0), min(x + w, self.w)):
                if self.px[r][c] is not None: self.px[r][c] = to(c, r) if callable(to) else to
    def text(self, font, s, cx, base, em, rings, maxw=None, thin=0, q=6):
        """rings: colours from the letters outwards, [(rgb, width added in pixels)...];
        thin: pixels taken off the letters' edges, which keeps the holes of small letters open"""
        out = sum(r[1] for r in rings); W = font.width(s, em); room = (maxw or self.w) - 2 * out; sx = min(1.0, room / W); sx = 1.0 if sx > .995 else sx; W *= sx
        if sx < .8: print('  squeezed to %d%%: %s' % (sx * 100, s))
        lay = font.rows(s, em, q, self.w, self.h, cx - W / 2, base, sx); masks = []; rad = 0
        if thin: full = (1 << self.w * q) - 1; lay = [full & ~r for r in grow([full & ~r for r in lay], thin * q, self.w * q)]
        for c, r in rings: rad += r; masks.append((c, grow(lay, rad * q, self.w * q) if rad else lay))
        any_ = masks[-1][1]
        for y in range(self.h):
            if not any(any_[y * q:y * q + q]): continue
            for x in range(self.w):
                if self.px[y][x] is None: continue
                n = 0; acc = [0, 0, 0]
                for k in range(q):
                    left = (1 << q) - 1
                    for c, m in masks:
                        hit = m[y * q + k] >> x * q & left
                        if hit: b = bin(hit).count('1'); n += b; left &= ~hit; acc = [a + b * v for a, v in zip(acc, c)]
                if not n: continue
                old = self.px[y][x]
                if old or self.op0: bg = self.pal[old]; acc = [a + (q * q - n) * v for a, v in zip(acc, bg)]; n = q * q
                elif n * 2 < q * q: continue
                self.px[y][x] = self.near(tuple(round(a / n, 1) for a in acc))
    def store(self, out):
        for a, w, h, x, y in self.p:
            rb = w * self.b // 8
            for r in range(h):
                v = 0
                for i in self.px[y + r][x:x + w]: v = v << self.b | i
                out[2 * a + r * rb:2 * a + (r + 1) * rb] = v.to_bytes(rb, 'big')
    def rgba(self):
        o = bytearray()
        for r in self.px:
            for i in r: o += bytes((0, 0, 0, 0)) if i is None or (not i and not self.op0) else bytes(int(v * 255 / 31) for v in self.pal[i]) + b'\xff'
        return self.w, self.h, o

WHITE = hexc('ffffff'); BROWN = hexc('834a18'); PINK = hexc('ff7bbd'); BLUE = hexc('6a9cff')

def main():
    if len(sys.argv) < 4: sys.exit(__doc__)
    d = open(sys.argv[1], 'rb').read(); font = Font(sys.argv[2]); out = bytearray(d); shown = []
    if d[:14] != b'GP-SPIF-HEADER' or d[ex.ARCHIVE:ex.ARCHIVE + 4] != b'GARC': sys.exit('not a Puni Tapi-chan flash dump')
    L = {t: (p, n) for t, p, n in ex.walk(d, ex.ARCHIVE)}; W = lambda t: ex.words(d, *L[t]); pal = lambda t: W(t)[1:]
    def done(name, c): c.store(out); shown.append((name, c.rgba()))
    # names: runs of equal sprites in the shared blob, one palette each (the same walk as extract.py)
    at = L[(0, 0)][0] // 2; group = lambda k: sorted(t for t in L if t[:2] == (0, k) and len(t) == 3)
    def run(sp, count):
        nonlocal at; fr, top = ex.sprite(W(sp)); x0 = min(q[1] for q in fr[0]); y0 = min(q[2] for q in fr[0]); r = []
        for _ in range(count):
            r.append(([(at + t * 8, ex.SIZES[a >> 4 & 3], ex.SIZES[a >> 6 & 3], x - x0, y - y0) for t, x, y, a in fr[0]], ex.BPP[fr[0][0][3] & 3])); at += top
        return r
    def style(c): # letters and outline in the label's own two main colours
        n = {}
        for r in c.px:
            for i in r:
                if i: n[i] = n.get(i, 0) + 1
        dark = min(n, key=lambda i: sum(c.pal[i]) - n[i] / 20); return c.pal[dark]
    run((0, 1, 0), 107); names = run((0, 2, 0), 107); run((0, 3, 0), 107); run((0, 6, 0), 57); run((0, 7, 0), 57); drinks = run((0, 8, 0), 58); run((0, 4, 33), 27); things = run((0, 5, 0), 27)
    for kind, items, texts, ps in (('name', names, CHARACTERS, group(2)[1:]), ('drink', drinks, DRINKS, group(8)[1:]), ('thing', things, INGREDIENTS, group(5)[1:])):
        if len(items) != len(texts): sys.exit('%s: %d pictures, %d texts' % (kind, len(items), len(texts)))
        for i, ((pieces, bpp), s) in enumerate(zip(items, texts)):
            if kind == 'name' and not i: continue
            c = Canvas(d, pieces, bpp, pal(ps[min(i, len(ps) - 1)])); ink = style(c); c.clear(); rings = [(ink, 0), (WHITE, 1)]
            if kind == 'name':
                if s: c.text(font, s, 36, 10, 11.5, rings, thin=.3); c.text(font, TAPI, 36, 21, 11.5, rings, thin=.3)
                else: c.text(font, TAPI, 36, 16, 11.5, rings, thin=.3)
            else: c.text(font, s if s == '????' or kind == 'thing' else s + ' Tea', c.w / 2, 12, 12.5, rings, thin=.32)
            done('%s%03d' % (kind, i), c)
    from labels import draw
    draw(globals(), locals(), done)
    # the patch: "PTEN", count, a hash of the original words it replaces, then runs of {u32 word offset, u16 n, n words}; runs closer than 4 words are joined
    old, new = struct.unpack('<%dH' % (len(d) // 2), d), struct.unpack('<%dH' % (len(d) // 2), bytes(out)); runs = []
    for i in range(len(old)):
        if old[i] != new[i]:
            if runs and i - runs[-1][1] < 4 and i - runs[-1][0] < 60000: runs[-1][1] = i + 1
            else: runs.append([i, i + 1])
    h = 2166136261
    for a, e in runs:
        for v in old[a:e]: h = (h ^ v) * 16777619 & 0xffffffff
    b = b'PTEN' + struct.pack('<II', len(runs), h) + b''.join(struct.pack('<IH', a, e - a) + struct.pack('<%dH' % (e - a), *new[a:e]) for a, e in runs)
    os.makedirs(os.path.dirname(os.path.abspath(sys.argv[3])), exist_ok=True); open(sys.argv[3], 'wb').write(b); print(len(runs), 'runs,', len(b), 'bytes')
    if len(sys.argv) > 4:
        for n, (w, h, px) in shown: ex.png(os.path.join(sys.argv[4], n + '.png'), w, h, px)
if __name__ == '__main__': sys.path.insert(0, HERE); main()
