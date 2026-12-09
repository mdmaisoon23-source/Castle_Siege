#pragma once

namespace cs {

// University research. The real Castle Siege has a University with per-troop
// upgrade lines; this clone keeps a small flat set of five lines that each add
// +5% per level to one thing. Levels, costs and times are clone design (ESTIMATE,
// not from the wiki), scaled in the same spec seconds as kUpgradeSeconds.
constexpr int kResearchN = 5;
constexpr int kMaxResearchLevel = 5;

struct ResearchDef {
    const char* name;
    const char* desc;
    int goldPerLevel;       // gold cost = goldPerLevel * (level + 1)
    int specSecsPerLevel;   // spec seconds = specSecsPerLevel * (level + 1)
};

constexpr ResearchDef kResearch[kResearchN] = {
    { "Sharpened Blades", "Troop damage +5% per level", 150, 3600 },
    { "Padded Armor", "Troop health +5% per level", 150, 3600 },
    { "Bountiful Harvest", "Farm food +5% per level", 200, 7200 },
    { "Lumber Milling", "Mill wood +5% per level", 200, 7200 },
    { "Stonecutting", "Quarry stone +5% per level", 250, 10800 },
};

inline int ResearchCostGold(int i, int level) {
    if (i < 0 || i >= kResearchN || level < 0 || level >= kMaxResearchLevel) return 0;
    return kResearch[i].goldPerLevel * (level + 1);
}

inline int ResearchCostSeconds(int i, int level) {
    if (i < 0 || i >= kResearchN || level < 0 || level >= kMaxResearchLevel) return 0;
    return kResearch[i].specSecsPerLevel * (level + 1);
}

// Effect of `level` research levels on the thing that line boosts.
inline float ResearchMultiplier(int level) { return 1.0f + 0.05f * (float)level; }

} // namespace cs
