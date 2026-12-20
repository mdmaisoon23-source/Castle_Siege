#include <algorithm>
#include <cmath>
#include <string>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"
#include "BuildingData.h"

namespace cs {
namespace {

using gfx::RGB;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
constexpr int kOfferN = 6;
// A crate only sells if the village can store all of it. This used to be a 1,000,000 ceiling on the
// grounds that Home trimmed the excess on load - which meant the gold was taken and the food, wood or
// stone quietly vanished the next time Home opened. The cap now comes from Game().storageMax, the same
// number the HUD prints as "Max", and a crate that will not fit is greyed out like one you cannot afford.
constexpr const char* kResName[3] = { "food", "wood", "stone" };

// price is in gold; res[] is food / wood / stone granted.
struct Offer { const char* name; int gold; int res[3]; };

constexpr Offer kOffers[kOfferN] = {
    { "Food Crate",       100, { 5000, 0, 0 } },
    { "Wood Crate",       100, { 0, 5000, 0 } },
    { "Stone Crate",      100, { 0, 0, 2500 } },
    { "Builder's Bundle", 150, { 2000, 2000, 1000 } },
    { "Stone Pile",       400, { 0, 0, 12000 } },
    { "Merchant's Cart",  600, { 20000, 20000, 8000 } },
};

// Hall of Heroes: the real game unlocks and levels its heroes with pennants, so the second
// currency buys hero training here. Each level adds 18% health and damage to that hero.
constexpr int kHeroN = 2;
constexpr int kHeroMax = 5;
constexpr const char* kHeroName[kHeroN] = { "King", "Sultan" };
inline int HeroCost(int lvl) { return 3 + lvl * 2; }   // 3, 5, 7, 9, 11 pennants

class ShopScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        t_ = 0.f;
        s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Build 1" }, true);
        msg_.clear();
        msgT_ = 0.f;
        hasSave_ = LoadGame(save_) && save_.exists;
        gold_ = (hasSave_ && save_.hasGold) ? save_.gold : 500;
        pennants_ = hasSave_ ? save_.pennants : 0;
        for (int i = 0; i < kHeroN; ++i) heroLvl_[i] = hasSave_ ? save_.heroLvl[i] : 0;
        for (int i = 0; i < 3; ++i) res_[i] = hasSave_ ? save_.resources[i] : 0.f;
    }

    // Which resource, if any, this crate cannot fit in the village's storage (-1 = it fits).
    static int StorageBlock(const Offer& o, const float res[3]) {
        for (int k = 0; k < 3; ++k)
            if (o.res[k] > 0 && res[k] + (float)o.res[k] > Game().storageMax[k] + 0.5f) return k;
        return -1;
    }

    void TryBuy(int i) {
        const Offer& o = kOffers[i];
        if (gold_ < o.gold) { msg_ = "Not enough gold"; msgT_ = 2.f; return; }
        if (const int k = StorageBlock(o, res_); k >= 0) {
            msg_ = std::string("Storage full: ") + gfx::FmtInt(o.res[k]) + " " + kResName[k] + " won't fit";
            msgT_ = 2.5f;
            return;
        }
        s_->audio->PlayEvent("ui/click");
        gold_ -= o.gold;
        for (int k = 0; k < 3; ++k) res_[k] += (float)o.res[k];
        if (!hasSave_) { save_ = SaveData{}; save_.exists = true; hasSave_ = true; }
        save_.gold = gold_;
        for (int k = 0; k < 3; ++k) save_.resources[k] = res_[k];
        SaveGame(save_);
        msg_ = std::string(o.name) + " purchased";
        msgT_ = 2.f;
    }

    void TryHero(int i) {
        if (heroLvl_[i] >= kHeroMax) { msg_ = std::string(kHeroName[i]) + " is fully trained"; msgT_ = 2.f; return; }
        const int cost = HeroCost(heroLvl_[i]);
        if (pennants_ < cost) { msg_ = "Not enough pennants"; msgT_ = 2.f; return; }
        s_->audio->PlayEvent("ui/upgrade");
        pennants_ -= cost;
        ++heroLvl_[i];
        if (!hasSave_) { save_ = SaveData{}; save_.exists = true; hasSave_ = true; }
        save_.pennants = pennants_;
        save_.heroLvl[i] = heroLvl_[i];
        SaveGame(save_);
        msg_ = std::string(kHeroName[i]) + " reached level " + std::to_string(heroLvl_[i]);
        msgT_ = 2.5f;
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        if (msgT_ > 0.f) msgT_ -= dt;
        mx_ = in.mouseX;
        my_ = in.mouseY;
        backHot_ = Hit(backR_);
        for (int i = 0; i < kOfferN; ++i) rowHot_[i] = Hit(RowRect(i));

        if (!in.mouseReleased) return;
        if (backHot_) { s_->changeScene(CreateHomeScene()); return; }
        for (int i = 0; i < kOfferN; ++i)
            if (Hit(BtnRect(i))) { TryBuy(i); break; }
        for (int i = 0; i < kHeroN; ++i)
            if (Hit(HeroBtnRect(i))) { TryHero(i); break; }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        DrawGround(p);
        DrawTop(p);
        DrawList(p);
        if (msgT_ > 0.f) {
            // on a chip: at y=112 the line ran straight through the Cost / You get labels
            p.Fill(24, 88, 840, 32, RGB(0.04f, 0.06f, 0.09f, 0.82f));   // above the Cost / You get labels
            gfx::DrawTextCentered(p, 444, 92, 24, msg_, RGB(1.f, 0.95f, 0.6f));
        }
    }

private:
    static Rect RowRect(int i) { return Rect{ 32.f, 160.f + i * 50.f, 840.f, 46.f }; }
    static Rect BtnRect(int i) { Rect r = RowRect(i); return Rect{ r.x + r.w - 130.f, r.y + 5.f, 120.f, 36.f }; }
    static Rect HeroRowRect(int i) { return Rect{ 32.f, 496.f + i * 56.f, 840.f, 48.f }; }
    static Rect HeroBtnRect(int i) { Rect r = HeroRowRect(i); return Rect{ r.x + r.w - 130.f, r.y + 6.f, 120.f, 36.f }; }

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
        gfx::DrawTextCentered(p, 640, 22, 36, "SHOP", RGB(1, 1, 1));

        // gold purse
        p.Fill(1010, 18, 246, 52, RGB(0.05f, 0.07f, 0.10f, 0.72f));
        p.Diamond(1040, 44, 30, 30, RGB(1.f, 0.82f, 0.25f));
        gfx::DrawText(p, 1064, 23, 15, "Gold", RGB(1, 1, 1));
        gfx::DrawText(p, 1064, 40, 22, gfx::FmtInt(gold_), RGB(1.f, 0.92f, 0.6f));
        // same two-line shape as the gold purse above it: the count used to sit on the label's line, far
        // to the right, so the chip read as "Pennants ... 12" instead of a purse
        p.Fill(1010, 78, 246, 52, RGB(0.05f, 0.07f, 0.10f, 0.72f));   // same shade as the gold chip, which sits on the darker header band
        Pennant(p, 1036, 104, 26);
        gfx::DrawText(p, 1064, 84, 15, "Pennants", RGB(1, 1, 1));
        gfx::DrawText(p, 1064, 100, 22, gfx::FmtInt(pennants_), RGB(0.7f, 0.92f, 1.f));
    }

    // The pennant is one light-blue flag wherever it is shown - the shop header, the hero price, the
    // campaign header. It used to be a blue diamond for a hero's price and a red triangle on the
    // campaign screen, so the same currency looked like three different things.
    static void Pennant(gfx::Painter& p, float cx, float cy, float h) {
        const float w = h * 0.78f;
        p.Tri({ cx - w * 0.5f, cy + h * 0.28f }, { cx + w * 0.5f, cy + h * 0.28f }, { cx, cy - h * 0.5f },
              RGB(0.55f, 0.85f, 1.f));
        p.Fill(cx - h * 0.055f, cy + h * 0.26f, h * 0.11f, h * 0.52f, RGB(0.40f, 0.30f, 0.20f));
    }

    void DrawCost(gfx::Painter& p, float x, float y, int value, Color col) {
        p.Diamond(x + 9, y + 10, 16, 16, col);
        gfx::DrawTextOutlined(p, x + 22, y, 20, gfx::FmtInt(value), RGB(1.f, 0.92f, 0.62f));
    }

    void DrawList(gfx::Painter& p) {
        // A row reads "name, price in gold, then what you get", and nothing said which was which - the
        // first thing a new player asked of this screen. Two labels settle it.
        gfx::DrawText(p, 300, 124, 16, "Cost", RGB(0.92f, 0.94f, 0.98f, 0.85f));
        gfx::DrawText(p, 390, 124, 16, "You get", RGB(0.92f, 0.94f, 0.98f, 0.85f));
        p.Bevel(24, 150, 840, 532, RGB(0.52f, 0.48f, 0.42f));
        static const Color cc[3] = { RGB(0.95f, 0.3f, 0.25f), RGB(1.f, 0.72f, 0.22f), RGB(0.4f, 0.65f, 1.f) };
        const Color goldCol = RGB(1.f, 0.82f, 0.25f);
        for (int i = 0; i < kOfferN; ++i) {
            Rect row = RowRect(i);
            if (rowHot_[i]) p.Fill(row.x, row.y, row.w, row.h, RGB(1.f, 1.f, 1.f, 0.12f));
            else if (i & 1) p.Fill(row.x, row.y, row.w, row.h, RGB(0.06f, 0.07f, 0.09f, 0.30f));
            else p.Fill(row.x, row.y, row.w, row.h, RGB(0.04f, 0.05f, 0.07f, 0.18f));

            const Offer& o = kOffers[i];
            gfx::DrawTextOutlined(p, row.x + 24, row.y + 11, 24, o.name, RGB(1, 1, 1));
            DrawCost(p, row.x + 300, row.y + 12, o.gold, goldCol);
            for (int k = 0; k < 3; ++k)
                if (o.res[k] > 0) DrawCost(p, row.x + 390 + k * 105, row.y + 12, o.res[k], cc[k]);

            Rect b = BtnRect(i);
            bool ok = gold_ >= o.gold && StorageBlock(o, res_) < 0, hot = Hit(b);
            p.Bevel(b.x, b.y, b.w, b.h, !ok ? RGB(0.40f, 0.40f, 0.42f) : hot ? RGB(0.30f, 0.78f, 0.30f) : RGB(0.20f, 0.62f, 0.22f));
            gfx::DrawTextCentered(p, b.x + b.w / 2, b.y + 6, 20, "BUY", ok ? RGB(1, 1, 1) : RGB(0.7f, 0.7f, 0.7f));
        }
        // Hall of Heroes: pennant training for the two heroes
        gfx::DrawTextOutlined(p, 34, 468, 21, "HALL OF HEROES", RGB(1.f, 0.9f, 0.55f));
        gfx::DrawText(p, 246, 474, 15, "pennants train a hero: +18% health and damage per level", RGB(1, 1, 1, 0.75f));
        for (int i = 0; i < kHeroN; ++i) {
            Rect row = HeroRowRect(i);
            if (Hit(HeroBtnRect(i))) p.Fill(row.x, row.y, row.w, row.h, RGB(1.f, 1.f, 1.f, 0.10f));
            else p.Fill(row.x, row.y, row.w, row.h, RGB(0.04f, 0.05f, 0.07f, 0.22f));
            const int lvl = heroLvl_[i];
            gfx::DrawTextOutlined(p, row.x + 24, row.y + 12, 22, kHeroName[i], RGB(1, 1, 1));
            gfx::DrawText(p, row.x + 170, row.y + 17, 17, "Level " + std::to_string(lvl) + " / " + std::to_string(kHeroMax), RGB(0.9f, 0.95f, 1.f));
            if (lvl < kHeroMax) {
                Pennant(p, row.x + 310, row.y + 20, 26);
                gfx::DrawTextOutlined(p, row.x + 328, row.y + 12, 20, gfx::FmtInt(HeroCost(lvl)), RGB(1.f, 0.92f, 0.62f));
            }
            // a maxed hero needs no price column and no second "MAX" label: the plate on the right says MAXED
            Rect b = HeroBtnRect(i);
            const bool ok = lvl < kHeroMax && pennants_ >= HeroCost(lvl);
            p.Bevel(b.x, b.y, b.w, b.h, !ok ? RGB(0.40f, 0.40f, 0.42f) : Hit(b) ? RGB(0.30f, 0.70f, 0.90f) : RGB(0.18f, 0.50f, 0.72f));
            gfx::DrawTextCentered(p, b.x + b.w / 2, b.y + 6, 19, lvl < kHeroMax ? "TRAIN" : "MAXED", ok ? RGB(1, 1, 1) : RGB(0.7f, 0.7f, 0.7f));
        }

        // your stock, so the trade is easy to judge
        // inside the panel: at y=690 this strip hung 30px below the panel's bottom edge
        p.Fill(28, 644, 832, 26, RGB(0.05f, 0.07f, 0.10f, 0.35f));
        gfx::DrawText(p, 38, 648, 16, "You have", RGB(1, 1, 1));
        static const char* nm[3] = { "Food", "Wood", "Stone" };
        for (int i = 0; i < 3; ++i)
            gfx::DrawText(p, 144 + i * 220, 648, 16,
                          std::string(nm[i]) + " " + gfx::FmtInt((int)res_[i]), cc[i]);
    }

    Services* s_ = nullptr;
    float t_ = 0.f, mx_ = 0.f, my_ = 0.f;
    float res_[3] = {};
    int gold_ = 500;
    int pennants_ = 0;
    int heroLvl_[kHeroN] = {};
    SaveData save_;
    bool hasSave_ = false;
    std::string msg_;
    float msgT_ = 0.f;
    bool backHot_ = false;
    bool rowHot_[kOfferN] = {};
    Rect backR_{ 24, 18, 70, 70 };
};

}

std::unique_ptr<IScene> CreateShopScene() { return std::make_unique<ShopScene>(); }

}
