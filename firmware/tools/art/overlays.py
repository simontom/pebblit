"""Art D condition overlays (dirty, sick, hungry, bored, away, sweaty) and pet-relative offsets."""
import math

from .draw import K_CR, K_ENV, K_UI, add_outline, blank, from_strings, overlay_at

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
