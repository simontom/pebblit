"""Props, glyphs, treats, books, and Art C activity props."""
import math

from .draw import K_CR, K_UI, add_outline, blank, from_strings, overlay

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

RIVER_BERRY = [
    "...ef..",
    "..e..e.",
    ".prrrp.",
    "prwwrrp",
    "prrrrrp",
    ".prrrp.",
    "..ppp..",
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

ART_C_PROPS = ["teacup0", "teacup1", "bristle0", "bristle1", "splash0", "splash1", "warmth_puff", "sweat_drop",
               "crumb2", "sparkle_big", "zz_big"]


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
