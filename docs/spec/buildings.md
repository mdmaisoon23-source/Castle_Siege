# Building stats (real, from the Castle Siege wiki)

Source: age-of-empires-castle-siege.fandom.com building pages, fetched 2026-12-09 via the wiki API (Keep, Barracks, Archery Range, Stable, Cathedral, Mill, Farm, Lumberyard, Quarry, Storehouse, Archer Tower).

Clone building -> real building mapping:
- Barracks -> Barracks
- Archery Range -> Archery Range
- Stable -> Stable
- Church -> Cathedral
- Mill -> Mill
- Farm -> Farm
- Lumber Camp -> Lumberyard
- Quarry -> Quarry
- Storehouse -> Storehouse
- Watch Tower -> Archer Tower

Notes:
- "Upgrade Cost" on level N is the cost to REACH that level (level 1 cost = build cost).
- The real game has food/wood/stone/gold; our clone uses food/wood/stone. Wiki "3.600" style numbers are thousands separators (3,600).
- Real max levels vary by building (9-11). The clone caps at 10; use the first 10 rows.

## Keep (Town Center; level = Age)

| Age | Health | Attack | DPS | Upgrade Cost | Upgrade Time |
|-----|--------|--------|-----|--------------|--------------|
| 1 | 8,750 | 10 | 20 | N/A (starting building) | N/A |
| 2 | 11,200 | 13 | 26 | 400 Wood | 45s |
| 3 | 14,500 | 17 | 34 | 2,750 Wood | 2h |
| 4 | 17,500 | 22 | 44 | 6,000 Wood | 6h |
| 5 | 22,000 | 28 | 56 | 20,000 Wood | 20h |
| 6 | 25,300 | 33 | 66 | 65,000 Wood | 2d |
| 7 | 34,914 | 38 | 76 | 265,000 Wood | 4d |
| 8 | 40,915 | 44 | 88 | 825,000 Wood | 7d |
| 9 | 48,945 | 50 | 100 | 1,300,000 Wood | 10d |
| 10 | 53,840 | 55 | 110 | 3,500,000 Wood | 14d |

## Barracks (unlocks/upgrades infantry; free in tutorial)

| Level | Health | Upgrade Cost | Upgrade Time | Age Required |
|-------|--------|--------------|--------------|--------------|
| 1 | 1,250 | N/A (built in tutorial) | N/A | 1 |
| 2 | 1,625 | 1,300 Food | 1h 15m | 2 |
| 3 | 2,112 | 3,000 Food | 3h | 3 |
| 4 | 2,535 | 8,000 Food | 12h | 4 |
| 5 | 3,042 | 22,500 Food | 1d 6h | 5 |
| 6 | 3,500 | 100,000 Food | 2d 18h | 6 |
| 7 | 4,025 | 325,000 Food | 4d 12h | 7 |
| 8 | 4,500 | 520,000 Food | 6d 12h | 8 |
| 9 | 5,040 | 1,400,000 Food | 8d | 9 |
| 10 | 5,544 | 2,400,000 Food | 10d | 10 |

## Archery Range (unlocks/upgrades ranged foot soldiers)

| Level | Health | Upgrade Cost | Upgrade Time | Age Required |
|-------|--------|--------------|--------------|--------------|
| 1 | 1,625 | 900 Food | 1h | 2 |
| 2 | 2,112 | 2,500 Food | 3h | 3 |
| 3 | 2,535 | 6,000 Food | 12h | 4 |
| 4 | 3,042 | 22,500 Food | 1d 6h | 5 |
| 5 | 3,500 | 100,000 Food | 2d 18h | 6 |
| 6 | 4,025 | 325,000 Food | 4d 12h | 7 |
| 7 | 4,500 | 520,000 Food | 6d 12h | 8 |
| 8 | 5,040 | 1,400,000 Food | 8d | 9 |
| 9 | 5,544 | 2,400,000 Food | 10d | 10 |

(Real game has 9 levels; clone level 10 can reuse the level 9 cost.)

## Stable (unlocks/upgrades cavalry)

| Level | Health | Upgrade Cost | Upgrade Time | Age Required |
|-------|--------|--------------|--------------|--------------|
| 1 | 3,042 | 20,000 Food | 1d 6h | 5 |
| 2 | 3,500 | 90,000 Food | 2d 18h | 6 |
| 3 | 4,025 | 275,000 Food | 4d 12h | 7 |
| 4 | 4,500 | 500,000 Food | 6d 12h | 8 |
| 5 | 5,040 | 1,400,000 Food | 8d | 9 |
| 6 | 5,544 | 2,400,000 Food | 10d | 10 |

(Real game has 6 levels; clone levels 7-10 can reuse the level 6 cost.)

## Cathedral (clone: Church; produces pennants in the real game)

| Level | Health | Upgrade Cost | Upgrade Time | Age Required |
|-------|--------|--------------|--------------|--------------|
| 1 | 2,950 | 3,600 Food | 3h | 3 |
| 2 | 3,825 | 12,000 Food | 10h | 4 |
| 3 | 4,590 | 40,000 Food | 1d | 5 |
| 4 | 5,500 | 160,000 Food | 2d | 6 |
| 5 | 6,325 | 500,000 Food | 3d 12h | 7 |
| 6 | 7,274 | 800,000 Food | 5d | 8 |

(Real game has 6 levels; clone levels 7-10 can reuse the level 6 cost.)

## Mill (produces wood)

| Level | Health | Upgrade Cost | Upgrade Time | Production | Storage | Age Required |
|-------|--------|--------------|--------------|------------|---------|--------------|
| 1 | 750 | 125 Food | 10s | 125 Wood/h | 500 Wood | 1 |
| 2 | 1,250 | 200 Food | 2m | 150 Wood/h | 600 Wood | 1 |
| 3 | 1,750 | 800 Food | 1h | 200 Wood/h | 1,600 Wood | 2 |
| 4 | 2,120 | 2,000 Food | 3h | 250 Wood/h | 2,000 Wood | 3 |
| 5 | 2,650 | 6,000 Food | 10h | 300 Wood/h | 3,000 Wood | 4 |
| 6 | 3,000 | 20,000 Food | 16h | 425 Wood/h | 6,400 Wood | 5 |
| 7 | 3,450 | 50,000 Food | 1d | 580 Wood/h | 10,000 Wood | 6 |
| 8 | 3,880 | 120,000 Food | 1d 18h | 800 Wood/h | 20,000 Wood | 7 |
| 9 | 4,365 | 400,000 Food | 2d 12h | 1,000 Wood/h | 30,000 Wood | 8 |
| 10 | 5,020 | 900,000 Food | 3d 12h | 1,400 Wood/h | 50,000 Wood | 9 |

## Farm (produces food)

| Level | Health | Upgrade Cost | Upgrade Time | Production | Storage | Age Required |
|-------|--------|--------------|--------------|------------|---------|--------------|
| 1 | 750 | 125 Wood | 10s | 125 Food/h | 500 Food | 1 |
| 2 | 1,250 | 200 Wood | 2m | 150 Food/h | 600 Food | 1 |
| 3 | 1,750 | 800 Wood | 1h | 200 Food/h | 1,600 Food | 2 |
| 4 | 2,120 | 2,000 Wood | 3h | 250 Food/h | 2,000 Food | 3 |
| 5 | 2,650 | 6,000 Wood | 10h | 300 Food/h | 3,000 Food | 4 |
| 6 | 3,000 | 20,000 Wood | 16h | 425 Food/h | 6,400 Food | 5 |
| 7 | 3,450 | 50,000 Wood | 1d | 580 Food/h | 10,000 Food | 6 |
| 8 | 3,880 | 120,000 Wood | 1d 18h | 800 Food/h | 20,000 Food | 7 |
| 9 | 4,365 | 400,000 Wood | 2d 12h | 1,000 Food/h | 30,000 Food | 8 |
| 10 | 5,020 | 900,000 Wood | 3d 12h | 1,400 Food/h | 50,000 Food | 9 |

## Lumberyard (clone: Lumber Camp; wood storage)

| Level | Health | Upgrade Cost | Upgrade Time | Storage | Age Required |
|-------|--------|--------------|--------------|---------|--------------|
| 1 | 1,400 | 150 Food | 10s | 400 Wood | 1 |
| 2 | 1,850 | 250 Food | 15s | 1,200 Wood | 1 |
| 3 | 2,425 | 900 Food | 45m | 3,250 Wood | 2 |
| 4 | 2,900 | 2,500 Food | 2h | 5,000 Wood | 3 |
| 5 | 3,480 | 8,000 Food | 6h | 17,500 Wood | 4 |
| 6 | 4,080 | 27,500 Food | 12h | 50,000 Wood | 5 |
| 7 | 7,038 | 100,000 Food | 1d | 125,000 Wood | 6 |
| 8 | 10,560 | 150,000 Food | 2d | 240,000 Wood | 7 |
| 9 | 11,880 | 400,000 Food* | 3d | 400,000 Wood | 8 |
| 10 | 13,366 | 1,500,000 Food | 4d | 875,000 Wood | 9 |

*Level 9 cost cell was malformed in the wikitext; interpolated between L8 and L10, marked approximate.

## Quarry (produces stone)

| Level | Health | Upgrade Cost | Upgrade Time | Production | Storage | Age Required |
|-------|--------|--------------|--------------|------------|---------|--------------|
| 1 | 1,750 | 4,000 Wood | 12h | 150 Stone/h | 1,200 Stone | 4 |
| 2 | 2,120 | 8,000 Wood | 16h | 200 Stone/h | 1,600 Stone | 4 |
| 3 | 2,650 | 20,000 Wood | 1d | 285 Stone/h | 3,000 Stone | 5 |
| 4 | 3,000 | 50,000 Wood | 2d | 380 Stone/h | 4,800 Stone | 6 |
| 5 | 3,450 | 250,000 Wood | 3d 12h | 460 Stone/h | 9,000 Stone | 7 |
| 6 | 3,880 | 375,000 Wood | 5d | 535 Stone/h | 14,000 Stone | 8 |
| 7 | 4,365 | 900,000 Wood | 5d 12h | 750 Stone/h | 25,000 Stone | 9 |
| 8 | 4,910 | 1,400,000 Wood | 6d 2h | 990 Stone/h | 40,000 Stone | 9 |

(Real game has 8 levels; clone levels 9-10 can reuse the level 8 cost.)

## Storehouse (stone storage)

| Level | Health | Upgrade Cost | Upgrade Time | Storage | Age Required |
|-------|--------|--------------|--------------|---------|--------------|
| 1 | 2,200 | 2,500 Wood | 1h 30m | 6,000 Stone | 3 |
| 2 | 2,860 | 8,000 Wood | 6h | 17,500 Stone | 4 |
| 3 | 3,360 | 27,500 Wood | 12h | 50,000 Stone | 5 |
| 4 | 6,048 | 50,000 Wood | 1d | 120,000 Stone | 6 |
| 5 | 9,384 | 150,000 Wood | 2d | 180,000 Stone | 7 |
| 6 | 10,560 | 500,000 Wood | 3d | 240,000 Stone | 8 |
| 7 | 13,366 | 1,500,000 Wood | 4d | 800,000 Stone | 9 |

(Real game has 7 levels; clone levels 8-10 can reuse the level 7 cost.)

## Archer Tower (clone: Watch Tower; basic defense)

| Level | Health | Attack | DPS | Upgrade Cost | Upgrade Time | Age Required |
|-------|--------|--------|-----|--------------|--------------|--------------|
| 1 | 1,250 | 40 | 120 | 200 Wood | 15s | 1 |
| 2 | 4,500 | 45 | 135 | 1,600 Wood | 30m | 2 |
| 3 | 5,250 | 54 | 162 | 2,750 Wood | 2h | 3 |
| 4 | 7,500 | 62 | 186 | 4,500 Stone | 6h | 4 |
| 5 | 9,000 | 72 | 216 | 14,500 Stone | 16h | 5 |
| 6 | 10,350 | 83 | 249 | 40,000 Stone | 1d | 6 |
| 7 | 11,903 | 95 | 285 | 80,000 Stone | 1d 16h | 6 |
| 8 | 13,391 | 108 | 324 | 200,000 Stone | 2d 8h | 7 |
| 9 | 15,056 | 119 | 357 | 300,000 Stone | 4d | 8 |
| 10 | 16,950 | 131 | 393 | 450,000 Stone | 6d | 9 |

## Silo (food storage; village-only in the clone, not on the Build screen)

Source: same wiki, Silo page, fetched 2026-12-09.

| Level | Health | Upgrade Cost | Upgrade Time | Storage | Age Required |
|-------|--------|--------------|--------------|---------|--------------|
| 1 | 1,400 | 150 Wood | 10s | 400 Food | 1 |
| 2 | 1,850 | 250 Wood | 15s | 1,200 Food | 1 |
| 3 | 2,425 | 900 Wood | 45m | 3,250 Food | 2 |
| 4 | 2,900 | 2,500 Wood | 2h | 5,000 Food | 3 |
| 5 | 3,480 | 8,000 Wood | 6h | 17,500 Food | 4 |
| 6 | 4,080 | 27,500 Wood | 12h | 50,000 Food | 5 |
| 7 | 7,038 | 100,000 Wood | 1d | 125,000 Food | 6 |
| 8 | 10,560 | 150,000 Wood | 2d | 240,000 Food | 7 |
| 9 | 11,880 | 500,000 Wood | 3d | 400,000 Food | 8 |
| 10 | 13,366 | 1,500,000 Wood | 4d | 875,000 Food | 9 |
