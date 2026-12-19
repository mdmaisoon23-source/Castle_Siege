#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"
#include "ResearchData.h"

namespace cs {
namespace {

using gfx::RGB;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
// spec seconds -> real seconds, same ratio the construction timers use
constexpr float kSpecToReal = 144.f;

class ResearchScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        t_ = 0.f;
        s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Build 1" }, true);
        msg_.clear();
        msgT_ = 0.f;
        hasSave_ = LoadGame(save_) && save_.exists;
        gold_ = (hasSave_ && save_.hasGold) ? save_.gold : 500;
        active_ = hasSave_ ? save_.research_active : -1;
        remaining_ = hasSave_ ? save_.research_remaining : 0.f;
        total_ = hasSave_ ? save_.research_total : 0.f;
        if (active_ >= 0 && remaining_ <= 0.f) { active_ = -1; }
        if (std::getenv("CS_TEST_RESEARCH") && active_ < 0) {
            Start(0);   // put one study on the clock so the Finish button can be seen
            if (std::getenv("CS_TEST_RESEARCH_DO")) {
                const int g0 = gold_, lv0 = level(0);
                const int cost = FinishGold(0);
                FinishNow();
                InputState idle{};
                for (int k = 0; k < 4; ++k) Update(0.016f, idle);
                std::printf("[research] finish cost %d, gold %d -> %d, lv %d -> %d, remaining %.4f\n",
                            cost, g0, gold_, lv0, level(0), remaining_);
                std::fflush(stdout);
            }
        }
    }

    // Same speed-up as the building panel: gold buys the rest of a running study. One gold per two real
    // minutes left, never less than three.
    int FinishGold(int i) const {
        const float realSecs = (active_ == i && remaining_ > 0.f) ? remaining_ / kSpecToReal : 0.f;
        return std::max(3, (int)std::ceil(realSecs / 120.f));
    }
    void FinishNow() {
        const int cost = FinishGold(active_);
        if (gold_ < cost) { msg_ = "Not enough gold"; msgT_ = 2.f; return; }
        s_->audio->PlayEvent("ui/click");
        gold_ -= cost;
        remaining_ = 0.0001f;   // the tick below completes it on the next frame
        Persist();
    }

    void Start(int i) {
        if (i < 0 || i >= kResearchN) return;
        if (active_ == i) { FinishNow(); return; }
        const int lv = level(i);
        if (lv >= kMaxResearchLevel) { msg_ = std::string(kResearch[i].name) + " is already maxed"; msgT_ = 2.f; return; }
        if (active_ >= 0) { msg_ = "One research at a time"; msgT_ = 2.f; return; }
        const int cost = ResearchCostGold(i, lv);
        if (gold_ < cost) { msg_ = "Not enough gold"; msgT_ = 2.f; return; }
        s_->audio->PlayEvent("ui/click");
        gold_ -= cost;
        active_ = i;
        remaining_ = total_ = (float)ResearchCostSeconds(i, lv);
        Persist();
        msg_ = std::string(kResearch[i].name) + " research started";
        msgT_ = 2.f;
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        if (msgT_ > 0.f) msgT_ -= dt;
        if (active_ >= 0 && remaining_ > 0.f) {
            remaining_ -= dt * kSpecToReal;
            persistT_ += dt;
            if (persistT_ >= 1.f) { persistT_ = 0.f; Persist(); }   // leaving mid-research keeps its progress
            if (remaining_ <= 0.f) {
                remaining_ = 0.f;
                int lv = level(active_);
                if (lv < kMaxResearchLevel) save_.research[active_] = lv + 1;
                msg_ = std::string(kResearch[active_].name) + " complete (Lv " + std::to_string(level(active_)) + ")";
                msgT_ = 2.5f;
                active_ = -1;
                Persist();
            }
        }
        mx_ = in.mouseX;
        my_ = in.mouseY;
        backHot_ = Hit(backR_);
        for (int i = 0; i < kResearchN; ++i) rowHot_[i] = Hit(RowRect(i));

        if (!in.mouseReleased) return;
        if (backHot_) { s_->changeScene(CreateHomeScene()); return; }
        for (int i = 0; i < kResearchN; ++i)
            if (Hit(BtnRect(i))) { Start(i); break; }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        DrawGround(p);
        DrawTop(p);
        DrawList(p);
        if (msgT_ > 0.f) gfx::DrawTextCentered(p, 450, 112, 26, msg_, RGB(1.f, 0.95f, 0.6f));
    }

private:
    static Rect RowRect(int i) { return Rect{ 228.f, 160.f + i * 50.f, 816.f, 46.f }; }
    static Rect BtnRect(int i) { Rect r = RowRect(i); return Rect{ r.x + r.w - 150.f, r.y + 5.f, 140.f, 36.f }; }

    int level(int i) const { return (i >= 0 && i < kResearchN) ? save_.research[i] : 0; }

    bool Hit(const Rect& r) const {
        return mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h;
    }

    void Persist() {
        if (!hasSave_) { save_ = SaveData{}; save_.exists = true; hasSave_ = true; }
        save_.gold = gold_;
        save_.hasGold = true;
        save_.research_active = active_;
        save_.research_remaining = remaining_;
        save_.research_total = total_;
        SaveGame(save_);
    }

    static std::string FmtTime(float specSecs) {
        int real = (int)std::lround(specSecs / kSpecToReal);
        if (real < 60) return std::to_string(real) + "s";
        char buf[32];
        std::snprintf(buf, sizeof buf, "%dm %02ds", real / 60, real % 60);
        return buf;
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
        gfx::DrawTextCentered(p, 640, 22, 36, "UNIVERSITY", RGB(1, 1, 1));

        p.Fill(1010, 18, 246, 52, RGB(0.05f, 0.07f, 0.10f, 0.55f));
        p.Diamond(1040, 44, 30, 30, RGB(1.f, 0.82f, 0.25f));
        gfx::DrawText(p, 1064, 23, 15, "Gold", RGB(1, 1, 1));
        gfx::DrawText(p, 1064, 40, 22, gfx::FmtInt(gold_), RGB(1.f, 0.92f, 0.6f));
    }

    void DrawList(gfx::Painter& p) {
        // +34 of panel under the last row so the footer line lives inside the box
        const float listH = (RowRect(kResearchN - 1).y + RowRect(kResearchN - 1).h + 12.f) - 150.f + 34.f;
        p.Bevel(220, 150, 840, listH, RGB(0.52f, 0.48f, 0.42f));
        const Color goldCol = RGB(1.f, 0.82f, 0.25f);
        for (int i = 0; i < kResearchN; ++i) {
            Rect row = RowRect(i);
            if (rowHot_[i]) p.Fill(row.x, row.y, row.w, row.h, RGB(1.f, 1.f, 1.f, 0.12f));
            else if (i & 1) p.Fill(row.x, row.y, row.w, row.h, RGB(0.06f, 0.07f, 0.09f, 0.30f));
            else p.Fill(row.x, row.y, row.w, row.h, RGB(0.04f, 0.05f, 0.07f, 0.18f));

            const ResearchDef& d = kResearch[i];
            const int lv = level(i);
            gfx::DrawTextOutlined(p, row.x + 24, row.y + 4, 22, d.name, RGB(1, 1, 1));
            gfx::DrawTextOutlined(p, row.x + 24, row.y + 26, 14, d.desc, RGB(0.85f, 0.92f, 0.8f));
            gfx::DrawTextOutlined(p, row.x + 330, row.y + 11, 22, "Lv " + std::to_string(lv) + "/" + std::to_string(kMaxResearchLevel),
                                  RGB(1.f, 0.9f, 0.5f));

            const bool maxed = lv >= kMaxResearchLevel;
            const bool studying = (active_ == i);
            if (!maxed) {
                p.Diamond(row.x + 470, row.y + 23, 16, 16, goldCol);
                gfx::DrawTextOutlined(p, row.x + 484, row.y + 12, 20, gfx::FmtInt(ResearchCostGold(i, lv)),
                                      RGB(1.f, 0.92f, 0.62f));
                const float secs = studying ? remaining_ : (float)ResearchCostSeconds(i, lv);
                gfx::DrawTextOutlined(p, row.x + 580, row.y + 12, 20, FmtTime(secs), RGB(0.85f, 0.92f, 1.f));
            } else {
                gfx::DrawTextOutlined(p, row.x + 470, row.y + 12, 20, "MAX LEVEL", RGB(1.f, 0.92f, 0.62f));
            }

            Rect b = BtnRect(i);
            bool ok = maxed ? false : (studying ? (gold_ >= FinishGold(i)) : (active_ < 0 && gold_ >= ResearchCostGold(i, lv)));
            bool hot = Hit(b);
            p.Bevel(b.x, b.y, b.w, b.h, !ok ? RGB(0.40f, 0.40f, 0.42f) : hot ? RGB(0.30f, 0.78f, 0.30f) : RGB(0.20f, 0.62f, 0.22f));
            std::string lbl = maxed ? "MAX" : studying ? ("Finish " + std::to_string(FinishGold(i)) + "g") : "RESEARCH";
            gfx::DrawTextCentered(p, b.x + b.w / 2, b.y + 6, 18, lbl, ok ? RGB(1, 1, 1) : RGB(0.7f, 0.7f, 0.7f));
            if (studying) {
                // The running study used to be told apart only by its button reading "Finish Ng", so a
                // player had to read every row to find it. Same progress bar as a build or a training queue.
                const float frac = total_ > 0.f ? std::clamp(1.f - remaining_ / total_, 0.f, 1.f) : 0.f;
                p.Fill(row.x + 2, row.y + row.h - 7, row.w - 4, 5, RGB(0.06f, 0.08f, 0.10f, 0.75f));
                p.Fill(row.x + 2, row.y + row.h - 7, (row.w - 4) * frac, 5, RGB(0.45f, 0.85f, 0.40f));
            }
        }
        const float footY = 150.f + listH - 30.f;
        p.Fill(224, footY, 832, 24, RGB(0.05f, 0.07f, 0.10f, 0.35f));
        gfx::DrawText(p, 234, footY + 3, 16, "Each level adds +5% to the listed effect. Research runs while you play.", RGB(1, 1, 1));
    }

    Services* s_ = nullptr;
    float t_ = 0.f, mx_ = 0.f, my_ = 0.f;
    int gold_ = 500;
    int active_ = -1;
    float remaining_ = 0.f, total_ = 0.f;
    float persistT_ = 0.f;
    SaveData save_;
    bool hasSave_ = false;
    std::string msg_;
    float msgT_ = 0.f;
    bool backHot_ = false;
    bool rowHot_[kResearchN] = {};
    Rect backR_{ 24, 18, 70, 70 };
};

}

std::unique_ptr<IScene> CreateResearchScene() { return std::make_unique<ResearchScene>(); }

}
