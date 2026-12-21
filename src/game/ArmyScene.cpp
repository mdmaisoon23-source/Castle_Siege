#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"
#include "ArmyData.h"
#include "BuildingData.h"

namespace cs {
namespace {

using gfx::RGB;
using gfx::Mul;
using gfx::Alpha;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
// Camp capacity grows with the village. A fresh village already carries 77 troops that take 98
// housing, so a flat 50 (which this was) left every TRAIN button dead from the first minute.
// The floor clears the starting army; the Keep (which is the Age) and the three troop buildings
// add to it as he upgrades them, so the wall does not come back later.
constexpr int kCampFloor = 110;
constexpr int kCampPerKeepLevel = 20;
constexpr int kCampPerTroopLevel = 10;
constexpr int kTroopN = kTroopCount;
constexpr const char* kTroopAtlas = "ui/troops_packed.png";
constexpr float kTroopAtlasW = 1152.f;   // nine 128px cells: the two Dec 19 units are on the end

class ArmyScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        t_ = 0.f;
        toastT_ = 0.f;
        s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Build 1" }, true);
        SaveData save;
        if (LoadGame(save) && save.exists) {
            for (int i = 0; i < 3; ++i) res_[i] = save.resources[i];
            for (int i = 0; i < kSaveTroopTypes; ++i) army_[i] = save.army[i];
            training_ = save.training;
            gold_ = save.hasGold ? save.gold : 500;
            lvlKeep_ = AgeOfSave(save);
            lvlBarracks_ = LevelOfChar(save, 'B');
            lvlArchery_ = LevelOfChar(save, 'A');
            lvlStable_ = LevelOfChar(save, 'S');
            heroLvl_[0] = save.heroLvl[0]; heroLvl_[1] = save.heroLvl[1];
        } else {
            for (int i = 0; i < 3; ++i) res_[i] = 1000.f;
            for (int i = 0; i < kSaveTroopTypes; ++i) army_[i] = 0;
            training_.clear();
        }
        cap_ = kCampFloor + kCampPerKeepLevel * std::max(0, lvlKeep_ - 1)
             + kCampPerTroopLevel * (std::max(0, lvlBarracks_ - 1) + std::max(0, lvlArchery_ - 1)
                                     + std::max(0, lvlStable_ - 1));
        if (const char* d = std::getenv("CS_DEBUG_CAP"))   // dev: print what the camp allows and why
            std::printf("[camp] capacity %d (floor %d, keep %d, barracks %d, archery %d, stable %d)\n",
                        cap_, kCampFloor, lvlKeep_, lvlBarracks_, lvlArchery_, lvlStable_);
        if (std::getenv("CS_TEST_TRAIN")) {
            if (training_.empty()) {
                training_.push_back({ 0, (float)kTroops[0].trainSeconds, (float)kTroops[0].trainSeconds });
                training_.push_back({ 1, (float)kTroops[1].trainSeconds, (float)kTroops[1].trainSeconds });
            }
            if (std::getenv("CS_TEST_TRAIN_DO")) {
                const int g0 = gold_, a0 = army_[0], cost = FinishGold(), q0 = (int)training_.size();
                DoFinishFront();
                InputState idle{};
                for (int k = 0; k < 4; ++k) Update(0.016f, idle);
                std::printf("[train] finish cost %d, gold %d -> %d, queue %d -> %d, infantry %d -> %d\n",
                            cost, g0, gold_, q0, (int)training_.size(), a0, army_[0]);
                std::fflush(stdout);
            }
        }
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        toastT_ = std::max(0.f, toastT_ - dt);
        mx_ = in.mouseX;
        my_ = in.mouseY;
        backHot_ = Hit(backR_);
        for (int i = 0; i < kTroopN; ++i) trainHot_[i] = !HeroRow(i) && Hit(TrainRect(i));
        finishHot_ = !training_.empty() && Hit(FinishRect());

        if (!training_.empty()) training_.front().remaining -= dt;
        bool done = false;
        while (!training_.empty() && training_.front().remaining <= 0.f) {
            int tr = training_.front().troop;
            if (tr >= 0 && tr < kSaveTroopTypes) ++army_[tr];
            training_.erase(training_.begin());
            done = true;
        }
        if (done) Persist();

        if (!in.mouseReleased) return;
        if (backHot_) {
            Persist();
            s_->changeScene(CreateHomeScene());
            return;
        }
        if (finishHot_) { DoFinishFront(); return; }
        for (int i = 0; i < kTroopN; ++i)
            if (trainHot_[i]) {
                TryTrain(i);
                return;
            }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        troopOk_ = s_->assets->TextureSize(kTroopAtlas).x > 0;
        DrawGround(p);
        DrawTop(p);
        DrawCapacity(p);
        DrawList(p);
        DrawQueue(p);
        if (toastT_ > 0) {
            float a = std::min(1.f, toastT_);
            float w = p.TextWidth(toast_, 22) + 40;
            p.Fill(640 - w / 2, 682, w, 34, RGB(0.05f, 0.06f, 0.1f, 0.75f * a));
            gfx::DrawTextCentered(p, 640, 688, 22, toast_, RGB(1.f, 0.95f, 0.75f, a));
        }
    }

    void OnExit() override { Persist(); }

private:
    static Rect RowRect(int i) { return Rect{ 32.f, 162.f + i * 56.f, 824.f, 54.f }; }   // nine rows now
    // The King and the Sultan are not trained here: they are levelled with pennants at the Hall of Heroes
    // in the Shop. This screen used to sell them for food as well, which disagreed with the battle bar
    // (which read NONE for a hero the player had already paid pennants for).
    static bool HeroRow(int i) { return i == (int)Troop::King || i == (int)Troop::Sultan; }
    int OwnedCount(int i) const {
        if (!HeroRow(i)) return army_[i];
        return std::max(army_[i], heroLvl_[i - (int)Troop::King] > 0 ? 1 : 0);
    }
    static Rect TrainRect(int i) { return Rect{ 736.f, 162.f + i * 56.f + 7.f, 110.f, 40.f }; }
    static Rect FinishRect() { return Rect{ 908.f, 318.f, 324.f, 34.f }; }

    bool Hit(const Rect& r) const {
        return mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h;
    }
    void Toast(const std::string& s) { toast_ = s; toastT_ = 2.2f; }

    static std::string CostStr(const TroopDef& d) {
        std::string s;
        auto add = [&](int v, char c) {
            if (v <= 0) return;
            if (!s.empty()) s += ' ';
            s += std::to_string(v);
            s += c;
        };
        add(d.costFood, 'F');
        add(d.costWood, 'W');
        add(d.costStone, 'S');
        return s.empty() ? std::string("-") : s;
    }

    int UsedHousing() const {
        int used = 0;
        for (int i = 0; i < kSaveTroopTypes; ++i) used += army_[i] * kTroops[i].housing;
        for (const auto& q : training_)
            if (q.troop >= 0 && q.troop < kSaveTroopTypes) used += kTroops[q.troop].housing;
        return used;
    }

    bool CanTrain(int i) const {
        if (HeroRow(i)) return false;
        const TroopDef& d = kTroops[i];
        return res_[0] >= d.costFood && res_[1] >= d.costWood && res_[2] >= d.costStone &&
               UsedHousing() + d.housing <= cap_;
    }

    // Same speed-up as the building panel and the University: gold buys the rest of the front of the queue.
    // One gold per two real minutes left, never less than three.
    int FinishGold() const {
        if (training_.empty()) return 0;
        return std::max(3, (int)std::ceil(std::max(0.f, training_.front().remaining) / 120.f));
    }
    void DoFinishFront() {
        if (training_.empty()) return;
        const int cost = FinishGold();
        if (gold_ < cost) { Toast("Not enough gold"); return; }
        s_->audio->PlayEvent("ui/click");
        gold_ -= cost;
        training_.front().remaining = 0.0001f;   // the queue tick finishes it on the next frame
        Persist();
    }

    void TryTrain(int i) {
        const TroopDef& d = kTroops[i];
        if (res_[0] < d.costFood || res_[1] < d.costWood || res_[2] < d.costStone) {
            Toast("Not enough resources");
            return;
        }
        if (UsedHousing() + d.housing > cap_) {
            Toast("Camp full - upgrade the Keep or a Barracks for more room");
            return;
        }
        res_[0] -= d.costFood;
        res_[1] -= d.costWood;
        res_[2] -= d.costStone;
        training_.push_back({ i, (float)d.trainSeconds, (float)d.trainSeconds });
        Persist();
        Toast(std::string("Training ") + d.name);
    }

    void Persist() {
        SaveData save;
        LoadGame(save);
        save.exists = true;
        for (int i = 0; i < 3; ++i) save.resources[i] = res_[i];
        for (int i = 0; i < kSaveTroopTypes; ++i) save.army[i] = army_[i];
        save.training = training_;
        save.gold = gold_;
        save.hasGold = true;
        SaveGame(save);
    }

    void DrawGround(gfx::Painter& p) {
        p.VGrad(0, 0, kCanvasW, kCanvasH, RGB(0.40f, 0.70f, 0.24f), RGB(0.52f, 0.80f, 0.30f));
        for (int i = 0; i < 220; ++i) {
            float x = gfx::Hash01(i * 3) * kCanvasW, y = gfx::Hash01(i * 3 + 1) * kCanvasH;
            float sway = std::sin(t_ * 1.6f + i) * 1.5f;
            Color c = (i & 1) ? RGB(0.30f, 0.56f, 0.16f, 0.65f) : RGB(0.62f, 0.85f, 0.38f, 0.6f);
            p.Tri({ x - 3, y }, { x + 3, y }, { x + sway, y - 7 }, c);
        }
        for (int i = 0; i < 3; ++i) {
            float x = std::fmod(t_ * (12.f + i * 5.f) + i * 500.f, kCanvasW + 600.f) - 300.f;
            p.Ellipse(x, 230.f + i * 170.f, 230, 64, RGB(0.05f, 0.18f, 0.05f, 0.09f), 16);
        }
    }

    void StoneButton(gfx::Painter& p, const Rect& r, bool hot) {
        float k = hot ? 1.07f : 1.0f;
        float w = r.w * k, h = r.h * k, x = r.x - (w - r.w) / 2, y = r.y - (h - r.h) / 2;
        p.Ellipse(x + w / 2 + 3, y + h + 1, w * 0.55f, 8, RGB(0, 0, 0, 0.3f), 14);
        p.Bevel(x, y, w, h, hot ? RGB(0.78f, 0.80f, 0.85f) : RGB(0.64f, 0.66f, 0.72f));
    }

    void DrawPortrait(gfx::Painter& p, int i, float cx, float cy, float size) {
        TextureHandle tex = s_->assets->LoadTexture(kTroopAtlas);
        if (!troopOk_) {
            p.Fill(cx - size / 2, cy - size / 2, size, size, RGB(0.45f, 0.38f, 0.28f));
            return;
        }
        Rect uv{ i * 128.f / kTroopAtlasW, 0.f, 128.f / kTroopAtlasW, 1.f };
        s_->render->DrawSprite(tex, { cx + s_->uiShift - size / 2, cy - size / 2, size, size }, uv, RGB(1, 1, 1));
    }

    void TrainButton(gfx::Painter& p, const Rect& r, bool enabled, bool hot) {
        Color base = enabled ? RGB(0.30f, 0.62f, 0.30f) : RGB(0.45f, 0.47f, 0.50f);
        float k = hot ? 1.05f : 1.f;
        float w = r.w * k, h = r.h * k, x = r.x - (w - r.w) / 2, y = r.y - (h - r.h) / 2;
        p.Ellipse(x + w / 2 + 3, y + h + 1, w * 0.55f, 6, RGB(0, 0, 0, 0.3f), 14);
        p.Bevel(x, y, w, h, base);
        gfx::DrawTextCentered(p, x + w / 2, y + h / 2 - 13, 20, "TRAIN", RGB(1, 1, 1));
    }

    void DrawTop(gfx::Painter& p) {
        p.Fill(0, 0, kCanvasW, 86, RGB(0.05f, 0.07f, 0.10f, 0.35f));
        StoneButton(p, backR_, backHot_);
        float bx = backR_.x + backR_.w / 2, by = backR_.y + backR_.h / 2;
        p.Tri({ bx - 24, by }, { bx + 2, by - 22 }, { bx + 2, by + 22 }, RGB(0.15f, 0.55f, 0.15f));
        p.Quad({ bx, by - 9 }, { bx + 22, by - 9 }, { bx + 22, by + 9 }, { bx, by + 9 }, RGB(0.2f, 0.72f, 0.2f));
        gfx::DrawTextCentered(p, 640, 22, 36, "ARMY CAMP", RGB(1, 1, 1));

        static const char* nm[3] = { "Food", "Wood", "Stone" };
        static const Color cc[3] = { RGB(0.95f, 0.3f, 0.25f), RGB(1.f, 0.72f, 0.22f), RGB(0.4f, 0.65f, 1.f) };
        for (int i = 0; i < 3; ++i) {
            float x = 844.f + i * 140.f;
            p.Fill(x, 18, 132, 52, RGB(0.05f, 0.07f, 0.10f, 0.55f));
            p.Diamond(x + 24, 44, 24, 24, cc[i]);
            gfx::DrawText(p, x + 42, 23, 15, nm[i], RGB(1, 1, 1));
            gfx::DrawText(p, x + 42, 40, 20, gfx::FmtInt((int)res_[i]), RGB(1.f, 0.95f, 0.7f));
        }
    }

    void DrawCapacity(gfx::Painter& p) {
        p.Bevel(24, 96, 840, 48, RGB(0.52f, 0.48f, 0.42f));
        const int used = UsedHousing();
        const bool over = used > cap_;
        const std::string head = "Army " + std::to_string(used) + "/" + std::to_string(cap_);
        gfx::DrawTextOutlined(p, 40, 106, 24, head, over ? RGB(1.f, 0.45f, 0.38f) : RGB(1, 1, 1));
        // (where the number comes from is written under the Army space line in the side panel,
        //  which has room for it; the bar row is taken up by the bar itself)
        Rect b{ 300, 108, 544, 24 };
        p.Fill(b.x - 2, b.y - 2, b.w + 4, b.h + 4, RGB(0.08f, 0.09f, 0.11f));
        p.Fill(b.x, b.y, b.w, b.h, RGB(0.22f, 0.24f, 0.28f));
        float f = std::clamp(used / (float)cap_, 0.f, 1.f);
        if (f > 0) {
            if (over) p.VGrad(b.x, b.y, b.w * f, b.h, RGB(0.90f, 0.36f, 0.30f), RGB(0.62f, 0.16f, 0.14f));
            else p.VGrad(b.x, b.y, b.w * f, b.h, RGB(0.40f, 0.82f, 0.32f), RGB(0.16f, 0.55f, 0.18f));
        }
        if (over) gfx::DrawTextOutlined(p, b.x + b.w - 96, b.y + 3, 16,
                                        "OVER by " + std::to_string(used - cap_), RGB(1.f, 0.92f, 0.88f));
    }

    void DrawList(gfx::Painter& p) {
        p.Bevel(24, 156, 840, 520, RGB(0.52f, 0.48f, 0.42f));
        for (int i = 0; i < kTroopN; ++i) {
            Rect row = RowRect(i);
            if (i & 1) p.Fill(row.x, row.y, row.w, row.h, RGB(0.06f, 0.07f, 0.09f, 0.30f));
            else p.Fill(row.x, row.y, row.w, row.h, RGB(0.04f, 0.05f, 0.07f, 0.18f));
            DrawPortrait(p, i, row.x + 32, row.y + 27, 48);
            const TroopDef& d = kTroops[i];
            gfx::DrawTextOutlined(p, row.x + 66, row.y + 6, 22, d.name, RGB(1, 1, 1));
            const bool hero = HeroRow(i);
            const int lvl = hero ? heroLvl_[i - (int)Troop::King] : 0;
            std::string sub = "x " + std::to_string(OwnedCount(i));
            if (hero) sub += lvl > 0 ? "  -  Level " + std::to_string(lvl) + " / 5" : "  -  not recruited";
            gfx::DrawTextOutlined(p, row.x + 66, row.y + 29, 17, sub, RGB(0.85f, 0.9f, 1.f));
            if (hero) {
                // Not trained here: the King and the Sultan are levelled with pennants at the Hall of Heroes
                // in the Shop. This row says so instead of selling them for food, which disagreed with the
                // battle bar (it read NONE for a hero the player had already paid pennants for).
                gfx::DrawTextOutlined(p, row.x + 268, row.y + 16, 19, "pennants", RGB(1.f, 0.92f, 0.62f));
                gfx::DrawTextOutlined(p, row.x + 570, row.y + 16, 19,
                                      std::to_string(d.housing) + (d.housing == 1 ? " space" : " spaces"), RGB(0.8f, 0.9f, 0.8f));
                gfx::DrawTextCentered(p, TrainRect(i).x + TrainRect(i).w / 2, TrainRect(i).y + 12, 13, "TRAIN IN SHOP",
                                      RGB(0.82f, 0.86f, 0.95f));
            } else {
                gfx::DrawTextOutlined(p, row.x + 268, row.y + 16, 19, CostStr(d), RGB(1.f, 0.92f, 0.62f));
                gfx::DrawTextOutlined(p, row.x + 492, row.y + 16, 19, std::to_string(d.trainSeconds) + "s", RGB(0.9f, 0.95f, 1.f));
                gfx::DrawTextOutlined(p, row.x + 570, row.y + 16, 19,
                                      std::to_string(d.housing) + (d.housing == 1 ? " space" : " spaces"), RGB(0.8f, 0.9f, 0.8f));
                TrainButton(p, TrainRect(i), CanTrain(i), trainHot_[i]);
            }
        }
    }

    // Army space used / capacity: shown in the queue panel whether or not something is training, so the
    // panel has a footer instead of a blank lower half once the queue is running.
    void ArmySpaceBlock(gfx::Painter& p, float top) {
        p.Fill(908, top, 324, 2, RGB(0.1f, 0.1f, 0.12f, 0.5f));
        const int used = UsedHousing();
        gfx::DrawTextOutlined(p, 908, top + 20, 17, "Army space", RGB(0.9f, 0.9f, 0.95f));
        const std::string cap = std::to_string(used) + " / " + std::to_string(cap_);
        gfx::DrawTextOutlined(p, 1196 - p.TextWidth(cap, 17), top + 20, 17, cap, RGB(1.f, 0.95f, 0.7f));
        // Where the capacity comes from, so "no room" is something he can act on.
        gfx::DrawTextOutlined(p, 908, top + 78, 13,
                              "Keep " + std::to_string(lvlKeep_) + " + Barracks " + std::to_string(lvlBarracks_) +
                              " + Archery " + std::to_string(lvlArchery_) + " + Stable " + std::to_string(lvlStable_),
                              RGB(0.80f, 0.83f, 0.88f));
        p.Fill(906, top + 46, 328, 24, RGB(0.08f, 0.09f, 0.11f));
        p.Fill(908, top + 48, 324, 20, RGB(0.22f, 0.24f, 0.28f));
        const float f = std::clamp(used / (float)cap_, 0.f, 1.f);
        const bool over = used > cap_;   // matches the red OVER bar at the top of the screen
        if (f > 0.f) p.VGrad(908, top + 48, 324 * f, 20, over ? RGB(0.92f, 0.30f, 0.24f) : RGB(0.40f, 0.82f, 0.32f),
                             over ? RGB(0.62f, 0.10f, 0.08f) : RGB(0.16f, 0.55f, 0.18f));
    }

    void DrawQueue(gfx::Painter& p) {
        p.Bevel(884, 156, 372, 520, RGB(0.52f, 0.48f, 0.42f));
        gfx::DrawTextCentered(p, 1070, 170, 28, "TRAINING", RGB(1, 1, 1));
        p.Fill(908, 206, 324, 2, RGB(0.1f, 0.1f, 0.12f, 0.5f));
        if (training_.empty()) {
            // An idle queue used to be one grey word in a half-screen box. It is the first thing a new
            // player sees here, so it now explains the screen and shows the army space they have left.
            gfx::DrawTextCentered(p, 1070, 232, 26, "Idle", RGB(0.85f, 0.87f, 0.9f));
            gfx::DrawTextCentered(p, 1070, 274, 18, "Tap TRAIN to queue troops.", RGB(0.96f, 0.97f, 1.f));
            gfx::DrawTextCentered(p, 1070, 302, 17, "They train one at a time.", RGB(0.78f, 0.82f, 0.86f));
            ArmySpaceBlock(p, 340);
            gfx::DrawTextCentered(p, 1070, 452, 17, "Your army fights in the campaign.", RGB(0.78f, 0.82f, 0.86f));
            gfx::DrawTextCentered(p, 1070, 476, 17, "Train up before a battle.", RGB(0.78f, 0.82f, 0.86f));
            return;
        }
        const SavedTraining& a = training_.front();
        int tr = std::clamp(a.troop, 0, kTroopN - 1);
        DrawPortrait(p, tr, 936, 250, 56);
        int sec = (int)std::ceil(std::max(0.f, a.remaining));
        std::string secs = std::to_string(sec) + "s";
        const float secW = p.TextWidth(secs, 24);
        // Long names ("Crossbowman") ran into the timer: shrink to the room left of it.
        const float room = (1196.f - secW - 8.f) - 976.f;
        float nameSize = 24.f;
        while (nameSize > 15.f && p.TextWidth(kTroops[tr].name, nameSize) > room) nameSize -= 1.f;
        gfx::DrawTextOutlined(p, 976, 222 + (24.f - nameSize) * 0.5f, nameSize, kTroops[tr].name, RGB(1, 1, 1));
        gfx::DrawTextOutlined(p, 1196 - secW, 222, 24, secs, RGB(1.f, 0.9f, 0.5f));
        Rect bar{ 908, 288, 324, 22 };
        p.Fill(bar.x - 2, bar.y - 2, bar.w + 4, bar.h + 4, RGB(0.08f, 0.09f, 0.11f));
        p.Fill(bar.x, bar.y, bar.w, bar.h, RGB(0.22f, 0.24f, 0.28f));
        float f = a.total > 0.f ? std::clamp(a.remaining / a.total, 0.f, 1.f) : 0.f;
        if (f > 0) p.VGrad(bar.x, bar.y, bar.w * f, bar.h, RGB(0.40f, 0.82f, 0.32f), RGB(0.16f, 0.55f, 0.18f));
        {
            Rect fr = FinishRect();
            const int cost = FinishGold();
            const bool afford = gold_ >= cost;
            p.Bevel(fr.x, fr.y, fr.w, fr.h, !afford ? RGB(0.40f, 0.40f, 0.42f)
                                                    : finishHot_ ? RGB(0.30f, 0.78f, 0.30f) : RGB(0.20f, 0.62f, 0.22f));
            gfx::DrawTextCentered(p, fr.x + fr.w / 2, fr.y + 5, 20,
                                  "Finish now  " + std::to_string(cost) + " gold", afford ? RGB(1, 1, 1) : RGB(0.7f, 0.7f, 0.7f));
        }
        if (training_.size() > 1) gfx::DrawTextOutlined(p, 908, 366, 18, "NEXT", RGB(0.9f, 0.9f, 0.9f));
        int shown = 0;
        for (size_t j = 1; j < training_.size() && shown < 4; ++j, ++shown) {
            int t2 = std::clamp(training_[j].troop, 0, kTroopN - 1);
            float y = 396.f + shown * 44.f;
            p.Fill(908, y - 4, 324, 36, RGB(0.05f, 0.06f, 0.08f, 0.25f));
            gfx::DrawTextOutlined(p, 920, y, 20, std::to_string(shown + 1) + ". " + kTroops[t2].name, RGB(0.92f, 0.94f, 0.98f));
        }
        ArmySpaceBlock(p, 596);
    }

    Services* s_ = nullptr;
    float t_ = 0.f, mx_ = 0.f, my_ = 0.f, toastT_ = 0.f;
    std::string toast_;
    int cap_ = kCampFloor;                 // camp capacity, recomputed from the save on entry
    int lvlKeep_ = 1, lvlBarracks_ = 1, lvlArchery_ = 1, lvlStable_ = 1;
    float res_[3] = {};
    int army_[kSaveTroopTypes] = {};
    int heroLvl_[2] = {};
    std::vector<SavedTraining> training_;
    int gold_ = 500;
    bool finishHot_ = false;
    bool troopOk_ = false, backHot_ = false;
    bool trainHot_[kTroopN] = {};
    Rect backR_{ 24, 18, 70, 70 };
};

}

std::unique_ptr<IScene> CreateArmyScene() { return std::make_unique<ArmyScene>(); }

}
