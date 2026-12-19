"""Preview PNG composer (scenes, sprite sheet, Art B/C/D sections, and palette strip)."""
import os

from .creature_data import KFORMS
from .overlays import ART_D_NAMES
from .palette import BANKS, CREATURE, ENV, NIGHT_ENV, UI
from .preview_sections import ART_C_NAMES, art_c_section, art_d_section, forms_section
from .preview_util import draw_text, make_canvas, write_png
from .scene import BG_H, BG_W


def write_preview(sprites, root):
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
    rows = make_canvas(W, 2 * cell_h + 8)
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
    # every grown form has its own labelled row in forms_section, so only Pebbling's frames go here
    order = [n for n, _, _ in sprites if n != "riverbank" and not n.startswith(tuple(f + "_" for f in KFORMS[1:]))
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
    write_png(os.path.join(root, "art", "preview.png"), rows + sheet_rows + forms_rows + pal_rows)
