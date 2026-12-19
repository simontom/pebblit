"""Preview sheet sections for Art B (grown forms), Art C (chew/props/icons), and Art D (overlays)."""

from .creature_data import FORM_PREFIXES, FRAME_SUFFIXES, GROWN_FORMS, KFORMS, SPR_H, SPR_W
from .icons import ICONS
from .overlays import ART_D_NAMES, D_OFF, PET
from .palette import BANKS, CREATURE, ENV, UI
from .preview_util import PREVIEW_LBL, blit_sprite, draw_checker, draw_text, make_canvas
from .props import ART_C_PROPS
from .scene import BG_H, BG_W

ART_C_NAMES = set(ART_C_PROPS) | {"%s_chew" % f for f in FORM_PREFIXES}


def forms_section(spr, scene, W):
    """Art B part of the preview: per-form labelled rows (12 frames), a lineup of all 4 forms with
    their black silhouettes and the evolve flash, and a day scene per grown form (4x + 2x)."""
    out = []
    S = 3
    titles = {"child": "pebblit (child)", "brightstone": "brightstone (adult, attentive)",
              "cobble": "cobble (adult, uneven)", "elder": "elder (last stage)",
              "skimmer": "skimmer (adult, play-heavy)", "driftle": "driftle (adult, calm)",
              "teen": "shingle (teen)", "glint": "glint (adult, curious)",
              "puddingstone": "puddingstone (adult, foodie)"}
    late = ["elder", "skimmer", "driftle", "teen", "glint", "puddingstone"]  # 13 frames incl. chew
    for f in GROWN_FORMS + late:
        sfxs = FRAME_SUFFIXES + (["chew"] if f in late else [])
        nrow = (len(sfxs) + 5) // 6
        cv = make_canvas(W, 16 + nrow * (SPR_H * S + 22))
        draw_text(cv, 8, 4, titles[f], PREVIEW_LBL, 2)
        for i, sfx in enumerate(sfxs):
            ox = 8 + (i % 6) * (SPR_W * S + 42)
            oy = 18 + (i // 6) * (SPR_H * S + 22)
            draw_checker(cv, ox, oy, SPR_W * S, SPR_H * S)
            blit_sprite(cv, spr["%s_%s" % (f, sfx)][0], CREATURE, ox, oy, S)
            draw_text(cv, ox, oy + SPR_H * S + 4, sfx, PREVIEW_LBL, 2)
        out += cv
    # lineup: the life line in colour, black silhouettes underneath (silhouette check), evolve flash
    names = KFORMS + ["evolve_flash"]
    per_row = 6
    n_rows = (len(names) + per_row - 1) // per_row
    row_h = 2 * (SPR_H * S) + 46
    cv = make_canvas(W, 24 + n_rows * row_h)
    draw_text(cv, 8, 4, "life line and silhouette check", PREVIEW_LBL, 2)
    for i, n in enumerate(names):
        ox = 8 + (i % per_row) * (SPR_W * S + 36)
        oy = 20 + (i // per_row) * row_h
        key = n if n == "evolve_flash" else n + "_rest"
        img, bank = spr[key]
        for yy in range(2 * (SPR_H * S) + 26):
            for xx in range(SPR_W * S):
                if ox + xx < W:
                    cv[oy + yy][ox + xx] = (226, 238, 250) if n != "evolve_flash" else (74, 62, 132)
        blit_sprite(cv, img, BANKS[bank], ox, oy, S)
        if n != "evolve_flash":
            blit_sprite(cv, img, None, ox, oy + SPR_H * S + 26, S, colour=(0, 0, 0))
        draw_text(cv, ox, oy + 2 * (SPR_H * S) + 30, n, PREVIEW_LBL, 2)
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
        ("glint day", scene(False, [("glint_rest", 20, 16), ("waterline0", 16, 38), ("sparkle1", 60, 10)])),
        ("puddingstone day", scene(False, [("puddingstone_happy0", 20, 16), ("waterline1", 16, 38),
                                           ("cracker", 66, 36)])),
    ]
    SS = 4
    blk = BG_H * SS + 30 + BG_H * 2 + 16
    cv = make_canvas(W, (len(scenes) + 2) // 3 * blk)
    for i, (label, c) in enumerate(scenes):
        k, base = i % 3, (i // 3) * blk
        ox = 8 + k * (BG_W * SS + 8)
        for y in range(BG_H * SS):
            for x in range(BG_W * SS):
                if ox + x < W:
                    cv[base + y][ox + x] = c[y // SS][x // SS]
        draw_text(cv, ox, base + BG_H * SS + 6, label, PREVIEW_LBL, 3)
        ox2, oy2 = 8 + k * (BG_W * 2 + 12), base + BG_H * SS + 30
        for y in range(BG_H * 2):
            for x in range(BG_W * 2):
                cv[oy2 + y][ox2 + x] = c[y // 2][x // 2]
    out += cv
    return out


def art_c_section(spr, scene, W):
    """Art C part of the preview: chew frames per form, the new props (on a checker and in scenes),
    and an icon readability check: 3x on the dark carousel panel and 2x in the white thought bubble,
    both at true device pixels (shown 2x here) and at 1:1."""
    out = []
    S = 3
    cv = make_canvas(W, 20 + 2 * (SPR_H * S + 22) + 100)
    draw_text(cv, 8, 4, "art c  chew frames  top rest  bottom chew", PREVIEW_LBL, 2)
    for i, f in enumerate(FORM_PREFIXES):
        for j, sfx in enumerate(("rest", "chew")):
            ox = 8 + i * (SPR_W * S + 40)
            oy = 20 + j * (SPR_H * S + 22)
            draw_checker(cv, ox, oy, SPR_W * S, SPR_H * S)
            blit_sprite(cv, spr["%s_%s" % (f, sfx)][0], CREATURE, ox, oy, S)
            draw_text(cv, ox, oy + SPR_H * S + 4, "%s_%s" % (f, sfx), PREVIEW_LBL, 2)
    # props at 4x on a checker
    S4 = 6
    x, y0 = 8, 20 + 2 * (SPR_H * S + 22) + 4
    for n in ART_C_PROPS:
        img, bank = spr[n]
        w, h = len(img[0]) * S4, len(img) * S4
        cw = max(w, len(n) * 8)
        draw_checker(cv, x, y0, w, h)
        blit_sprite(cv, img, BANKS[bank], x, y0, S4)
        draw_text(cv, x, y0 + 72, n, PREVIEW_LBL, 2)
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
    cv = make_canvas(W, 2 * (BG_H * SS + 30))
    for i, (label, c) in enumerate(scenes):
        ox = 8 + (i % 2) * (BG_W * SS + 12)
        oy = (i // 2) * (BG_H * SS + 30)
        for yy in range(BG_H * SS):
            for xx in range(BG_W * SS):
                cv[oy + yy][ox + xx] = c[yy // SS][xx // SS]
        draw_text(cv, ox, oy + BG_H * SS + 6, label, PREVIEW_LBL, 3)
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
        blit_sprite(cv, img, UI, ox + 4 * Z, oy + 4 * Z, 3 * Z)
        bx, by = ox + (pw + 4) * Z, oy + 8 * Z          # white bubble 34x28, icon at 2x
        for yy in range(28 * Z):
            for xx in range(34 * Z):
                u, v = (xx / Z + 0.5 - 17) / 17, (yy / Z + 0.5 - 14) / 14
                cv[by + yy][bx + xx] = white if u * u + v * v <= 1 else strip
        blit_sprite(cv, img, UI, bx + 5 * Z, by + 2 * Z, 2 * Z)

    row_h = pw * 2 + 24
    cv = make_canvas(W, 20 + 2 * row_h + pw + 12)
    draw_text(cv, 8, 4, "icons  3x on the carousel panel  2x in the thought bubble  device px x2  then x1", PREVIEW_LBL, 2)
    for k, n in enumerate(ICONS):
        ox, oy = 8 + (k % 4) * (cell * 2 + 12), 20 + (k // 4) * row_h
        icon_pair(cv, n, ox, oy, 2)
        draw_text(cv, ox, oy + pw * 2 + 4, n[5:], PREVIEW_LBL, 2)
    for k, n in enumerate(ICONS):
        icon_pair(cv, n, 8 + k * (cell + 4), 20 + 2 * row_h, 1)
    out += cv
    return out


def sick_rgb(c):
    return (c[0] * 78 // 100, c[1] * 88 // 100, c[2] * 72 // 100)


def art_d_section(spr, W):
    """Art D part of the preview: the condition overlays at 6x on a checker, then composited scenes on the
    day background (4x and the true device size 2x). The sick scene applies gfx::sickTint to bank 2."""
    out = []
    S6 = 6
    cv = make_canvas(W, 20 + 2 * (14 * S6 + 26))
    draw_text(cv, 8, 4, "art d  condition overlays at 6x", PREVIEW_LBL, 2)
    x, y0, line_h = 8, 20, 0
    for n in ART_D_NAMES:
        img, bank = spr[n]
        w, h = len(img[0]) * S6, len(img) * S6
        cw = max(w, len(n) * 8)
        if x + cw > W:
            x, y0 = 8, y0 + line_h + 26
            line_h = 0
        draw_checker(cv, x, y0, w, h)
        blit_sprite(cv, img, BANKS[bank], x, y0, S6)
        draw_text(cv, x, y0 + h + 4, n, PREVIEW_LBL, 2)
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
    cv = make_canvas(W, 3 * blk + 20)
    draw_text(cv, 8, 4, "art d scenes  4x", PREVIEW_LBL, 2)
    for i, (label, c) in enumerate(scenes):
        k, base = i % 3, 20 + (i // 3) * blk
        ox = 8 + k * (BG_W * SS + 8)
        for yy in range(BG_H * SS):
            for xx in range(BG_W * SS):
                if ox + xx < W:
                    cv[base + yy][ox + xx] = c[yy // SS][xx // SS]
        draw_text(cv, ox, base + BG_H * SS + 6, label, PREVIEW_LBL, 3)
    out += cv
    # the same scenes at true device size (2x)
    cv = make_canvas(W, 20 + 2 * (BG_H * 2 + 24))
    draw_text(cv, 8, 4, "art d scenes  device size 2x", PREVIEW_LBL, 2)
    for i, (label, c) in enumerate(scenes):
        k, base = i % 5, 20 + (i // 5) * (BG_H * 2 + 24)
        ox = 8 + k * (BG_W * 2 + 36)
        for yy in range(BG_H * 2):
            for xx in range(BG_W * 2):
                cv[base + yy][ox + xx] = c[yy // 2][xx // 2]
        draw_text(cv, ox, base + BG_H * 2 + 4, label.split()[0], PREVIEW_LBL, 2)
    out += cv
    return out
