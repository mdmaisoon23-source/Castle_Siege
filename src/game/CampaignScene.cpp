#include <algorithm>
#include <cmath>
#include <string>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"

namespace cs {
namespace {

using gfx::RGB;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
constexpr int kLevelN = 10;

constexpr const char* kLevelName[kLevelN] = {
    "Border Raid", "River Crossing", "Stone Watch", "The Mill Road", "Frozen Ford",
    "Old Keep", "Salt Marsh", "Iron Pass", "High Walls", "The Citadel",
};

class CampaignScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        t_ = 0.f;
        s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Keep" }, true);
        msg_.clear();
        msgT_ = 0.f;
        hasSave_ = LoadGame(save_) && save_.exists;
        gold_ = (hasSave_ && save_.hasGold) ? save_.gold : 500;
        pennants_ = hasSave_ ? save_.pennants : 0;
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        if (msgT_ > 0.f) msgT_ -= dt;
        mx_ = in.mouseX;
        my_ = in.mouseY;
        backHot_ = Hit(backR_);
        for (int i = 0; i < kLevelN; ++i) rowHot_[i] = Hit(RowRect(i));

        if (!in.mouseReleased) return;
        if (backHot_) { s_->changeScene(CreateHomeScene()); return; }
        for (int i = 0; i < kLevelN; ++i) {
            if (!Hit(BtnRect(i))) continue;
            if (!Unlocked(i)) { msg_ = "Clear level " + std::to_string(i) + " first"; msgT_ = 2.f; return; }
            s_->audio->PlayEvent("ui/click");
            Game().campaignLevel = i;
            s_->changeScene(CreateVillageScene());
            return;
        }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        DrawGround(p);
        DrawTop(p);
        DrawList(p);
        if (msgT_ > 0.f) gfx::DrawTextCentered(p, 450, 112, 26, msg_, RGB(1.f, 0.95f, 0.6f));
    }

private:
    static Rect RowRect(int i) { return Rect{ 32.f, 160.f + i * 46.f, 840.f, 42.f }; }
    static Rect BtnRect(int i) { Rect r = RowRect(i); return Rect{ r.x + r.w - 140.f, r.y + 4.f, 130.f, 34.f }; }

    // A cleared level is always open: normal play can only reach a level by clearing the one before it,
    // but a save written mid-chain (or one from the test harness) can hold stars on a level whose
    // predecessor has none, and the list then showed three gold stars next to a LOCKED button.
    bool Unlocked(int i) const {
        return i == 0 || (hasSave_ && (save_.campaign[i - 1] >= 1 || save_.campaign[i] >= 1));
    }
    int Stars(int i) const { return hasSave_ ? save_.campaign[i] : 0; }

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
        gfx::DrawTextCentered(p, 640, 22, 36, "CAMPAIGN", RGB(1, 1, 1));

        // purses: gold and pennants
        p.Fill(930, 18, 160, 52, RGB(0.05f, 0.07f, 0.10f, 0.55f));
        p.Diamond(958, 44, 28, 28, RGB(1.f, 0.82f, 0.25f));
        gfx::DrawText(p, 980, 23, 15, "Gold", RGB(1, 1, 1));
        gfx::DrawText(p, 980, 40, 22, gfx::FmtInt(gold_), RGB(1.f, 0.92f, 0.6f));

        p.Fill(1100, 18, 160, 52, RGB(0.05f, 0.07f, 0.10f, 0.55f));
        // Same light-blue pennant as the shop, so the two screens' currency reads as one thing.
        p.Tri({ 1128, 54 }, { 1148, 54 }, { 1138, 26 }, RGB(0.55f, 0.85f, 1.f));
        p.Fill(1136, 54, 4, 14, RGB(0.40f, 0.30f, 0.20f));
        gfx::DrawText(p, 1158, 23, 15, "Pennants", RGB(1, 1, 1));
        gfx::DrawText(p, 1158, 40, 22, gfx::FmtInt(pennants_), RGB(0.7f, 0.92f, 1.f));   // the shop draws the same count in the same blue
    }

    void DrawList(gfx::Painter& p) {
        p.Bevel(24, 150, 840, 500, RGB(0.52f, 0.48f, 0.42f));
        for (int i = 0; i < kLevelN; ++i) {
            Rect row = RowRect(i);
            const bool open = Unlocked(i);
            if (rowHot_[i] && open) p.Fill(row.x, row.y, row.w, row.h, RGB(1.f, 1.f, 1.f, 0.12f));
            else if (i & 1) p.Fill(row.x, row.y, row.w, row.h, RGB(0.06f, 0.07f, 0.09f, 0.30f));
            else p.Fill(row.x, row.y, row.w, row.h, RGB(0.04f, 0.05f, 0.07f, 0.18f));

            const std::string name = std::to_string(i + 1) + ".  " + kLevelName[i];
            gfx::DrawTextOutlined(p, row.x + 24, row.y + 9, 22, name, open ? RGB(1, 1, 1) : RGB(0.55f, 0.55f, 0.58f));

            const int st = Stars(i);
            for (int k = 0; k < 3; ++k) {
                float sx = row.x + 400 + k * 40.f, sy = row.y + 21;
                p.Star(sx, sy, 15, k < st ? RGB(1.0f, 0.78f, 0.12f) : RGB(0.38f, 0.40f, 0.44f));
            }

            Rect b = BtnRect(i);
            bool hot = Hit(b);
            if (!open) {
                p.Bevel(b.x, b.y, b.w, b.h, RGB(0.40f, 0.40f, 0.42f));
                gfx::DrawTextCentered(p, b.x + b.w / 2, b.y + 5, 18, "LOCKED", RGB(0.7f, 0.7f, 0.7f));
            } else {
                p.Bevel(b.x, b.y, b.w, b.h, hot ? RGB(0.30f, 0.78f, 0.30f) : RGB(0.20f, 0.62f, 0.22f));
                gfx::DrawTextCentered(p, b.x + b.w / 2, b.y + 5, 18, st > 0 ? "REPLAY" : "ATTACK", RGB(1, 1, 1));
            }
        }
        // inside the panel: at y=656 this strip hung below the panel's bottom edge (150+500)
        p.Fill(28, 619, 832, 24, RGB(0.05f, 0.07f, 0.10f, 0.35f));
        gfx::DrawText(p, 38, 623, 16, "Clear a level to unlock the next one. A first clear pays 3 pennants.", RGB(1, 1, 1));
    }

    Services* s_ = nullptr;
    float t_ = 0.f, mx_ = 0.f, my_ = 0.f;
    int gold_ = 500, pennants_ = 0;
    SaveData save_;
    bool hasSave_ = false;
    std::string msg_;
    float msgT_ = 0.f;
    bool backHot_ = false;
    bool rowHot_[kLevelN] = {};
    Rect backR_{ 24, 18, 70, 70 };
};

}

std::unique_ptr<IScene> CreateCampaignScene() { return std::make_unique<CampaignScene>(); }

}
