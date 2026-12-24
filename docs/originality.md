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

## Friend visits (written part, 2026-12-24)
Virtual pets have met other pets for decades, so the idea of a meeting belongs to the genre. The comparison below is
from general knowledge of the genre, not from a search.

| What others do | What the leaf supper does |
|---|---|
| A pet travels to the other device and is seen there as a guest | Nobody leaves home; every board shows the same leaf from its own bank |
| Two devices are held or plugged together, and a picture shows the connector | No connector or antenna picture: a friend is near or `in the mist` |
| Gifts and items change hands | Nothing changes hands. A dish is a picture on a friend's plate, and no pantry gets fuller or emptier. The small reward of the day (Joy, Bond, 3 Dew) comes from the own board, not from a friend. The one thing that helps is the tea that a sick pet is served |
| Linked battles and races with a winner | One shared goal, players in table order, no text for a loser |
| Marriage, breeding, matchmaking | None |
| A friend list that fills with each meeting, or rewards for each new contact | No list and no history: at most one small reward a day, the same for one friend or three |
| Two pets at a time | Two to four at one table that goes on when the one who set it goes home |

The course where nobody can fill its own plate is the part that is Pebblit's own; the story of sharing a meal by
feeding each other is an old folk motif that belongs to nobody. No name, picture or wording of another product is used.
Words to avoid: connect, link, battle, marry, visit you, sent a gift.

## Log
| Date | Check | Result |
|---|---|---|
| 2026-12-11 | Design revision 2 | Head sprout and dot-eyes removed after a critic flagged Chao/Pikmin likeness; replaced by crack-eyes and a glow-seam |
| 2026-12-12 | Art B forms (written part) | Pebblit child, Brightstone, Cobble: one pebble species, no head features, no dot eyes. Watch: Brightstone's vein fan must stay 1 px surface lines (Roggenrola); happy faces are the generic kawaii crescent-and-smile. Friend test and reverse-image search pending, with the silhouette row in `firmware/art/preview.png` |
| 2026-12-12 | Silhouette check 1 (written part) | No specific match; watch items: keep the seam thin (Roggenrola), keep the shape stone-like (Sumikko Gurashi). Friend test and reverse-image search pending |
| 2026-12-19 | Silhouette check 2 (written part): Skimmer, Driftle, Glint, Puddingstone, visitors, souvenirs | See the section below. No specific match; watch items: Glint's window (Roggenrola), the river dino (Nessie mascots). Friend test and reverse-image search pending |
| 2026-12-24 | Friend visits and games together (written part) | See "Friend visits" above. No new art: the leaf is drawn, the menu entry uses the existing leaf note, and friends are the existing forms. The colours of their glow pattern show only when they glow and in the lights at the end of the supper; a thin line in the colour of the seat is under each name. Compared again with what was built, same day: the words to avoid above are not used on any screen. No web search was made |

## Elder form (2026-12-12)
Smaller, rounder, polished stone; faded seam, half-lidded eyes, lichen dots low on one flank; no head ornaments, beard or brows. Same stone-specific signature traits as the other forms. Still to do (user): friend silhouette test + reverse image search including the Elder.

## Teen / Shingle form (2026-12-17)
Slightly wider, sleeker horizontal river stone bridging Pebblit (child) and the adult forms, with a gentle forward lean, calmer scalloped fuzz, bright crescent crack-eyes, and a slightly lopsided closed smile. Adds a single 3 px 1 px-wide surface vein twig off the top of the right-flank glow-seam (strictly flat surface line, no raised crystal, nothing on top of the head, no limbs or ears). Same stone-specific signature traits as the other forms; watch item: keep the emerging twig 1 px thin (Roggenrola). Still to do (user): friend silhouette test + reverse image search including Shingle from `firmware/art/preview.png`.

## Silhouette check 2 - the later adults, visitors and souvenirs (written part, 2026-12-19)
Reference: the "Life line and silhouette check" row and the day scenes in `firmware/art/preview.png`.
All six adults share the stone-specific signature (wide flat river stone at the waterline, crescent
crack-eyes, thin glow-seam on the right flank, scalloped fuzz top, nothing on the head, no limbs) and
differ by outline:

| Form / art | Silhouette and comparison (Claude, written) |
|---|---|
| **Skimmer** (adult, play-heavy) | The thinnest, widest outline: a flat skipping stone with a low profile and a horizontal gleam. Pet Rock and generic pebble icons are the only things it resembles; no character match. |
| **Driftle** (adult, calm) | A plump, smooth oval loaf with two moss flecks low on one flank. Closest in mood to Sumikko Gurashi's soft blobs, but it has crack-eyes, no blush and a stone outline. Watch item shared with the Pebbling. |
| **Glint** (adult, curious) | A boxy stone whose right end rises like a lifted head, with a small polished quartz window on the left flank. **Watch item (Roggenrola):** the window must stay a flush inset inside the outline (no point, no raised crystal, nothing that reads as an ear or a gem on the head). As drawn it is a 6x5 px inset with a single sparkle pixel. No character match. |
| **Puddingstone** (adult, foodie) | A wide bell/dome, broad at the waterline, speckled with tiny flat pebble "raisins" (named after the real conglomerate rock). The raisins are small and scattered on the body, never paired under the eyes, so they do not read as blush; they are warm colours, not mud. No character match. |
| **Little sheep** (visitor) | A generic side-view white fluffy sheep with a dark face and legs. Shaun the Sheep is the famous sheep character; he is a clay, upright, big-eyed character, while ours is a 2-3 colour grazing sheep with no face detail. Generic farm animal; no match. |
| **River dino** (visitor) | A small, round green long-necked swimmer, nodding in the water. **Watch item (Nessie):** the long neck plus humped back in water is the generic "lake monster" image used by many Loch Ness mascots; keep it round, small and friendly-dinosaur-like (stubby head, no fins or humps in a row) and never call it Nessie. |
| **Souvenirs** (10) | Everyday objects drawn as small icons: river glass, snail shell, heron feather, acorn cap, twig, pebble, seed pod, dragonfly wing, fossil track, wool tuft. Generic items; nothing to match. |
| **Beds** (Moss, Driftwood, Flat Fern, Wool) | Flat cushions and a log; generic. |

Still to do (user): show a friend who has not seen the design the black silhouettes of Skimmer, Driftle,
Glint and Puddingstone and the two visitors; Google Lens and TinEye on the same sprites. Same pass rule
as check 1.
