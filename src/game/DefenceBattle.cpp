#include "DefenceBattle.h"

#include <algorithm>
#include <cmath>

#include "BuildingData.h"
#include "BuildingHp.h"
#include "TroopStats.h"

namespace cs {
namespace {

constexpr float kHpScale = 0.45f;      // real building HP -> raid pacing (same scale the attack scene uses)
constexpr float kWaveGap = 2.4f;       // seconds between raider waves
constexpr int   kWaveSize = 5;
constexpr float kSimDt = 1.f / 30.f;
constexpr float kMaxSeconds = 240.f;   // hard cap for the headless run
// A raid is scored at the end of the attack window, the way the real game times an attack:
// the raiders carry off whatever they have wrecked by then. That is what makes the result
// graded by how well the castle actually fought instead of all-or-nothing.
constexpr float kRaidSeconds = 90.f;

int KindForChar(char c) {
    switch (c) {
    case 'K': return kKeep;
    case 'B': return kBarracks;
    case 'A': return kArcheryRange;
    case 'S': return kStable;
    case 'C': return kCathedral;
    case 'M': return kMill;
    case 'F': return kFarm;
    case 'L': return kLumberyard;
    case 'Q': return kQuarry;
    case 'H': return kStorehouse;
    case 'T': return kArcherTower;
    case 'O': return kSilo;
    default: return -1;
    }
}

// Buildings with no wiki health table (walls, gates, well, guard house) still need to hold
// up for a moment, so they get a level-scaled stand-in.
float BldHp(char c, int level) {
    const int kind = KindForChar(c);
    if (kind >= 0) {
        const float v = SpecBuildingHp(kind, std::clamp(level, 1, 10));
        if (v > 0.f) return v * kHpScale;
    }
    const float lv = (float)std::clamp(level, 1, 10);
    switch (c) {
    case 'W': return 900.f * lv * kHpScale;
    case 'G': return 1100.f * lv * kHpScale;
    case 'Y': return 600.f * lv * kHpScale;
    case 'U': return 1000.f * lv * kHpScale;
    default: return 800.f * lv * kHpScale;
    }
}

int GarrisonKind(int slot) {                     // SaveData::army order (see VillageScene's troop bar)
    static const int k[9] = { kInfantry, kArcher, kCavalry, kTemplar, kOnager,
                              DefenceBattle::kHeroKind, DefenceBattle::kHeroKind, kCross, kRam };
    return k[std::clamp(slot, 0, 8)];
}

int RaiderKind(int slot) {
    static const int k[6] = { kInfantry, kArcher, kCavalry, kTemplar, kOnager, kTemplar };
    return k[std::clamp(slot, 0, 5)];
}

void UnitStats(int kind, int level, float& hp, float& dmg, float& range, float& speed, float& cd) {
    if (kind == DefenceBattle::kHeroKind) {
        hp = 2200.f + 260.f * (float)std::max(0, level - 1);
        dmg = 70.f; range = 1.0f; speed = 1.9f; cd = 0.8f;
        return;
    }
    // Carry: the wiki tables stop early (archer level 9, templar level 6) and the ram has no
    // health cell at 4 and 7. A defender at those levels used to be spawned with 0 hp.
    hp = SpecTroopHpCarry(kind, std::clamp(level, 1, 10));
    dmg = SpecTroopAtkCarry(kind, std::clamp(level, 1, 10));
    switch (kind) {
    case kArcher:  range = 2.6f; speed = 1.5f; cd = 1.6f; break;
    case kCross:   range = 2.5f; speed = 1.6f; cd = 1.6f; break;
    case kRam:     range = 0.9f; speed = 1.0f; cd = 2.0f; break;
    case kOnager:  range = 3.0f; speed = 1.0f; cd = 2.4f; break;
    case kCavalry: range = 0.9f; speed = 2.7f; cd = 1.0f; break;
    case kTemplar: range = 0.9f; speed = 1.6f; cd = 1.0f; break;
    default:       range = 0.9f; speed = 1.7f; cd = 1.0f; break;
    }
}

float Dist(float ax, float ay, float bx, float by) { return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

} // namespace

float DefenceBattle::Rnd() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return (float)((rng_ >> 8) & 0xFFFFFF) / 16777216.f;
}

void DefenceBattle::Init(const std::vector<DefBldIn>& castle, const int raiderArmy[6], const int garrison[9],
                         int raiderLevel, int garrisonLevel, unsigned seed) {
    units_.clear(); blds_.clear(); shots_.clear(); wrecked_.clear();
    for (int i = 0; i < 6; ++i) queue_[i] = 0;
    rng_ = seed | 1u;
    t_ = 0; spawnT_ = 0.5f; done_ = false;
    raiderLevel_ = std::clamp(raiderLevel, 1, 10);
    garrisonLevel_ = std::clamp(garrisonLevel, 1, 10);

    for (const DefBldIn& in : castle) {
        DefBld b;
        b.cell = in.cell; b.gx = in.gx; b.gy = in.gy; b.c = in.c;
        b.level = std::max(1, in.level);
        b.maxHp = b.hp = BldHp(in.c, b.level);
        b.counts = (in.c != 'W' && in.c != 'G');
        b.tower = (in.c == 'T');
        b.cd = Rnd() * 0.9f;
        blds_.push_back(b);
    }
    for (int i = 0; i < 6; ++i) queue_[i] = std::max(0, raiderArmy[i]);

    int keep = -1;
    for (int i = 0; i < (int)blds_.size(); ++i) if (blds_[i].c == 'K') { keep = i; break; }
    const float cx = keep >= 0 ? blds_[keep].gx + 0.5f : 4.f;
    const float cy = keep >= 0 ? blds_[keep].gy + 0.5f : 4.f;

    int budget = 44;                                  // the garrison you own, capped so a fight stays readable
    for (int slot = 0; slot < 9 && budget > 0; ++slot) {
        int n = std::min(std::max(0, garrison[slot]), budget);
        budget -= n;
        for (int k = 0; k < n; ++k) {
            const float a = Rnd() * 6.28318f, r = 0.6f + Rnd() * 1.8f;
            SpawnDefender(GarrisonKind(slot), cx + std::cos(a) * r, cy + std::sin(a) * r * 0.7f, garrisonLevel_);
        }
    }
    for (const DefBld& b : blds_)                    // guard houses put their patrols on the field
        if (b.c == 'U')
            for (int k = 0; k < 3; ++k) {
                const float a = Rnd() * 6.28318f;
                SpawnDefender(kInfantry, b.gx + 0.5f + std::cos(a) * 0.8f, b.gy + 0.5f + std::sin(a) * 0.8f, b.level);
            }
}

void DefenceBattle::SpawnDefender(int kind, float gx, float gy, int level) {
    DefUnit u;
    u.gx = u.homeX = gx; u.gy = u.homeY = gy;
    u.kind = kind; u.attacker = false; u.alive = true;
    UnitStats(kind, level, u.maxHp, u.dmg, u.range, u.speed, u.cd);
    u.hp = u.maxHp;
    u.phase = Rnd() * 6.28f;
    u.cd = Rnd() * u.cd;
    units_.push_back(u);
}

void DefenceBattle::SpawnWave(float dt) {
    int left = 0;
    for (int i = 0; i < 6; ++i) left += queue_[i];
    if (left <= 0) return;
    spawnT_ -= dt;
    if (spawnT_ > 0.f) return;
    spawnT_ = kWaveGap;
    int placed = 0;
    for (int slot = 0; slot < 6 && placed < kWaveSize; ++slot) {
        while (queue_[slot] > 0 && placed < kWaveSize) {
            --queue_[slot];
            ++placed;
            const int kind = RaiderKind(slot);
            DefUnit u;
            u.gx = 0.4f + Rnd() * 7.6f;
            u.gy = 9.4f + Rnd() * 0.9f;
            u.kind = kind; u.attacker = true; u.alive = true;
            UnitStats(kind, raiderLevel_, u.maxHp, u.dmg, u.range, u.speed, u.cd);
            u.hp = u.maxHp;
            u.phase = Rnd() * 6.28f;
            u.cd = Rnd() * u.cd;
            units_.push_back(u);
        }
    }
}

int DefenceBattle::PickBuilding(const DefUnit& u) const {
    int best = -1; float bd = 1e9f;
    for (int i = 0; i < (int)blds_.size(); ++i) {
        const DefBld& b = blds_[i];
        if (b.dead) continue;
        const float d = Dist(u.gx, u.gy, b.gx + 0.5f, b.gy + 0.5f);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

int DefenceBattle::NearestAttacker(float x, float y, float maxDist) const {
    int best = -1; float bd = maxDist;
    for (int i = 0; i < (int)units_.size(); ++i) {
        const DefUnit& u = units_[i];
        if (!u.alive || !u.attacker) continue;
        const float d = Dist(x, y, u.gx, u.gy);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

int DefenceBattle::NearestDefender(float x, float y, float maxDist) const {
    int best = -1; float bd = maxDist;
    for (int i = 0; i < (int)units_.size(); ++i) {
        const DefUnit& u = units_[i];
        if (!u.alive || u.attacker) continue;
        const float d = Dist(x, y, u.gx, u.gy);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void DefenceBattle::HurtBld(int i, float dmg) {
    if (i < 0 || i >= (int)blds_.size()) return;
    DefBld& b = blds_[i];
    if (b.dead) return;
    b.hp -= dmg;
    b.flash = 0.12f;
    if (b.hp <= 0.f) {
        b.hp = 0.f; b.dead = true; b.deadT = 0;
        wrecked_.push_back(b.cell);
    }
}

void DefenceBattle::UpdateRaiders(float dt) {
    for (auto& u : units_) {
        if (!u.alive || !u.attacker) continue;
        if (u.cd > 0) u.cd -= dt;
        // a defender in reach is fought first
        const int di = NearestDefender(u.gx, u.gy, std::max(u.range, 0.9f) + 0.5f);
        if (di >= 0) {
            if (u.cd <= 0) {
                u.cd = 1.f;
                DefUnit& d = units_[di];
                d.hp -= u.dmg;
                if (d.hp <= 0.f) { d.hp = 0.f; d.alive = false; d.deadT = 0; }
            }
            continue;
        }
        if (u.target < 0 || u.target >= (int)blds_.size() || blds_[u.target].dead) u.target = PickBuilding(u);
        if (u.target < 0) continue;
        const DefBld& b = blds_[u.target];
        const float tx = b.gx + 0.5f, ty = b.gy + 0.5f, d = Dist(u.gx, u.gy, tx, ty);
        const float stop = std::max(u.range, 0.9f) + 0.45f;
        if (d > stop) {
            u.gx += (tx - u.gx) / d * u.speed * dt;
            u.gy += (ty - u.gy) / d * u.speed * dt;
            u.phase += dt * 6.f;
        } else if (u.cd <= 0) {
            u.cd = std::max(0.6f, u.kind == kArcher ? 1.6f : (u.kind == kOnager ? 2.4f : 1.f));
            HurtBld(u.target, u.dmg);
        }
    }
}

void DefenceBattle::UpdateDefenders(float dt) {
    for (auto& u : units_) {
        if (!u.alive || u.attacker) continue;
        if (u.cd > 0) u.cd -= dt;
        const int ai = NearestAttacker(u.gx, u.gy, 7.f);
        if (ai < 0) {                                  // nothing to fight: walk back to the post
            const float d = Dist(u.gx, u.gy, u.homeX, u.homeY);
            if (d > 0.2f) { u.gx += (u.homeX - u.gx) / d * u.speed * 0.6f * dt; u.gy += (u.homeY - u.gy) / d * u.speed * 0.6f * dt; }
            continue;
        }
        DefUnit& a = units_[ai];
        const float d = Dist(u.gx, u.gy, a.gx, a.gy);
        const float stop = std::max(u.range, 0.9f) + 0.4f;
        if (d > stop) {
            u.gx += (a.gx - u.gx) / d * u.speed * dt;
            u.gy += (a.gy - u.gy) / d * u.speed * dt;
            u.phase += dt * 6.f;
        } else if (u.cd <= 0) {
            u.cd = std::max(0.6f, u.kind == kArcher ? 1.6f : (u.kind == kOnager ? 2.4f : 1.f));
            a.hp -= u.dmg;
            if (a.hp <= 0.f) { a.hp = 0.f; a.alive = false; a.deadT = 0; }
        }
    }
}

void DefenceBattle::UpdateTowers(float dt) {
    for (auto& b : blds_) {
        if (b.dead) continue;
        const bool keep = (b.c == 'K');
        if (!b.tower && !keep) continue;
        if (b.cd > 0) { b.cd -= dt; continue; }
        const float range = b.tower ? 4.6f : 3.6f;
        const float cx = b.gx + 0.5f, cy = b.gy + 0.5f;
        const int ti = NearestAttacker(cx, cy, range);
        if (ti < 0) continue;
        DefUnit& a = units_[ti];
        b.cd = b.tower ? std::max(0.55f, 1.15f - 0.03f * (float)b.level) : 1.6f;
        const float dmg = b.tower ? (40.f + 14.f * (float)b.level) : (30.f + 8.f * (float)b.level);
        a.hp -= dmg;
        if (a.hp <= 0.f) { a.hp = 0.f; a.alive = false; a.deadT = 0; }
        DefShot s;
        s.x0 = cx; s.y0 = cy; s.x1 = a.gx; s.y1 = a.gy;
        s.t = 0; s.dur = 0.18f; s.kind = b.tower ? 0 : 1;
        shots_.push_back(s);
    }
}

void DefenceBattle::UpdateShots(float dt) {
    for (auto& s : shots_) s.t += dt;
    shots_.erase(std::remove_if(shots_.begin(), shots_.end(), [](const DefShot& s) { return s.t >= s.dur; }), shots_.end());
}

void DefenceBattle::Step(float dt) {
    if (done_) return;
    t_ += dt;
    SpawnWave(dt);
    UpdateRaiders(dt);
    UpdateDefenders(dt);
    UpdateTowers(dt);
    UpdateShots(dt);
    for (auto& b : blds_) { if (b.flash > 0) b.flash -= dt; if (b.dead) b.deadT += dt; }
    for (auto& u : units_) if (!u.alive) u.deadT += dt;

    int alive = 0;
    for (const auto& u : units_) if (u.alive && u.attacker) ++alive;
    int queued = 0;
    for (int i = 0; i < 6; ++i) queued += queue_[i];
    int standing = 0;
    for (const auto& b : blds_) if (b.counts && !b.dead) ++standing;
    if (alive == 0 && queued == 0) done_ = true;
    else if (standing == 0) done_ = true;
    else if (t_ >= kRaidSeconds) done_ = true;   // the raiders pull back with what they have
}

void DefenceBattle::RunToEnd(float maxSeconds) {
    const float cap = std::min(maxSeconds, kMaxSeconds);
    int guard = (int)(cap / kSimDt) + 4;
    while (!done_ && t_ < cap && guard-- > 0) Step(kSimDt);
    done_ = true;
}

float DefenceBattle::percent() const {
    float total = 0.f, lost = 0.f;
    for (const DefBld& b : blds_) {
        if (!b.counts) continue;
        total += b.maxHp;
        lost += b.maxHp - std::max(0.f, b.hp);
    }
    return total > 0.f ? std::min(1.f, lost / total) : 0.f;
}

int DefenceBattle::stars() const {
    float total = 0.f, lost = 0.f;
    bool keepDown = false;
    for (const DefBld& b : blds_) {
        if (b.c == 'K' && b.dead) keepDown = true;
        if (!b.counts || b.c == 'K') continue;
        total += b.maxHp;
        lost += b.maxHp - std::max(0.f, b.hp);
    }
    const float noKeep = total > 0.f ? lost / total : 0.f;
    return (noKeep >= 0.50f ? 1 : 0) + (keepDown ? 1 : 0) + (percent() >= 0.999f ? 1 : 0);
}

int DefenceBattle::raidersLeft() const {
    int n = 0;
    for (const auto& u : units_) if (u.alive && u.attacker) ++n;
    for (int i = 0; i < 6; ++i) n += queue_[i];
    return n;
}

DefOutcome DefenceBattle::outcome() const {
    DefOutcome o;
    bool any = false;
    for (const DefBld& b : blds_) if (b.counts) { any = true; break; }
    if (!any) return o;
    o.valid = true;
    o.percent = (int)std::lround(percent() * 100.f);
    o.stars = stars();
    o.seconds = t_;
    for (const auto& u : units_) {
        if (!u.alive && u.attacker) ++o.raidersKilled;
        if (!u.alive && !u.attacker) ++o.troopsLost;
    }
    o.buildingsWrecked = (int)wrecked_.size();
    o.take = std::min(0.35f, 0.0045f * (float)o.percent);
    return o;
}

void CollectCastle(const SaveData& save, std::vector<DefBldIn>& out) {
    out.clear();
    const char* const* L = BaseLayoutRows();
    bool used[8][8] = {};
    int i = 0;
    for (int gy = 0; gy < 8; ++gy)
        for (int gx = 0; gx < 8; ++gx) {
            if (used[gy][gx]) continue;
            const char c = L[gy][gx];
            if (c == '.') continue;
            if (c == 'K') used[gy][gx + 1] = used[gy + 1][gx] = used[gy + 1][gx + 1] = true;
            DefBldIn b;
            b.cell = (int)out.size();
            b.c = c;
            b.gx = (float)gx; b.gy = (float)gy;
            b.level = 1;
            if (i < (int)save.buildings.size()) {
                const SavedBuilding& sb = save.buildings[i];
                b.gx = (float)sb.gx; b.gy = (float)sb.gy;
                b.level = std::max(1, sb.level);
            }
            out.push_back(b);
            ++i;
        }
    static const char kTypeChar[kSaveBuildTypes] = { 'B', 'A', 'S', 'C', 'M', 'F', 'L', 'Q', 'H', 'T' };
    for (; i < (int)save.buildings.size(); ++i) {
        const SavedBuilding& sb = save.buildings[i];
        if (sb.type < 0 || sb.type >= kSaveBuildTypes) continue;
        DefBldIn b;
        b.cell = (int)out.size();
        b.c = kTypeChar[sb.type];
        b.gx = (float)sb.gx; b.gy = (float)sb.gy;
        b.level = std::max(1, sb.level);
        out.push_back(b);
    }
}

} // namespace cs
