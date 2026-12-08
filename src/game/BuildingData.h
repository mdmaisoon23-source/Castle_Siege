#pragma once

namespace cs {

constexpr int kBuildingCount = 10; // ESTIMATE, replace from wiki

struct BuildingDef {
    const char* name;
    int costFood;
    int costWood;
    int costStone;
};

constexpr BuildingDef kBuildings[kBuildingCount] = {
    { "Barracks", 0, 50, 20 }, // ESTIMATE, replace from wiki
    { "Archery Range", 20, 60, 0 }, // ESTIMATE, replace from wiki
    { "Stable", 30, 70, 0 }, // ESTIMATE, replace from wiki
    { "Church", 0, 40, 60 }, // ESTIMATE, replace from wiki
    { "Mill", 60, 30, 0 }, // ESTIMATE, replace from wiki
    { "Farm", 50, 20, 0 }, // ESTIMATE, replace from wiki
    { "Lumber Camp", 0, 40, 10 }, // ESTIMATE, replace from wiki
    { "Quarry", 0, 30, 40 }, // ESTIMATE, replace from wiki
    { "Storehouse", 0, 60, 30 }, // ESTIMATE, replace from wiki
    { "Watch Tower", 0, 80, 60 }, // ESTIMATE, replace from wiki
};

inline const BuildingDef& BuildingStats(int index) {
    if (index < 0 || index >= kBuildingCount) return kBuildings[0];
    return kBuildings[index];
}

inline const char* BuildingName(int index) {
    return BuildingStats(index).name;
}

} // namespace cs
