#include "Objectives.h"

#include <algorithm>
#include <vector>

#include "DefenceBattle.h"

namespace cs {
namespace {

// What a tier counts. Everything here is read straight out of the save, so the list cannot drift
// out of step with the village: no separate counters to keep in sync.
enum Kind {
    kKeepLevel,      // the Keep's level, which is the player's Age
    kTowerLevel,     // highest Watch Tower / Archer Tower
    kMillLevel,      // highest Mill
    kStableLevel,    // highest Stable, which is also the cavalry troop level
    kResearchTotal,  // University levels bought in total
    kCampaignWins,   // campaign levels cleared
    kLootFood,       // lifetime food looted
    kLootWood,       // lifetime wood looted
    kLootStone,      // lifetime stone looted
    kRaidsHeld,      // lifetime raids the castle has held off
};

struct Row { Kind kind; int need; };

// One row per objective, in the order ObjectiveAt() reports. Gold is the wiki's reward.
const Row kRows[kObjectiveCount] = {
    { kKeepLevel, 2 }, { kKeepLevel, 5 }, { kKeepLevel, 8 },          // Age Up!
    { kTowerLevel, 4 }, { kTowerLevel, 6 }, { kTowerLevel, 8 },       // Fortification
    { kMillLevel, 4 }, { kMillLevel, 6 }, { kMillLevel, 8 },          // Forester
    { kStableLevel, 2 }, { kStableLevel, 3 }, { kStableLevel, 6 },    // Bring in the Cavalry
    { kResearchTotal, 3 }, { kResearchTotal, 10 }, { kResearchTotal, 25 },  // Scholar
    { kCampaignWins, 3 }, { kCampaignWins, 6 }, { kCampaignWins, 10 },      // Master Campaigner
    { kLootFood, 30000 }, { kLootFood, 100000 }, { kLootFood, 500000 },     // Plunderer
    { kLootWood, 30000 }, { kLootWood, 100000 }, { kLootWood, 500000 },     // Ransacker
    { kLootStone, 10000 }, { kLootStone, 60000 }, { kLootStone, 100000 },   // Marauder
    { kRaidsHeld, 1 }, { kRaidsHeld, 10 }, { kRaidsHeld, 50 },              // Castle Defender
};

const ObjectiveDef kDefs[kObjectiveCount] = {
    { "Age Up!", "Advance the Keep to level 2", 2 },
    { "Age Up!", "Advance the Keep to level 5", 10 },
    { "Age Up!", "Advance the Keep to level 8", 15 },

    { "Fortification", "Raise an Archer Tower to level 4", 2 },
    { "Fortification", "Raise an Archer Tower to level 6", 4 },
    { "Fortification", "Raise an Archer Tower to level 8", 6 },

    { "Forester", "Raise a Mill to level 4", 2 },
    { "Forester", "Raise a Mill to level 6", 4 },
    { "Forester", "Raise a Mill to level 8", 6 },

    { "Bring in the Cavalry", "Raise the Stable to level 2", 4 },
    // These two read the Stable's level (kStableLevel), the way the tier above does: this clone has
    // no per-troop levels to measure, so the goal says what it actually counts.
    { "Bring in the Cavalry", "Raise the Stable to level 3", 8 },
    { "Bring in the Cavalry", "Raise the Stable to level 6", 15 },

    { "Scholar", "Research 3 technologies", 2 },
    { "Scholar", "Research 10 technologies", 8 },
    { "Scholar", "Research all 25 technologies", 20 },

    { "Master Campaigner", "Win 3 campaign battles", 4 },
    { "Master Campaigner", "Win 6 campaign battles", 8 },
    { "Master Campaigner", "Win all 10 campaign battles", 12 },

    { "Plunderer", "Loot 30,000 food", 3 },
    { "Plunderer", "Loot 100,000 food", 6 },
    { "Plunderer", "Loot 500,000 food", 10 },

    { "Ransacker", "Loot 30,000 wood", 3 },
    { "Ransacker", "Loot 100,000 wood", 6 },
    { "Ransacker", "Loot 500,000 wood", 10 },

    { "Marauder", "Loot 10,000 stone", 4 },
    { "Marauder", "Loot 60,000 stone", 8 },
    { "Marauder", "Loot 100,000 stone", 16 },

    { "Castle Defender", "Hold off your first raid", 2 },
    { "Castle Defender", "Hold off 10 raids", 16 },
    { "Castle Defender", "Hold off 50 raids", 30 },
};

int BestLevel(const std::vector<DefBldIn>& castle, char c) {
    int best = 0;
    for (const DefBldIn& b : castle) if (b.c == c) best = std::max(best, b.level);
    return best;
}

int Have(const SaveData& d, Kind k, std::vector<DefBldIn>& castle) {
    switch (k) {
    case kKeepLevel:    return BestLevel(castle, 'K');
    case kTowerLevel:   return BestLevel(castle, 'T');
    case kMillLevel:    return BestLevel(castle, 'M');
    case kStableLevel:  return BestLevel(castle, 'S');
    case kResearchTotal: {
        int n = 0;
        for (int i = 0; i < 5; ++i) n += std::max(0, d.research[i]);
        return n;
    }
    case kCampaignWins: {
        int n = 0;
        for (int i = 0; i < 10; ++i) if (d.campaign[i] > 0) ++n;
        return n;
    }
    case kLootFood:  return d.looted[0];
    case kLootWood:  return d.looted[1];
    case kLootStone: return d.looted[2];
    case kRaidsHeld: return d.raidsHeld;
    }
    return 0;
}

} // namespace

const ObjectiveDef& ObjectiveAt(int i) {
    return kDefs[std::clamp(i, 0, kObjectiveCount - 1)];
}

bool ObjectiveProgress(const SaveData& d, int i, int* have, int* need) {
    if (i < 0 || i >= kObjectiveCount) return false;
    std::vector<DefBldIn> castle;
    CollectCastle(d, castle);                      // base layout plus everything bought
    const int h = Have(d, kRows[i].kind, castle);
    if (have) *have = h;
    if (need) *need = kRows[i].need;
    return h >= kRows[i].need;
}

int ObjectivesSettle(SaveData& d, int* paid, int max) {
    int n = 0;
    for (int i = 0; i < kObjectiveCount; ++i) {
        if (d.objectives & (1 << i)) continue;
        int have = 0, need = 0;
        if (!ObjectiveProgress(d, i, &have, &need)) continue;
        d.objectives |= (1 << i);
        d.gold += kDefs[i].gold;
        d.hasGold = true;
        if (paid && n < max) paid[n] = i;
        ++n;
    }
    return n;
}

} // namespace cs
