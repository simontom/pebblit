"""Scene sprites: Dewstone, riverbank background, waterline, leaf blanket, and moss bed."""
import math

from .draw import bayer, blank, outline_shape

DEW_W, DEW_H = 32, 20
BG_W, BG_H = 80, 48
WATER_Y = 22


def dewstone(state):
    """state: 'dark' (seam unlit), 'glow' (seam lit), 'eyes' (crack-eyes open, seam lit).
    A smooth, plain, wet river stone: flat, much wider than tall, its base in the water."""
    w, h = DEW_W, DEW_H
    img = blank(w, h)
    cx, rx = 15.5, 14.6
    ry_top, ry_bot = 9.0, 5.6   # domed back, flat underside (it rests in the riverbed)
    bottom = 18.6
    cy = bottom - ry_bot
    ry = ry_top
    p = 2.25

    def inside(x, y):
        u = (x - cx) / rx
        v = (y - cy) / (ry_top if y < cy else ry_bot)
        # asymmetric: the left shoulder is fuller, the right end slopes lower (a real river stone)
        if v < 0:
            v *= 1.0 + 0.16 * u
        return abs(u) ** p + abs(v) ** p <= 1.0

    mask = [[inside(x + 0.5, y + 0.5) for x in range(w)] for y in range(h)]
    L = (-0.42, -0.75, 0.5)
    ln = math.sqrt(sum(c * c for c in L))
    L = tuple(c / ln for c in L)
    for y in range(h):
        for x in range(w):
            if not mask[y][x]:
                continue
            u = (x + 0.5 - cx) / rx
            v = (y + 0.5 - cy) / (ry_top if y + 0.5 < cy else ry_bot)
            z = math.sqrt(max(0.0, 1.0 - min(1.0, u * u + v * v)))
            n = (u, v, z * 1.1)
            nn = math.sqrt(sum(c * c for c in n)) or 1.0
            s = sum(a * b / nn for a, b in zip(n, L))
            d = (bayer(x, y) - 0.5) * 0.10
            c = 5 if s + d > 0.66 else (4 if s + d > 0.25 else 3)
            sv = v - 0.08 * u * u
            if c != 5 and abs(sv - 0.40) < 0.06 and (x + y) % 2 == 0:
                c = 7
            # big wet sheen across the top
            hv = v + 0.22 * u * u
            if -0.86 < hv < -0.58 and -0.7 < u < 0.35 and bayer(x, y) < 0.85 - abs(u + 0.18) * 1.0:
                c = 8
            # submerged base: pale water tint
            if v > 0.62 and bayer(x, y) < (v - 0.62) * 2.2:
                c = 11
            img[y][x] = c
    out = [row[:] for row in img]
    for y in range(h):
        for x in range(w):
            if mask[y][x] and any(not (0 <= x + dx < w and 0 <= y + dy < h and mask[y + dy][x + dx])
                                  for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                v = (y + 0.5 - cy) / ry
                out[y][x] = 1 if v > -0.62 or (x + y) % 3 == 0 else 2
    img = out
    # wet glints / droplets sitting on top
    for (x, y) in ((9, 6), (12, 5), (7, 8)):
        if mask[y][x]:
            img[y][x] = 9
    # seam on the right flank
    sx0, sy0 = int(cx) + 8, int(cy) - 6
    seam = [(sx0, sy0), (sx0 + 1, sy0 + 1), (sx0 + 1, sy0 + 2), (sx0 + 2, sy0 + 3), (sx0 + 2, sy0 + 4)]
    for i, (x, y) in enumerate(seam):
        if state == "dark":
            img[y][x] = 2 if i in (0, 4) else 1
        else:
            img[y][x] = 14 if i == 1 else 10
    if state == "glow":
        # faint warm bloom next to the seam
        for (x, y) in ((sx0 + 1, sy0), (sx0 + 3, sy0 + 3)):
            if img[y][x] in (3, 4, 5, 7):
                img[y][x] = 6
    if state == "eyes":
        fy = int(cy) - 1
        for ex in (int(cx) - 6, int(cx) + 3):
            for dx, dy in ((-1, 1), (0, 0), (1, 0), (2, 1)):
                img[fy + dy][ex + dx] = 15
            img[fy - 1][ex] = 9
        img[fy + 3][int(cx) - 2] = 15
        img[fy + 3][int(cx)] = 15
        img[fy + 4][int(cx) - 1] = 15
    return img


def riverbank():
    img = [[0] * BG_W for _ in range(BG_H)]
    for y in range(BG_H):
        for x in range(BG_W):
            t = bayer(x, y)
            if y < WATER_Y:
                g = y / (WATER_Y - 1)  # 0 top .. 1 horizon
                if g < 0.45:
                    c = 1 if g / 0.45 < t * 0.9 + 0.05 else 2
                    c = 1 if g < 0.18 else c
                else:
                    c = 2 if (g - 0.45) / 0.55 < t else 3
                # soft sun glow near the horizon, right of centre
                dx, dy = (x - 56) / 10.0, (y - (WATER_Y - 2)) / 4.0
                if dx * dx + dy * dy < 1.0 and t < 0.6:
                    c = 15
            else:
                d = (y - WATER_Y) / (BG_H - WATER_Y)
                c = 9 if d < 0.55 else (8 if d > 0.8 or t < (d - 0.55) * 3 else 9)
                # sky reflection streaks near the horizon
                if d < 0.25 and (x * 7 + y * 3) % 11 < 3:
                    c = 13
                # sun glitter path
                if d < 0.22 and abs(x - 56) < 7 - d * 20 and (x * 3 + y * 5) % 7 == 0:
                    c = 10
            img[y][x] = c
    # far hills
    for x in range(BG_W):
        top = int(WATER_Y - 4 - 2.2 * math.sin(x / 9.0 + 0.6) - 1.4 * math.sin(x / 4.3 + 2.0))
        for y in range(max(0, top), WATER_Y):
            img[y][x] = 4
    # far bank: a strip of moss with reeds on the left and right
    for x in range(BG_W):
        img[WATER_Y - 1][x] = 5
        img[WATER_Y][x] = 5 if (x % 5) else 14
    for rx in (3, 6, 8, 11, 66, 69, 71, 74, 77):
        hgt = 4 + (rx * 7) % 4
        for y in range(WATER_Y - hgt, WATER_Y):
            img[y][rx] = 14
        img[WATER_Y - hgt][rx] = 6
    # foreground moss mounds in the bottom corners (frame the pet)
    for y in range(BG_H):
        for x in range(BG_W):
            for (mx, my, rx_, ry_) in ((-6, 50, 22, 12), (86, 51, 20, 11)):
                u, v = (x + 0.5 - mx) / rx_, (y + 0.5 - my) / ry_
                r = u * u + v * v
                if r < 1.0:
                    top = v < -0.75 + 0.15 * math.sin(x * 1.7)
                    img[y][x] = 7 if top and bayer(x, y) < 0.7 else (6 if r > 0.35 or bayer(x, y) < 0.5 else 5)
    # little lit specks on the moss
    for (x, y) in ((4, 42), (9, 39), (13, 44), (70, 41), (75, 44), (66, 45)):
        img[y][x] = 12
    return img


def waterline(frame):
    """Foreground ripple drawn over the pet's base (half-submerged look). 48x4.
    Mostly transparent: a wavy water edge with foam caps, not a solid shelf."""
    w, h = 48, 4
    img = [[0] * w for _ in range(h)]
    for x in range(w):
        edge = abs(x - w / 2 + 0.5) / (w / 2)
        if edge > 0.96:
            continue
        wave = 1 + int(round(0.6 + 0.6 * math.sin((x + frame * 2) * 0.9)))
        if edge > 0.8:
            wave += 1  # taper at the ends
        for y in range(wave, h):
            img[y][x] = 9 if y == h - 1 else 10
        if wave < h and (x + frame) % 3 != 2 and edge < 0.88:
            img[wave][x] = 11  # foam along the crest
    return img


def leaf_blanket():
    """A big soft leaf draped over the lower body (Dormant). Bank 0. 42x9.
    The leaf arches over the body: its middle is high, the rounded base (left, with a curled
    stem) and the pointed tip (right) droop down the flanks."""
    w, h = 42, 9
    img = blank(w, h)
    x0, x1 = 2, 41

    def centre(t):
        return 5.0 - 1.4 * math.sin(math.pi * t)

    def half(t):
        # rounder at the base, pointed at the tip
        return 4.3 * math.sin(math.pi * min(1.0, t ** 0.85)) ** 0.5

    for x in range(x0, x1 + 1):
        t = (x + 0.5 - x0) / (x1 + 1 - x0)
        c, hw = centre(t), half(t)
        for y in range(h):
            if c - hw <= y + 0.5 <= c + hw * 0.95:
                img[y][x] = 13
    # two-tone halves: the upper half catches the light (felt-soft dither), the lower half is deeper
    for y in range(h):
        for x in range(w):
            if img[y][x] == 13:
                t = (x + 0.5 - x0) / (x1 + 1 - x0)
                if y + 0.5 < centre(t) and bayer(x, y) < 0.78:
                    img[y][x] = 14
    # midrib and side veins (light), running toward the tip
    for x in range(x0 + 2, x1 - 2):
        t = (x + 0.5 - x0) / (x1 + 1 - x0)
        y = int(centre(t) + 0.3)
        if img[y][x]:
            img[y][x] = 14
        if x % 6 == 3:
            for k in (1, 2):
                for yy in (y - k, y + k):
                    xx = x - k
                    if 0 <= yy < h and img[yy][xx] in (13, 14):
                        img[yy][xx] = 14 if yy > y else 13
    img = outline_shape(img, 8)
    # curled stem at the base
    for (x, y) in ((1, 6), (0, 7), (0, 8), (1, 8)):
        img[y][x] = 8
    return img


def moss_bed():
    """A soft pillow of moss to sit in, drawn over the pet's base. Env bank. 46x10.
    Two plump shoulders with a gentle dip in the middle where the pet sits; scalloped mossy top."""
    w, h = 46, 10
    img = blank(w, h)
    cx = w / 2
    tops, bots = [], []
    for x in range(w):
        u = (x + 0.5 - cx) / cx                      # -1 .. 1
        e = (1 - abs(u)) * cx                        # px from the nearest end
        if abs(u) < 0.78:
            top = 4.8 - 3.6 * (abs(u) / 0.78) ** 2   # cradle: low in the middle, plump rims
        else:
            top = 1.2
        if e < 5:
            top = max(top, 1.2 + (5 - math.sqrt(max(0.0, 25 - (5 - e) ** 2))))
        k = ((x + 1) % 5 - 2.0) / 2.6
        top += 1.3 * (1 - math.sqrt(max(0.0, 1 - k * k)))                # round moss tufts
        bot = h - 0.4 - ((4.5 - math.sqrt(max(0.0, 4.5 ** 2 - (4.5 - e) ** 2))) if e < 4.5 else 0)
        tops.append(top)
        bots.append(bot)
    for y in range(h):
        for x in range(w):
            if tops[x] <= y + 0.5 <= bots[x]:
                img[y][x] = 6
    for y in range(h):
        for x in range(w):
            if not img[y][x]:
                continue
            d = y + 0.5 - tops[x]
            if d < 2.4 and bayer(x, y) < 0.95 - d * 0.32:
                img[y][x] = 7
            elif y >= h - 3 and bayer(x, y) < (y - (h - 4)) * 0.33:
                img[y][x] = 5
    # outline: deep moss on the sides and bottom; the scallop valleys get a dark tick
    out = outline_shape(img, 5)
    for y in range(h):
        for x in range(w):
            if out[y][x] == 5 and img[y][x] == 7 and (x % 4) not in (0, 3):
                out[y][x] = 7      # keep the lit tops of the scallops soft
    img = out
    for (x, y) in ((7, 6), (15, 7), (30, 7), (38, 6), (22, 8), (11, 4), (34, 4)):
        if img[y][x] in (6, 7):
            img[y][x] = 12
    return img
