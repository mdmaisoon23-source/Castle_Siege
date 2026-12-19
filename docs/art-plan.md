# Art plan: what is left and how it gets done

State as of Dec 15.

## Already sprite-based
- The Home castle draws from `assets/home/atlas_packed.png` (one 160px cell per building).
- The **battle scene already uses the same art**: `TrySprite` in `VillageScene.cpp` maps a battle
  glyph to `assets/buildings/<name>.png` (keep, cathedral, barracks, stables, mill, farm, lumber,
  quarry, market, smithy, vault, ballista, cannon, watchtower, four house variants). Only walls,
  gates, round towers, the special defence towers and the siege engines are still procedural, and
  those read fine because they are simple stone shapes.
- Procedural animation that is already in: windmill sails turning, smithy forge flicker and sparks,
  chimney smoke, cloud shadows, birds, villagers, sheep, and the flame/fire overlays on damaged
  buildings.

## The real gap: troops
Battle units are drawn procedurally (`DrawUnitSprite`) as shaded figures about 20px tall. They read
at the current zoom, but they are the one place the art is not consistent with the buildings.

Plan:
1. A troop sheet `assets/ui/troops_battle.png`, 7 types x 8 frames, 64px cells, one row per frame of
   a walk cycle plus attack frames (7 x 8 cells = 448 x 512).
2. Draw it the way the buildings are drawn: `DrawUnitSprite` asks `assets->TextureSize` for the sheet
   and falls back to the procedural figure when it is missing, so the game never depends on the file.
3. Frames advance from the unit's existing `phase` value (already driven by movement) and switch to
   the attack frames while `atk > 0`, which the battle already tracks.
4. Tint by team (blue for the player's troops, red for the raiders in the defence replay) with the
   sprite tint argument, so one sheet serves both sides.

First attempt, Dec 15: `scripts/gen_troop_sprites.py` generates a 7 x 6 sheet from primitives.
Judged **not good enough to ship** - flat shapes, no shading, worse than the procedural figures at
the game's zoom - so it is not wired in and the PNG is not in the tree. The script is kept as the
starting point for a proper pass (hand-drawn cells, or a much more careful generator with shading,
outline and 3-tone palettes).

## Animation frames for buildings
A sprite cannot be animated by overlaying the procedural version of the same building - the windmill
sprite already has static sails, so adding rotating ones doubles them. Real building animation needs
frame sets (mill with sails at 8 angles, forge with 4 spark frames). Until those exist, the cheap
wins are overlays that sit *in front of* the sprite: chimney smoke, dust, flags and fire, which the
game already does.

## Attempt: overpainting the two new units (Dec 19, rejected)

The Crossbowman and Battering Ram cells started as the painted Archer and Catapult cells re-tinted
(`scripts/gen_unit_icons.py`), which is what ships: same style, distinct colour, honest placeholder.
A second attempt drew a crossbow over the archer and a canopied ram over the catapult with PIL
primitives. It reads as two pictures stacked - the bow and the crewman stay visible behind the new
shape - and looks worse than the tint, so it was reverted. What would actually work: a painted pass
by hand, or a generator that draws the whole figure from scratch in the sheet's style (three-tone
shading, painted rim light, a real silhouette), not an overlay on top of someone else's art.

Second attempt (Dec 19): a generator that draws both cells from scratch with lit polygons, outlines
and rim light. At 128px it reads as flat vector shapes - no painted texture, blank faces - and at the
74px the battle bar uses it is a cartoon beside painted icons, so it was reverted too. What this says:
primitive compositing in PIL is not going to reach the sheet's painted quality. The honest options are
a painted pass by hand, a much richer generator (texture brushes, hand-drawn face), or licensed art.
Until then the re-tinted Archer and Catapult cells ship.

Third attempt (Dec 19, **accepted**): stop drawing, recolour. `remap_hue()` in
`scripts/gen_unit_icons.py` shifts one hue band and leaves the rest of the painted cell alone, so the
Crossbowman is the Archer cell with its greens moved to steel blue (60-175 degrees -> 200-232), and the
Battering Ram is the Catapult cell with its low-saturation grey stone moved to timber (a HSV stone-to-
wood pass that skips the white smoke and the coloured iron straps, so every painted highlight and
shadow survives). Both keep the sheet's painted texture, shading and rim light because they *are* that
art, and both now read as a different unit at the 74px the battle bar uses and the 44px the Army Camp
list uses - checked on screen in `bar_new.png` and `icons_army_zoom.png`. This is the placeholder that
ships until a hand-painted pass or licensed art arrives; it is honest rather than beautiful.

## Attempt: windmill sail shadow (Dec 19, rejected)

Rather than draw rotating sails over the painted static ones (which doubles them), the mill cast a
four-blade shadow that swept the ground. It is invisible in practice: the two mills sit in the middle
rows of the castle, so the shadow falls under the roofs of the buildings drawn after it. Measured
with a debug colour and a fixed angle - nothing on screen. Rule that came out of it: on this layout
animation has to be above the roofline (smoke, dust, birds) or drawn on top of the buildings (gate
torches), never on the ground between them.

## Attempt: troop sheet judged at the size units are actually seen (Dec 19, rejected)

The two earlier attempts were judged at the size the *icons* are shown (44-74px), where flat shapes
read as cartoon next to painted art. That was the wrong test for battlefield units, so this pass
targeted the real one: a soldier is about 18-22px tall in battle. `scripts/gen_troop_sprites.py` was
rewritten to draw at 4x supersample and downsample twice (so the display sees anti-aliased shading
rather than polygon edges), with a dark keyline, three tones per surface and a rim light - nine types
x six frames.

To judge it, the current game was screenshotted mid-battle with archers deployed (`battle_crop.png`)
and put beside the generated cells at the same scale. The generated figures do not win: at 20px the
procedural figures already read better, because their silhouettes are more distinct (the archer's
hood, the knight's horse, the king's crown are all legible) while the generated bodies compress into
coloured blobs with a heavy outline.

Conclusion: **the procedural battle units are not a defect at the size they are drawn.** The troop
sprite sheet only becomes worth doing with hand-painted art, and it is dropped from the list until
that exists. The generator is kept for that day; the PNG is not in the tree.
