"""Pebblit M0 art generator (drawn from scratch, procedurally).

Writes:
  src/gen/m0_art.h / m0_art.cpp   palette (3 banks x 16) + 4bpp sprites
  art/palette.gpl                 GIMP palette of the 48 colours
  art/m0_preview.png              2x preview: scene, all frames, silhouette, palette

Run from firmware/:  python tools/gen_m0_art.py
No third-party modules (PNG is written with zlib).
"""
import math
import os
import struct
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# ---------------------------------------------------------------- palette
# Bank 0 = UI (fb 0-15), bank 1 = environment (16-31), bank 2 = creature (32-47).
# Local index 0 is transparent in sprites; in bank 0 it is also the screen black.
UI = [
    (0, 0, 0),         # 0 black / transparent
    (244, 240, 250),   # 1 text
    (44, 38, 78),      # 2 soft-key cell
    (128, 112, 196),   # 3 soft-key cell, held
    (236, 84, 96),     # 4 warning
    (255, 255, 255),   # 5 highlight white
    (156, 150, 190),   # 6 dim text
    (26, 22, 48),      # 7 status strip
    (60, 52, 100),     # 8 cell border
    (255, 214, 120),   # 9 accent
    (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0),
]
ENV = [
    (0, 0, 0),         # 0 transparent
    (74, 62, 132),     # 1 sky high (dusk violet)
    (150, 104, 168),   # 2 sky mid (mauve)
    (246, 168, 150),   # 3 sky low (peach)
    (104, 86, 150),    # 4 far hills
    (40, 92, 96),      # 5 moss dark
    (76, 150, 126),    # 6 moss teal
    (138, 204, 158),   # 7 moss light
    (44, 70, 136),     # 8 water deep
    (76, 112, 176),    # 9 water mid
    (140, 172, 220),   # 10 water light
    (226, 238, 250),   # 11 foam
    (255, 236, 150),   # 12 glow-speck
    (196, 128, 160),   # 13 sky reflection (pink)
    (58, 122, 96),     # 14 reed
    (255, 214, 170),   # 15 sun glow
]
CREATURE = [
    (0, 0, 0),         # 0 transparent
    (70, 54, 118),     # 1 outline deep blue-violet
    (112, 96, 168),    # 2 outline soft (fuzz tips)
    (158, 152, 206),   # 3 stone shadow (lavender)
    (196, 196, 232),   # 4 stone mid
    (228, 226, 246),   # 5 stone light
    (255, 240, 226),   # 6 warm fuzz highlight
    (178, 170, 220),   # 7 strata tone
    (246, 252, 255),   # 8 wet highlight
    (255, 255, 255),   # 9 eye glint
    (255, 184, 92),    # 10 seam amber (mood, animated by LUT)
    (150, 222, 255),   # 11 seam pale blue
    (255, 140, 132),   # 12 seam coral
    (204, 164, 255),   # 13 seam lavender
    (140, 242, 218),   # 14 crystal accent
    (66, 50, 104),     # 15 eye dark
]
BANKS = [UI, ENV, CREATURE]

BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def bayer(x, y):
    return (BAYER4[y & 3][x & 3] + 0.5) / 16.0


# ---------------------------------------------------------------- Pebbling
SPR_W, SPR_H = 40, 26


def pebbling(breath, blink):
    """breath 0 = rest, 1 = fuzz puffed out (wider, a touch lower)."""
    w, h = SPR_W, SPR_H
    img = [[0] * w for _ in range(h)]
    bottom = 24.6
    rx = 16.2 + 0.7 * breath
    ry = 10.2 - 0.6 * breath
    cx, cy = 19.5, bottom - ry
    p = 2.4  # superellipse: plump pebble, flatter than an ellipse
    phase = 0.35 * breath

    def inside(x, y):
        u, v = (x - cx) / rx, (y - cy) / ry
        th = math.atan2(v, u)
        fuzz = 1.0 + 0.032 * math.sin(9 * th + phase) + 0.018 * math.sin(17 * th + 1.3 + phase)
        if v > 0.55:
            fuzz = 1.0 + (fuzz - 1.0) * 0.3  # the underside rests on the riverbed: smoother
        return (abs(u) ** p + abs(v) ** p) <= fuzz ** p

    mask = [[inside(x + 0.5, y + 0.5) for x in range(w)] for y in range(h)]

    L = (-0.42, -0.72, 0.55)
    ln = math.sqrt(sum(c * c for c in L))
    L = tuple(c / ln for c in L)
    for y in range(h):
        for x in range(w):
            if not mask[y][x]:
                continue
            u, v = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            z = math.sqrt(max(0.0, 1.0 - min(1.0, u * u + v * v)))
            n = (u, v, z * 1.2)
            nn = math.sqrt(sum(c * c for c in n)) or 1.0
            s = sum(a * b / nn for a, b in zip(n, L))
            d = (bayer(x, y) - 0.5) * 0.16  # felt texture: dithered ramp
            if s + d > 0.62:
                c = 5
            elif s + d > 0.22:
                c = 4
            else:
                c = 3
            # strata bands: faint, curved with the body
            sv = v - 0.10 * u * u
            if c != 5 and (abs(sv - 0.36) < 0.05 or abs(sv - 0.62) < 0.05) and (x + y) % 2 == 0:
                c = 7
            # wet highlight band along the top
            hv = v + 0.18 * u * u
            if -0.80 < hv < -0.62 and -0.62 < u < 0.30 and bayer(x, y) < 0.8 - abs(u + 0.15) * 1.1:
                c = 8
            img[y][x] = c

    # warm fuzz glints top-left
    for (gx, gy) in [(-0.55, -0.45), (-0.35, -0.62), (-0.70, -0.20)]:
        x, y = int(cx + gx * rx), int(cy + gy * ry)
        if mask[y][x]:
            img[y][x] = 6

    # outline: boundary pixels. Lower half deep (grounded), upper half soft (fluffy).
    out = [row[:] for row in img]
    for y in range(h):
        for x in range(w):
            if not mask[y][x]:
                continue
            edge = any(
                not (0 <= x + dx < w and 0 <= y + dy < h and mask[y + dy][x + dx])
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))
            )
            if edge:
                v = (y + 0.5 - cy) / ry
                out[y][x] = 1 if v > -0.35 or (x + y) % 3 == 0 else 2
    img = out

    # face: crack-eyes, slightly above centre, wide apart (cute proportions)
    fy = int(round(cy + 0.5))
    for ex in (int(cx) - 6, int(cx) + 6):
        if blink:
            for dx in range(-2, 3):
                img[fy + 1][ex + dx] = 15
        else:
            # happy crescent: an upturned crack, with one glint pixel
            for dx, dy in ((-2, 1), (-1, 0), (0, 0), (1, 0), (2, 1)):
                img[fy + dy][ex + dx] = 15
            img[fy - 1][ex - 1] = 9
    # tiny smile between the eyes, low
    sx = int(cx)
    img[fy + 3][sx - 1] = 15
    img[fy + 3][sx + 1] = 15
    img[fy + 4][sx] = 15

    # glow-seam: thin diagonal crystal seam on the right flank (the mood light)
    seam = [(int(cx) + 10, fy - 5), (int(cx) + 11, fy - 4), (int(cx) + 11, fy - 3),
            (int(cx) + 12, fy - 2), (int(cx) + 12, fy - 1), (int(cx) + 13, fy)]
    for i, (x, y) in enumerate(seam):
        if mask[y][x] and img[y][x] not in (1, 2):
            img[y][x] = 14 if i == 2 else 10
    return img


# ---------------------------------------------------------------- riverbank
BG_W, BG_H = 80, 48
WATER_Y = 22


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


# ---------------------------------------------------------------- output
def pack4(img):
    out = []
    for row in img:
        r = row + [0] * (len(row) % 2)
        for i in range(0, len(r), 2):
            out.append((r[i] << 4) | r[i + 1])
    return out


def c_array(name, data):
    lines = []
    for i in range(0, len(data), 24):
        lines.append("    " + ", ".join("0x%02x" % b for b in data[i:i + 24]) + ",")
    return "static const uint8_t %s[] = {\n%s\n};\n" % (name, "\n".join(lines))


def write_png(path, rgb_rows):
    h, w = len(rgb_rows), len(rgb_rows[0])
    raw = b"".join(b"\x00" + bytes(c for px in row for c in px) for row in rgb_rows)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main():
    frames = {
        "pebbling_rest": pebbling(0, False),
        "pebbling_puff": pebbling(1, False),
        "pebbling_rest_blink": pebbling(0, True),
        "pebbling_puff_blink": pebbling(1, True),
    }
    bg = riverbank()
    wl = [waterline(0), waterline(1)]

    sprites = [(k, v, 2) for k, v in frames.items()]
    sprites += [("riverbank", bg, 1), ("waterline0", wl[0], 1), ("waterline1", wl[1], 1)]

    os.makedirs(os.path.join(ROOT, "src", "gen"), exist_ok=True)
    os.makedirs(os.path.join(ROOT, "art"), exist_ok=True)
    hdr = ["// GENERATED by tools/gen_m0_art.py - do not edit.", "#pragma once", "#include <cstdint>", "",
           "namespace art {", "",
           "struct Sprite {", "  uint8_t w, h;", "  uint8_t bank;          // palette bank (0 UI, 1 env, 2 creature)",
           "  const uint8_t* px;      // 4bpp, high nibble first, rows padded to whole bytes", "};", "",
           "extern const uint8_t kPalette[48][3];", ""]
    src = ["// GENERATED by tools/gen_m0_art.py - do not edit.", '#include "m0_art.h"', "", "namespace art {", ""]
    src.append("const uint8_t kPalette[48][3] = {")
    for bi, bank in enumerate(BANKS):
        src.append("    // bank %d" % bi)
        for c in bank:
            src.append("    {%d, %d, %d}," % c)
    src.append("};\n")
    for name, img, bank in sprites:
        src.append(c_array("k_" + name + "_px", pack4(img)))
        src.append("const Sprite %s = {%d, %d, %d, k_%s_px};\n" % (name, len(img[0]), len(img), bank, name))
        hdr.append("extern const Sprite %s;" % name)
    hdr += ["", "}  // namespace art", ""]
    src += ["}  // namespace art", ""]
    with open(os.path.join(ROOT, "src", "gen", "m0_art.h"), "w", newline="\n") as f:
        f.write("\n".join(hdr))
    with open(os.path.join(ROOT, "src", "gen", "m0_art.cpp"), "w", newline="\n") as f:
        f.write("\n".join(src))

    with open(os.path.join(ROOT, "art", "palette.gpl"), "w", newline="\n") as f:
        f.write("GIMP Palette\nName: Pebblit\nColumns: 16\n#\n")
        for bi, bank in enumerate(BANKS):
            for i, c in enumerate(bank):
                f.write("%3d %3d %3d\tbank%d_%d\n" % (c[0], c[1], c[2], bi, i))

    # preview: scene at 4x (screen 2x * 2), then each frame, silhouettes, palette
    S = 4
    def rgb(bank, i):
        return BANKS[bank][i]

    scene = [[rgb(1, bg[y][x]) for x in range(BG_W)] for y in range(BG_H)]
    px0, py0 = (BG_W - SPR_W) // 2, 40 - 24
    def stamp(canvas, img, bank, ox, oy, sil=False):
        for y, row in enumerate(img):
            for x, c in enumerate(row):
                if c and 0 <= oy + y < len(canvas) and 0 <= ox + x < len(canvas[0]):
                    canvas[oy + y][ox + x] = (20, 20, 20) if sil else rgb(bank, c)
    stamp(scene, frames["pebbling_rest"], 2, px0, py0)
    stamp(scene, wl[0], 1, (BG_W - 48) // 2, 38)

    width = max(BG_W * S, 5 * SPR_W * 2)
    rows = []
    for y in range(BG_H * S):
        r = [scene[y // S][x // S] for x in range(BG_W * S)]
        rows.append(r + [(40, 40, 40)] * (width - len(r)))
    rows += [[(40, 40, 40)] * width for _ in range(8)]
    # each frame and a silhouette, side by side at 2x
    cell = []
    for img in list(frames.values()) + [frames["pebbling_rest"]]:
        c = [[(250, 250, 250)] * SPR_W for _ in range(SPR_H)]
        stamp(c, img, 2, 0, 0, sil=(len(cell) == 4))
        cell.append(c)
    S2 = 2
    for y in range(SPR_H * S2):
        row = []
        for c in cell:
            row += [c[y // S2][x // S2] for x in range(SPR_W * S2)]
        row += [(250, 250, 250)] * (width - len(row))
        rows.append(row[:width])
    rows += [[(40, 40, 40)] * width for _ in range(8)]
    for y in range(3 * 16):
        bank = y // 16
        rows.append([BANKS[bank][min(15, x // (width // 16))] for x in range(width)])
    write_png(os.path.join(ROOT, "art", "m0_preview.png"), rows)
    print("ok:", ", ".join(n for n, _, _ in sprites))


if __name__ == "__main__":
    main()
