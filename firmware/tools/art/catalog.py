"""Sprite catalog assembly in deterministic output order."""

from .creature_data import FORM_PREFIXES, FRAME_SUFFIXES, GROWN_FORMS, KFORMS
from .creatures import chew_frame, evolve_flash, form_frames, pebbling_frames
from .draw import K_CR, K_UI, from_strings
from .icons import (
    ICON_BRUSH,
    ICON_PANTRY,
    ICON_PLAY,
    ICON_READ,
    ICON_SHOP,
    ICON_STATUS,
    icon,
    icon_bed,
    icon_mend,
    icon_settings,
)
from .overlays import art_d_overlays
from .props import (
    BOOK0,
    BOOK1,
    BURR,
    CRACKER,
    CRUMB,
    DROPLET,
    GLYPH_CRACKER,
    GLYPH_DROPLET,
    GLYPH_MOON,
    GLYPH_SPARK,
    GLYPH_WARMTH,
    RAINDROP,
    RIVER_BERRY,
    SPARKLE0,
    SPARKLE1,
    ZZ,
    art_c_props,
)
from .souvenirs import souvenir_sprites
from .visitors import visitor_sprites
from .scene import dewstone, driftwood_bed, fern_bed, wool_bed, leaf_blanket, moss_bed, riverbank, waterline


def build():
    creature = pebbling_frames()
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
    # the flash covers every form, later ones included (2026-12-19: Skimmer, Glint and Puddingstone poked out)
    rest = [by["%s_rest" % f] if "%s_rest" % f in by else form_frames(f)["rest"] for f in KFORMS]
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
    # M8b: Teen (Shingle), 13 frames, appended last
    frames = form_frames("teen")
    frames["chew"] = chew_frame("teen")
    sprites += [("teen_%s" % sfx, frames[sfx], 2) for sfx in FRAME_SUFFIXES + ["chew"]]
    # Unlockable beds (Shop & Riverbank Depth), appended last
    sprites.append(("driftwood_bed", driftwood_bed(), 0))
    sprites.append(("fern_bed", fern_bed(), 1))
    # Souvenir shelf: 10 keepsakes sv_* (12x12), in pet::souvenirName() order, appended last
    sprites += souvenir_sprites()
    # Wool bed (from the visiting sheep), 46x10 bank 0, same anchor as moss_bed, appended last
    sprites.append(("wool_bed", wool_bed(), 0))
    # Riverbank visitors (sheep on the right bank, river dino on the left), 2 frames each, appended last
    sprites += visitor_sprites()
    # Glint & Puddingstone (curious / foodie adults), 13 frames each, appended last (kForms[8], [9])
    for form in ("glint", "puddingstone"):
        frames = form_frames(form)
        frames["chew"] = chew_frame(form)
        sprites += [("%s_%s" % (form, sfx), frames[sfx], 2) for sfx in FRAME_SUFFIXES + ["chew"]]
    return sprites
