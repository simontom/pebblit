"""Carousel UI icons (12x12, bank 0, 1 px prop outline)."""
import math

from .draw import K_UI, add_outline, blank, fix, from_strings, overlay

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

ICONS = ["icon_pantry", "icon_brush", "icon_play", "icon_bed", "icon_mend", "icon_status", "icon_settings"]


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
