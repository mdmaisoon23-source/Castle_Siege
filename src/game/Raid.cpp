#include "Raid.h"
#include "TroopStats.h"
#include "BuildingData.h"

#include <algorithm>
#include <cmath>
#include <ctime>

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

    // ---- the defence: the garrison you own, plus your towers and your Keep
    int bldLevel[3] = { 1, 1, 1 };                // Barracks, Archery Range, Stable
    int towerLv = 0, keepLv = 0, towers = 0;
    for (const SavedBuilding& b : save.buildings) {
        if (b.type >= 0 && b.type <= 2) bldLevel[b.type] = std::max(bldLevel[b.type], b.level);
        if (b.type == 9) { ++towers; towerLv = std::max(towerLv, b.level); }   // Watch Tower
    }
    keepLv = std::max(1, 1 + cleared / 3);        // the Keep tracks the campaign you have cleared

    float def = 0.f;
    static const int kTroopKind[5] = { kInfantry, kInfantry, kCavalry, kTemplar, kOnager };
    for (int t = 0; t < 5; ++t) {
        const int lv = (t == 1) ? bldLevel[1] : bldLevel[0];
        def += (float)std::max(0, save.army[t]) * TroopPower(kTroopKind[t], lv);
    }
    def += (float)towers * (30.f + 9.f * (float)towerLv);
    def += 25.f * (float)keepLv;
    if (def <= 1.f) return r;                     // an empty castle is not raided, it is ignored

    // ---- the raider: grows with progress, with a little spread between raids
    const unsigned h = Mix(seed ^ (unsigned)(cleared * 7919 + 13));
    const float jitter = 0.85f + 0.3f * (float)(h % 1000) / 1000.f;
    const float atk = (90.f + 62.f * (float)cleared) * jitter;

    // The curve is deliberately steep: a thin garrison should get properly wrecked, a real
    // army with towers behind it should hold at a few percent.
    const float share = atk / (atk + def);
    int pct = (int)std::lround(100.f * std::pow(share, 1.6f));
    pct = std::clamp(pct, 3, 100);
    r.valid = true;
    r.percent = pct;
    r.held = pct < 50;
    r.stars = (pct >= 50 ? 1 : 0) + (pct >= 75 ? 1 : 0) + (pct >= 95 ? 1 : 0);

    // ---- what walks away with them: a capped share of the stockpiles
    const float take = std::min(0.35f, 0.0045f * (float)pct);
    for (int i = 0; i < 3; ++i) r.lost[i] = (int)(save.resources[i] * take);
    r.gold = (int)(save.gold * take * 0.5f);
    r.troopsLost = (int)((float)save.army[0] * (float)pct / 260.f);

    r.attackerIdx = (int)(h % 6);
    r.attacker = RaiderName(r.attackerIdx);

    // ---- what they brought: an army sized to their strength, spread over the troop types
    const int nTot = std::clamp((int)(atk / 5.f), 3, 80);
    int w[6] = {}; float wsum = 0.f;
    for (int i = 0; i < 6; ++i) { w[i] = 1 + (int)(Mix(h + (unsigned)i * 131u) % 5u); wsum += (float)w[i]; }
    for (int i = 0; i < 6; ++i) r.army[i] = (int)std::lround((float)nTot * (float)w[i] / wsum);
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
    save.raids.insert(save.raids.begin(), rec);
    if ((int)save.raids.size() > kMaxRaids) save.raids.resize(kMaxRaids);

    return SaveGame(save, path);
}

} // namespace cs
