"""Palette banks (UI, environment, creature, night env, and day nook themes)."""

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
