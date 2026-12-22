#pragma once

#include "../engine/Save.h"

namespace cs {

constexpr int kBuildingCount = 10;
// Builders a castle has. The Home HUD shows it as "n/4" and every screen that starts a build
// checks it, so the number lives here once.
constexpr int kBuilderCap = 4;

struct BuildingDef {
    const char* name;
    int costFood;
    int costWood;
    int costStone;
};

constexpr BuildingDef kBuildings[kBuildingCount] = {
    { "Barracks", 0, 0, 0 }, // free in tutorial
    { "Archery Range", 900, 0, 0 },
    { "Stable", 20000, 0, 0 },
    { "Church", 3600, 0, 0 }, // wiki: Cathedral
    { "Mill", 125, 0, 0 },
    { "Farm", 0, 125, 0 },
    { "Lumber Camp", 150, 0, 0 }, // wiki: Lumberyard
    { "Quarry", 0, 4000, 0 },
    { "Storehouse", 0, 2500, 0 },
    { "Watch Tower", 0, 200, 0 }, // wiki: Archer Tower
};

struct BuildCost {
    int food;
    int wood;
    int stone;
};

// Cost to reach the next level: [type][0] upgrades 1->2, ... [type][8] upgrades 9->10.
// Values are the wiki "Upgrade Cost" for level N+1 (level N cost = cost to reach N).
// Buildings with fewer than 10 real levels reuse their last real cost for the extras.
constexpr BuildCost kUpgradeCosts[kBuildingCount][9] = {
    // Barracks (food)
    { { 1300, 0, 0 }, { 3000, 0, 0 }, { 8000, 0, 0 }, { 22500, 0, 0 }, { 100000, 0, 0 },
      { 325000, 0, 0 }, { 520000, 0, 0 }, { 1400000, 0, 0 }, { 2400000, 0, 0 } },
    // Archery Range (food; real game has 9 levels, reuse L9 cost)
    { { 2500, 0, 0 }, { 6000, 0, 0 }, { 22500, 0, 0 }, { 100000, 0, 0 }, { 325000, 0, 0 },
      { 520000, 0, 0 }, { 1400000, 0, 0 }, { 2400000, 0, 0 }, { 2400000, 0, 0 } },
    // Stable (food; real game has 6 levels, reuse L6 cost)
    { { 90000, 0, 0 }, { 275000, 0, 0 }, { 500000, 0, 0 }, { 1400000, 0, 0 }, { 2400000, 0, 0 },
      { 2400000, 0, 0 }, { 2400000, 0, 0 }, { 2400000, 0, 0 }, { 2400000, 0, 0 } },
    // Church / Cathedral (food; real game has 6 levels, reuse L6 cost)
    { { 12000, 0, 0 }, { 40000, 0, 0 }, { 160000, 0, 0 }, { 500000, 0, 0 }, { 800000, 0, 0 },
      { 800000, 0, 0 }, { 800000, 0, 0 }, { 800000, 0, 0 }, { 800000, 0, 0 } },
    // Mill (food)
    { { 200, 0, 0 }, { 800, 0, 0 }, { 2000, 0, 0 }, { 6000, 0, 0 }, { 20000, 0, 0 },
      { 50000, 0, 0 }, { 120000, 0, 0 }, { 400000, 0, 0 }, { 900000, 0, 0 } },
    // Farm (wood)
    { { 0, 200, 0 }, { 0, 800, 0 }, { 0, 2000, 0 }, { 0, 6000, 0 }, { 0, 20000, 0 },
      { 0, 50000, 0 }, { 0, 120000, 0 }, { 0, 400000, 0 }, { 0, 900000, 0 } },
    // Lumber Camp / Lumberyard (food)
    { { 250, 0, 0 }, { 900, 0, 0 }, { 2500, 0, 0 }, { 8000, 0, 0 }, { 27500, 0, 0 },
      { 100000, 0, 0 }, { 150000, 0, 0 }, { 400000, 0, 0 }, { 1500000, 0, 0 } },
    // Quarry (wood; real game has 8 levels, reuse L8 cost)
    { { 0, 8000, 0 }, { 0, 20000, 0 }, { 0, 50000, 0 }, { 0, 250000, 0 }, { 0, 375000, 0 },
      { 0, 900000, 0 }, { 0, 1400000, 0 }, { 0, 1400000, 0 }, { 0, 1400000, 0 } },
    // Storehouse (wood; real game has 7 levels, reuse L7 cost)
    { { 0, 8000, 0 }, { 0, 27500, 0 }, { 0, 50000, 0 }, { 0, 150000, 0 }, { 0, 500000, 0 },
      { 0, 1500000, 0 }, { 0, 1500000, 0 }, { 0, 1500000, 0 }, { 0, 1500000, 0 } },
    // Watch Tower / Archer Tower (wood then stone)
    { { 0, 1600, 0 }, { 0, 2750, 0 }, { 0, 0, 4500 }, { 0, 0, 14500 }, { 0, 0, 40000 },
      { 0, 0, 80000 }, { 0, 0, 200000 }, { 0, 0, 300000 }, { 0, 0, 450000 } },
};

// Upgrade Time per level from docs/spec/buildings.md.
// kUpgradeSeconds[type][level-1] gives the upgrade time in "spec seconds"
// (the game's internal unit, where 1 game hour = 25 real seconds at kTimeScale=144).
// real_seconds = spec_seconds / kTimeScale.
// Level 1 is the time to build a new building from scratch / reach level 1.
// Level N (N>1) is the time to upgrade from level N-1 to N.
// Values are taken from the wiki "Upgrade Time" column, in seconds (spec units).
// e.g. Barracks L2 upgrade = 1h15m = 4500 spec seconds -> ~31 real seconds at 144x.
// Values above are cited from docs/spec/buildings.md.
constexpr int kUpgradeSeconds[kBuildingCount][10] = {
    // Barracks (free in tutorial; L1=0)
    { 0,   4500, 10800, 43200, 108000, 237600, 432000, 648000, 691200, 864000 },
    // Archery Range (L1=3600s=1h)
    { 3600, 10800, 43200, 108000, 237600, 432000, 648000, 691200, 864000, 864000 },
    // Stable (L1=108000s=30h)
    { 108000, 237600, 432000, 648000, 691200, 864000, 864000, 864000, 864000, 864000 },
    // Church / Cathedral (L1=10800s=3h)
    { 10800, 36000, 86400, 172800, 302400, 432000, 432000, 432000, 432000, 432000 },
    // Mill (L1=10s)
    { 10,   120,  3600, 10800, 36000, 57600, 86400, 151200, 129600, 302400 },
    // Farm (L1=10s)
    { 10,   120,  3600, 10800, 36000, 57600, 86400, 151200, 129600, 302400 },
    // Lumberyard (L1=10s, L2=15s)
    { 10,   15,   2700, 7200, 21600, 43200, 86400, 172800, 259200, 345600 },
    // Quarry (L1=43200s=12h, L8-10 reuse L8)
    { 43200, 57600, 86400, 172800, 302400, 432000, 475200, 525600, 525600, 525600 },
    // Storehouse (L1=9000s=1h30m, L8-10 reuse L7)
    { 9000,  21600, 43200, 86400, 172800, 259200, 345600, 345600, 345600, 345600 },
    // Archer Tower (L1=15s)
    { 15,   1800,  7200, 21600, 57600, 86400, 144000, 201600, 345600, 518400 },
};
// Age Required per building level, from the "Age Required" column of
// docs/spec/buildings.md. Index = level - 1. Where the real table has fewer than
// 10 levels the last real value repeats (same convention as kUpgradeSeconds).
constexpr int kAgeRequired[kBuildingCount][10] = {
    // Barracks
    { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 },
    // Archery Range (real table ends at L9 = Age 10)
    { 2, 3, 4, 5, 6, 7, 8, 9, 10, 10 },
    // Stable (real table ends at L6 = Age 10)
    { 5, 6, 7, 8, 9, 10, 10, 10, 10, 10 },
    // Church / Cathedral (real table ends at L6 = Age 8)
    { 3, 4, 5, 6, 7, 8, 8, 8, 8, 8 },
    // Mill
    { 1, 1, 2, 3, 4, 5, 6, 7, 8, 9 },
    // Farm
    { 1, 1, 2, 3, 4, 5, 6, 7, 8, 9 },
    // Lumber Camp / Lumberyard
    { 1, 1, 2, 3, 4, 5, 6, 7, 8, 9 },
    // Quarry (real table ends at L8 = Age 9)
    { 4, 4, 5, 6, 7, 8, 9, 9, 9, 9 },
    // Storehouse (real table ends at L7 = Age 9)
    { 3, 4, 5, 6, 7, 8, 9, 9, 9, 9 },
    // Watch Tower / Archer Tower
    { 1, 2, 3, 4, 5, 6, 6, 7, 8, 9 },
};

// Age needed to build/upgrade `type` to `level`. Unknown types are never gated.
inline int BuildingAgeRequired(int type, int level) {
    if (type >= 0 && type < kBuildingCount && level >= 1 && level <= 10) return kAgeRequired[type][level - 1];
    return 1;
}

// The Keep's level IS the player's Age. Costs/times are the wiki Keep table
// (docs/spec/buildings.md); index = current keep level (1..9) -> next level.
constexpr int kKeepCostWood[9] = { 400, 2750, 6000, 20000, 65000, 265000, 825000, 1300000, 3500000 };
constexpr int kKeepUpgradeSeconds[9] = { 45, 7200, 21600, 72000, 172800, 345600, 604800, 864000, 1209600 };

inline int KeepUpgradeCostWood(int level) { return (level >= 1 && level <= 9) ? kKeepCostWood[level - 1] : 0; }
inline int KeepUpgradeSeconds(int level) { return (level >= 1 && level <= 9) ? kKeepUpgradeSeconds[level - 1] : 3600; }

// Production / storage per level from docs/spec/buildings.md. Index 0 = level 1;
// levels above a table's real max reuse its last row (tables are already padded to 10).
// kTimeScale: 1 game hour per 25 real seconds (144x), so L1 125/h -> 5/s.
constexpr float kTimeScale = 144.f;
constexpr float kMillProduction[10] = { 125, 150, 200, 250, 300, 425, 580, 800, 1000, 1400 };
constexpr float kFarmProduction[10] = { 125, 150, 200, 250, 300, 425, 580, 800, 1000, 1400 };
constexpr float kQuarryProduction[10] = { 150, 200, 285, 380, 460, 535, 750, 990, 990, 990 }; // L9-10 reuse L8
constexpr float kLumberyardStorage[10] = { 400, 1200, 3250, 5000, 17500, 50000, 125000, 240000, 400000, 875000 };
constexpr float kStorehouseStorage[10] = { 6000, 17500, 50000, 120000, 180000, 240000, 800000, 800000, 800000, 800000 }; // L8-10 reuse L7
constexpr float kSiloStorage[10] = { 400, 1200, 3250, 5000, 17500, 50000, 125000, 240000, 400000, 875000 };

inline int BuildingLevelIndex(int level) { return level < 1 ? 0 : (level > 10 ? 9 : level - 1); }

// Production: Farm (5) -> food, Mill (4) -> wood, Quarry (7) -> stone.
inline int BuildingProductionResource(int type) {
    switch (type) {
    case 5: return 0; // Farm -> food
    case 4: return 1; // Mill -> wood
    case 7: return 2; // Quarry -> stone
    default: return -1;
    }
}
inline float BuildingProductionPerSecond(int type, int level) {
    int r = BuildingProductionResource(type);
    if (r < 0) return 0.f;
    const float* t = (r == 0) ? kFarmProduction : (r == 1 ? kMillProduction : kQuarryProduction);
    return t[BuildingLevelIndex(level)] / 3600.f * kTimeScale;
}

// Storage: Lumber Camp (6) -> wood, Storehouse (8) -> stone. (Silo handled separately.)
inline int BuildingStorageResource(int type) {
    if (type == 6) return 1; // Lumber Camp -> wood
    if (type == 8) return 2; // Storehouse -> stone
    return -1;
}
inline float BuildingStorageAmount(int type, int level) {
    if (type == 6) return kLumberyardStorage[BuildingLevelIndex(level)];
    if (type == 8) return kStorehouseStorage[BuildingLevelIndex(level)];
    return 0.f;
}
inline float SiloFoodStorage(int level) { return kSiloStorage[BuildingLevelIndex(level)]; }

// Cost to upgrade `type` FROM `level` (so it uses the entry for level + 1).
// Unknown types (e.g. old saves without the type token) keep the legacy ESTIMATE formula.
inline void BuildingUpgradeCost(int type, int level, int out[3]) {
    if (type >= 0 && type < kBuildingCount && level >= 1 && level < 10) {
        const BuildCost& c = kUpgradeCosts[type][level - 1];
        out[0] = c.food; out[1] = c.wood; out[2] = c.stone;
    } else {
        out[0] = 100 * level; out[1] = 100 * level; out[2] = 50 * level;
    }
}

// Construction time in spec seconds to go FROM `level` (1-based) to level + 1
// (or to build level 1 when level == 0). Unknown types get a 1 game-hour default.
inline int BuildingUpgradeSeconds(int type, int level) {
    if (type >= 0 && type < kBuildingCount && level >= 0 && level < 10) return kUpgradeSeconds[type][level];
    return 3600;
}

// Base village layout. Row-major, exactly the order HomeScene::Build() walks, so
// the index of a cell here matches its index in SaveData::buildings.
inline const char* const* BaseLayoutRows() {
    static const char* rows[8] = {
        "TWWWWGWT",
        "WFFMLLOW",
        "WSHKKBAW",
        "WCYKKUQW",
        "G......G",
        "WFFMYUHW",
        "WLLO.CBW",
        "TWGWWWWT",
    };
    return rows;
}

// Index of the Keep in SaveData::buildings, or -1 if the layout has no Keep.
inline int KeepSaveIndex() {
    const char* const* L = BaseLayoutRows();
    bool used[8][8] = {};
    int idx = 0;
    for (int gy = 0; gy < 8; ++gy)
        for (int gx = 0; gx < 8; ++gx) {
            if (used[gy][gx]) continue;
            char ch = L[gy][gx];
            if (ch == '.') continue;
            if (ch == 'K') {
                used[gy][gx + 1] = used[gy + 1][gx] = used[gy + 1][gx + 1] = true;
                return idx;
            }
            ++idx;
        }
    return -1;
}

// Index in SaveData::buildings of the first base-layout cell with that char, or -1. Same walk as
// KeepSaveIndex, which is the 'K' case of this.
inline int SaveIndexOfChar(char want) {
    const char* const* L = BaseLayoutRows();
    bool used[8][8] = {};
    int idx = 0;
    for (int gy = 0; gy < 8; ++gy)
        for (int gx = 0; gx < 8; ++gx) {
            if (used[gy][gx]) continue;
            char ch = L[gy][gx];
            if (ch == '.') continue;
            if (ch == want) {
                if (ch == 'K') used[gy][gx + 1] = used[gy + 1][gx] = used[gy + 1][gx + 1] = true;
                return idx;
            }
            ++idx;
        }
    return -1;
}

// Level of the first base-layout cell with that char in a save (1 when there is no save yet).
inline int LevelOfChar(const SaveData& s, char ch) {
    const int i = SaveIndexOfChar(ch);
    return (i >= 0 && i < (int)s.buildings.size()) ? s.buildings[i].level : 1;
}

// The player's Age = the Keep's level in a save (1 when there is no save yet).
inline int AgeOfSave(const SaveData& s) {
    const int i = KeepSaveIndex();
    if (i >= 0 && i < (int)s.buildings.size()) return s.buildings[i].level;
    return 1;
}

inline const BuildingDef& BuildingStats(int index) {
    if (index < 0 || index >= kBuildingCount) return kBuildings[0];
    return kBuildings[index];
}

inline const char* BuildingName(int index) {
    return BuildingStats(index).name;
}

} // namespace cs
