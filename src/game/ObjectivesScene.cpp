#include <algorithm>
#include <string>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"
#include "Objectives.h"

namespace cs {
namespace {

using gfx::RGB;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;

// Ten categories, three tiers each, in two columns of five blocks: the whole list fits one screen,
// so there is nothing to scroll and no paging to explain.
constexpr float kColX[2] = { 44.f, 664.f };
constexpr float kBlockTop = 116.f, kBlockPitch = 106.f, kColW = 588.f;
constexpr float kHeadH = 24.f, kRowH = 26.f;

class ObjectivesScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        t_ = 0.f;
        s.audio->PlayMusic({ "Any - Build 1" }, true);
        hasSave_ = LoadGame(save_) && save_.exists;
        if (!hasSave_) { save_ = SaveData{}; save_.exists = true; }
        gold_ = save_.hasGold ? save_.gold : 500;
        done_ = 0;
        for (int i = 0; i < kObjectiveCount; ++i)
            if (ObjectiveProgress(save_, i, &have_[i], &need_[i])) ++done_;
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        mx_ = in.mouseX;
        my_ = in.mouseY;
        backHot_ = Hit(backR_);
        if (in.mouseReleased && backHot_) { s_->changeScene(CreateHomeScene()); return; }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        DrawGround(p);
        DrawTop(p);
        p.Bevel(24, 104, 1232, 552, RGB(0.52f, 0.48f, 0.42f));
        for (int i = 0; i < kObjectiveCount; ++i) DrawRow(p, i);
        gfx::DrawText(p, 40, 668, 17, "Objectives pay gold the first time they are met.", RGB(1, 1, 1, 0.85f));
        const std::string prog = std::to_string(done_) + " / " + std::to_string(kObjectiveCount) + " complete";
        gfx::DrawTextOutlined(p, 1244 - p.TextWidth(prog, 22), 664, 22, prog, RGB(1.f, 0.95f, 0.65f));
    }

private:
    static Rect RowRect(int i) {
        const int cat = i / 3, tier = i % 3;
        return Rect{ kColX[cat / 5] + 8, kBlockTop + (cat % 5) * kBlockPitch + kHeadH + tier * kRowH,
                     kColW - 16, kRowH - 2 };
    }

    bool Hit(const Rect& r) const {
        return mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h;
    }

    void StoneButton(gfx::Painter& p, const Rect& r, bool hot) {
        float k = hot ? 1.07f : 1.0f;
        float w = r.w * k, h = r.h * k, x = r.x - (w - r.w) / 2, y = r.y - (h - r.h) / 2;
        p.Ellipse(x + w / 2 + 3, y + h + 1, w * 0.55f, 8, RGB(0, 0, 0, 0.3f), 14);
        p.Bevel(x, y, w, h, hot ? RGB(0.78f, 0.80f, 0.85f) : RGB(0.64f, 0.66f, 0.72f));
    }

    void DrawGround(gfx::Painter& p) {
        p.VGrad(0, 0, kCanvasW, kCanvasH, RGB(0.40f, 0.70f, 0.24f), RGB(0.52f, 0.80f, 0.30f));
        for (int i = 0; i < 220; ++i) {
            float x = gfx::Hash01(i * 3) * kCanvasW, y = gfx::Hash01(i * 3 + 1) * kCanvasH;
            float sway = std::sin(t_ * 1.6f + i) * 1.5f;
            Color c = (i & 1) ? RGB(0.30f, 0.56f, 0.16f, 0.65f) : RGB(0.62f, 0.85f, 0.38f, 0.6f);
            p.Tri({ x - 3, y }, { x + 3, y }, { x + sway, y - 7 }, c);
        }
    }

    void DrawTop(gfx::Painter& p) {
        p.Fill(0, 0, kCanvasW, 86, RGB(0.05f, 0.07f, 0.10f, 0.35f));
        StoneButton(p, backR_, backHot_);
        float bx = backR_.x + backR_.w / 2, by = backR_.y + backR_.h / 2;
        p.Tri({ bx - 24, by }, { bx + 2, by - 22 }, { bx + 2, by + 22 }, RGB(0.15f, 0.55f, 0.15f));
        p.Quad({ bx, by - 9 }, { bx + 22, by - 9 }, { bx + 22, by + 9 }, { bx, by + 9 }, RGB(0.2f, 0.72f, 0.2f));
        gfx::DrawTextCentered(p, 640, 22, 36, "OBJECTIVES", RGB(1, 1, 1));

        p.Fill(1010, 18, 246, 52, RGB(0.05f, 0.07f, 0.10f, 0.55f));
        p.Diamond(1040, 44, 30, 30, RGB(1.f, 0.82f, 0.25f));
        gfx::DrawText(p, 1064, 23, 15, "Gold", RGB(1, 1, 1));
        gfx::DrawText(p, 1064, 40, 22, gfx::FmtInt(gold_), RGB(1.f, 0.92f, 0.6f));
    }

    void DrawRow(gfx::Painter& p, int i) {
        const int cat = i / 3, tier = i % 3;
        const float top = kBlockTop + (cat % 5) * kBlockPitch;
        if (tier == 0) {                                     // category heading
            const char* name = ObjectiveAt(i).category;
            gfx::DrawTextOutlined(p, kColX[cat / 5] + 10, top, 20, name, RGB(1.f, 0.9f, 0.55f));
            p.Fill(kColX[cat / 5] + 10, top + 22, kColW - 20, 2, RGB(0.85f, 0.78f, 0.6f, 0.6f));
        }
        const Rect r = RowRect(i);
        const bool done = have_[i] >= need_[i] && need_[i] > 0;
        if ((tier & 1) == 0) p.Fill(r.x, r.y, r.w, r.h, RGB(0.04f, 0.05f, 0.07f, 0.20f));
        else p.Fill(r.x, r.y, r.w, r.h, RGB(0.06f, 0.07f, 0.09f, 0.30f));

        // tick box
        const float tx = r.x + 10, ty = r.y + 5;
        p.Fill(tx, ty, 16, 16, done ? RGB(0.22f, 0.62f, 0.24f) : RGB(0.10f, 0.12f, 0.15f, 0.75f));
        p.Fill(tx + 2, ty + 2, 12, 12, done ? RGB(0.30f, 0.78f, 0.32f) : RGB(0.20f, 0.23f, 0.27f));
        if (done) {
            p.Line({ tx + 4, ty + 9 }, { tx + 7, ty + 12 }, 2.5f, RGB(1, 1, 1));
            p.Line({ tx + 7, ty + 12 }, { tx + 13, ty + 4 }, 2.5f, RGB(1, 1, 1));
        }

        const ObjectiveDef& d = ObjectiveAt(i);
        gfx::DrawTextOutlined(p, r.x + 38, r.y + 4, 16, d.text,
                              done ? RGB(0.72f, 1.f, 0.72f) : RGB(1, 1, 1));

        // progress right-aligned against the reward column, so a long objective name never runs
        // into the numbers
        // Commas like the rest of the game: "84142 / 100000" is a number nobody reads at a glance.
        const std::string prog = gfx::FmtInt(std::min(have_[i], need_[i])) + " / " + gfx::FmtInt(need_[i]);
        gfx::DrawText(p, r.x + r.w - 70 - p.TextWidth(prog, 15), r.y + 5, 15, prog,
                      done ? RGB(0.72f, 1.f, 0.72f) : RGB(0.92f, 0.95f, 1.f, 0.8f));
        p.Diamond(r.x + r.w - 56, r.y + 13, 16, 16, RGB(1.f, 0.82f, 0.25f));
        gfx::DrawTextOutlined(p, r.x + r.w - 42, r.y + 2, 17, gfx::FmtInt(d.gold),
                              done ? RGB(0.72f, 1.f, 0.72f) : RGB(1.f, 0.92f, 0.62f));
    }

    Services* s_ = nullptr;
    float t_ = 0.f, mx_ = 0.f, my_ = 0.f;
    SaveData save_;
    bool hasSave_ = false;
    int gold_ = 500;
    int have_[kObjectiveCount] = {};
    int need_[kObjectiveCount] = {};
    int done_ = 0;
    bool backHot_ = false;
    Rect backR_{ 24, 18, 70, 70 };
};

}

std::unique_ptr<IScene> CreateObjectivesScene() { return std::make_unique<ObjectivesScene>(); }

}
