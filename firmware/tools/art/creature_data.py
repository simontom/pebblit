"""Creature geometry, expression tables, and form configuration constants."""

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
    # Art C (chew): contented closed crescent eyes (no glint)
    "content": ([(-2, 1), (-1, 0), (0, 0), (1, 0), (2, 1)], None),
    "content_tall": ([(-2, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (2, 1)], None),
    "content_long": ([(-3, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (3, 1)], None),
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
    # Art C (chew): small wavy closed mouth
    "chew": [(-2, 1, 15), (-1, 0, 15), (0, 1, 15), (1, 0, 15), (2, 1, 15)],
}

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
    # Teen (Shingle): wider, bright crescent bridging child and adult
    "teen": ([(-3, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (3, 1)], (-1, -2)),
    "teen_happy": ([(-3, 1), (-3, 0), (-2, -1), (-1, -1), (0, -1), (1, -1), (2, -1), (3, 0), (3, 1)], (-1, -2)),
    # Glint (curious): a crescent peaked towards its right end, the glint tucked up and to the side
    # under it, so both eyes glance up and over (wondering what that was)
    "glint": ([(-2, 1), (-1, 0), (0, -1), (1, -1), (2, -1), (3, 0)], (1, 0)),
    "glint_happy": ([(-2, 1), (-2, 0), (-1, -1), (0, -2), (1, -2), (2, -1), (3, 0), (3, 1)], (1, -1)),
    # Puddingstone (foodie, contented): a soft smiling crescent with a small glint resting under it
    "pud": ([(-2, 1), (-1, 0), (0, 0), (1, 0), (2, 1)], (0, 1)),
    "pud_happy": ([(-3, 1), (-2, 0), (-1, -1), (0, -1), (1, -1), (2, 0), (3, 1)], None),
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
    # Teen (Shingle): confident, slightly lopsided teenage smile
    "teen_smile": [(-3, 0, 15), (-2, 1, 15), (-1, 1, 15), (0, 1, 15), (1, 1, 15), (2, 0, 15)],
    # Glint: a small round "oh?" with a coral inside (alert, curious)
    "glint_o": [(0, 0, 15), (-1, 1, 15), (0, 1, 12), (1, 1, 15), (0, 2, 15)],
    # Puddingstone: a full, contented closed smile, round at the bottom
    "pud_smile": [(-3, 0, 15), (-2, 1, 15), (-1, 2, 15), (0, 2, 15), (1, 2, 15), (2, 1, 15), (3, 0, 15)],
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
    # Teen / Shingle (M8b): sleeker bridge between Child and Adult, subtle lean and emerging seam twig.
    "teen": dict(rx=18.2, ry=10.9, p=2.45, f9=0.026, f17=0.010, f5=0.0, lump=0.0, lean=0.05,
                 eyes="teen", mouth="teen_smile", gap=7, sheen=1.18, speckle=False, veins=False, teen=True),
    # Glint (adult, attentive + curious): medium-flat, boxy stone that rises towards its right end
    # (alert, head up), with a flush clear-quartz window on the left flank.
    "glint": dict(rx=17.0, ry=10.6, p=2.8, f9=0.016, f17=0.008, f5=0.0, lump=0.0, lean=-0.24, ph=2.0,
                  eyes="glint", mouth="glint_o", gap=7, fdx=1, sheen=1.3, speckle=False, veins=False, glint=True),
    # Puddingstone (adult, attentive + foodie): a big round pudding dome, broad at the waterline and
    # narrowing to a full rounded crown (taper > 0), soft fuzz, warm pebble "raisins" set in the surface.
    "puddingstone": dict(rx=18.8, ry=11.4, p=2.9, f9=0.022, f17=0.012, f5=0.0, lump=0.0, lean=0.0,
                         taper=0.45, ph=3.2, eyes="pud", mouth="pud_smile", gap=7, sheen=1.0, speckle=False,
                         veins=False, pudding=True),
}

# Glint's window: a flush clear-quartz inset low on the LEFT flank (flat, inside the outline, never a
# raised point). Rows of (dx, colour) from the anchor (u, v) on the body: pale-blue glass with a wet-white
# streak, one white sparkle and a mint facet; shadow rim top-left, light rim bottom-right (set in, polished).
GLINT_WINDOW_AT = (-0.74, 0.22)
GLINT_WINDOW = [
    [(1, 3), (2, 3), (3, 3), (4, 3)],
    [(0, 3), (1, 11), (2, 9), (3, 11), (4, 11), (5, 7)],
    [(0, 3), (1, 11), (2, 8), (3, 11), (4, 14), (5, 8)],
    [(0, 3), (1, 11), (2, 11), (3, 8), (4, 11), (5, 8)],
    [(1, 7), (2, 8), (3, 8), (4, 8)],
]

# Puddingstone's raisins: tiny warm pebbles set flat into the surface, (u, v, colour): coral 12 and warm
# cream 6 (cream only on the shaded lower half, where it shows), some 2 px wide. Off the face, flat.
PUDDING_RAISINS = [(-0.60, -0.34, 12, 2), (-0.22, -0.64, 12, 1), (0.26, -0.62, 12, 1), (0.52, -0.28, 12, 2),
                   (-0.78, 0.30, 6, 1), (-0.46, 0.56, 6, 2), (0.08, 0.66, 12, 1), (0.40, 0.52, 6, 2),
                   (0.74, 0.30, 6, 1), (-0.20, 0.44, 12, 1)]

# Elder lichen: tiny mint dots low on the LEFT flank only (never on top of the head), (u, v) on the body
ELDER_LICHEN = [(-0.80, 0.28), (-0.70, 0.46), (-0.86, 0.50), (-0.60, 0.60)]

COBBLE_SPECKLES = [(-0.55, -0.15), (-0.28, -0.60), (0.12, -0.70), (0.45, -0.42), (-0.72, 0.30),
                   (0.62, 0.32), (-0.40, 0.55), (0.30, 0.62), (0.05, 0.48), (-0.15, -0.36),
                   (0.78, -0.05), (-0.85, -0.02)]

# Brightstone's fan, relative to the top of the seam: three thin 1 px veins spreading up and back
# across its back (right half of the body only), crystal-accent tips.
BRIGHT_VEINS = [
    [(0, -1), (-1, -2), (-1, -3)],                                                   # up
    [(-2, -1), (-3, -2), (-4, -2), (-5, -3), (-6, -4), (-7, -4)],                     # up and back
    [(-1, 1), (-2, 1), (-3, 1), (-4, 1), (-5, 1), (-6, 0), (-7, 0), (-8, 0), (-9, -1), (-10, -1),
     (-11, -2)],                                                                      # along the back
]

FRAME_SUFFIXES = ["rest", "puff", "rest_blink", "puff_blink", "eat0", "eat1", "happy0", "happy1",
                  "sad", "tired", "sleep", "refuse"]

CHEW_EYES = {"pebbling": "content", "child": "content_tall", "brightstone": "content_long",
             "cobble": "lidded_happy", "elder": "elder_happy", "skimmer": "skim_happy", "driftle": "zen_happy",
             "teen": "content_long", "glint": "content_tall", "puddingstone": "pud_happy"}

GROWN_FORMS = ["child", "brightstone", "cobble"]
FORM_PREFIXES = ["pebbling"] + GROWN_FORMS   # Art A-C forms (evolve_flash union, chew row)
KFORMS = FORM_PREFIXES + ["elder", "skimmer", "driftle", "teen", "glint", "puddingstone"]  # kForms index order
