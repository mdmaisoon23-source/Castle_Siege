#pragma once
#include <vector>

#include "Save.h"

namespace cs {

// One building taking part in a defence. `cell` is the caller's own handle for it
// (HomeScene passes the index of the cell it draws), so the renderer can line the
// battle state up with the castle on screen. The battle itself only needs the
// position, the glyph and the level.
struct DefBldIn {
    int cell = -1;
    float gx = 0, gy = 0;
    char c = '.';
    int level = 1;
};

struct DefUnit {
    float gx = 0, gy = 0;
    float hp = 1, maxHp = 1, dmg = 10, range = 0.9f, speed = 1.6f, cd = 0, phase = 0, deadT = 0;
    float homeX = 0, homeY = 0;      // defenders walk back here when the field is clear
    int kind = 0;                    // troop kind (TroopStats.h) or kHeroKind
    int target = -1;                 // building index (raiders only)
    bool alive = true, attacker = true;
};

struct DefBld {
    int cell = -1;
    float gx = 0, gy = 0;
    char c = '.';
    int level = 1;
    float hp = 1, maxHp = 1, cd = 0, flash = 0, deadT = 0;
    bool dead = false;
    bool counts = true;              // walls and gates do not count toward destruction
    bool tower = false;              // shoots at the raiders
};

struct DefShot { float x0 = 0, y0 = 0, x1 = 0, y1 = 0, t = 0, dur = 1; int kind = 0; };

struct DefOutcome {
    bool valid = false;
    int percent = 0, stars = 0;
    int troopsLost = 0, raidersKilled = 0, buildingsWrecked = 0;
    float seconds = 0;
    float take = 0;                  // share of the stockpiles the raiders carry off
};

// The fight your castle has when a raider arrives: their squads walk in from the south
// edge, your towers and garrison answer, and the result is whatever actually happened.
// Rendering-agnostic and deterministic, so the same seed always gives the same fight -
// that is what lets the raid be scored headlessly and then watched back exactly.
class DefenceBattle {
public:
    static constexpr int kHeroKind = 5;

    void Init(const std::vector<DefBldIn>& castle, const int raiderArmy[6], const int garrison[7],
              int raiderLevel, int garrisonLevel, unsigned seed);
    void Step(float dt);
    void RunToEnd(float maxSeconds);

    bool done() const { return done_; }
    float time() const { return t_; }
    float percent() const;                        // 0..1 destruction, live
    int stars() const;
    int raidersLeft() const;                      // on the field plus still to come
    DefOutcome outcome() const;

    const std::vector<DefUnit>& units() const { return units_; }
    const std::vector<DefBld>& blds() const { return blds_; }
    const std::vector<DefShot>& shots() const { return shots_; }
    const std::vector<int>& wrecked() const { return wrecked_; }   // caller cell handles, in order of falling

private:
    float Rnd();
    void SpawnWave(float dt);
    void UpdateRaiders(float dt);
    void UpdateDefenders(float dt);
    void UpdateTowers(float dt);
    void UpdateShots(float dt);
    int PickBuilding(const DefUnit& u) const;
    int NearestAttacker(float x, float y, float maxDist) const;
    int NearestDefender(float x, float y, float maxDist) const;
    void HurtBld(int i, float dmg);
    void SpawnDefender(int kind, float gx, float gy, int level);

    std::vector<DefUnit> units_;
    std::vector<DefBld> blds_;
    std::vector<DefShot> shots_;
    std::vector<int> wrecked_;
    int queue_[6] = {};
    unsigned rng_ = 1;
    float t_ = 0, spawnT_ = 0;
    int raiderLevel_ = 1, garrisonLevel_ = 1;
    bool done_ = false;
};

// Rebuilds the castle the way HomeScene holds it (base layout pieces in layout order,
// then the buildings the player added) so a raid can be resolved without a scene.
void CollectCastle(const SaveData& save, std::vector<DefBldIn>& out);

} // namespace cs
