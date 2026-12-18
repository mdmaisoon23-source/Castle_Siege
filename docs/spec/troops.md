# Troop stats (real, from the Castle Siege wiki)

Source: age-of-empires-castle-siege.fandom.com unit pages, fetched 2026-12-09 via the wiki API (Infantry, Archer, Cavalry, Knight Templar, Onager).

Clone troop -> real unit mapping:
- Infantry -> Infantry (Barracks)
- Archer -> Archer (Archery Range)
- Cavalry -> Cavalry (Stable)
- Templar -> Knight Templar (Cultural Barracks, Franks civilization unit)
- Catapult -> Onager (Siege Workshop; named Catapult at levels 4-5, Mangonel at 6-8)
- King, Sultan -> NO real counterpart. The real game's heroes (Richard the Lionheart, etc.) are unlocked with pennants, never trained for food. Keep these two marked ESTIMATE until the design decides what they are.

Notes:
- "Training Cost" is per unit; all common units cost Food only at train time. Upgrade Cost is what the building pays to unlock the next unit level (not used by the clone's simple training model).
- Army camp space (housing) and training time below are the level 1 values the clone should use.
- A few level rows had malformed cells in the wikitext (noted inline).

## Infantry (housing 1, melee, fast, reduced damage from towers)

| Level | Health | Attack | DPS | Training Cost | Training Time | Barracks Level |
|-------|--------|--------|-----|---------------|---------------|----------------|
| 1 | 380 | 10 | 10 | 10 Food | 30s | 1 |
| 2 | 494 | 12 | 12 | 20 Food | 40s | 2 |
| 3 | 642 | 15 | 15 | 30 Food | 60s | 4 |
| 4 | 835 | 18 | 18 | 40 Food | 65s | 5 |
| 5 | 1,086 | 22 | 22 | 50 Food | 70s | 6 |
| 6 | 1,303 | 26 | 26 | 60 Food | 75s | 7 |
| 7 | 1,565 | 30 | 30 | 70 Food | 80s | 8 |
| 8 | 1,875 | 35 | 35 | 80 Food | 85s | 9 |
| 9 | 2,156 | 39 | 39 | ~90 Food* | 90s | 10 |

*Level 9 cost cell was malformed in the wikitext; interpolated, marked approximate.

## Archer (housing 1, ranged, shoots over walls)

| Level | Health | Attack | DPS | Training Cost | Training Time | Archery Range Level |
|-------|--------|--------|-----|---------------|---------------|---------------------|
| 1 | 200 | 30 | 15 | 25 Food | 50s | 2 |
| 2 | 260 | 36 | 18 | 35 Food | 60s | 3 |
| 3 | 340 | 43 | 21 | 40 Food | 65s | 4 |
| 4 | 442 | 52 | 26 | 50 Food | 70s | 5 |
| 5 | 575 | 62 | 31 | 60 Food | 75s | 6 |
| 6 | 690 | 70 | 35 | 70 Food | 80s | 7 |
| 7 | 828 | 104 | 52 | 80 Food | 85s | 8 |
| 8 | 952 | 114 | 57 | ~90 Food* | 90s | 9 |

*Level 8 cost cell was malformed in the wikitext; interpolated, marked approximate. Real game has 8 levels.

## Cavalry (housing 2, melee, fast, bonus vs foot soldiers)

| Level | Health | Attack | DPS | Training Cost | Training Time | Stable Level |
|-------|--------|--------|-----|---------------|---------------|--------------|
| 1 | 1,200 | 150 | 150 | 60 Food | 130s | 1 |
| 2 | 1,440 | 172 | 172 | 80 Food | 130s | 1 |
| 3 | 1,728 | 198 | 198 | 100 Food | 140s | 2 |
| 4 | 1,987 | 228 | 228 | 110 Food | 150s | 3 |
| 5 | 2,235 | 256 | 256 | 120 Food | 150s | 3 |
| 6 | 2,514 | 288 | 288 | 140 Food | 160s | 4 |
| 7 | 2,828 | 324 | 324 | 160 Food | 170s | 5 |
| 8 | 3,111 | 356 | 356 | 180 Food | 180s | 6 |

## Knight Templar (clone: Templar; housing 2, Franks cultural unit)

| Level | Health | Attack | DPS | Training Cost | Training Time |
|-------|--------|--------|-----|---------------|---------------|
| 1 | 1,750 | 83 | 83 | 80 Food | 130s |
| 2 | 2,100 | 100 | 100 | 100 Food | 140s |
| 3 | 2,520 | 120 | 120 | 120 Food | 150s |
| 4 | 2,898 | 138 | 138 | 140 Food | 160s |
| 5 | 3,333 | 159 | 159 | 160 Food | 170s |

(Real upgrades also cost Franks Pennants, which the clone does not model.)

## Onager (clone: Catapult; housing 3, siege, area damage, bonus vs towers)

| Level | Health | Attack | DPS | Training Cost | Training Time | Siege Workshop Level |
|-------|--------|--------|-----|---------------|---------------|----------------------|
| 1 | 2,400 | 280 | 92 | 70 Food | 180s | 2 |
| 2 | 3,120 | 364 | 119 | 80 Food | 180s | 2 |
| 3 | 4,056 | 473 | 155 | 120 Food | 195s | 3 |
| 4 | 4,865 | 568 | 186 | 150 Food | 210s | 4 |
| 5 | 5,838 | 681 | 224 | 200 Food | 225s | 5 |
| 6 | 6,715 | 784 | 258 | 240 Food | 240s | 6 |
| 7 | 7,722 | 899 | 296 | 270 Food | 255s | 7 |
| 8 | 8,494 | 990 | 326 | ~300 Food* | 270s | 8 |

*Level 8 cost cell was malformed in the wikitext; interpolated, marked approximate.

## King and Sultan (clone-only, ESTIMATE)

No counterpart in the real game. Current clone values remain ESTIMATE:
- King: 150 Food / 100 Wood / 80 Stone, 60s train, housing 8 (ESTIMATE)
- Sultan: 200 Food / 120 Wood / 100 Stone, 90s train, housing 10 (ESTIMATE)

Design note: in the real game, hero units come from the Hall of Heroes and are leveled with pennants. If the clone keeps King/Sultan as trainable super-troops, these numbers stay a design choice, not wiki data.

## Crossbowman (real game, not yet in the clone)

Source: age-of-empires-castle-siege.fandom.com/wiki/Crossbowman, read Dec 19 through the cloud
browser (plain fetches get HTTP 403). Infobox: Army Camp Space 1, **Units per Squad 8**, Preferred
Target **Towers**, Range 2.5, movement speed not stated.

| Level | Health | Attack | DPS | Training Cost | Training Time | Archery Range Level |
|---|---|---|---|---|---|---|
| 1 | 140 | 7 | 7 | 20 Food | 40s | 1 |
| 2 | 150 | 9 | 9 | 30 Food | 50s | 2 |
| 3 | 195 | 12 | 12 | 40 Food | 60s | 4 |
| 4 | 255 | 15 | 15 | 50 Food | 65s | 5 |
| 5 | 333 | 19 | 19 | 60 Food | 70s | 6 |
| 6 | 400 | 22 | 22 | 70 Food | 75s | 7 |
| 7 | 480 | 26 | 26 | 80 Food | 80s | 8 |
| 8 | 552 | 30 | 30 | ~90 Food* | ~85s* | 9 |

*Cost and time for levels 7-8 were not read cell by cell; health and attack are the wiki's.

## Battering Ram (real game, not yet in the clone)

Source: age-of-empires-castle-siege.fandom.com/wiki/Battering_Ram, same date and method. Infobox:
Army Camp Space 2, **Units per Squad 1**, Preferred Target **Gates**, Range none, movement **Slow**.

| Level | Health | Attack | DPS | Training Cost | Training Time |
|---|---|---|---|---|---|
| 1 | 7,440 | 225 | 225 | 50 Food | 100s |
| 2 | 9,600 | 295 | 295 | 60 Food | - |
| 3 | 12,600 | 355 | 355 | 80 Food | - |
| 4 | (no cell) | 425 | 425 | 100 Food | - |
| 5 | 19,500 | 510 | 510 | 120 Food | - |
| 6 | 23,400 | 612 | 612 | 120 Food | - |
| 7 | (no cell) | 735 | 735 | 140 Food | - |
| 8 | - | 809 | 809 | - | - |

The wiki table has no health cell for levels 4 and 7; the game takes the level below for those. The clone has no Siege Workshop either - the Barracks stands in for the
Catapult today, so a ram would need its own training building or the same stand-in.
