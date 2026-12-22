#pragma once
#include <string>
#include <vector>

namespace cs {

// Number of troop types persisted for the army screen.
constexpr int kSaveTroopTypes = 9;   // 7 until Dec 19; older saves carry 7 numbers and load with zeros
// Number of constructible building types (see game/BuildingData.h).
constexpr int kSaveBuildTypes = 10;

// One placed building. Positions are grid coordinates in the Home village.
struct SavedBuilding {
    int gx = 0, gy = 0;
    int level = 1;
    int flip = 0;   // 0 or 1
    int type = -1;  // >=0: player-built extra, index into game/BuildingData.h; -1 = base layout piece
    float remaining_secs = 0.f;  // remaining time in spec seconds (0 = not under construction or new)
    float total_secs = 0.f;      // total upgrade/build time in spec seconds
    bool is_upgrade = false;     // true when construction is an upgrade (level advances on completion)
    int damaged = 0;             // 1 = wrecked by a raid and waiting to be repaired
};

// One slot of the sequential training queue. Index 0 is currently training.
struct SavedTraining {
    int troop = 0;
    float remaining = 0.f;
    float total = 0.f;
};

// One raid on the player's castle, kept for the Defense Log. Newest first in SaveData::raids.
struct SavedRaid {
    long long when = 0;          // unix time of the raid
    int percent = 0;             // how much of the castle was wrecked
    int stars = 0;               // the raiders' stars
    int held = 0;                // 1 = the castle held
    int lost[3] = {};            // food, wood, stone taken
    int gold = 0;                // gold taken
    int troopsLost = 0;          // garrison troops that fell
    int attacker = 0;            // index into the raider name table (game/Raid.h)
    int army[6] = {};            // the raiders' army composition
    unsigned seed = 0;           // seed of the fight, so the replay re-runs the same battle
    int garrison[9] = {};        // the garrison that stood the watch (same order as SaveData::army)
};
constexpr int kMaxRaids = 10;

// The persistent Home-village state. The three stockpiles are the home resources
// currently shown in the HUD as Food (0), Wood (1), Stone (2).
struct SaveData {
    bool exists = false;             // true only if an existing file was read successfully
    bool recovered = false;           // the main file was unusable and the previous good copy was used
    float resources[3] = {};          // food, wood, stone
    std::vector<SavedBuilding> buildings;
    int army[kSaveTroopTypes] = {};   // owned counts per troop index
    int built[kSaveBuildTypes] = {};  // bought-but-not-yet-placed building counts per type
    int gold = 0;                     // soft currency (shop / battle rewards)
    bool hasGold = false;             // a save written before gold existed has none; start that player at 500
    int trophies = 102;               // ladder score; a save written before it existed starts at the old HUD number
    int research[5] = {};             // University research levels (see game/ResearchData.h)
    int research_active = -1;         // index of the research being studied, -1 = none
    float research_remaining = 0.f;   // spec seconds left on the active research
    float research_total = 0.f;
    int campaign[10] = {};            // campaign stars per level (0..3); 0 = not cleared
    int pennants = 0;                 // second currency, earned on first campaign clears
    int heroLvl[2] = {};              // Hall of Heroes levels for the King (0) and the Sultan (1), 0..5
    int objectives = 0;               // bitmask of paid Objectives (game/Objectives.h)
    int looted[3] = {};               // lifetime loot banked: food, wood, stone (objectives)
    int raidsHeld = 0;                // lifetime raids this castle has held off (objectives)
    float peace = -1.f;               // seconds of peace treaty left; < 0 = not recorded (a fresh castle)
    long long saved_at = 0;           // unix seconds this file was written; 0 = a save that predates it
    std::vector<SavedTraining> training;  // sequential training queue; [0] is training
    std::vector<SavedRaid> raids;     // recent raids on this castle, newest first
};

// Loads ./save/castle.sav (or `path`). Returns false if the file is missing or
// malformed; `out.exists` tells the caller whether saved values are valid.
// Strictly parses the save file at any path and says whether the game could load it. Unlike
// LoadGame this never falls back to a .bak and never renames anything, so it is safe to run on a
// file that has not been installed yet. This is the check an imported save must pass.
bool SaveFileParses(const std::string& path);

bool LoadGame(SaveData& out, const std::string& path = "save/castle.sav");

// Writes ./save/castle.sav (or `path`), creating the save/ directory if needed.
bool SaveGame(const SaveData& data, const std::string& path = "save/castle.sav");

// True while the last write to the main save failed; cleared by the next write that works. The app
// draws its "saving failed" banner from this, so one check covers every screen.
bool SaveWriteFailed();

// True when the save file was there but could not be read and no backup could stand in for it. The
// damaged file is kept (renamed to .bad) and the player gets a new village, so he is told instead of
// finding his castle gone.
bool SaveWasUnreadable();

// Whether that damaged file could actually be moved aside. False when the save folder itself cannot be
// written, and then nothing was kept - the message must not promise a .bad copy that does not exist.
bool SaveUnreadableKept();

} // namespace cs
