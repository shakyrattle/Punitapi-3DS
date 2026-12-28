# SPDX-License-Identifier: GPL-2.0-or-later
"""The words on buttons, banners, how-to-play cards and backgrounds. Used by english.py."""
def draw(G, V, done):
    Canvas, LABELS, ex, hexc = G['Canvas'], G['LABELS'], G['ex'], G['hexc']; d, font, L, W, pal = (V[k] for k in ('d', 'font', 'L', 'W', 'pal'))
    WHITE, BROWN, PINK, BLUE = G['WHITE'], G['BROWN'], G['PINK'], G['BLUE']
    def label(n): b, p, q = LABELS[n]; return Canvas(d, q, b, pal(p))
    def banner(n, s, em, rings, base=None, cx=None):
        c = label(n); c.clear(); rows = s.split('/')
        for i, r in enumerate(rows): c.text(font, r, cx or c.w / 2, (base or c.h / 2 + em * .35) + i * em * 1.12, em, rings)
        done(n, c)
    def rgbs(ink, line): return [(hexc(ink), 0), (WHITE, 1.4), (hexc(line), 1), (WHITE, 1)]
    red = rgbs('ff0094', 'ff5a94'); orange = rgbs('ff9400', 'ff9400')
    banner('start', 'Start!', 22, red); banner('nice', 'Nice!', 21, red); banner('go', 'Go!', 22, red); banner('memorize', 'Memorize!', 20, red)
    banner('miss', 'Miss!', 22, rgbs('006aff', '2983ff')); banner('thanks', 'Thank you!', 20, rgbs('ff7bbd', 'ff9cc5'))
    banner('mixing', 'Mixing/Time!', 24, orange, base=28); banner('kitchen', 'Kitchen', 28, orange, base=30)
    banner('love', 'Love you!', 21, [(hexc('ffe6ff'), .3), (hexc('ff00ff'), 1.5)])
    banner('hundred', '100/Friends!', 19.5, rgbs('ff52b4', 'ff8bcd'), base=20)
    # white boxes with brown writing
    for n, s in (('drinkq', 'Drink?'), ('iceq', 'Ice?'), ('sugarq', 'Sugar?')):
        c = label(n); c.clear(to=c.near(WHITE)); c.text(font, s, 32, 12.5, 14.5, [(BROWN, 0)], thin=.25); done(n, c)
    for n, s, x in (('mytapi', 'My Tapi?', 17), ('remove', 'Remove?', 0), ('nothing', 'Nothing here?', 0)):
        c = label(n); c.clear(x=x); c.text(font, s, (x + c.w) / 2, 12, 12.5, [(BROWN, 0), (WHITE, .8)], maxw=c.w - x, thin=.3); done(n, c)
    c = label('okq'); c.clear(); c.text(font, 'All set?', 40, 12.5, 14.5, [(PINK, 0), (WHITE, 1.2)], thin=.2); done('okq', c)
    # buttons: (left, top) of the pill
    for n, s, x, y in (('cancel', 'Cancel', 5, 6), ('buy', 'Buy', 5, 6), ('ok', 'OK', 5, 6), ('no', 'No', 1, 1), ('yes', 'Yes', 1, 1)):
        for i, ink in enumerate((BLUE, PINK)):
            c = label(n + str(i)); c.clear(x + 7, y + 4, 40, 13, to=c.near(WHITE)); c.text(font, s, x + 27, y + 15, 14, [(ink, 0)], thin=.2); done(n + str(i), c)
    for i in range(1, 6):
        c = label('rank%d' % i); c.clear(10, 10, 21, 12, to=c.near(WHITE)); c.text(font, 'Rank', 20.5, 19.5, 11.5, [(hexc('ff5aac'), 0)], maxw=24, thin=.42); done('rank%d' % i, c)
    c = label('special'); c.clear(10, 10, 22, 22, to=c.near(WHITE)); c.text(font, 'SP', 20.5, 26, 16, [(hexc('ff5aac'), 0)]); done('special', c)
    c = label('birthday'); c.clear(0, 0, 92); c.text(font, 'Birthday', 44, 21, 18.5, [(WHITE, 0), (hexc('ff6a8b'), 1.5), (hexc('ffdee6'), .8)], maxw=88); done('birthday', c)
    c = label('reset'); c.clear(); c.text(font, 'Reset', 36, 21, 19, [(WHITE, 0), (hexc('4a94ff'), 1.5)]); done('reset', c)
    # how-to-play cards
    for i, straw in enumerate((0, 0, 1, 0, 1, 0), 1):
        c = label('tut%d' % i); w = c.near(WHITE); c.clear(8, 20, 112, 29 if i == 4 else 33, to=w); y = 31 if i == 4 else 33
        c.text(font, 'Use the straw' if straw else 'Use the buttons', 64, y, 14.5, [(hexc('ff5a83'), 0)], thin=.2); c.text(font, 'in this game!', 64, y + 14, 14.5, [(hexc('ff5a83'), 0)], thin=.2)
        if i in (2, 6):
            c.clear(8, 63, 112, 12, to=w); black = [(hexc('202020'), 0)]
            for s, x in (('Pick', 28), ('OK', 63), ('Undo', 100)) if i == 2 else (('Pick', 33), ('OK', 63)): c.text(font, s, x, 73, 12, black, thin=.25)
        done('tut%d' % i, c)
    # backgrounds: a map of square tiles; the tiles that carry text are used once each
    def back(m, tiles, size, bpp, p, op0):
        w = W(m); a = L[tiles][0] // 2; z = size * size * bpp // 16; seen = {}
        cells = [(a + (v - 1) * z, size, size, i % w[0] * size, i // w[0] * size) for i, v in enumerate(w[2:]) if v]
        c = Canvas(d, cells, bpp, pal(p), op0); c.w, c.h = max(c.w, w[0] * size), c.h; c.px = [r + [None] * (c.w - len(r)) for r in c.px]; return c
    def finish(n, c): # a tile used twice must not have been given two different pictures
        t = {}
        for a, w, h, x, y in c.p:
            q = [r[x:x + w] for r in c.px[y:y + h]]
            if t.setdefault(a, q) != q: raise SystemExit(n + ': shared tile changed')
        done(n, c)
    c = back((14, 1), (14, 0), 32, 4, (14, 2), True); c.clear(30, 7, 68, 22, to=lambda x, y: c.px[3][x])
    c.text(font, 'Drinks', 64, 24, 19, [(WHITE, 0), (hexc('b46aff'), 1.4)]); finish('bg_drinks', c)
    c = back((30, 1), (30, 0), 16, 4, (30, 2), True); c.clear(8, 7, 72, 23, to=lambda x, y: c.px[3][x])
    c.text(font, 'Work', 40, 25, 20, [(WHITE, 0), (hexc('ff9c29'), 1.5)]); finish('bg_work', c)
    c = back((38, 1), (38, 0), 16, 4, (38, 2), True); c.clear(35, 7, 66, 13, to=c.near(WHITE)); c.text(font, 'Database', 66, 17, 14, [(BROWN, 0)], thin=.2)
    old = [r[:] for r in c.px]
    for s, x, y, w in (('Tapi-chan', 32, 85, 54), ('Drinks', 93, 85, 32), ('Ingredients', 32, 142, 26)):
        x0, y0 = x - w // 2 - 2, y - 11; best = None      # erase with the dot pattern, copied from the shift that fits the surroundings best
        for sy in range(-60, 61):
            for sx in range(-30, 31):
                if abs(sy) < 15 or not (50 > y0 + sy or True): continue
                ok = 0
                for X in range(x0 - 3, x0 + w + 7):
                    for Y in (y0 - 2, y0 - 1, y0 + 15, y0 + 16):
                        if 32 <= Y + sy < 150 and 0 <= X + sx < 128 and 0 <= X < 128: ok += old[Y][X] == old[Y + sy][X + sx]
                src = [old[Y + sy][X + sx] for Y in range(y0, y0 + 15) for X in range(max(0, x0), min(128, x0 + w + 4)) if 32 <= Y + sy < 150 and 0 <= X + sx < 128]
                n = len(set(src)); full = len(src) == 15 * (min(128, x0 + w + 4) - max(0, x0)); dark = sum(sum(c.pal[v]) < 55 for v in src)
                if full and not dark and (best is None or ok > best[0]): best = (ok, sx, sy)
        _, sx, sy = best; c.clear(x0, y0, w + 4, 15, to=lambda X, Y: old[Y + sy][X + sx]); long = len(s) > 10; c.text(font, s, 28 if long else x, y, 10.5 if long else 11.5, [(BROWN, 0), (WHITE, 1)], maxw=54, thin=.3)
    finish('bg_database', c)
    ring = [(WHITE, .2)]
    c = back((39, 1), (39, 0), 16, 4, (39, 2), True); keep = (c.px[1][34], c.near(hexc('d59cff'))); c.clear(36, 0, 56, 15, to=keep[0]); c.clear(36, 15, 56, 5, to=lambda x, y: c.px[y][x] if c.px[y][x] in keep else keep[0]); c.text(font, 'Menu', 64, 14, 15, ring); finish('bg_menu', c)
    c = label('menu'); c.clear(36, 0, 56, 16, to=c.near(hexc('c58bff'))); c.text(font, 'Menu', 64, 14, 15, ring); done('menu', c)
    for m, s, base in ((3, "Today's date?", 17), (4, 'Time now?', 17), (5, 'Your birthday?', 17), (6, 'Erase all/your saved/data?', 20), (7, 'Are you/sure?', 35), (8, 'Data/erased.', 35)):
        c = back((43, m), (43, 1), 16, 4, (43, 9), False); ink = {}
        for r in c.px[:24 if m < 6 else 64]:
            for i in r:
                if i and sum(c.pal[i]) < 86: ink[i] = ink.get(i, 0) + 1
        ink = c.pal[max(ink, key=ink.get)]; c.clear(h=24 if m < 6 else 64)
        for k, r in enumerate(s.split('/')): c.text(font, r, 62 if m == 3 else 64, base + 19 * k, 16 if m > 5 else 15, [(ink, 0), (WHITE, 1.3)], thin=.15)
        finish('bg_ask%d' % m, c)
    # title: small line, big name, "-chan"
    c = back((5, 1), (5, 0), 32, 6, (5, 2), False); c.clear(); blue = hexc('0062c5')
    c.text(font, 'Mazemaze Mix!', 60, 10, 13, [(blue, 0), (WHITE, 1.1)], thin=.2)
    c.text(font, 'Punitapi', 46, 37, 25, [(hexc('fff631'), 0), (blue, 1.6)], maxw=91); c.text(font, '-chan', 108, 37, 14.5, [(hexc('fff631'), 0), (blue, 1.3)], maxw=38); finish('bg_title', c)
