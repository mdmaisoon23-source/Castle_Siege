#include <algorithm>
#include <ctime>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"
#include "ResearchData.h"
#include "BuildingHp.h"
#include "TroopStats.h"
#include "DefenceBattle.h"

namespace cs {
namespace {

using gfx::RGB;
using gfx::Mul;
using gfx::Alpha;
using gfx::LerpV;
using gfx::Hash01;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
constexpr float kPiHalf = 1.5707963f;

// Dense walled castle + full attack interface (deployable troop / hero bar, live battle, loot, stars, result).
// All art is original and procedural. Replace with sprites later; the game logic stays the same.
class VillageScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        // Which fight this scene is showing. Remembered here, not read from Game() inside
        // InitBattle: a campaign win clears Game().campaignLevel, and Replay must not silently
        // turn the fight into a skirmish on a different castle.
        fightLvl_ = Game().campaignLevel >= 0 ? Game().campaignLevel + 1 : 0;
        InitBattle(); s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Attack" }, true);
        if (std::getenv("CS_TEST_QUIT")) { started_ = true; confirmQuit_ = true; }   // debug: show the leave dialog
    }

    void Update(float dt, const InputState& in) override {
        mx_ = in.mouseX; my_ = in.mouseY;
        // The camera is pushed by where the pointer is, which is right for a mouse that always sits
        // somewhere. A finger is only there while it is touching: after a tap the last position stayed
        // put, so on a phone the battlefield kept sliding to that edge on its own. Once a touch has been
        // seen, the camera only moves while something is actually down.
        if (in.ptrCount > 0) touch_ = true;
        hold_ = in.mouseDown || in.ptrCount > 0;
        UpdateCamera(dt);
        if (sim_) SimTick();
        UpdateUi(in);
        float sdt = dt * (fast_ ? 2.f : 1.f);
        t_ += sdt;
        if (over_) endT_ += dt; else UpdateBattle(sdt, in);
        UpdateParticles(sdt);
        UpdateCivilians(sdt);
        pctDisp_ += (Pct() - pctDisp_) * std::min(1.f, dt * 6.f);
        if (sim_) SimReport(dt);
    }

    // ---------------------------------------------------------------- dev harness: auto-battle
    // CS_SIM_LEVEL=n runs one campaign castle headlessly: every squad is dropped at the south gate
    // in turn, hero abilities fire when they are ready, and the result line is printed when the
    // fight ends. CS_SIM_ARMY sets the army (7 counts), CS_SIM_TROOPLVL pins the troop level.
    // CS_SIM_STEPS in the application loop runs the fight faster than real time.
    void SimTick() {
        if (over_) return;
        if (deployCd_ > 0.f) { deployCd_ -= 1.f / 60.f; return; }
        for (int k = 0; k < kUT; ++k) {                       // next type that still has troops
            const int t = (simTypeI_ + k) % kUT;
            if (counts_[t] <= 0) continue;
            const Vec2 sp = simSpots_[(size_t)(simSpotI_++ % simSpots_.size())];
            simTypeI_ = t + 1;
            DeploySquad(t, sp.x, sp.y);
            return;
        }
        for (int h = 0; h < 2; ++h) {                          // army spent: spend the hero abilities
            if (heroId_[h] < 0 || heroCd_[h] > 0.f || heroCharges_[h] <= 0) continue;
            Unit& u = units_[(size_t)heroId_[h]];
            if (!u.alive) continue;
            if (UseAbility(kKing + h, u)) { heroCd_[h] = kAbilityCd; --heroCharges_[h]; }
            deployCd_ = 0.2f;
            return;
        }
    }

    void SimReport(float dt) {
        if (!over_) {
            if (t_ > 320.f) {
                static bool reported = false;
                if (!reported) {
                    reported = true;
                    printf("[sim] level=%d result=timeout pct=%.1f stars=%d\n", lvl_, Pct() * 100.f, Stars()); fflush(stdout);
                    if (!std::getenv("CS_SIM_HOLD")) std::exit(0);
                }
            }
            return;
        }
        if (endT_ < 1.2f) return;
        int sent[kUT] = {}, aliveT[kUT] = {};
        for (int i = 0; i < kUT; ++i) sent[i] = std::max(0, startCounts_[i] - counts_[i]);
        for (const Unit& u : units_) if (u.alive) ++aliveT[u.type];
        int alive = 0, defsAlive = 0;
        for (const Unit& u : units_) if (u.alive) ++alive;
        for (const Def& d : defs_) if (d.alive) ++defsAlive;
        printf("[sim] level=%d result=%s pct=%.1f stars=%d keep=%d clock=%.0f sent=%d alive=%d lost=%d defs_left=%d/%d"
               " sent_by_type=%d,%d,%d,%d,%d alive_by_type=%d,%d,%d,%d,%d\n",
               lvl_, Stars() > 0 ? "win" : "lose", Pct() * 100.f, Stars(), keepDead_ ? 1 : 0, 280.f - timeLeft_,
               [&] { int n = 0; for (int i = 0; i < kUT; ++i) n += sent[i]; return n; }(), alive,
               [&] { int n = 0; for (int i = 0; i < kUT; ++i) n += sent[i] - aliveT[i]; return n; }(),
               defsAlive, (int)defs_.size(),
               sent[0], sent[1], sent[2], sent[3], sent[4],
               aliveT[0], aliveT[1], aliveT[2], aliveT[3], aliveT[4]);
        fflush(stdout);
        // CS_SIM_HOLD keeps the game alive after the result line, so the harness can screenshot the
        // result overlay (the Replay and Home buttons) instead of the process vanishing first.
        if (std::getenv("CS_SIM_HOLD")) return;
        std::exit(0);
    }

    void PickSimSpots() {
        // Spread the army the way a player does: one landing point per column along the open ground
        // in front of the castle, so the squads attack across a front instead of stacking on one tile.
        simSpots_.clear();
        int minx = N, maxx = -1, maxy = -1;
        for (const Bld& b : blds_) {
            minx = std::min(minx, b.gx); maxx = std::max(maxx, b.gx); maxy = std::max(maxy, b.gy);
        }
        if (maxx < 0) { simSpots_.push_back({ N * 0.5f, N - 1.5f }); return; }
        std::vector<Vec2> col;
        for (int x = minx; x <= maxx; ++x)
            for (int d = 1; d <= 4; ++d) {
                const int y = maxy + d;
                if (y >= N) break;
                if (inside_[y][x]) continue;
                const char c = At(x, y);
                if (c != '.' && c != '+') continue;
                col.push_back({ x + 0.5f, y + 0.5f });
                break;
            }
        if (col.empty()) { simSpots_.push_back({ N * 0.5f, N - 1.5f }); return; }
        const int want = std::min<int>(10, (int)col.size());
        for (int i = 0; i < want; ++i) simSpots_.push_back(col[(size_t)((long)i * col.size() / want)]);
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        p.ox = kOX + camX_; p.oy = kOY + camY_; p.tw = kTW; p.th = kTH;

        DrawGround(p);
        items_.clear();
        for (int i = 0; i < (int)blds_.size(); ++i) {
            float d = blds_[i].gx + blds_[i].gy + (blds_[i].dead ? 0.3f : 1.f);
            items_.push_back({ d, [=, this, &p] { DrawBuilding(p, i); } });
        }
        for (auto& pr : props_) { auto q = pr; items_.push_back({ q.gx + q.gy + 1.f, [=, this, &p] { Prop(p, q.gx, q.gy, q.h); } }); }
        for (auto& tr : trees_) { auto q = tr; items_.push_back({ q.gx + q.gy, [=, this, &p] { Vec2 sp = p.S(q.gx, q.gy); Tree(p, sp.x, sp.y, q.seed); } }); }
        for (int i = 0; i < (int)traps_.size(); ++i) { auto q = traps_[i]; items_.push_back({ q.gx + q.gy - 0.25f, [=, this, &p] { DrawTrap(p, q); } }); }
        for (int i = 0; i < (int)civs_.size(); ++i) { const float d = civs_[i].x + civs_[i].y + 0.42f; items_.push_back({ d, [=, this, &p] { DrawCivil(p, i); } }); }
        for (int i = 0; i < (int)defs_.size(); ++i) {
            const Def& d = defs_[i];
            if (!d.alive && d.deadT > 1.2f) continue;
            items_.push_back({ d.x + d.y + 0.4f, [=, this, &p] { DrawDefender(p, i); } });
        }
        for (int i = 0; i < (int)units_.size(); ++i) {
            const Unit& u = units_[i];
            if (!u.alive && u.deadT > 1.2f) continue;
            items_.push_back({ u.x + u.y + 0.45f, [=, this, &p] { DrawUnit(p, i); } });
        }
        std::stable_sort(items_.begin(), items_.end(), [](const Item& a, const Item& b) { return a.depth < b.depth; });
        for (auto& it : items_) it.fn();

        DrawBars(p);
        DrawProjectiles(p);
        DrawParticles(p);
        DrawCursor(p);
        DrawDeployPreview(p);
        DrawFocus(p);
        DrawHud(p);
        DrawTroopBar(p);
        if (over_) DrawResult(p);
        DrawNoTroops(p);
        DrawConfirmQuit(p);
    }

    void DrawConfirmQuit(gfx::Painter& p) {
        if (!confirmQuit_) return;
        p.Fill(0, 0, kCanvasW, kCanvasH, RGB(0.f, 0.f, 0.f, 0.6f));
        p.Bevel(360, 250, 560, 230, RGB(0.55f, 0.50f, 0.40f));
        p.Fill(374, 264, 532, 202, RGB(0.15f, 0.13f, 0.11f));
        gfx::DrawTextCentered(p, 640, 286, 32, "Leave the battle?", RGB(1.f, 0.85f, 0.45f));
        gfx::DrawTextCentered(p, 640, 330, 21, "The troops you have deployed stay lost,", RGB(0.95f, 0.92f, 0.84f));
        gfx::DrawTextCentered(p, 640, 358, 21, "and the raid ends here.", RGB(0.95f, 0.92f, 0.84f));
        p.Bevel(stayRect_.x, stayRect_.y, stayRect_.w, stayRect_.h, stayHot_ ? RGB(0.30f, 0.78f, 0.30f) : RGB(0.20f, 0.62f, 0.22f));
        gfx::DrawTextCentered(p, stayRect_.x + stayRect_.w / 2, stayRect_.y + 19, 20, "KEEP FIGHTING", RGB(1, 1, 1));
        p.Bevel(leaveRect_.x, leaveRect_.y, leaveRect_.w, leaveRect_.h, leaveHot_ ? RGB(0.80f, 0.34f, 0.28f) : RGB(0.62f, 0.22f, 0.18f));
        gfx::DrawTextCentered(p, leaveRect_.x + leaveRect_.w / 2, leaveRect_.y + 16, 24, "LEAVE", RGB(1, 1, 1));
    }

    // An empty army used to drop you onto a battlefield with nothing to deploy. Say so, and
    // offer the way to fix it, instead of leaving the screen doing nothing.
    void DrawNoTroops(gfx::Painter& p) {
        if (!noTroops_) return;
        p.Fill(0, 0, kCanvasW, kCanvasH, RGB(0.f, 0.f, 0.f, 0.62f));
        p.Bevel(320, 180, 640, 360, RGB(0.55f, 0.50f, 0.40f));
        p.Fill(334, 194, 612, 332, RGB(0.15f, 0.13f, 0.11f));
        gfx::DrawTextCentered(p, 640, 226, 34, "NO TROOPS IN YOUR ARMY", RGB(1.f, 0.85f, 0.45f));
        gfx::DrawTextCentered(p, 640, 290, 24, "You cannot attack without troops.", RGB(0.95f, 0.92f, 0.84f));
        gfx::DrawTextCentered(p, 640, 326, 22, "Train them on the Army page, then load", RGB(0.95f, 0.92f, 0.84f));
        gfx::DrawTextCentered(p, 640, 356, 22, "them here and pick your target.", RGB(0.95f, 0.92f, 0.84f));
        for (int i = 0; i < 2; ++i) {
            const Rect r = i ? backR2_ : trainR_;
            const bool hot = Hit(r, mx_, my_);
            p.Bevel(r.x, r.y, r.w, r.h, i ? RGB(0.55f, 0.56f, 0.62f) : RGB(hot ? 0.30f : 0.20f, hot ? 0.78f : 0.62f, hot ? 0.30f : 0.22f));
            gfx::DrawTextCentered(p, r.x + r.w / 2, r.y + 16, 24, i ? "BACK TO CASTLE" : "TRAIN TROOPS", RGB(1, 1, 1));
        }
    }

private:
    // ============================================================ data
    struct Item { float depth; std::function<void()> fn; };
    struct Prp { float gx, gy, h; };
    struct Tre { float gx, gy, seed; };

    // Order is also the save order, so new types are appended: old saves keep their meaning.
    enum UT { kSword, kArcher, kKnight, kGiant, kCata, kKing, kMage, kCross, kRam, kUT };
    static const int kCav = kKnight;            // the stat table's "Cavalry" sits at kKnight
    struct UStat { const char* name; float hp, dmg, range, speed, cd; int count; bool hero, prefDef; };
    static const UStat& St(int t) {
        // HP/per-hit damage from docs/spec/troops.md level 1 (King/Sultan stay ESTIMATE heroes).
        // cd = attack / DPS so the sustained damage matches the spec's DPS column.
        static const UStat s[kUT] = {
            { "Infantry", 380,  10, 0.9f, 1.7f, 1.00f, 24, false, true  },   // wiki: preferred target is towers and siege
            { "Archer",   200,  30, 3.4f, 1.6f, 2.00f, 16, false, true  },   // wiki: preferred target is towers and siege
            { "Cavalry", 1200, 150, 0.9f, 2.8f, 1.00f,  8, false, false },
            { "Templar", 1750,  83, 0.9f, 1.0f, 1.00f,  4, false, false },   // wiki: preferred target "any"
            { "Catapult",2400, 280, 6.0f, 0.8f, 3.04f,  3, false, false },
            { "King",    1100,  46, 1.0f, 1.8f, 0.70f,  1, true,  false },
            { "Sultan",    650,  60, 4.2f, 1.6f, 1.10f,  1, true,  false },
            // Wiki (read Dec 19): 140 hp / 7 damage / range 2.5 / squad 8 / prefers towers.
            { "Crossbow", 140,   7, 2.5f, 1.7f, 1.00f, 20, false, true  },
            // Wiki: 7,440 hp / 225 damage / squad 1 / prefers gates / slow.
            { "Battering Ram", 7440, 225, 0.9f, 0.55f, 1.00f, 3, false, true },
        };
        return s[t];
    }
    struct Unit { int type = 0; float x = 0, y = 0, hp = 1, maxHp = 1, dmg = 10, cd = 0, phase = 0, rage = 0, atk = 0, retarget = 0, deadT = 0, aimX = 1;
                  int target = -1; bool alive = true, flip = false; bool ordered = false; float dmgMul = 1.f; float speedMul = 1.f; };
    struct Def  { float x = 0, y = 0, hp = 80, maxHp = 80, cd = 0, phase = 0, wx = 0, wy = 0, rx = 0, ry = 0, deadT = 0; bool alive = true, flip = false, routing = false; };
    struct Bld  { char c = '.'; int gx = 0, gy = 0, lvl = 3; float hp = 1, maxHp = 1, top = 30, cd = 0, aim = 0, flash = 0, deadT = 0; int def = 0; bool dead = false; };
    struct Proj { float x0, y0, z0, x1, y1, t = 0, dur = 1, delay = 0, arc = 0, dmg = 0, aoe = 0; int kind = 0, tb = -1, tu = -1; bool fromDef = false; };
    struct Part { float x, y, z, vx, vy, vz, life, maxLife, size; Color col; int kind; };
    struct Trap { float gx = 0, gy = 0; bool armed = true; };
    // Village life: peasants walking the courtyard and sheep by the farms. Decoration only -
    // they never fight and cannot be targeted.
    struct Civil { float x = 0, y = 0, tx = 0, ty = 0, phase = 0, speed = 0.5f, pause = 0, seed = 0; int kind = 0; bool flip = false; };

    static bool Hit(const Rect& r, const InputState& in) {
        return in.mouseX >= r.x && in.mouseX <= r.x + r.w && in.mouseY >= r.y && in.mouseY <= r.y + r.h;
    }
    static bool Hit(const Rect& r, float x, float y) {
        return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
    }
    static float Dist(float ax, float ay, float bx, float by) { return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

    // ============================================================ layout
    static constexpr int   N = 14;
    static constexpr float kTW = 80.f, kTH = 42.f, kOX = 640.f, kOY = 75.f;
    static constexpr float kS = kTW / 92.f;                 // art scale (art was authored for 92px tiles)
    static constexpr float kHpScale = 0.45f;                // real building HP -> battle pacing (see BInfo)
    static float Z(float h) { return h * kS; }

    // W wall  T tower  G gate  K keep  C cathedral  R barracks  E stables  H house  S smithy  M windmill
    // F farm  Q quarry/storage  A ballista  X market  L lumber  D vault  k cannon  B watch tower  + road
    // ---- per-level village layouts --------------------------------------
    // Level 0 (a random skirmish) keeps the hand-authored castle in kBase. Each campaign level
    // generates its own walled castle: the footprint, the building roster and the toughness all
    // grow with the level, so no two campaign levels fight the same village.
    char lay_[N][N + 1] = {};
    const char* layRows_[N] = {};
    float hpScale_ = 1.f;          // per-level building toughness
    int   lvl_ = 0;                // 0 = random skirmish, 1..10 = campaign level
    int   fightLvl_ = 0;           // the level this scene was entered for; Replay rebuilds this one

    const char* const* Layout() const { return layRows_; }
    char At(int x, int y) const { return (x < 0 || y < 0 || x >= N || y >= N) ? '.' : lay_[y][x]; }

    void BuildLayout(int lvl) {
        static const char* kBase[N] = {
            "..............",
            ".....TGWT.....",
            ".....W+HW.....",
            ".....W+ATWGWT.",
            ".TWGWT++HHCEW.",
            ".W++HHR+HHLXW.",
            ".WH++++K++++W.",
            ".W++++++++++G.",
            ".TWWT+HH+FFQW.",
            "....W+HH+MFFW.",
            "....WHHE+AHQW.",
            "....WkHH+HDkW.",
            "....TWWWGWWWT.",
            "..............",
        };
        lvl_ = (lvl >= 1 && lvl <= 10) ? lvl : 0;
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) lay_[y][x] = lvl_ ? '.' : kBase[y][x];
            lay_[y][N] = 0;
            layRows_[y] = lay_[y];
        }
        if (std::getenv("CS_SHOWCASE")) {   // dev harness: one of every defense on flat ground, for scale/depth checks
            lvl_ = 1; hpScale_ = 1.f;
            for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) lay_[y][x] = '.';
            static const char* kShow[2] = { "TtAkZOUYVOPp", "RKHCM" };
            for (int r = 0; r < 2; ++r)
                for (int i = 0; kShow[r][i]; ++i) lay_[4 + r * 4][1 + i] = kShow[r][i];
            return;
        }
        if (!lvl_) { hpScale_ = 1.f; return; }

        // Levels 1-4 are hand-authored so the early campaign reads like a designed castle
        // (one gate, a courtyard, the Keep at the centre). Levels 5-10 still come from the
        // per-level generator below.
        static const char* kHand[10][N] = {
        {   // level 1
            "..............",
            "..............",
            "..............",
            "...WWWWWWW....",
            "...W..K..W....",
            "...W.....W....",
            "...WH.F..W....",
            "...W...T.W....",
            "...WWWGWWW....",
            "..............",
            "..............",
            "..............",
            "..............",
            ".............."
        },
        {   // level 2
            "..............",
            "..............",
            "...WWWWWWW....",
            "...W..K..W....",
            "...W.....W....",
            "...WHH+.FW....",
            "...W..+..W....",
            "...WT.+..W....",
            "...W.....W....",
            "...WWWGWWW....",
            "..............",
            "..............",
            "..............",
            ".............."
        },
        {   // level 3
            "..............",
            "..WWWWWWWWW...",
            "..W.......W...",
            "..W..K....W...",
            "..W...++..W...",
            "..W..++++.W...",
            "..WH.+F.+HW...",
            "..W..+.M..W...",
            "..W...R...W...",
            "..W.......W...",
            "..WWWWGWWWW...",
            "..............",
            "..............",
            ".............."
        },
        {   // level 4
            "..............",
            "..WWWWWWWWWW..",
            "..W........W..",
            "..W...K....W..",
            "..W.T.++...W..",
            "..W...++...W..",
            "..W.H.++H..W..",
            "..W..++++..W..",
            "..W.F.++F..W..",
            "..W...++...W..",
            "..W.A.++...W..",
            "..WWWWGWWWWW..",
            "..............",
            ".............."
        },
        {   // level 5
            "..............",
            "..WWWWWWWWWW..",
            "..WHT.+..H.W..",
            "..W...+..P.W..",
            "..W.C.+.R..W..",
            "..W...K....W..",
            "..W++++++T+W..",
            "..WE..+....W..",
            "..W...+.M..W..",
            "..WZF.A..F.W..",
            "..W...+....W..",
            "..WWWWGWWWWW..",
            "..............",
            ".............."
        },
        {   // level 6
            "..............",
            ".WWWWWWWWWWWW.",
            ".WTL.k+.BZ.TW.",
            ".WH...+...H.W.",
            ".W..C.+.R...W.",
            ".W....K.....W.",
            ".W++++++++++W.",
            ".W....+.....W.",
            ".W.EP.+A.M..W.",
            ".WH..F+.F..TW.",
            ".W....+.....W.",
            ".WWWWWGWWWWWW.",
            "..............",
            ".............."
        },
        {   // level 7
            "..............",
            ".WWWWWWWWWWWW.",
            ".WL..F+...QTW.",
            ".W....+.....W.",
            ".WH.C.+.R.P.W.",
            ".W....+....DW.",
            ".W+t++K+++++W.",
            ".GT.U.+..BH.W.",
            ".W....+.A...W.",
            ".WZE..+..M.OW.",
            ".W..H.+.H...W.",
            ".WF...T....FW.",
            ".WWWWWGWWWWWW.",
            ".............."
        },
        {   // level 8
            "..............",
            ".WWWWWWWWWWWW.",
            ".WL..F+.ZFQ.W.",
            ".W....+.....W.",
            ".GT.C.+.R..TW.",
            ".W....+.....W.",
            ".WHT++K++THOW.",
            ".W..P.+.....W.",
            ".W...A+.B.PAW.",
            ".W.E..+..M..W.",
            ".WZ.H.+.HV.DW.",
            ".W.FU.t...F.W.",
            ".WWWWWGWWWWWW.",
            ".............."
        },
        {   // level 9
            "..............",
            ".WWWWWWWWWWWW.",
            ".WL.F.T.FYQAW.",
            ".W....+.....W.",
            ".WH.C.+.R.H.W.",
            ".W....+....UW.",
            ".GZT++K++T++G.",
            ".W..P.+.P.p.W.",
            ".WT...+B..OTW.",
            ".W.E.A+..M..W.",
            ".WV...+..Z.DW.",
            ".W.HUFtF.H..W.",
            ".WWWWWGWWWWWW.",
            ".............."
        },
        {   // level 10
            "..............",
            ".WWWWWWWWWWWW.",
            ".WL.F.T.FYQAW.",
            ".W.p..+..p..W.",
            ".WH.C.+.R.H.W.",
            ".W....+....ZW.",
            ".GZT++K++T+UG.",
            ".W..P.+.PAP.W.",
            ".WTO..+B..OTW.",
            ".WTE.A+..M..W.",
            ".WV...+.VZ.DW.",
            ".W.HUFtF.H..W.",
            ".WWWWWGWWWWWW.",
            ".............."
        }
        };
        if (lvl_ >= 1 && lvl_ <= 10) {
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) lay_[y][x] = kHand[lvl_ - 1][y][x];
            hpScale_ = 1.f + 0.09f * (float)(lvl_ - 1);
            return;
        }

        auto h = [&](int k) { return Hash01(lvl_ * 977 + k * 37); };

        // walled footprint: grows wider at level 4/7 and taller at level 5/8
        int x0 = 1 + (lvl_ % 2), y0 = 1 + ((lvl_ / 2) % 2);
        int w = 8 + (lvl_ >= 4 ? 1 : 0) + (lvl_ >= 7 ? 1 : 0);
        int hh = 7 + (lvl_ >= 5 ? 1 : 0) + (lvl_ >= 8 ? 1 : 0);
        if (x0 + w > N - 2) w = N - 2 - x0;
        if (y0 + hh > N - 2) hh = N - 2 - y0;
        const int x1 = x0 + w - 1, y1 = y0 + hh - 1;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const bool edge = (x == x0 || x == x1 || y == y0 || y == y1);
                lay_[y][x] = edge ? 'W' : (Hash01(x * 53 + y * 17 + lvl_ * 131) > 0.93f ? '.' : '+');
            }
        lay_[y1][x0 + 1 + (int)(h(3) * (w - 2))] = 'G';                  // south gate, faces the deploy ground
        if (lvl_ >= 3) lay_[y0 + 1 + (int)(h(5) * (hh - 2))][x0] = 'G';   // west gate opens at level 3
        if (lvl_ >= 6) lay_[y0 + 1 + (int)(h(7) * (hh - 2))][x1] = 'G';   // east gate opens at level 6

        auto put = [&](char c, int px, int py) {
            if (px <= x0 || px >= x1 || py <= y0 || py >= y1) return false;
            if (lay_[py][px] != '+') return false;
            lay_[py][px] = c; return true;
        };
        auto scatter = [&](char c, int count) {
            for (int k = 0; k < 240 && count > 0; ++k) {
                const int px = x0 + 1 + (int)(h(k * 2 + 11) * (w - 2));
                const int py = y0 + 1 + (int)(h(k * 2 + 12) * (hh - 2));
                if (put(c, px, py)) --count;
            }
        };
        const int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        if (!put('K', cx, cy)) put('K', cx, cy + 1);                     // the Keep sits in the middle
        put('T', x0 + 1, y0 + 1); put('T', x1 - 1, y0 + 1);
        put('T', x0 + 1, y1 - 1);
        if (lvl_ >= 4) put('T', x1 - 1, y1 - 1);
        put('C', cx - 1, cy - 1); put('R', cx + 1, cy + 1);
        scatter('H', 2 + lvl_ / 2);        // houses
        scatter('F', 1 + lvl_ / 3);        // farms
        scatter('M', 1 + lvl_ / 5);        // windmills
        if (lvl_ >= 2) { scatter('L', 1); scatter('Q', 1); }
        if (lvl_ >= 3) { scatter('E', 1); scatter('A', 1); }
        if (lvl_ >= 4) { scatter('D', 1); scatter('X', 1); }
        if (lvl_ >= 5) { scatter('k', 1); scatter('B', 1); }
        if (lvl_ >= 6) { scatter('S', 1); scatter('t', 1); }
        if (lvl_ >= 7) { scatter('T', 2); scatter('B', 1); }
        if (lvl_ >= 9) { scatter('A', 1); scatter('k', 1); }
        if (lvl_ >= 4) scatter('Z', 1);    // flame tower
        if (lvl_ >= 5) scatter('P', 1);    // guard house + patrols
        if (lvl_ >= 6) scatter('U', 1);    // musket tower
        if (lvl_ >= 7) scatter('O', 1);    // catapult emplacement
        if (lvl_ >= 8) { scatter('Z', 1); scatter('O', 1); }
        if (lvl_ >= 9) { scatter('U', 1); scatter('P', 1); }
        if (lvl_ >= 5) scatter('p', 1);    // patrol point
        if (lvl_ >= 6) scatter('Y', 1);    // crossbow tower
        if (lvl_ >= 8) scatter('V', 1);    // trebuchet
        hpScale_ = 1.f + 0.09f * (float)(lvl_ - 1);                      // level 10 castles are ~1.8x tougher
    }

    static bool WallLike(char c) { return c == 'W' || c == 'T' || c == 't' || c == 'G'; }

    // Which wiki building a layout letter stands for (so its health can come from the spec table).
    static int BldKindFor(char c) {
        switch (c) {
        case 'K': return cs::kKeep;      case 'R': return cs::kBarracks;
        case 'C': return cs::kCathedral; case 'M': return cs::kMill;
        case 'F': return cs::kFarm;      case 'L': return cs::kLumberyard;
        case 'Q': return cs::kQuarry;    case 'D': return cs::kStorehouse;
        case 'E': return cs::kStable;    case 'B': case 'T': case 't': return cs::kArcherTower;
        default: return -1;
        }
    }

    // Campaign level N fields buildings at level N; the Keep and the archer towers run a level ahead.
    static int BldLevelFor(char c, int campaign) {
        if (campaign <= 0) return 3;                       // the skirmish keeps the old level-3 baseline
        int lv = campaign;
        if (c == 'K' || c == 'T' || c == 't' || c == 'B') lv += 1;
        return std::min(10, std::max(1, lv));
    }

    static bool BInfo(char c, float& hp, float& top, int& def) {
        // Health base = docs/spec/buildings.md level 3 (representative mid-game; the battle
        // layout has no per-building levels). Mapping: T/t/B = Archer Tower, K = Keep,
        // C = Cathedral, R = Barracks, E = Stable, M = Mill, F = Farm, Q = Quarry,
        // L = Lumberyard, D = Storehouse. kHpScale (0.15) plus the existing 1.35 battle
        // multiplier keeps the castle's total HP near the old pacing while preserving the
        // real relative toughness (Archer Tower L3 5,250 -> ~1,063 effective HP).
        def = 0;
        switch (c) {
        case 'W': hp = 180; top = 26; return true;
        case 'T': hp = 5250 * kHpScale; top = 100; def = 1; return true;
        case 't': hp = 5250 * kHpScale; top = 70; def = 1; return true;
        case 'G': hp = 520; top = 48; return true;
        case 'K': hp = 14500 * kHpScale; top = 130; return true;
        case 'C': hp = 4590 * kHpScale; top = 105; return true;
        case 'R': hp = 2112 * kHpScale; top = 60; return true;
        case 'E': hp = 4025 * kHpScale; top = 46; return true;
        case 'H': hp = 260; top = 52; return true;
        case 'S': hp = 420; top = 56; return true;
        case 'M': hp = 1750 * kHpScale; top = 78; return true;
        case 'F': hp = 1750 * kHpScale; top = 22; return true;
        case 'Q': hp = 2650 * kHpScale; top = 32; return true;
        case 'A': hp = 460; top = 70; def = 3; return true;
        case 'X': hp = 340; top = 40; return true;
        case 'L': hp = 2425 * kHpScale; top = 38; return true;
        case 'D': hp = 3360 * kHpScale; top = 42; return true;
        case 'k': hp = 500; top = 34; def = 2; return true;
        case 'B': hp = 5250 * kHpScale; top = 84; def = 1; return true;
        case 'Z': hp = 5250 * kHpScale; top = 96; def = 4; return true;    // flame tower
        case 'U': hp = 5250 * kHpScale; top = 118; def = 5; return true;   // musket tower
        case 'O': hp = 2650 * kHpScale; top = 34; def = 6; return true;    // catapult emplacement
        case 'P': hp = 3360 * kHpScale; top = 44; def = 0; return true;    // guard house (spawns guards)
        case 'Y': hp = 5250 * kHpScale; top = 92; def = 7; return true;    // crossbow tower
        case 'V': hp = 4000 * kHpScale; top = 56; def = 8; return true;    // trebuchet
        case 'p': hp = 2600 * kHpScale; top = 30; def = 0; return true;    // patrol point (spawns guards)
        default: return false;
        }
    }

    Color stoneTop() const { return RGB(0.95f, 0.95f, 0.98f); }
    Color stoneL()   const { return RGB(0.86f, 0.80f, 0.68f); }
    Color stoneR()   const { return RGB(0.63f, 0.57f, 0.47f); }
    Color mortar()   const { return RGB(0.34f, 0.30f, 0.24f, 0.55f); }

    // ============================================================ setup / reset
    void InitBattle() {
        blds_.clear(); units_.clear(); defs_.clear(); projs_.clear(); parts_.clear();
        trees_.clear(); props_.clear(); roads_.clear(); walk_.clear(); traps_.clear(); civs_.clear();
        BuildLayout(fightLvl_);
        rng_ = lvl_ ? 987654u + (unsigned)lvl_ * 137u : 987654u;
        const char* const* L = Layout();

        // flood fill from the border: whatever it cannot reach is "inside the walls"
        bool out[N][N] = {};
        std::vector<std::pair<int, int>> st;
        for (int i = 0; i < N; ++i) { st.push_back({ i, 0 }); st.push_back({ i, N - 1 }); st.push_back({ 0, i }); st.push_back({ N - 1, i }); }
        while (!st.empty()) {
            auto [x, y] = st.back(); st.pop_back();
            if (x < 0 || y < 0 || x >= N || y >= N || out[y][x] || WallLike(L[y][x])) continue;
            out[y][x] = true;
            st.push_back({ x + 1, y }); st.push_back({ x - 1, y }); st.push_back({ x, y + 1 }); st.push_back({ x, y - 1 });
        }
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                char c = L[y][x];
                inside_[y][x] = !out[y][x] && !WallLike(c);
                Bld b; b.c = c; b.gx = x; b.gy = y;
                if (BInfo(c, b.hp, b.top, b.def)) {
                    b.lvl = BldLevelFor(c, lvl_);
                    const int kind = BldKindFor(c);
                    const float shp = kind >= 0 ? cs::SpecBuildingHp(kind, b.lvl) : 0.f;
                    if (shp > 0.f) b.hp = shp * kHpScale;   // real wiki health for this building at its level
                    else b.hp *= 1.35f * hpScale_;          // walls, gates, houses, defenses: no wiki table
                    b.maxHp = b.hp; b.cd = Hash01(x * 9 + y) * 1.f;
                    blds_.push_back(b);
                } else if (inside_[y][x]) {
                    if (c == '+') roads_.push_back({ x + 0.5f, y + 0.5f });
                    else if (Hash01(x * 31 + y * 17) > 0.2f) props_.push_back({ (float)x, (float)y, Hash01(x * 13 + y * 5) });
                    walk_.push_back({ x + 0.5f, y + 0.5f });   // defenders and villagers can stand here
                }
            }
        if (std::getenv("CS_DEBUG_BATTLE")) {                 // dev: what every building type is worth in this battle
            bool seen[128] = {};
            for (const Bld& b : blds_) {
                if (seen[(int)(unsigned char)b.c]) continue;
                seen[(int)(unsigned char)b.c] = true;
                fprintf(stderr, "[bld] %c lv %d hp %.0f\n", b.c, b.lvl, b.maxHp);
            }
            int counted = 0;
            for (const Bld& b : blds_) if (CountsForPct(b.c)) ++counted;
            fprintf(stderr, "[pct] %d of %d buildings count toward destruction (walls and gates excluded)\n",
                    counted, (int)blds_.size());
        }
        // trees on the open land around the castle
        for (int i = 0; i < 400 && (int)trees_.size() < 34; ++i) {
            float gx = -7.f + Hash01(i * 5 + 1) * 28.f, gy = -7.f + Hash01(i * 5 + 2) * 28.f;
            if (gx > -1.f && gx < N + 1.f && gy > -1.f && gy < N + 1.f) continue;
            Vec2 sp = { kOX + camX_ + (gx - gy) * kTW / 2, kOY + camY_ + (gx + gy) * kTH / 2 };
            if (sp.x < 30 || sp.x > kCanvasW - 30 || sp.y < 190 || sp.y > 560) continue;
            if ((sp.x < 290 && sp.y < 330) || (sp.x > 990 && sp.y < 330)) continue;
            trees_.push_back({ gx, gy, (float)i });
        }
        // Defenders. Measured with the CS_SIM harness (docs/progress.md): at the old 80 hp / 7 damage
        // a garrison man died to the first cavalry swing and never landed a blow, so levels 1-9 cost
        // the attacker nothing. A garrison man now stands up to a few hits and the towers get a
        // per-level damage multiplier, so a late castle actually costs an army.
        // Late-game hardening. Measured Dec 19: once the crossbowman (preferred target: towers) was in
        // the army, a 38-unit troop-level-3 army 3-starred 8-10, so the last third cost nothing. This
        // scales the garrison's health and the towers' damage from level 6 up (1.15x at 6 rising to
        // 1.75x at 10) and adds garrison men from 8 up (4 a level), and nothing below 6 moves: levels
        // 1-5 keep exactly the curve they were measured with. Final numbers in docs/progress.md.
        // CS_LATE_SLOPE and CS_LATE_EXTRA override the two levers for tuning runs.
        float lateSlope = 0.15f;
        if (const char* e = std::getenv("CS_LATE_SLOPE")) { const float v = (float)std::atof(e); if (v >= 0.f) lateSlope = v; }
        const float lateHard = (lvl_ >= 6) ? 1.f + lateSlope * (float)(lvl_ - 5) : 1.f;
        defPow_ = (lvl_ ? 1.f + 0.07f * (float)(lvl_ - 1) : 1.f) * lateHard;   // towers
        float extraDef = 4.f;                      // extra garrison men per level from 8 up
        if (const char* e = std::getenv("CS_LATE_EXTRA")) { const float v = (float)std::atof(e); if (v >= 0.f) extraDef = v; }
        const int nDef = (lvl_ ? 6 + lvl_ * 2 : 10) + (lvl_ >= 8 ? (int)(extraDef * (float)(lvl_ - 7)) : 0);
        const float defHp = (lvl_ ? 220.f + 90.f * (float)(lvl_ - 1) : 200.f) * lateHard;
        for (int i = 0; i < nDef && !walk_.empty(); ++i) {
            Def d; Vec2 r = walk_[(size_t)(Rnd() * walk_.size()) % walk_.size()];
            d.x = d.wx = r.x; d.y = d.wy = r.y; d.phase = Rnd() * 6; d.hp = d.maxHp = defHp;
            defs_.push_back(d);
        }
        int guardHouses = 0;                               // guard houses / patrol points put troops on the field
        for (const Bld& b : blds_) { if (b.c == 'P') guardHouses += 3; else if (b.c == 'p') guardHouses += 2; }
        for (int i = 0; i < guardHouses && !walk_.empty(); ++i) {
            Def d; Vec2 r = walk_[(size_t)(Rnd() * walk_.size()) % walk_.size()];
            d.x = d.wx = r.x; d.y = d.wy = r.y; d.phase = Rnd() * 6; d.hp = d.maxHp = defHp * 1.6f;
            defs_.push_back(d);
        }
        for (int k = 0, placed = 0; lvl_ && k < 240 && placed < 2 + lvl_ / 2; ++k) {   // hidden traps inside the walls
            int tx = 1 + (int)(Hash01(lvl_ * 31 + k * 7) * (N - 2));
            int ty = 1 + (int)(Hash01(lvl_ * 17 + k * 11) * (N - 2));
            if (!inside_[ty][tx]) continue;
            { const char tc = At(tx, ty); if (tc != '+' && tc != '.') continue; }
            traps_.push_back({ tx + 0.5f, ty + 0.5f, true });
            ++placed;
        }
        // village life: peasants on the courtyard roads, sheep grazing by the farms
        for (int k = 0, placed = 0; k < 400 && placed < (lvl_ ? 3 + lvl_ : 5) && !walk_.empty(); ++k) {
            Vec2 r = walk_[(size_t)(Rnd() * walk_.size()) % walk_.size()];
            Civil c; c.x = c.tx = r.x; c.y = c.ty = r.y;
            c.phase = Rnd() * 6.2f; c.speed = 0.42f + Rnd() * 0.22f; c.seed = Rnd(); c.pause = Rnd() * 2.f;
            civs_.push_back(c); ++placed;
        }
        for (const Bld& b : blds_) {                       // a sheep or two by each farm
            if (b.c != 'F' || Hash01(b.gx * 7 + b.gy * 13) < 0.45f) continue;
            Civil c; c.kind = 1; c.seed = Hash01(b.gx * 3 + b.gy * 5);
            c.x = c.tx = b.gx + 0.5f + (c.seed - 0.5f) * 1.3f;
            c.y = c.ty = b.gy + 0.5f + (Hash01(b.gx * 11 + b.gy) - 0.5f) * 1.3f;
            const int ix = (int)c.x, iy = (int)c.y;
            if (ix < 0 || iy < 0 || ix >= N || iy >= N) continue;
            const char tc = At(ix, iy);
            if (!inside_[iy][ix] || (tc != '+' && tc != '.')) continue;
            c.phase = Rnd() * 6.2f; c.speed = 0.18f; c.pause = Rnd() * 3.f;
            civs_.push_back(c);
        }
        cs::SaveData save;                                 // battle troops come from the saved Home army
        cs::LoadGame(save);
        if (save.exists) {
            for (int i = 0; i < 3; ++i) homeRes_[i] = save.resources[i];
            homeGold_ = save.gold;
            homeTrophies_ = save.trophies;
        }
        oppValid_ = Game().oppValid && Game().campaignLevel < 0;
        oppTrophies_ = Game().oppTrophies;
        if (oppValid_) {
            for (int i = 0; i < 3; ++i) oppStore_[i] = (float)Game().oppLoot[i];
            oppGold_ = (float)Game().oppLoot[3];
        }
        heroLvl_[0] = save.heroLvl[0]; heroLvl_[1] = save.heroLvl[1];   // Hall of Heroes training
        resDmgLv_ = save.research[0];                      // University: Sharpened Blades / Padded Armor
        resHpLv_ = save.research[1];
        {   // troop level = the level of the building that trains that unit (BuildingData.h order).
            // The base castle's own Barracks / Archery Range / Stable count, not just bought ones.
            int bld[3] = { 1, 1, 1 };                       // Barracks, Archery Range, Stable
            std::vector<cs::DefBldIn> castle;
            cs::CollectCastle(save, castle);
            for (const cs::DefBldIn& b : castle) {
                const int slot = (b.c == 'B') ? 0 : (b.c == 'A') ? 1 : (b.c == 'S') ? 2 : -1;
                if (slot >= 0) bld[slot] = std::max(bld[slot], b.level);
            }
            troopLvl_[kSword] = bld[0];
            troopLvl_[kArcher] = bld[1];
            troopLvl_[kKnight] = bld[2];
            troopLvl_[kGiant] = bld[0];                     // no Cultural Barracks in the clone: Barracks stands in
            troopLvl_[kCata] = bld[0];                      // no Siege Workshop either
            troopLvl_[kCross] = bld[1];                     // Archery Range
            troopLvl_[kRam] = bld[0];                       // no Siege Workshop yet: the Barracks stands in
            troopLvl_[kKing] = troopLvl_[kMage] = 1;        // heroes level through the Hall of Heroes
            if (std::getenv("CS_DEBUG_BATTLE"))
                for (int t = 0; t < kUT; ++t)
                    fprintf(stderr, "[troop] %s lv %d hp %.0f dmg %.0f\n", St(t).name, troopLvl_[t], UnitHp(t), UnitDmg(t));
        }
        for (int i = 0; i < kUT; ++i) {
            counts_[i] = save.exists ? std::max(0, save.army[i]) : St(i).count;
            startCounts_[i] = counts_[i];
        }
        // A hero you trained is a hero you own. Training only writes heroLvl, so the battle bar used to read
        // NONE for a hero the player had spent pennants on and the ability could never fire. Derived from
        // heroLvl here, which also repairs saves made before this fix.
        for (int h = 0; h < 2; ++h) {
            if (heroLvl_[h] > 0 && counts_[kKing + h] == 0) {
                counts_[kKing + h] = 1;
                startCounts_[kKing + h] = 1;
            }
        }
        int owned = 0;
        for (int i = 0; i < kUT; ++i) if (!St(i).hero) owned += counts_[i];
        noTroops_ = owned <= 0;
        sim_ = std::getenv("CS_SIM_LEVEL") != nullptr;
        if (sim_) {                                         // dev harness: fixed army / troop level
            int a[kUT] = {};
            if (const char* e = std::getenv("CS_SIM_ARMY"))
                if (std::sscanf(e, "%d %d %d %d %d %d %d %d %d", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7], &a[8]) >= 5)
                    for (int i = 0; i < kUT; ++i) { counts_[i] = a[i]; startCounts_[i] = a[i]; }
            if (const char* e = std::getenv("CS_SIM_TROOPLVL")) {
                const int v = std::atoi(e);
                if (v >= 1) for (int t = kSword; t <= kCata; ++t) troopLvl_[t] = v;
            }
            owned = 0;
            for (int i = 0; i < kUT; ++i) if (!St(i).hero) owned += counts_[i];
            noTroops_ = owned <= 0;
            PickSimSpots();
        }
        heroId_[0] = heroId_[1] = -1; heroCd_[0] = heroCd_[1] = 0;
        heroCharges_[0] = AbilityCharges(heroLvl_[0]);
        heroCharges_[1] = AbilityCharges(heroLvl_[1]);
        sel_ = 0; started_ = false; over_ = false; endT_ = 0; idleT_ = 0; deployCd_ = 0; dragOK_ = false; focus_ = -1;
        timeLeft_ = 4 * 60 + 40; keepDead_ = false;   // real game: ~4m 21s left about 20s into a fight
        pctDisp_ = 0.f; starT_[0] = starT_[1] = starT_[2] = -1.f;
        fast_ = false;
        if (const char* hq = std::getenv("CS_TEST_HERO")) {   // dev: drop a hero so its ability slot can be seen
            const int h = std::atoi(hq) - 1;
            if (h >= 0 && h < 2 && counts_[kKing + h] > 0) Deploy(kKing + h, 7.f, 12.5f);
        }
        if (const char* rq = std::getenv("CS_TEST_RESULT")) {   // dev: end the fight at once
            if (std::string(rq) == "win") {
                for (Bld& b : blds_) { b.hp = 0.f; b.dead = true; }   // ...as a 3-star win
                keepDead_ = true;
            }
            // Finish() rather than a faked panel: loot, the Battle Log, the bank and the storage clamp all
            // run for real, so a harness run can check the numbers instead of only the layout.
            Finish();
        }
    }

    // ============================================================ UI input
    Rect SlotRect(int slot) const { return { 160.f + slot * 108.f, 616.f, 96.f, 98.f }; }
    // The bar shows the troops in this order; the numbers are the save order, so the two units added
    // on Dec 19 sit beside their kin instead of behind the heroes.
    static int BarOrder(int slot) {
        static const int v[kUT] = { kSword, kArcher, kCross, kKnight, kRam, kGiant, kCata, kKing, kMage };
        return v[slot];
    }

    bool OverUi(float x, float y) const {
        if (y >= 606.f) return true;
        // The corner panels, not everything left/right of them: on a wide canvas the field continues
        // past the 1280 column, and a blanket x<262 also swallowed that strip of open ground.
        if (x > 10.f && x < 262.f && y < 300) return true;
        if (x > 1018.f && x < kCanvasW - 10.f && y < 300) return true;
        if (y < 150) return true;
        return false;
    }

    // Mouse-edge camera: the battlefield slides so you can look around and pick where to
    // attack. Over the HUD it does nothing, so reaching for a troop slot never scrolls.
    void UpdateCamera(float dt) {
        if (touch_ && !hold_) return;                 // no finger down: leave the view where he left it
        // The push zones sit on the window's own edges: on a canvas wider than 16:9 the field runs
        // past 0..1280 by uiShift, and a fixed 268..1014 rect left that strip of battlefield inert.
        const float fy0 = 154.f, fy1 = 600.f, band = 70.f;
        const float fx0 = -s_->uiShift, fx1 = kCanvasW + s_->uiShift;
        float tx = 0.f, ty = 0.f;
        if (!OverUi(mx_, my_) && my_ > fy0 && my_ < fy1) {
            if (mx_ < fx0 + band) tx = std::clamp(1.f - (mx_ - fx0) / band, -1.f, 1.f);
            else if (mx_ > fx1 - band) tx = std::clamp(-1.f + (fx1 - mx_) / band, -1.f, 1.f);
            if (my_ < fy0 + band) ty = 1.f - (my_ - fy0) / band;
            else if (my_ > fy1 - band) ty = -1.f + (fy1 - my_) / band;
        }
        const float k = 1.f - std::exp(-dt * 10.f);
        camX_ += (tx * kCamMaxX - camX_) * k;
        camY_ += (ty * kCamMaxY - camY_) * k;
    }

    // Which building is under a screen point. Buildings are tall, so this tests the drawn box
    // (footprint plus height) rather than just the floor tile, and prefers the front-most one.
    int BuildingAt(float sx, float sy) const {
        int best = -1; float bestD = -1e9f;
        for (int i = 0; i < (int)blds_.size(); ++i) {
            const Bld& b = blds_[i];
            if (b.dead) continue;
            const float cx = kOX + camX_ + (b.gx - b.gy) * kTW * 0.5f;
            const float baseY = kOY + camY_ + (b.gx + b.gy + 1.f) * kTH * 0.5f;
            const float topY = baseY - Z(b.top) - 10.f;
            if (sx < cx - kTW * 0.42f || sx > cx + kTW * 0.42f) continue;
            if (sy < topY || sy > baseY + kTH * 0.35f) continue;
            const float d = (float)(b.gx + b.gy);
            if (d > bestD) { bestD = d; best = i; }
        }
        return best;
    }

    bool ValidDeploy(float sx, float sy) const {
        if (OverUi(sx, sy) || sx < -s_->uiShift + 8 || sx > kCanvasW + s_->uiShift - 8) return false;
        Vec2 g = ToGrid(sx, sy);
        int cx = (int)std::floor(g.x), cy = (int)std::floor(g.y);
        if (cx >= 0 && cx < N && cy >= 0 && cy < N) {
            if (inside_[cy][cx]) return false;
            char c = At(cx, cy);
            if (c != '.' && c != '+') return false;
        }
        return true;
    }

    Vec2 ToGrid(float sx, float sy) const {
        float a = (sx - (kOX + camX_)) / (kTW / 2), b = (sy - (kOY + camY_)) / (kTH / 2);
        return { (a + b) * 0.5f, (b - a) * 0.5f };
    }

    // Back leaves the fight. A fight already under way asks the same question the close button does,
    // so a stray back press cannot throw a battle away without a word.
    bool OnBack() override {
        if (!s_) return false;
        if (over_ || !started_) { s_->changeScene(CreateHomeScene()); return true; }
        confirmQuit_ = true;
        return true;
    }

    void UpdateUi(const InputState& in) {
        if (confirmQuit_) {
            stayHot_ = Hit(stayRect_, in);
            leaveHot_ = Hit(leaveRect_, in);
            if (in.mouseReleased) {
                if (stayHot_) { confirmQuit_ = false; s_->audio->PlayEvent("ui/click"); }
                else if (leaveHot_) { confirmQuit_ = false; Finish(); }
            }
            return;
        }
        if (noTroops_) {                              // the empty-army prompt owns the screen
            if (in.mouseReleased) {
                if (Hit(trainR_, in)) { s_->changeScene(CreateArmyScene()); return; }
                if (Hit(backR2_, in)) { s_->changeScene(CreateHomeScene()); return; }
            }
            return;
        }
        closeRect_ = { 22, 622, 78, 78 };
        fastRect_  = { 1180, 622, 78, 78 };
        closeHot_ = Hit(closeRect_, in);
        fastHot_  = Hit(fastRect_, in);

        if (over_ && endT_ > 1.0f) {
            const float by = kResPY + kResPH - 100;
            replayRect_ = { kResPX + 40, by, 200, 66 };
            homeRect_   = { kResPX + kResPW - 240, by, 200, 66 };
            replayHot_ = Hit(replayRect_, in); homeHot_ = Hit(homeRect_, in);
            if (in.mouseReleased) {
                if (replayHot_) { InitBattle(); return; }
                if (homeHot_) { s_->changeScene(CreateHomeScene()); return; }
            }
            return;
        }
        if (over_) return;

        if (in.mousePressed) {
            dragOK_ = false;
            int hit = -1;
            for (int slot = 0; slot < kUT; ++slot) if (Hit(SlotRect(slot), in)) hit = BarOrder(slot);
            if (hit >= 0) OnSlot(hit);
            else if (!OverUi(in.mouseX, in.mouseY)) dragOK_ = true;
        }
        if (in.mouseReleased) {
            if (dragOK_ && deployCd_ <= 0.f && counts_[sel_] > 0 && ValidDeploy(in.mouseX, in.mouseY)) {
                Vec2 g = ToGrid(in.mouseX, in.mouseY);
                DeploySquad(sel_, g.x, g.y);
                dragOK_ = false;
                return;
            }
            if (dragOK_ && !OverUi(in.mouseX, in.mouseY)) {
                // tap a wall or building: the squads you deploy next go straight for it
                const int bi = BuildingAt(in.mouseX, in.mouseY);
                // A tap that put no squad down used to be completely silent, which on a phone reads as the
                // game dropping the input. Say why, briefly, at the spot that was tapped.
                if (bi < 0 && deployCd_ <= 0.f) {
                    badT_ = 0.8f; badX_ = in.mouseX; badY_ = in.mouseY;
                    badMsg_ = (counts_[sel_] <= 0)
                        ? std::string("No ") + St(sel_).name + " left to send"
                        : std::string("Can't send troops there");
                }
                if (bi >= 0 || focus_ >= 0) s_->audio->PlayEvent("ui/click");
                focus_ = bi;
                dragOK_ = false;
                return;
            }
            dragOK_ = false;
            if (closeHot_) {
                if (!started_) s_->changeScene(CreateHomeScene());
                else confirmQuit_ = true;
            } else if (fastHot_) fast_ = !fast_;
            return;
        }
        if (!in.mouseDown) dragOK_ = false;
    }

    // Real Castle Siege drops a whole squad per tap. Infantry's 9 is from the wiki's Infantry page;
    // the others are still ESTIMATEs picked so a full army lands in a similar number of taps.
    static int SquadSize(int t) {
        // Wiki, read Dec 19 through the cloud browser (plain fetches get 403): Infantry 9, Archer 8,
        // Cavalry 6, Knight Templar 6, Battering Ram 1, Onager 1. The two heroes stay ESTIMATEs at 1.
        switch (t) {
        case kSword:  return 9;
        case kArcher: return 8;
        case kKnight: return 6;
        case kGiant:  return 6;      // wiki (Knight Templar): 6 a squad, prefers any target
        case kCross:  return 8;
        case kRam:    return 1;
        default:      return 1;
        }
    }

    void DeploySquad(int type, float gx, float gy) {
        const int n = std::min(SquadSize(type), counts_[type]);
        for (int k = 0; k < n; ++k) {
            const float a = (n > 1) ? (float)k * 6.28318f / (float)n : 0.f;
            const float r = (n > 1) ? 0.34f : 0.f;
            Deploy(type, gx + std::cos(a) * r, gy + std::sin(a) * r * 0.8f);
        }
        deployCd_ = 0.28f;                       // one squad per tap, not a stream of units
    }

    void OnSlot(int i) {
        if (St(i).hero && counts_[i] == 0) {                // hero already on the field -> ability
            int h = i - kKing;
            Unit* u = (heroId_[h] >= 0) ? &units_[heroId_[h]] : nullptr;
            if (u && u->alive && heroCd_[h] <= 0.f && heroCharges_[h] > 0 && UseAbility(i, *u)) {
                heroCd_[h] = kAbilityCd;
                --heroCharges_[h];
            }
        } else if (counts_[i] > 0) sel_ = i;
    }

    // The real game gives a hero a number of ability charges per battle, not a cooldown: x1 at
    // hero level 1 up to x4 at level 4 (wiki, docs/spec/troops.md). kAbilityCd is now only the short
    // guard that stops one tap firing twice.
    static constexpr float kAbilityCd = 0.5f;
    static int AbilityCharges(int heroLevel) { return std::min(4, std::max(1, heroLevel + 1)); }

    // Wiki (Dec 19): the real heroes buff infantry (Richard the Lionheart's Inspire) or strike a tower
    // at extreme range (Saladin's Launch). The clone's King and Sultan take those two abilities.
    bool UseAbility(int type, Unit& u) {
        if (type == kKing) {
            u.rage = 6.f; u.hp = std::min(u.maxHp, u.hp + u.maxHp * 0.25f);
            rallyEndT_ = t_ + 10.f;
            for (int i = 0; i < 18; ++i) {
                float a = i * 0.35f;
                parts_.push_back({ u.x, u.y, 4, std::cos(a) * 1.6f, std::sin(a) * 1.6f * 0.6f, 40, 0.8f, 0.8f, 6, RGB(1.f, 0.85f, 0.25f, 0.9f), 1 });
            }
            parts_.push_back({ u.x, u.y, 0, 0, 0, 0, 0.7f, 0.7f, 70, RGB(1.f, 0.8f, 0.2f), 2 });
            return true;
        }
        // Launch: the nearest live tower within 6.5 tiles takes a heavy trebuchet hit and splash.
        int ti = -1; float bd = 6.5f;
        for (int i = 0; i < (int)blds_.size(); ++i) {
            const Bld& b = blds_[i];
            if (b.dead || !b.def) continue;
            const float d = Dist(u.x, u.y, b.gx + 0.5f, b.gy + 0.5f);
            if (d < bd) { bd = d; ti = i; }
        }
        if (ti < 0) return false;                       // nothing in range: keep the ability ready
        const Bld& b = blds_[ti];
        if (std::getenv("CS_DEBUG_BATTLE")) fprintf(stderr, "[hero] Launch at %c (%.1f tiles)\n", b.c, bd);
        Fire(false, 2, u.x, u.y, Z(30), b.gx + 0.5f, b.gy + 0.5f, 900.f * (1.f + 0.25f * (float)heroLvl_[1]),
             1.3f, ti, -1, 7.f, 70.f, 0.25f);
        s_->audio->PlayEvent("battle/boom");
        healEndT_ = t_ + 1.f;
        return true;
    }

    // ============================================================ battle simulation
    // Derive from blds_ so every BInfo building, including T/t/B defensive towers, counts.
    // Destruction is measured over real buildings. Walls and gates do not count toward it
    // (community-documented rule), and the Keep is scored separately with its own star.
    static bool CountsForPct(char c) { return c != 'W' && c != 'G'; }

    float Pct(bool withKeep = true) const {
        float total = 0.f, lost = 0.f;
        for (const Bld& b : blds_) {
            if (!CountsForPct(b.c)) continue;
            if (!withKeep && b.c == 'K') continue;
            total += b.maxHp; lost += b.maxHp - std::max(0.f, b.hp);
        }
        return total > 0.f ? std::min(1.f, lost / total) : 0.f;
    }
    // Real Castle Siege: 1 star for the Keep, 1 for 50% of the buildings (Keep not counted),
    // 1 for wiping out every building and tower (walls excluded).
    int Stars() const { return (Pct(false) >= 0.50f ? 1 : 0) + (keepDead_ ? 1 : 0) + (Pct(true) >= 0.999f ? 1 : 0); }

    float sndGate_ = 0.f;
    int heroLvl_[2] = {};
    unsigned rng_ = 1;
    float Rnd() { rng_ = rng_ * 1664525u + 1013904223u; return ((rng_ >> 8) & 0xFFFFFF) / 16777216.f; }

    void Finish() {
        if (over_) return;
        over_ = true; endT_ = 0;
        BattleRecord r;                                        // save this fight to the Battle Log
        static const char* names[] = { "Raider_Jax", "IronFist_Lars", "NightOwl_77", "DiFF7Skyns", "VagueCrib69147", "ShadowKnight_88", "Baron_Voss", "LadyMorgana" };
        unsigned h = (unsigned)std::time(nullptr);
        const bool raidingOpponent = Game().oppValid && Game().campaignLevel < 0;
        r.who = raidingOpponent ? Game().oppName : names[h % 8];
        r.trophies = raidingOpponent ? Game().oppTrophies : 1200 + (int)(h / 8 % 2400);
        r.percent = (int)std::round(Pct() * 100.f); r.stars = Stars(); r.win = r.stars > 0;
        r.delta = r.stars > 0 ? 10 * r.stars + 5 : -(15 + (int)(h % 11));
        r.hero = Game().hero;
        // Losses are the troops that died, not the troops that walked onto the field: everything still
        // standing at the end comes home (see the army banking below), so counting the whole deployment
        // as lost made the result card say "Lost: Infantry x36" over an army that never shrank.
        int standingByType[kUT] = {};
        for (const Unit& u : units_) if (u.alive && u.type >= 0 && u.type < kUT) ++standingByType[u.type];
        auto killed = [&](int t) { return std::max(0, startCounts_[t] - counts_[t] - standingByType[t]); };
        for (int i = 0; i < 6; ++i) r.troops[i] = killed(i);
        // The Battle Log keeps six troop slots, so the two Dec 19 units are logged with their kin.
        r.troops[1] += killed(kCross);
        r.troops[4] += killed(kRam);
        for (int i = 0; i < kUT; ++i) lost_[i] = killed(i);   // the result card shows the same numbers
        // Loot comes out of the enemy's storages: the share of the castle's resource buildings
        // (storehouse counts double) that were destroyed, not just the overall destruction %.
        float storTotal = 0.f, storLost = 0.f;
        for (const Bld& b : blds_) {
            const float w = (b.c == 'D') ? 2.f : ((b.c == 'F' || b.c == 'M' || b.c == 'Q' || b.c == 'L') ? 1.f : 0.f);
            if (w <= 0.f) continue;
            storTotal += w;
            if (b.dead) storLost += w;
        }
        float lootShare = storTotal > 0.f ? storLost / storTotal : Pct();
        lootShare = std::min(1.f, std::max(lootShare, Pct() * 0.25f));   // wrecking the rest still shakes some loose
        // The stores are the opponent's own, so what you carry off is their stock scaled by how much
        // of it you wrecked - the same rule the raid on your castle uses.
        static const float kCampaignStores[3] = { 46705, 121789, 56535 };
        for (int i = 0; i < 3; ++i) {
            const float store = raidingOpponent ? (float)Game().oppLoot[i] : kCampaignStores[i] * 0.45f;
            r.loot[i] = (int)(store * lootShare);
            r.fill[i] = lootShare;
        }
        r.loot[3] = (int)((raidingOpponent ? (float)Game().oppLoot[3] : 150.f) * lootShare);
        r.fill[3] = lootShare;
        if (raidingOpponent) Game().oppValid = false;      // beaten: the next battle finds someone new
        // What the storages can actually take. The panel and the Battle Log show what is banked, not the
        // haul: printing "+21,017 food" when the castle had room for 2,500 is a claim the next Home screen
        // contradicts. Anything that will not fit stays behind, and the panel says so.
        cs::SaveData home;
        const bool haveHome = cs::LoadGame(home) && home.exists;
        static const float kFreshStores[3] = { 42630.f, 46257.f, 16778.f };
        lootCapped_ = false;
        // The cap limits what the haul can add, never what the castle already holds. Game().storageMax is
        // only filled in by Home; a battle that started before Home computed it (or a village whose
        // Storehouses were wrecked) left it at the default 150,000 / 150,000 / 67,500, and clamping the
        // total against that cut a 292,500 / 667,500 / 367,500 castle down to the default on the win.
        auto bankCap = [](int i, float cur) { return std::max(Game().storageMax[i], cur); };
        for (int i = 0; i < 3; ++i) {
            const float cur = haveHome ? home.resources[i] : kFreshStores[i];
            const float room = std::max(0.f, bankCap(i, cur) - cur);
            if ((float)r.loot[i] > room) { r.loot[i] = (int)room; lootCapped_ = true; }
        }
        {
            const int goldCur = (haveHome && home.hasGold) ? home.gold : 500;
            const int goldRoom = std::max(0, 1000000 - goldCur);
            if (r.loot[3] > goldRoom) { r.loot[3] = goldRoom; lootCapped_ = true; }
        }
        for (int i = 0; i < 3; ++i) lootShown_[i] = r.loot[i];   // the result panel shows what is banked
        goldShown_ = r.loot[3];
        r.when = (long long)std::time(nullptr);
        RecordBattle(r);
        // Bank the loot in the persistent Home save exactly once per finished battle.
        if (!haveHome) {
            home.resources[0] = kFreshStores[0]; home.resources[1] = kFreshStores[1]; home.resources[2] = kFreshStores[2];
            home.buildings.clear();
        }
        // Bank against the player's own storage caps, not the clone's base numbers: a castle with
        // Storehouses holds 292,500 food and used to have loot above 150,000 thrown away here.
        for (int i = 0; i < 3; ++i) {
            const float cur = home.resources[i];
            home.resources[i] = std::clamp(cur + (float)r.loot[i], 0.f, bankCap(i, cur));
        }
        home.gold = std::clamp(home.gold + r.loot[3], 0, 1000000);   // gold loot, same one-shot banking
        // The log has always shown "+35" next to a win, and the castle's crown number was the literal 102
        // it was born with, so the trophies the game kept announcing were never counted anywhere.
        home.trophies = std::clamp(home.trophies + r.delta, 0, 1000000000);
        deltaShown_ = r.delta;
        for (int i = 0; i < 3; ++i)                                  // lifetime totals, for the objectives
            home.looted[i] = std::min(1000000000, home.looted[i] + std::max(0, r.loot[i]));
        if (Game().campaignLevel >= 0) {                             // campaign: record stars, pay pennants on a first clear
            const int lvl = Game().campaignLevel;
            if (lvl >= 0 && lvl < 10) {
                const bool firstClear = home.campaign[lvl] == 0;
                if (r.stars > home.campaign[lvl]) home.campaign[lvl] = r.stars;
                if (firstClear && r.stars > 0) home.pennants += 3;
            }
            Game().campaignLevel = -1;
        }
        // Troops are spent. Everything that died stays dead, everything still standing comes home, and
        // the reserve you never deployed was never at risk. Heroes are never lost - they level through
        // the Hall of Heroes instead. Before this, the saved army came out of a battle untouched, so the
        // same troops could attack forever; the result panel has always reported the losses.
        for (int i = 0; i < kUT && i < cs::kSaveTroopTypes; ++i) {
            if (i == kKing || i == kMage) continue;
            home.army[i] = std::max(0, counts_[i] + standingByType[i]);
        }
        home.exists = true;
        cs::SaveGame(home);
        s_->audio->PlayEvent(r.win ? "battle/victory" : "battle/defeat");   // result jingle
    }

    // Battle audio. One sound per action, rate limited so a busy fight cannot turn into noise.
    void Snd(const char* name) {
        if (sndGate_ > 0.f) return;
        sndGate_ = 0.045f;
        s_->audio->PlayEvent(name);
    }

    // Hall of Heroes: each pennant level adds 18% health and damage to that hero.
    float HeroMul(int type) const {
        const int h = type - kKing;
        return (h < 0 || h > 1) ? 1.f : 1.f + 0.18f * (float)heroLvl_[h];
    }

    // The wiki stats are per troop level; the player fields the level their training building has
    // reached. Units with no table row at that level fall back to the nearest lower one.
    float SpecOr(int kind, int level, int which) const {
        for (int lv = level; lv >= 1; --lv) {
            const float v = which == 0 ? cs::SpecTroopHp(kind, lv) : cs::SpecTroopAtk(kind, lv);
            if (v > 0.f) return v;
        }
        return 0.f;
    }
    // The two Dec 19 units live in the generated tables now (TroopStats.h, kCross and kRam); the
    // carry helpers cover the wiki's blank cells (the ram has no health at levels 4 and 7).
    float UnitHp(int t) const {
        if (t == kCross) return SpecTroopHpCarry(kCross, troopLvl_[t]);
        if (t == kRam) return SpecTroopHpCarry(kRam, troopLvl_[t]);
        if (t >= kSword && t <= kCata) { const float v = SpecOr(t - kSword, troopLvl_[t], 0); if (v > 0.f) return v; }
        return St(t).hp;
    }
    float UnitDmg(int t) const {
        if (t == kCross) return SpecTroopAtkCarry(kCross, troopLvl_[t]);
        if (t == kRam) return SpecTroopAtkCarry(kRam, troopLvl_[t]);
        if (t >= kSword && t <= kCata) { const float v = SpecOr(t - kSword, troopLvl_[t], 1); if (v > 0.f) return v; }
        return St(t).dmg;
    }

    void Deploy(int type, float gx, float gy) {
        s_->audio->PlayEvent("battle/deploy");
        Unit u; u.type = type; u.x = gx + (Rnd() - 0.5f) * 0.3f; u.y = gy + (Rnd() - 0.5f) * 0.3f;
        u.hp = u.maxHp = UnitHp(type) * ResearchMultiplier(resHpLv_) * HeroMul(type); u.dmg = UnitDmg(type); u.phase = Rnd() * 6.f;
        if (focus_ >= 0 && focus_ < (int)blds_.size() && !blds_[focus_].dead) { u.target = focus_; u.ordered = true; }
        if (St(type).hero && std::getenv("CS_DEBUG_BATTLE"))
            fprintf(stderr, "[hero] type %d lvl %d hp %.0f dmg x%.2f\n", type, heroLvl_[type - kKing], u.maxHp, HeroMul(type));
        units_.push_back(u);
        counts_[type]--; started_ = true;
        deployCd_ = St(type).hero ? 0.5f : 0.09f;
        if (St(type).hero) heroId_[type - kKing] = (int)units_.size() - 1;
        for (int i = 0; i < 5; ++i)
            parts_.push_back({ u.x, u.y, 2, (Rnd() - .5f) * 1.2f, (Rnd() - .5f) * 0.8f, 10, 0.5f, 0.5f, 7, RGB(0.85f, 0.8f, 0.65f, 0.7f), 0 });
        if (counts_[type] == 0 && !St(type).hero) {
            for (int i = 0; i < kUT; ++i) if (counts_[i] > 0 && !St(i).hero) { sel_ = i; return; }
            for (int i = 0; i < kUT; ++i) if (counts_[i] > 0) { sel_ = i; return; }
        }
    }

    void UpdateBattle(float dt, const InputState& in) {
        if (started_) timeLeft_ = std::max(0.f, timeLeft_ - dt);
        for (int h = 0; h < 2; ++h) if (heroCd_[h] > 0) heroCd_[h] -= dt;
        
        // Apply Rallying Cry buff: +50% damage, +25% speed for 10s around King
        const Unit* king = nullptr;
        for (const auto& u : units_) if (u.type == kKing && u.alive) { king = &u; break; }
        bool rallyActive = king != nullptr && rallyEndT_ > t_;
        if (rallyActive && king) {
            for (auto& u : units_) {
                if (!u.alive || u.type == kKing) continue;
                if (u.type != kSword) continue;          // wiki: Inspire lifts nearby infantry
                float dd = Dist(u.x, u.y, king->x, king->y);
                if (dd < 3.5f) {
                    u.dmgMul = 1.5f;
                    u.speedMul = 1.25f;
                }
            }
        } else {
            // rally ended, reset multipliers
            for (auto& u : units_) {
                if (!u.alive) continue;
                u.dmgMul = 1.f;
                u.speedMul = 1.f;
            }
        }
        deployCd_ -= dt;
        if (badT_ > 0.f) badT_ -= dt;
        if (std::getenv("CS_BADTAP")) {   // dev harness: hold the marker up so the camera can see it
            badT_ = 0.8f; badX_ = 470; badY_ = 300; badMsg_ = std::string("No ") + St(kSword).name + " left to send";
        }
        if (sndGate_ > 0.f) sndGate_ -= dt;
        UpdateDefenses(dt); UpdateDefenders(dt); UpdateUnits(dt); UpdateProj(dt); UpdateTraps();
        for (auto& b : blds_) { if (b.flash > 0) b.flash -= dt; if (b.dead) b.deadT += dt; }
        for (auto& d : defs_) if (!d.alive) d.deadT += dt;

        // star pop timers
        int st = Stars();
        for (int i = 0; i < 3; ++i) if (i < st && starT_[i] < 0) starT_[i] = t_;

        if (started_) {
            int alive = 0, left = 0;
            for (auto& u : units_) if (u.alive) ++alive;
            for (int i = 0; i < kUT; ++i) left += counts_[i];
            if (Pct() >= 0.9999f || timeLeft_ <= 0.f) Finish();
            else if (alive == 0 && left == 0) { idleT_ += dt; if (idleT_ > 1.5f) Finish(); }
            else idleT_ = 0;
        }
    }

    // Nearest live defender within maxD, or -1. Used by the cavalry's preferred target and by the
    // debug hook that reports how far a chase actually goes.
    int NearestDefender(float x, float y, float maxD) const {
        int best = -1; float bd = maxD;
        for (int i = 0; i < (int)defs_.size(); ++i) {
            const Def& d = defs_[i]; if (!d.alive || d.routing) continue;
            const float dd = Dist(x, y, d.x, d.y);
            if (dd < bd) { bd = dd; best = i; }
        }
        return best;
    }

    int PickTarget(const Unit& u) const {
        int best = -1; float bd = 1e9f;
        // The wiki gives the Battering Ram one preference: gates. It goes for the nearest live gate
        // before anything else, which is what makes it a wall-breaker rather than another brawler.
        if (u.type == kRam)
            for (int i = 0; i < (int)blds_.size(); ++i) {
                const Bld& b = blds_[i];
                if (b.dead || b.c != 'G') continue;
                const float d = Dist(u.x, u.y, b.gx + 0.5f, b.gy + 0.5f);
                if (d < bd) { bd = d; best = i; }
            }
        if (best >= 0) return best;
        bd = 1e9f;
        for (int pass = 0; pass < 2 && best < 0; ++pass)
            for (int i = 0; i < (int)blds_.size(); ++i) {
                const Bld& b = blds_[i];
                if (b.dead) continue;
                if (pass == 0 && !(St(u.type).prefDef && b.def)) continue;
                float d = Dist(u.x, u.y, b.gx + 0.5f, b.gy + 0.5f);
                if (d < bd) { bd = d; best = i; }
            }
        return best;
    }

    void UpdateUnits(float dt) {
        // find King for Rallying Cry buff
        const Unit* king = nullptr;
        for (const auto& u : units_) if (u.type == kKing && u.alive) { king = &u; break; }
        bool rallyActive = king != nullptr && rallyEndT_ > t_;
        
        for (auto& u : units_) {
            if (!u.alive) { u.deadT += dt; continue; }
            const UStat& st = St(u.type);
            if (u.cd > 0) u.cd -= dt;
            if (u.rage > 0) u.rage -= dt;
            if (u.atk > 0) u.atk -= dt * 2.5f;
            float spd = st.speed * u.speedMul * (u.rage > 0 ? 1.35f : 1.f);
            float dmgMul = (u.rage > 0 ? 2.f : 1.f) * u.dmgMul * ResearchMultiplier(resDmgLv_);

            // defenders in reach are fought first
            int di = -1; float best = 1e9f;
            float reach = std::max(st.range, 0.9f) + 0.4f;
            for (int i = 0; i < (int)defs_.size(); ++i) {
                const Def& d = defs_[i]; if (!d.alive) continue;
                float dd = Dist(u.x, u.y, d.x, d.y);
                if (dd < reach && dd < best) { best = dd; di = i; }
            }
            if (di >= 0) {
                u.flip = ((defs_[di].x - defs_[di].y) - (u.x - u.y)) < 0;
                if (u.cd <= 0) {
                    u.cd = st.cd; u.atk = 1.f;
                    HurtD(di, u.dmg * dmgMul * HeroMul(u.type)); Snd("battle/sword");
                }
                continue;
            }

            // Cavalry's wiki preference is foot soldiers, and the garrison are the foot soldiers
            // here. So a cavalryman crosses the field to the nearest live defender instead of
            // ploughing into the nearest building, anywhere on the field - a 12-tile leash was
            // tried first and never fired on the big castles, where the garrison stands deep inside.
            // Men who are routing are skipped, so a chase after a fleeing guard cannot drag the
            // squad to the map edge, and a squad the player has ordered somewhere keeps that order.
            if (u.type == kCav && !u.ordered) {
                const int ci = NearestDefender(u.x, u.y, 1e9f);
                if (ci >= 0) {
                    const float dx = defs_[ci].x - u.x, dy = defs_[ci].y - u.y;
                    const float dd = std::sqrt(dx * dx + dy * dy);
                    u.flip = ((defs_[ci].x - defs_[ci].y) - (u.x - u.y)) < 0;
                    if (std::getenv("CS_DEBUG_CAV")) {           // dev harness: watch the chase
                        static int n = 0;
                        if (n < 40) { ++n; fprintf(stderr, "[cav] seek from %.1f,%.1f to man at %.1f,%.1f d=%.1f\n", u.x, u.y, defs_[ci].x, defs_[ci].y, dd); }
                    }
                    if (dd > 0.0001f) {
                        u.x += dx / dd * spd * dt; u.y += dy / dd * spd * dt;
                        u.phase += dt * 9.f * spd / 1.7f;
                    }
                    continue;
                }
            }

            if (u.target < 0 || blds_[u.target].dead || (!u.ordered && (u.retarget -= dt) < 0)) {
                u.ordered = false; u.target = PickTarget(u); u.retarget = 1.5f;
            }
            if (u.target < 0) continue;
            Bld& b = blds_[u.target];
            float tx = b.gx + 0.5f, ty = b.gy + 0.5f, dd = Dist(u.x, u.y, tx, ty);
            u.flip = ((tx - ty) - (u.x - u.y)) < 0;
            float stop = st.range + 0.45f;
            if (dd > stop) {
                u.x += (tx - u.x) / dd * spd * dt; u.y += (ty - u.y) / dd * spd * dt;
                u.phase += dt * 9.f * spd / 1.7f;
            } else if (u.cd <= 0) {
                u.cd = st.cd; u.atk = 1.f;
                if (st.range < 1.5f) {
                    HurtB(u.target, u.dmg * dmgMul * HeroMul(u.type)); Snd("battle/sword");
                    parts_.push_back({ tx - 0.2f, ty + 0.2f, 12, (Rnd() - .5f) * 1.0f, 0.4f, 14, 0.35f, 0.35f, 5, RGB(0.9f, 0.85f, 0.7f, 0.7f), 0 });
                } else {
                    int kind = (u.type == kCata) ? 2 : (u.type == kMage ? 3 : 0);
                    float aoe = u.type == kCata ? 1.1f : (u.type == kMage ? 0.9f : 0.f);
                    Fire(false, kind, u.x, u.y, Z(24), tx, ty, u.dmg * dmgMul * HeroMul(u.type), aoe, u.target, -1, kind == 2 ? 4.5f : 8.f, kind == 2 ? 90.f : 22.f);
                }
            }
        }
        // soft separation so troops do not stack
        for (size_t i = 0; i < units_.size(); ++i) {
            if (!units_[i].alive) continue;
            for (size_t j = i + 1; j < units_.size(); ++j) {
                if (!units_[j].alive) continue;
                float dx = units_[j].x - units_[i].x, dy = units_[j].y - units_[i].y, d = std::sqrt(dx * dx + dy * dy);
                if (d < 0.32f && d > 0.0001f) {
                    float push = (0.32f - d) * 0.5f;
                    units_[i].x -= dx / d * push; units_[i].y -= dy / d * push;
                    units_[j].x += dx / d * push; units_[j].y += dy / d * push;
                }
            }
        }
    }

    void UpdateDefenders(float dt) {
        // Sally: while the castle is breached the whole garrison answers, not just the men standing
        // next to an attacker. They still only chase troops that are inside the walls, so they never
        // run out into the open field and get picked off.
        bool breached = false;
        for (const Unit& u : units_) {
            if (!u.alive) continue;
            const int ix = (int)std::floor(u.x), iy = (int)std::floor(u.y);
            if (ix >= 0 && iy >= 0 && ix < N && iy < N && inside_[iy][ix]) { breached = true; break; }
        }
        const float engage = breached ? 6.5f : 3.2f;
        for (auto& d : defs_) {
            if (!d.alive) continue;
            if (d.cd > 0) d.cd -= dt;
            int ti = -1; float best = engage;
            for (int i = 0; i < (int)units_.size(); ++i) {
                if (!units_[i].alive) continue;
                float dd = Dist(d.x, d.y, units_[i].x, units_[i].y);
                if (dd < best) { best = dd; ti = i; }
            }
            if (ti >= 0) {
                Unit& u = units_[ti];
                d.flip = ((u.x - u.y) - (d.x - d.y)) < 0;
                if (best > 0.7f) { d.x += (u.x - d.x) / best * 1.5f * dt; d.y += (u.y - d.y) / best * 1.5f * dt; d.phase += dt * 11.f; }
                else if (d.cd <= 0) { d.cd = 0.9f; HurtU(ti, 7.f * defPow_); }
            } else if (d.routing) {
                float dd = Dist(d.x, d.y, d.rx, d.ry);
                if (dd > 0.12f) { d.x += (d.rx - d.x) / dd * 1.45f * dt; d.y += (d.ry - d.y) / dd * 1.45f * dt; d.phase += dt * 9.f; d.flip = ((d.rx - d.ry) - (d.x - d.y)) < 0; }
            } else if (!walk_.empty()) {
                float dd = Dist(d.x, d.y, d.wx, d.wy);
                if (dd < 0.15f) { Vec2 r = walk_[(size_t)(Rnd() * walk_.size()) % walk_.size()]; d.wx = r.x + (Rnd() - .5f) * .4f; d.wy = r.y + (Rnd() - .5f) * .4f; }
                else { d.x += (d.wx - d.x) / dd * 0.8f * dt; d.y += (d.wy - d.y) / dd * 0.8f * dt; d.phase += dt * 7.f; d.flip = ((d.wx - d.wy) - (d.x - d.y)) < 0; }
            }
        }
    }

    void UpdateDefenses(float dt) {
        for (auto& b : blds_) {
            if (b.dead || !b.def) continue;
            if (b.cd > 0) b.cd -= dt;
            float range = 5.8f;
            switch (b.def) {
            case 2: range = 6.5f; break;   // cannon
            case 3: range = 7.0f; break;   // ballista
            case 4: range = 3.6f; break;   // flame tower: short but relentless
            case 5: range = 7.8f; break;   // musket tower: long, slow, hard hit
            case 6: range = 9.5f; break;   // catapult emplacement: lobs over the walls
            case 7: range = 6.8f; break;   // crossbow tower: quick bolts
            case 8: range = 12.5f; break;  // trebuchet: covers most of the field
            default: break;
            }
            float cx = b.gx + 0.5f, cy = b.gy + 0.5f;
            int ti = -1; float best = range;
            for (int i = 0; i < (int)units_.size(); ++i) {
                if (!units_[i].alive) continue;
                float d = Dist(cx, cy, units_[i].x, units_[i].y);
                if (d < best) { best = d; ti = i; }
            }
            if (ti < 0) continue;
            const Unit& u = units_[ti];
            b.aim = std::atan2((u.y - cy) - (u.x - cx) * 0.f, (u.x - cx) - (u.y - cy));
            if (b.cd > 0) continue;
            float z = Z(b.top) - 4.f;
            if (b.def == 2) { b.cd = 2.4f; Fire(true, 1, cx, cy, Z(20), u.x, u.y, 40 * defPow_, 0.9f, -1, -1, 6.f, 40.f); }
            else if (b.def == 3) { b.cd = 1.6f; Fire(true, 0, cx, cy, z, u.x, u.y, 18 * defPow_, 0, -1, ti, 9.f, 22.f); }
            else if (b.def == 4) { b.cd = 0.40f; Fire(true, 3, cx, cy, z, u.x, u.y, 6 * defPow_, 0.45f, -1, ti, 12.f, 5.f); }
            else if (b.def == 5) { b.cd = 2.0f; Fire(true, 0, cx, cy, z, u.x, u.y, 26 * defPow_, 0, -1, ti, 16.f, 12.f); }
            else if (b.def == 6) { b.cd = 3.4f; Fire(true, 2, cx, cy, Z(26), u.x, u.y, 34 * defPow_, 1.6f, -1, -1, 5.5f, 80.f); }
            else if (b.def == 7) { b.cd = 0.85f; Fire(true, 0, cx, cy, z, u.x, u.y, 13 * defPow_, 0, -1, ti, 24.f, 18.f); }
            else if (b.def == 8) { b.cd = 5.0f; Fire(true, 2, cx, cy, Z(30), u.x, u.y, 55 * defPow_, 1.8f, -1, -1, 4.5f, 110.f); }
            else { b.cd = 1.1f; Fire(true, 0, cx, cy, z, u.x, u.y, 11 * defPow_, 0, -1, ti, 9.f, 18.f); }
        }
    }

    void Fire(bool fromDef, int kind, float x0, float y0, float z0, float x1, float y1, float dmg, float aoe, int tb, int tu,
              float speed, float arc, float delay = 0.f) {
        if (fromDef) Snd(kind == 3 ? "battle/flame" : ((kind == 1 || kind == 2) ? "battle/boom" : "battle/tower"));
        else Snd(kind == 2 ? "battle/boom" : "battle/arrow");
        Proj q; q.fromDef = fromDef; q.kind = kind; q.x0 = x0; q.y0 = y0; q.z0 = z0; q.x1 = x1; q.y1 = y1;
        q.dmg = dmg; q.aoe = aoe; q.tb = tb; q.tu = tu; q.arc = arc; q.delay = delay;
        q.dur = std::max(0.25f, Dist(x0, y0, x1, y1) / speed);
        if (kind == 3) q.dur = 0.55f;
        projs_.push_back(q);
    }

    void UpdateProj(float dt) {
        for (auto& q : projs_) {
            if (q.delay > 0) { q.delay -= dt; continue; }
            q.t += dt;
            if (q.tu >= 0 && units_[q.tu].alive) { q.x1 = units_[q.tu].x; q.y1 = units_[q.tu].y; }
            if (q.t >= q.dur) { Impact(q); q.dur = -1.f; }
        }
        projs_.erase(std::remove_if(projs_.begin(), projs_.end(), [](const Proj& q) { return q.dur < 0; }), projs_.end());
    }

    void Impact(const Proj& q) {
        bool big = q.aoe > 0.f;
        if (q.fromDef) {
            if (q.aoe > 0) { for (int i = 0; i < (int)units_.size(); ++i) if (units_[i].alive && Dist(units_[i].x, units_[i].y, q.x1, q.y1) < q.aoe) HurtU(i, q.dmg); }
            else if (q.tu >= 0) HurtU(q.tu, q.dmg);
        } else {
            if (q.aoe > 0) {
                for (int i = 0; i < (int)blds_.size(); ++i)
                    if (!blds_[i].dead && Dist(blds_[i].gx + 0.5f, blds_[i].gy + 0.5f, q.x1, q.y1) < q.aoe + 0.35f) HurtB(i, q.dmg);
                for (int i = 0; i < (int)defs_.size(); ++i) if (defs_[i].alive && Dist(defs_[i].x, defs_[i].y, q.x1, q.y1) < q.aoe + 0.3f) HurtD(i, q.dmg);
            } else if (q.tb >= 0) HurtB(q.tb, q.dmg);
        }
        if (big) Boom(q.x1, q.y1, q.kind == 3 ? 1.4f : 1.0f, q.kind == 3);
        else parts_.push_back({ q.x1, q.y1, 6, 0, 0, 10, 0.3f, 0.3f, 5, RGB(0.9f, 0.85f, 0.7f, 0.6f), 0 });
    }

    void HurtB(int i, float dmg) {
        Bld& b = blds_[i]; if (b.dead) return;
        b.hp -= dmg; b.flash = 0.18f;
        if (b.hp <= 0) {
            b.hp = 0; b.dead = true; b.deadT = 0;
            if (b.c == 'K') keepDead_ = true;
            s_->audio->PlayEvent("battle/destroy");
            Boom(b.gx + 0.5f, b.gy + 0.5f, b.c == 'K' ? 2.2f : 1.3f, false);
            for (int k = 0; k < 10; ++k)
                parts_.push_back({ b.gx + 0.5f, b.gy + 0.5f, 10, (Rnd() - .5f) * 3.f, (Rnd() - .5f) * 3.f, 70 + Rnd() * 90, 1.2f, 1.2f, 5,
                                   (k & 1) ? RGB(0.62f, 0.56f, 0.46f) : RGB(0.45f, 0.30f, 0.16f), 1 });
            for (int k = 0; k < 3; ++k)
                parts_.push_back({ b.gx + 0.5f, b.gy + 0.5f, 10, (Rnd() - .5f) * 0.6f, (Rnd() - .5f) * 0.6f, 30, 1.4f, 1.4f, 9, RGB(1.f, 0.85f, 0.2f), 3 });
            RoutNear(b.gx + 0.5f, b.gy + 0.5f);
        }
    }

    // When a post falls, the guards around it fall back on the Keep (or off the field if the Keep is gone).
    void RoutNear(float cx, float cy) {
        int keep = -1;
        for (int i = 0; i < (int)blds_.size(); ++i)
            if (blds_[i].c == 'K' && !blds_[i].dead) { keep = i; break; }
        int n = 0;
        for (auto& d : defs_) {
            if (!d.alive || d.routing) continue;
            if (Dist(d.x, d.y, cx, cy) > 3.5f) continue;
            d.routing = true; ++n;
            if (keep >= 0) { d.rx = blds_[keep].gx + 0.5f + (Rnd() - .5f) * 1.6f; d.ry = blds_[keep].gy + 0.5f + (Rnd() - .5f) * 1.6f; }
            else { d.rx = d.x + (d.x > N * 0.5f ? 6.f : -6.f); d.ry = d.y + (d.y > N * 0.5f ? 6.f : -6.f); }
        }
        if (n && std::getenv("CS_DEBUG_BATTLE"))
            fprintf(stderr, "[rout] post at %.1f,%.1f fell -> %d guards fall back (keep %d)\n", cx, cy, n, keep);
    }
    void HurtU(int i, float dmg) {
        Unit& u = units_[i]; if (!u.alive) return;
        u.hp -= dmg;
        if (u.hp <= 0) { u.alive = false; u.deadT = 0; parts_.push_back({ u.x, u.y, 6, 0, 0, 20, 0.5f, 0.5f, 8, RGB(0.9f, 0.9f, 0.9f, 0.7f), 0 }); }
    }
    void HurtD(int i, float dmg) {
        Def& d = defs_[i]; if (!d.alive) return;
        d.hp -= dmg;
        if (d.hp <= 0) { d.alive = false; d.deadT = 0; }
    }

    // ============================================================ particles
    void Boom(float gx, float gy, float s, bool fire) {
        if (parts_.size() > 700) return;
        parts_.push_back({ gx, gy, 6, 0, 0, 0, 0.35f, 0.35f, 26 * s, fire ? RGB(1.f, 0.6f, 0.15f) : RGB(1.f, 0.9f, 0.5f), 4 });
        parts_.push_back({ gx, gy, 0, 0, 0, 0, 0.5f, 0.5f, 28 * s, RGB(1.f, 0.9f, 0.7f), 2 });
        for (int i = 0; i < (int)(6 * s); ++i)
            parts_.push_back({ gx, gy, 8, (Rnd() - .5f) * 1.6f, (Rnd() - .5f) * 1.6f, 12 + Rnd() * 20, 0.9f, 0.9f, 10 * s,
                               fire ? RGB(0.3f, 0.2f, 0.2f, 0.6f) : RGB(0.55f, 0.47f, 0.34f, 0.6f), 0 });
    }

    void UpdateParticles(float dt) {
        for (auto& q : parts_) {
            q.life -= dt;
            q.x += q.vx * dt; q.y += q.vy * dt; q.z += q.vz * dt;
            if (q.kind == 1) { q.vz -= 300.f * dt; if (q.z < 0) { q.z = 0; q.vz *= -0.3f; q.vx *= 0.5f; q.vy *= 0.5f; } }
            else if (q.kind == 3) q.vz *= 0.97f;
        }
        parts_.erase(std::remove_if(parts_.begin(), parts_.end(), [](const Part& q) { return q.life <= 0; }), parts_.end());
    }

    // ============================================================ ground
    void DrawGround(gfx::Painter& p) {
        p.VGrad(0, 0, kCanvasW, kCanvasH, RGB(0.80f, 0.87f, 0.95f), RGB(0.91f, 0.95f, 0.99f));
        for (int i = 0; i < 30; ++i) {          // soft snow drifts
            float x = Hash01(i * 7 + 1) * kCanvasW, y = Hash01(i * 7 + 2) * kCanvasH;
            p.Ellipse(x, y, 40 + Hash01(i * 7 + 3) * 90, 10 + Hash01(i * 7 + 4) * 24, RGB(0.66f, 0.76f, 0.90f, 0.22f), 14);
            p.Ellipse(x - 6, y - 4, 30 + Hash01(i * 7 + 5) * 50, 6 + Hash01(i * 7 + 6) * 10, RGB(1, 1, 1, 0.35f), 12);
        }
        const char* const* L = Layout();
        const Color cob = RGB(0.62f, 0.63f, 0.69f);

        // grey cobbled roads leaving every gate
        for (int gy = 0; gy < N; ++gy)
            for (int gx = 0; gx < N; ++gx) {
                if (L[gy][gx] != 'G') continue;
                static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
                for (int d = 0; d < 4; ++d) {
                    int nx = gx + dx[d], ny = gy + dy[d];
                    bool outside = nx < 0 || ny < 0 || nx >= N || ny >= N || (!inside_[ny][nx] && !WallLike(L[ny][nx]));
                    if (!outside) continue;
                    for (int k = 1; k <= 14; ++k) {
                        float cx = gx + 0.5f + dx[d] * (k - 0.5f), cy = gy + 0.5f + dy[d] * (k - 0.5f);
                        float px = std::abs((float)dy[d]) * 0.26f, py = std::abs((float)dx[d]) * 0.26f, ex = std::abs((float)dx[d]) * 0.5f, ey = std::abs((float)dy[d]) * 0.5f;
                        Vec2 a0 = p.S(cx - px - ex, cy - py - ey), a1 = p.S(cx + px - ex, cy + py - ey), a2 = p.S(cx + px + ex, cy + py + ey), a3 = p.S(cx - px + ex, cy - py + ey);
                        p.Quad(a0, a1, a2, a3, Mul(cob, 0.96f + 0.06f * ((k + gx) & 1)));
                        p.Line(a0, a3, 2.f, RGB(0.34f, 0.35f, 0.42f, 0.7f)); p.Line(a1, a2, 2.f, RGB(0.34f, 0.35f, 0.42f, 0.7f));
                        if (k % 4 == 0) { Vec2 m = p.S(cx + px * 1.7f, cy + py * 1.7f); p.Fill(m.x - 3, m.y - 11, 6, 11, RGB(0.55f, 0.50f, 0.46f)); p.Fill(m.x - 3, m.y - 14, 6, 4, RGB(0.78f, 0.28f, 0.20f)); }
                    }
                }
            }
        // castle floor: trampled snow, cobbled lanes, soil, rock
        for (int gy = 0; gy < N; ++gy)
            for (int gx = 0; gx < N; ++gx) {
                char ch = L[gy][gx];
                if (!(inside_[gy][gx] || WallLike(ch))) continue;
                float v = Hash01(gx * 7 + gy * 131);
                Color col = ((gx + gy) & 1) ? RGB(0.94f, 0.96f, 1.0f) : RGB(0.90f, 0.94f, 0.99f);
                if (ch == '+') col = Mul(RGB(0.68f, 0.69f, 0.75f), 0.94f + 0.08f * v);
                else if (ch == 'F') col = RGB(0.50f, 0.37f, 0.25f);
                else if (ch == 'Q') col = RGB(0.62f, 0.62f, 0.68f);
                else if (ch != '.') col = Mul(RGB(0.80f, 0.82f, 0.88f), 0.94f + 0.1f * v);
                p.Quad(p.S((float)gx, (float)gy), p.S(gx + 1.f, (float)gy), p.S(gx + 1.f, gy + 1.f), p.S((float)gx, gy + 1.f), col);
                if (ch == '+')
                    for (int k = 0; k < 3; ++k) {
                        Vec2 c = p.S(gx + 0.15f + 0.7f * Hash01(gx * 5 + gy * 3 + k), gy + 0.15f + 0.7f * Hash01(gx * 11 + gy * 7 + k));
                        p.Ellipse(c.x, c.y, 4, 2, RGB(0.45f, 0.46f, 0.54f, 0.7f), 6);
                    }
            }
    }

    // ============================================================ buildings
    // Where the next tap will land: a soft ring plus one dot per soldier in the squad.
    // red brackets round the building the next squads are being sent at
    void DrawFocus(gfx::Painter& p) {
        if (over_ || focus_ < 0 || focus_ >= (int)blds_.size()) return;
        const Bld& b = blds_[focus_];
        if (b.dead) return;
        const Vec2 c = p.S(b.gx + 0.5f, b.gy + 0.5f);
        const float pul = 1.f + 0.08f * std::sin(t_ * 6.f);
        const float rx = kTW * 0.60f * pul, ry = kTH * 0.60f * pul;
        const Vec2 pts[4] = { { c.x, c.y - ry }, { c.x + rx, c.y }, { c.x, c.y + ry }, { c.x - rx, c.y } };
        for (int i = 0; i < 4; ++i) {
            const Vec2 a = pts[i], d = pts[(i + 1) % 4];
            p.Line({ a.x + (d.x - a.x) * 0.14f, a.y + (d.y - a.y) * 0.14f },
                   { a.x + (d.x - a.x) * 0.86f, a.y + (d.y - a.y) * 0.86f }, 3.4f, RGB(1.f, 0.26f, 0.20f, 0.95f));
        }
        const Vec2 tp = p.S(b.gx + 0.5f, b.gy + 0.5f, Z(b.top) + 16);
        p.Line({ tp.x - 8, tp.y }, { tp.x + 8, tp.y }, 2.2f, RGB(1.f, 0.32f, 0.26f, 0.95f));
        p.Line({ tp.x, tp.y - 8 }, { tp.x, tp.y + 8 }, 2.2f, RGB(1.f, 0.32f, 0.26f, 0.95f));
        p.Disc(tp.x, tp.y, 2.4f, RGB(1.f, 0.86f, 0.32f));
        gfx::DrawTextCentered(p, tp.x, tp.y - 24, 15, "TARGET  LV " + std::to_string(b.lvl), RGB(1.f, 0.45f, 0.36f, 0.95f));
    }

    void DrawDeployPreview(gfx::Painter& p) {
        if (over_ || counts_[sel_] <= 0) return;
        // The preview follows the pointer, which on a phone means the last tap: it used to stay on the
        // field pulsing after the finger came off, reading as a squad that had not moved. Only show it
        // while something is actually down (a mouse always is, so the desktop keeps the hover preview).
        if (touch_ && !hold_) return;
        if (OverUi(mx_, my_) || !ValidDeploy(mx_, my_)) return;
        const Vec2 g = ToGrid(mx_, my_);
        const int n = std::min(SquadSize(sel_), counts_[sel_]);
        const float pulse = 0.80f + 0.18f * std::sin(t_ * 7.f);
        const Vec2 c = p.S(g.x, g.y);
        p.Ellipse(c.x, c.y, 44, 22, RGB(1.f, 0.88f, 0.30f, 0.20f), 26);
        for (int k = 0; k < n; ++k) {
            const float a = (n > 1) ? (float)k * 6.28318f / (float)n : 0.f;
            const float r = (n > 1) ? 0.52f : 0.f;
            const Vec2 sp = p.S(g.x + std::cos(a) * r, g.y + std::sin(a) * r * 0.8f);
            p.Disc(sp.x, sp.y, 6.5f, RGB(0.35f, 0.24f, 0.05f, pulse * 0.55f));
            p.Disc(sp.x, sp.y, 5.0f, RGB(1.f, 0.93f, 0.45f, pulse));
        }
    }

    void CrossbowTower(gfx::Painter& p, const Bld& b) {
        RoundTower(p, b.gx, b.gy, 0.50f, Z(66), Z(22), RGB(0.30f, 0.40f, 0.30f), b);
        // the bow sits on the tower's wall, below the roof, so it stays visible from the field
        const Vec2 c = p.S(b.gx + 0.5f, b.gy + 0.5f, Z(36));
        const float a = b.aim;
        const float dx = std::cos(a), dy = std::sin(a) * 0.5f;
        p.Ellipse(c.x, c.y + 3, 13, 5, RGB(0.18f, 0.20f, 0.16f, 0.55f), 10);                 // mounting shadow
        p.Line({ c.x - dx * 17, c.y - dy * 17 }, { c.x + dx * 17, c.y + dy * 17 }, 3.4f, RGB(0.26f, 0.17f, 0.10f));  // stock
        p.Line({ c.x - dx * 11 - 8, c.y - dy * 11 - 5 }, { c.x + dx * 11 + 8, c.y + dy * 11 + 5 }, 2.6f, RGB(0.40f, 0.28f, 0.15f));  // bow limbs
        p.Line({ c.x - dx * 11 + 8, c.y - dy * 11 + 5 }, { c.x + dx * 11 - 8, c.y + dy * 11 - 5 }, 1.4f, RGB(0.72f, 0.66f, 0.50f));  // string
        p.Disc(c.x + dx * 12, c.y + dy * 12, 2.2f, RGB(0.30f, 0.30f, 0.34f));                 // bolt head
        p.Fill(c.x - 2, c.y - 2, 4, 4, RGB(0.20f, 0.20f, 0.24f));
    }

    void Trebuchet(gfx::Painter& p, const Bld& b) {
        const float gx = b.gx, gy = b.gy;
        Vec2 base = p.S(gx + 0.5f, gy + 0.58f);
        p.Ellipse(base.x, base.y + 4, 30, 13, RGB(0.34f, 0.30f, 0.24f, 0.9f), 14);
        p.Quad(p.S(gx + 0.10f, gy + 0.16f), p.S(gx + 0.90f, gy + 0.16f), p.S(gx + 0.90f, gy + 0.90f), p.S(gx + 0.10f, gy + 0.90f),
               RGB(0.40f, 0.27f, 0.14f));
        for (int k = 0; k < 4; ++k) {
            float t = 0.24f + k * 0.19f;
            p.Line(p.S(gx + 0.12f, gy + t), p.S(gx + 0.88f, gy + t), 1.6f, RGB(0.26f, 0.17f, 0.09f));
        }
        Vec2 footL = p.S(gx + 0.24f, gy + 0.66f), footR = p.S(gx + 0.74f, gy + 0.66f);
        Vec2 top = p.S(gx + 0.50f, gy + 0.52f, Z(64));
        p.Line(footL, top, 5.0f, RGB(0.38f, 0.25f, 0.13f));
        p.Line(footR, top, 5.0f, RGB(0.31f, 0.20f, 0.10f));
        p.Line(p.S(gx + 0.34f, gy + 0.60f), p.S(gx + 0.64f, gy + 0.60f), 3.0f, RGB(0.26f, 0.17f, 0.09f));
        p.Fill(top.x - 3, top.y - 3, 6, 6, RGB(0.24f, 0.24f, 0.28f));
        const float wind = std::min(1.f, std::max(0.f, b.cd / 5.f));
        const float ang = -0.75f + 1.35f * wind;
        Vec2 cw = p.S(gx + 0.50f - 0.30f * std::cos(ang), gy + 0.52f - 0.30f * std::sin(ang) * 0.9f, Z(20));
        Vec2 tip = p.S(gx + 0.50f + 0.52f * std::cos(ang), gy + 0.52f + 0.52f * std::sin(ang) * 0.9f, Z(20));
        p.Line(cw, tip, 3.6f, RGB(0.50f, 0.35f, 0.19f));
        p.Line(cw, tip, 1.4f, RGB(0.62f, 0.46f, 0.26f));
        p.Fill(cw.x - 8, cw.y - 7, 16, 15, RGB(0.33f, 0.32f, 0.36f));
        p.Fill(cw.x - 8, cw.y - 7, 16, 4, RGB(0.46f, 0.45f, 0.50f));
        p.Line({ cw.x - 8, cw.y - 7 }, { cw.x + 8, cw.y + 8 }, 1.0f, RGB(0.22f, 0.22f, 0.26f));
        p.Line({ cw.x + 8, cw.y - 7 }, { cw.x - 8, cw.y + 8 }, 1.0f, RGB(0.22f, 0.22f, 0.26f));
        p.Line(tip, { tip.x + 6, tip.y + 11 }, 1.4f, RGB(0.72f, 0.64f, 0.44f));
        p.Line(tip, { tip.x - 3, tip.y + 12 }, 1.4f, RGB(0.72f, 0.64f, 0.44f));
        p.Disc(tip.x + 2, tip.y + 14, 4.2f, RGB(0.46f, 0.45f, 0.42f));
        p.Disc(tip.x + 1, tip.y + 12.5f, 2.2f, RGB(0.58f, 0.57f, 0.54f));
        if (b.cd > 4.6f) Flame(p, tip.x, tip.y - 4, 0.35f);
    }

    void PatrolPoint(gfx::Painter& p, const Bld& b) {
        const float gx = b.gx, gy = b.gy;
        Vec2 c = p.S(gx + 0.5f, gy + 0.62f);
        p.Ellipse(c.x, c.y + 3, 24, 11, RGB(0.32f, 0.38f, 0.26f, 0.30f), 12);
        // pyramid tent: apex above the ground so it reads as canvas with height, not a flat patch
        const Vec2 L = p.S(gx + 0.16f, gy + 0.62f), F = p.S(gx + 0.50f, gy + 0.88f);
        const Vec2 R = p.S(gx + 0.84f, gy + 0.62f), Bk = p.S(gx + 0.50f, gy + 0.36f);
        const Vec2 A = p.S(gx + 0.50f, gy + 0.60f, Z(28));
        p.Quad(F, R, A, A, RGB(0.52f, 0.47f, 0.34f));                     // right face (shaded)
        p.Quad(L, F, A, A, RGB(0.74f, 0.68f, 0.52f));                     // front face (lit)
        p.Line(A, L, 1.6f, RGB(0.44f, 0.38f, 0.26f));
        p.Line(A, F, 1.6f, RGB(0.44f, 0.38f, 0.26f));
        p.Line(A, R, 1.6f, RGB(0.44f, 0.38f, 0.26f));
        p.Line(Bk, A, 1.2f, RGB(0.58f, 0.52f, 0.38f));
        Vec2 m0 = p.S(gx + 0.46f, gy + 0.84f), m1 = p.S(gx + 0.58f, gy + 0.78f), m2 = p.S(gx + 0.54f, gy + 0.70f), m3 = p.S(gx + 0.42f, gy + 0.76f);
        p.Quad(m0, m1, m2, m3, RGB(0.22f, 0.18f, 0.13f));                 // doorway
        Vec2 pf = p.S(gx + 0.88f, gy + 0.50f), pt = p.S(gx + 0.88f, gy + 0.50f, Z(56));
        p.Line(pf, pt, 2.4f, RGB(0.30f, 0.22f, 0.14f));                   // standard
        p.Quad({ pt.x, pt.y }, { pt.x + 18, pt.y + 4 }, { pt.x + 18, pt.y + 12 }, { pt.x, pt.y + 9 },
               RGB(0.74f, 0.16f, 0.16f));
        p.Line({ pt.x, pt.y + 1 }, { pt.x + 18, pt.y + 5 }, 1.0f, RGB(0.86f, 0.70f, 0.30f));
        p.Fill(pt.x - 1.5f, pt.y - 3, 3, 4, RGB(0.88f, 0.78f, 0.32f));
    }

    void CatapultEmplacement(gfx::Painter& p, const Bld& b) {
        const float gx = b.gx, gy = b.gy;
        Vec2 c = p.S(gx + 0.5f, gy + 0.5f);
        p.Ellipse(c.x, c.y + 4, 26, 12, RGB(0.50f, 0.46f, 0.38f, 0.85f), 12);         // packed earth
        p.Quad(p.S(gx + 0.16f, gy + 0.16f), p.S(gx + 0.84f, gy + 0.16f), p.S(gx + 0.84f, gy + 0.84f), p.S(gx + 0.16f, gy + 0.84f),
               RGB(0.44f, 0.29f, 0.15f));
        for (int k = 0; k < 3; ++k) {                                                 // timber sleepers
            float t = 0.24f + k * 0.26f;
            Vec2 a = p.S(gx + 0.16f, gy + t), d = p.S(gx + 0.84f, gy + t);
            p.Line(a, d, 2.4f, RGB(0.30f, 0.19f, 0.10f));
        }
        Vec2 piv = p.S(gx + 0.44f, gy + 0.60f, Z(12)), tip = p.S(gx + 0.78f, gy + 0.30f, Z(40));
        p.Line(piv, tip, 6.f, RGB(0.36f, 0.22f, 0.11f));                              // throwing arm
        p.Disc(tip.x, tip.y, 4.5f, RGB(0.26f, 0.24f, 0.22f));
        Vec2 w = p.S(gx + 0.34f, gy + 0.72f), w2 = p.S(gx + 0.60f, gy + 0.72f);
        p.Ellipse(w.x, w.y, 6, 6, RGB(0.28f, 0.20f, 0.12f), 8);
        p.Ellipse(w2.x, w2.y, 6, 6, RGB(0.28f, 0.20f, 0.12f), 8);
    }

    void DrawTrap(gfx::Painter& p, const Trap& tr) {
        Vec2 c = p.S(tr.gx, tr.gy);
        if (!tr.armed) { p.Ellipse(c.x, c.y, 17, 8, RGB(0.18f, 0.15f, 0.13f, 0.45f), 10); return; }
        p.Ellipse(c.x, c.y, 15, 7, RGB(0.84f, 0.88f, 0.95f, 0.45f), 10);
        for (int k = 0; k < 4; ++k) {
            const float a = k * 1.5708f + 0.6f;
            const float x = c.x + std::cos(a) * 9.f, y = c.y + std::sin(a) * 4.5f;
            p.Tri({ x - 3.f, y + 2.f }, { x + 3.f, y + 2.f }, { x, y - 6.f }, RGB(0.60f, 0.62f, 0.68f, 0.85f));
        }
    }

    void UpdateTraps() {
        for (auto& tr : traps_) {
            if (!tr.armed) continue;
            for (int i = 0; i < (int)units_.size(); ++i) {
                if (!units_[i].alive) continue;
                if (Dist(units_[i].x, units_[i].y, tr.gx, tr.gy) > 0.55f) continue;
                tr.armed = false;
                s_->audio->PlayEvent("battle/boom");
                Boom(tr.gx, tr.gy, 1.4f, true);
                for (int k = 0; k < (int)units_.size(); ++k)
                    if (units_[k].alive && Dist(units_[k].x, units_[k].y, tr.gx, tr.gy) < 1.5f) HurtU(k, 55.f);
                break;
            }
        }
    }

    void DrawBuilding(gfx::Painter& p, int idx) {
        const Bld& b = blds_[idx];
        if (b.dead) { Rubble(p, b); return; }
        if (b.c != 'W' && b.c != 'T' && b.c != 'G' && b.c != 'F') {
            Vec2 sc = p.S(b.gx + 0.5f, b.gy + 0.6f);
            p.Ellipse(sc.x + 8, sc.y + 6, kTW * 0.46f, kTH * 0.46f, RGB(0.30f, 0.38f, 0.58f, 0.24f), 12);
        }
        float save = p.ox;
        if (b.flash > 0) p.ox += std::sin(t_ * 70.f) * 1.6f;
        if (!TrySprite(p, b))
        switch (b.c) {
        case 'W': Wall(p, b.gx, b.gy); break;
        case 'T': RoundTower(p, b.gx, b.gy, 0.62f, Z(58), Z(40), RGB(0.80f, 0.28f, 0.14f), b); break;
        case 't': RoundTower(p, b.gx, b.gy, 0.42f, Z(40), Z(30), RGB(0.62f, 0.20f, 0.12f), b); break;
        case 'G': Gate(p, b.gx, b.gy); break;
        case 'K': Keep(p, b.gx, b.gy); break;
        case 'C': Cathedral(p, b.gx, b.gy); break;
        case 'R': Barracks(p, b.gx, b.gy); break;
        case 'E': Stables(p, b.gx, b.gy); break;
        case 'H': House(p, b.gx, b.gy); break;
        case 'S': Smithy(p, b.gx, b.gy); break;
        case 'M': Windmill(p, b.gx, b.gy); break;
        case 'F': Farm(p, b.gx, b.gy); break;
        case 'Q': Quarry(p, b.gx, b.gy); break;
        case 'A': Ballista(p, b); break;
        case 'X': Market(p, b.gx, b.gy); break;
        case 'L': Lumber(p, b.gx, b.gy); break;
        case 'D': Vault(p, b.gx, b.gy); break;
        case 'k': Cannon(p, b); break;
        case 'B': WatchTower(p, b.gx, b.gy); break;
        case 'Z': {
            RoundTower(p, b.gx, b.gy, 0.56f, Z(50), Z(26), RGB(0.34f, 0.20f, 0.16f), b);
            Vec2 c = p.S(b.gx + 0.5f, b.gy + 0.5f, Z(50) + Z(26));
            Flame(p, c.x, c.y - 2, 0.85f);
            break;
        }
        case 'U': RoundTower(p, b.gx, b.gy, 0.46f, Z(74), Z(22), RGB(0.22f, 0.26f, 0.36f), b); break;
        case 'O': CatapultEmplacement(p, b); break;
        case 'P': Barracks(p, b.gx, b.gy); break;
        case 'Y': CrossbowTower(p, b); break;
        case 'V': Trebuchet(p, b); break;
        case 'p': PatrolPoint(p, b); break;
        default: break;
        }
        p.ox = save;
        float f = b.hp / b.maxHp;
        if (f < 0.6f && b.c != 'F') {
            Vec2 c = p.S(b.gx + 0.5f, b.gy + 0.5f, Z(b.top) * 0.8f);
            Flame(p, c.x, c.y, f < 0.3f ? 1.1f : 0.8f);
            if (f < 0.3f) Flame(p, c.x + 9, c.y + 2, 0.7f);
            Smoke(p, c.x, c.y - 8, b.gx * 0.3f + b.gy * 0.17f, 1.0f);
        }
    }

    // Optional art: put PNGs in assets/buildings/ and they replace the drawn version automatically.
    // Names: keep cathedral barracks stables house0..house3 smithy windmill farm quarry ballista market lumber vault cannon watchtower tower
    static const char* SpriteName(char c) {
        switch (c) {
        case 'K': return "keep"; case 'C': return "cathedral"; case 'R': return "barracks"; case 'E': return "stables";
        case 'S': return "smithy"; case 'M': return "windmill"; case 'F': return "farm"; case 'Q': return "quarry";
        case 'A': return "ballista"; case 'X': return "market"; case 'L': return "lumber"; case 'D': return "vault";
        case 'k': return "cannon"; case 'B': return "watchtower"; case 'T': return "tower"; default: return nullptr;
        }
    }
    bool TrySprite(gfx::Painter& p, const Bld& b) {
        std::string rel;
        if (b.c == 'H') rel = "buildings/house" + std::to_string((b.gx * 7 + b.gy * 3) % 4) + ".png";
        else { const char* n = SpriteName(b.c); if (!n) return false; rel = std::string("buildings/") + n + ".png"; }
        Vec2 sz = s_->assets->TextureSize(rel);
        TextureHandle tex = s_->assets->LoadTexture(rel);
        if (sz.x <= 0) return false;
        float w = kTW * (b.c == 'K' ? 2.6f : (b.c == 'C' ? 1.5f : 1.15f)), h = w * sz.y / sz.x;
        Vec2 a = p.S(b.gx + 0.5f, b.gy + 0.92f);
        s_->render->DrawSprite(tex, { a.x - w / 2, a.y - h, w, h }, { 0, 0, 1, 1 }, RGB(1, 1, 1));
        return true;
    }

    void Rubble(gfx::Painter& p, const Bld& b) {
        Vec2 c = p.S(b.gx + 0.5f, b.gy + 0.5f);
        float s = b.c == 'K' ? 2.0f : 1.f;
        p.Ellipse(c.x, c.y + 2, 26 * s, 12 * s, RGB(0.18f, 0.15f, 0.12f, 0.75f), 12);
        for (int k = 0; k < 4; ++k) {
            float ax = (Hash01(b.gx * 7 + k) - 0.5f) * 28 * s, ay = (Hash01(b.gy * 5 + k * 3) - 0.5f) * 14 * s;
            p.RotRect(c.x + ax, c.y + ay - 2, 6 + Hash01(k + b.gx) * 6, 4 + Hash01(k * 2 + b.gy) * 3, Hash01(k) * 3.f,
                      (k & 1) ? RGB(0.62f, 0.57f, 0.48f) : RGB(0.42f, 0.28f, 0.15f));
        }
        if (b.deadT < 7.f) Smoke(p, c.x, c.y - 6, b.gx * 0.4f, 0.9f * (1.f - b.deadT / 8.f));
        if (b.deadT < 3.f) Flame(p, c.x - 4, c.y, 0.8f * (1.f - b.deadT / 3.f));
    }

    static Color RoofColor(float h) {
        static const Color c[6] = { RGB(0.14f, 0.52f, 0.54f), RGB(0.10f, 0.40f, 0.46f), RGB(0.78f, 0.20f, 0.20f),
                                    RGB(0.56f, 0.36f, 0.20f), RGB(0.90f, 0.52f, 0.16f), RGB(0.32f, 0.38f, 0.54f) };
        return c[(int)(h * 5.99f)];
    }
    static Color Plaster(float h) {
        static const Color c[4] = { RGB(0.90f, 0.80f, 0.62f), RGB(0.82f, 0.68f, 0.48f), RGB(0.94f, 0.89f, 0.77f), RGB(0.72f, 0.70f, 0.66f) };
        return c[(int)(h * 3.99f)];
    }

    void Gable(gfx::Painter& p, float x0, float y0, float x1, float y1, float z, float h, Color slope, Color dark, Color gableCol) {
        p.GableRoofX(x0, y0, x1, y1, z, h, slope, dark, gableCol);
        float mid = (y0 + y1) / 2;
        Vec2 a = p.S(x0, y1, z), b = p.S(x1, y1, z), c = p.S(x1, mid, z + h), d = p.S(x0, mid, z + h);
        p.Quad(LerpV(a, d, 0.5f), LerpV(b, c, 0.5f), c, d, RGB(0.96f, 0.98f, 1.0f));
        p.Line(LerpV(a, d, 0.5f), LerpV(b, c, 0.5f), 1.2f, RGB(0.72f, 0.80f, 0.92f));
    }

    void HipRoof(gfx::Painter& p, float x0, float y0, float x1, float y1, float z, float h, Color col, bool snow = true) {
        Vec2 apex = p.S((x0 + x1) / 2, (y0 + y1) / 2, z + h);
        Vec2 a = p.S(x0, y1, z), b = p.S(x1, y1, z), c = p.S(x1, y0, z);
        p.Tri(a, b, apex, col);
        p.Tri(b, c, apex, Mul(col, 0.66f));
        p.Line(a, b, 1.4f, Mul(col, 0.5f)); p.Line(b, c, 1.4f, Mul(col, 0.4f));
        for (int k = 1; k < 4; ++k) { float t = k / 4.f; p.Line(LerpV(a, apex, t), LerpV(b, apex, t), 1.f, Alpha(Mul(col, 0.55f), 0.5f)); }
        if (snow) { p.Tri(LerpV(a, apex, 0.55f), LerpV(b, apex, 0.55f), apex, RGB(0.96f, 0.98f, 1.0f)); p.Tri(LerpV(b, apex, 0.55f), LerpV(c, apex, 0.55f), apex, RGB(0.80f, 0.86f, 0.95f)); }
    }

    void Wall(gfx::Painter& p, int gx, int gy) {
        const float H = Z(27.f);
        bool nN = WallLike(At(gx, gy - 1)), nS = WallLike(At(gx, gy + 1)), nW = WallLike(At(gx - 1, gy)), nE = WallLike(At(gx + 1, gy));
        const float a = 0.25f, b = 0.75f;
        auto armX = [&](float x0, float x1) {                 // arm along gx
            p.Prism(x0, gy + a, x1, gy + b, 0, H, stoneTop(), stoneL(), stoneR(), true, mortar());
            for (int k = 0; k < 2; ++k) { float u = x0 + 0.08f + k * 0.2f; p.Prism(u, gy + b - 0.08f, u + 0.09f, gy + b, H, H + Z(5), stoneTop(), stoneL(), stoneR()); }
        };
        auto armY = [&](float y0, float y1) {
            p.Prism(gx + a, y0, gx + b, y1, 0, H, stoneTop(), stoneL(), stoneR(), true, mortar());
            for (int k = 0; k < 2; ++k) { float u = y0 + 0.08f + k * 0.2f; p.Prism(gx + b - 0.08f, u, gx + b, u + 0.09f, H, H + Z(5), stoneTop(), stoneL(), stoneR()); }
        };
        if (nN) armY((float)gy, gy + 0.5f);
        if (nW) armX((float)gx, gx + 0.5f);
        p.Prism(gx + a, gy + a, gx + b, gy + b, 0, H, stoneTop(), stoneL(), stoneR(), true, mortar());
        if (nE) armX(gx + 0.5f, gx + 1.f);
        if (nS) armY(gy + 0.5f, gy + 1.f);
    }

    void RoundTower(gfx::Painter& p, int gx, int gy, float r, float h, float roofH, Color roof, const Bld& b) {
        Vec2 c = p.S(gx + 0.5f, gy + 0.5f);
        float R = r * kTW * 0.7071f;
        p.Cylinder(c.x, c.y, R, 0, h, stoneL(), stoneTop(), true, mortar());
        for (int k = -1; k <= 1; ++k) {
            float a = kPiHalf + k * 0.7f;
            float sx = c.x + R * std::cos(a), sy = c.y - h * 0.55f + R * 0.5f * std::sin(a);
            p.Fill(sx - 1.5f, sy - 5, 3, 9, RGB(0.10f, 0.08f, 0.07f));
        }
        p.Cone(c.x, c.y, R + 4, h, roofH, roof);
        Flag(p, c.x, c.y - h - roofH, 14, RGB(0.20f, 0.35f, 0.85f), 0.f);
        (void)b;
    }

    void Gate(gfx::Painter& p, int gx, int gy) {
        const float H = Z(36.f);
        float x0 = gx + 0.08f, x1 = gx + 0.92f, y0 = gy + 0.08f, y1 = gy + 0.92f;
        p.Prism(x0, y0, x1, y1, 0, H, stoneTop(), stoneL(), stoneR(), true, mortar());
        auto arch = [&](Vec2 A, Vec2 B) {
            auto at = [&](float t, float z) { Vec2 q = LerpV(A, B, t); return Vec2{ q.x, q.y - Z(z) }; };
            const Color dark = RGB(0.06f, 0.05f, 0.05f);
            p.Quad(at(0.25f, 0), at(0.75f, 0), at(0.75f, 15), at(0.25f, 15), dark);
            p.Quad(at(0.25f, 15), at(0.75f, 15), at(0.68f, 21), at(0.32f, 21), dark);
            p.Quad(at(0.32f, 21), at(0.68f, 21), at(0.55f, 24), at(0.45f, 24), dark);
            for (int k = 1; k < 6; ++k) p.Line(at(0.25f + 0.5f * k / 6, 0), at(0.25f + 0.5f * k / 6, 20), 1.2f, RGB(0.35f, 0.28f, 0.2f));
        };
        arch(p.S(x0, y1, 0), p.S(x1, y1, 0));
        arch(p.S(x1, y1, 0), p.S(x1, y0, 0));
        for (int k = 0; k < 4; ++k) { float u = 0.18f + 0.22f * k; p.Prism(gx + u, y1 - 0.1f, gx + u + 0.12f, y1, H, H + Z(6), stoneTop(), stoneL(), stoneR()); }
        Vec2 top = p.S(gx + 0.5f, gy + 0.5f, H + Z(6));
        Flag(p, top.x, top.y, 24, RGB(0.85f, 0.14f, 0.12f), (float)(gx + gy));
    }

    void Keep(gfx::Painter& p, int gx, int gy) {
        Vec2 c0 = p.S(gx + 0.5f, gy + 0.5f);
        p.Ellipse(c0.x, c0.y + 8, 100, 46, RGB(0.35f, 0.42f, 0.58f, 0.35f), 18);
        const Color gt = RGB(0.82f, 0.82f, 0.88f), gl = RGB(0.64f, 0.64f, 0.72f), gr = RGB(0.44f, 0.44f, 0.54f), mo = RGB(0.2f, 0.2f, 0.28f, 0.45f);
        const Color tur = RGB(0.82f, 0.24f, 0.32f);
        auto turret = [&](float u, float v, float R, float h) {
            Vec2 c = p.S(gx + u, gy + v);
            p.Cylinder(c.x, c.y, R, 0, h, gl, gt, true, mo, 12);
            p.Cone(c.x, c.y, R + 4, h, h * 0.62f, tur, 12);
            p.Tri({ c.x - R * 0.6f, c.y - h - h * 0.62f * 0.35f }, { c.x + R * 0.6f, c.y - h - h * 0.62f * 0.35f }, { c.x, c.y - h - h * 0.62f }, RGB(0.96f, 0.98f, 1.0f));
        };
        turret(-0.02f, -0.02f, 15, Z(84));
        turret(1.02f, -0.02f, 14, Z(70));
        turret(-0.02f, 1.02f, 14, Z(70));
        p.Prism(gx + 0.0f, gy + 0.0f, gx + 1.0f, gy + 1.0f, 0, Z(56), gt, gl, gr, true, mo);
        for (int k = 0; k < 4; ++k) {                                      // crenels
            float u = 0.08f + k * 0.26f;
            p.Prism(gx + u, gy + 0.9f, gx + u + 0.12f, gy + 1.0f, Z(56), Z(64), gt, gl, gr);
            p.Prism(gx + 0.9f, gy + u, gx + 1.0f, gy + u + 0.12f, Z(56), Z(64), gt, gl, gr);
        }
        p.Prism(gx + 0.28f, gy + 0.28f, gx + 0.74f, gy + 0.74f, Z(56), Z(94), gt, gl, gr, true, mo);
        HipRoof(p, gx + 0.22f, gy + 0.22f, gx + 0.80f, gy + 0.80f, Z(94), Z(40), tur);
        Vec2 d0 = p.S(gx + 0.5f, gy + 1.0f, 0);
        p.Quad({ d0.x - 11, d0.y }, { d0.x + 11, d0.y }, { d0.x + 11, d0.y - Z(24) }, { d0.x - 11, d0.y - Z(24) }, RGB(0.18f, 0.11f, 0.07f));
        p.Quad({ d0.x - 11, d0.y - Z(24) }, { d0.x + 11, d0.y - Z(24) }, { d0.x + 6, d0.y - Z(32) }, { d0.x - 6, d0.y - Z(32) }, RGB(0.18f, 0.11f, 0.07f));
        for (int k = -1; k <= 1; k += 2) {
            float bx = d0.x + k * 30.f, by = d0.y - Z(38), sway = std::sin(t_ * 2.5f + k) * 1.5f;
            p.Quad({ bx - 6, by - 14 }, { bx + 6, by - 14 }, { bx + 6 + sway, by + 12 }, { bx - 6 + sway, by + 12 }, RGB(0.18f, 0.32f, 0.78f));
            p.Star(bx + sway * 0.5f, by - 2, 4.5f, RGB(0.98f, 0.80f, 0.20f));
        }
        Vec2 top = p.S(gx + 0.5f, gy + 0.5f, Z(134));
        Flag(p, top.x, top.y, 24, RGB(0.85f, 0.14f, 0.12f), 1.3f);
    }

    void Cathedral(gfx::Painter& p, int gx, int gy) {
        Color wall = RGB(0.90f, 0.87f, 0.80f);
        p.Prism(gx + 0.10f, gy + 0.22f, gx + 0.90f, gy + 0.82f, 0, Z(26), wall, Mul(wall, 0.95f), Mul(wall, 0.7f), true, Alpha(mortar(), 0.35f));
        Gable(p, gx + 0.06f, gy + 0.16f, gx + 0.94f, gy + 0.88f, Z(26), Z(20), RGB(0.34f, 0.42f, 0.62f), RGB(0.18f, 0.22f, 0.36f), wall);
        // bell tower with golden spire
        p.Prism(gx + 0.12f, gy + 0.55f, gx + 0.42f, gy + 0.85f, 0, Z(56), wall, Mul(wall, 0.95f), Mul(wall, 0.68f), true, Alpha(mortar(), 0.4f));
        Vec2 A = p.S(gx + 0.12f, gy + 0.85f, 0), B = p.S(gx + 0.42f, gy + 0.85f, 0);
        auto at = [&](float t, float z) { Vec2 q = LerpV(A, B, t); return Vec2{ q.x, q.y - Z(z) }; };
        p.Quad(at(0.3f, 36), at(0.7f, 36), at(0.7f, 50), at(0.3f, 50), RGB(0.14f, 0.12f, 0.16f));
        p.Disc(at(0.5f, 20).x, at(0.5f, 20).y, 4.5f, RGB(0.95f, 0.78f, 0.25f));          // rose window
        HipRoof(p, gx + 0.08f, gy + 0.51f, gx + 0.46f, gy + 0.89f, Z(56), Z(46), RGB(0.98f, 0.78f, 0.18f), false);
        Vec2 top = p.S(gx + 0.27f, gy + 0.70f, Z(56 + 46));
        p.Line(top, { top.x, top.y - 10 }, 2.f, RGB(1.f, 0.9f, 0.4f));
        p.Line({ top.x - 4, top.y - 7 }, { top.x + 4, top.y - 7 }, 2.f, RGB(1.f, 0.9f, 0.4f));
        Vec2 d = LerpV(p.S(gx + 0.5f, gy + 0.82f, 0), p.S(gx + 0.9f, gy + 0.82f, 0), 0.5f);
        p.Quad({ d.x - 4, d.y }, { d.x + 4, d.y }, { d.x + 4, d.y - 11 }, { d.x - 4, d.y - 11 }, RGB(0.30f, 0.18f, 0.09f));
    }

    void Barracks(gfx::Painter& p, int gx, int gy) {
        Color wl = RGB(0.78f, 0.68f, 0.56f);
        p.Prism(gx + 0.08f, gy + 0.2f, gx + 0.92f, gy + 0.82f, 0, Z(22), wl, wl, Mul(wl, 0.7f));
        Vec2 A = p.S(gx + 0.08f, gy + 0.82f, 0), B = p.S(gx + 0.92f, gy + 0.82f, 0);
        auto at = [&](float t, float z) { Vec2 q = LerpV(A, B, t); return Vec2{ q.x, q.y - Z(z) }; };
        for (float t : { 0.f, 0.33f, 0.66f, 1.f }) p.Line(at(t, 0), at(t, 22), 2.f, RGB(0.36f, 0.22f, 0.10f));
        p.Quad(at(0.38f, 0), at(0.62f, 0), at(0.62f, 12), at(0.38f, 12), RGB(0.25f, 0.15f, 0.08f));
        Gable(p, gx + 0.04f, gy + 0.14f, gx + 0.96f, gy + 0.88f, Z(22), Z(18), RGB(0.82f, 0.22f, 0.18f), RGB(0.42f, 0.10f, 0.08f), wl);
        // weapon rack with swords
        Vec2 r = p.S(gx + 0.88f, gy + 0.86f);
        for (int k = 0; k < 3; ++k) p.Line({ r.x - 4 + k * 4, r.y }, { r.x - 5 + k * 4, r.y - 13 }, 1.5f, RGB(0.85f, 0.88f, 0.95f));
        Vec2 f = p.S(gx + 0.5f, gy + 0.5f, Z(40));
        Flag(p, f.x, f.y, 22, RGB(0.18f, 0.34f, 0.85f), gx * 0.5f);
    }

    void Stables(gfx::Painter& p, int gx, int gy) {
        Color wood = RGB(0.62f, 0.44f, 0.26f);
        p.Prism(gx + 0.1f, gy + 0.22f, gx + 0.9f, gy + 0.78f, 0, Z(14), wood, wood, Mul(wood, 0.7f));
        p.Quad(p.S(gx + 0.15f, gy + 0.78f, 0), p.S(gx + 0.55f, gy + 0.78f, 0), p.S(gx + 0.55f, gy + 0.78f, Z(11)), p.S(gx + 0.15f, gy + 0.78f, Z(11)), RGB(0.16f, 0.10f, 0.07f));
        Gable(p, gx + 0.05f, gy + 0.16f, gx + 0.95f, gy + 0.84f, Z(14), Z(14), RGB(0.55f, 0.36f, 0.20f), RGB(0.28f, 0.17f, 0.09f), wood);
        // horse in the paddock
        Vec2 h = p.S(gx + 0.78f, gy + 0.95f);
        p.Ellipse(h.x, h.y - 7, 8, 4.5f, RGB(0.55f, 0.32f, 0.16f), 10);
        p.Quad({ h.x + 5, h.y - 9 }, { h.x + 9, h.y - 16 }, { h.x + 12, h.y - 14 }, { h.x + 8, h.y - 8 }, RGB(0.55f, 0.32f, 0.16f));
        for (float lx : { -5.f, -2.f, 3.f, 6.f }) p.Line({ h.x + lx, h.y - 5 }, { h.x + lx, h.y }, 1.6f, RGB(0.3f, 0.18f, 0.1f));
        for (int k = 0; k < 4; ++k) { Vec2 f = p.S(gx + 0.55f + k * 0.14f, gy + 0.98f); p.Line(f, { f.x, f.y - 6 }, 1.5f, RGB(0.4f, 0.28f, 0.14f)); }
    }

    void House(gfx::Painter& p, int gx, int gy) {
        float h = Hash01(gx * 13 + gy * 7);
        float w = 0.70f + 0.2f * Hash01(gx * 5 + gy * 11), d = 0.64f + 0.2f * Hash01(gx * 3 + gy * 17);
        float x0 = gx + 0.5f - w / 2, x1 = gx + 0.5f + w / 2, y0 = gy + 0.5f - d / 2, y1 = gy + 0.5f + d / 2;
        float wall = Z(h > 0.55f ? 32.f : 22.f);
        Color pl = Plaster(Hash01(gx * 29 + gy * 3));
        Color roof = RoofColor(Hash01(gx * 7 + gy * 23));
        p.Prism(x0, y0, x1, y1, 0, wall, pl, pl, Mul(pl, 0.72f));
        Vec2 A = p.S(x0, y1, 0), B = p.S(x1, y1, 0);
        const Color wood = RGB(0.38f, 0.24f, 0.12f);
        auto at = [&](float t, float z) { Vec2 q = LerpV(A, B, t); return Vec2{ q.x, q.y - z }; };
        for (float t : { 0.f, 0.5f, 1.f }) p.Line(at(t, 0), at(t, wall), 1.6f, wood);
        p.Line(at(0, wall * 0.5f), at(1, wall * 0.5f), 1.4f, wood);
        p.Quad(at(0.12f, 0), at(0.34f, 0), at(0.34f, Z(10)), at(0.12f, Z(10)), RGB(0.30f, 0.18f, 0.09f));
        float lit = 0.88f + 0.06f * std::sin(t_ * 3 + h * 9);
        p.Quad(at(0.6f, wall * 0.45f), at(0.85f, wall * 0.45f), at(0.85f, wall * 0.8f), at(0.6f, wall * 0.8f), RGB(1.f, lit, 0.5f));
        if (h < 0.5f) Gable(p, x0 - 0.05f, y0 - 0.04f, x1 + 0.05f, y1 + 0.04f, wall, Z(14), roof, Mul(roof, 0.55f), pl);
        else HipRoof(p, x0 - 0.05f, y0 - 0.05f, x1 + 0.05f, y1 + 0.05f, wall, Z(15), roof);
        if (h > 0.3f && h < 0.75f) {
            p.Prism(x0 + 0.1f, y0 + 0.1f, x0 + 0.2f, y0 + 0.2f, wall + Z(4), wall + Z(20), stoneTop(), stoneL(), stoneR());
            Vec2 ch = p.S(x0 + 0.15f, y0 + 0.15f, wall + Z(20));
            Smoke(p, ch.x, ch.y, h * 5, 0.6f);
        }
    }

    void Smithy(gfx::Painter& p, int gx, int gy) {
        p.Prism(gx + 0.14f, gy + 0.2f, gx + 0.86f, gy + 0.8f, 0, Z(16), stoneTop(), stoneL(), stoneR(), true, mortar());
        Vec2 A = p.S(gx + 0.14f, gy + 0.8f, 0), B = p.S(gx + 0.86f, gy + 0.8f, 0);
        auto at = [&](float t, float z) { Vec2 q = LerpV(A, B, t); return Vec2{ q.x, q.y - Z(z) }; };
        float fl = 0.75f + 0.25f * std::sin(t_ * 11.f);
        p.Quad(at(0.14f, 0), at(0.50f, 0), at(0.50f, 10), at(0.14f, 10), RGB(0.12f, 0.06f, 0.04f));
        p.Quad(at(0.20f, 0), at(0.44f, 0), at(0.44f, 6), at(0.20f, 6), RGB(1.0f, 0.45f + 0.3f * fl, 0.08f));
        p.Fill(at(0.62f, 0).x, at(0.62f, 0).y - 4, 8, 4, RGB(0.25f, 0.25f, 0.28f));
        Gable(p, gx + 0.08f, gy + 0.14f, gx + 0.92f, gy + 0.86f, Z(16), Z(14), RGB(0.33f, 0.36f, 0.44f), RGB(0.15f, 0.16f, 0.2f), stoneL());
        p.Prism(gx + 0.64f, gy + 0.3f, gx + 0.76f, gy + 0.42f, Z(18), Z(38), stoneTop(), stoneL(), stoneR(), true, mortar());
        Vec2 ch = p.S(gx + 0.70f, gy + 0.36f, Z(38));
        Smoke(p, ch.x, ch.y, 2.2f, 0.9f);
        for (int k = 0; k < 3; ++k) {
            float a = std::fmod(t_ * 1.6f + k * 0.3f, 1.f);
            p.Fill(at(0.3f, 4).x + (k - 1.f) * 4 + a * 8, at(0.3f, 4).y - a * 14, 2, 2, RGB(1, 0.8f, 0.2f, 1 - a));
        }
    }

    void Windmill(gfx::Painter& p, int gx, int gy) {
        Vec2 c = p.S(gx + 0.5f, gy + 0.55f);
        p.Cylinder(c.x, c.y, 18, 0, Z(44), RGB(0.92f, 0.86f, 0.72f), RGB(0.9f, 0.85f, 0.7f), false);
        p.Cone(c.x, c.y, 21, Z(44), Z(26), RGB(0.58f, 0.37f, 0.18f));
        Vec2 hub{ c.x + 3, c.y - Z(40) };
        p.Quad({ c.x - 4, c.y + 10 }, { c.x + 4, c.y + 10 }, { c.x + 4, c.y - 2 }, { c.x - 4, c.y - 2 }, RGB(0.30f, 0.18f, 0.09f));
        for (int k = 0; k < 4; ++k) {
            float ang = t_ * 1.1f + k * kPiHalf, dx = std::cos(ang), dy = std::sin(ang);
            p.RotRect(hub.x + dx * 16, hub.y + dy * 16, 32, 2.6f, ang, RGB(0.45f, 0.30f, 0.15f));
            p.RotRect(hub.x + dx * 20 - dy * 4, hub.y + dy * 20 + dx * 4, 17, 7, ang, RGB(0.96f, 0.93f, 0.84f));
        }
        p.Disc(hub.x, hub.y, 3.6f, RGB(0.28f, 0.18f, 0.1f));
    }

    void Farm(gfx::Painter& p, int gx, int gy) {
        for (int r = 0; r < 4; ++r)
            for (int k = 0; k < 5; ++k) {
                Vec2 q = p.S(gx + 0.16f + r * 0.22f, gy + 0.12f + k * 0.18f);
                float sway = std::sin(t_ * 2.2f + r + k * 0.7f) * 1.4f;
                p.Tri({ q.x - 2.5f, q.y }, { q.x + 2.5f, q.y }, { q.x + sway, q.y - 8 }, RGB(0.25f, 0.60f, 0.15f));
                p.Tri({ q.x - 1, q.y }, { q.x + 4, q.y }, { q.x + 2.5f + sway, q.y - 6 }, RGB(0.55f, 0.78f, 0.22f));
            }
        Vec2 s = p.S(gx + 0.88f, gy + 0.15f);
        p.Line({ s.x, s.y }, { s.x, s.y - 18 }, 1.8f, RGB(0.4f, 0.26f, 0.12f));
        p.Line({ s.x - 7, s.y - 13 }, { s.x + 7, s.y - 13 }, 1.8f, RGB(0.4f, 0.26f, 0.12f));
        p.Disc(s.x, s.y - 20, 3.2f, RGB(0.9f, 0.75f, 0.4f));
    }

    void Quarry(gfx::Painter& p, int gx, int gy) {
        const Color rockTop = RGB(0.80f, 0.82f, 0.86f), rockL = RGB(0.62f, 0.64f, 0.70f), rockR = RGB(0.46f, 0.48f, 0.54f);
        p.Prism(gx + 0.55f, gy + 0.10f, gx + 0.92f, gy + 0.45f, 0, Z(16), rockTop, rockL, rockR);
        p.Prism(gx + 0.12f, gy + 0.15f, gx + 0.42f, gy + 0.42f, 0, Z(10), rockTop, rockL, rockR);
        p.Prism(gx + 0.15f, gy + 0.55f, gx + 0.45f, gy + 0.85f, 0, Z(8), RGB(0.92f, 0.88f, 0.78f), RGB(0.80f, 0.75f, 0.64f), RGB(0.6f, 0.55f, 0.46f), true, mortar());
        p.Prism(gx + 0.60f, gy + 0.62f, gx + 0.90f, gy + 0.9f, 0, Z(8), RGB(0.92f, 0.88f, 0.78f), RGB(0.80f, 0.75f, 0.64f), RGB(0.6f, 0.55f, 0.46f), true, mortar());
        Vec2 w = p.S(gx + 0.5f, gy + 0.55f);
        float swing = std::sin(t_ * 5.f);
        p.Soldier(w.x, w.y, 0.8f, RGB(0.55f, 0.35f, 0.18f), RGB(0.42f, 0.28f, 0.16f), RGB(0.95f, 0.8f, 0.65f), 0.f, false, 3);
        p.Line({ w.x + 3, w.y - 11 }, { w.x + 10, w.y - 15 + swing * 7 }, 1.8f, RGB(0.4f, 0.28f, 0.15f));
    }

    void Ballista(gfx::Painter& p, const Bld& b) {
        int gx = b.gx, gy = b.gy;
        p.Prism(gx + 0.2f, gy + 0.2f, gx + 0.8f, gy + 0.8f, 0, Z(36), RGB(0.70f, 0.52f, 0.30f), RGB(0.64f, 0.46f, 0.26f), RGB(0.44f, 0.30f, 0.16f));
        Vec2 A = p.S(gx + 0.2f, gy + 0.8f, 0), B = p.S(gx + 0.8f, gy + 0.8f, 0);
        for (int k = 1; k < 4; ++k) p.Line(LerpV(A, B, k / 4.f), { LerpV(A, B, k / 4.f).x, LerpV(A, B, k / 4.f).y - Z(36) }, 1.4f, RGB(0.33f, 0.2f, 0.1f));
        Vec2 c = p.S(gx + 0.5f, gy + 0.5f, Z(40));
        p.Ellipse(c.x, c.y, 17, 8, RGB(0.58f, 0.42f, 0.24f), 10);
        float a = b.aim;
        p.Line({ c.x - std::cos(a) * 9, c.y - 5 - std::sin(a) * 4 }, { c.x + std::cos(a) * 14, c.y - 5 + std::sin(a) * 6 }, 2.6f, RGB(0.25f, 0.18f, 0.10f));
        p.Line({ c.x - 8, c.y - 12 }, { c.x + 8, c.y + 0 }, 2.f, RGB(0.7f, 0.7f, 0.74f));
        Flag(p, c.x, c.y - 6, 20, RGB(0.95f, 0.82f, 0.22f), gx * 0.7f);
    }

    void Market(gfx::Painter& p, int gx, int gy) {
        const Color aw[3][2] = { { RGB(0.85f, 0.2f, 0.2f), RGB(0.98f, 0.95f, 0.9f) }, { RGB(0.2f, 0.4f, 0.85f), RGB(0.98f, 0.95f, 0.9f) }, { RGB(0.95f, 0.7f, 0.15f), RGB(0.98f, 0.95f, 0.9f) } };
        for (int s = 0; s < 3; ++s) {
            float x0 = gx + 0.06f + s * 0.31f, x1 = x0 + 0.27f, y0 = gy + 0.3f + 0.1f * (s & 1), y1 = y0 + 0.4f;
            p.Prism(x0, y0, x1, y1, 0, Z(12), RGB(0.7f, 0.5f, 0.3f), RGB(0.62f, 0.44f, 0.26f), RGB(0.45f, 0.3f, 0.17f));
            Vec2 a = p.S(x0 - 0.03f, y1 + 0.06f, Z(26)), b = p.S(x1 + 0.03f, y1 + 0.06f, Z(26)), c = p.S(x1 + 0.03f, y0, Z(34)), d = p.S(x0 - 0.03f, y0, Z(34));
            for (int k = 0; k < 4; ++k) {
                float t0 = k / 4.f, t1 = (k + 1) / 4.f;
                p.Quad(LerpV(a, b, t0), LerpV(a, b, t1), LerpV(d, c, t1), LerpV(d, c, t0), aw[s][k & 1]);
            }
            Vec2 g = p.S((x0 + x1) / 2, y1, Z(12));
            p.Disc(g.x - 3, g.y - 2, 2.6f, RGB(0.9f, 0.2f, 0.15f)); p.Disc(g.x + 3, g.y - 2, 2.6f, RGB(0.95f, 0.75f, 0.2f));
        }
    }

    void Lumber(gfx::Painter& p, int gx, int gy) {
        p.Prism(gx + 0.1f, gy + 0.12f, gx + 0.6f, gy + 0.55f, 0, Z(14), RGB(0.64f, 0.46f, 0.26f), RGB(0.6f, 0.42f, 0.24f), RGB(0.42f, 0.28f, 0.15f));
        Gable(p, gx + 0.06f, gy + 0.08f, gx + 0.64f, gy + 0.6f, Z(14), Z(12), RGB(0.45f, 0.3f, 0.17f), RGB(0.25f, 0.15f, 0.08f), RGB(0.6f, 0.42f, 0.24f));
        for (int r = 0; r < 3; ++r)
            for (int k = 0; k < 3 - r; ++k) {
                Vec2 q = p.S(gx + 0.5f + k * 0.14f + r * 0.07f, gy + 0.85f);
                p.Disc(q.x, q.y - 3 - r * 5, 4.2f, RGB(0.55f, 0.36f, 0.17f));
                p.Disc(q.x, q.y - 3 - r * 5, 2.4f, RGB(0.85f, 0.68f, 0.42f));
            }
    }

    void Vault(gfx::Painter& p, int gx, int gy) {
        p.Prism(gx + 0.15f, gy + 0.2f, gx + 0.85f, gy + 0.8f, 0, Z(24), stoneTop(), stoneL(), stoneR(), true, mortar());
        HipRoof(p, gx + 0.1f, gy + 0.15f, gx + 0.9f, gy + 0.85f, Z(24), Z(14), RGB(0.28f, 0.34f, 0.5f));
        Vec2 A = p.S(gx + 0.15f, gy + 0.8f, 0), B = p.S(gx + 0.85f, gy + 0.8f, 0);
        auto at = [&](float t, float z) { Vec2 q = LerpV(A, B, t); return Vec2{ q.x, q.y - Z(z) }; };
        p.Quad(at(0.3f, 0), at(0.7f, 0), at(0.7f, 14), at(0.3f, 14), RGB(0.9f, 0.7f, 0.15f));
        p.Quad(at(0.3f, 0), at(0.5f, 0), at(0.5f, 14), at(0.3f, 14), RGB(0.7f, 0.5f, 0.08f));
        Vec2 g = p.S(gx + 0.5f, gy + 0.95f);
        for (int k = 0; k < 5; ++k) p.Disc(g.x - 8 + k * 4, g.y - 2 - (k % 2) * 3, 3.2f, RGB(1.f, 0.82f, 0.2f));
        float tw = std::fmod(t_ * 1.3f, 1.f);
        p.Star(g.x - 4, g.y - 8, 4 * (1 - tw), RGB(1, 1, 0.8f, 1 - tw));
    }

    void Cannon(gfx::Painter& p, const Bld& b) {
        Vec2 c = p.S(b.gx + 0.5f, b.gy + 0.5f);
        p.Cylinder(c.x, c.y, 18, 0, Z(18), stoneL(), stoneTop(), true, mortar(), 12);
        float a = b.aim;
        Vec2 base{ c.x, c.y - Z(22) };
        p.Line(base, { base.x + std::cos(a) * 16, base.y + std::sin(a) * 8 - 3 }, 7.f, RGB(0.14f, 0.14f, 0.17f));
        p.Disc(base.x, base.y, 7.f, RGB(0.2f, 0.2f, 0.24f));
        if (b.cd > 2.1f) p.Star(base.x + std::cos(a) * 20, base.y + std::sin(a) * 10 - 3, 8, RGB(1.f, 0.8f, 0.3f));
    }

    void WatchTower(gfx::Painter& p, int gx, int gy) {
        Vec2 c = p.S(gx + 0.5f, gy + 0.5f);
        float R = 0.30f * kTW * 0.7071f;
        p.Cylinder(c.x, c.y, R, 0, Z(46), stoneL(), stoneTop(), true, mortar());
        p.Cone(c.x, c.y, R + 4, Z(46), Z(28), RGB(0.30f, 0.45f, 0.82f));
        Flag(p, c.x, c.y - Z(74), 14, RGB(0.95f, 0.82f, 0.22f), gx * 0.7f);
    }

    void Prop(gfx::Painter& p, float gx, float gy, float h) {
        Vec2 c = p.S(gx + 0.5f, gy + 0.5f);
        if (h < 0.3f) {
            p.Cylinder(c.x, c.y, 6, 0, 9, RGB(0.62f, 0.40f, 0.18f), RGB(0.75f, 0.52f, 0.28f), false, Color{}, 10);
            p.Line({ c.x - 6, c.y - 3 }, { c.x + 6, c.y - 3 }, 1.2f, RGB(0.25f, 0.2f, 0.18f));
        } else if (h < 0.5f) {
            p.Prism(gx + 0.3f, gy + 0.3f, gx + 0.62f, gy + 0.62f, 0, Z(10), RGB(0.80f, 0.62f, 0.35f), RGB(0.68f, 0.50f, 0.26f), RGB(0.50f, 0.36f, 0.18f));
        } else if (h < 0.75f) {
            p.Ellipse(c.x, c.y + 3, 12, 5, RGB(0.1f, 0.25f, 0.05f, 0.3f), 10);
            p.Disc(c.x - 4, c.y - 4, 8, RGB(0.18f, 0.48f, 0.15f)); p.Disc(c.x + 4, c.y - 3, 7, RGB(0.24f, 0.58f, 0.19f));
        } else {   // little tree / well
            p.Ellipse(c.x + 3, c.y + 2, 12, 4, RGB(0.05f, 0.15f, 0.03f, 0.3f), 8);
            p.Fill(c.x - 2, c.y - 12, 4, 13, RGB(0.40f, 0.26f, 0.12f));
            p.Disc(c.x, c.y - 17, 10, RGB(0.17f, 0.50f, 0.16f)); p.Disc(c.x - 3, c.y - 21, 6, RGB(0.30f, 0.66f, 0.22f));
        }
    }

    void Tree(gfx::Painter& p, float x, float y, float seed) {
        float s = 0.9f + 0.4f * Hash01((int)seed * 3);
        p.Ellipse(x + 5, y + 3, 22 * s, 8 * s, RGB(0.45f, 0.55f, 0.70f, 0.35f), 12);
        p.Fill(x - 2.5f * s, y - 8 * s, 5 * s, 10 * s, RGB(0.34f, 0.22f, 0.12f));
        for (int k = 0; k < 4; ++k) {
            float w = (24 - k * 5) * s, yb = y - (6 + k * 14) * s, h = 22 * s, sw = std::sin(t_ * 1.2f + seed + k) * 1.2f;
            p.Tri({ x - w, yb }, { x + w, yb }, { x + sw, yb - h }, RGB(0.10f + 0.03f * k, 0.34f + 0.04f * k, 0.24f));
            p.Tri({ x - w * 0.72f, yb - h * 0.28f }, { x + w * 0.72f, yb - h * 0.28f }, { x + sw, yb - h }, RGB(0.96f, 0.98f, 1.0f));
        }
    }

    // ============================================================ effects
    void Flame(gfx::Painter& p, float x, float y, float s) {
        for (int k = 0; k < 3; ++k) {
            float h = (16 + 9 * std::sin(t_ * 14.f + k * 2.1f)) * s, w = (7 - k * 1.8f) * s, off = (k - 1) * 3.f * s;
            Color c = k == 0 ? RGB(1.0f, 0.32f, 0.05f) : (k == 1 ? RGB(1.0f, 0.62f, 0.10f) : RGB(1.0f, 0.95f, 0.45f));
            p.Tri({ x - w + off, y }, { x + w + off, y }, { x + std::sin(t_ * 9.f + k) * 2.f * s + off, y - h }, c);
        }
    }
    void Smoke(gfx::Painter& p, float x, float y, float seed, float size) {
        if (size <= 0.02f) return;
        for (int i = 0; i < 4; ++i) {
            float a = std::fmod(t_ * 0.45f + seed + i / 4.f, 1.f);
            float xx = x + std::sin(a * 6.f + seed * 9.f) * 6.f * size + a * 14.f * size;
            float yy = y - a * 50.f * size;
            p.Ellipse(xx, yy, (4.f + a * 11.f) * size, (4.f + a * 11.f) * size, RGB(0.38f, 0.38f, 0.42f, (1.f - a) * 0.5f), 9);
        }
    }
    void Flag(gfx::Painter& p, float x, float y, float h, Color col, float seed) {
        p.Line({ x, y }, { x, y - h }, 2.f, RGB(0.32f, 0.22f, 0.12f));
        float prevTop = y - h, prevBot = y - h + 9;
        for (int i = 1; i <= 4; ++i) {
            float wave = std::sin(t_ * 6.f + i * 0.9f + seed) * 2.f * i / 4.f;
            float nt = y - h + wave + i * 0.7f, nb = y - h + 9 + wave + i * 0.7f;
            p.Quad({ x + (i - 1) * 5.f, prevTop }, { x + i * 5.f, nt }, { x + i * 5.f, nb }, { x + (i - 1) * 5.f, prevBot }, Mul(col, 0.85f + 0.15f * (i & 1)));
            prevTop = nt; prevBot = nb;
        }
    }

    void DrawParticles(gfx::Painter& p) {
        for (auto& q : parts_) {
            float u = 1.f - q.life / q.maxLife;
            Vec2 s = p.S(q.x, q.y, q.z);
            switch (q.kind) {
            case 0: p.Ellipse(s.x, s.y, q.size * (0.5f + u), q.size * (0.5f + u), Alpha(q.col, q.col.a * (1 - u)), 9); break;
            case 1: p.Fill(s.x - 1.8f, s.y - 1.8f, 3.6f, 3.6f, Alpha(q.col, 1.f)); break;
            case 2: p.Ellipse(s.x, s.y, q.size * (0.3f + u * 1.4f), q.size * (0.3f + u * 1.4f) * 0.5f, Alpha(q.col, (1 - u) * 0.45f), 16); break;
            case 3: p.Star(s.x, s.y, q.size * (0.7f + 0.3f * std::sin(u * 20)), Alpha(q.col, 1 - u * u)); break;
            case 4: p.Star(s.x, s.y, q.size * (1 - u * 0.5f), Alpha(q.col, 1 - u)); break;
            }
        }
    }

    void DrawProjectiles(gfx::Painter& p) {
        for (auto& q : projs_) {
            if (q.delay > 0) { if (q.kind == 3) { Vec2 g = p.S(q.x1, q.y1); p.Ellipse(g.x, g.y, 10, 5, RGB(1.f, 0.4f, 0.1f, 0.25f), 10); } continue; }
            float u = std::min(1.f, q.t / q.dur);
            auto pos = [&](float uu) {
                float x = q.x0 + (q.x1 - q.x0) * uu, y = q.y0 + (q.y1 - q.y0) * uu;
                float z = q.z0 * (1 - uu) + std::sin(uu * gfx::kPi) * q.arc;
                return p.S(x, y, z);
            };
            Vec2 a = pos(u), b = pos(std::min(1.f, u + 0.05f));
            switch (q.kind) {
            case 0: p.Line(a, b, 2.2f, RGB(0.3f, 0.2f, 0.1f)); p.Disc(b.x, b.y, 1.8f, RGB(0.85f, 0.85f, 0.9f)); break;
            case 1: p.Disc(a.x, a.y, 4.f, RGB(0.12f, 0.12f, 0.14f)); break;
            case 2: p.Disc(a.x, a.y, 5.f, RGB(0.5f, 0.45f, 0.4f)); break;
            case 3: { Vec2 g = p.S(q.x1, q.y1); p.Ellipse(g.x, g.y, 10 + 8 * u, (10 + 8 * u) * 0.5f, RGB(1.f, 0.4f, 0.1f, 0.3f), 10);
                      p.Disc(a.x, a.y, 8.f, RGB(1.f, 0.5f, 0.1f)); p.Disc(a.x, a.y, 4.5f, RGB(1.f, 0.9f, 0.5f));
                      Vec2 tail = pos(std::max(0.f, u - 0.08f)); p.Line(tail, a, 6.f, RGB(1.f, 0.4f, 0.1f, 0.5f)); break; }
            }
        }
    }

    // ============================================================ units
    static float BaseScale(int t) { static const float v[kUT] = { 1.25f, 1.25f, 1.1f, 2.1f, 1.2f, 1.7f, 1.5f, 1.25f, 1.9f }; return v[t]; }
    static float IconMul(int t)   { static const float v[kUT] = { 2.0f, 2.0f, 1.45f, 1.2f, 1.6f, 1.45f, 1.35f, 2.0f, 1.6f }; return v[t]; }

    // x,y = ground position on screen. k = extra scale (icons use >1).
    void DrawUnitSprite(gfx::Painter& p, float x, float y, int type, float k, float phase, bool flip, float rage, float atk, float alpha = 1.f) {
        float s = BaseScale(type) * k, dir = flip ? -1.f : 1.f;
        const Color skin = RGB(0.95f, 0.78f, 0.62f);
        y -= std::sin(std::min(1.f, std::max(0.f, atk)) * gfx::kPi) * 2.f * s;
        auto A = [&](Color c) { c.a *= alpha; return c; };
        switch (type) {
        case kSword: {
            p.Soldier(x, y, s * 0.86f, A(RGB(0.18f, 0.38f, 0.92f)), A(RGB(0.30f, 0.52f, 0.98f)), A(skin), phase, flip, 0, A(RGB(0.93f, 0.93f, 0.97f)));
            if (atk > 0) p.Line({ x + 4 * s * dir, y - 12 * s }, { x + (5 + 8 * atk) * s * dir, y - (6 + 8 * atk) * s }, 1.6f * s, A(RGB(0.95f, 0.97f, 1.f)));
            break; }
        case kArcher: {
            p.Soldier(x, y, s * 0.86f, A(RGB(0.16f, 0.58f, 0.26f)), A(RGB(0.10f, 0.40f, 0.18f)), A(skin), phase, flip, 1);
            p.Tri({ x - 3.6f * s, y - 17 * s }, { x + 3.6f * s, y - 17 * s }, { x, y - 25 * s }, A(RGB(0.10f, 0.42f, 0.18f)));
            break; }
        case kKnight: {
            float bob = std::sin(phase * 1.2f) * 1.0f * s, sw = std::sin(phase) * 3.f * s;
            const Color horse = A(RGB(0.52f, 0.33f, 0.18f));
            for (float lx : { -7.f, -4.f, 4.f, 7.f }) p.Line({ x + lx * s, y - 7 * s }, { x + lx * s + sw * (lx > 0 ? 1 : -1), y }, 2.f * s, A(RGB(0.28f, 0.17f, 0.1f)));
            p.Ellipse(x, y - 9 * s + bob, 11 * s, 5.5f * s, horse, 12);
            p.Quad({ x + 7 * s * dir, y - 11 * s }, { x + 11 * s * dir, y - 19 * s }, { x + 14 * s * dir, y - 17 * s }, { x + 10 * s * dir, y - 9 * s }, horse);
            p.Ellipse(x + 14 * s * dir, y - 18 * s, 3.5f * s, 2.5f * s, horse, 8);
            p.Quad({ x - 5 * s, y - 13 * s }, { x + 5 * s, y - 13 * s }, { x + 5 * s, y - 11 * s }, { x - 5 * s, y - 11 * s }, A(RGB(0.75f, 0.12f, 0.12f)));
            p.Soldier(x - 1 * s * dir, y - 9 * s + bob, s * 0.72f, A(RGB(0.75f, 0.78f, 0.86f)), A(RGB(0.55f, 0.16f, 0.16f)), A(skin), 0, flip, 2);
            p.Line({ x + 3 * s * dir, y - 16 * s }, { x + 17 * s * dir, y - 25 * s }, 1.3f * s, A(RGB(0.85f, 0.85f, 0.9f)));
            break; }
        case kGiant: {
            p.Ellipse(x, y - 1, 9 * s, 3 * s, A(RGB(0, 0, 0, 0.0f)), 4);
            p.Soldier(x, y, s * 0.86f, A(RGB(0.82f, 0.42f, 0.14f)), A(RGB(0.45f, 0.26f, 0.12f)), A(RGB(0.9f, 0.68f, 0.5f)), phase, flip, 5);
            p.Fill(x - 3.3f * s, y - 18.5f * s, 6.6f * s, 3.5f * s, A(RGB(0.35f, 0.2f, 0.1f)));    // hair
            p.Quad({ x - 2 * s * dir, y - 12 * s }, { x + 10 * s * dir, y - 20 * s }, { x + 12 * s * dir, y - 17 * s }, { x, y - 9 * s }, A(RGB(0.45f, 0.3f, 0.15f)));
            p.Disc(x + 11 * s * dir, y - 19 * s, 3.4f * s, A(RGB(0.4f, 0.27f, 0.13f)));
            break; }
        case kCata: {
            float swing = std::max(0.f, atk);
            for (float wx : { -7.f, 7.f }) { p.Disc(x + wx * s, y - 3 * s, 4 * s, A(RGB(0.25f, 0.16f, 0.09f))); p.Disc(x + wx * s, y - 3 * s, 1.6f * s, A(RGB(0.6f, 0.45f, 0.25f))); }
            p.RotRect(x, y - 7 * s, 17 * s, 4 * s, 0, A(RGB(0.55f, 0.37f, 0.18f)));
            float ang = -1.9f + swing * 1.4f;
            Vec2 tip{ x + std::cos(ang) * 14 * s * dir, y - 8 * s + std::sin(ang) * 14 * s };
            p.Line({ x, y - 8 * s }, tip, 2.2f * s, A(RGB(0.45f, 0.30f, 0.15f)));
            if (swing < 0.5f) p.Disc(tip.x, tip.y, 2.6f * s, A(RGB(0.5f, 0.47f, 0.42f)));
            p.Soldier(x - 9 * s * dir, y, s * 0.48f, A(RGB(0.18f, 0.38f, 0.92f)), A(RGB(0.30f, 0.52f, 0.98f)), A(skin), phase, flip, 0);
            break; }
        case kKing: {
            if (rage > 0) p.Ellipse(x, y - 1, 13 * s, 5 * s, RGB(1.f, 0.8f, 0.2f, 0.45f + 0.2f * std::sin(phase * 3)), 14);
            p.Quad({ x - 4 * s, y - 12 * s }, { x + 4 * s, y - 12 * s }, { x + 6 * s - 3 * s * dir, y - 2 * s }, { x - 6 * s - 3 * s * dir, y - 2 * s }, A(RGB(0.75f, 0.1f, 0.12f)));
            p.Soldier(x, y, s * 0.86f, A(RGB(0.95f, 0.75f, 0.2f)), A(RGB(0.72f, 0.12f, 0.14f)), A(skin), phase, flip, 0, A(RGB(1.f, 0.95f, 0.7f)));
            for (int c = -1; c <= 1; ++c) p.Tri({ x + c * 2.2f * s - 1.2f * s, y - 18.5f * s }, { x + c * 2.2f * s + 1.2f * s, y - 18.5f * s }, { x + c * 2.2f * s, y - 23 * s }, A(RGB(1.f, 0.9f, 0.3f)));
            p.Line({ x + 3.5f * s * dir, y - 10 * s }, { x + 10 * s * dir, y - 21 * s }, 1.8f * s, A(RGB(1.f, 0.95f, 0.7f)));
            break; }
        case kMage: {
            float pulse = 0.7f + 0.3f * std::sin(phase * 2.f);
            p.Soldier(x, y, s * 0.86f, A(RGB(0.5f, 0.2f, 0.82f)), A(RGB(0.36f, 0.14f, 0.62f)), A(skin), phase, flip, 4);
            p.Tri({ x - 4.8f * s, y - 18.5f * s }, { x + 4.8f * s, y - 18.5f * s }, { x + 1.5f * s * dir, y - 29 * s }, A(RGB(0.4f, 0.15f, 0.7f)));
            p.Star(x, y - 22 * s, 1.8f * s, A(RGB(1.f, 0.9f, 0.3f)));
            p.Line({ x - 5 * s * dir, y - 3 * s }, { x - 6 * s * dir, y - 22 * s }, 1.4f * s, A(RGB(0.45f, 0.3f, 0.15f)));
            p.Disc(x - 6 * s * dir, y - 23 * s, 3.2f * s * pulse, A(RGB(0.4f, 0.8f, 1.f)));
            break; }
        case kCross: {
            // Crossbowman: archer build in the Crossbowman's blue-grey, wide-brim hat and a
            // crossbow held level so he reads apart from the green Archer at a glance.
            p.Soldier(x, y, s * 0.86f, A(RGB(0.26f, 0.30f, 0.52f)), A(RGB(0.15f, 0.18f, 0.34f)), A(skin), phase, flip, 1);
            p.Fill(x - 5.4f * s, y - 19.2f * s, 10.8f * s, 1.7f * s, A(RGB(0.20f, 0.23f, 0.36f)));   // brim
            p.Quad({ x - 2.6f * s, y - 22.6f * s }, { x + 2.6f * s, y - 22.6f * s }, { x + 1.9f * s, y - 19.1f * s }, { x - 1.9f * s, y - 19.1f * s }, A(RGB(0.24f, 0.28f, 0.44f)));
            p.Line({ x - 1 * s, y - 13.5f * s }, { x + 7 * s * dir, y - 13.5f * s }, 1.7f * s, A(RGB(0.38f, 0.24f, 0.12f)));  // stock
            p.Line({ x + 5 * s * dir, y - 16 * s }, { x + 5 * s * dir, y - 11 * s }, 1.6f * s, A(RGB(0.52f, 0.36f, 0.18f)));  // bow limbs
            if (atk > 0) p.Line({ x + 6 * s * dir, y - 13.5f * s }, { x + (9 + 11 * atk) * s * dir, y - 13.5f * s }, 1.1f * s, A(RGB(0.92f, 0.92f, 0.96f)));
            break; }
        case kRam: {
            // Battering Ram: a wheeled frame under a hide roof with the log and iron head out
            // front. The log lunges on each hit so the squad reads as working the gate.
            float lunge = std::max(0.f, atk) * 6.f * dir;
            for (float wx : { -8.f, 0.f, 8.f }) { p.Disc(x + wx * s, y - 3.f * s, 3.6f * s, A(RGB(0.26f, 0.17f, 0.10f))); p.Disc(x + wx * s, y - 3.f * s, 1.3f * s, A(RGB(0.58f, 0.42f, 0.23f))); }
            p.RotRect(x, y - 8.f * s, 21 * s, 5.f * s, 0, A(RGB(0.50f, 0.33f, 0.16f)));            // frame
            p.Quad({ x - 10.5f * s, y - 10.5f * s }, { x + 10.5f * s, y - 10.5f * s }, { x + 7.f * s, y - 20.f * s }, { x - 7.f * s, y - 20.f * s }, A(RGB(0.66f, 0.24f, 0.18f)));   // hide cover
            p.Quad({ x - 7.f * s, y - 20.f * s }, { x + 7.f * s, y - 20.f * s }, { x + 4.5f * s, y - 23.f * s }, { x - 4.5f * s, y - 23.f * s }, A(RGB(0.80f, 0.34f, 0.22f)));
            p.Line({ x - 7.f * s, y - 14.f * s }, { x + 9.f * s + lunge, y - 14.f * s }, 3.f * s, A(RGB(0.42f, 0.27f, 0.13f)));
            p.Disc(x + 9.f * s + lunge, y - 14.f * s, 2.7f * s, A(RGB(0.58f, 0.60f, 0.64f)));
            p.Soldier(x - 4.f * s * dir, y, s * 0.40f, A(RGB(0.18f, 0.38f, 0.92f)), A(RGB(0.30f, 0.52f, 0.98f)), A(skin), phase, flip, 6);
            break; }
        }
    }

    void DrawUnit(gfx::Painter& p, int i) {
        const Unit& u = units_[i];
        Vec2 sp = p.S(u.x, u.y);
        if (!u.alive) {
            float a = std::max(0.f, 1.f - u.deadT / 1.2f);
            p.RotRect(sp.x, sp.y - 3, 16, 7, 0.1f, RGB(0.18f, 0.36f, 0.85f, a));
            p.Disc(sp.x + 9, sp.y - 3, 3.f, RGB(0.9f, 0.72f, 0.6f, a));
            return;
        }
        float w = St(u.type).hero ? 15.f : (u.type == kGiant ? 14.f : 9.f);
        p.Ellipse(sp.x, sp.y, w, w * 0.45f, RGB(0.15f, 0.45f, 1.f, 0.40f), 12);
        p.Ellipse(sp.x, sp.y, w * 0.6f, w * 0.27f, RGB(0, 0, 0, 0.28f), 10);
        DrawUnitSprite(p, sp.x, sp.y, u.type, 1.f, u.phase, u.flip, u.rage, u.atk);
        if (u.type == kKing && rallyEndT_ > t_) {
            float s = BaseScale(kKing) * 1.f;
            p.Ellipse(sp.x, sp.y, 16 * s, 8 * s, RGB(1.f, 0.9f, 0.3f, 0.5f), 20);
            p.Ellipse(sp.x, sp.y, 12 * s, 6 * s, RGB(1.f, 0.8f, 0.2f, 0.3f), 20);
        }
    }

    // A villager walks in a straight line, so only send it somewhere it can actually reach
    // without crossing a building or a wall.
    bool ClearWalk(float x0, float y0, float x1, float y1) const {
        const int steps = 10;
        for (int i = 1; i <= steps; ++i) {
            const float t = (float)i / (float)steps;
            const int cx = (int)std::floor(x0 + (x1 - x0) * t);
            const int cy = (int)std::floor(y0 + (y1 - y0) * t);
            if (cx < 0 || cy < 0 || cx >= N || cy >= N) return false;
            if (!inside_[cy][cx]) return false;                 // outside the walls
            const char c = At(cx, cy);
            if (c != '.' && c != '+') return false;             // a building stands there
        }
        return true;
    }

    void UpdateCivilians(float dt) {
        int kgx = -1, kgy = -1;
        for (const Bld& b : blds_) if (b.c == 'K' && !b.dead) { kgx = b.gx; kgy = b.gy; break; }
        for (auto& c : civs_) {
            if (started_ && c.kind == 0 && kgx >= 0) {          // under attack: run for the Keep
                c.tx = kgx + 0.5f + (Hash01(c.seed * 977.f) - 0.5f) * 1.4f;
                c.ty = kgy + 0.5f + (Hash01(c.seed * 613.f) - 0.5f) * 1.4f;
            }
            const float dx = c.tx - c.x, dy = c.ty - c.y;
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d < 0.14f) {
                c.pause -= dt;
                if (c.pause <= 0.f) {
                    if (!started_ && !walk_.empty()) {           // pick another courtyard spot it can walk to
                        for (int tries = 0; tries < 12; ++tries) {
                            Vec2 r = walk_[(size_t)(Rnd() * walk_.size()) % walk_.size()];
                            if (!ClearWalk(c.x, c.y, r.x, r.y)) continue;
                            c.tx = r.x; c.ty = r.y;
                            break;
                        }
                    }
                    c.pause = started_ ? 0.5f : 1.2f + Rnd() * 2.6f;
                }
                c.phase += dt * 1.4f;
                continue;
            }
            const float sp = c.speed * (started_ ? (c.kind == 0 ? 2.4f : 1.5f) : 1.f);
            c.x += dx / d * sp * dt;
            c.y += dy / d * sp * dt;
            c.flip = (dx - dy) < 0.f;
            c.phase += dt * sp * 9.f;
        }
    }

    void DrawCivil(gfx::Painter& p, int i) {
        const Civil& c = civs_[i];
        const Vec2 sp = p.S(c.x, c.y);
        if (c.kind == 1) {                                       // sheep
            p.Ellipse(sp.x, sp.y, 9, 3.4f, RGB(0, 0, 0, 0.22f), 10);
            for (float lx : { -4.f, -1.f, 2.f, 5.f }) p.Line({ sp.x + lx, sp.y - 3 }, { sp.x + lx, sp.y }, 1.6f, RGB(0.22f, 0.18f, 0.14f));
            p.Ellipse(sp.x, sp.y - 6, 7.6f, 5.2f, RGB(0.97f, 0.94f, 0.84f), 12);
            p.Ellipse(sp.x - 1, sp.y - 5, 5.6f, 3.4f, RGB(0.84f, 0.80f, 0.68f), 12);
            p.Disc(sp.x + 7.f * (c.flip ? -1.f : 1.f), sp.y - 8, 3.2f, RGB(0.30f, 0.26f, 0.24f));
            return;
        }
        const Color tunic = Mul(RGB(0.55f, 0.38f, 0.24f), 0.85f + 0.3f * Hash01(c.seed * 41.f));
        p.Ellipse(sp.x, sp.y, 7, 3.f, RGB(0, 0, 0, 0.26f), 10);
        p.Soldier(sp.x, sp.y, 0.62f, tunic, Mul(tunic, 0.7f), RGB(0.95f, 0.79f, 0.63f), c.phase, c.flip, ((int)(c.seed * 7.f) % 4) == 1 ? 1 : 3);
        p.Fill(sp.x - 2.4f, sp.y - 12.4f, 4.8f, 1.8f, RGB(0.72f, 0.62f, 0.42f));   // straw hat
    }

    void DrawDefender(gfx::Painter& p, int i) {
        const Def& d = defs_[i];
        Vec2 sp = p.S(d.x, d.y);
        if (!d.alive) {
            float a = std::max(0.f, 1.f - d.deadT / 1.2f);
            p.RotRect(sp.x, sp.y - 3, 14, 6, -0.1f, RGB(0.9f, 0.7f, 0.2f, a));
            return;
        }
        p.Ellipse(sp.x, sp.y, 8, 3.6f, RGB(0, 0, 0, 0.28f), 10);
        p.Soldier(sp.x, sp.y, 0.78f, RGB(0.95f, 0.75f, 0.20f), RGB(0.78f, 0.16f, 0.14f), RGB(0.95f, 0.8f, 0.65f), d.phase, d.flip, 2);
    }

    void HpBar(gfx::Painter& p, float x, float y, float w, float f) {
        f = std::clamp(f, 0.f, 1.f);
        p.Fill(x - w / 2 - 1, y - 1, w + 2, 5, RGB(0.05f, 0.05f, 0.07, 0.85f));
        Color c = f > 0.5f ? RGB(0.35f, 0.85f, 0.25f) : (f > 0.25f ? RGB(0.95f, 0.75f, 0.15f) : RGB(0.9f, 0.2f, 0.15f));
        p.Fill(x - w / 2, y, w * f, 3, c);
    }

    void DrawBars(gfx::Painter& p) {
        for (auto& b : blds_) {
            if (b.dead || b.hp >= b.maxHp) continue;
            Vec2 c = p.S(b.gx + 0.5f, b.gy + 0.5f, Z(b.top) + 10);
            HpBar(p, c.x, c.y, b.c == 'K' ? 50.f : 30.f, b.hp / b.maxHp);
        }
        for (auto& u : units_) {
            if (!u.alive || (u.hp >= u.maxHp && !St(u.type).hero)) continue;
            Vec2 sp = p.S(u.x, u.y);
            float h = BaseScale(u.type) * (u.type == kKnight ? 26.f : 25.f);
            HpBar(p, sp.x, sp.y - h, St(u.type).hero ? 30.f : 18.f, u.hp / u.maxHp);
        }
    }

    void DrawCursor(gfx::Painter& p) {
        if (over_ || counts_[sel_] <= 0 || !ValidDeploy(mx_, my_)) return;
        float pul = 1.f + 0.12f * std::sin(t_ * 8.f);
        const int n = 20;
        for (int i = 0; i < n; ++i) {
            float a0 = 2 * gfx::kPi * i / n, a1 = 2 * gfx::kPi * (i + 1) / n;
            p.Line({ mx_ + std::cos(a0) * 20 * pul, my_ + std::sin(a0) * 10 * pul }, { mx_ + std::cos(a1) * 20 * pul, my_ + std::sin(a1) * 10 * pul }, 2.2f, RGB(1, 1, 1, 0.85f));
        }
        if (!TroopIcon(p, sel_, mx_, my_ - 26, 44.f, RGB(1, 1, 1, 0.85f))) DrawUnitSprite(p, mx_, my_ + 3, sel_, 1.f, 0, false, 0, 0, 0.5f);
    }

    // ============================================================ HUD
    enum Icon { kApple, kWood, kStone };

    void DrawIcon(gfx::Painter& p, float x, float y, Icon ic) {
        p.Ellipse(x + 2, y + 18, 17, 5, RGB(0, 0, 0, 0.3f), 12);
        if (ic == kApple) {
            p.Disc(x - 5, y + 2, 14, RGB(0.70f, 0.06f, 0.06f)); p.Disc(x + 5, y + 2, 14, RGB(0.70f, 0.06f, 0.06f));
            p.Disc(x - 4, y + 1, 12, RGB(0.90f, 0.14f, 0.12f)); p.Disc(x + 5, y + 1, 12, RGB(0.90f, 0.14f, 0.12f));
            p.Ellipse(x - 8, y - 5, 4, 6, RGB(1, 1, 1, 0.5f), 8);
            p.Line({ x, y - 8 }, { x + 2, y - 19 }, 3.f, RGB(0.35f, 0.22f, 0.10f));
            p.Quad({ x + 3, y - 16 }, { x + 15, y - 22 }, { x + 13, y - 12 }, { x + 4, y - 11 }, RGB(0.28f, 0.68f, 0.22f));
        } else if (ic == kWood) {
            for (int k = 0; k < 2; ++k) {
                float yy = y + k * 9 - 5;
                p.RotRect(x, yy, 38, 13, -0.12f, RGB(0.78f, 0.46f, 0.12f));
                p.RotRect(x, yy - 3, 38, 4, -0.12f, RGB(0.96f, 0.68f, 0.24f));
                p.Ellipse(x + 18, yy - 2, 6, 7, RGB(0.95f, 0.80f, 0.50f), 10);
                p.Ellipse(x + 18, yy - 2, 3, 4, RGB(0.70f, 0.45f, 0.18f), 8);
            }
        } else {
            p.Quad({ x - 18, y + 8 }, { x - 14, y - 8 }, { x + 4, y - 14 }, { x + 18, y - 2 }, RGB(0.66f, 0.72f, 0.82f));
            p.Quad({ x - 18, y + 8 }, { x + 18, y - 2 }, { x + 15, y + 12 }, { x - 12, y + 14 }, RGB(0.42f, 0.48f, 0.60f));
            p.Quad({ x - 12, y - 4 }, { x - 4, y - 10 }, { x + 2, y - 6 }, { x - 6, y + 2 }, RGB(0.88f, 0.92f, 0.98f));
        }
    }

    void ResourceBar(gfx::Painter& p, float x, float y, float w, float frac, Color top, Color bot, Color back,
                     const std::string& value, const std::string& maxText, bool right, Icon icon) {
        const float h = 30.f;
        float bx = right ? x : x + 30;
        std::string mt = "Max: " + maxText;
        float mw = p.TextWidth(mt, 15);
        gfx::DrawTextOutlined(p, right ? bx + 6 : bx + w - mw - 4, y - 13, 15, mt, RGB(1, 1, 1));
        p.Fill(bx - 3, y - 3, w + 6, h + 6, RGB(0.08f, 0.08f, 0.10f));
        p.Fill(bx - 1.5f, y - 1.5f, w + 3, h + 3, RGB(0.70f, 0.72f, 0.78f));
        p.Fill(bx, y, w, h, back);
        float fw = w * std::clamp(frac, 0.f, 1.f);
        p.VGrad(bx, y, fw, h, top, bot);
        p.Fill(bx, y, fw, h * 0.38f, Alpha(RGB(1, 1, 1), 0.25f));
        float vw = p.TextWidth(value, 23);
        gfx::DrawTextOutlined(p, right ? bx + w - vw - 46 : bx + 46, y + 7.f, 23, value, RGB(1, 1, 1));
        DrawIcon(p, right ? bx + w + 6 : x + 16, y + h / 2, icon);
    }

    void Badge(gfx::Painter& p, float x, float y, const std::string& text, bool crown, bool right) {
        float ix = right ? x - 18 : x + 18;
        if (!crown) {
            p.Quad({ ix - 15, y - 14 }, { ix + 15, y - 14 }, { ix + 15, y + 14 }, { ix - 15, y + 14 }, RGB(0.10f, 0.12f, 0.30f));
            p.Tri({ ix - 15, y + 14 }, { ix + 15, y + 14 }, { ix, y + 26 }, RGB(0.10f, 0.12f, 0.30f));
            p.Quad({ ix - 12.5f, y - 11.5f }, { ix + 12.5f, y - 11.5f }, { ix + 12.5f, y + 13 }, { ix - 12.5f, y + 13 }, RGB(0.18f, 0.34f, 0.85f));
            p.Tri({ ix - 12.5f, y + 13 }, { ix + 12.5f, y + 13 }, { ix, y + 22 }, RGB(0.18f, 0.34f, 0.85f));
            p.Disc(ix, y + 1, 9, RGB(0.98f, 0.76f, 0.15f));
            p.RotRect(ix, y + 1, 3.2f, 20, 0.75f, RGB(0.5f, 0.32f, 0.05f));
            p.RotRect(ix, y + 1, 3.2f, 20, -0.75f, RGB(0.5f, 0.32f, 0.05f));
        } else {
            Color g = RGB(0.99f, 0.78f, 0.14f), gd = RGB(0.80f, 0.55f, 0.05f);
            p.Quad({ ix - 16, y + 12 }, { ix + 16, y + 12 }, { ix + 16, y + 2 }, { ix - 16, y + 2 }, gd);
            p.Quad({ ix - 16, y + 2 }, { ix + 16, y + 2 }, { ix + 19, y - 15 }, { ix - 19, y - 15 }, g);
            for (int k = -1; k <= 1; ++k) p.Disc(ix + k * 10, y - 16, 3.4f, RGB(1.0f, 0.95f, 0.6f));
            p.Disc(ix, y + 5, 3.2f, RGB(0.85f, 0.15f, 0.2f));
        }
        float tw = p.TextWidth(text, 26);
        gfx::DrawTextOutlined(p, right ? ix - 26 - tw : ix + 26, y - 9, 26, text, RGB(1, 1, 1));
    }

    void DrawHud(gfx::Painter& p) {
        // base numbers (ours start part-full and fill with loot; the enemy's storage drains)
        // Our side is the player's own castle: the resources it really holds and the storage it really
        // has (Game().storageMax, set from the Storehouses when Home opens).
        float oursMax[3], ours0[3];
        for (int i = 0; i < 3; ++i) {
            // A stale cap (Home has not computed Game().storageMax yet) must not draw a bar whose max sits
            // under what the castle already holds, or the panel shows 150,000 for a castle holding 292,500.
            oursMax[i] = std::max(std::max(1.f, Game().storageMax[i]), homeRes_[i]);
            ours0[i] = std::min(homeRes_[i], oursMax[i]);
        }
        static const float opp[3] = { 46705, 121789, 56535 }, oppMax[3] = { 267500, 300000, 170000 };
        // A random raid is against the opponent you were matched with, so the panel shows their
        // stores and drains exactly what Finish() will bank. Campaign castles keep their own.
        const bool raidingOpponent = oppValid_;
        float oppStore[3] = { opp[0], opp[1], opp[2] }, oppGold = 150.f, takeShare = 0.45f;
        if (raidingOpponent) {
            for (int i = 0; i < 3; ++i) oppStore[i] = oppStore_[i];
            oppGold = oppGold_;
            takeShare = 1.f;
        }
        float loot[3], mine[3], theirs[3];
        for (int i = 0; i < 3; ++i) {
            loot[i] = oppStore[i] * takeShare * pctDisp_;
            mine[i] = std::min(oursMax[i], ours0[i] + loot[i]);
            theirs[i] = oppStore[i] - loot[i];
        }
        if (!over_) {                        // after the fight the panel keeps the amounts Finish() banked
            lootShown_[0] = (int)loot[0]; lootShown_[1] = (int)loot[1]; lootShown_[2] = (int)loot[2];
            goldShown_ = (int)(oppGold * Pct());
        }

        const Color rt = RGB(0.95f, 0.30f, 0.26f), rb = RGB(0.70f, 0.10f, 0.10f), rk = RGB(0.30f, 0.05f, 0.05f);
        const Color wt = RGB(1.00f, 0.72f, 0.22f), wb = RGB(0.85f, 0.45f, 0.06f), wk = RGB(0.35f, 0.18f, 0.03f);
        const Color st = RGB(0.32f, 0.62f, 1.00f), sb = RGB(0.12f, 0.36f, 0.82f), sk = RGB(0.05f, 0.14f, 0.35f);
        ResourceBar(p, 14, 48, 236, mine[0] / oursMax[0], rt, rb, rk, gfx::FmtInt((int)mine[0]), gfx::FmtInt((int)oursMax[0]), false, kApple);
        ResourceBar(p, 14, 104, 236, mine[1] / oursMax[1], wt, wb, wk, gfx::FmtInt((int)mine[1]), gfx::FmtInt((int)oursMax[1]), false, kWood);
        ResourceBar(p, 14, 160, 236, mine[2] / oursMax[2], st, sb, sk, gfx::FmtInt((int)mine[2]), gfx::FmtInt((int)oursMax[2]), false, kStone);
        Badge(p, 18, 218, gfx::FmtInt(std::max(0, homeTrophies_ + (over_ ? deltaShown_ : 0))), false, false);
        // trophies: the same number the castle's HUD shows, plus what this battle just won or lost
        Badge(p, 18, 262, gfx::FmtInt(homeGold_ + (over_ ? goldShown_ : 0)), true, false);

        float rx = kCanvasW - 14 - 236 - 30;
        const Color gt = RGB(0.45f, 0.80f, 0.32f), gb = RGB(0.20f, 0.52f, 0.14f), gk = RGB(0.07f, 0.20f, 0.06f);
        float oppCap[3];
        for (int i = 0; i < 3; ++i) oppCap[i] = raidingOpponent ? std::max(oppStore[i] * 1.2f, 1.f) : oppMax[i];
        ResourceBar(p, rx, 48, 236, theirs[0] / oppCap[0], gt, gb, gk, gfx::FmtInt((int)theirs[0]), gfx::FmtInt((int)oppCap[0]), true, kApple);
        ResourceBar(p, rx, 104, 236, theirs[1] / oppCap[1], gt, gb, gk, gfx::FmtInt((int)theirs[1]), gfx::FmtInt((int)oppCap[1]), true, kWood);
        ResourceBar(p, rx, 160, 236, theirs[2] / oppCap[2], gt, gb, gk, gfx::FmtInt((int)theirs[2]), gfx::FmtInt((int)oppCap[2]), true, kStone);
        Badge(p, kCanvasW - 18, 218, gfx::FmtInt(raidingOpponent ? oppTrophies_ : 4597), false, true);
        Badge(p, kCanvasW - 18, 262, gfx::FmtInt((int)oppGold), true, true);

        // stars light up as the attack succeeds
        int stars = Stars();
        for (int i = 0; i < 3; ++i) {
            float sx = 590 + i * 50.f, sy = 32;
            bool on = i < stars;
            float pop = 1.f;
            if (on && starT_[i] >= 0) { float a = t_ - starT_[i]; if (a < 0.5f) pop = 1.f + 0.6f * std::sin(a / 0.5f * gfx::kPi); }
            p.Star(sx, sy + 1, 22 * pop, RGB(0.10f, 0.10f, 0.12f));
            p.Star(sx, sy, 19 * pop, on ? RGB(1.0f, 0.78f, 0.12f) : RGB(0.70f, 0.72f, 0.76f));
            p.Star(sx - 1, sy - 2, 11 * pop, on ? RGB(1.0f, 0.95f, 0.6f) : RGB(0.88f, 0.90f, 0.94f));
        }
        gfx::DrawTextCentered(p, 640, 66, 18, std::to_string((int)std::round(pctDisp_ * 100.f)) + "%", RGB(1, 1, 1));
        // the clock only means something while the fight is running: behind the result panel it showed a
        // stranded "Battle ends in:" with its value hidden under the panel
        if (!over_) {
            int secs = (int)timeLeft_;
            gfx::DrawTextCentered(p, 640, 94, 20, "Battle ends in:", RGB(1.0f, 0.95f, 0.75f));
            gfx::DrawTextCentered(p, 640, 124, 30, std::to_string(secs / 60) + "m " + std::to_string(secs % 60) + "s", RGB(1, 1, 1));
        }

        if (!started_ && !over_) {
            float a = 0.6f + 0.4f * std::sin(t_ * 4.f);
            gfx::DrawTextCentered(p, 640, 570, 22, "Tap outside the walls to deploy your troops", RGB(1.f, 1.f, 0.8f, a));
        } else if (started_ && !over_ && focus_ < 0) {
            float a = 0.45f + 0.25f * std::sin(t_ * 3.f);
            gfx::DrawTextCentered(p, 640, 570, 18, "Tap a wall or building to send your next squad at it", RGB(1.f, 0.92f, 0.7f, a));
        }

        // ---- a tap that sent nothing: a red mark where it landed and one line saying why
        if (badT_ > 0.f && !over_) {
            const float a = std::clamp(badT_ / 0.8f, 0.f, 1.f);
            const float r = 30.f - 8.f * a;
            p.Ellipse(badX_, badY_, r, r, RGB(0.85f, 0.16f, 0.12f, 0.22f * a), 20);
            p.Fill(badX_ - r, badY_ - 2, r * 2, 4, RGB(1.f, 0.38f, 0.32f, 0.85f * a));
            p.Fill(badX_ - 2, badY_ - r, 4, r * 2, RGB(1.f, 0.38f, 0.32f, 0.85f * a));
            gfx::DrawTextCentered(p, 640, 552, 20, badMsg_, RGB(1.f, 0.62f, 0.55f, a));
        }

        // bottom corner buttons
        DrawStoneButton(p, closeRect_, closeHot_);
        float cx = closeRect_.x + closeRect_.w / 2, cy = closeRect_.y + closeRect_.h / 2;
        for (int pass = 0; pass < 2; ++pass) {
            float grow = pass == 0 ? 7.f : 0.f;
            Color c = pass == 0 ? RGB(0.30f, 0.04f, 0.04f) : RGB(0.92f, 0.14f, 0.12f);
            p.RotRect(cx, cy, 20 + grow, 54 + grow, 0.785f, c);
            p.RotRect(cx, cy, 20 + grow, 54 + grow, -0.785f, c);
        }
        p.RotRect(cx - 3, cy - 3, 6, 30, 0.785f, RGB(1, 0.6f, 0.55f, 0.6f));

        DrawStoneButton(p, fastRect_, fastHot_);
        float fx = fastRect_.x + 20, fy = fastRect_.y + fastRect_.h / 2;
        Color gold = fast_ ? RGB(1.0f, 0.97f, 0.55f) : RGB(0.99f, 0.78f, 0.14f);
        for (int pass = 0; pass < 2; ++pass) {
            float g = pass == 0 ? 5.f : 0.f;
            Color c = pass == 0 ? RGB(0.28f, 0.16f, 0.02f) : gold;
            p.Tri({ fx - g, fy - 24 - g }, { fx - g, fy + 24 + g }, { fx + 22 + g, fy }, c);
            p.Tri({ fx + 20 - g, fy - 24 - g }, { fx + 20 - g, fy + 24 + g }, { fx + 42 + g, fy }, c);
        }
    }

    void DrawStoneButton(gfx::Painter& p, const Rect& r, bool hot) {
        float k = hot ? 1.1f : 1.0f;
        float w = r.w * k, h = r.h * k, x = r.x - (w - r.w) / 2, y = r.y - (h - r.h) / 2;
        p.Ellipse(x + w / 2 + 3, y + h + 1, w * 0.55f, 8, RGB(0, 0, 0, 0.3f), 14);
        p.Bevel(x, y, w, h, hot ? RGB(0.78f, 0.80f, 0.85f) : RGB(0.64f, 0.66f, 0.72f));
    }

    // Real troop / hero portraits from assets/ui/troops_packed.png (7 cells of 128px: troops then the 2 heroes).
    bool TroopIcon(gfx::Painter& p, int type, float cx, float cy, float size, Color tint) {
        (void)p;
        cx += s_->uiShift;      // sprites are not shifted by the painter
        if (type == kKing && Game().hero >= 0) {                 // the hero picked on the Hero Select page
            const char* hr = "ui/heroes_packed.png";
            TextureHandle ht = s_->assets->LoadTexture(hr);
            if (s_->assets->TextureSize(hr).x > 0) {
                int c = Game().hero / 3, r = Game().hero % 3;
                Rect huv{ c * 128.f / 768.f, r * 128.f / 512.f, 128.f / 768.f, 128.f / 512.f };
                s_->render->DrawSprite(ht, { cx - size / 2, cy - size / 2, size, size }, huv, tint);
                return true;
            }
        }
        const char* rel = "ui/troops_packed.png";
        TextureHandle tex = s_->assets->LoadTexture(rel);
        if (s_->assets->TextureSize(rel).x <= 0) return false;
        Rect uv{ type * 128.f / 1152.f, 0.f, 128.f / 1152.f, 1.f };   // nine cells since Dec 19
        s_->render->DrawSprite(tex, { cx - size / 2, cy - size / 2, size, size }, uv, tint);
        return true;
    }

    // ---- bottom deploy bar: 5 troop slots + 2 hero slots, counts update live
    void DrawTroopBar(gfx::Painter& p) {
        p.Fill(130, 606, 1030, 114, RGB(0.04f, 0.04f, 0.07f, 0.55f));
        p.Fill(130, 606, 1030, 2, RGB(1, 1, 1, 0.25f));
        for (int slot = 0; slot < kUT; ++slot) {
            const int i = BarOrder(slot);
            const UStat& st = St(i);
            Rect r = SlotRect(slot);
            bool sel = (i == sel_) && counts_[i] > 0;
            bool hero = st.hero;
            bool deployed = hero && counts_[i] == 0 && startCounts_[i] > 0;   // a hero you never owned is not "fallen"
            Unit* hu = (hero && heroId_[i - kKing] >= 0) ? &units_[heroId_[i - kKing]] : nullptr;
            bool heroAlive = hu && hu->alive;
            bool avail = counts_[i] > 0;
            bool abilityReady = deployed && heroAlive && heroCharges_[i - kKing] > 0 && heroCd_[i - kKing] <= 0.f;
            float y = r.y - (sel ? 9.f : 0.f);

            p.Ellipse(r.x + r.w / 2, r.y + r.h + 2, r.w * 0.5f, 6, RGB(0, 0, 0, 0.35f), 12);
            if (sel) p.Fill(r.x - 4, y - 4, r.w + 8, r.h + 8, RGB(1.0f, 0.86f, 0.25f));
            else if (abilityReady) p.Fill(r.x - 4, y - 4, r.w + 8, r.h + 8, RGB(1.0f, 0.9f, 0.4f, 0.55f + 0.45f * std::sin(t_ * 8.f)));
            Color base = hero ? RGB(0.68f, 0.50f, 0.16f) : RGB(0.34f, 0.40f, 0.60f);
            if (!avail && !deployed) base = RGB(0.30f, 0.30f, 0.34f);
            p.Bevel(r.x, y, r.w, r.h, base);
            p.VGrad(r.x + 6, y + 6, r.w - 12, 56, hero ? RGB(0.45f, 0.30f, 0.62f) : RGB(0.42f, 0.62f, 0.86f),
                    hero ? RGB(0.22f, 0.14f, 0.36f) : RGB(0.22f, 0.36f, 0.58f));
            bool lit = (avail || (deployed && heroAlive));
            if (!TroopIcon(p, i, r.x + r.w / 2, y + 40, 74.f, lit ? RGB(1, 1, 1) : RGB(0.45f, 0.45f, 0.5f)))
                DrawUnitSprite(p, r.x + r.w / 2, y + 60, i, IconMul(i), t_ * 5.f + i, false, (heroAlive && hu->rage > 0) ? 1.f : 0.f, 0, lit ? 1.f : 0.35f);

            // count / status pill
            p.Fill(r.x + 8, y + r.h - 29, r.w - 16, 22, RGB(0.04f, 0.04f, 0.08f, 0.8f));
            std::string label;
            if (!hero) label = "x" + std::to_string(counts_[i]);
            else if (!deployed) label = (startCounts_[i] > 0) ? "HERO" : "NONE";
            else if (!heroAlive) label = "FALLEN";
            else if (heroCharges_[i - kKing] <= 0) label = "0 left";
            else label = abilityReady ? "SKILL!" : std::to_string(heroCharges_[i - kKing]) + " left";
            Color lc = (!avail && !deployed) ? RGB(0.7f, 0.7f, 0.7f) : (abilityReady ? RGB(1.f, 0.9f, 0.3f) : RGB(1, 1, 1));
            gfx::DrawTextCentered(p, r.x + r.w / 2, y + r.h - 28, 17, label, lc);

            // hero cooldown sweep
            if (deployed && heroAlive && heroCharges_[i - kKing] <= 0)
                p.Fill(r.x + 6, y + 6, r.w - 12, 56, RGB(0, 0, 0, 0.45f));   // out of charges this battle
            if (deployed && !heroAlive) p.Fill(r.x + 6, y + 6, r.w - 12, 56, RGB(0, 0, 0, 0.6f));
            // squad size per tap
            if (!hero && counts_[i] > 0 && SquadSize(i) > 1) {
                p.Disc(r.x + r.w - 13, y + 15, 11, RGB(0.10f, 0.12f, 0.18f, 0.92f));
                gfx::DrawTextCentered(p, r.x + r.w - 13, y + 8, 14, std::to_string(SquadSize(i)), RGB(1.f, 0.88f, 0.35f));
            }
            // little name tag
            gfx::DrawTextOutlined(p, r.x + 8, y + 7, 12, st.name, RGB(1, 1, 1, 0.95f));
        }
    }

    // ---- result overlay
    void DrawResult(gfx::Painter& p) {
        float a = std::clamp((endT_ - 0.5f) / 0.5f, 0.f, 1.f);
        p.Fill(0, 0, kCanvasW, kCanvasH, RGB(0, 0, 0, 0.55f * a));
        if (a < 0.2f) return;
        float pw = kResPW, ph = kResPH, px = kResPX, py = kResPY + (1 - a) * 30;
        p.Bevel(px, py, pw, ph, RGB(0.32f, 0.36f, 0.52f));
        int stars = Stars();
        bool win = stars > 0;
        gfx::DrawTextCentered(p, px + pw / 2, py + 22, 48, win ? "VICTORY!" : "DEFEAT", win ? RGB(1.f, 0.85f, 0.25f) : RGB(0.95f, 0.35f, 0.3f));
        for (int i = 0; i < 3; ++i) {
            float sx = px + pw / 2 + (i - 1) * 84, sy = py + 130;
            float grow = std::clamp((endT_ - 0.6f - i * 0.25f) / 0.3f, 0.f, 1.f);
            bool on = i < stars;
            p.Star(sx, sy + 2, 40, RGB(0.10f, 0.10f, 0.12f));
            p.Star(sx, sy, 36 * (on ? grow : 1.f), on ? RGB(1.0f, 0.78f, 0.12f) : RGB(0.55f, 0.57f, 0.62f));
            if (on) p.Star(sx - 2, sy - 4, 20 * grow, RGB(1.0f, 0.95f, 0.6f));
        }
        gfx::DrawTextCentered(p, px + pw / 2, py + 184, 28, "Destruction: " + std::to_string((int)std::round(Pct() * 100.f)) + "%", RGB(1, 1, 1));
        float ry = py + 245;
        const Icon ics[3] = { kApple, kWood, kStone };
        int nz = 0;
        for (int i = 0; i < 3; ++i) if (lootShown_[i] > 0) ++nz;
        const bool anyGold = goldShown_ > 0;
        if (nz == 0 && !anyGold) {
            // A fight that took nothing used to print three "+0" chips and "+0 gold", which reads like a bug.
            // Same rule as the raid card: leave out what did not happen and say it in one line.
            gfx::DrawTextCentered(p, px + pw / 2, ry - 4, 24, "No loot taken", RGB(0.82f, 0.84f, 0.90f));
        } else {
            // Chips laid out from their measured widths, centred: the old fixed slots put the third chip at
            // px+430 in a 520-wide panel, so a five-figure haul ran past the right edge.
            // DrawIcon draws centred on its x (about 19px each side), so the label starts 24 out from the
            // icon's centre and the gap is measured between labels.
            const float kIcon = 30.f;   // icon centre to label, and label end to the next icon, both ~11px
            float size = 24.f, gap = 30.f, total = 0.f;
            int shown = 0;
            auto measure = [&](float sz) {
                float t = 0.f;
                for (int i = 0; i < 3; ++i)
                    if (lootShown_[i] > 0) t += kIcon + p.TextWidth("+" + gfx::FmtInt(lootShown_[i]), sz);
                t += gap * (shown > 0 ? shown - 1 : 0);
                return t;
            };
            for (int i = 0; i < 3; ++i) if (lootShown_[i] > 0) ++shown;
            total = measure(size);
            if (total > pw - 48.f) { size = 20.f; gap = 20.f; total = measure(size); }
            float cx2 = px + pw / 2 - total / 2;
            for (int i = 0; i < 3; ++i) {
                if (lootShown_[i] <= 0) continue;      // only the resources that actually came home
                const std::string txt = "+" + gfx::FmtInt(lootShown_[i]);
                DrawIcon(p, cx2, ry + 8, ics[i]);
                gfx::DrawTextOutlined(p, cx2 + kIcon, ry - 4, size, txt, RGB(1, 1, 1));
                cx2 += kIcon + p.TextWidth(txt, size) + gap;
            }
            // gold earned this fight (banked with the other loot), only when there is any
            if (anyGold) {
                p.Diamond(px + pw / 2 - 74, py + 312, 22, 22, RGB(1.f, 0.82f, 0.25f));
                gfx::DrawTextOutlined(p, px + pw / 2 - 56, py + 298, 24, "+" + gfx::FmtInt(goldShown_) + " gold", RGB(1.f, 0.9f, 0.5f));
            }
        }
        if (lootCapped_)
            gfx::DrawTextCentered(p, px + pw / 2, py + 272, 17,
                                  "Storage full - the rest was left behind", RGB(0.92f, 0.78f, 0.55f));
        // ---- losses: what this fight cost you. Heroes are never lost, so they are not listed.
        {
            std::string line; int extra = 0;
            for (int i = 0; i < kUT; ++i) {
                if (i == kKing || i == kMage) continue;
                const int lost = lost_[i];
                if (lost <= 0) continue;
                const std::string part = std::string(St(i).name) + " x" + std::to_string(lost);
                const std::string cand = line.empty() ? part : line + ", " + part;
                if (p.TextWidth(cand, 22) <= 420.f) line = cand; else ++extra;
            }
            if (line.empty()) {
                gfx::DrawTextCentered(p, px + pw / 2, py + 344, 22, "No troops lost", RGB(0.62f, 0.90f, 0.62f));
            } else {
                if (extra) line += " +" + std::to_string(extra) + " more";
                gfx::DrawTextCentered(p, px + pw / 2, py + 344, 22, "Lost: " + line, RGB(1.f, 0.74f, 0.62f));
            }
        }
        if (endT_ > 1.0f) {
            auto btn = [&](const Rect& r, bool hot, Color c, const char* txt) {
                float k = hot ? 1.06f : 1.f;
                Rect d{ r.x - r.w * (k - 1) / 2, r.y - r.h * (k - 1) / 2, r.w * k, r.h * k };
                p.Fill(d.x - 4, d.y - 4, d.w + 8, d.h + 8, RGB(0.08f, 0.10f, 0.08f));
                p.Fill(d.x, d.y, d.w, d.h, Mul(c, 0.8f));
                p.Fill(d.x, d.y, d.w, d.h * 0.5f, c);
                p.Fill(d.x, d.y + d.h - 5, d.w, 5, Mul(c, 0.6f));
                gfx::DrawTextCentered(p, d.x + d.w / 2, d.y + d.h / 2 - 14, 32, txt, RGB(1, 1, 1));
            };
            btn(replayRect_, replayHot_, RGB(0.26f, 0.68f, 0.26f), "Replay");
            btn(homeRect_, homeHot_, RGB(0.55f, 0.58f, 0.66f), "Home");
        }
    }

    // ============================================================ state
    Services* s_ = nullptr;
    float t_ = 0, mx_ = 0, my_ = 0;
    float rallyEndT_ = 0.f;  // when Rallying Cry fades (King ability, 10s duration)
    float healEndT_ = 0.f;   // when Healing Aura fades (Sultan ability)
    float timeLeft_ = 5 * 60 + 37;
    bool fast_ = false, closeHot_ = false, fastHot_ = false, replayHot_ = false, homeHot_ = false;
    // Result panel geometry, shared by the drawing and its two buttons so they cannot drift apart.
    static constexpr float kResPW = 520.f, kResPH = 480.f;
    static constexpr float kResPX = (kCanvasW - kResPW) * 0.5f;
    static constexpr float kResPY = (kCanvasH - kResPH) * 0.5f - 4.f;
    Rect closeRect_{}, fastRect_{}, replayRect_{}, homeRect_{};
    // A started battle costs troops, so the X asks before it throws the fight away: one mis-tap at the
    // bottom-left corner used to end the raid and spend whatever had already been deployed.
    bool confirmQuit_ = false;
    Rect stayRect_{ 420, 396, 200, 62 }, leaveRect_{ 660, 396, 200, 62 };
    bool stayHot_ = false, leaveHot_ = false;
    std::vector<Item> items_;

    std::vector<Bld> blds_; std::vector<Unit> units_; std::vector<Def> defs_; std::vector<Proj> projs_; std::vector<Part> parts_; std::vector<Trap> traps_;
    std::vector<Prp> props_; std::vector<Tre> trees_; std::vector<Vec2> roads_; std::vector<Vec2> walk_; std::vector<Civil> civs_;
    bool inside_[N][N] = {};
    int counts_[kUT] = {};
    int resDmgLv_ = 0, resHpLv_ = 0;   // University research levels read at battle start
    int troopLvl_[kUT] = {};           // troop level per type, from the player's training buildings
    int startCounts_[kUT] = {};   // snapshot of deployable counts at battle start (for troop losses)
    int lost_[kUT] = {};          // troops actually killed this fight (deployed minus still standing)
    int sel_ = 0, heroId_[2] = { -1, -1 };
    float heroCd_[2] = { 0, 0 };       // short guard between uses, so one tap fires once
    int   heroCharges_[2] = { 0, 0 };  // ability charges left this battle (wiki: x1 at level 1 up to x4)
    bool started_ = false, over_ = false, dragOK_ = false, keepDead_ = false;
    float endT_ = 0, idleT_ = 0, deployCd_ = 0, pctDisp_ = 0;
    bool lootCapped_ = false;   // some of the haul did not fit in the storages
    float badT_ = 0, badX_ = 0, badY_ = 0;      // "that tap sent nothing" marker, and why
    std::string badMsg_;
    float defPow_ = 1.f;                                   // per-level garrison / tower strength
    bool sim_ = false;                                     // dev harness: headless auto-battle
    std::vector<Vec2> simSpots_;
    int simSpotI_ = 0, simTypeI_ = 0;
    float camX_ = 0.f, camY_ = 0.f;      // mouse-edge camera offset, in canvas pixels
    bool  touch_ = false, hold_ = false; // touch seen / a finger or the mouse is down right now
    static constexpr float kCamMaxX = 130.f, kCamMaxY = 84.f;
    bool noTroops_ = false;             // the army is empty: prompt to train instead of a dead battle
    Rect trainR_{ 360, 430, 260, 64 }, backR2_{ 660, 430, 260, 64 };
    int focus_ = -1;                    // building the next squads are ordered onto
    float starT_[3] = { -1, -1, -1 };
    int lootShown_[3] = { 0, 0, 0 };
    int goldShown_ = 0;
    // The player's own castle, read once when the battle starts. The HUD used to show a fixed
    // 12,000/8,000/3,200 filling to a fixed 20,998/13,342/6,445, so a village holding 292,500 food
    // read "20,998 / Max: 20,998" mid-raid and the Max line was not its storage at all.
    float homeRes_[3] = { 12000.f, 8000.f, 3200.f };
    int homeGold_ = 19;
    int homeTrophies_ = 102;
    int deltaShown_ = 0;
    // The matched opponent, captured when the battle starts: Finish() clears Game().oppValid, and reading
    // it live made the beaten castle's stores and trophies flip to the campaign castle's on the result
    // screen - the panel showed a different village than the one just wrecked.
    bool oppValid_ = false;
    float oppStore_[3] = { 46705.f, 121789.f, 56535.f };
    float oppGold_ = 150.f;
    int oppTrophies_ = 0;
};

} // namespace

std::unique_ptr<IScene> CreateVillageScene() { return std::make_unique<VillageScene>(); }

} // namespace cs
