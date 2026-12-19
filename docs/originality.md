# Originality rules and log

Pebblit is an original creature in the virtual-pet genre. Only genre mechanics carry over;
no existing character, art, name, melody or interface is recreated. Full rules: PLAN.md 1.6.

## Never use
- An egg start or egg-shaped frame; the classic fixed 8-icon pictogram row.
- Fork-and-knife, light-bulb, syringe, duck or scale pictograms; heart meters; droppings.
- "Left or right guess" luck games.
- Head stalks, sprouts, buds or floating head ornaments as a mood cue.
- Round dot-eyed blob babies with blush cheeks.
- Existing character names, sprites or melodies, including approximations; any trademark on screen or in a repo name.

## Terminology
- Say **unanswered call**, never "care miss" / "mistake".
- Rest is "**tuck into the moss bed**", never "lights out".
- Bond uses a **warmth** glyph, never a heart.

## Use instead
Dewstone start, burrs-in-the-fluff hygiene, carousel menu with thought bubbles; original icons
(pantry jar, bristle leaf, kite, moss bed, stitched leaf, open book with a pebble, pebble cog);
5-pip meters with cracker, spark, droplet and moon glyphs.

## Named comparison list (written result per name at each silhouette check)
Bandai's virtual-pet baby/toddler roster; Sega's Chao; Pikmin; Geodude, Roggenrola, Nosepass;
Sumikko Gurashi; Pet Rock; generic kawaii mascots.

## Provenance
All art is drawn from scratch for this project (by Claude, at the user's request); one line per
sheet in `firmware/art/PROVENANCE.txt`. There is no sound (the speaker was removed). No downloaded
sprite packs.

## Silhouette check 1 - Pebbling frozen (M0, 2026-12-12)
Reference: `firmware/art/m0_preview.png` (scene, 4 frames, black silhouette).
Silhouette: a flat, wide pebble (about 1.6 : 1), scalloped fuzzy top edge, smooth flat underside,
sitting half in water. Nothing on the head, no limbs, no ears, no tail.

| Name | Comparison (Claude, written) |
|---|---|
| Bandai virtual-pet baby/toddler roster | Those babies are small round or bean-shaped blobs with dot eyes, often with ears or a tuft, standing upright. Pebbling is a wide, flat horizontal stone with crack/crescent eyes and no head features. No close match seen. |
| Sega's Chao | Chao: upright toddler body, big head, floating ball above the head, limbs and wings. Pebbling has none of these. No match. |
| Pikmin | Upright stick body with a leaf or bud on top. Pebbling is horizontal with nothing on top. No match. |
| Geodude / Roggenrola / Nosepass | Geodude: round rock with arms; Roggenrola: hexagonal body with an orange crystal ear-shape; Nosepass: tall with a large red nose. Pebbling: no arms, no nose, flat. Its amber seam is a thin diagonal line on the flank, not a crystal shape; keep it thin so it never reads as Roggenrola's. Watch item. |
| Sumikko Gurashi | Soft pastel corner creatures with dot eyes and blush; some are blob-shaped. Pebbling shares the pastel softness but has crescent crack-eyes, no blush, and a wide stone shape. Closest in mood, not in shape. Watch item for future forms. |
| Pet Rock | A plain rock in a box, no face. Pebbling is an animated character with a face; the "stone pet" idea is generic. No sprite to match. |
| Generic kawaii mascots | The happy closed crescent eyes plus a tiny "v" mouth are a very common kawaii face. This is a generic convention, not a specific character. Acceptable; the stone body, seam and waterline carry the identity. |

Still to do (user): (2) one friend who has not seen the design looks at the black silhouette and
says what it reminds them of; (3) Google Lens and TinEye on the silhouette and the coloured sprite.
Pass rule: nobody names a specific character, no close match on the first 2 result pages.

## Log
| Date | Check | Result |
|---|---|---|
| 2026-12-11 | Design revision 2 | Head sprout and dot-eyes removed after a critic flagged Chao/Pikmin likeness; replaced by crack-eyes and a glow-seam |
| 2026-12-12 | Art B forms (written part) | Pebblit child, Brightstone, Cobble: one pebble species, no head features, no dot eyes. Watch: Brightstone's vein fan must stay 1 px surface lines (Roggenrola); happy faces are the generic kawaii crescent-and-smile. Friend test and reverse-image search pending, with the silhouette row in `firmware/art/preview.png` |
| 2026-12-12 | Silhouette check 1 (written part) | No specific match; watch items: keep the seam thin (Roggenrola), keep the shape stone-like (Sumikko Gurashi). Friend test and reverse-image search pending |
| 2026-12-19 | Not yet checked | Skimmer and Driftle (M8b "third silhouette check"), the riverbank visitors (little sheep, small round river dino), the 10 souvenir pictures and the beds have no written comparison yet. To do: written part by Claude, then friend test + reverse image search (user) |

## Elder form (2026-12-12)
Smaller, rounder, polished stone; faded seam, half-lidded eyes, lichen dots low on one flank; no head ornaments, beard or brows. Same stone-specific signature traits as the other forms. Still to do (user): friend silhouette test + reverse image search including the Elder.

## Teen / Shingle form (2026-12-17)
Slightly wider, sleeker horizontal river stone bridging Pebblit (child) and the adult forms, with a gentle forward lean, calmer scalloped fuzz, bright crescent crack-eyes, and a slightly lopsided closed smile. Adds a single 3 px 1 px-wide surface vein twig off the top of the right-flank glow-seam (strictly flat surface line, no raised crystal, nothing on top of the head, no limbs or ears). Same stone-specific signature traits as the other forms; watch item: keep the emerging twig 1 px thin (Roggenrola). Still to do (user): friend silhouette test + reverse image search including Shingle from `firmware/art/preview.png`.
