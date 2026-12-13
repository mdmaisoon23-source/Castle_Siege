#pragma once
#include <vector>

#include "../engine/Save.h"

namespace cs {

// One raid on the player's own castle. Defence in the real game is automatic: the garrison
// and the towers fight, and the player reads the report afterwards. This is the same shape -
// no placing defenders, just the outcome of the fight your castle already has.
struct RaidResult {
    bool valid = false;      // false when there is nothing to raid yet (no save / no army)
    bool held = false;       // true when the castle held (under 50% destroyed)
    int percent = 0;         // how much of the castle the raiders wrecked
    int stars = 0;           // the raiders' stars, 0-3
    int lost[3] = {};        // food, wood, stone taken
    int gold = 0;
    int troopsLost = 0;      // garrison troops that fell
    int army[6] = {};        // the raiders' army composition
    int attackerIdx = 0;     // index into the raider name table
    const char* attacker = "Raider";
    unsigned seed = 0;       // seed of the fight: the replay re-runs it and gets the same result
    int garrison[7] = {};    // the garrison that stood the watch, so the replay fields the same troops
    std::vector<int> wrecked; // cell handles of the buildings the raiders brought down
};

// Name of the raider at an index (wraps for any value).
const char* RaiderName(int idx);

// Resolves one raid from the saved castle: garrison and towers defend, the raider's strength
// grows with how far the campaign has been pushed. Deterministic for a given seed.
RaidResult SimulateRaid(const SaveData& save, unsigned seed);

// Applies the losses to the save and writes it back. Returns false if the save could not be written.
bool ApplyRaid(const RaidResult& r, const std::string& path = "save/castle.sav");

} // namespace cs
