#pragma once
#include "../engine/Save.h"

namespace cs {

// Objectives: the real game's goal list (wiki: age-of-empires-castle-siege.fandom.com/wiki/Objectives).
// Each category has three tiers and pays gold the first time it is met. The clone has no
// multiplayer, so the categories that only count multiplayer battles are left out; the rest keep the
// wiki's wording and gold values where the clone has the same thing to build, research or win.
constexpr int kObjectiveCount = 30;
constexpr int kObjectiveCats = 10;
constexpr int kObjectiveAllMask = (1 << kObjectiveCount) - 1;   // 30 bits, fits in an int

struct ObjectiveDef {
    const char* category;   // heading, e.g. "Age Up!"
    const char* text;       // what the player does
    int gold;               // wiki reward
};

const ObjectiveDef& ObjectiveAt(int i);

// How far along objective i is: *have of *need. Returns true when it is met.
bool ObjectiveProgress(const SaveData& d, int i, int* have, int* need);

// Pays the gold for every objective that is met and not paid yet, sets its bit in d.objectives
// and returns how many were paid, writing their indices into paid[] (at most max).
int ObjectivesSettle(SaveData& d, int* paid, int max);

} // namespace cs
