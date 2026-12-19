"""Procedural creature sprite generators (Pebbling, grown forms, chew frames, evolve flash)."""
import math

from .creature_data import (
    BRIGHT_VEINS,
    CHEW_EYES,
    COBBLE_SPECKLES,
    ELDER_LICHEN,
    EYES,
    EYES_B,
    FORM_CFG,
    GLINT_WINDOW,
    GLINT_WINDOW_AT,
    MOUTHS,
    MOUTHS_B,
    PUDDING_RAISINS,
    SPR_H,
    SPR_W,
)
from .draw import bayer, blank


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


def pebbling_frames():
    """The 12 base frames of Pebbling (baby stage)."""
    return {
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
            u /= 1.0 + cfg.get("taper", 0.0) * v  # taper > 0: narrows towards the crown (pudding dome)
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
    fx = int(cx) + face_dx + cfg.get("fdx", 0)  # fdx: a form's face sits a touch off-centre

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
    if cfg.get("teen"):
        # Teen (Shingle): a subtle 3px 1px-wide secondary vein twig off the top of the glow-seam
        # (strictly a 1px surface line on the right flank, never a raised crystal or head feature).
        rx0, ry0 = seam[0]
        for j, (dx, dy) in enumerate([(-1, -1), (-2, -1), (-3, -2)]):
            if interior(rx0 + dx, ry0 + dy):
                img[ry0 + dy][rx0 + dx] = 14 if j == 2 else 10

    if cfg.get("glint"):
        # Glint: a flush clear-quartz window on the left flank (flat inset, rimmed, never raised)
        wx, wy = int(cx + GLINT_WINDOW_AT[0] * rx), int(cy + GLINT_WINDOW_AT[1] * ry)
        for dy, row in enumerate(GLINT_WINDOW):
            for dx, c in row:
                if interior(wx + dx, wy + dy):
                    img[wy + dy][wx + dx] = c
    if cfg.get("pudding"):
        # Puddingstone: tiny warm pebble "raisins" set flat into the surface (conglomerate stone)
        for (gx, gy, c, n) in PUDDING_RAISINS:
            x, y = int(cx + gx * rx), int(cy + gy * ry)
            for k in range(n):
                if interior(x + k, y):
                    img[y][x + k] = c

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


def form_frames(form):
    """The 12 frames of a grown form, same meanings (and similar squash/stretch) as pebbling_*."""
    g = lambda **k: grown(form, **k)  # noqa: E731
    happy_eyes = {"child": "kid_big", "brightstone": "big", "cobble": "lidded_happy",
                  "elder": "elder_happy", "skimmer": "skim_happy", "driftle": "zen_happy",
                  "teen": "teen_happy", "glint": "glint_happy", "puddingstone": "pud_happy"}[form]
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
