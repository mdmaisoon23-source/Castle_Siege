#pragma once

namespace cs {

// Order matches the save's army line: new units are appended so old saves keep their meaning.
enum class Troop { Infantry, Archer, Cavalry, Templar, Catapult, King, Sultan, Crossbowman, BatteringRam };
constexpr int kTroopCount = 9;

struct TroopDef {
    const char* name;
    int costFood;
    int costWood;
    int costStone;
    int trainSeconds;
    int housing;
};

constexpr TroopDef kTroops[kTroopCount] = {
    { "Infantry", 10, 0, 0, 30, 1 },
    { "Archer", 25, 0, 0, 50, 1 },
    { "Cavalry", 60, 0, 0, 130, 2 },
    { "Templar", 80, 0, 0, 130, 2 }, // wiki: Knight Templar
    { "Catapult", 70, 0, 0, 180, 3 }, // wiki: Onager
    { "King", 150, 100, 80, 60, 8 }, // ESTIMATE (no real counterpart)
    { "Sultan", 200, 120, 100, 90, 10 }, // ESTIMATE (no real counterpart)
    { "Crossbowman", 20, 0, 0, 40, 1 },  // wiki: 20 Food, 40s, army camp space 1
    { "Battering Ram", 50, 0, 0, 100, 2 }, // wiki: 50 Food, 100s, army camp space 2
};

inline const TroopDef& TroopStats(Troop t) {
    const int index = static_cast<int>(t);
    if (index < static_cast<int>(Troop::Infantry) || index >= kTroopCount) {
        return kTroops[static_cast<int>(Troop::Infantry)];
    }
    return kTroops[index];
}

inline const char* TroopName(Troop t) {
    return TroopStats(t).name;
}

} // namespace cs
