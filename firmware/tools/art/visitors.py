"""Riverbank visitors: a little sheep (grazes on the right bank) and a small round river dinosaur (wades on
the left). Hand-typed, bank 0, two frames each. Drawn from scratch for Pebblit (no external assets).

The dinosaur is a soft, round long-necked wader in moss green with sand-yellow back dots: never a grey
running T-rex, nothing from an existing game.
"""
from .draw import K_UI, from_strings

SHEEP_UP = ["......gg.gg.......",
            "...gggwwgwwgg.....",
            "..gwwlwwwwlwwg....",
            ".gwlwwwwlwwwwwgpp.",
            ".gwwwwlwwwwwlwgppp",
            ".glwwwwwwlwwwwgpkp",
            ".gwwlwwwwwwlwwgpp.",
            "..gwwwwlwwwwwg....",
            "...gggggggggg.....",
            "....p.p...p.p.....",
            "....p.p...p.p.....",
            "....p.p...p.p....."]
SHEEP_GRAZE = ["......gg.gg.......",
               "...gggwwgwwgg.....",
               "..gwwlwwwwlwwg....",
               ".gwlwwwwlwwwwwg...",
               ".gwwwwlwwwwwlwg...",
               ".glwwwwwwlwwwwgpp.",
               ".gwwlwwwwwwlwwgppp",
               "..gwwwwlwwwwwg.pkp",
               "...gggggggggg..ppe",
               "....p.p...p.p...ef",
               "....p.p...p.p.....",
               "....p.p...p.p....."]
DINO = ["..ooo...........",
        ".oeeeo..........",
        "oeekeeo.........",
        "oeeeeeo.........",
        ".oofeeo.........",
        "...oeeo.........",
        "...oeeo..oo.....",
        "...oeeeooyeoo...",
        "..oeeeyeeeeyeo..",
        ".oeffffeeeeeeeo.",
        ".oeffffeeeeeeeeo",
        ".oeeffeeeeeeoooo",
        "..oooooooooo...."]


def _nod(rows, n_head=5):
    """Second dino frame: the head and upper neck lean one pixel forward-down (a curious nod)."""
    return ["." + r[:-1] for r in rows[:n_head]] + rows[n_head:]


def visitor_sprites():
    dino = from_strings(DINO, K_UI)
    return [
        ("visitor_sheep0", from_strings(SHEEP_UP, K_UI), 0),
        ("visitor_sheep1", from_strings(SHEEP_GRAZE, K_UI), 0),
        ("visitor_dino0", dino, 0),
        ("visitor_dino1", from_strings(_nod(DINO), K_UI), 0),
    ]
