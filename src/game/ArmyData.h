#pragma once

namespace cs {

enum class Troop { Infantry, Archer, Cavalry, Templar, Catapult, King, Sultan };
constexpr int kTroopCount = 7;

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
