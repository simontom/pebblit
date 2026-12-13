"""Pebblit "Art A" generator (drawn from scratch, procedurally / by hand-typed pixel strings).

Writes:
  src/gen/art.h / art.cpp   palette (3 banks x 16), night env bank, 4bpp sprites
  art/palette.gpl           GIMP palette of the 48 colours (+ night env bank)
  art/preview.png           scenes (day, Dewstone, moss bed at night, dormant) + every sprite, labelled;
                            Art B: per-form rows (child, Brightstone, Cobble), life-line lineup with black
                            silhouettes + evolve_flash, and a day scene per grown form

Run from firmware/:  python tools/gen_art.py
No third-party modules (PNG is written with zlib).

Anchors (logical px, the stage is 80x48, drawn 2x):
  Pebbling frames: 40x26, all share the same canvas; the body bottom row is y=24 (sad/sleep sink to 25).
                   M0 places the canvas at stage (20, 16).
  Dewstone:        32x20, bottom row y=18.  Place at stage (24, 22) so it sits in the same water.
  waterline0/1:    48x4 at stage (16, 38), drawn over the creature's base.
  moss_bed:        46x10, drawn OVER the Pebbling base: stage (17, 33).
  leaf_blanket:    42x9, drawn after the waterline, tucked under the chin: stage (19, 37).
  child_* / brightstone_* / cobble_*: 40x26, same canvas and bottom row as Pebbling, stage (20, 16);
                   art::kForms[5] = {pebbling, child, brightstone, cobble, elder} (13 frame pointers each).
  elder_*:         40x26, the Elder (last stage, from both adults), same canvas/anchor; appended last.
  evolve_flash:    40x26 bank 0, union silhouette of all forms; same anchor.
  Art C:           *_chew 40x26 per form (FormFrames::chew, appended after refuse); props teacup0/1,
                   bristle0/1, splash0/1, warmth_puff, sweat_drop, crumb2, sparkle_big, zz_big; the 7 carousel
                   icons redesigned (12x12 bank 0, 1 px outline added outside the fill by add_outline()).
  Art D:           condition overlays drawn over/beside the pet (mud_spot_a/b/c, dust_puff0/1, stink_wisp0/1,
                   sniffle_drip, fever_flush, tummy_rumble, bored_dots, leaf_note, tiny_tracks, sweat_beads);
                   offsets relative to the pet canvas are in D_OFF and in art.h.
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
    (60, 52, 100),     # 8 cell border (also the prop outline)
    (255, 214, 120),   # 9 accent
    (132, 86, 104),    # 10 plum-brown (burr spikes, cracker edge)
    (212, 156, 112),   # 11 tan (burr, cracker shade)
    (250, 220, 166),   # 12 sand (cracker)
    (92, 170, 128),    # 13 leaf green
    (176, 226, 164),   # 14 leaf light
    (214, 202, 255),   # 15 pale lavender (zz)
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
# Night version of bank 1 (LUT swap after bedtime): indigo sky, dark water, glowing specks.
NIGHT_ENV = [
    (0, 0, 0),         # 0 transparent
    (20, 18, 52),      # 1 sky high -> deep indigo
    (34, 30, 80),      # 2 sky mid -> indigo
    (54, 46, 112),     # 3 sky low -> violet haze
    (30, 28, 66),      # 4 far hills -> night hills
    (16, 40, 54),      # 5 moss dark
    (30, 74, 82),      # 6 moss teal
    (56, 112, 108),    # 7 moss light
    (12, 20, 52),      # 8 water deep
    (22, 38, 86),      # 9 water mid
    (70, 96, 160),     # 10 water light (moon glitter)
    (150, 170, 222),   # 11 foam (moonlit)
    (255, 240, 150),   # 12 glow-speck (still glowing)
    (60, 48, 110),     # 13 sky reflection
    (22, 54, 58),      # 14 reed
    (150, 160, 220),   # 15 sun glow -> moon haze
]
# Extra riverbank nook palettes (M8d Dew Shop): Dawn Mist, Autumn Gold, Moonlit Cove.
DAWN_ENV = [
    (0, 0, 0),         # 0 transparent
    (112, 92, 160),    # 1 sky high (soft morning lavender)
    (204, 138, 176),   # 2 sky mid (rose)
    (255, 206, 162),   # 3 sky low (warm peach dawn)
    (138, 118, 168),   # 4 far hills
    (46, 108, 100),    # 5 moss dark
    (88, 168, 136),    # 6 moss teal
    (164, 224, 172),   # 7 moss light
    (56, 98, 152),     # 8 water deep
    (96, 146, 198),    # 9 water mid
    (168, 206, 238),   # 10 water light
    (244, 248, 255),   # 11 foam
    (255, 244, 176),   # 12 glow-speck
    (240, 170, 186),   # 13 sky reflection
    (72, 140, 110),    # 14 reed
    (255, 236, 194),   # 15 sun glow
]
AUTUMN_ENV = [
    (0, 0, 0),         # 0 transparent
    (92, 56, 96),      # 1 sky high (plum-amber dusk)
    (178, 96, 96),     # 2 sky mid (terracotta)
    (250, 176, 104),   # 3 sky low (golden ochre)
    (124, 78, 98),     # 4 far hills
    (88, 66, 46),      # 5 moss dark (copper)
    (156, 108, 58),    # 6 moss mid (autumn bronze)
    (224, 172, 92),    # 7 moss light (gold)
    (42, 56, 108),     # 8 water deep
    (74, 92, 146),     # 9 water mid
    (152, 148, 188),   # 10 water light
    (246, 226, 200),   # 11 foam
    (255, 228, 130),   # 12 glow-speck
    (222, 134, 98),    # 13 sky reflection
    (120, 82, 52),     # 14 reed
    (255, 212, 136),   # 15 sun glow
]
COVE_ENV = [
    (0, 0, 0),         # 0 transparent
    (24, 48, 88),      # 1 sky high (deep cove blue)
    (42, 82, 128),     # 2 sky mid (cerulean)
    (88, 148, 172),    # 3 sky low (seafoam mist)
    (36, 70, 106),     # 4 far hills
    (20, 74, 86),      # 5 moss dark
    (46, 136, 136),    # 6 moss teal
    (118, 218, 198),   # 7 moss light (bioluminescent mint)
    (18, 44, 88),      # 8 water deep
    (36, 86, 140),     # 9 water mid
    (100, 178, 212),   # 10 water light
    (208, 246, 250),   # 11 foam
    (170, 255, 230),   # 12 glow-speck (aqua)
    (86, 152, 176),    # 13 sky reflection
    (34, 104, 110),    # 14 reed
    (184, 236, 244),   # 15 sun glow (moonlit cove)
]
THEME_ENVS = [ENV, DAWN_ENV, AUTUMN_ENV, COVE_ENV]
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


def blank(w, h):
    return [[0] * w for _ in range(h)]


def from_strings(rows, key):
    """Hand-typed pixel art: '.' is transparent, every other char maps through key."""
    w = max(len(r) for r in rows)
    return [[key[ch] if ch != "." else 0 for ch in r.ljust(w, ".")] for r in rows]


# letter keys for hand-typed sprites
K_UI = {"t": 1, "k": 2, "v": 3, "r": 4, "w": 5, "g": 6, "s": 7, "o": 8, "y": 9,
        "p": 10, "b": 11, "c": 12, "e": 13, "f": 14, "l": 15}
K_CR = {"o": 1, "q": 2, "s": 3, "m": 4, "h": 5, "u": 6, "a": 7, "x": 8, "w": 9,
        "A": 10, "b": 11, "C": 12, "L": 13, "g": 14, "d": 15}


# ---------------------------------------------------------------- Pebbling
SPR_W, SPR_H = 40, 26

# eye shapes: (dx, dy) cracks in eye-dark; GLINT is the bright pixel (None = no glint)
EYES = {
    "happy": ([(-2, 1), (-1, 0), (0, 0), (1, 0), (2, 1)], (-1, -1)),
    "blink": ([(-2, 1), (-1, 1), (0, 1), (1, 1), (2, 1)], None),
    "big": ([(-2, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (2, 1)], (-1, -2)),
    "tired": ([(-2, 1), (-1, 1), (0, 1), (1, 1), (2, 1), (-1, 2), (0, 2)], None),
    "sleep": ([(-2, 0), (-1, 1), (0, 1), (1, 1), (2, 0)], None),
    # (left eye; mirrored for the right): drooping crack, outer end low, inner end high
    "sad": ([(-2, 2), (-1, 1), (0, 1), (1, 0), (2, 0)], None),
    "squeeze": ([(-2, -1), (-1, -1), (0, 0), (1, 0), (-2, 1), (-1, 1)], None),
}
# mouths: (dx, dy, colour) relative to (mx, fy + 3); colour 15 eye-dark, 12 coral inside
MOUTHS = {
    "v": [(-1, 0, 15), (1, 0, 15), (0, 1, 15)],
    "open": [(-1, 0, 15), (0, 0, 15), (1, 0, 15), (-2, 1, 15), (-1, 1, 12), (0, 1, 12), (1, 1, 12),
             (2, 1, 15), (-2, 2, 15), (-1, 2, 12), (0, 2, 12), (1, 2, 12), (2, 2, 15),
             (-1, 3, 15), (0, 3, 15), (1, 3, 15)],
    "chomp": [(-2, 0, 15), (-1, 1, 15), (0, 0, 15), (1, 1, 15), (2, 0, 15)],
    "smile": [(-3, 0, 15), (-2, 0, 15), (-1, 0, 15), (0, 0, 15), (1, 0, 15), (2, 0, 15), (3, 0, 15),
              (-2, 1, 15), (-1, 1, 12), (0, 1, 12), (1, 1, 12), (2, 1, 15), (-1, 2, 15), (0, 2, 15), (1, 2, 15)],
    "frown": [(-1, 1, 15), (0, 0, 15), (1, 1, 15)],
    "flat": [(-1, 0, 15), (0, 0, 15), (1, 0, 15)],
    "small": [(0, 0, 15)],
    "none": [],
}
# Art C (chew): contented closed crescent eyes (no glint) and a small wavy closed mouth.
EYES["content"] = ([(-2, 1), (-1, 0), (0, 0), (1, 0), (2, 1)], None)
EYES["content_tall"] = ([(-2, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (2, 1)], None)
EYES["content_long"] = ([(-3, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (3, 1)], None)
MOUTHS["chew"] = [(-2, 1, 15), (-1, 0, 15), (0, 1, 15), (1, 0, 15), (2, 1, 15)]


def pebbling(breath=0.0, eyes="happy", mouth="v", sx=1.0, sy=1.0, sink=0.0, face_dx=0, eye_gap=6, mouth_dy=0):
    """breath 0 = rest, 1 = fuzz puffed out (wider, a touch lower).
    sx/sy squash-and-stretch around the fixed bottom anchor; sink moves the bottom down."""
    w, h = SPR_W, SPR_H
    img = [[0] * w for _ in range(h)]
    bottom = 24.6 + sink
    rx = (16.2 + 0.7 * breath) * sx
    ry = (10.2 - 0.6 * breath) * sy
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
    fx = int(cx) + face_dx
    pts, glint = EYES[eyes]
    for side, ex in ((-1, fx - eye_gap), (1, fx + eye_gap)):
        mirror = side == 1 and eyes in ("sad", "squeeze")
        for dx, dy in pts:
            img[fy + dy][ex + (-dx if mirror else dx)] = 15
        if glint:
            img[fy + glint[1]][ex + glint[0]] = 9
    if eyes == "sad":  # one small tear under the right eye's outer (low) end
        img[fy + 3][fx + eye_gap + 2] = 11
    for dx, dy, c in MOUTHS[mouth]:
        img[fy + 3 + mouth_dy + dy][fx + dx] = c

    # glow-seam: thin diagonal crystal seam on the right flank (the mood light)
    seam = [(int(cx) + 10, fy - 5), (int(cx) + 11, fy - 4), (int(cx) + 11, fy - 3),
            (int(cx) + 12, fy - 2), (int(cx) + 12, fy - 1), (int(cx) + 13, fy)]
    for i, (x, y) in enumerate(seam):
        if mask[y][x] and img[y][x] not in (1, 2):
            img[y][x] = 14 if i == 2 else 10
    return img


# ---------------------------------------------------------------- grown forms (Art B)
# Pebblit (child), Brightstone (adult, attentive care), Cobble (adult, uneven care).
# Same 40x26 canvas and the same bottom anchor as Pebbling (body bottom row y=24, sad/sleep sink
# to 25), so every form swaps in place at stage (20,16). Every form keeps the signature traits:
# flat wider-than-tall stone, felt fuzz edge, strata, wet highlight band, crack-eyes, thin seam
# in creature index 10 (the LUT-animated mood colour) on the right flank. Nothing on the head.

# extra eye shapes for the grown forms (same conventions as EYES; left eye, mirrored if asymmetric)
EYES_B = dict(EYES)
EYES_B.update({
    # child: a taller, rounder crescent with a glint (reads as a bright, open "^" smile-eye)
    "kid": ([(-2, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (2, 1)], (-1, -2)),
    "kid_big": ([(-3, 1), (-3, 0), (-2, -1), (-1, -2), (0, -2), (1, -2), (2, -1), (3, 0), (3, 1)], (-1, -1)),
    # adult Brightstone: long calm crescent, wide at the base
    "calm": ([(-3, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (3, 1)], (-1, 0)),
    # Cobble: half-lidded and content: a flat heavy lid over a small lower curve
    "lidded": ([(-2, 0), (-1, 0), (0, 0), (1, 0), (2, 0), (-1, 1), (0, 1), (1, 1)], None),
    "lidded_happy": ([(-2, 1), (-1, 0), (0, 0), (1, 0), (2, 1)], None),
    "lidded_blink": ([(-2, 1), (-1, 1), (0, 1), (1, 1), (2, 1)], None),
    # Elder: kind, half-closed: a soft lid arch with the eye showing just under it, one glint
    "elder": ([(-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (-1, 0), (1, 0)], (0, 0)),
    # Elder happy / chew: a long gentle closed crescent (no glint)
    "elder_happy": ([(-2, 1), (-1, 0), (0, 0), (1, 0), (2, 1)], None),
    # Skimmer (play-heavy): crisp, eager upward crescent with bright glint
    "skim": ([(-2, 1), (-1, 0), (0, -1), (1, -1), (2, 0)], (0, 0)),
    "skim_happy": ([(-3, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (3, 1)], (0, 0)),
    # Driftle (calm, routine-heavy): serene, gentle curved arc with soft glint
    "zen": ([(-2, 0), (-1, 1), (0, 1), (1, 1), (2, 0)], (0, 0)),
    "zen_happy": ([(-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0)], None),
})
MOUTHS_B = dict(MOUTHS)
MOUTHS_B.update({
    # small open grin with a coral inside (child)
    "grin": [(-2, 0, 15), (2, 0, 15), (-1, 1, 15), (0, 1, 12), (1, 1, 15)],
    # a wide, closed, sleepy contented smile (Cobble)
    "sleepy_smile": [(-3, 0, 15), (-2, 1, 15), (-1, 1, 15), (0, 1, 15), (1, 1, 15), (2, 1, 15), (3, 0, 15)],
    # a small dignified smile (Brightstone)
    "soft": [(-2, 0, 15), (-1, 1, 15), (0, 1, 15), (1, 1, 15), (2, 0, 15)],
    # a calm, small closed smile (Elder)
    "elder": [(-2, 0, 15), (-1, 1, 15), (0, 1, 15), (1, 0, 15)],
    # Skimmer: lively little smirk
    "skim_smile": [(-2, 1, 15), (-1, 1, 15), (0, 1, 15), (1, 0, 15), (2, 0, 15)],
    # Driftle: tiny serene smile
    "zen_smile": [(-1, 0, 15), (0, 1, 15), (1, 0, 15)],
})

FORM_CFG = {
    "child": dict(rx=17.4, ry=11.6, p=2.2, f9=0.044, f17=0.016, f5=0.0, lump=0.0, lean=0.0,
                  eyes="kid", mouth="grin", gap=7, sheen=1.0, speckle=False, veins=False),
    "brightstone": dict(rx=19.0, ry=10.2, p=2.7, f9=0.012, f17=0.006, f5=0.0, lump=0.0, lean=0.10,
                        eyes="calm", mouth="soft", gap=8, sheen=1.35, speckle=False, veins=True),
    "cobble": dict(rx=17.8, ry=11.6, p=2.5, f9=0.024, f17=0.014, f5=0.055, lump=0.045, lean=-0.06,
                   eyes="lidded", mouth="sleepy_smile", gap=7, sheen=0.7, speckle=True, veins=False),
    # Elder: smaller, lower and rounder, polished smooth by years of water (almost no fuzz), a broad
    # silvery sheen, a faded seam with pale silver streaks, a few lichen dots low on the left flank.
    "elder": dict(rx=15.6, ry=10.2, p=2.05, f9=0.007, f17=0.004, f5=0.0, lump=0.0, lean=0.0,
                  eyes="elder", mouth="elder", gap=6, sheen=1.6, speckle=False, veins=False, elder=True),
    # Skimmer (M8b, play-heavy): thin, wide, sleek skipping stone, low profile, bright wet sheen.
    "skimmer": dict(rx=19.2, ry=7.8, p=3.0, f9=0.008, f17=0.004, f5=0.0, lump=0.0, lean=0.14,
                    eyes="skim", mouth="skim_smile", gap=8, sheen=1.55, speckle=False, veins=False, skimmer=True),
    # Driftle (M8b, calm/routine-heavy): plump, smooth, rounded river-drift loaf, soft fuzz, tranquil face.
    "driftle": dict(rx=16.8, ry=11.8, p=2.0, f9=0.022, f17=0.010, f5=0.0, lump=0.0, lean=0.0,
                    eyes="zen", mouth="zen_smile", gap=7, sheen=1.15, speckle=False, veins=False, driftle=True),
}

# Elder lichen: tiny mint dots low on the LEFT flank only (never on top of the head), (u, v) on the body
ELDER_LICHEN = [(-0.80, 0.28), (-0.70, 0.46), (-0.86, 0.50), (-0.60, 0.60)]

COBBLE_SPECKLES = [(-0.55, -0.15), (-0.28, -0.60), (0.12, -0.70), (0.45, -0.42), (-0.72, 0.30),
                   (0.62, 0.32), (-0.40, 0.55), (0.30, 0.62), (0.05, 0.48), (-0.15, -0.36),
                   (0.78, -0.05), (-0.85, -0.02)]


def grown(form, breath=0.0, eyes=None, mouth=None, sx=1.0, sy=1.0, sink=0.0, face_dx=0, eye_gap=None,
          mouth_dy=0):
    cfg = FORM_CFG[form]
    eyes = eyes or cfg["eyes"]
    mouth = mouth or cfg["mouth"]
    eye_gap = eye_gap or cfg["gap"]
    w, h = SPR_W, SPR_H
    img = blank(w, h)
    bottom = 24.6 + sink
    famp = cfg["f9"] + cfg["f17"] + cfg["f5"] + cfg["lump"]
    rx = min((cfg["rx"] + 0.6 * breath) * sx, 19.2 / (1.0 + famp))
    ry = (cfg["ry"] - 0.6 * breath) * sy
    ry = min(ry, (bottom - 0.8) / (1.0 + famp))
    cx, cy = 19.5, bottom - ry
    p = cfg["p"]
    phase = 0.35 * breath + cfg.get("ph", 0.0)

    def inside(x, y):
        u, v = (x - cx) / rx, (y - cy) / ry
        if v < 0:
            v *= 1.0 + cfg["lean"] * u        # lean > 0: right end slopes lower (sleek river stone)
        th = math.atan2(v, u)
        fuzz = cfg["f9"] * math.sin(9 * th + phase) + cfg["f17"] * math.sin(17 * th + 1.3 + phase)
        fuzz *= min(1.0, 0.2 + 1.6 * abs(v))  # calmer flanks, the fluff gathers on top (no side nubs)
        # big lumps (Cobble): phased so the top has a broad off-centre hump, never a centred dip
        # (a dip between two shoulders would read as ears)
        fuzz += 1.0 + cfg["f5"] * math.sin(5 * th + 2.6) + cfg["lump"] * math.sin(3 * th + 1.0)
        if v > 0.45:  # the underside rests on the riverbed: smoother
            fuzz = 1.0 + (fuzz - 1.0) * 0.3
            if v > 0.8:
                fuzz = max(fuzz, 1.0)  # keep the shared bottom anchor (body bottom row y=24)
        return (abs(u) ** p + abs(v) ** p) <= fuzz ** p

    mask = [[inside(x + 0.5, y + 0.5) for x in range(w)] for y in range(h)]
    L = (-0.42, -0.72, 0.55)
    ln = math.sqrt(sum(c * c for c in L))
    L = tuple(c / ln for c in L)
    sheen = cfg["sheen"]
    elder = cfg.get("elder", False)
    for y in range(h):
        for x in range(w):
            if not mask[y][x]:
                continue
            u, v = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            z = math.sqrt(max(0.0, 1.0 - min(1.0, u * u + v * v)))
            n = (u, v, z * 1.2)
            nn = math.sqrt(sum(c * c for c in n)) or 1.0
            s = sum(a * b / nn for a, b in zip(n, L))
            d = (bayer(x, y) - 0.5) * (0.10 if form in ("brightstone", "elder") else 0.16)
            if elder:   # polished: lighter overall, softer shadow
                c = 5 if s + d > 0.52 else (4 if s + d > 0.12 else 3)
            else:
                c = 5 if s + d > 0.62 else (4 if s + d > 0.22 else 3)
            sv = v - 0.10 * u * u
            bands = (0.36, 0.62) if form != "cobble" else (0.30, 0.50, 0.70)
            if elder:
                bands = (0.58,)   # worn smooth: a single faint stratum
            if c != 5 and any(abs(sv - b) < 0.05 for b in bands) and (x + y) % 2 == 0:
                c = 7
            hv = v + 0.18 * u * u
            if (-0.80 < hv < -0.80 + 0.18 * sheen and -0.66 < u < 0.22 + 0.12 * sheen
                    and bayer(x, y) < 0.8 * sheen - abs(u + 0.15) * 1.1):
                c = 8
            img[y][x] = c
    for (gx, gy) in ([] if elder else [(-0.55, -0.45), (-0.35, -0.62), (-0.70, -0.20)]):
        x, y = int(cx + gx * rx), int(cy + gy * ry)
        if mask[y][x]:
            img[y][x] = 6
    if elder:
        # silvery sheen: a soft second glint line lower on the back, and a bright pinpoint
        for (gx, gy) in [(-0.40, -0.52), (0.36, -0.40), (0.44, -0.30), (0.52, -0.20)]:
            x, y = int(cx + gx * rx), int(cy + gy * ry)
            if mask[y][x]:
                img[y][x] = 8
        x, y = int(cx - 0.50 * rx), int(cy - 0.62 * ry)
        if mask[y][x]:
            img[y][x] = 9
        for (gx, gy) in ELDER_LICHEN:
            x, y = int(cx + gx * rx), int(cy + gy * ry)
            if 0 <= y < h and 0 <= x < w and mask[y][x]:
                img[y][x] = 14

    if cfg["speckle"]:
        # darker mineral speckles (Cobble): shadow tone on lit stone, outline tone in the shade
        for (gx, gy) in COBBLE_SPECKLES:
            x, y = int(cx + gx * rx), int(cy + gy * ry)
            if 0 <= y < h and 0 <= x < w and mask[y][x]:
                img[y][x] = 3 if img[y][x] in (4, 5, 6, 8) else 2

    out = [row[:] for row in img]
    for y in range(h):
        for x in range(w):
            if not mask[y][x]:
                continue
            if any(not (0 <= x + dx < w and 0 <= y + dy < h and mask[y + dy][x + dx])
                   for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                v = (y + 0.5 - cy) / ry
                out[y][x] = 1 if v > -0.35 or (x + y) % 3 == 0 else 2
    img = out

    def interior(x, y):
        return 0 <= y < h and 0 <= x < w and mask[y][x] and img[y][x] not in (1, 2)

    fy = int(round(cy + 0.5))
    fx = int(cx) + face_dx

    # glow-seam on the right flank (same placement idea as Pebbling, scaled to the body)
    sx0 = int(cx + 0.60 * rx)
    seam = [(sx0, fy - 5), (sx0 + 1, fy - 4), (sx0 + 1, fy - 3), (sx0 + 2, fy - 2), (sx0 + 2, fy - 1),
            (sx0 + 3, fy)]
    if cfg["veins"]:
        # Brightstone: from the top of the seam a fan of thin crystal veins spreads up and back
        # across the back (right half only, never a centred head feature). 1 px lines.
        rx0, ry0 = seam[0]
        for vein in BRIGHT_VEINS:
            for j, (dx, dy) in enumerate(vein):
                if interior(rx0 + dx, ry0 + dy):
                    img[ry0 + dy][rx0 + dx] = 14 if j == len(vein) - 1 else 10
    if elder:
        # faded seam: the mood light (10) shows only in places, the rest has gone pale silver, with
        # two short silvery-white streaks running alongside it
        for i, (x, y) in enumerate(seam):
            if interior(x, y):
                img[y][x] = 10 if i in (1, 2, 4) else 8
        for (x, y) in [(sx0 - 1, fy - 4), (sx0 - 1, fy - 3), (sx0 + 1, fy + 1), (sx0 + 2, fy + 2)]:
            if interior(x, y):
                img[y][x] = 8
    else:
        for i, (x, y) in enumerate(seam):
            if interior(x, y):
                img[y][x] = 14 if i == 2 else 10

    if cfg.get("skimmer"):
        # Skimmer: crisp sleek horizontal speed-gleam along the right flank next to the seam
        for dx in range(-4, 0):
            if interior(sx0 + dx, fy - 2):
                img[fy - 2][sx0 + dx] = 14 if dx == -4 else 8
    if cfg.get("driftle"):
        # Driftle: two gentle pale-mint river-moss flecks low on the left flank (never on head)
        for (gx, gy) in [(-0.76, 0.36), (-0.64, 0.54)]:
            x, y = int(cx + gx * rx), int(cy + gy * ry)
            if 0 <= y < h and 0 <= x < w and mask[y][x]:
                img[y][x] = 14

    pts, glint = EYES_B[eyes]
    for side, ex in ((-1, fx - eye_gap), (1, fx + eye_gap)):
        mirror = side == 1 and eyes in ("sad", "squeeze")
        for dx, dy in pts:
            img[fy + dy][ex + (-dx if mirror else dx)] = 15
        if glint:
            img[fy + glint[1]][ex + glint[0]] = 9
    if eyes == "sad":
        img[fy + 3][fx + eye_gap + 2] = 11
    for dx, dy, c in MOUTHS_B[mouth]:
        img[fy + 3 + mouth_dy + dy][fx + dx] = c
    return img


# Brightstone's fan, relative to the top of the seam: three thin 1 px veins spreading up and back
# across its back (right half of the body only), crystal-accent tips.
BRIGHT_VEINS = [
    [(0, -1), (-1, -2), (-1, -3)],                                                   # up
    [(-2, -1), (-3, -2), (-4, -2), (-5, -3), (-6, -4), (-7, -4)],                     # up and back
    [(-1, 1), (-2, 1), (-3, 1), (-4, 1), (-5, 1), (-6, 0), (-7, 0), (-8, 0), (-9, -1), (-10, -1),
     (-11, -2)],                                                                      # along the back
]


def line_pts(x0, y0, x1, y1):
    """Bresenham line, inclusive."""
    pts = []
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    err = dx + dy
    while True:
        pts.append((x0, y0))
        if x0 == x1 and y0 == y1:
            return pts
        e2 = 2 * err
        if e2 >= dy:
            err += dy
            x0 += sx
        if e2 <= dx:
            err += dx
            y0 += sy


FRAME_SUFFIXES = ["rest", "puff", "rest_blink", "puff_blink", "eat0", "eat1", "happy0", "happy1",
                  "sad", "tired", "sleep", "refuse"]


def form_frames(form):
    """The 12 frames of a grown form, same meanings (and similar squash/stretch) as pebbling_*."""
    g = lambda **k: grown(form, **k)  # noqa: E731
    happy_eyes = {"child": "kid_big", "brightstone": "big", "cobble": "lidded_happy",
                  "elder": "elder_happy", "skimmer": "skim_happy", "driftle": "zen_happy"}[form]
    blink = "lidded_blink" if form == "cobble" else "blink"
    hs = {"child": 1.10, "elder": 1.06}.get(form, 1.08)
    return {
        "rest": g(breath=0),
        "puff": g(breath=1),
        "rest_blink": g(breath=0, eyes=blink),
        "puff_blink": g(breath=1, eyes=blink),
        "eat0": g(breath=0.3, eyes="happy", mouth="open", sx=0.98, sy=1.03),
        "eat1": g(breath=0.6, eyes="happy", mouth="chomp", sx=1.04, sy=0.92),
        "happy0": g(breath=0.4, eyes=happy_eyes, mouth="smile"),
        "happy1": g(breath=0.0, eyes=happy_eyes, mouth="smile", sx=0.92, sy=hs),
        "sad": g(breath=0.0, eyes="sad", mouth="frown", sx=1.03, sy=0.88, sink=1.0),
        "tired": g(breath=0.2, eyes="tired", mouth="small", sx=1.02, sy=0.94, sink=0.5),
        "sleep": g(breath=1.0, eyes="sleep", mouth="small", sx=1.02, sy=0.90, sink=1.0),
        "refuse": g(breath=0.0, eyes="squeeze", mouth="flat", sx=0.97, sy=1.02, face_dx=-3,
                    eye_gap=max(5, FORM_CFG[form]["gap"] - 2)),
    }


CHEW_EYES = {"pebbling": "content", "child": "content_tall", "brightstone": "content_long",
             "cobble": "lidded_happy", "elder": "elder_happy", "skimmer": "skim_happy", "driftle": "zen_happy"}


def chew_frame(form):
    """Art C: chewing contentedly. Closed happy eyes, small wavy closed mouth, squashed a touch wider."""
    if form == "pebbling":
        return pebbling(1.0, CHEW_EYES[form], "chew", sx=1.03, sy=0.95)
    return grown(form, breath=1.0, eyes=CHEW_EYES[form], mouth="chew", sx=1.03, sy=0.95)


def evolve_flash(masks):
    """A soft white silhouette glow covering every form (union of the rest masks), bank 0.
    Core white, pale-lavender rim, a dithered halo one pixel out. Drawn over the pet at full
    strength mid-flash while the sprite shrinks/grows underneath."""
    w, h = SPR_W, SPR_H
    m = [[any(mk[y][x] for mk in masks) for x in range(w)] for y in range(h)]
    img = blank(w, h)
    for y in range(h):
        for x in range(w):
            if m[y][x]:
                edge = any(not (0 <= x + dx < w and 0 <= y + dy < h and m[y + dy][x + dx])
                           for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                img[y][x] = 15 if edge else (1 if bayer(x, y) < 0.35 else 5)
    halo = [r[:] for r in img]
    for y in range(h):
        for x in range(w):
            if not m[y][x] and any(0 <= x + dx < w and 0 <= y + dy < h and m[y + dy][x + dx]
                                   for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                if (x + y) % 2 == 0:
                    halo[y][x] = 15
    return halo


# ---------------------------------------------------------------- Dewstone
DEW_W, DEW_H = 32, 20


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


# ---------------------------------------------------------------- props
def outline_shape(img, col, only_bottom=False):
    """Recolour the boundary pixels of the non-transparent shape."""
    h, w = len(img), len(img[0])
    out = [r[:] for r in img]
    for y in range(h):
        for x in range(w):
            if not img[y][x]:
                continue
            nb = [(1, 0), (-1, 0), (0, 1), (0, -1)]
            if any(not (0 <= x + dx < w and 0 <= y + dy < h and img[y + dy][x + dx]) for dx, dy in nb):
                if not only_bottom or y >= h // 2:
                    out[y][x] = col
    return out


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


BURR = [".pbpb.",
        "pbcbbp",
        "bccbpb",
        "pbbpbp",
        ".pbpp."]
SPARKLE0 = [".....",
            "..y..",
            ".ywy.",
            "..y..",
            "....."]
SPARKLE1 = ["..y..",
            "..t..",
            "ytwty",
            "..t..",
            "..y.."]
CRUMB = ["cb",
         "bp"]
DROPLET = [".b.",
           "bxb",
           "bwb",
           ".q."]
ZZ = ["....lll",
      ".....l.",
      "....lll",
      "llll...",
      "..l....",
      ".l.....",
      "llll..."]
CRACKER = [".pppppp.",
           "pccccbcp",
           "pcbccccp",
           "pccccbcp",
           "pccbcccp",
           ".pbbbbp."]
RAINDROP = ["..q..",
            ".qbq.",
            ".qbq.",
            "qwbbq",
            "qwbbq",
            "qbbsq",
            ".qqq."]

GLYPH_CRACKER = [".pppp.",
                 "pcccbp",
                 "pcbccp",
                 "pcccbp",
                 "pbbbbp",
                 ".pppp."]
GLYPH_SPARK = ["..y...",
               "..y...",
               "yywyy.",
               "..y...",
               "..y...",
               "......"]
GLYPH_DROPLET = ["..b...",
                 ".bbb..",
                 "bwbbb.",
                 "bwbbs.",
                 ".bss..",
                 "......"]
GLYPH_MOON = ["..yyy.",
              ".yy...",
              "yy....",
              "yy....",
              ".yy...",
              "..yyy."]
GLYPH_WARMTH = ["...r..",
                "..rr..",
                ".ryyr.",
                "rywwyr",
                "ryyyyr",
                ".rrrr."]


def fix(rows, w):
    return [r[:w].ljust(w, ".") for r in rows]


# ---------------------------------------------------------------- Art C: props + icon redesign
def add_outline(img, col, diag=False):
    """Paint `col` on every transparent pixel next to the shape (a 1 px outline OUTSIDE the fill)."""
    h, w = len(img), len(img[0])
    nb = [(1, 0), (-1, 0), (0, 1), (0, -1)] + ([(1, 1), (-1, 1), (1, -1), (-1, -1)] if diag else [])
    out = [r[:] for r in img]
    for y in range(h):
        for x in range(w):
            if not img[y][x] and any(0 <= x + dx < w and 0 <= y + dy < h and img[y + dy][x + dx]
                                     for dx, dy in nb):
                out[y][x] = col
    return out


def overlay(img, rows, key):
    """Draw hand-typed rows over img ('.' keeps what is there)."""
    out = [r[:] for r in img]
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != ".":
                out[y][x] = key[ch]
    return out


# Carousel icons (bank 0, 12x12). Fills are typed inside the 10x10 core; add_outline() then puts
# the 1 px prop outline (UI 8, deep blue-violet) around them, so each icon has a clean dark edge in
# the white thought bubble and a bright, solid silhouette on the dark carousel panel.
ICON_SHOP = [
    "............",
    ".....yy.....",
    "....ywwy....",
    "...ywwwwy...",
    "..ywwyywwy..",
    "..ywywwywy..",
    "..ywwwwwwy..",
    "...ywwwwy...",
    "..eeyyyyee..",
    ".effeeeeffe.",
    "..eeeeeeee..",
    "............",
]
RIVER_BERRY = [
    "...ef..",
    "..e..e.",
    ".prrrp.",
    "prwwrrp",
    "prrrrrp",
    ".prrrp.",
    "..ppp..",
]
ICON_READ = [
    "............",
    "..bbbbbbbb..",
    ".bccccccccb.",
    ".bcbbccbbcb.",
    ".bccccccccb.",
    ".bcyyccbbcb.",
    ".bcyycccccb.",
    ".bcyyccbbcb.",
    ".bccccccccb.",
    "..bbyybbbb..",
    "....yy......",
    "............",
]
BOOK0 = [
    ".pp....pp.",
    "pwwp..pwwp",
    "pwgpwwpgwp",
    "pwwpwwpwwp",
    "pwgpwwpgwp",
    "pwwwppwwwp",
    ".pppppppp.",
]
BOOK1 = [
    ".pp..p.pp.",
    "pwwppwpwwp",
    "pwgpwwpgwp",
    "pwwpwwpwwp",
    "pwgpwwpgwp",
    "pwwwppwwwp",
    ".pppppppp.",
]
ICON_PANTRY = ["............",
               "..bbbbbbbb..",   # lid
               "..pppppppp..",
               "...llllll...",   # neck
               ".llllllllll.",
               ".lwlpppppll.",   # glass jar with a mineral cracker inside
               ".lwlpcbcpll.",
               ".lwlpbcbpll.",
               ".lwlpcbcpll.",
               ".lllpppppll.",
               ".llllllllll.",
               "............"]
ICON_BRUSH = ["............",
              "........bb..",   # handle
              ".......bb...",
              "......bb....",
              ".....bb.....",
              ".pppppppppp.",   # head
              ".pbbbbbbbbp.",
              ".efefefefef.",   # leaf-green bristles
              ".efefefefef.",
              ".efefefefef.",
              ".e.f.e.f.e..",
              "............"]
ICON_BED = ["............",   # crescent moon drawn by icon_bed()
            "............",
            "............",
            "............",
            "............",
            "............",
            "............",
            "............",
            "..vvvvvvvv..",   # plump cushion
            ".vllvvvvllv.",
            ".vvvvvvvvvv.",
            "............"]
ICON_MEND = ["............",   # steam is added after the outline (soft, no outline)
             "............",
             "............",
             "............",
             "............",
             ".rbbcbbbr...",   # warm tea in a round cup
             ".rwrrrrrrrr.",
             ".rwrrrrrr.r.",
             "..rrrrrrrrr.",
             "...rrrrrr...",
             ".vvvvvvvvvv.",   # saucer
             "............"]
ICON_MEND_STEAM = ["....g..g....",
                   "...g..g.....",
                   "...g..g.....",
                   "....g..g...."]
ICON_PLAY = ["............",
             "......yr....",   # kite
             ".....yyrr...",
             "....yyyrrr..",
             "...yyyyrrrr.",
             "....rrryyy..",
             ".....rryy...",
             "......ry....",
             ".....l......",   # tail with little bows
             "...vlv......",
             "..l.........",
             ".vlv........"]
ICON_STATUS = ["............",
               "............",
               ".tt......tt.",   # open book
               ".tttt..tttt.",
               ".tggtvvtggt.",
               ".ttttvvtttt.",
               ".tgggvvgggt.",
               ".ttttvvtttt.",
               ".tttvvvvttt.",
               ".vvvv..vvvv.",
               "............",
               "............"]


def icon(rows):
    return add_outline(from_strings(fix(rows, 12), K_UI), 8)


def icon_bed():
    """A fat crescent moon over a plump cushion. Bank 0, 12x12."""
    img = from_strings(fix(ICON_BED, 12), K_UI)
    for y in range(8):
        for x in range(12):
            px, py = x + 0.5, y + 0.5
            if (px - 5.6) ** 2 + (py - 3.9) ** 2 <= 3.6 ** 2 and (px - 7.6) ** 2 + (py - 2.9) ** 2 > 3.0 ** 2:
                img[y][x] = 9
    return add_outline(img, 8)


def icon_mend():
    """A round cup of warm tea on a saucer, two soft steam wisps. Bank 0, 12x12."""
    img = icon(ICON_MEND)
    return overlay(img, ICON_MEND_STEAM, K_UI)


def icon_settings():
    """A cog: 8 square-ish teeth, lit top-left, a round hole. Bank 0, 12x12."""
    img = blank(12, 12)
    for y in range(12):
        for x in range(12):
            dx, dy = x + 0.5 - 6, y + 0.5 - 6
            r = math.hypot(dx, dy)
            th = math.atan2(dy, dx)
            tooth = math.cos(8 * th + math.pi / 8 * 0) > 0.35
            if r <= (5.0 if tooth else 3.55) and r > 1.6:
                lit = (-dx - dy) / (r * 1.414 or 1)
                img[y][x] = 15 if lit > 0.55 and r > 2.4 else (3 if lit < -0.45 else 6)
    return add_outline(img, 8)


TEACUP_BODY = ["............",
               "............",
               "............",
               "............",
               "............",
               ".gbbcbbbg...",
               ".lggggggvv..",
               ".lggggggv.v.",
               ".lggggggv.v.",
               "..lgggggvv..",
               "...ggggv...."]
TEACUP_TAG = ["............",
              "............",
              "............",
              "............",
              "............",
              "..o.........",
              "..o.........",
              ".fe.........",
              ".ee.........",
              "............",
              "............"]
TEACUP_STEAM = [["....t..t....", "...l..l.....", "...l..l....."],
                ["...t..t.....", "....l..l....", "....l..l...."]]


def teacup(frame):
    """A small round stone cup of warm tea with a leaf tag; two steam-wisp frames. Bank 0, 12x11."""
    img = add_outline(from_strings(TEACUP_BODY, K_UI), 8)
    img = overlay(img, TEACUP_TAG, K_UI)
    return overlay(img, TEACUP_STEAM[frame], K_UI)


def bristle(angle_deg):
    """A soft bristly leaf brush: a leaf blade with a tan bristle fringe and a short plum stem. Bank 0, 14x9."""
    w, h = 14, 9
    img = blank(w, h)
    a = math.radians(angle_deg)
    ca, sa = math.cos(a), math.sin(a)
    cx, cy = 6.6, 4.4
    for y in range(h):
        for x in range(w):
            px, py = x + 0.5 - cx, y + 0.5 - cy
            u, v = px * ca + py * sa, -px * sa + py * ca
            c = 0
            if -5.2 <= u <= 4.6:
                t = (u + 5.2) / 9.8                       # 0 at the pointed tip, 1 at the stem end
                half = 1.7 * math.sin(math.pi * min(1.0, t * 0.62 + 0.3)) ** 0.7
                if abs(v + 1.0) <= half:
                    c = 14 if v + 1.0 < -0.35 else 13     # lit upper half, deeper lower half
                    if abs(v + 1.0) < 0.3 and -3.8 < u < 3.6:
                        c = 14                            # midrib
                elif 0.55 < v <= 2.3 and -3.9 <= u <= 3.9 and int(math.floor(u + 10)) % 2 == 0:
                    c = 12 if v > 1.6 else 11             # bristles, sandy tips
            if 4.4 < u <= 6.6 and abs(v + 1.0) < 0.6:
                c = 10                                    # stem
            img[y][x] = c
    return add_outline(img, 8)


SPLASH = [["......xx......",   # 0: a crown of water jumps up
           "...x..bb..x...",
           "...b..bb..b...",
           "..bb.bwwb.bb..",
           ".bwbbbwwbbbwb.",
           "..qqbbbbbbqq.."],
          ["..x........x..",   # 1: droplets fly apart, the crown falls back
           ".bw..x..x..wb.",
           ".bb...xx...bb.",
           "......bb......",
           "....b.bb.b....",
           "...qbbwwbbq..."]]
WARMTH_PUFF = ["...r...",
               "..ryr..",
               ".ryyyr.",
               "ryywyyr",
               "rywwwyr",
               ".ryyyr.",
               "..rrr.."]
SWEAT_DROP = [".q..",
              ".bq.",
              "qbbq",
              "qwbq",
              "qwbq",
              ".qq."]
CRUMB2 = ["ccb",
          "cbp",
          ".pp"]
SPARKLE_BIG = ["....y....",
               "....y....",
               "....t....",
               "...ttt...",
               "yyttwttyy",
               "...ttt...",
               "....t....",
               "....y....",
               "....y...."]
ZZ_BIG = [".........",
          ".lllllll.",
          ".....ll..",
          "....ll...",
          "...ll....",
          "..ll.....",
          ".ll......",
          ".lllllll.",
          "........."]


def art_c_props():
    return [
        ("teacup0", teacup(0), 0),
        ("teacup1", teacup(1), 0),
        ("bristle0", bristle(-10), 0),
        ("bristle1", bristle(12), 0),
        ("splash0", from_strings(SPLASH[0], K_CR), 2),
        ("splash1", from_strings(SPLASH[1], K_CR), 2),
        ("warmth_puff", from_strings(WARMTH_PUFF, K_UI), 0),
        ("sweat_drop", from_strings(SWEAT_DROP, K_CR), 2),
        ("crumb2", from_strings(CRUMB2, K_UI), 0),
        ("sparkle_big", from_strings(SPARKLE_BIG, K_UI), 0),
        ("zz_big", add_outline(from_strings(ZZ_BIG, K_UI), 8), 0),
    ]


# ---------------------------------------------------------------- Art D: condition overlays
# Drawn ON TOP of the pet (or beside it). Bank 0 keeps them out of the sick tint (gfx::sickTint only
# touches bank 2) and out of the night LUT (bank 1). Keys: K_UI (bank 0), K_CR (bank 2), K_ENV (bank 1).
K_ENV = {"M": 9, "L": 10, "W": 11, "D": 8}

# Mud: tan smear with a plum-brown rim, a dark wet clot and a sand-dust fleck; lopsided on purpose
# (with a stray splatter pixel) so it never reads as an eye or a pattern spot.
MUD_A = ["..pb..",
         ".pppbp",
         "ppoppb",
         ".oo.o."]
MUD_B = [".bp..",
         "pppb.",
         "popp.",
         ".ppob",
         "o.oo."]
MUD_C = ["...bpb.",
         "bpppopp",
         "ppopo..",
         ".oo..o."]
DUST_PUFF = [["..cc...",     # 0: three soft grey-tan puffs
              ".cggc..",
              "cgggbcc",
              "gggbggc",
              ".gbggbg",
              "..g..g."],
             [".cc..c.",     # 1: they swell, drift and fray, a fleck breaks off
              "cggc...",
              "gggbcc.",
              "ggbggbc",
              ".gg.gg.",
              "c....g."]]
STINK_WISP = [["...f.",      # 0: a wavy green wisp rising
               "..fe.",
               ".fe..",
               ".e...",
               ".fe..",
               "..fe.",
               "...e.",
               "..fe.",
               ".fe.."],
              [".f...",      # 1: the wave travels up (phase shift)
               ".fe..",
               "..fe.",
               "...e.",
               "..fe.",
               ".fe..",
               ".e...",
               ".fe..",
               "..e.."]]
SNIFFLE_DRIP = [".M.",
                ".L.",
                "MLM",
                "MWM",
                ".M."]
FEVER_FLUSH = [".C.C",
               "C.C."]
TUMMY_RUMBLE = ["..t...t..",
                ".tot.tot.",
                "to.oto.ot",
                "o...o...o",
                ".t...t...",
                "toto.ot..",
                "o.o.o..o."]
BORED_DOTS = ["ll..ll..ll.",
              "llo.llo.llo",
              ".oo..oo..oo"]
TINY_TRACKS = [".gg....g....g...",
               "gllg..glg...g..g",
               ".oo....o........"]
SWEAT_BEADS = ["..q.......",   # two teardrops (point up) and a small bead between them
               ".qbq....q.",
               "qbbwq..qbq",
               "qbbbq.qbwq",
               ".qqq...qq."]


def leaf_note():
    """A broad green leaf lying flat as a note: midrib, three dark scribble lines, held down by a tiny
    round grey pebble. Bank 0, 22x14."""
    W, H = 22, 14
    img = blank(W, H)
    cy0 = 8.5
    for y in range(H):
        for x in range(W):
            t = (x + 0.5 - 2) / 19.5          # 0 at the stem end, 1 at the tip
            if not 0 <= t <= 1:
                continue
            half = 5.2 * math.sin(math.pi * t) ** 0.75
            cy = cy0 - 1.2 * t                # tip curls up a little
            d = y + 0.5 - cy
            if abs(d) <= half:
                img[y][x] = 14 if d < -half * 0.35 else 13
    img = add_outline(img, 8)
    for x in range(3, 20):                    # midrib
        t = (x + 0.5 - 2) / 19.5
        img[int(cy0 - 1.2 * t)][x] = 14
    img[9][0] = img[9][1] = img[8][2] = 8     # stem
    # scribbles: short wavy dark lines on the lower half of the leaf (the note)
    for (x0, y0, n) in ((5, 10, 10), (6, 12, 7), (8, 6, 7)):
        for i in range(n):
            if i % 4 != 3:
                yy = y0 - (1 if i % 4 == 1 else 0)
                if img[yy][x0 + i] in (13, 14):
                    img[yy][x0 + i] = 2
    # the pebble holding it down (sits on the upper edge)
    peb = ["..oooo..",
           ".ogttgo.",
           "oggtgggo",
           "ogggggvo",
           ".ovvvvo.",
           "..oooo.."]
    return overlay_at(img, peb, K_UI, 10, 0)


def overlay_at(img, rows, key, ox, oy):
    out = [r[:] for r in img]
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != ".":
                out[oy + y][ox + x] = key[ch]
    return out


def art_d_overlays():
    return [
        ("mud_spot_a", from_strings(MUD_A, K_UI), 0),
        ("mud_spot_b", from_strings(MUD_B, K_UI), 0),
        ("mud_spot_c", from_strings(MUD_C, K_UI), 0),
        ("dust_puff0", from_strings(DUST_PUFF[0], K_UI), 0),
        ("dust_puff1", from_strings(DUST_PUFF[1], K_UI), 0),
        ("stink_wisp0", from_strings(STINK_WISP[0], K_UI), 0),
        ("stink_wisp1", from_strings(STINK_WISP[1], K_UI), 0),
        ("sniffle_drip", from_strings(SNIFFLE_DRIP, K_ENV), 1),
        ("fever_flush", from_strings(FEVER_FLUSH, K_CR), 2),
        ("tummy_rumble", from_strings(TUMMY_RUMBLE, K_UI), 0),
        ("bored_dots", from_strings(BORED_DOTS, K_UI), 0),
        ("leaf_note", leaf_note(), 0),
        ("tiny_tracks", from_strings(TINY_TRACKS, K_UI), 0),
        ("sweat_beads", from_strings(SWEAT_BEADS, K_CR), 2),
    ]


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


FONT = {
    "a": ".#.#.####.##.#", "b": "##.#.###.#.###.", "c": ".###..#..#...##", "d": "##.#.##.##.###.",
    "e": "####..##.#..###", "f": "####..##.#..#..", "g": ".###..#.##.#.##", "h": "#.##.####.##.#",
    "i": "###.#..#..#.###", "j": "..#..#..##.#.#.", "k": "#.##.###.#.##.#", "l": "#..#..#..#..###",
    "m": "#.#####.##.##.#", "n": "##.#.##.##.##.#", "o": ".#.#.##.##.#.#.", "p": "##.#.###.#..#..",
    "q": ".#.#.##.###..##", "r": "##.#.###.#.##.#", "s": ".###...#...###.", "t": "###.#..#..#..#.",
    "u": "#.##.##.##.####", "v": "#.##.##.##.#.#.", "w": "#.##.######.##.#" , "x": "#.##.#.#.#.##.#",
    "y": "#.##.#.#..#..#.", "z": "###..#.#.#..###", "_": "............###",
    "0": "####.##.##.####", "1": ".#.##..#..#.###", "2": "##...#.#.#..###", "3": "##...#.#...###.",
    "4": "#.##.####..#..#", "5": "####..##...###.", "6": ".###..####.####", "7": "###..#.#..#..#.",
    "8": "####.#####.####", "9": "####.####..###.", " ": "...............",
}
FONT["a"] = ".#." "#.#" "###" "#.#" "#.#"
FONT["h"] = "#.#" "#.#" "###" "#.#" "#.#"
FONT["w"] = "#.#" "#.#" "###" "###" "#.#"


def draw_text(canvas, x, y, text, col, s=1):
    for ch in text.lower():
        g = FONT.get(ch, FONT[" "])
        for i, b in enumerate(g):
            if b == "#":
                for yy in range(s):
                    for xx in range(s):
                        py, px = y + (i // 3) * s + yy, x + (i % 3) * s + xx
                        if 0 <= py < len(canvas) and 0 <= px < len(canvas[0]):
                            canvas[py][px] = col
        x += 4 * s


def build():
    creature = {
        "pebbling_rest": pebbling(0),
        "pebbling_puff": pebbling(1),
        "pebbling_rest_blink": pebbling(0, "blink"),
        "pebbling_puff_blink": pebbling(1, "blink"),
        "pebbling_eat0": pebbling(0.3, "happy", "open", sx=0.98, sy=1.04),
        "pebbling_eat1": pebbling(0.6, "happy", "chomp", sx=1.05, sy=0.92),
        "pebbling_happy0": pebbling(0.4, "big", "smile"),
        "pebbling_happy1": pebbling(0.0, "big", "smile", sx=0.9, sy=1.14, eye_gap=6),
        "pebbling_sad": pebbling(0.0, "sad", "frown", sx=1.04, sy=0.86, sink=1.0),
        "pebbling_tired": pebbling(0.2, "tired", "small", sx=1.02, sy=0.94, sink=0.5),
        "pebbling_sleep": pebbling(1.0, "sleep", "small", sx=1.03, sy=0.88, sink=1.0),
        "pebbling_refuse": pebbling(0.0, "squeeze", "flat", sx=0.97, sy=1.02, face_dx=-3, eye_gap=5),
    }
    sprites = [(k, v, 2) for k, v in creature.items()]
    sprites += [("dewstone_dark", dewstone("dark"), 2), ("dewstone_glow", dewstone("glow"), 2),
                ("dewstone_eyes", dewstone("eyes"), 2)]
    sprites += [
        ("burr", from_strings(BURR, K_UI), 0),
        ("leaf_blanket", leaf_blanket(), 0),
        ("sparkle0", from_strings(SPARKLE0, K_UI), 0),
        ("sparkle1", from_strings(SPARKLE1, K_UI), 0),
        ("crumb", from_strings(CRUMB, K_UI), 0),
        ("droplet", from_strings(DROPLET, K_CR), 2),
        ("zz", from_strings(ZZ, K_UI), 0),
        ("cracker", from_strings(CRACKER, K_UI), 0),
        ("raindrop", from_strings(RAINDROP, K_CR), 2),
        ("moss_bed", moss_bed(), 1),
        ("icon_pantry", icon(ICON_PANTRY), 0),
        ("icon_brush", icon(ICON_BRUSH), 0),
        ("icon_bed", icon_bed(), 0),
        ("icon_mend", icon_mend(), 0),
        ("icon_play", icon(ICON_PLAY), 0),
        ("icon_status", icon(ICON_STATUS), 0),
        ("icon_settings", icon_settings(), 0),
        ("glyph_cracker", from_strings(GLYPH_CRACKER, K_UI), 0),
        ("glyph_spark", from_strings(GLYPH_SPARK, K_UI), 0),
        ("glyph_droplet", from_strings(GLYPH_DROPLET, K_CR), 2),
        ("glyph_moon", from_strings(GLYPH_MOON, K_UI), 0),
        ("glyph_warmth", from_strings(GLYPH_WARMTH, K_UI), 0),
        ("riverbank", riverbank(), 1),
        ("waterline0", waterline(0), 1),
        ("waterline1", waterline(1), 1),
    ]
    # Art B: grown forms (appended; nothing above changes)
    for form in GROWN_FORMS:
        frames = form_frames(form)
        sprites += [("%s_%s" % (form, sfx), frames[sfx], 2) for sfx in FRAME_SUFFIXES]
    by = {n: img for n, img, _ in sprites}
    rest = [by["%s_rest" % f] for f in FORM_PREFIXES]
    sprites.append(("evolve_flash", evolve_flash([[[v != 0 for v in r] for r in im] for im in rest]), 0))
    # Art C: a chew frame per form + new props (appended; nothing above changes)
    sprites += [("%s_chew" % f, chew_frame(f), 2) for f in FORM_PREFIXES]
    sprites += art_c_props()
    # Elder (M8a): the last life stage, 13 frames, appended last (nothing above changes)
    frames = form_frames("elder")
    frames["chew"] = chew_frame("elder")
    sprites += [("elder_%s" % sfx, frames[sfx], 2) for sfx in FRAME_SUFFIXES + ["chew"]]
    # Art D: condition overlays (dirty, sick, hungry, bored, away, sweaty), appended last
    sprites += art_d_overlays()
    # M8b: Skimmer & Driftle (second branching axis), 13 frames each, appended last
    for form in ("skimmer", "driftle"):
        frames = form_frames(form)
        frames["chew"] = chew_frame(form)
        sprites += [("%s_%s" % (form, sfx), frames[sfx], 2) for sfx in FRAME_SUFFIXES + ["chew"]]
    # M8d: Dew Shop icon & River Berry treat
    sprites.append(("icon_shop", icon(ICON_SHOP), 0))
    sprites.append(("river_berry", from_strings(RIVER_BERRY, K_UI), 0))
    # Read activity: storybook icon + open book (2 page-turn frames)
    sprites.append(("icon_read", icon(ICON_READ), 0))
    sprites.append(("book0", from_strings(BOOK0, K_UI), 0))
    sprites.append(("book1", from_strings(BOOK1, K_UI), 0))
    return sprites


GROWN_FORMS = ["child", "brightstone", "cobble"]
FORM_PREFIXES = ["pebbling"] + GROWN_FORMS   # Art A-C forms (evolve_flash union, chew row)
KFORMS = FORM_PREFIXES + ["elder", "skimmer", "driftle"]  # kForms index order


def write_sources(sprites):
    os.makedirs(os.path.join(ROOT, "src", "gen"), exist_ok=True)
    hdr = ["// GENERATED by tools/gen_art.py - do not edit.", "#pragma once", "#include <cstdint>", "",
           "namespace art {", "",
           "struct Sprite {", "  uint8_t w, h;", "  uint8_t bank;          // palette bank (0 UI, 1 env, 2 creature)",
           "  const uint8_t* px;      // 4bpp, high nibble first, rows padded to whole bytes", "};", "",
           "// 3 banks x 16 (fb index = bank * 16 + local). Local index 0 is transparent in sprites.",
           "extern const uint8_t kPalette[48][3];",
           "// Night version of bank 1 (environment): copy over fb 16-31 after bedtime.",
           "extern const uint8_t kNightEnv[16][3];",
           "// Day environment themes (0 Dusk, 1 Dawn Mist, 2 Autumn Gold, 3 Moonlit Cove).",
           "extern const uint8_t kThemeEnv[4][16][3];", "",
           "// Anchors (logical px on the 80x48 stage):",
           "//   pebbling_*  40x26, same canvas for every frame, body bottom row y=24; M0 draws it at (20,16).",
           "//   dewstone_*  32x20, bottom row y=18; draw at (24,22) to sit in the same water.",
           "//   waterline*  48x4 at (16,38) over the base; moss_bed 46x10 at (17,33) over the base;",
           "//   leaf_blanket 42x9 at (19,37), drawn after the waterline: tucked up to the chin (Dormant).",
           "//   child_* / brightstone_* / cobble_*  40x26, same canvas and bottom row as pebbling_* (swap in place).",
           "//   elder_*  40x26, the Elder (last stage), same canvas and bottom row (swap in place).",
           "//   evolve_flash 40x26 bank 0: white silhouette glow covering every form, same anchor.",
           "// Art C props (bank 0 unless noted; draw at any stage position):",
           "//   teacup0/1 12x11 (steam wisps alternate), bristle0/1 14x9 (two sweep angles),",
           "//   splash0/1 14x6 bank 2 (droplets jump; put the bottom row on the waterline),",
           "//   warmth_puff 7x7 (floats up during a nuzzle), sweat_drop 4x6 bank 2, crumb2 3x3,",
           "//   sparkle_big 9x9, zz_big 9x9.",
           "// Art D condition overlays. Offsets are logical px relative to the PET CANVAS origin (stage (20,16));",
           "// 'pebbling / child' where they differ. Draw them after the pet; mud before the waterline.",
           "//   mud_spot_a 6x4 bank 0 at (5,16) left lower flank   (Clean < 60: a)",
           "//   mud_spot_b 5x5 bank 0 at (25,18) right lower flank (Clean < 40: a+b)",
           "//   mud_spot_c 7x4 bank 0 at (5,10) left upper flank   (Clean < 20: a+b+c)",
           "//   dust_puff0/1 7x6 bank 0 at (-6,13), left of the pet, alternate ~500 ms (Clean < 20)",
           "//   stink_wisp0/1 5x9 bank 0 at (34,-2) and a second copy at (2,-1) (other frame), Clean < 20",
           "//   sniffle_drip 3x5 bank 1 (water blues: not sick-tinted, dims with the night LUT like the river)",
           "//                at (18,13) / (18,12), between the eyes above the mouth",
           "//   fever_flush 4x2 bank 2 (coral, faint dither; takes the sick tint with the body) drawn twice:",
           "//                at (8,17) and (28,17) / (7,16) and (28,16)",
           "//   tummy_rumble 9x7 bank 0 at (37,13), beside the belly (hungry)",
           "//   bored_dots 11x3 bank 0 at (31,0), up right of the head (bored)",
           "//   sweat_beads 10x5 bank 2 at (14,6) / (14,4), on the forehead (right after exercise)",
           "//   leaf_note 22x14 bank 0 at (9,9) = stage (29,25), where the pet sat, with the pet gone (away);",
           "//   tiny_tracks 16x3 bank 0 at (31,20) = stage (51,36), rolled trail leading off to the right.", ""]
    src = ["// GENERATED by tools/gen_art.py - do not edit.", '#include "art.h"', "", "namespace art {", ""]
    src.append("const uint8_t kPalette[48][3] = {")
    for bi, bank in enumerate(BANKS):
        src.append("    // bank %d" % bi)
        for c in bank:
            src.append("    {%d, %d, %d}," % c)
    src.append("};\n")
    src.append("const uint8_t kNightEnv[16][3] = {")
    for c in NIGHT_ENV:
        src.append("    {%d, %d, %d}," % c)
    src.append("};\n")
    src.append("const uint8_t kThemeEnv[4][16][3] = {")
    for theme in THEME_ENVS:
        src.append("    {")
        for c in theme:
            src.append("        {%d, %d, %d}," % c)
        src.append("    },")
    src.append("};\n")
    for name, img, bank in sprites:
        src.append(c_array("k_" + name + "_px", pack4(img)))
        src.append("const Sprite %s = {%d, %d, %d, k_%s_px};\n" % (name, len(img[0]), len(img), bank, name))
        hdr.append("extern const Sprite %s;  // %dx%d bank %d" % (name, len(img[0]), len(img), bank))
    hdr += ["",
            "// Every form's 13 frames, same 40x26 canvas and bottom anchor (swap in place at (20,16)).",
            "// chew (Art C): chewing contentedly after a meal; alternate with eat1 or rest.",
            "struct FormFrames {",
            "  const Sprite *rest, *puff, *rest_blink, *puff_blink, *eat0, *eat1, *happy0, *happy1, *sad, *tired,",
            "      *sleep, *refuse, *chew;",
            "};",
            "// 0 pebbling (baby), 1 child (Pebblit), 2 brightstone (adult), 3 cobble (adult), 4 elder, 5 skimmer, 6 driftle.",
            "extern const FormFrames kForms[7];",
            "", "}  // namespace art", ""]
    src.append("const FormFrames kForms[7] = {")
    for f in KFORMS:
        src.append("    {" + ", ".join("&%s_%s" % (f, sfx) for sfx in FRAME_SUFFIXES + ["chew"]) + "},")
    src.append("};\n")
    src += ["}  // namespace art", ""]
    with open(os.path.join(ROOT, "src", "gen", "art.h"), "w", newline="\n") as f:
        f.write("\n".join(hdr))
    with open(os.path.join(ROOT, "src", "gen", "art.cpp"), "w", newline="\n") as f:
        f.write("\n".join(src))
    with open(os.path.join(ROOT, "art", "palette.gpl"), "w", newline="\n") as f:
        f.write("GIMP Palette\nName: Pebblit\nColumns: 16\n#\n")
        for bi, bank in enumerate(BANKS):
            for i, c in enumerate(bank):
                f.write("%3d %3d %3d\tbank%d_%d\n" % (c[0], c[1], c[2], bi, i))
        for i, c in enumerate(NIGHT_ENV):
            f.write("%3d %3d %3d\tnight_env_%d\n" % (c[0], c[1], c[2], i))


def write_preview(sprites):
    spr = {n: (img, b) for n, img, b in sprites}
    S = 3

    def scene(night, layers):
        env = NIGHT_ENV if night else ENV
        pal = [UI, env, CREATURE]
        bg = spr["riverbank"][0]
        c = [[env[bg[y][x]] for x in range(BG_W)] for y in range(BG_H)]
        for name, ox, oy in layers:
            img, bank = spr[name]
            for y, row in enumerate(img):
                for x, v in enumerate(row):
                    if v and 0 <= oy + y < BG_H and 0 <= ox + x < BG_W:
                        c[oy + y][ox + x] = pal[bank][v]
        if night:
            for (x, y) in ((12, 27), (30, 24), (47, 29), (63, 26), (71, 31), (22, 33)):
                c[y][x] = env[12]
        return c

    scenes = [
        ("day happy", scene(False, [("pebbling_happy0", 20, 16), ("waterline0", 16, 38), ("sparkle1", 58, 14),
                                    ("sparkle0", 16, 18), ("cracker", 64, 36)])),
        ("dewstone", scene(False, [("dewstone_glow", 24, 22), ("waterline1", 16, 38)])),
        ("night bed", scene(True, [("pebbling_sleep", 20, 16), ("moss_bed", 17, 33), ("zz", 56, 12)])),
        ("dormant", scene(True, [("pebbling_sleep", 20, 16), ("waterline0", 16, 38), ("leaf_blanket", 19, 37),
                                 ("zz", 56, 12)])),
    ]
    W = 4 * (BG_W * S + 8) + 8
    SS = 4  # scenes at 4x (the device shows them at 2x)
    cell_h = BG_H * SS + 30
    rows = [[(48, 44, 60)] * W for _ in range(2 * cell_h + 8)]
    for i, (label, c) in enumerate(scenes):
        ox = 8 + (i % 2) * (BG_W * SS + 12)
        oy = 8 + (i // 2) * cell_h
        for y in range(BG_H * SS):
            for x in range(BG_W * SS):
                rows[oy + y][ox + x] = c[y // SS][x // SS]
        draw_text(rows, ox, oy + BG_H * SS + 6, label, (230, 230, 240), 3)
    # all four scenes again at 2x (true device size) on the right
    for i, (label, c) in enumerate(scenes):
        ox = 8 + 2 * (BG_W * SS + 12) + (i % 1) * 0
        oy = 8 + i * (BG_H * 2 + 8)
        for y in range(BG_H * 2):
            for x in range(BG_W * 2):
                if ox + x < W:
                    rows[oy + y][ox + x] = c[y // 2][x // 2]

    # sprite sheet: flow layout, each sprite at S on a light checker, label underneath
    order = [n for n, _, _ in sprites if n != "riverbank" and not n.startswith(tuple(f + "_" for f in GROWN_FORMS + ["elder"]))
             and n not in ART_C_NAMES and n not in ART_D_NAMES]
    cells = []
    for n in order:
        img, bank = spr[n]
        w, h = len(img[0]), len(img)
        cw = max(w * S, len(n) * 8) + 8
        cells.append((n, img, bank, cw, h * S + 22))
    x, y, line_h = 8, 0, 0
    sheet_rows = [[(208, 208, 214)] * W for _ in range(1600)]
    for (xx, yy) in [(x, y) for y in range(1600) for x in range(W)]:
        if ((xx // 6) + (yy // 6)) % 2:
            sheet_rows[yy][xx] = (222, 222, 228)
    y = 8
    for n, img, bank, cw, ch in cells:
        if x + cw > W:
            x, y = 8, y + line_h + 6
            line_h = 0
        pal = BANKS[bank]
        for sy, row in enumerate(img):
            for sx, v in enumerate(row):
                if v:
                    for a in range(S):
                        for b in range(S):
                            sheet_rows[y + sy * S + a][x + sx * S + b] = pal[v]
        draw_text(sheet_rows, x, y + len(img) * S + 4, n, (40, 36, 70), 2)
        line_h = max(line_h, ch)
        x += cw + 6
    sheet_rows = sheet_rows[:y + line_h + 8]
    forms_rows = forms_section(spr, scene, W) + art_c_section(spr, scene, W) + art_d_section(spr, W)
    # palette strip (day banks + night env)
    pal_rows = []
    for bank in (UI, ENV, CREATURE, NIGHT_ENV):
        for _ in range(14):
            pal_rows.append([bank[min(15, xx // (W // 16))] for xx in range(W)])
    write_png(os.path.join(ROOT, "art", "preview.png"), rows + sheet_rows + forms_rows + pal_rows)


def forms_section(spr, scene, W):
    """Art B part of the preview: per-form labelled rows (12 frames), a lineup of all 4 forms with
    their black silhouettes and the evolve flash, and a day scene per grown form (4x + 2x)."""
    BGC, LBL = (48, 44, 60), (230, 230, 240)
    out = []

    def canvas(hgt, col=BGC):
        return [[col] * W for _ in range(hgt)]

    def put(cv, img, pal, ox, oy, s, colour=None):
        for yy, row in enumerate(img):
            for xx, v in enumerate(row):
                if v:
                    for a in range(s):
                        for b in range(s):
                            py, px = oy + yy * s + a, ox + xx * s + b
                            if 0 <= py < len(cv) and 0 <= px < W:
                                cv[py][px] = colour or pal[v]

    S = 3
    titles = {"child": "pebblit (child)", "brightstone": "brightstone (adult, attentive)",
              "cobble": "cobble (adult, uneven)", "elder": "elder (last stage)",
              "skimmer": "skimmer (adult, play-heavy)", "driftle": "driftle (adult, calm)"}
    for f in GROWN_FORMS + ["elder", "skimmer", "driftle"]:
        sfxs = FRAME_SUFFIXES + (["chew"] if f in ("elder", "skimmer", "driftle") else [])
        nrow = (len(sfxs) + 5) // 6
        cv = canvas(16 + nrow * (SPR_H * S + 22))
        draw_text(cv, 8, 4, titles[f], LBL, 2)
        for i, sfx in enumerate(sfxs):
            ox = 8 + (i % 6) * (SPR_W * S + 42)
            oy = 18 + (i // 6) * (SPR_H * S + 22)
            for yy in range(SPR_H * S):     # light checker behind each frame
                for xx in range(SPR_W * S):
                    cv[oy + yy][ox + xx] = (222, 222, 228) if ((xx // 6) + (yy // 6)) % 2 else (208, 208, 214)
            put(cv, spr["%s_%s" % (f, sfx)][0], CREATURE, ox, oy, S)
            draw_text(cv, ox, oy + SPR_H * S + 4, sfx, LBL, 2)
        out += cv
    # lineup: the life line in colour, black silhouettes underneath (silhouette check), evolve flash
    names = KFORMS + ["evolve_flash"]
    per_row = 6
    n_rows = (len(names) + per_row - 1) // per_row
    row_h = 2 * (SPR_H * S) + 46
    cv = canvas(24 + n_rows * row_h)
    draw_text(cv, 8, 4, "life line and silhouette check", LBL, 2)
    for i, n in enumerate(names):
        ox = 8 + (i % per_row) * (SPR_W * S + 36)
        oy = 20 + (i // per_row) * row_h
        key = n if n == "evolve_flash" else n + "_rest"
        img, bank = spr[key]
        for yy in range(2 * (SPR_H * S) + 26):
            for xx in range(SPR_W * S):
                if ox + xx < W:
                    cv[oy + yy][ox + xx] = (226, 238, 250) if n != "evolve_flash" else (74, 62, 132)
        put(cv, img, BANKS[bank], ox, oy, S)
        if n != "evolve_flash":
            put(cv, img, None, ox, oy + SPR_H * S + 26, S, colour=(0, 0, 0))
        draw_text(cv, ox, oy + 2 * (SPR_H * S) + 30, n, LBL, 2)
    out += cv
    # day scenes per grown form: 4x row, 2x row underneath
    scenes = [
        ("pebblit day", scene(False, [("child_happy0", 20, 16), ("waterline0", 16, 38), ("sparkle0", 62, 14)])),
        ("brightstone day", scene(False, [("brightstone_rest", 20, 16), ("waterline0", 16, 38),
                                          ("sparkle1", 58, 10)])),
        ("cobble day", scene(False, [("cobble_rest", 20, 16), ("waterline1", 16, 38), ("cracker", 66, 36)])),
        ("elder day", scene(False, [("elder_rest", 20, 16), ("waterline0", 16, 38), ("sparkle0", 60, 12)])),
        ("elder happy", scene(False, [("elder_happy0", 20, 16), ("waterline1", 16, 38), ("warmth_puff", 62, 10)])),
        ("elder sleep", scene(True, [("elder_sleep", 20, 16), ("moss_bed", 17, 33), ("zz", 56, 12)])),
    ]
    SS = 4
    blk = BG_H * SS + 30 + BG_H * 2 + 16
    cv = canvas(2 * blk)
    for i, (label, c) in enumerate(scenes):
        k, base = i % 3, (i // 3) * blk
        ox = 8 + k * (BG_W * SS + 8)
        for y in range(BG_H * SS):
            for x in range(BG_W * SS):
                if ox + x < W:
                    cv[base + y][ox + x] = c[y // SS][x // SS]
        draw_text(cv, ox, base + BG_H * SS + 6, label, LBL, 3)
        ox2, oy2 = 8 + k * (BG_W * 2 + 12), base + BG_H * SS + 30
        for y in range(BG_H * 2):
            for x in range(BG_W * 2):
                cv[oy2 + y][ox2 + x] = c[y // 2][x // 2]
    out += cv
    return out


ART_C_PROPS = ["teacup0", "teacup1", "bristle0", "bristle1", "splash0", "splash1", "warmth_puff", "sweat_drop",
               "crumb2", "sparkle_big", "zz_big"]
ART_C_NAMES = set(ART_C_PROPS) | {"%s_chew" % f for f in FORM_PREFIXES}
ICONS = ["icon_pantry", "icon_brush", "icon_play", "icon_bed", "icon_mend", "icon_status", "icon_settings"]


def art_c_section(spr, scene, W):
    """Art C part of the preview: chew frames per form, the new props (on a checker and in scenes),
    and an icon readability check: 3x on the dark carousel panel and 2x in the white thought bubble,
    both at true device pixels (shown 2x here) and at 1:1."""
    BGC, LBL = (48, 44, 60), (230, 230, 240)
    out = []

    def canvas(hgt, col=BGC):
        return [[col] * W for _ in range(hgt)]

    def put(cv, img, pal, ox, oy, s):
        for yy, row in enumerate(img):
            for xx, v in enumerate(row):
                if v:
                    for a in range(s):
                        for b in range(s):
                            py, px = oy + yy * s + a, ox + xx * s + b
                            if 0 <= py < len(cv) and 0 <= px < W:
                                cv[py][px] = pal[v]

    def checker(cv, ox, oy, w, h):
        for yy in range(h):
            for xx in range(w):
                cv[oy + yy][ox + xx] = (222, 222, 228) if ((xx // 6) + (yy // 6)) % 2 else (208, 208, 214)

    S = 3
    cv = canvas(20 + 2 * (SPR_H * S + 22) + 100)
    draw_text(cv, 8, 4, "art c  chew frames  top rest  bottom chew", LBL, 2)
    for i, f in enumerate(FORM_PREFIXES):
        for j, sfx in enumerate(("rest", "chew")):
            ox = 8 + i * (SPR_W * S + 40)
            oy = 20 + j * (SPR_H * S + 22)
            checker(cv, ox, oy, SPR_W * S, SPR_H * S)
            put(cv, spr["%s_%s" % (f, sfx)][0], CREATURE, ox, oy, S)
            draw_text(cv, ox, oy + SPR_H * S + 4, "%s_%s" % (f, sfx), LBL, 2)
    # props at 4x on a checker
    S4 = 6
    x, y0 = 8, 20 + 2 * (SPR_H * S + 22) + 4
    for n in ART_C_PROPS:
        img, bank = spr[n]
        w, h = len(img[0]) * S4, len(img) * S4
        cw = max(w, len(n) * 8)
        checker(cv, x, y0, w, h)
        put(cv, img, BANKS[bank], x, y0, S4)
        draw_text(cv, x, y0 + 72, n, LBL, 2)
        x += cw + 8
    out += cv
    # scenes using the new art (4x)
    scenes = [
        ("chew", scene(False, [("pebbling_chew", 20, 16), ("waterline0", 16, 38), ("crumb2", 58, 32),
                               ("crumb", 18, 30), ("crumb2", 62, 26), ("teacup0", 64, 34)])),
        ("brush and splash", scene(False, [("child_happy0", 20, 16), ("waterline1", 16, 38), ("bristle0", 52, 14),
                                           ("splash0", 8, 34), ("splash1", 58, 34), ("sparkle_big", 10, 12)])),
        ("nuzzle and refuse", scene(False, [("brightstone_refuse", 20, 16), ("waterline0", 16, 38),
                                            ("sweat_drop", 54, 16), ("warmth_puff", 62, 8), ("warmth_puff", 12, 14)])),
        ("night zz", scene(True, [("cobble_sleep", 20, 16), ("moss_bed", 17, 33), ("zz_big", 58, 6),
                                  ("zz", 52, 14)])),
    ]
    SS = 4
    cv = canvas(2 * (BG_H * SS + 30))
    for i, (label, c) in enumerate(scenes):
        ox = 8 + (i % 2) * (BG_W * SS + 12)
        oy = (i // 2) * (BG_H * SS + 30)
        for yy in range(BG_H * SS):
            for xx in range(BG_W * SS):
                cv[oy + yy][ox + xx] = c[yy // SS][xx // SS]
        draw_text(cv, ox, oy + BG_H * SS + 6, label, LBL, 3)
        ox2, oy2 = 8 + 2 * (BG_W * SS + 12), 8 + i * (BG_H * 2 + 8)
        if oy2 + BG_H * 2 <= len(cv):
            for yy in range(BG_H * 2):
                for xx in range(BG_W * 2):
                    if ox2 + xx < W:
                        cv[oy2 + yy][ox2 + xx] = c[yy // 2][xx // 2]
    out += cv
    # icon readability: device pixels (fb), shown at Z = 2 and Z = 1
    strip, border, white = UI[7], UI[8], UI[5]
    pw = 44                      # panel cell, device px; icon drawn at 3x inside
    cell = pw + 4 + 34 + 8       # panel + bubble + gap, device px

    def icon_pair(cv, n, ox, oy, Z):
        img = spr[n][0]
        for yy in range(pw * Z):
            for xx in range(pw * Z):
                edge = yy < Z or xx < Z or yy >= (pw - 1) * Z or xx >= (pw - 1) * Z
                cv[oy + yy][ox + xx] = border if edge else strip
        put(cv, img, UI, ox + 4 * Z, oy + 4 * Z, 3 * Z)
        bx, by = ox + (pw + 4) * Z, oy + 8 * Z          # white bubble 34x28, icon at 2x
        for yy in range(28 * Z):
            for xx in range(34 * Z):
                u, v = (xx / Z + 0.5 - 17) / 17, (yy / Z + 0.5 - 14) / 14
                cv[by + yy][bx + xx] = white if u * u + v * v <= 1 else strip
        put(cv, img, UI, bx + 5 * Z, by + 2 * Z, 2 * Z)

    row_h = pw * 2 + 24
    cv = canvas(20 + 2 * row_h + pw + 12)
    draw_text(cv, 8, 4, "icons  3x on the carousel panel  2x in the thought bubble  device px x2  then x1", LBL, 2)
    for k, n in enumerate(ICONS):
        ox, oy = 8 + (k % 4) * (cell * 2 + 12), 20 + (k // 4) * row_h
        icon_pair(cv, n, ox, oy, 2)
        draw_text(cv, ox, oy + pw * 2 + 4, n[5:], LBL, 2)
    for k, n in enumerate(ICONS):
        icon_pair(cv, n, 8 + k * (cell + 4), 20 + 2 * row_h, 1)
    out += cv
    return out


ART_D_NAMES = ["mud_spot_a", "mud_spot_b", "mud_spot_c", "dust_puff0", "dust_puff1", "stink_wisp0", "stink_wisp1",
               "sniffle_drip", "fever_flush", "tummy_rumble", "bored_dots", "leaf_note", "tiny_tracks",
               "sweat_beads"]
# Intended offsets relative to the pet canvas origin (stage (20,16)); same for pebbling_* and child_*
# unless two values are given (pebbling / child).
PET = (20, 16)
D_OFF = {
    "mud_spot_a": (5, 16), "mud_spot_b": (25, 18), "mud_spot_c": (5, 10),
    "dust_puff": (-6, 13), "stink_wisp": (34, -2), "stink_wisp_l": (2, -1),
    "sniffle_drip": ((18, 13), (18, 12)),
    "fever_flush_l": ((8, 17), (7, 16)), "fever_flush_r": ((28, 17), (28, 16)),
    "tummy_rumble": (37, 13), "bored_dots": (31, 0), "sweat_beads": ((14, 6), (14, 4)),
    "leaf_note": (9, 9), "tiny_tracks": (31, 20),
}


def sick_rgb(c):
    return (c[0] * 78 // 100, c[1] * 88 // 100, c[2] * 72 // 100)


def art_d_section(spr, W):
    """Art D part of the preview: the condition overlays at 6x on a checker, then composited scenes on the
    day background (4x and the true device size 2x). The sick scene applies gfx::sickTint to bank 2."""
    BGC, LBL = (48, 44, 60), (230, 230, 240)
    out = []

    def canvas(hgt, col=BGC):
        return [[col] * W for _ in range(hgt)]

    def put(cv, img, pal, ox, oy, s):
        for yy, row in enumerate(img):
            for xx, v in enumerate(row):
                if v:
                    for a in range(s):
                        for b in range(s):
                            py, px = oy + yy * s + a, ox + xx * s + b
                            if 0 <= py < len(cv) and 0 <= px < W:
                                cv[py][px] = pal[v]

    def checker(cv, ox, oy, w, h):
        for yy in range(h):
            for xx in range(w):
                cv[oy + yy][ox + xx] = (222, 222, 228) if ((xx // 6) + (yy // 6)) % 2 else (208, 208, 214)

    S6 = 6
    cv = canvas(20 + 2 * (14 * S6 + 26))
    draw_text(cv, 8, 4, "art d  condition overlays at 6x", LBL, 2)
    x, y0, line_h = 8, 20, 0
    for n in ART_D_NAMES:
        img, bank = spr[n]
        w, h = len(img[0]) * S6, len(img) * S6
        cw = max(w, len(n) * 8)
        if x + cw > W:
            x, y0 = 8, y0 + line_h + 26
            line_h = 0
        checker(cv, x, y0, w, h)
        put(cv, img, BANKS[bank], x, y0, S6)
        draw_text(cv, x, y0 + h + 4, n, LBL, 2)
        line_h = max(line_h, h)
        x += cw + 10
    out += cv[:y0 + line_h + 26]

    def comp(layers, sick=False):
        cre = [sick_rgb(c) if i not in (0, 10) else c for i, c in enumerate(CREATURE)] if sick else CREATURE
        pal = [UI, ENV, cre]
        bg = spr["riverbank"][0]
        c = [[ENV[bg[y][x]] for x in range(BG_W)] for y in range(BG_H)]
        for name, ox, oy in layers:
            img, bank = spr[name]
            for y, row in enumerate(img):
                for x, v in enumerate(row):
                    if v and 0 <= oy + y < BG_H and 0 <= ox + x < BG_W:
                        c[oy + y][ox + x] = pal[bank][v]
        return c

    def at(name, key, child=False):
        o = D_OFF[key]
        if isinstance(o[0], tuple):
            o = o[1] if child else o[0]
        return (name, PET[0] + o[0], PET[1] + o[1])

    def pet(f, ch=True):
        return [(f, PET[0], PET[1]), ("waterline0", 16, 38)]

    scenes = [
        ("a  clean 50", comp(pet("child_rest") + [at("mud_spot_a", "mud_spot_a")])),
        ("b  clean 15", comp(pet("child_rest") + [at("mud_spot_a", "mud_spot_a"), at("mud_spot_b", "mud_spot_b"),
                                                 at("mud_spot_c", "mud_spot_c"), at("dust_puff0", "dust_puff"),
                                                 at("stink_wisp0", "stink_wisp"), at("stink_wisp1", "stink_wisp_l")])),
        ("c  sick", comp(pet("child_rest") + [at("sniffle_drip", "sniffle_drip", True),
                                               at("fever_flush", "fever_flush_l", True),
                                               at("fever_flush", "fever_flush_r", True)], sick=True)),
        ("d  hungry", comp(pet("child_rest") + [at("tummy_rumble", "tummy_rumble")])),
        ("e  exploring", comp([("waterline1", 16, 38), at("leaf_note", "leaf_note"), at("tiny_tracks", "tiny_tracks")])),
        ("f  pebbling sick", comp(pet("pebbling_rest") + [at("sniffle_drip", "sniffle_drip"),
                                                           at("fever_flush", "fever_flush_l"),
                                                           at("fever_flush", "fever_flush_r")], sick=True)),
        ("g  bored", comp(pet("pebbling_rest") + [at("bored_dots", "bored_dots")])),
        ("h  after workout", comp(pet("pebbling_happy0") + [at("sweat_beads", "sweat_beads")])),
        ("i  pebbling clean 15", comp(pet("pebbling_rest") + [at("mud_spot_a", "mud_spot_a"),
                                                              at("mud_spot_b", "mud_spot_b"),
                                                              at("mud_spot_c", "mud_spot_c"),
                                                              at("dust_puff1", "dust_puff"),
                                                              at("stink_wisp1", "stink_wisp")])),
    ]
    SS = 4
    blk = BG_H * SS + 30
    cv = canvas(3 * blk + 20)
    draw_text(cv, 8, 4, "art d scenes  4x", LBL, 2)
    for i, (label, c) in enumerate(scenes):
        k, base = i % 3, 20 + (i // 3) * blk
        ox = 8 + k * (BG_W * SS + 8)
        for yy in range(BG_H * SS):
            for xx in range(BG_W * SS):
                if ox + xx < W:
                    cv[base + yy][ox + xx] = c[yy // SS][xx // SS]
        draw_text(cv, ox, base + BG_H * SS + 6, label, LBL, 3)
    out += cv
    # the same scenes at true device size (2x)
    cv = canvas(20 + 2 * (BG_H * 2 + 24))
    draw_text(cv, 8, 4, "art d scenes  device size 2x", LBL, 2)
    for i, (label, c) in enumerate(scenes):
        k, base = i % 5, 20 + (i // 5) * (BG_H * 2 + 24)
        ox = 8 + k * (BG_W * 2 + 36)
        for yy in range(BG_H * 2):
            for xx in range(BG_W * 2):
                cv[base + yy][ox + xx] = c[yy // 2][xx // 2]
        draw_text(cv, ox, base + BG_H * 2 + 4, label.split()[0], LBL, 2)
    out += cv
    return out


def main():
    sprites = build()
    write_sources(sprites)
    write_preview(sprites)
    for n, img, b in sprites:
        print("%-22s %2dx%-2d bank %d" % (n, len(img[0]), len(img), b))


if __name__ == "__main__":
    main()
