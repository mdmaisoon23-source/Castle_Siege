#pragma once

namespace cs {

enum class Troop { Infantry, Archer, Cavalry, Templar, Catapult, King, Sultan };
constexpr int kTroopCount = 7; // ESTIMATE, replace from wiki

struct TroopDef {
    const char* name;
    int costFood;
    int costWood;
    int costStone;
    int trainSeconds;
    int housing;
};

constexpr TroopDef kTroops[kTroopCount] = {
    { "Infantry", 20, 0, 0, 5, 1 }, // ESTIMATE, replace from wiki
    { "Archer", 30, 10, 0, 8, 1 }, // ESTIMATE, replace from wiki
    { "Cavalry", 40, 20, 0, 12, 2 }, // ESTIMATE, replace from wiki
    { "Templar", 60, 0, 30, 20, 3 }, // ESTIMATE, replace from wiki
    { "Catapult", 0, 80, 60, 30, 4 }, // ESTIMATE, replace from wiki
    { "King", 150, 100, 80, 60, 8 }, // ESTIMATE, replace from wiki
    { "Sultan", 200, 120, 100, 90, 10 }, // ESTIMATE, replace from wiki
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
