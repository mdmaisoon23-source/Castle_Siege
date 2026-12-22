#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#include "../engine/Engine.h"
#include "Raid.h"
#include "DefenceBattle.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"
#include "BuildingData.h"
#include "Objectives.h"
#include "ResearchData.h"

namespace cs {
namespace {

using gfx::RGB;
using gfx::Mul;
using gfx::Alpha;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;

// ------------------------------------------------------------------ sprite atlas (assets/home/atlas.png, 1280x640, 160px cells)
enum Sp { KEEP, BARRACKS, ARCHERY, STABLE, CHURCH, QUARRY, LUMBER, MILL, FARM, SILO, STORE, GUARD, TOWER, WALL, GATE, TREE, FLOWER, WELL,
          CAMP, ROAD, BALLISTA, ATTACK, ARMY, BUILDER, BUILDING, FOOD, WOOD, STONE, GOLD, CROWN, HONOR, PEACE, kSpN };
struct SpD { Sp id; int cx, cy, x0, y0, x1, y1; };       // cell origin in atlas + opaque bounding box inside the 160px cell
static const SpD kSp[kSpN] = {
    { KEEP, 0, 0, 10, 10, 155, 151 },
    { BARRACKS, 160, 0, 11, 10, 155, 150 },
    { ARCHERY, 320, 0, 4, 9, 156, 151 },
    { STABLE, 480, 0, 12, 10, 157, 150 },
    { CHURCH, 640, 0, 14, 13, 154, 146 },
    { QUARRY, 800, 0, 8, 24, 155, 133 },
    { LUMBER, 960, 0, 12, 12, 153, 146 },
    { MILL, 1120, 0, 14, 25, 148, 132 },
    { FARM, 0, 160, 13, 33, 150, 131 },
    { SILO, 160, 160, 16, 23, 153, 132 },
    { STORE, 320, 160, 23, 28, 154, 131 },
    { GUARD, 480, 160, 23, 12, 153, 148 },
    { TOWER, 640, 160, 42, 20, 153, 140 },
    { WALL, 800, 160, 18, 4, 138, 156 },
    { GATE, 960, 160, 18, 4, 143, 155 },
    { TREE, 1120, 160, 21, 5, 151, 154 },
    { FLOWER, 0, 320, 27, 31, 145, 131 },
    { WELL, 160, 320, 12, 12, 156, 155 },
    { CAMP, 320, 320, 13, 34, 155, 125 },
    { ROAD, 480, 320, 23, 37, 142, 131 },
    { BALLISTA, 640, 320, 39, 21, 153, 139 },
    { ATTACK, 800, 320, 14, 22, 158, 157 },
    { ARMY, 960, 320, 23, 2, 135, 156 },
    { BUILDER, 1120, 320, 2, 6, 158, 158 },
    { BUILDING, 0, 480, 3, 9, 157, 150 },
    { FOOD, 160, 480, 22, 13, 136, 150 },
    { WOOD, 320, 480, 5, 5, 155, 148 },
    { STONE, 480, 480, 5, 19, 155, 148 },
    { GOLD, 640, 480, 14, 10, 146, 152 },
    { CROWN, 800, 480, 7, 17, 151, 143 },
    { HONOR, 960, 480, 48, 18, 116, 141 },
    { PEACE, 1120, 480, 4, 13, 156, 153 },
};
constexpr const char* kAtlas = "home/atlas_packed.png";
constexpr float kAtlasW = 1280.f, kAtlasH = 640.f, kCell = 160.f;

// Your castle (the next screen after Loading): walled base with real building art, resources and the Attack button.
class HomeScene final : public IScene {
public:
    // Back from the castle goes up to the title. Without this the application's default (go to the
    // castle) re-entered Home, which only cleared the selected building and looked like a dead key.
    bool OnBack() override {
        if (s_) s_->changeScene(CreateTitleScene());
        return true;
    }

    void OnEnter(Services& s) override {
        s_ = &s; Build();
        if (Game().replayRaid >= 0) { StartLogReplay(Game().replayRaid); Game().replayRaid = -1; }
        else { MaybeRaid(); RepairTestHook(); FinishTestHook(); }
        if (const char* z = std::getenv("CS_ZOOM")) zoom_ = std::clamp((float)std::atof(z), 0.85f, 1.75f);
        if (const char* pn = std::getenv("CS_PAN")) { float x = 0, y = 0; if (std::sscanf(pn, "%f,%f", &x, &y) == 2) { camX_ = x; camY_ = y; ClampCamera(); } }
        if (const char* sl = std::getenv("CS_TEST_SELECT")) { int i = std::atoi(sl); if (i >= 0 && i < (int)cells_.size()) sel_ = i; }   // dev: open a building panel
        if (const char* st = std::getenv("CS_TEST_SELECT_TYPE")) {   // dev: open the panel of the first building of that type
            const int ty = std::atoi(st);
            for (int i = 0; i < (int)cells_.size(); ++i)
                if (cells_[i].type == ty) { sel_ = i; break; }
        }
        if (const char* z = std::getenv("CS_TEST_ZOOM")) { zoom_ = std::clamp((float)std::atof(z), 0.85f, 1.75f); ClampCamera(); }   // dev: photograph a pinch level
        // Dev: press the selected building's panel button without a mouse, so what that button actually
        // does (and what it says when it refuses) can be proved from a screenshot run.
        if (std::getenv("CS_TEST_PANEL_DO") && sel_ >= 0) DoUpgrade();
        if (std::getenv("CS_TEST_MOVE")) { moveMode_ = true; Toast("Move mode: drag buildings and walls. Tap a wall to turn it."); }   // dev: show the move overlay
        if (std::getenv("CS_TEST_DAMAGE")) {   // dev: wreck one building so the repair panel can be photographed
            for (int i = 0; i < (int)cells_.size(); ++i)
                if (cells_[i].c != 'W' && cells_[i].c != 'G' && cells_[i].type >= 0) {
                    cells_[i].damaged = true; sel_ = i; damagedCount_ = 1;
                    break;
                }
        }
        if (const char* rd = std::getenv("CS_TEST_RAID")) {   // dev: show the raid report card without touching the save
            const bool held = std::string(rd) == "held";
            raid_ = cs::RaidResult{};
            raid_.valid = true;
            raid_.held = held;
            raid_.percent = held ? 21 : 34;
            raid_.stars = held ? 1 : 2;
            raid_.lost[0] = held ? 240 : 1280;
            raid_.lost[1] = held ? 160 : 860;
            raid_.lost[2] = held ? 0 : 310;
            raid_.troopsLost = held ? 1 : 4;
            raid_.attacker = "Sir Aldric";
            damagedCount_ = held ? 1 : 3;
            raidOpen_ = true;
        }
        if (std::getenv("CS_TEST_REPLAY")) StartLogReplay(0);   // dev: watch the last recorded raid back
        SettleObjectives();
        RefreshNextObjective();
        LayoutHud();                                      // the card can be up from the very first frame
        std::string civ = CivName(Game().hero);
        s.audio->PlayMusic({ civ + " - Build 1", civ + " - Build 2" }, true);
    }

    // Every HUD rect lives here, and it is called from OnEnter as well as Update. A raid that resolves
    // on the first Home visit opens the report card in OnEnter, and Update then returns early for as long
    // as the card is up - so the HUD used to draw its buttons and the NEXT strip from zero rects, piled
    // into the top-left corner over the player's name.
    void LayoutHud() {
        attackR_ = { 24, 596, 108, 108 };
        builderR_ = { 1160, 616, 86, 86 };
        upgradeBtnR_ = { 1160, 520, 86, 86 };
        armyR_ = { 24, 420, 78, 78 };
        backR_ = { 24, 96, 70, 70 };
        upgradeR_ = { 744, 636, 124, 52 };
        logR_ = { 24, 200, 78, 78 };
        moveR_ = { 24, 310, 78, 78 };
        shopR_ = { 1160, 420, 86, 86 };
        researchR_ = { 1160, 296, 86, 86 };
        campaignR_ = { 24, 496, 78, 68 };
        settingsR_ = { 106, 96, 56, 56 };
        goalsR_ = { 1160, 186, 86, 86 };
        nextR_ = { 348, 86, 584, 30 };
        logHot_ = Hit(logR_); moveHot_ = Hit(moveR_); shopHot_ = Hit(shopR_); researchHot_ = Hit(researchR_); campaignHot_ = Hit(campaignR_);
        attackHot_ = Hit(attackR_); builderHot_ = Hit(builderR_); upgradeBtnHot_ = Hit(upgradeBtnR_); armyHot_ = Hit(armyR_); backHot_ = Hit(backR_);
        settingsHot_ = Hit(settingsR_);
        goalsHot_ = Hit(goalsR_);
        nextHot_ = nextObj_ >= 0 && Hit(nextR_);
        // A maxed building has nothing to upgrade: no hotspot, so the plate below is decoration only.
        if (std::getenv("CS_DEBUG_UPGRADE") && sel_ >= 0) {
            static float dbgT = 0.f;
            if (dbgT <= 0.f) { dbgT = 0.5f;
                const Cell& c = cells_[sel_];
                std::fprintf(stderr, "[up] sel %d c=%c type=%d lvl=%d rem=%.2f hitBtn=%d hitPanel=%d mx=%.0f my=%.0f age=%d need=%d\n",
                    sel_, c.c, c.type, c.level, c.construction_remaining, (int)Hit(upgradeR_), (int)Hit({420,606,460,100}),
                    mx_, my_, Age(), c.type < 0 ? -1 : BuildingAgeRequired(c.type, c.level + 1));
            } else dbgT -= 0.016f;
        }
        upgradeHot_ = sel_ >= 0 && !moveMode_ && Hit(upgradeR_) &&
                      cells_[sel_].level < kMaxLevel && cells_[sel_].construction_remaining <= 0.f &&
                      (cells_[sel_].type < 0 || Age() >= BuildingAgeRequired(cells_[sel_].type, cells_[sel_].level + 1));
    }

    void Update(float dt, const InputState& in) override {
        if (raidOpen_) {                                  // the raid report owns the screen until dismissed
            mx_ = in.mouseX; my_ = in.mouseY;             // the card is drawn from these too
            if (in.mouseReleased) {
                if (Hit(ReplayRect())) { StartReplay(); return; }   // watch the fight, exactly as it happened
                else raidOpen_ = false;
            }
            return;
        }
        if (battleOn_) {                                  // the defence replay: the fight, re-run
            mx_ = in.mouseX; my_ = in.mouseY;
            UpdateCamera(dt);
            if (in.mouseReleased && Hit(battleBackR_)) {   // leave the replay whenever you like
                battleOn_ = false; battleDoneT_ = -1.f; raidOpen_ = true; return;
            }
            if (!battle_.done()) {
                if (in.mouseReleased) battle_.RunToEnd(240.f);        // tap to skip to the end
                else battle_.Step(dt * battleSpeed_);
                // A replay must not touch the live village. MaybeRaid() already applied this raid's
                // damage when it happened, and the fight on screen is the recorded one playing back:
                // writing b.dead into cells_ here wrecked the whole castle every time a replay was
                // watched, and the next save kept it. The battle draws its own falling buildings.
            } else {
                if (battleDoneT_ < 0.f) battleDoneT_ = 0.f;
                battleDoneT_ += dt;
                if (battleDoneT_ > 3.f) { battleOn_ = false; battleDoneT_ = -1.f; raidOpen_ = true; }
            }
            return;
        }
        t_ += dt;
        UpdateVillagers(dt);
        peace_ = std::max(0.f, peace_ - dt);
        // A raid used to be looked at exactly once, when the castle screen first opened, so a session left
        // running never got raided no matter how long the treaty had been out. Check again as the session
        // goes on: the treaty running out now means something while he is watching it run out.
        raidCheckT_ += dt;
        if (raidCheckT_ >= 30.f) { raidCheckT_ = 0.f; MaybeRaid(); }
        toastT_ = std::max(0.f, toastT_ - dt);
        nextT_ -= dt;
        if (nextT_ <= 0.f) {
            nextT_ = 2.f;
            // A goal met while he is standing here - an upgrade finishing, a raid held off - has to pay
            // now. Settling only when the castle screen opens meant the next-goal line skipped it and the
            // gold waited until he left the screen and came back: the Keep reached level 2, the line moved
            // on to level 5, and the 2 gold for level 2 never arrived.
            if (drag_ < 0) SettleObjectives();
            RefreshNextObjective();
        }
        mx_ = in.mouseX; my_ = in.mouseY;
        UpdateTouch(in);
        // resources trickle in from farms / mills / quarries (spec-driven per building level)
        for (int i = 0; i < 3; ++i) res_[i] = std::min(resMax_[i], res_[i] + dt * prod_[i]);
        // autosave every 10s, but never mid-drag
        saveT_ += dt;
        if (saveT_ >= 10.f) {
            saveT_ = 0.f;
            if (drag_ < 0) SaveLayout();
        }
        TickTimers(dt);
        TickTraining(dt);
        if (saveWarnT_ > 0.f) saveWarnT_ = std::max(0.f, saveWarnT_ - dt);

        LayoutHud();
        hover_ = (OverUi() ? -1 : PickBuilding(mx_, my_));
        if (!moveMode_ && !touchSeen_) UpdateCamera(dt);   // touch pans by finger instead

        if (moveMode_) {
            if (in.mousePressed && drag_ < 0 && hover_ >= 0) {         // pick up
                drag_ = hover_; dragStartGx_ = cells_[drag_].gx; dragStartGy_ = cells_[drag_].gy; sel_ = -1;
                float fgx = 0, fgy = 0; FingerGrid(fgx, fgy);
                grabOffX_ = fgx - (float)cells_[drag_].gx; grabOffY_ = fgy - (float)cells_[drag_].gy;
                if (std::getenv("CS_DEBUG_DRAG")) std::fprintf(stderr, "[drag] pick %c at %d,%d finger %.2f,%.2f off %.2f,%.2f\n",
                    cells_[drag_].c, cells_[drag_].gx, cells_[drag_].gy, fgx, fgy, grabOffX_, grabOffY_);
            }
            if (drag_ >= 0) UpdateDrag();
            if (in.mouseReleased && drag_ >= 0) { DropDrag(); return; }
        }
        if (in.mouseReleased) {
            if (std::getenv("CS_DEBUG_UPGRADE")) std::fprintf(stderr, "[rel] mx=%.0f my=%.0f swallow=%d upHot=%d sel=%d log=%d goals=%d move=%d atk=%d back=%d set=%d build=%d upBtn=%d army=%d shop=%d res=%d camp=%d\n",
                mx_, my_, (int)swallowTap_, (int)upgradeHot_, sel_, (int)logHot_, (int)goalsHot_, (int)moveHot_, (int)attackHot_, (int)backHot_, (int)settingsHot_, (int)builderHot_, (int)upgradeBtnHot_, (int)armyHot_, (int)shopHot_, (int)researchHot_, (int)campaignHot_);
            if (swallowTap_) { swallowTap_ = false; return; }   // that release ended a pan, not a tap
            if (logHot_) { s_->changeScene(CreateBattleLogScene()); return; }
            if (goalsHot_ || nextHot_) { s_->changeScene(CreateObjectivesScene()); return; }
            if (moveHot_) { moveMode_ = !moveMode_; drag_ = -1; sel_ = -1; Toast(moveMode_ ? "Move mode: drag buildings and walls. Tap a wall to turn it." : "Layout saved"); return; }
            if (moveMode_) return;
            if (attackHot_) s_->changeScene(CreateHeroSelectScene());
            else if (backHot_) s_->changeScene(CreateTitleScene());
            else if (settingsHot_) { SetSettingsReturn(1); s_->changeScene(CreateSettingsScene()); return; }
            else if (builderHot_) { s_->changeScene(CreateBuildScene()); return; }
            else if (upgradeBtnHot_) { s_->changeScene(CreateUpgradeScene()); return; }
            else if (armyHot_) { s_->changeScene(CreateArmyScene()); return; }
            else if (shopHot_) { s_->changeScene(CreateShopScene()); return; }
            else if (researchHot_) { s_->changeScene(CreateResearchScene()); return; }
            else if (campaignHot_) { s_->changeScene(CreateCampaignScene()); return; }
            else if (upgradeHot_) DoUpgrade();
            else if (!OverUi()) sel_ = hover_;
        }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        p.ox = kOX + camX_; p.oy = kOY + camY_; p.tw = kTW; p.th = kTH;
        p.zoom = zoom_; p.zpx = kOX + camX_; p.zpy = kOY + camY_;   // world layer only
        wz_ = zoom_;
        atlasOk_ = s_->assets->TextureSize(kAtlas).x > 0;
        atlas_ = s_->assets->LoadTexture(kAtlas);

        DrawGround(p);
        DrawCloudShadows(p);

        int sgx = 0, sgy = 0; float sdepth = 0;
        if (drag_ >= 0) {                                              // show the carried building on its target tile
            Cell& c = cells_[drag_]; sgx = c.gx; sgy = c.gy; sdepth = c.depth;
            c.gx = dragTx_; c.gy = dragTy_; c.depth = 1000.f;
            {   // the sprite follows the finger between tiles, the snap and the outline stay on the grid
                float fgx = 0, fgy = 0; FingerGrid(fgx, fgy);
                c.fx = std::clamp(fgx - grabOffX_ - (float)dragTx_, -0.5f, 0.5f);
                c.fy = std::clamp(fgy - grabOffY_ - (float)dragTy_, -0.5f, 0.5f);
            }
        }
        items_.clear();
        for (int i = 0; i < (int)cells_.size(); ++i) items_.push_back({ cells_[i].depth, [=, this, &p] { DrawCell(p, i); } });
        for (auto& d : decor_) { auto q = d; items_.push_back({ q.gx + q.gy + 0.5f, [=, this, &p] { DrawDecor(p, q); } }); }
        if (battleOn_) {                              // the raiders and your garrison, sorted into the castle
            for (int i = 0; i < (int)battle_.units().size(); ++i) {
                const cs::DefUnit& u = battle_.units()[i];
                if (!u.alive && u.deadT > 1.2f) continue;
                items_.push_back({ u.gx + u.gy + 0.45f, [=, this, &p] { DrawBattleUnit(p, i); } });
            }
        }
        std::stable_sort(items_.begin(), items_.end(), [](const Item& a, const Item& b) { return a.depth < b.depth; });
        for (auto& it : items_) it.fn();
        if (drag_ >= 0) { Cell& c = cells_[drag_]; c.gx = sgx; c.gy = sgy; c.depth = sdepth; c.fx = c.fy = 0.f; }
        DrawGateTorches(p);
        DrawVillagers(p);
        DrawSmoke(p);
        DrawWorkDust(p);
        DrawWellWater(p);
        DrawBirds(p);

        p.zoom = 1.f; wz_ = 1.f;                       // the HUD never scales
        if (!atlasOk_) gfx::DrawTextCentered(p, 640, 330, 26, "Loading art... (put atlas_packed.png in assets/home/)", RGB(1, 1, 1));
        if (!battleOn_) { DrawHud(p); DrawInfo(p); }
        if (toastT_ > 0) {
            float a = std::min(1.f, toastT_);
            // over the field, not the top strip: a long line used to run into the resource bars on the right.
            // A line longer than the canvas is shrunk until it fits - it used to run off both edges and lose
            // its first and last words.
            float size = 24.f;
            while (size > 14.f && p.TextWidth(toast_, size) > 1200.f) size -= 1.f;
            float w = p.TextWidth(toast_, size) + 40;
            p.Fill(640 - w / 2, 492, w, 44, RGB(0.05f, 0.06f, 0.1f, 0.75f * a));
            gfx::DrawTextCentered(p, 640, 500, size, toast_, RGB(1, 0.95f, 0.75f, a));
        }
        DrawBattle(p);
        DrawRaidCard(p);
    }

private:
    struct Item { float depth; std::function<void()> fn; };
    struct Cell { char c; int gx, gy, n; Sp sp; float mult; bool flip; int level; float depth; float vs = 1.f; float fx = 0.f, fy = 0.f; int type = -1; float construction_remaining = 0.f; float construction_total = 0.f; bool is_upgrade = false; bool damaged = false; };
    struct Dec { Sp sp; float gx, gy, w; };

    // ------------------------------------------------------------------ layout
    static constexpr int   N = 8;
    static constexpr float kTW = 98.f, kTH = 67.f, kOX = 640.f, kOY = 128.f;
    // W wall  G gate  T tower  K keep(2x2)  B barracks  A archery  S stable  C church  Q quarry  L lumber  M mill
    // F farm  O silo  H store house  U guard house  Y well   . open ground
    static const char* const* Layout() { return BaseLayoutRows(); }

    // The player's Age is the Keep's level.
    int Age() const {
        for (const auto& c : cells_) if (c.c == 'K') return c.level;
        return 1;
    }

    static const char* NameOf(char c) {
        switch (c) {
        case 'K': return "Keep"; case 'B': return "Barracks"; case 'A': return "Archery Range"; case 'S': return "Stable";
        case 'C': return "Church"; case 'Q': return "Quarry"; case 'L': return "Lumber Yard"; case 'M': return "Mill";
        case 'F': return "Farm"; case 'O': return "Silo"; case 'H': return "Store House"; case 'U': return "Guard House";
        case 'T': return "Archer Tower"; case 'Y': return "Well"; case 'W': return "Wall"; case 'G': return "Gate"; default: return "";
        }
    }

    // Base-layout cell char -> BuildingData type (bought cells already store their type).
    static int TypeForChar(char c) {
        switch (c) {
        case 'M': return 4; case 'F': return 5; case 'L': return 6; case 'Q': return 7; case 'H': return 8;
        default: return -1;
        }
    }

    void Build() {
        cells_.clear(); decor_.clear();
        const char* const* L = Layout();
        bool used[N][N] = {};
        for (int gy = 0; gy < N; ++gy)
            for (int gx = 0; gx < N; ++gx) {
                char c = L[gy][gx];
                if (used[gy][gx]) continue;
                // Level 1 for every base-layout piece: this is a new castle, and the starting village is
                // where the player begins. A per-tile hash used to land in the level field here, so a
                // brand-new village opened with its farms, mills, towers and store house at levels 3-9 -
                // "Farm Level 7, Cost 825,000" on the first screen, caps in the hundreds of thousands,
                // and on the second launch eight objectives (45 gold) paid themselves off those levels.
                Cell k{ c, gx, gy, 1, WALL, 1.f, false, 1, gx + gy + 1.f };
                bool edgeH = (gy == 0 || gy == N - 1);
                switch (c) {
                case 'W': k.sp = WALL; k.mult = 1.0f; k.vs = 0.5f; k.flip = !edgeH; break;
                case 'G': k.sp = GATE; k.mult = 1.0f; k.vs = 0.66f; k.flip = !edgeH; break;
                case 'T': k.sp = TOWER; k.mult = 0.95f; break;
                case 'K': k.sp = KEEP; k.n = 2; k.level = 1; k.mult = 1.1f; k.depth = gx + gy + 2.f; used[gy][gx + 1] = used[gy + 1][gx] = used[gy + 1][gx + 1] = true; break;
                case 'B': k.sp = BARRACKS; k.mult = 1.35f; break;
                case 'A': k.sp = ARCHERY; k.mult = 1.35f; break;
                case 'S': k.sp = STABLE; k.mult = 1.35f; break;
                case 'C': k.sp = CHURCH; k.mult = 1.5f; break;
                case 'Q': k.sp = QUARRY; k.mult = 1.4f; break;
                case 'L': k.sp = LUMBER; k.mult = 1.35f; break;
                case 'M': k.sp = MILL; k.mult = 1.35f; break;
                case 'F': k.sp = FARM; k.mult = 1.4f; break;
                case 'O': k.sp = SILO; k.mult = 1.2f; break;
                case 'H': k.sp = STORE; k.mult = 1.3f; break;
                case 'U': k.sp = GUARD; k.mult = 1.2f; break;
                case 'Y': k.sp = WELL; k.mult = 0.9f; break;
                default: continue;
                }
                cells_.push_back(k);
            }
        // paving + planting on the open ground inside the walls
        for (int gx = 1; gx <= 6; ++gx) decor_.push_back({ ROAD, gx + 0.5f, 4.5f, 1.0f });
        decor_.push_back({ FLOWER, 4.5f, 6.5f, 0.8f });
        decor_.push_back({ TREE, 2.5f, 3.5f, 0.9f });
        // road tiles leading out of every gate
        for (int k = 1; k <= 5; ++k) {
            decor_.push_back({ ROAD, 5.5f, -k + 0.5f, 1.0f });
            decor_.push_back({ ROAD, 2.5f, N - 1 + k + 0.5f, 1.0f });
            decor_.push_back({ ROAD, -k + 0.5f, 4.5f, 1.0f });
            decor_.push_back({ ROAD, N - 1 + k + 0.5f, 4.5f, 1.0f });
        }
        // trees and flowers on the open land
        for (int i = 0; i < 300 && (int)decor_.size() < 120; ++i) {
            float gx = -6.f + gfx::Hash01(i * 5 + 1) * 20.f, gy = -6.f + gfx::Hash01(i * 5 + 2) * 20.f;
            if (gx > -1.0f && gx < N + 1.0f && gy > -1.0f && gy < N + 1.0f) continue;
            if (std::fabs(gy - 4.5f) < 1.0f || std::fabs(gx - 5.5f) < 1.0f || std::fabs(gx - 2.5f) < 1.0f) continue;
            float sx = kOX + camX_ + (gx - gy) * kTW / 2, sy = kOY + camY_ + (gx + gy) * kTH / 2;
            if (sx < 20 || sx > kCanvasW - 20 || sy < 150 || sy > 690) continue;
            if ((sx < 300 && sy < 300) || (sx > 960 && sy < 260)) continue;
            decor_.push_back({ (i % 3 == 0) ? FLOWER : TREE, gx, gy, (i % 3 == 0) ? 0.7f : 0.85f });
        }
        LoadLayout();
        res_[0] = 42630; res_[1] = 46257; res_[2] = 16778;
        peace_ = kPeaceStart;
        cs::SaveData save;
        bool loaded = cs::LoadGame(save) && save.exists;
        if (loaded && save.peace >= 0.f) peace_ = save.peace;   // a save that has one keeps its own countdown
        if (cs::SaveWasUnreadable()) {
            // Neither the save nor its backup could be read: the old file is kept as .bad and this is a
            // fresh castle. Say so, or he finds his village replaced and nothing explaining why.
            // Only promise the kept copy when the file really was moved aside; a save folder that cannot be
            // written (which is how the save got damaged in the first place) leaves nothing to keep.
            Toast(cs::SaveUnreadableKept()
                      ? "Your save could not be read - kept as save/castle.sav.bad, new village started"
                      : "Your save could not be read and could not be moved aside - a new village was started");
            toastT_ = 12.f;
        }
        if (save.recovered) {
            // A rollback to an older copy is worth a longer look than an ordinary toast.
            Toast("Save was damaged - restored from the last backup");
            toastT_ = 8.f;
        }
        if (loaded) {
            baseCount_ = (int)cells_.size();
            if ((int)save.buildings.size() >= baseCount_) {
                for (int i = 0; i < baseCount_; ++i) {
                    const cs::SavedBuilding& b = save.buildings[i];
                    cells_[i].gx = b.gx; cells_[i].gy = b.gy;
                    cells_[i].flip = b.flip != 0; cells_[i].level = b.level;
                    cells_[i].construction_remaining = b.remaining_secs;
                    cells_[i].construction_total = b.total_secs;
                    cells_[i].damaged = b.damaged != 0;
                    cells_[i].is_upgrade = b.is_upgrade;
                    if (cells_[i].construction_remaining > 0.f) builders_busy_++;
                }
                for (size_t i = baseCount_; i < save.buildings.size(); ++i) {
                    const cs::SavedBuilding& b = save.buildings[i];
                    if (b.type < 0) continue;
                    Cell k = MakeBuilt(b.type, b.gx, b.gy); k.flip = b.flip != 0; k.level = b.level;
                    k.construction_remaining = b.remaining_secs;
                    k.construction_total = b.total_secs;
                    k.damaged = b.damaged != 0;
                    k.is_upgrade = b.is_upgrade;
                    if (k.construction_remaining > 0.f) builders_busy_++;
                    cells_.push_back(k);
                }
            } else {
                // A save written by an older build can hold fewer pieces than today's layout. Matching by
                // index would put its levels on the wrong buildings, and skipping the restore - which is
                // what this used to do - opened the castle at level 1 with every upgrade gone, and the
                // first save then wrote that over the player's file. Match what it does hold by grid
                // position, and add the pieces it bought the same way the normal path does.
                for (const cs::SavedBuilding& b : save.buildings) {
                    if (b.type >= 0) continue;                        // bought: added below
                    for (auto& c : cells_) {
                        if (c.gx != b.gx || c.gy != b.gy) continue;
                        c.flip = b.flip != 0;
                        c.level = std::clamp(b.level, 1, kMaxLevel);
                        c.construction_remaining = b.remaining_secs;
                        c.construction_total = b.total_secs;
                        c.damaged = b.damaged != 0;
                        c.is_upgrade = b.is_upgrade;
                        if (c.construction_remaining > 0.f) builders_busy_++;
                        break;
                    }
                }
                for (const cs::SavedBuilding& b : save.buildings) {
                    if (b.type < 0 || b.type >= cs::kSaveBuildTypes) continue;
                    Cell k = MakeBuilt(b.type, b.gx, b.gy);
                    k.flip = b.flip != 0; k.level = std::clamp(b.level, 1, kMaxLevel);
                    k.construction_remaining = b.remaining_secs;
                    k.construction_total = b.total_secs;
                    k.damaged = b.damaged != 0;
                    k.is_upgrade = b.is_upgrade;
                    if (k.construction_remaining > 0.f) builders_busy_++;
                    cells_.push_back(k);
                }
                oldLayoutSave_ = true;
                Toast("Save from an older build - your buildings were restored by position");
                toastT_ = 8.f;
            }
            PlaceBoughtBuildings(save);
        }
        // all cells are finalized (saved levels + bought buildings), so economy can be recomputed
        RecomputeEconomy();
        if (villagers_.empty()) SpawnVillagers();
        if (loaded) for (int i = 0; i < 3; ++i) res_[i] = std::clamp(save.resources[i], 0.f, resMax_[i]);
        gold_ = (loaded && save.hasGold) ? save.gold : 500;
        trophies_ = loaded ? save.trophies : 102;
        pennants_ = loaded ? save.pennants : 0;
        for (int i = 0; i < kResearchN; ++i) researchLv_[i] = loaded ? save.research[i] : 0;
        researchActive_ = loaded ? save.research_active : -1;
        researchRemaining_ = loaded ? save.research_remaining : 0.f;
        researchTotal_ = loaded ? save.research_total : 0.f;
        sel_ = hover_ = -1;
        // Catch the timers up for the time the game spent closed. A save written before this field
        // existed carries saved_at = 0 and simply gets no catch-up rather than a guessed one.
        if (loaded) {
            train_ = save.training;
            for (int i = 0; i < kSaveTroopTypes; ++i) army_[i] = save.army[i];
        }
        if (loaded && save.saved_at > 0) {
            const long long now = (long long)std::time(nullptr);
            const long long gap = now - save.saved_at;
            if (gap > 0) {
                const float elapsed = (float)std::min<long long>(gap, 7LL * 86400LL);
                if (elapsed > 1.f) {
                    TickTimers(elapsed);
                    TickTraining(elapsed);
                    // the peace treaty is a plain countdown, ticked in Update like the others
                    peace_ = std::max(0.f, peace_ - elapsed);
                    // farms, mills and quarries kept working too, up to the storage caps
                    for (int i = 0; i < 3; ++i)
                        res_[i] = std::min(resMax_[i], res_[i] + prod_[i] * elapsed);
                }
            }
        }
    }

    // Construction and research timers, advanced by real seconds. Called every frame from Update, and
    // once on entry with the time the game spent closed: the timers used to stop dead the moment the
    // window was shut, so an upgrade you left running overnight was exactly where you left it.
    void TickTimers(float dtReal) {
        const float step = dtReal * kTimeScale;
        for (auto& c : cells_) {
            if (c.construction_remaining > 0.f) {
                c.construction_remaining -= step;
                if (c.construction_remaining <= 0.f) {
                    // construction complete
                    c.construction_remaining = 0.f;
                    // The finished cell is no longer an upgrade in progress. Leaving the flag set wrote
                    // `is_upgrade 1` with a zero timer into the save, so a finished building claimed to
                    // be under construction for ever after.
                    const bool wasUpgrade = c.is_upgrade;
                    c.is_upgrade = false;
                    if (wasUpgrade) {
                        if (c.level < kMaxLevel) {
                            ++c.level;
                            RecomputeEconomy();
                            SaveLayout();
                            Toast(std::string(NameOf(c.c)) + " upgraded to level " + std::to_string(c.level));
                        } else {
                            Toast(std::string(NameOf(c.c)) + " already at max level");
                        }
                    } else {
                        // new building finished: it now produces/stores at level 1
                        RecomputeEconomy();
                        SaveLayout();
                        Toast(std::string(NameOf(c.c)) + " construction complete");
                    }
                    builders_busy_ = std::max(0, builders_busy_ - 1);
                }
            }
        }
        // University research runs whether or not the research screen is open
        if (researchActive_ >= 0 && researchRemaining_ > 0.f) {
            researchRemaining_ -= step;
            if (researchRemaining_ <= 0.f) {
                researchRemaining_ = 0.f;
                if (researchLv_[researchActive_] < kMaxResearchLevel) ++researchLv_[researchActive_];
                Toast(std::string(kResearch[researchActive_].name) + " complete (Lv " + std::to_string(researchLv_[researchActive_]) + ")");
                researchActive_ = -1;
                RecomputeEconomy();
                SaveLayout();
            }
        }
    }

    // Troops train in real seconds, the same clock the Army screen uses. Anything that finishes is added
    // to the army and written straight back, so the count survives leaving the village.
    void TickTraining(float dtReal) {
        if (train_.empty() || dtReal <= 0.f) return;
        bool done = false;
        float left = dtReal;
        while (!train_.empty()) {
            train_.front().remaining -= left;
            if (train_.front().remaining > 0.f) break;
            const int tr = train_.front().troop;
            if (tr >= 0 && tr < kSaveTroopTypes) ++army_[tr];
            left = -train_.front().remaining;   // the rest of the gap carries to the next troop
            train_.erase(train_.begin());
            done = true;
            if (left <= 0.f) break;
        }
        if (!done) return;
        cs::SaveData save;
        cs::LoadGame(save);
        save.exists = true;
        for (int i = 0; i < kSaveTroopTypes; ++i) save.army[i] = army_[i];
        save.training = train_;
        Persist(save);
    }

    // Per-cell production and storage, covering base-layout cells and bought cells (type >= 0).
    void RecomputeEconomy() {
        prod_[0] = prod_[1] = prod_[2] = 0.f;
        // Base caps are a clone design choice; storage buildings add to them.
        resMax_[0] = 150000.f; resMax_[1] = 150000.f; resMax_[2] = 67500.f;
        for (auto& c : cells_) {
            if (!c.is_upgrade && c.construction_remaining > 0.f) continue; // new build: nothing until done
            int type = c.type >= 0 ? c.type : TypeForChar(c.c);
            // A wrecked building is rubble on the screen and costs gold to repair, so it must not keep
            // filling the stores while it sits there - only production stops, its storage still counts, so
            // a wrecked Storehouse never cuts the stock the castle already holds.
            int pr = c.damaged ? -1 : BuildingProductionResource(type);
            if (pr >= 0) prod_[pr] += BuildingProductionPerSecond(type, c.level);
            if (c.c == 'O') resMax_[0] += SiloFoodStorage(c.level); // Silo is village-only, no type index
            else {
                int sr = BuildingStorageResource(type);
                if (sr >= 0) resMax_[sr] += BuildingStorageAmount(type, c.level);
            }
        }
        // University production research (farm / mill / quarry lines)
        static const int kProdResearch[3] = { 2, 3, 4 };
        for (int i = 0; i < 3; ++i) prod_[i] *= ResearchMultiplier(researchLv_[kProdResearch[i]]);
        // the Shop and the battle loot bank clamp against the same caps the HUD calls "Max"
        for (int i = 0; i < 3; ++i) Game().storageMax[i] = resMax_[i];
        if (std::getenv("CS_DEBUG_PROD")) {
            int n = 0;
            for (const Cell& c : cells_) if (c.damaged) ++n;
            std::fprintf(stderr, "[prod] food %.3f wood %.3f stone %.3f caps %.0f %.0f %.0f damaged %d\n",
                         prod_[0], prod_[1], prod_[2], resMax_[0], resMax_[1], resMax_[2], n);
        }
    }

    static constexpr int kMaxLevel = 10;
    static constexpr long long kRaidGapSecs = 3 * 3600;   // a castle is raided at most once every three hours
    // The peace treaty the HUD has always counted down. A new castle starts under it, and while it
    // runs nothing raids you - the countdown used to be decoration and a fresh player was hit on
    // their first visit to Home, before they had any troops to defend with.
    static constexpr float kPeaceStart = 14 * 3600.f + 38 * 60.f + 25.f;
    // Gold can buy a build or upgrade to its end. One gold per two real minutes left, never less
    // than three, so finishing a long Keep upgrade costs a raid's worth of gold rather than a penny.
    static int FinishGold(const Cell& c) {
        const int realSecs = (int)std::ceil(c.construction_remaining / kTimeScale);
        return std::max(3, (realSecs + 119) / 120);
    }
    void DoFinishNow() {
        Cell& c = cells_[sel_];
        const int cost = FinishGold(c);
        if (gold_ < cost) { Toast("Not enough gold to finish this"); return; }
        s_->audio->PlayEvent("ui/click");
        gold_ -= cost;
        c.construction_remaining = 0.0001f;   // the timer ticks it out on the next frame
        SaveLayout();
    }

    static void RepairCost(const Cell& c, int cost[3]) {
        const int lv = std::max(1, c.level);
        cost[0] = 30 * lv; cost[1] = 20 * lv; cost[2] = 10 * lv;
    }
    void DoRepair() {
        if (std::getenv("CS_DEBUG_UPGRADE")) std::fprintf(stderr, "[repair] sel=%d\n", sel_);
        Cell& c = cells_[sel_];
        int cost[3]; RepairCost(c, cost);
        for (int i = 0; i < 3; ++i) if (res_[i] < cost[i]) { Toast("Not enough resources to repair"); return; }
        for (int i = 0; i < 3; ++i) res_[i] -= cost[i];
        c.damaged = false;
        // A repaired building has to start earning again on this frame: production is a sum worked out by
        // RecomputeEconomy, and without this the building looked fixed but stayed silent until a restart.
        RecomputeEconomy();
        SaveLayout();
        Toast(std::string(NameOf(c.c)) + " repaired");
    }

    void DoUpgrade() {
        if (std::getenv("CS_DEBUG_UPGRADE")) std::fprintf(stderr, "[do0] sel=%d n=%d\n", sel_, (int)cells_.size());
        s_->audio->PlayEvent("ui/click");
        if (sel_ < 0 || sel_ >= (int)cells_.size()) return;
        Cell& c = cells_[sel_];
        if (c.damaged) { DoRepair(); return; }
        if (c.level >= kMaxLevel) { Toast("Already at max level"); return; }
        // Finishing a build for gold does not need a free builder - it is the builder's work being bought
        // out. This check used to come first, so with all four busy the panel's green Finish button only
        // said "No builders free" and the gold price it showed could not be paid.
        if (c.construction_remaining > 0.f) { DoFinishNow(); return; }
        if (builders_busy_ >= 4) { Toast("No builders free"); return; }
        const bool isKeep = (c.c == 'K');
        if (c.type >= 0 && Age() < BuildingAgeRequired(c.type, c.level + 1)) {
            Toast("Requires Age " + std::to_string(BuildingAgeRequired(c.type, c.level + 1)));
            return;
        }
        int cost[3];
        if (isKeep) { cost[0] = 0; cost[1] = KeepUpgradeCostWood(c.level); cost[2] = 0; }
        else BuildingUpgradeCost(c.type, c.level, cost);
        if (std::getenv("CS_DEBUG_UPGRADE")) std::fprintf(stderr, "[do] sel=%d c=%c lvl=%d cost=%d,%d,%d res=%.0f,%.0f,%.0f busy=%d damaged=%d\n",
            sel_, c.c, c.level, cost[0], cost[1], cost[2], res_[0], res_[1], res_[2], builders_busy_, (int)c.damaged);
        for (int i = 0; i < 3; ++i) if (res_[i] < cost[i]) { Toast("Not enough resources to upgrade"); return; }
        for (int i = 0; i < 3; ++i) res_[i] -= cost[i];
        c.construction_total = isKeep ? (float)KeepUpgradeSeconds(c.level) : (float)BuildingUpgradeSeconds(c.type, c.level);
        c.construction_remaining = c.construction_total;
        c.is_upgrade = true;
        builders_busy_++;
        SaveLayout();
        Toast(std::string(NameOf(c.c)) + " upgrade started");
    }

    // Buildings bought on the Build screen are placed on free ground, one per type left in the save.
    // Each one starts a builder, so only as many go up as there are builders free - the rest stay in
    // the save and are placed on a later visit. Without this a save could open five builds at once
    // against a HUD that says 4, and the Build screen let you buy them all in one visit.
    void PlaceBoughtBuildings(cs::SaveData& save) {
        bool placed = false, noRoom = false;
        int freeBuilders = std::max(0, cs::kBuilderCap - builders_busy_);
        for (int t = 0; t < cs::kSaveBuildTypes; ++t)
            while (save.built[t] > 0 && freeBuilders > 0) {
                int fx = -1, fy = -1;
                for (int y = 1; y < N - 1 && fx < 0; ++y)
                    for (int x = 1; x < N - 1 && fx < 0; ++x) {
                        bool free = true;
                        for (auto& o : cells_) if (x < o.gx + o.n && x + 1 > o.gx && y < o.gy + o.n && y + 1 > o.gy) { free = false; break; }
                        if (free) { fx = x; fy = y; }
                    }
                if (fx < 0) { noRoom = true; break; }
                Cell k = MakeBuilt(t, fx, fy); k.depth = fx + fy + 1.f;
                // newly bought buildings start under construction and occupy a builder
                k.construction_total = BuildingUpgradeSeconds(t, 0);
                k.construction_remaining = k.construction_total;
                k.is_upgrade = false;
                cells_.push_back(k); --save.built[t]; placed = true; ++builders_busy_; --freeBuilders;
            }
        int waiting = 0;
        for (int t = 0; t < cs::kSaveBuildTypes; ++t) waiting += save.built[t];
        if (placed) {
            save.buildings.clear();
            for (auto& c : cells_) {
                cs::SavedBuilding sb{ c.gx, c.gy, c.level, c.flip ? 1 : 0, c.type };
                sb.remaining_secs = c.construction_remaining; sb.total_secs = c.construction_total; sb.is_upgrade = c.is_upgrade;
                save.buildings.push_back(sb);
            }
            Persist(save);
            Toast(waiting > 0 ? "New building placed - the rest wait for a free builder"
                              : "New building placed. Use Move to arrange it");
        }
        else if (noRoom) Toast("No free tile for new building");
        else if (waiting > 0) Toast("No builder free - the new building waits in Build");
    }

    Cell MakeBuilt(int t, int gx, int gy) {
        static const char kCh[cs::kSaveBuildTypes] = { 'B', 'A', 'S', 'C', 'M', 'F', 'L', 'Q', 'H', 'U' };
        static const Sp kSpr[cs::kSaveBuildTypes] = { BARRACKS, ARCHERY, STABLE, CHURCH, MILL, FARM, LUMBER, QUARRY, STORE, GUARD };
        static const float kMul[cs::kSaveBuildTypes] = { 1.35f, 1.35f, 1.35f, 1.5f, 1.35f, 1.4f, 1.35f, 1.4f, 1.3f, 1.2f };
        Cell k{ kCh[t], gx, gy, 1, kSpr[t], kMul[t], false, 1, gx + gy + 1.f };
        k.type = t;
        return k;
    }
    int baseCount_ = 0;

    void OnExit() override { SaveLayout(); }

    // ------------------------------------------------------------------ sprite drawing
    // Footprint-centred: (fx, fy) = centre of the footprint on screen, widthPx = on-screen width of the opaque art.
    void DrawFoot(Sp id, float fx, float fy, float footHalfH, float widthPx, bool flip = false, Color tint = RGB(1, 1, 1), float vs = 1.f) {
        if (!atlasOk_) return;
        const SpD& d = kSp[id];
        float k = widthPx * wz_ / (float)(d.x1 - d.x0), cxm = (d.x0 + d.x1) * 0.5f;
        float x = flip ? fx - (kCell - cxm) * k : fx - cxm * k;
        float y = fy + footHalfH * wz_ - d.y1 * k * vs;
        Rect uv{ d.cx / kAtlasW, d.cy / kAtlasH, kCell / kAtlasW, kCell / kAtlasH };
        if (flip) { uv.x += uv.w; uv.w = -uv.w; }
        s_->render->DrawSprite(atlas_, { x, y, kCell * k, kCell * k * vs }, uv, tint);
    }
    // Icons: fit the opaque art into a `size` box centred on (cx, cy).
    void DrawIconSp(Sp id, float cx, float cy, float size, Color tint = RGB(1, 1, 1)) {
        cx += s_->uiShift;      // icons are sprites: the painter's shift does not reach them
        if (!atlasOk_) return;
        const SpD& d = kSp[id];
        float bw = (float)(d.x1 - d.x0), bh = (float)(d.y1 - d.y0), k = size / std::max(bw, bh);
        float x = cx - ((d.x0 + d.x1) * 0.5f) * k, y = cy - ((d.y0 + d.y1) * 0.5f) * k;
        Rect uv{ d.cx / kAtlasW, d.cy / kAtlasH, kCell / kAtlasW, kCell / kAtlasH };
        s_->render->DrawSprite(atlas_, { x, y, kCell * k, kCell * k }, uv, tint);
    }

    Vec2 FootCentre(const gfx::Painter& p, const Cell& c) const { return p.S(c.gx + c.fx + c.n * 0.5f, c.gy + c.fy + c.n * 0.5f); }

    void DrawCell(gfx::Painter& p, int i) {
        const Cell& c = cells_[i];
        Vec2 f = FootCentre(p, c);
        float w = c.n * kTW * c.mult;
        bool hot = (i == hover_), sel = (i == sel_);
        float bob = sel ? std::sin(t_ * 6.f) * 2.f : 0.f;
        // soft ground shadow
        p.Ellipse(f.x + 6, f.y + 6, w * 0.45f, w * 0.2f, RGB(0.05f, 0.2f, 0.05f, 0.28f), 14);
        if (i == drag_) {
            bob = 6.f;                 // the footprint tint is drawn over the sprite, below
        } else if (hot || sel) {   // footprint highlight
            Vec2 a = p.S((float)c.gx, (float)c.gy), b = p.S(c.gx + (float)c.n, (float)c.gy), d = p.S(c.gx + (float)c.n, c.gy + (float)c.n), e = p.S((float)c.gx, c.gy + (float)c.n);
            p.Quad(a, b, d, e, sel ? RGB(1.f, 0.9f, 0.3f, 0.45f) : RGB(1.f, 1.f, 1.f, 0.25f));
        }
        Color tint = (hot && !sel) ? RGB(1.12f, 1.12f, 1.12f) : RGB(1, 1, 1);
        if (i == drag_) tint = dragOk_ ? RGB(0.85f, 1.15f, 0.85f) : RGB(1.2f, 0.72f, 0.7f);   // valid / invalid at a glance
        DrawFoot(c.sp, f.x, f.y - bob, c.n * kTH * 0.5f, w, c.flip, tint, c.vs);
        if (moveMode_ && i != drag_) {     // drawn over the sprite so every movable piece reads at a glance
            Vec2 a = p.S((float)c.gx, (float)c.gy), bb = p.S(c.gx + (float)c.n, (float)c.gy);
            Vec2 dd = p.S(c.gx + (float)c.n, c.gy + (float)c.n), ee = p.S((float)c.gx, c.gy + (float)c.n);
            const float fill = hot ? 0.26f : 0.13f, edge = hot ? 0.95f : 0.62f;
            p.Quad(a, bb, dd, ee, RGB(1.f, 0.97f, 0.82f, fill));
            const float lw = hot ? 3.f : 2.f;
            const Color lc = hot ? RGB(1.f, 0.98f, 0.72f, edge) : RGB(1.f, 0.96f, 0.80f, edge);
            p.Line(a, bb, lw, lc); p.Line(bb, dd, lw, lc); p.Line(dd, ee, lw, lc); p.Line(ee, a, lw, lc);
        }
        if (i == drag_) {          // the placement tile, over the sprite so it always reads
            Vec2 a = p.S((float)c.gx, (float)c.gy), b = p.S(c.gx + (float)c.n, (float)c.gy), d = p.S(c.gx + (float)c.n, c.gy + (float)c.n), e = p.S((float)c.gx, c.gy + (float)c.n);
            p.Quad(a, b, d, e, dragOk_ ? RGB(0.25f, 1.f, 0.3f, 0.30f) : RGB(1.f, 0.2f, 0.15f, 0.38f));
            p.Line(a, b, 3.f, dragOk_ ? RGB(0.4f, 1.f, 0.4f, 0.9f) : RGB(1.f, 0.3f, 0.25f, 0.95f));
            p.Line(b, d, 3.f, dragOk_ ? RGB(0.4f, 1.f, 0.4f, 0.9f) : RGB(1.f, 0.3f, 0.25f, 0.95f));
            p.Line(d, e, 3.f, dragOk_ ? RGB(0.4f, 1.f, 0.4f, 0.9f) : RGB(1.f, 0.3f, 0.25f, 0.95f));
            p.Line(e, a, 3.f, dragOk_ ? RGB(0.4f, 1.f, 0.4f, 0.9f) : RGB(1.f, 0.3f, 0.25f, 0.95f));
        }
        if (c.damaged) {                        // wrecked by the last raid: scorch, rubble and smoke
            const float hh = w * 0.62f;
            {   // a dark smoke stain over the whole footprint, so a wrecked building reads at a glance
                Vec2 a = p.S((float)c.gx, (float)c.gy), b = p.S(c.gx + (float)c.n, (float)c.gy);
                Vec2 d = p.S(c.gx + (float)c.n, c.gy + (float)c.n), e = p.S((float)c.gx, c.gy + (float)c.n);
                p.Quad(a, b, d, e, RGB(0.20f, 0.14f, 0.10f, 0.34f));
            }
            p.Ellipse(f.x, f.y - hh * 0.30f, w * 0.34f, hh * 0.30f, RGB(0.18f, 0.15f, 0.13f, 0.42f), 18);
            for (int k = 0; k < 9; ++k) {
                const float hx = gfx::Hash01((unsigned)(i * 13 + k * 7 + 1));
                const float hy = gfx::Hash01((unsigned)(i * 29 + k * 11 + 3));
                const float rx = f.x - w * 0.34f + hx * w * 0.68f;
                const float ry = f.y - 2.f - hy * 12.f;
                const float rr = 4.f + 4.5f * hx;
                p.Disc(rx, ry + 2.f, rr * 1.05f, RGB(0.10f, 0.09f, 0.08f, 0.35f));
                p.Disc(rx, ry, rr, RGB(0.50f + 0.12f * hy, 0.47f + 0.10f * hy, 0.43f + 0.08f * hy, 0.97f));
                p.Disc(rx - rr * 0.3f, ry - rr * 0.35f, rr * 0.55f, RGB(0.64f, 0.61f, 0.56f, 0.9f));
            }
            for (int k = 0; k < 3; ++k) {
                const float ph = std::fmod(t_ * 0.30f + (float)k * 0.33f + (float)(i % 7) * 0.11f, 1.f);
                p.Disc(f.x + 10.f * ph, f.y - hh * 0.55f - 34.f * ph, 5.f + 8.f * ph,
                       RGB(0.55f, 0.52f, 0.50f, 0.26f * (1.f - ph)));
            }
        }
        if (c.construction_remaining > 0.f) {   // under construction: grey tint + progress bar
            Vec2 a = p.S((float)c.gx, (float)c.gy), b = p.S(c.gx + (float)c.n, (float)c.gy), d = p.S(c.gx + (float)c.n, c.gy + (float)c.n), e = p.S((float)c.gx, c.gy + (float)c.n);
            p.Quad(a, b, d, e, RGB(0.1f, 0.1f, 0.1f, 0.45f));
            float frac = c.construction_total > 0.f ? 1.f - c.construction_remaining / c.construction_total : 0.f;
            frac = std::clamp(frac, 0.f, 1.f);
            float bw = 64.f, bx = f.x - bw / 2, by = f.y - kTH * 1.1f;
            p.Fill(bx - 1, by - 1, bw + 2, 9, RGB(0.f, 0.f, 0.f, 0.6f));
            p.Fill(bx, by, bw * frac, 7, RGB(0.3f, 0.85f, 0.3f));

            // scaffolding over the footprint, and a builder swinging a hammer at its foot
            const float hw = w * 0.42f, hh = w * 0.62f;
            const Color wood = RGB(0.52f, 0.36f, 0.20f, 0.92f), woodDark = RGB(0.38f, 0.25f, 0.13f, 0.92f);
            p.Line({ f.x - hw, f.y - hh }, { f.x - hw, f.y + 4.f }, 3.5f, wood);
            p.Line({ f.x + hw, f.y - hh }, { f.x + hw, f.y + 4.f }, 3.5f, wood);
            for (int lv = 1; lv <= 2; ++lv) {
                const float yy = f.y - hh * (float)lv / 2.6f;
                p.Line({ f.x - hw, yy }, { f.x + hw, yy }, 2.5f, woodDark);
            }
            p.Line({ f.x - hw, f.y }, { f.x + hw, f.y - hh * 0.75f }, 2.f, wood);
            p.Line({ f.x + hw, f.y }, { f.x - hw, f.y - hh * 0.75f }, 2.f, wood);
            const float bx2 = f.x - hw - 14.f, by2 = f.y + 6.f;
            p.Ellipse(bx2, by2, 8.f, 3.5f, RGB(0.f, 0.f, 0.f, 0.22f), 12);
            p.Figure(bx2, by2, 1.2f, RGB(0.45f, 0.33f, 0.22f), RGB(0.93f, 0.78f, 0.62f), t_ * 5.f, false);
            const float sw = std::sin(t_ * 6.f) * 0.9f;
            p.Line({ bx2 + 5.f, by2 - 12.f }, { bx2 + 11.f + 5.f * sw, by2 - 20.f + 6.f * sw }, 2.f, RGB(0.30f, 0.22f, 0.14f));
            p.Disc(bx2 + 11.f + 5.f * sw, by2 - 20.f + 6.f * sw, 3.f, RGB(0.55f, 0.55f, 0.58f));
        }
        if (c.c == 'Q' || c.c == 'F' || c.c == 'L') {   // little "ready to collect" pulse
            float a = 0.5f + 0.5f * std::sin(t_ * 3.f + c.gx);
            Vec2 top = { f.x, f.y - kTH * 0.9f };
            DrawIconSp(c.c == 'F' ? FOOD : (c.c == 'L' ? WOOD : STONE), top.x, top.y - 6 * a, 20.f, RGB(1, 1, 1, 0.55f + 0.45f * a));
        }
    }

    void DrawDecor(gfx::Painter& p, const Dec& d) {
        Vec2 f = p.S(d.gx, d.gy);
        float w = kTW * d.w;
        if (d.sp == TREE) {
            p.Ellipse(f.x + 5, f.y + 4, w * 0.35f, w * 0.12f, RGB(0.05f, 0.2f, 0.05f, 0.3f), 10);
            DrawFoot(TREE, f.x, f.y, 4.f, w * 0.9f);
        } else if (d.sp == ROAD) DrawFoot(ROAD, f.x, f.y, kTH * 0.5f, w * 1.0f);
        else DrawFoot(d.sp, f.x, f.y, kTH * 0.3f, w);
    }

    // ------------------------------------------------------------------ move mode
    bool Overlaps(int a, int ax, int ay, int b) const {
        const Cell& o = cells_[b];
        return b != a && ax < o.gx + o.n && ax + cells_[a].n > o.gx && ay < o.gy + o.n && ay + cells_[a].n > o.gy;
    }
    // Where the finger is, in grid coordinates, undoing the camera and the zoom.
    void FingerGrid(float& gx, float& gy) const {
        float dx = (mx_ - (kOX + camX_)) / zoom_ / (kTW * 0.5f);
        float dy = ((my_ + kTH * 0.6f - (kOY + camY_)) / zoom_) / (kTH * 0.5f);
        gx = (dx + dy) * 0.5f; gy = (dy - dx) * 0.5f;
    }
    void UpdateDrag() {
        const Cell& c = cells_[drag_];
        float gx = 0, gy = 0; FingerGrid(gx, gy);
        // The building keeps the grab point under the finger: no jump to the finger or to its centre.
        int tx = (int)std::lround(gx - grabOffX_), ty = (int)std::lround(gy - grabOffY_);
        // Left as-is (not clamped) so a drop outside the island is visibly refused instead of sliding in.
        dragTx_ = tx; dragTy_ = ty;
        dragOk_ = tx >= 0 && ty >= 0 && tx + c.n <= N && ty + c.n <= N;   // the buildable square only
        if (dragOk_) for (int i = 0; i < (int)cells_.size(); ++i) if (Overlaps(drag_, dragTx_, dragTy_, i)) { dragOk_ = false; break; }
        static float dbgT = 0.f;
        if (std::getenv("CS_DEBUG_DRAG") && t_ - dbgT > 0.3f) { dbgT = t_; std::fprintf(stderr, "[drag] update %c target %d,%d ok=%d finger %.2f,%.2f mouse %.0f,%.0f zoom %.2f\n", c.c, dragTx_, dragTy_, (int)dragOk_, gx, gy, mx_, my_, zoom_); }
        dragSwap_ = -1;                                                  // 1x1 piece dropped on another 1x1 piece -> swap
        if (!dragOk_ && c.n == 1) {
            int hit = -1, cnt = 0;
            for (int i = 0; i < (int)cells_.size(); ++i) if (Overlaps(drag_, dragTx_, dragTy_, i)) { hit = i; ++cnt; }
            if (cnt == 1 && cells_[hit].n == 1) { dragSwap_ = hit; dragOk_ = true; }
        }
    }
    void DropDrag() {
        villagers_.clear();                                        // the layout moved: re-route them
        Cell& c = cells_[drag_];
        if (dragTx_ == dragStartGx_ && dragTy_ == dragStartGy_) {
            if (c.c == 'W' || c.c == 'G') { c.flip = !c.flip; Toast("Turned"); }     // a tap on a wall turns it
        } else if (dragOk_) {
            if (dragSwap_ >= 0) { cells_[dragSwap_].gx = dragStartGx_; cells_[dragSwap_].gy = dragStartGy_; cells_[dragSwap_].depth = dragStartGx_ + dragStartGy_ + cells_[dragSwap_].n; }
            c.gx = dragTx_; c.gy = dragTy_; c.depth = c.gx + c.gy + c.n;
            SaveLayout();
        } else Toast("Can't place it there");
        drag_ = -1; dragSwap_ = -1;
    }
    // layout survives leaving the screen (Attack / Log and back)
    struct Saved { int gx, gy; bool flip; };
    static std::vector<Saved>& SavedLayout() { static std::vector<Saved> v; return v; }
    void SaveLayout() {
        auto& v = SavedLayout();
        v.clear();
        for (auto& c : cells_) v.push_back({ c.gx, c.gy, c.flip });
        cs::SaveData save;
        cs::LoadGame(save);
        save.exists = true;
        for (int i = 0; i < 3; ++i) save.resources[i] = res_[i];
        save.gold = gold_;
        save.hasGold = true;
        save.pennants = pennants_;
        save.peace = peace_;
        for (int i = 0; i < kSaveTroopTypes; ++i) save.army[i] = army_[i];   // the queue is ticked here too
        save.training = train_;
        for (int i = 0; i < kResearchN; ++i) save.research[i] = researchLv_[i];
        save.research_active = researchActive_;
        save.research_remaining = researchRemaining_;
        save.research_total = researchTotal_;
        save.buildings.clear();
        save.buildings.reserve(cells_.size());
        for (auto& c : cells_) {
            cs::SavedBuilding sb{ c.gx, c.gy, c.level, c.flip ? 1 : 0, c.type };
            sb.remaining_secs = c.construction_remaining; sb.total_secs = c.construction_total; sb.is_upgrade = c.is_upgrade;
            sb.damaged = c.damaged ? 1 : 0;
            save.buildings.push_back(sb);
        }
        Persist(save);
    }
    void LoadLayout() {
        auto& v = SavedLayout();
        if (v.size() != cells_.size()) return;
        for (size_t i = 0; i < v.size(); ++i) { cells_[i].gx = v[i].gx; cells_[i].gy = v[i].gy; cells_[i].flip = v[i].flip; cells_[i].depth = v[i].gx + v[i].gy + cells_[i].n; }
    }

    // ------------------------------------------------------------------ picking
    Rect CellRect(const gfx::Painter& p, const Cell& c) const {
        Vec2 f = FootCentre(p, c);
        const SpD& d = kSp[c.sp];
        float w = c.n * kTW * c.mult, k = w / (float)(d.x1 - d.x0);
        float x = f.x - w / 2, yb = f.y + c.n * kTH * 0.5f;
        return { x, yb - d.y1 * k * c.vs, w, (d.y1 - d.y0) * k * c.vs };
    }
    int PickBuilding(float mx, float my) {
        gfx::Painter p{ s_->render, s_->assets->White() };
        p.ox = kOX + camX_; p.oy = kOY + camY_; p.tw = kTW; p.th = kTH;
        int best = -1; float bd = -1;
        for (int i = 0; i < (int)cells_.size(); ++i) {
            Rect r = CellRect(p, cells_[i]);
            if (mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h && cells_[i].depth > bd) { bd = cells_[i].depth; best = i; }
        }
        return best;
    }

    // ------------------------------------------------------------------ ground
    void DrawGround(gfx::Painter& p) {
        // Water everywhere, then a sand shore, then the square buildable island. The square is the
        // only place anything can stand; beyond it the map is sea, the way the real game reads.
        p.VGrad(0, 0, kCanvasW, kCanvasH, RGB(0.12f, 0.42f, 0.62f), RGB(0.09f, 0.34f, 0.55f));
        for (int i = 0; i < 26; ++i) {                       // slow swell lines, screen space
            float y = std::fmod(gfx::Hash01(i * 7) * kCanvasH + t_ * (5.f + (i % 4) * 2.f), kCanvasH + 40.f) - 20.f;
            float x = gfx::Hash01(i * 7 + 3) * kCanvasW + std::sin(t_ * 0.6f + i) * 18.f;
            p.Fill(x, y, 90.f + (i % 3) * 40.f, 3.f, RGB(0.55f, 0.80f, 0.92f, 0.16f));
        }
        // a soft white surf ring just outside the shore
        for (int k = 0; k < 2; ++k) {
            float o = 3.9f + k * 0.55f;
            float a = 0.10f - k * 0.04f;
            p.Quad(p.S(-o, -o), p.S(N + o, -o), p.S(N + o, N + o), p.S(-o, N + o), RGB(0.85f, 0.95f, 1.f, a));
        }
        // sand shore, then a ring of plain meadow around the buildable square, so the trees outside
        // the walls stand on land instead of in the sea
        for (int gy = -3; gy < N + 3; ++gy)
            for (int gx = -3; gx < N + 3; ++gx) {
                if (gx >= -2 && gx < N + 2 && gy >= -2 && gy < N + 2) continue;
                Color col = ((gx + gy) & 1) ? RGB(0.86f, 0.78f, 0.55f) : RGB(0.83f, 0.74f, 0.50f);
                p.Quad(p.S((float)gx, (float)gy), p.S(gx + 1.f, (float)gy), p.S(gx + 1.f, gy + 1.f), p.S((float)gx, gy + 1.f), col);
            }
        for (int gy = -2; gy < N + 2; ++gy)
            for (int gx = -2; gx < N + 2; ++gx) {
                if (gx >= 0 && gx < N && gy >= 0 && gy < N) continue;
                Color col = ((gx + gy) & 1) ? RGB(0.35f, 0.59f, 0.20f) : RGB(0.33f, 0.56f, 0.19f);
                p.Quad(p.S((float)gx, (float)gy), p.S(gx + 1.f, (float)gy), p.S(gx + 1.f, gy + 1.f), p.S((float)gx, gy + 1.f), col);
            }
        // the buildable square itself
        for (int gy = 0; gy < N; ++gy)
            for (int gx = 0; gx < N; ++gx) {
                Color col = ((gx + gy) & 1) ? RGB(0.46f, 0.74f, 0.27f) : RGB(0.42f, 0.70f, 0.24f);
                p.Quad(p.S((float)gx, (float)gy), p.S(gx + 1.f, (float)gy), p.S(gx + 1.f, gy + 1.f), p.S((float)gx, gy + 1.f), col);
            }
        // a darker lip along the four edges, so the boundary is unmistakable
        Color lip = RGB(0.30f, 0.52f, 0.16f, 0.85f);
        p.Line(p.S(0, 0), p.S(N, 0), 4.f, lip);
        p.Line(p.S(N, 0), p.S(N, N), 4.f, lip);
        p.Line(p.S(N, N), p.S(0, N), 4.f, lip);
        p.Line(p.S(0, N), p.S(0, 0), 4.f, lip);
        // grass tufts, only on the island
        for (int i = 0; i < 260; ++i) {
            float gx = gfx::Hash01(i * 3) * (N + 4.f) - 2.f, gy = gfx::Hash01(i * 3 + 1) * (N + 4.f) - 2.f;
            Vec2 q = p.S(gx, gy);
            float sway = std::sin(t_ * 1.6f + i) * 1.5f;
            Color c = (i & 1) ? RGB(0.30f, 0.56f, 0.16f, 0.65f) : RGB(0.62f, 0.85f, 0.38f, 0.6f);
            p.Tri({ q.x - 3, q.y }, { q.x + 3, q.y }, { q.x + sway, q.y - 7 }, c);
        }
        for (int i = 0; i < 3; ++i) {
            float x = std::fmod(t_ * (12.f + i * 5.f) + i * 500.f, kCanvasW + 600.f) - 300.f;
            p.Ellipse(x, 230.f + i * 170.f, 230, 64, RGB(0.05f, 0.18f, 0.05f, 0.09f), 16);
        }
    }

    // ------------------------------------------------------------------ HUD
    bool Hit(const Rect& r) const { return mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h; }
    bool OverUi() const {
        return Hit(attackR_) || Hit(builderR_) || Hit(upgradeBtnR_) || Hit(armyR_) || Hit(backR_) || Hit(settingsR_) || Hit(logR_) || Hit(moveR_) || Hit(shopR_) || Hit(researchR_) || Hit(campaignR_) || (sel_ >= 0 && Hit({ 420, 606, 460, 100 })) || my_ < 82 || (mx_ > 960 && my_ < 190) || (nextObj_ >= 0 && Hit(nextR_));
    }
    void Toast(const std::string& s) { toast_ = s; toastT_ = 2.2f; }

    // A write that fails used to be silent: the player kept playing and lost everything on the next launch.
    // The folder he unzipped into may not be writable (Program Files), so say it, at most every half minute.
    bool Persist(const cs::SaveData& d) {
        if (cs::SaveGame(d)) { saveWarnT_ = 0.f; return true; }
        std::fprintf(stderr, "[save] write failed\n");
        if (saveWarnT_ <= 0.f) {
            Toast("Could not save - the game can't write to its save folder");
            toastT_ = 6.f;
            saveWarnT_ = 30.f;
        }
        return false;
    }

    // Objectives pay out as soon as they are met, the way the real game's do. Home is the one screen
    // the player always comes back to, so the check lives here: every entry (from a battle, an
    // upgrade, a research finishing) settles whatever is now true and tells them what paid.
    // The one line of direction a player gets without opening GOALS: the first objective still
    // unmet, with its progress. Recomputed from the save every couple of seconds, so it is always
    // the same list the screen shows.
    void RefreshNextObjective() {
        cs::SaveData d;
        nextObj_ = -1;
        // A brand-new player has no save file yet, and they are the one who needs the line most:
        // fall back to an empty save, which reads as the starting castle (everything at level 1).
        if (!cs::LoadGame(d)) d = cs::SaveData{};
        for (int i = 0; i < cs::kObjectiveCount; ++i) {
            if (d.objectives & (1 << i)) continue;
            int have = 0, need = 0;
            if (cs::ObjectiveProgress(d, i, &have, &need)) continue;   // already met, waiting to pay
            nextObj_ = i; nextHave_ = have; nextNeed_ = need;
            return;
        }
    }

    void SettleObjectives() {
        cs::SaveData d;
        if (!cs::LoadGame(d) || !d.exists) return;
        int paid[cs::kObjectiveCount] = {};
        const int n = cs::ObjectivesSettle(d, paid, cs::kObjectiveCount);
        if (n <= 0) return;
        Persist(d);
        gold_ = d.gold;
        int gold = 0;
        for (int i = 0; i < n; ++i) gold += cs::ObjectiveAt(paid[i]).gold;
        if (n == 1) Toast(std::string("Objective complete: ") + cs::ObjectiveAt(paid[0]).text + "  +" + std::to_string(gold) + " gold");
        else Toast(std::to_string(n) + " objectives complete  +" + std::to_string(gold) + " gold");
    }

    // ------------------------------------------------------------------ touch camera
    // Two fingers pinch to zoom and drag the village; one finger on the field drags it; a tap that
    // barely moved is still a tap (select / press a button). Everything is clamped so the view
    // cannot wander off the map.
    void UpdateTouch(const InputState& in) {
        if (in.ptrCount > 0) touchSeen_ = true;
        // Two fingers pinch. One finger (or the mouse, or a platform that reports touches as mouse
        // events) drags the village. The single-pointer path works from frame-to-frame position
        // deltas, so it does not care whether the platform keeps a stable pointer id.
        const Pointer* a = nullptr; const Pointer* b = nullptr;
        for (int i = 0; i < 5; ++i) if (in.ptr[i].down) { if (!a) a = &in.ptr[i]; else if (!b) b = &in.ptr[i]; }
        if (a && b) {
            float dx = b->x - a->x, dy = b->y - a->y;
            float dist = std::sqrt(dx * dx + dy * dy), mx = (a->x + b->x) * 0.5f, my = (a->y + b->y) * 0.5f;
            if (pinchDist_ > 1.f && dist > 1.f) {
                zoom_ = std::clamp(zoom_ * (dist / pinchDist_), 0.85f, 1.75f);
                camX_ += mx - pinchMidX_; camY_ += my - pinchMidY_;
                ClampCamera();
            }
            pinchDist_ = dist; pinchMidX_ = mx; pinchMidY_ = my;
            gesturing_ = true;
            // Letting go of a pinch is not a tap: without this the release landed as a tap on whatever sat
            // under the first finger, so pinching to zoom next to the right rail opened the Shop.
            swallowTap_ = true;
            panPrevX_ = in.mouseX; panPrevY_ = in.mouseY; wasDown_ = in.mouseDown;
            return;
        }
        pinchDist_ = 0.f;
        if (gesturing_ && !in.mouseDown) gesturing_ = false;

        const bool held = in.ptrCount > 0 || in.mouseDown;
        if (held && wasDown_ && !gesturing_) {
            float dx = in.mouseX - panPrevX_, dy = in.mouseY - panPrevY_;
            if (!OverUi() && !(moveMode_ && (hover_ >= 0 || drag_ >= 0))) {   // a finger on a building picks it up
                camX_ += dx; camY_ += dy; ClampCamera();
                panMoved_ += std::fabs(dx) + std::fabs(dy);
            }
        }
        if (!held) {
            if (panMoved_ > 12.f) swallowTap_ = true;                // that was a pan, not a tap
            panMoved_ = 0.f;
        }
        panPrevX_ = in.mouseX; panPrevY_ = in.mouseY; wasDown_ = held;
    }

    void ClampCamera() {
        float mx = kCamMaxX * zoom_ + 40.f * (zoom_ - 1.f) * 10.f, my = kCamMaxY * zoom_ + 40.f * (zoom_ - 1.f) * 10.f;
        camX_ = std::clamp(camX_, -mx, mx);
        camY_ = std::clamp(camY_, -my, my);
    }

    // Mouse-edge camera: the castle slides so you can look around the field in every
    // direction. Nothing scrolls while the cursor is over the HUD, so reaching for a
    // button never moves the view out from under you.
    void UpdateCamera(float dt) {
        // The push zones sit on the window's own edges. On a canvas wider than 16:9 the design space
        // runs past 0..1280 by uiShift on each side, and the old fixed 112..1152 rect left the whole
        // strip of open field outside it inert: with the window maximised the view stopped panning
        // while the cursor was still over the village. Over the HUD nothing pushes (OverUi below).
        const float fy0 = 100.f, fy1 = 592.f, band = 70.f;
        const float fx0 = -s_->uiShift, fx1 = kCanvasW + s_->uiShift;
        float tx = 0.f, ty = 0.f;
        if (!OverUi() && my_ > fy0 && my_ < fy1) {
            if (mx_ < fx0 + band) tx = std::clamp(1.f - (mx_ - fx0) / band, -1.f, 1.f);   // how hard the cursor pushes the edge
            else if (mx_ > fx1 - band) tx = std::clamp(-1.f + (fx1 - mx_) / band, -1.f, 1.f);
            if (my_ < fy0 + band) ty = 1.f - (my_ - fy0) / band;
            else if (my_ > fy1 - band) ty = -1.f + (fy1 - my_) / band;
        }
        const float k = 1.f - std::exp(-dt * 10.f);
        camX_ += (tx * kCamMaxX - camX_) * k;
        camY_ += (ty * kCamMaxY - camY_) * k;
    }

    void StoneButton(gfx::Painter& p, const Rect& r, bool hot) {
        float k = hot ? 1.07f : 1.0f;
        float w = r.w * k, h = r.h * k, x = r.x - (w - r.w) / 2, y = r.y - (h - r.h) / 2;
        p.Ellipse(x + w / 2 + 3, y + h + 1, w * 0.55f, 8, RGB(0, 0, 0, 0.3f), 14);
        p.Bevel(x, y, w, h, hot ? RGB(0.78f, 0.80f, 0.85f) : RGB(0.64f, 0.66f, 0.72f));
    }

    std::string Money(float v) { return gfx::FmtInt((int)v); }

    void DrawHud(gfx::Painter& p) {
        // top-left: player + trophies
        p.Fill(14, 12, 230, 56, RGB(0.05f, 0.07f, 0.12f, 0.45f));
        gfx::DrawTextOutlined(p, 24, 16, 22, "Player_421722", RGB(1, 1, 1));
        DrawIconSp(CROWN, 38, 52, 26);
        gfx::DrawTextOutlined(p, 58, 40, 24, gfx::FmtInt(trophies_), RGB(1.f, 0.9f, 0.4f));
        DrawIconSp(GOLD, 146, 52, 26);
        gfx::DrawTextOutlined(p, 164, 40, 24, gfx::FmtInt(gold_), RGB(1.f, 0.85f, 0.35f));
        // the same light-blue pennant the shop and campaign headers draw, captioned: unlabelled and red
        // it read as part of the peace treaty block sitting next to it
        p.Tri({ 646, 46 }, { 666, 46 }, { 656, 22 }, RGB(0.55f, 0.85f, 1.f));
        p.Fill(654, 44, 4, 12, RGB(0.40f, 0.30f, 0.20f));
        gfx::DrawTextOutlined(p, 674, 12, 14, "Pennants", RGB(1, 1, 1));
        gfx::DrawTextOutlined(p, 674, 36, 22, gfx::FmtInt(pennants_), RGB(0.7f, 0.92f, 1.f));

        // top-centre: build capacity + peace treaty
        DrawIconSp(BUILDING, 360, 34, 34);
        gfx::DrawTextOutlined(p, 384, 12, 18, "Build Capacity", RGB(1, 1, 1));
        gfx::DrawTextOutlined(p, 384, 36, 22, std::to_string(builders_busy_) + "/" + std::to_string(cs::kBuilderCap), RGB(1.f, 0.95f, 0.6f));
        gfx::DrawTextOutlined(p, 600, 12, 18, "Age", RGB(1, 1, 1));
        gfx::DrawTextOutlined(p, 600, 36, 22, std::to_string(Age()), RGB(1.f, 0.85f, 0.45f));
        if (researchActive_ >= 0 && researchRemaining_ > 0.f) {
            int secs = (int)(researchRemaining_ / kTimeScale + 0.5f);
            gfx::DrawTextOutlined(p, 600, 62, 16, std::string(kResearch[researchActive_].name) + " " + std::to_string(secs) + "s",
                                  RGB(0.85f, 0.95f, 0.8f));
        }
        DrawIconSp(PEACE, 770, 34, 36);
        int sec = (int)peace_;
        char buf[48]; std::snprintf(buf, sizeof buf, "%dh %02dm %02ds", sec / 3600, (sec / 60) % 60, sec % 60);
        gfx::DrawTextOutlined(p, 796, 12, 18, "Peace Treaty", RGB(1, 1, 1));
        gfx::DrawTextOutlined(p, 796, 36, 22, buf, RGB(1.f, 0.95f, 0.6f));

        // top-right: resources
        static const Sp ic[3] = { FOOD, WOOD, STONE };
        for (int i = 0; i < 3; ++i) {
            float y = 38.f + i * 54.f;
            std::string mt = "Max: " + Money(resMax_[i]);
            gfx::DrawTextOutlined(p, 980, y - 22, 15, mt, RGB(1, 1, 1));
            p.Fill(978, y - 3, 244, 34, RGB(0.05f, 0.07f, 0.12f, 0.6f));
            p.Fill(980, y, 240, 28, RGB(0.28f, 0.30f, 0.36f, 0.85f));
            float f = std::clamp(res_[i] / resMax_[i], 0.f, 1.f);
            p.VGrad(980, y, 240 * f, 28, i == 0 ? RGB(0.95f, 0.3f, 0.25f) : (i == 1 ? RGB(1.f, 0.72f, 0.22f) : RGB(0.4f, 0.65f, 1.f)),
                    i == 0 ? RGB(0.7f, 0.1f, 0.1f) : (i == 1 ? RGB(0.85f, 0.45f, 0.06f) : RGB(0.15f, 0.38f, 0.82f)));
            std::string v = Money(res_[i]);
            gfx::DrawTextOutlined(p, 1212 - p.TextWidth(v, 22), y + 3, 22, v, RGB(1, 1, 1));
            DrawIconSp(ic[i], 1246, y + 14, 46);
        }

        // buttons
        StoneButton(p, backR_, backHot_);
        float bx = backR_.x + backR_.w / 2, by = backR_.y + backR_.h / 2;
        p.Tri({ bx - 24, by }, { bx + 2, by - 22 }, { bx + 2, by + 22 }, RGB(0.15f, 0.55f, 0.15f));
        p.Quad({ bx, by - 9 }, { bx + 22, by - 9 }, { bx + 22, by + 9 }, { bx, by + 9 }, RGB(0.2f, 0.72f, 0.2f));
        // settings gear, beside the way out, so volume is reachable without quitting to the title
        {
            StoneButton(p, settingsR_, settingsHot_);
            const float cx = settingsR_.x + settingsR_.w / 2, cy = settingsR_.y + settingsR_.h / 2;
            const Color steel = RGB(0.86f, 0.88f, 0.9f);
            for (int i = 0; i < 8; ++i) {
                const float a = (float)i * gfx::kPi / 4.f;
                p.RotRect(cx + std::cos(a) * 15.f, cy + std::sin(a) * 15.f, 7.f, 7.f, a, steel);
            }
            p.Disc(cx, cy, 13.f, steel);
            p.Disc(cx, cy, 5.5f, RGB(0.18f, 0.22f, 0.18f));
        }
        // objectives: the goal list, with a badge while something is one step away
        StoneButton(p, goalsR_, goalsHot_);
        { float gx = goalsR_.x + goalsR_.w / 2, gy = goalsR_.y + 34;
          p.Quad({ gx - 22, gy - 16 }, { gx + 22, gy - 16 }, { gx + 22, gy + 18 }, { gx - 22, gy + 18 }, RGB(0.96f, 0.93f, 0.82f));
          for (int i = 0; i < 3; ++i) {
              p.Fill(gx - 15, gy - 9 + i * 10, 8, 5, RGB(0.30f, 0.55f, 0.25f));
              p.Fill(gx - 3, gy - 9 + i * 10, 18, 4, RGB(0.45f, 0.35f, 0.22f));
          }
          gfx::DrawTextCentered(p, gx, goalsR_.y + 60, 16, "GOALS", RGB(1, 1, 1)); }
        StoneButton(p, armyR_, armyHot_);
        // Captioned like the rest of the rail. The icon alone had no label, and the CAMPAIGN caption sits
        // directly under this plate, so the army button read as the campaign button.
        DrawIconSp(ARMY, armyR_.x + armyR_.w / 2, armyR_.y + 30, 44);
        gfx::DrawTextCentered(p, armyR_.x + armyR_.w / 2, armyR_.y + 60, 14, "ARMY", RGB(1, 1, 1));
        // battle log (scroll icon) and move-mode (four arrows) buttons
        StoneButton(p, logR_, logHot_);
        { // captioned inside the plate like the right rail: above the plate, the caption sat under the
          // gear and read as that button's label
          float lx = logR_.x + logR_.w / 2, ly = logR_.y + 28;
          p.Fill(lx - 18, ly - 18, 36, 36, RGB(0.96f, 0.88f, 0.66f)); p.Fill(lx - 22, ly - 22, 44, 7, RGB(0.7f, 0.45f, 0.2f)); p.Fill(lx - 22, ly + 15, 44, 7, RGB(0.7f, 0.45f, 0.2f));
          for (int i = 0; i < 3; ++i) p.Fill(lx - 12, ly - 8 + i * 8, 24, 3, RGB(0.45f, 0.3f, 0.15f));
          gfx::DrawTextCentered(p, lx, logR_.y + 60, 14, "LOG", RGB(1, 1, 1)); }
        StoneButton(p, moveR_, moveHot_ || moveMode_);
        { float mx = moveR_.x + moveR_.w / 2, my = moveR_.y + 28; Color ac = moveMode_ ? RGB(0.2f, 0.85f, 0.2f) : RGB(0.95f, 0.75f, 0.2f);
          p.RotRect(mx, my, 6, 36, 0, ac); p.RotRect(mx, my, 36, 6, 0, ac);
          p.Tri({ mx - 7, my - 18 }, { mx + 7, my - 18 }, { mx, my - 28 }, ac); p.Tri({ mx - 7, my + 18 }, { mx + 7, my + 18 }, { mx, my + 28 }, ac);
          p.Tri({ mx - 18, my - 7 }, { mx - 18, my + 7 }, { mx - 28, my }, ac); p.Tri({ mx + 18, my - 7 }, { mx + 18, my + 7 }, { mx + 28, my }, ac);
          gfx::DrawTextCentered(p, mx, moveR_.y + 60, 14, moveMode_ ? "DONE" : "MOVE", RGB(1, 1, 1)); }
        StoneButton(p, shopR_, shopHot_);
        DrawIconSp(GOLD, shopR_.x + shopR_.w / 2, shopR_.y + 32, 40);
        gfx::DrawTextCentered(p, shopR_.x + shopR_.w / 2, shopR_.y + 60, 17, "SHOP", RGB(1, 1, 1));
        StoneButton(p, researchR_, researchHot_);
        DrawIconSp(HONOR, researchR_.x + researchR_.w / 2, researchR_.y + 32, 44);
        gfx::DrawTextCentered(p, researchR_.x + researchR_.w / 2, researchR_.y + 60, 15, "RESEARCH", RGB(1, 1, 1));   // 16px ran onto the bevel
        StoneButton(p, campaignR_, campaignHot_);
        DrawIconSp(CAMP, campaignR_.x + campaignR_.w / 2, campaignR_.y + 20, 30);   // icon up, caption clear of it
        gfx::DrawTextCentered(p, campaignR_.x + campaignR_.w / 2, campaignR_.y + 46, 10, "CAMPAIGN", RGB(1, 1, 1));
        if (moveMode_) {                    // own strip: at y=96 this sat on top of the NEXT tracker's text
            const char* hint = "MOVE MODE - drag to rearrange";
            float hw = p.TextWidth(hint, 22) + 40;
            p.Fill(600 - hw / 2, 122, hw, 32, RGB(0.05f, 0.06f, 0.10f, 0.72f));
            gfx::DrawTextCentered(p, 600, 128, 22, hint, RGB(1.f, 0.95f, 0.55f));
        }
        StoneButton(p, builderR_, builderHot_);
        // Captioned like every other button in the rail: the hammer alone had no label, so the one
        // button that starts a build was the only one you had to guess at.
        DrawIconSp(BUILDER, builderR_.x + builderR_.w / 2, builderR_.y + 32, 48);
        gfx::DrawTextCentered(p, builderR_.x + builderR_.w / 2, builderR_.y + 60, 16, "BUILD", RGB(1, 1, 1));
        StoneButton(p, upgradeBtnR_, upgradeBtnHot_);
        { float ux = upgradeBtnR_.x + upgradeBtnR_.w / 2, uy = upgradeBtnR_.y + 32;
          Color ac = RGB(0.95f, 0.75f, 0.2f);
          p.Fill(ux - 6, uy - 2, 12, 22, ac);
          p.Tri({ ux - 17, uy - 2 }, { ux + 17, uy - 2 }, { ux, uy - 24 }, ac);
          gfx::DrawTextCentered(p, ux, upgradeBtnR_.y + 60, 16, "UPGRADE", RGB(1, 1, 1)); }

        // big Attack button
        StoneButton(p, attackR_, attackHot_);
        float pulse = 1.f + 0.04f * std::sin(t_ * 4.f);
        DrawIconSp(ATTACK, attackR_.x + attackR_.w / 2, attackR_.y + 44, 70 * pulse);
        gfx::DrawTextCentered(p, attackR_.x + attackR_.w / 2, attackR_.y + 82, 18, "ATTACK", RGB(1, 1, 1));

        // next objective: one line, clickable, so the goal list is not something you have to find
        if (nextObj_ >= 0) {
            const cs::ObjectiveDef& o = cs::ObjectiveAt(nextObj_);
            const std::string prog = gfx::FmtInt(nextHave_) + " / " + gfx::FmtInt(nextNeed_);
            const float w = nextR_.w, x = nextR_.x, y = nextR_.y;
            p.Fill(x, y, w, nextR_.h, nextHot_ ? RGB(0.10f, 0.16f, 0.10f, 0.78f) : RGB(0.05f, 0.07f, 0.10f, 0.62f));
            p.Fill(x, y, 4, nextR_.h, RGB(1.f, 0.85f, 0.3f, 0.9f));
            gfx::DrawText(p, x + 12, y + 6, 15, "NEXT", RGB(1.f, 0.88f, 0.45f));
            gfx::DrawTextOutlined(p, x + 72, y + 5, 17, o.text, RGB(1, 1, 1));
            gfx::DrawText(p, x + w - 118 - p.TextWidth(prog, 15), y + 6, 15, prog, RGB(0.92f, 0.95f, 1.f, 0.85f));
            p.Diamond(x + w - 104, y + 15, 15, 15, RGB(1.f, 0.82f, 0.25f));
            gfx::DrawTextOutlined(p, x + w - 91, y + 5, 16, gfx::FmtInt(o.gold), RGB(1.f, 0.92f, 0.62f));
        }
    }

    // One raid per launch: defence is automatic in the real game, so this resolves the fight
    // your castle already has (garrison + towers) and reports it.
    void RepairTestHook() {
        if (!std::getenv("CS_TEST_REPAIR")) return;
        for (int i = 0; i < (int)cells_.size(); ++i) {
            if (!cells_[i].damaged) continue;
            sel_ = i;
            const float before[3] = { res_[0], res_[1], res_[2] };
            int cost[3]; RepairCost(cells_[i], cost);
            DoRepair();
            std::printf("[repair] %s at %d,%d damaged=%d food %.0f -> %.0f (cost %d,%d,%d)\n",
                        NameOf(cells_[i].c), cells_[i].gx, cells_[i].gy, (int)cells_[i].damaged,
                        before[0], res_[0], cost[0], cost[1], cost[2]);
            std::fflush(stdout);
            break;
        }
    }

    // Debug: put a building under construction and open its panel, optionally finishing it with gold,
    // so the "Finish now" button can be seen and its arithmetic checked from a screenshot run.
    void FinishTestHook() {
        if (!std::getenv("CS_TEST_FINISH")) return;
        for (int i = 0; i < (int)cells_.size(); ++i) {
            Cell& c = cells_[i];
            if (c.type < 0 || c.damaged || c.construction_remaining > 0.f) continue;
            c.construction_total = (float)BuildingUpgradeSeconds(c.type, c.level);
            c.construction_remaining = c.construction_total;
            c.is_upgrade = true;
            ++builders_busy_;
            sel_ = i;
            const int gold0 = gold_;
            std::printf("[finish] %s lv %d total %.0f game-secs, finish costs %d gold, have %d\n",
                        NameOf(c.c), c.level, c.construction_total, FinishGold(c), gold_);
            if (std::getenv("CS_TEST_FINISH_DO")) {
                const int lv0 = c.level;
                DoFinishNow();
                InputState idle{};
                for (int k = 0; k < 4; ++k) Update(0.016f, idle);   // let the timer complete it
                std::printf("[finish] after: gold %d -> %d, level %d -> %d, remaining %.3f\n",
                            gold0, gold_, lv0, cells_[sel_].level, cells_[sel_].construction_remaining);
            }
            std::fflush(stdout);
            break;
        }
    }

    void MaybeRaid() {
        if (raidOpen_ || battleOn_) return;            // one raid report at a time
        if (peace_ > 0.f) return;                      // the peace treaty is real: no raider while it runs
        sel_ = -1;                                     // Build() rebuilds the cells under any open panel
        cs::SaveData save;
        if (!cs::LoadGame(save) || !save.exists) return;
        const long long now = (long long)std::time(nullptr);
        if (!save.raids.empty() && now - save.raids.front().when < kRaidGapSecs) return;  // still at peace
        const unsigned seed = (unsigned)(std::time(nullptr) / 3600u) ^ 0x9e3779b9u;
        raid_ = cs::SimulateRaid(save, seed);
        if (!raid_.valid) return;
        // A raid can only fire once the treaty has run out, so peace_ is 0 here. Build() reloads the
        // file, and the file still holds the treaty's last written number - which resurrected it: the
        // raid card said "your castle was raided" with a Peace Treaty countdown ticking behind it, and
        // the leftover treaty then really did protect the castle again. Keep the expired value.
        const float peaceAtRaid = peace_;
        cs::ApplyRaid(raid_);
        Build();                                       // resource numbers on screen are now the raided ones
        peace_ = peaceAtRaid;                          // SaveLayout() below writes it back to the file

        // the raid wrecks real buildings (never plain wall tiles): one for every 12% it destroyed
        std::vector<int> targets;
        for (int i = 0; i < (int)cells_.size(); ++i)
            if (cells_[i].c != 'W' && cells_[i].c != 'G') targets.push_back(i);
        const int dmgCount = std::max(1, (int)std::lround((float)raid_.percent / 12.f));
        for (int k = 0; k < dmgCount && !targets.empty(); ++k) {
            const size_t at = (size_t)((long long)k * (long long)targets.size() / dmgCount);
            cells_[targets[std::min(at, targets.size() - 1)]].damaged = true;
        }
        // The wrecked cells were marked after Build() had already summed production, so without this the
        // buildings the raid just wrecked would keep earning for the rest of the session.
        RecomputeEconomy();
        SaveLayout();
        damagedCount_ = 0;
        for (const Cell& c : cells_) if (c.damaged) ++damagedCount_;
        if (std::getenv("CS_DEBUG_DAMAGE")) {
            for (const Cell& c : cells_)
                if (c.damaged)
                    std::printf("[damage] %s at %d,%d -> tap %d,%d\n", NameOf(c.c), c.gx, c.gy,
                                640 + (c.gx - c.gy) * 49, 128 + (c.gx + c.gy + c.n) * 33 - 45);
            std::fflush(stdout);
        }
        raidOpen_ = true;
    }

    void DrawRaidCard(gfx::Painter& p) {
        if (!raidOpen_) return;
        p.Fill(0, 0, 1280, 720, RGB(0.f, 0.f, 0.f, 0.55f));
        const float x = 330, y = 170, w = 620, h = 470;
        p.Bevel(x, y, w, h, RGB(0.42f, 0.38f, 0.30f));
        p.Fill(x + 14, y + 14, w - 28, h - 28, RGB(0.16f, 0.13f, 0.11f));
        gfx::DrawTextCentered(p, x + w / 2, y + 34, 34,
                              raid_.held ? "YOUR DEFENCE HELD" : "YOUR CASTLE WAS RAIDED",
                              raid_.held ? RGB(0.5f, 0.95f, 0.5f) : RGB(0.98f, 0.42f, 0.35f));
        gfx::DrawTextCentered(p, x + w / 2, y + 84, 22, std::string(raid_.attacker) + " attacked while you were away", RGB(0.92f, 0.9f, 0.82f));
        for (int i = 0; i < 3; ++i) {
            const float sx = x + w / 2 - 92 + i * 92;
            p.Star(sx, y + 140, 22, i < raid_.stars ? RGB(1.f, 0.85f, 0.2f) : RGB(0.35f, 0.33f, 0.3f));
        }
        gfx::DrawTextCentered(p, x + w / 2, y + 176, 24, "Castle destroyed: " + std::to_string(raid_.percent) + "%", RGB(1, 1, 1));
        gfx::DrawTextCentered(p, x + w / 2, y + 214, 22, "Taken from your stores", RGB(0.85f, 0.8f, 0.7f));
        static const char* kRes[3] = { "Food", "Wood", "Stone" };
        // A store the raiders did not touch is left out: the row used to read "Stone  -0", which looks
        // like a loss of nothing rather than a store they never reached. The gold they carried off is in
        // here too - the Defense Log has always shown a gold column, so this card said "taken from your
        // stores" and quietly dropped it. The lines flow because a raid can now fill six of them.
        std::vector<std::pair<std::string, cs::Color>> rows;
        for (int i = 0; i < 3; ++i)
            if (raid_.lost[i] > 0)
                rows.push_back({ std::string(kRes[i]) + "  -" + std::to_string(raid_.lost[i]), RGB(0.95f, 0.6f, 0.45f) });
        if (raid_.gold > 0)
            rows.push_back({ "Gold  -" + std::to_string(raid_.gold), RGB(1.f, 0.88f, 0.45f) });
        if (rows.empty())
            rows.push_back({ "nothing - your stores were untouched", RGB(0.7f, 0.92f, 0.7f) });
        if (raid_.troopsLost > 0)
            rows.push_back({ "Garrison losses: " + std::to_string(raid_.troopsLost) + " infantry", RGB(0.95f, 0.6f, 0.45f) });
        if (damagedCount_ > 0)
            rows.push_back({ std::to_string(damagedCount_) +
                                 (damagedCount_ == 1 ? " building wrecked - tap it to repair"
                                                     : " buildings wrecked - tap them to repair"),
                             RGB(1.f, 0.72f, 0.45f) });
        // Six lines is the most this card holds above the replay button: tighten the leading and start a
        // little higher only then, so the common raid keeps exactly the spacing it had.
        const bool tight = rows.size() > 5;
        const float step = tight ? 22.f : 26.f;
        float ry = y + (tight ? 236.f : 244.f);
        for (const auto& row : rows) {
            gfx::DrawTextCentered(p, x + w / 2, ry, 20, row.first, row.second);
            ry += step;
        }
        Rect r = ReplayRect();
        const bool hot = mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h;
        p.Bevel(r.x, r.y, r.w, r.h, hot ? RGB(1.f, 0.80f, 0.30f) : RGB(0.78f, 0.62f, 0.26f));
        gfx::DrawTextCentered(p, r.x + r.w / 2, r.y + 10, 24, "Watch replay", RGB(0.15f, 0.10f, 0.04f));
        gfx::DrawTextCentered(p, x + w / 2, y + h - 30, 18, "or tap anywhere else to continue", RGB(0.8f, 0.78f, 0.7f));
    }

    // ------------------------------------------------------------------ life over the castle
    // Soft shadows drifting over the grass, so the ground is never perfectly still.
    void DrawCloudShadows(gfx::Painter& p) {
        for (int i = 0; i < 3; ++i) {
            const float speed = 7.f + 2.5f * (float)i;
            const float x = std::fmod(t_ * speed + (float)i * 620.f, 1900.f) - 300.f;
            const float y = 330.f + 150.f * (float)i + 18.f * std::sin(t_ * 0.18f + (float)i);
            p.Ellipse(x, y, 225.f, 100.f, RGB(0.03f, 0.06f, 0.03f, 0.13f), 24);
            p.Ellipse(x + 90.f, y - 22.f, 140.f, 66.f, RGB(0.03f, 0.06f, 0.03f, 0.11f), 24);
        }
    }

    // Villagers walking the roads of your castle, back and forth, so the courtyard is never empty.
    // ------------------------------------------------------------------ villagers with real routing
    // A villager walks tile by tile along a BFS route that only uses roads and open ground inside
    // the walls, so it goes round a building instead of through it.
    struct Vill {
        float gx = 0, gy = 0;
        std::vector<std::pair<int, int>> path;
        size_t seg = 0;
        float speed = 0.85f, walkPhase = 0.f;
        Color tunic = RGB(0.5f, 0.4f, 0.3f);
        int kind = 0;                  // 0 woodcutter, 1 archer, 2 porter, 3 spearman
    };

    bool TileFree(int x, int y) const {
        for (const Cell& c : cells_) {
            if (c.c == 'G') continue;                                   // gates are walk-through
            if (x >= c.gx && x < c.gx + c.n && y >= c.gy && y < c.gy + c.n) return false;
        }
        return true;
    }
    bool OnRoad(int x, int y) const {
        for (const Dec& d : decor_)
            if (d.sp == ROAD && (int)std::floor(d.gx) == x && (int)std::floor(d.gy) == y) return true;
        return false;
    }
    // Where a villager may walk: the roads and the open ground inside the walls.
    bool Routable(int x, int y) const {
        if (x < -9 || x > 17 || y < -9 || y > 17) return false;
        if (!TileFree(x, y)) return false;
        const bool inside = (x >= 0 && x < N && y >= 0 && y < N);
        return inside || OnRoad(x, y);
    }
    std::vector<std::pair<int, int>> Route(int sx, int sy, int tx, int ty) const {
        std::vector<std::pair<int, int>> path;
        if (!Routable(sx, sy) || !Routable(tx, ty)) return path;
        const int kSpan = 27, kMin = -9;
        auto idx = [](int x, int y) { return (y + 9) * 27 + (x + 9); };
        std::vector<int> prev((size_t)kSpan * kSpan, -1);
        std::vector<char> seen((size_t)kSpan * kSpan, 0);
        std::vector<std::pair<int, int>> q;
        q.push_back({ sx, sy });
        seen[idx(sx, sy)] = 1;
        for (size_t h = 0; h < q.size(); ++h) {
            const int x = q[h].first, y = q[h].second;
            if (x == tx && y == ty) break;
            const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
            for (int k = 0; k < 4; ++k) {
                const int nx = x + dx[k], ny = y + dy[k];
                if (nx < kMin || nx > 17 || ny < kMin || ny > 17) continue;
                if (!Routable(nx, ny) || seen[idx(nx, ny)]) continue;
                seen[idx(nx, ny)] = 1;
                prev[idx(nx, ny)] = idx(x, y);
                q.push_back({ nx, ny });
            }
        }
        if (!seen[idx(tx, ty)]) return path;
        for (int at = idx(tx, ty); at >= 0; at = prev[at]) {
            path.push_back({ at % kSpan + kMin, at / kSpan + kMin });
            if (at == idx(sx, sy)) break;
        }
        std::reverse(path.begin(), path.end());
        return path;
    }
    void PickGoal(Vill& v, bool preferInside = false) {
        std::vector<std::pair<int, int>> spots;
        for (int y = -7; y <= 14; ++y)
            for (int x = -7; x <= 14; ++x)
                if (Routable(x, y)) spots.push_back({ x, y });
        if (spots.empty()) return;
        const int sx = (int)std::floor(v.gx), sy = (int)std::floor(v.gy);
        for (unsigned tries = 0; tries < 40u; ++tries) {
            const unsigned h = (unsigned)((int)(v.gx * 7.f) * 31 + (int)(v.gy * 11.f) * 17 + (int)tries * 53 + 7);
            const auto& g = spots[(size_t)(gfx::Hash01(h) * (float)spots.size()) % spots.size()];
            const bool inside = (g.first >= 0 && g.first < N && g.second >= 0 && g.second < N);
            if (preferInside && !inside) continue;
            if (tries < 28u && std::abs(g.first - sx) + std::abs(g.second - sy) < 5) continue;
            std::vector<std::pair<int, int>> path = Route(sx, sy, g.first, g.second);
            if (path.size() >= 3) { v.path = path; v.seg = 0; return; }
        }
    }
    void SpawnVillagers() {
        villagers_.clear();
        static const Color tunics[] = { RGB(0.52f, 0.36f, 0.22f), RGB(0.30f, 0.42f, 0.55f), RGB(0.45f, 0.30f, 0.42f),
                                        RGB(0.35f, 0.45f, 0.30f), RGB(0.58f, 0.50f, 0.30f) };
        std::vector<std::pair<int, int>> spots;
        for (int y = -7; y <= 14; ++y)
            for (int x = -7; x <= 14; ++x)
                if (Routable(x, y)) spots.push_back({ x, y });
        if (spots.empty()) return;
        for (int i = 0; i < 5; ++i) {
            Vill v;
            v.tunic = tunics[i % 5];
            v.kind = i % 4;                        // woodcutter, archer, porter, spearman
            const auto& sp = spots[(size_t)(gfx::Hash01((unsigned)(i * 17 + 3)) * (float)spots.size()) % spots.size()];
            v.gx = (float)sp.first + 0.5f;
            v.gy = (float)sp.second + 0.5f;
            v.speed = 0.70f + 0.30f * gfx::Hash01((unsigned)(i * 29 + 7));
            villagers_.push_back(v);
        }
        for (size_t i = 0; i < villagers_.size(); ++i) PickGoal(villagers_[i], i < 2);
        if (std::getenv("CS_VILLAGER_LINEUP")) {      // debug: park one of each trade in a row to look at them
            for (size_t i = 0; i < villagers_.size(); ++i) {
                villagers_[i].gx = (float)i + 1.5f;
                villagers_[i].gy = 9.5f;
                villagers_[i].path.clear();
                villagers_[i].speed = 0.f;
                villagers_[i].walkPhase = 0.6f;
            }
        }
        if (std::getenv("CS_DEBUG_VILLAGERS")) {
            int inside = 0;
            for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) if (Routable(x, y)) ++inside;
            std::printf("[villagers] courtyard walkable tiles %d\n", inside);
            // a deliberate corner-to-corner route: buildings in the way must bend it
            const std::vector<std::pair<int, int>> probe = Route(1, 1, 6, 6);
            int bends = 0;
            for (size_t k = 1; k + 1 < probe.size(); ++k) {
                const int ax = probe[k].first - probe[k - 1].first, ay = probe[k].second - probe[k - 1].second;
                const int bx = probe[k + 1].first - probe[k].first, by = probe[k + 1].second - probe[k].second;
                if (ax != bx || ay != by) ++bends;
            }
            std::printf("[villagers] probe 1,1 -> 6,6 tiles %d bends %d (straight would be 11)\n", (int)probe.size(), bends);
            for (size_t i = 0; i < villagers_.size(); ++i) {
                const Vill& v = villagers_[i];
                int bad = 0;
                for (size_t k = 0; k + 1 < v.path.size(); ++k) {
                    const int ax = v.path[k].first, ay = v.path[k].second;
                    const int bx = v.path[k + 1].first, by = v.path[k + 1].second;
                    if (std::abs(ax - bx) + std::abs(ay - by) != 1 || !Routable(bx, by)) ++bad;
                }
                const int len = (int)v.path.size();
                const int straight = v.path.empty() ? 0
                    : std::abs(v.path.back().first - v.path.front().first) + std::abs(v.path.back().second - v.path.front().second) + 1;
                std::printf("[villager %zu] start %d,%d goal %d,%d tiles %d straight-line %d bad steps %d\n",
                            i, v.path.empty() ? -1 : v.path.front().first, v.path.empty() ? -1 : v.path.front().second,
                            v.path.empty() ? -1 : v.path.back().first, v.path.empty() ? -1 : v.path.back().second,
                            len, straight, bad);
            }
            std::fflush(stdout);
        }
    }
    void UpdateVillagers(float dt) {
        for (Vill& v : villagers_) {
            if (v.path.size() < 2 || v.seg + 1 >= v.path.size()) { PickGoal(v, (size_t)(&v - villagers_.data()) < 2); continue; }
            const auto& t = v.path[v.seg + 1];
            const float tx = (float)t.first + 0.5f, ty = (float)t.second + 0.5f;
            const float dx = tx - v.gx, dy = ty - v.gy;
            const float d = std::sqrt(dx * dx + dy * dy);
            const float step = v.speed * dt;
            if (d <= step) { v.gx = tx; v.gy = ty; ++v.seg; v.walkPhase += 1.1f; }
            else { v.gx += dx / d * step; v.gy += dy / d * step; v.walkPhase += dt * 7.f; }
        }
    }
    void DrawVillagers(gfx::Painter& p) {
        for (const Vill& v : villagers_) {
            const Vec2 q = p.S(v.gx, v.gy);
            bool flip = false;
            if (v.path.size() > v.seg + 1) flip = v.path[v.seg + 1].first < v.path[v.seg].first;
            p.Ellipse(q.x, q.y, 9.f, 4.f, RGB(0.f, 0.f, 0.f, 0.22f), 14);
            // Villagers are people with a trade, not one anonymous knife-carrier: a woodcutter
            // with an axe, an archer with a bow, a porter with a sack and a spearman on watch.
            static const int kWeapon[4] = { 3, 1, 6, 2 };
            static const Color kTrim[4] = { RGB(0.62f, 0.42f, 0.20f), RGB(0.22f, 0.48f, 0.22f),
                                            RGB(0.52f, 0.40f, 0.26f), RGB(0.48f, 0.44f, 0.40f) };
            const int kind = std::clamp(v.kind, 0, 3);
            p.Soldier(q.x, q.y, 0.62f, v.tunic, kTrim[kind], RGB(0.93f, 0.78f, 0.62f), v.walkPhase, flip, kWeapon[kind]);
            if (kind == 1) p.Ellipse(q.x, q.y - 16.f, 4.2f, 3.4f, Mul(v.tunic, 0.8f), 10);   // hood
            if (kind == 2) p.Fill(q.x - 3.f, q.y - 16.5f, 6.f, 1.8f, RGB(0.72f, 0.62f, 0.42f));  // straw hat
        }
    }

    // Torch flames on the gate posts: small, warm and flickering. Drawn after the buildings so a
    // neighbouring roof cannot hide them (the windmill-shadow idea failed for exactly that reason).
    void DrawGateTorches(gfx::Painter& p) {
        for (const Cell& c : cells_) {
            if (c.sp != GATE) continue;
            Vec2 f = FootCentre(p, c);
            const float w = c.n * kTW * c.mult;
            for (int s = -1; s <= 1; s += 2) {
                const float bx = f.x + (float)s * w * 0.28f;
                const float by = f.y - w * 0.20f;
                const float fl = 0.78f + 0.22f * std::sin(t_ * 9.f + (float)s * 2.1f + (float)c.gx * 1.7f);
                p.Ellipse(bx, by - 16.f * fl, 9.f * fl, 9.f * fl, RGB(1.f, 0.52f, 0.16f, 0.16f), 10);  // glow
                p.Ellipse(bx, by - 9.f * fl, 4.6f * fl, 11.f * fl, RGB(1.f, 0.55f, 0.14f, 0.9f), 10);   // flame
                p.Ellipse(bx, by - 6.f * fl, 2.6f * fl, 6.5f * fl, RGB(1.f, 0.93f, 0.6f, 0.95f), 8);    // core
            }
        }
    }

    // Chimney smoke from the Keep and the storehouse: stateless puffs, three per chimney.
    void DrawSmoke(gfx::Painter& p) {
        for (int i = 0; i < (int)cells_.size(); ++i) {
            const Cell& c = cells_[i];
            const bool chimney = (c.c == 'K') || (c.c == 'H') || c.type == 8;   // keep, store house, Storehouse
            if (!chimney) continue;
            const Vec2 f = FootCentre(p, c);
            const float top = f.y - 74.f * c.n * c.mult;
            for (int k = 0; k < 9; ++k) {
                const float phase = std::fmod(t_ * 0.30f + (float)k * 0.111f + (float)((i * 7) % 11) * 0.05f, 1.f);
                const float jx = (gfx::Hash01((unsigned)(i * 31 + k * 7)) - 0.5f) * 18.f * (0.4f + phase);
                const float jy = (gfx::Hash01((unsigned)(i * 17 + k * 5 + 3)) - 0.5f) * 14.f * (0.4f + phase);
                const float x = f.x + 5.f * c.n + 30.f * phase + jx;
                const float y = top - 104.f * phase + jy;
                const float a = 0.34f * (1.f - phase) * std::min(1.f, phase * 5.f);
                const float r = 3.5f + 7.f * phase;
                p.Disc(x, y, r, RGB(0.95f, 0.95f, 0.93f, a));
                p.Disc(x + r * 0.3f, y + r * 0.3f, r * 0.75f, RGB(0.55f, 0.55f, 0.53f, a * 0.35f));
            }
        }
    }

    // Water glinting in the well: a couple of highlights that drift and fade, so the basin reads as
    // water rather than painted blue. Drawn over the buildings; the well is low enough that nothing
    // in front of it hides the basin.
    void DrawWellWater(gfx::Painter& p) {
        for (const Cell& c : cells_) {
            if (c.sp != WELL) continue;
            const Vec2 f = FootCentre(p, c);
            const float w = c.n * kTW * c.mult;
            for (int k = 0; k < 3; ++k) {
                const float ph = t_ * 0.55f + (float)k * 2.1f;
                const float a = 0.35f + 0.45f * std::sin(ph * 1.7f);
                const float dx = std::sin(ph) * w * 0.055f;
                const float dy = std::cos(ph * 0.8f) * w * 0.018f;
                p.Ellipse(f.x + dx, f.y + w * 0.17f + dy, w * 0.050f, w * 0.020f,
                          RGB(0.90f, 0.97f, 1.f, a * 0.60f), 10);
            }
        }
    }

    // Work dust: the quarry throws pale grit out of its pit and the mill puffs flour off the roof.
    // Stateless like the chimney smoke, and drawn above the buildings so nothing hides it.
    void DrawWorkDust(gfx::Painter& p) {
        for (int i = 0; i < (int)cells_.size(); ++i) {
            const Cell& c = cells_[i];
            const bool quarry = (c.sp == QUARRY);
            const bool mill = (c.sp == MILL);
            if (!quarry && !mill) continue;
            const Vec2 f = FootCentre(p, c);
            const float base = quarry ? f.y - 6.f : f.y - 66.f * c.n * c.mult;
            const int puffs = quarry ? 6 : 4;
            for (int k = 0; k < puffs; ++k) {
                const float phase = std::fmod(t_ * (quarry ? 0.22f : 0.18f) + (float)k / (float)puffs
                                              + (float)((i * 5) % 7) * 0.07f, 1.f);
                const float jx = (gfx::Hash01((unsigned)(i * 23 + k * 11)) - 0.5f) * (quarry ? 16.f : 10.f) * (0.3f + phase);
                const float x = f.x + jx + (mill ? 26.f * phase : 10.f * phase);
                const float y = base - (quarry ? 26.f : 34.f) * phase;
                const float a = (quarry ? 0.26f : 0.20f) * (1.f - phase) * std::min(1.f, phase * 4.f);
                const float r = 2.5f + (quarry ? 5.f : 4.f) * phase;
                p.Disc(x, y, r, quarry ? RGB(0.80f, 0.76f, 0.66f, a) : RGB(0.98f, 0.96f, 0.90f, a));
            }
        }
    }

    // A few birds crossing above the castle, wings flapping.
    void DrawBirds(gfx::Painter& p) {
        for (int i = 0; i < 4; ++i) {
            const float speed = 22.f + 6.f * (float)i;
            const float x = std::fmod(t_ * speed + (float)i * 350.f, 1560.f) - 140.f;
            const float y = 86.f + 20.f * std::sin(t_ * 0.5f + (float)i * 1.7f) + 15.f * (float)i;
            const float flap = std::sin(t_ * 7.f + (float)i) * 3.5f;
            const Color ink = RGB(0.13f, 0.13f, 0.16f, 0.75f);
            p.Line({ x - 9.f, y - flap }, { x, y }, 2.f, ink);
            p.Line({ x, y }, { x + 9.f, y - flap }, 2.f, ink);
        }
    }

    Rect ReplayRect() const { return { 330 + 620 / 2 - 130, 170 + 470 - 96, 260, 52 }; }

    // The raid, played back for real: the fight is re-run from the seed and garrison the raid
    // was resolved with, so the raiders walk in from the south edge, your towers and garrison
    // answer them, and the destruction counter is the live state of your own castle.
    void StartReplay() {
        std::vector<cs::DefBldIn> castle;
        castle.reserve(cells_.size());
        for (int i = 0; i < (int)cells_.size(); ++i) {
            cs::DefBldIn b;
            b.cell = i; b.gx = (float)cells_[i].gx; b.gy = (float)cells_[i].gy;
            b.c = cells_[i].c; b.level = cells_[i].level;
            castle.push_back(b);
        }
        cs::SaveData save;
        cs::LoadGame(save);
        int cleared = 0;
        for (int i = 0; i < 10; ++i) if (save.campaign[i] > 0) ++cleared;
        int bldLevel[3] = { 1, 1, 1 };                 // Barracks, Archery Range, Stable
        for (const cs::DefBldIn& b : castle) {
            const int slot = (b.c == 'B') ? 0 : (b.c == 'A') ? 1 : (b.c == 'S') ? 2 : -1;
            if (slot >= 0) bldLevel[slot] = std::max(bldLevel[slot], b.level);
        }
        const int raiderLevel = std::clamp(1 + cleared / 2, 1, 10);
        const int garrisonLevel = std::clamp((bldLevel[0] + bldLevel[1] + bldLevel[2]) / 3, 1, 10);
        battle_.Init(castle, raid_.army, raid_.garrison, raiderLevel, garrisonLevel, raid_.seed);
        battleOn_ = true; battleDoneT_ = -1.f; raidOpen_ = false;
        SaveLayout();                                     // the wrecked flags the replay sets are saved on exit
    }

    // One soldier of the raid: red for the raiders, blue for your garrison.
    void DrawBattleUnit(gfx::Painter& p, int i) {
        if (i < 0 || i >= (int)battle_.units().size()) return;
        const cs::DefUnit& u = battle_.units()[i];
        const Vec2 s = p.S(u.gx, u.gy);
        const float fade = u.alive ? 1.f : std::max(0.f, 1.f - u.deadT / 1.2f);
        const float bob = u.alive ? std::sin(u.phase) * 1.8f : 0.f;
        const Color body = u.attacker ? RGB(0.78f, 0.20f, 0.16f, fade) : RGB(0.20f, 0.38f, 0.80f, fade);
        const Color trim = u.attacker ? RGB(0.98f, 0.55f, 0.30f, fade) : RGB(0.55f, 0.75f, 1.f, fade);
        const Color skin = RGB(0.96f, 0.80f, 0.64f, fade);
        p.Ellipse(s.x, s.y + 1.f, 9.f, 3.6f, RGB(0.f, 0.f, 0.f, 0.26f * fade), 8);
        if (u.alive) {
            const float f = u.attacker ? -1.f : 1.f;
            const float hy = s.y - 26.f + bob;
            p.Fill(s.x - 4.5f, s.y - 10.f, 3.5f, 9.f, RGB(0.20f, 0.16f, 0.14f, fade));      // legs
            p.Fill(s.x + 1.f, s.y - 10.f, 3.5f, 9.f, RGB(0.20f, 0.16f, 0.14f, fade));
            p.Quad({ s.x - 6.f, hy + 6.f }, { s.x + 6.f, hy + 6.f },
                   { s.x + 4.f, s.y - 10.f }, { s.x - 4.f, s.y - 10.f }, body);              // tunic
            p.Fill(s.x - 6.f, hy + 8.f, 12.f, 3.f, trim);                                   // belt
            p.Disc(s.x, hy, 4.8f, skin);                                                    // head
            p.Ellipse(s.x, hy - 1.5f, 5.2f, 4.2f, trim, 10);                                // helmet
            p.Line({ s.x + f * 5.f, hy + 9.f }, { s.x + f * 10.f, hy - 4.f }, 2.f, RGB(0.72f, 0.72f, 0.76f, fade));  // spear
            p.Disc(s.x - f * 5.f, hy + 10.f, 3.6f, trim);                                   // shield
        } else {
            p.Fill(s.x - 9.f, s.y - 6.f, 18.f, 5.f, RGB(0.34f, 0.10f, 0.08f, 0.55f * fade));
        }
    }

    // Watch a past raid from the Defense Log: the record holds the seed and the garrison, so the
    // same fight plays back.
    void StartLogReplay(int idx) {
        cs::SaveData save;
        if (!cs::LoadGame(save) || !save.exists || idx < 0 || idx >= (int)save.raids.size()) return;
        const cs::SavedRaid& r = save.raids[idx];
        raid_ = cs::RaidResult{};
        raid_.valid = true;
        raid_.held = r.held != 0;
        raid_.percent = r.percent; raid_.stars = r.stars;
        for (int i = 0; i < 3; ++i) raid_.lost[i] = r.lost[i];
        raid_.gold = r.gold; raid_.troopsLost = r.troopsLost;
        for (int i = 0; i < 6; ++i) raid_.army[i] = r.army[i];
        for (int i = 0; i < 9; ++i) raid_.garrison[i] = r.garrison[i];
        raid_.attackerIdx = r.attacker;
        raid_.attacker = cs::RaiderName(r.attacker);
        raid_.seed = r.seed;
        StartReplay();
    }

    void DrawBattle(gfx::Painter& p) {
        if (!battleOn_) return;
        p.Fill(0, 0, 1280, 720, RGB(0.02f, 0.03f, 0.06f, 0.18f));
        p.Fill(0, 0, 1280, 56, RGB(0.03f, 0.04f, 0.08f, 0.94f));
        gfx::DrawTextCentered(p, 640, 13, 26, std::string("Defence replay  -  ") + raid_.attacker + " is attacking",
                              RGB(1, 0.92f, 0.72f));
        // A way out of the replay at any moment, not only when the fight has run out.
        StoneButton(p, battleBackR_, Hit(battleBackR_));
        {
            const float bx = battleBackR_.x + 22, by = battleBackR_.y + battleBackR_.h / 2;
            p.Tri({ bx, by }, { bx + 22, by - 18 }, { bx + 22, by + 18 }, RGB(0.15f, 0.55f, 0.15f));
            p.Quad({ bx + 20, by - 7 }, { bx + 42, by - 7 }, { bx + 42, by + 7 }, { bx + 20, by + 7 }, RGB(0.2f, 0.72f, 0.2f));
            gfx::DrawTextOutlined(p, battleBackR_.x + 50, battleBackR_.y + 14, 22, "BACK", RGB(1, 1, 1));
        }
        for (const cs::DefShot& sh : battle_.shots()) {
            const Vec2 a = p.S(sh.x0, sh.y0), b = p.S(sh.x1, sh.y1);
            const float k = std::clamp(1.f - sh.t / sh.dur, 0.f, 1.f);
            p.Line({ a.x, a.y - 40 }, { b.x, b.y - 10 }, 2.f, sh.kind ? RGB(1.f, 0.75f, 0.3f, k) : RGB(1.f, 0.92f, 0.5f, k));
        }
        const int pct = (int)std::lround(battle_.percent() * 100.f);
        p.Fill(24, 180, 420, 92, RGB(0.03f, 0.04f, 0.08f, 0.55f));
        gfx::DrawTextOutlined(p, 40, 192, 30, "Castle destroyed: " + std::to_string(pct) + "%", RGB(1, 1, 1));
        const int left = battle_.raidersLeft();
        gfx::DrawTextOutlined(p, 40, 232, 20,
            left > 0 ? ("Raiders still in the castle: " + std::to_string(left))
                     : std::string("The raiders are spent"),
            RGB(0.95f, 0.8f, 0.6f));
        if (battle_.done()) {
            const int stars = battle_.stars();
            gfx::DrawTextCentered(p, 640, 640, 30, "Raid over  -  " + std::to_string(stars) + " star" + (stars == 1 ? "" : "s"),
                                  RGB(1.f, 0.9f, 0.45f));
        }
    }

    // Costs as icon + number, so a long one cannot run under the Upgrade button the way the old
    // "Cost: 100 food, 100 wood, 50 stone" line did.
    void DrawCostLine(gfx::Painter& p, const char* label, const int cost[3]) {
        static const Sp ic[3] = { FOOD, WOOD, STONE };
        float x = 444.f;
        gfx::DrawText(p, x, 682, 15, label, RGB(1.f, 0.95f, 0.8f));
        x += p.TextWidth(label, 15) + 10;
        for (int i = 0; i < 3; ++i) {
            if (cost[i] <= 0) continue;      // a resource this upgrade does not use is not a "0"
            const std::string v = gfx::FmtInt(cost[i]);
            DrawIconSp(ic[i], x + 9, 691, 18);
            gfx::DrawText(p, x + 20, 682, 15, v, RGB(1.f, 0.95f, 0.8f));
            x += 24 + p.TextWidth(v, 15) + 10;
        }
    }

    void DrawInfo(gfx::Painter& p) {
        if (sel_ < 0 || sel_ >= (int)cells_.size()) return;
        const Cell& c = cells_[sel_];
        p.Bevel(420, 614, 440, 92, RGB(0.55f, 0.50f, 0.42f));
        gfx::DrawTextOutlined(p, 444, 626, 28, NameOf(c.c), RGB(1, 1, 1));
        gfx::DrawTextOutlined(p, 444, 654, 20, "Level " + std::to_string(c.level), RGB(1.f, 0.9f, 0.5f));
        float k = upgradeHot_ ? 1.06f : 1.f;
        Rect r{ upgradeR_.x - upgradeR_.w * (k - 1) / 2, upgradeR_.y - upgradeR_.h * (k - 1) / 2, upgradeR_.w * k, upgradeR_.h * k };
        const bool maxed = c.level >= kMaxLevel && c.construction_remaining <= 0.f && !c.damaged;
        const bool gated = !maxed && c.type >= 0 && Age() < BuildingAgeRequired(c.type, c.level + 1);
        p.Fill(r.x - 3, r.y - 3, r.w + 6, r.h + 6, RGB(0.08f, 0.1f, 0.08f));
        if (maxed || gated) {   // nothing to buy yet: a grey plate, not a green button that only toasts
            p.Fill(r.x, r.y, r.w, r.h, RGB(0.34f, 0.35f, 0.38f));
            p.Fill(r.x, r.y, r.w, r.h * 0.5f, RGB(0.46f, 0.47f, 0.50f));
        } else {
            p.Fill(r.x, r.y, r.w, r.h, RGB(0.18f, 0.5f, 0.18f));
            p.Fill(r.x, r.y, r.w, r.h * 0.5f, RGB(0.28f, 0.68f, 0.26f));
        }
        if (c.construction_remaining > 0.f) {
            gfx::DrawTextCentered(p, r.x + r.w / 2, r.y + 12, 24, "Finish", RGB(1, 1, 1));
            const float frac = c.construction_total > 0.f
                ? std::clamp(1.f - c.construction_remaining / c.construction_total, 0.f, 1.f) : 0.f;
            gfx::DrawText(p, 444, 682, 15, std::to_string((int)std::lround(frac * 100.f)) + "% built", RGB(1.f, 0.95f, 0.8f));
            p.Diamond(600, 691, 16, 16, RGB(1.f, 0.82f, 0.25f));
            gfx::DrawText(p, 614, 682, 15, gfx::FmtInt(FinishGold(c)) + " gold", RGB(1.f, 0.95f, 0.8f));
            return;
        }
        if (c.damaged) {
            gfx::DrawTextCentered(p, r.x + r.w / 2, r.y + 10, 24, "Repair", RGB(1, 1, 1));
            int rc[3]; RepairCost(c, rc);
            DrawCostLine(p, "Repair", rc);
            return;
        }
        gfx::DrawTextCentered(p, r.x + r.w / 2, r.y + 10, maxed ? 24.f : (gated ? 20.f : 24.f),
                              maxed ? "Max" : (gated ? ("Age " + std::to_string(BuildingAgeRequired(c.type, c.level + 1))) : "Upgrade"),
                              (maxed || gated) ? RGB(0.88f, 0.88f, 0.90f) : RGB(1, 1, 1));
        if (!maxed) {   // at max level the plate already says so; a second "Max level" line just repeated it
            int cost[3];
            // The Keep has no building type (type -1) and its own wood-only price. Asking the building
            // table for it returned the generic 100/100/50, so the plate quoted one price and DoUpgrade
            // charged another (400 wood at level 1). Same rule the Upgrade screen already uses.
            if (c.type < 0) { cost[0] = 0; cost[1] = KeepUpgradeCostWood(c.level); cost[2] = 0; }
            else BuildingUpgradeCost(c.type, c.level, cost);
            DrawCostLine(p, "Cost", cost);
        }
    }

    Rect nextR_{};
    int nextObj_ = -1, nextHave_ = 0, nextNeed_ = 0;
    float nextT_ = 0.f;

    Services* s_ = nullptr;
    float t_ = 0, mx_ = 0, my_ = 0, peace_ = 0, toastT_ = 0, saveT_ = 0, raidCheckT_ = 0;
    std::string toast_;
    int builders_busy_ = 0;
    bool oldLayoutSave_ = false;   // the save held fewer pieces than today's layout; restored by position
    float saveWarnT_ = 0.f;   // rate-limits the "could not save" toast
    // The training queue, carried here as well as on the Army screen: troops have to keep training while
    // you are building, fighting or away from the game, not only while the Army screen is open.
    std::vector<cs::SavedTraining> train_;
    int army_[kSaveTroopTypes] = {};
    bool atlasOk_ = false;
    TextureHandle atlas_ = 0;
    std::vector<Cell> cells_; std::vector<Dec> decor_; std::vector<Item> items_;
    int sel_ = -1, hover_ = -1;
    float res_[3] = {}, resMax_[3] = {}, prod_[3] = {};
    int gold_ = 500;   // soft currency: battle rewards, shop spending
    int trophies_ = 102;   // ladder score, shown next to the crown; won and lost with every battle
    int pennants_ = 0; // campaign currency: paid on first clears
    int researchLv_[kResearchN] = {};
    int researchActive_ = -1;
    float researchRemaining_ = 0.f, researchTotal_ = 0.f;
    Rect logR_{}, moveR_{}, shopR_{}, researchR_{}, campaignR_{}, goalsR_{};    bool logHot_ = false, moveHot_ = false, shopHot_ = false, researchHot_ = false, campaignHot_ = false, goalsHot_ = false, nextHot_ = false, moveMode_ = false, dragOk_ = false;
    int drag_ = -1, dragSwap_ = -1, dragTx_ = 0, dragTy_ = 0, dragStartGx_ = 0, dragStartGy_ = 0;
    float grabOffX_ = 0.f, grabOffY_ = 0.f;   // where inside the footprint the finger grabbed it
    Rect attackR_{}, builderR_{}, upgradeBtnR_{}, armyR_{}, backR_{}, upgradeR_{}, settingsR_{};
    bool attackHot_ = false, builderHot_ = false, upgradeBtnHot_ = false, armyHot_ = false, backHot_ = false, upgradeHot_ = false, settingsHot_ = false;
    std::vector<Vill> villagers_;
    int damagedCount_ = 0;
    bool raidOpen_ = false;
    cs::DefenceBattle battle_;                   // the raid fight, re-run for the replay
    bool battleOn_ = false;
    Rect battleBackR_{ 24, 64, 152, 48 };         // the way out of the replay
    float camX_ = 0.f, camY_ = 0.f;               // camera offset, in canvas pixels
    float zoom_ = 1.f, wz_ = 1.f;                 // pinch zoom for the village layer
    bool  touchSeen_ = false, gesturing_ = false, swallowTap_ = false;
    float panPrevX_ = 0, panPrevY_ = 0, panMoved_ = 0.f; bool wasDown_ = false;
    float pinchDist_ = 0.f, pinchMidX_ = 0.f, pinchMidY_ = 0.f;
    static constexpr float kCamMaxX = 150.f, kCamMaxY = 92.f;
    float battleDoneT_ = -1.f;
    static constexpr float battleSpeed_ = 2.2f;  // the replay runs faster than real time
    cs::RaidResult raid_{};
};

} // namespace

std::unique_ptr<IScene> CreateHomeScene() { return std::make_unique<HomeScene>(); }

} // namespace cs
