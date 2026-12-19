#include "Raid.h"
#include "DefenceBattle.h"
#include "TroopStats.h"
#include "BuildingData.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <cstdlib>

namespace cs {
namespace {

// Rough fighting weight of one garrison troop of a type at a level.
float TroopPower(int type, int level) {
    if (type < 0 || type >= kTroopKindCount) return 0.f;
    const float hp = SpecTroopHp(type, std::clamp(level, 1, 10));
    const float dmg = SpecTroopAtk(type, std::clamp(level, 1, 10));
    if (hp <= 0.f) return 0.f;
    return hp / 220.f + dmg / 12.f;
}

unsigned Mix(unsigned x) {                       // cheap deterministic hash
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}

} // namespace

RaidResult SimulateRaid(const SaveData& save, unsigned seed) {
    RaidResult r;
    if (!save.exists) return r;

    int cleared = 0;                              // how far the campaign has been pushed
    for (int i = 0; i < 10; ++i) if (save.campaign[i] > 0) ++cleared;

    // ---- what the raider brings: grows with progress, with a little spread between raids
    std::vector<DefBldIn> castle;
    CollectCastle(save, castle);

    // The garrison fights at the level of the buildings that train it, wherever they sit in
    // the castle (the base layout's Barracks/Archery Range/Stable count, not just bought ones).
    int bldLevel[3] = { 1, 1, 1 };                // Barracks, Archery Range, Stable
    int towerLv = 0, towers = 0;
    for (const DefBldIn& b : castle) {
        const int slot = (b.c == 'B') ? 0 : (b.c == 'A') ? 1 : (b.c == 'S') ? 2 : -1;
        if (slot >= 0) bldLevel[slot] = std::max(bldLevel[slot], b.level);
        if (b.c == 'T') { ++towers; towerLv = std::max(towerLv, b.level); }
    }
    const int keepLv = std::max(1, 1 + cleared / 3);        // the Keep tracks the campaign you have cleared

    float def = 0.f;                              // rough strength, only used to size the raid
    static const int kTroopKind[5] = { kInfantry, kInfantry, kCavalry, kTemplar, kOnager };
    for (int t = 0; t < 5; ++t) {
        const int lv = (t == 1) ? bldLevel[1] : bldLevel[0];
        def += (float)std::max(0, save.army[t]) * TroopPower(kTroopKind[t], lv);
    }
    // The two units added on Dec 19 have no defence slot of their own yet (the defence battle still
    // fields seven types): they stand in the archer and catapult slots so they still defend the castle.
    def += (float)std::max(0, save.army[7]) * TroopPower(kArcher, bldLevel[1]);
    def += (float)std::max(0, save.army[8]) * TroopPower(kOnager, bldLevel[0]);
    def += (float)towers * (30.f + 9.f * (float)towerLv);
    def += 25.f * (float)keepLv;
    if (def <= 1.f) return r;                     // an empty castle is not raided, it is ignored

    const unsigned h = Mix(seed ^ (unsigned)(cleared * 7919 + 13));
    const float jitter = 0.85f + 0.3f * (float)(h % 1000) / 1000.f;
    float powerScale = 3.f;                       // raider strength against the fight itself (tuned so a real garrison holds)
    if (const char* e = std::getenv("CS_RAID_POWER")) { const float v = (float)atof(e); if (v > 0.f) powerScale = v; }
    const float atk = (90.f + 62.f * (float)cleared) * jitter * powerScale;

    r.attackerIdx = (int)(h % 6);
    r.attacker = RaiderName(r.attackerIdx);

    // ---- the army they bring. A cavalryman is worth far more than an infantryman, so the mix is
    // spread by fighting weight rather than by head count: the raid's strength stays the same
    // whichever troops the raider happens to favour.
    static const int kRaiderKind[6] = { kInfantry, kArcher, kCavalry, kTemplar, kOnager, kTemplar };
    const int raiderLevel = std::clamp(1 + cleared / 2, 1, 10);
    int w[6] = {}; float wp = 0.f;
    for (int i = 0; i < 6; ++i) {
        w[i] = 1 + (int)(Mix(h + (unsigned)i * 131u) % 5u);
        wp += (float)w[i] * TroopPower(kRaiderKind[i], raiderLevel);
    }
    for (int i = 0; i < 6; ++i) r.army[i] = std::clamp((int)std::lround(atk * (float)w[i] / wp), 0, 60);

    // ---- the fight itself: their squads against the castle you actually own. The result is
    // whatever the battle produced - destruction, stars and the men you lost are all measured.
    int garrison[7];
    for (int i = 0; i < 7; ++i) garrison[i] = std::max(0, save.army[i]);
    garrison[5] = garrison[6] = 0;                // wiki: heroes cannot be used in defence
    garrison[1] += std::max(0, save.army[7]);     // crossbowmen stand with the archers
    garrison[4] += std::max(0, save.army[8]);     // the ram stands with the siege engines
    const int garrisonLevel = std::clamp((bldLevel[0] + bldLevel[1] + bldLevel[2]) / 3, 1, 10);
    DefenceBattle battle;
    battle.Init(castle, r.army, garrison, raiderLevel, garrisonLevel, seed);
    battle.RunToEnd(240.f);
    const DefOutcome o = battle.outcome();
    if (!o.valid) return RaidResult{};            // nothing worth raiding yet

    r.valid = true;
    r.percent = o.percent;
    r.held = o.percent < 50;
    r.stars = o.stars;
    r.troopsLost = o.troopsLost;
    r.seed = seed;
    for (int i = 0; i < 7; ++i) r.garrison[i] = garrison[i];
    r.wrecked = battle.wrecked();

    // ---- what walks away with them: a capped share of the stockpiles
    const float take = o.take;
    for (int i = 0; i < 3; ++i) r.lost[i] = (int)(save.resources[i] * take);
    r.gold = (int)(save.gold * take * 0.5f);
    return r;
}

const char* RaiderName(int idx) {
    static const char* names[] = { "Raider_Jax", "IronFist_Lars", "NightOwl_77", "VagueCrib69147", "Baron_Voss", "LadyMorgana" };
    const int n = (int)(sizeof(names) / sizeof(names[0]));
    if (idx < 0) idx = 0;
    return names[idx % n];
}

bool ApplyRaid(const RaidResult& r, const std::string& path) {
    if (!r.valid) return false;
    SaveData save;
    if (!LoadGame(save, path) || !save.exists) return false;
    for (int i = 0; i < 3; ++i) save.resources[i] = std::max(0.f, save.resources[i] - (float)r.lost[i]);
    save.gold = std::max(0, save.gold - r.gold);
    save.army[0] = std::max(0, save.army[0] - r.troopsLost);


    // keep the raid in the Defense Log, newest first
    SavedRaid rec;
    rec.when = (long long)std::time(nullptr);
    rec.percent = r.percent;
    rec.stars = r.stars;
    rec.held = r.held ? 1 : 0;
    for (int i = 0; i < 3; ++i) rec.lost[i] = r.lost[i];
    rec.gold = r.gold;
    rec.troopsLost = r.troopsLost;
    rec.attacker = r.attackerIdx;
    for (int i = 0; i < 6; ++i) rec.army[i] = r.army[i];
    rec.seed = r.seed;
    for (int i = 0; i < 7; ++i) rec.garrison[i] = r.garrison[i];
    save.raids.insert(save.raids.begin(), rec);
    if ((int)save.raids.size() > kMaxRaids) save.raids.resize(kMaxRaids);

    return SaveGame(save, path);
}

} // namespace cs
