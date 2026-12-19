#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"

namespace cs {
namespace {

using gfx::RGB;
using gfx::Mul;
using gfx::Alpha;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
constexpr const char* kHeroes = "ui/heroes_packed.png";       // 6 columns x 4 rows of 128px: 3 hero rows per civ + civ icons

// "Select your heroes for battle!" - the page between Home (Attack) and the battle.
class HeroSelectScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s; t_ = 0;
        if (!Game().oppValid) RollOpponent();
        s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Keep" }, true);
    }

    // Who you are raiding this time: a name, their trophies and the stores you can carry off.
    static void RollOpponent() {
        static const char* names[] = { "Raider_Jax", "IronFist_Lars", "NightOwl_77", "VagueCrib69147", "Baron_Voss", "LadyMorgana" };
        static unsigned n = 0;
        const unsigned h = (unsigned)(std::time(nullptr) / 7u) * 2654435761u + (++n) * 40503u;
        cs::RollRaidOpponent(names[h % 6], h);
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        toastT_ = std::max(0.f, toastT_ - dt);
        mx_ = in.mouseX; my_ = in.mouseY;
        closeHot_ = Dist(mx_, my_, kCloseX, kCloseY) < 32.f;
        battleR_ = { 520, 622, 240, 66 };
        battleHot_ = Hit(battleR_);
        rerollR_ = { 990, 572, 148, 28 };
        rerollHot_ = Hit(rerollR_);
        hover_ = -1; infoHover_ = -1;
        if (t_ >= 0.4f)
            for (int i = 0; i < kCols * kRows; ++i) {
                Rect f = FrameRect(i);
                if (Dist(mx_, my_, f.x + f.w - 8, f.y + f.h - 12) < 13.f) infoHover_ = i;
                else if (Hit(f)) hover_ = i;
            }
        if (in.mouseReleased && t_ >= 0.4f) {
            if (closeHot_) { s_->changeScene(CreateHomeScene()); return; }
            if (infoHover_ >= 0) { Toast(std::string(kCiv[infoHover_ / kRows]) + " hero " + Roman(infoHover_ % kRows) + (Unlocked(infoHover_) ? "" : " (locked)")); return; }
            if (hover_ >= 0) {
                if (!Unlocked(hover_)) Toast("This hero is locked - win more battles to unlock");
                else Game().hero = (Game().hero == Index(hover_)) ? -1 : Index(hover_);
                return;
            }
            if (rerollHot_) { RollOpponent(); return; }
            if (battleHot_) {
                if (Game().hero < 0) Toast("Select a hero first"); else s_->changeScene(CreateVillageScene());
            }
        }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        heroTex_ = s_->assets->LoadTexture(kHeroes);
        heroOk_ = s_->assets->TextureSize(kHeroes).x > 0;

        // dark backdrop
        p.VGrad(0, 0, kCanvasW, kCanvasH, RGB(0.12f, 0.20f, 0.14f), RGB(0.05f, 0.09f, 0.08f));
        for (int i = 0; i < 14; ++i)
            p.Ellipse(gfx::Hash01(i * 3) * kCanvasW, gfx::Hash01(i * 3 + 1) * kCanvasH, 120 + 80 * gfx::Hash01(i), 50, RGB(0.2f, 0.32f, 0.2f, 0.12f), 14);

        // the scroll unrolls in
        float open = std::min(1.f, t_ / 0.4f); open = 1.f - (1.f - open) * (1.f - open);
        const float fullH = 556.f, cy = 350.f, h = fullH * open, x = 110.f, w = 1060.f, y = cy - h / 2;
        p.Fill(x + 8, y + 12, w, h, RGB(0, 0, 0, 0.35f));
        p.VGrad(x, y, w, h, RGB(0.97f, 0.90f, 0.72f), RGB(0.87f, 0.74f, 0.52f));
        p.Fill(x, y, 26, h, RGB(0.55f, 0.38f, 0.18f, 0.28f)); p.Fill(x + w - 26, y, 26, h, RGB(0.55f, 0.38f, 0.18f, 0.28f));
        for (int i = 0; i < 40; ++i) {   // paper grain
            float gx = x + 30 + gfx::Hash01(i * 7) * (w - 60), gy = y + gfx::Hash01(i * 7 + 1) * h;
            p.Ellipse(gx, gy, 18 + 30 * gfx::Hash01(i * 7 + 2), 4, RGB(0.7f, 0.5f, 0.25f, 0.07f), 8);
        }
        Roll(p, x - 22, y - 26, w + 44);
        Roll(p, x - 22, y + h - 16, w + 44);
        if (open < 1.f) return;

        gfx::DrawTextCentered(p, 640, 22, 30, "Select your heroes for battle!", RGB(1, 1, 1));
        const Color ink = RGB(0.30f, 0.20f, 0.10f);
        { const std::string sel = std::string("Heroes Selected: ") + (Game().hero >= 0 ? "1/1" : "0/1");
          gfx::DrawTextCentered(p, 640, 57, 18, sel, ink); }   // inside the scroll roll band, clear of the civ labels

        static const Color banner[kCols] = { RGB(0.20f, 0.24f, 0.36f), RGB(0.70f, 0.14f, 0.20f), RGB(0.45f, 0.20f, 0.60f),
                                             RGB(0.14f, 0.40f, 0.82f), RGB(0.14f, 0.50f, 0.22f), RGB(0.90f, 0.50f, 0.12f) };
        for (int c = 0; c < kCols; ++c) {
            float cx = ColX(c);
            if (c) p.Fill(cx - kColW / 2, 120, 1.5f, 440, RGB(0.55f, 0.38f, 0.18f, 0.35f));
            gfx::DrawText(p, cx - p.TextWidth(kCiv[c], 17) / 2, 112, 17, kCiv[c], ink);
            p.Fill(cx - 62, 140, 124, 34, RGB(0.1f, 0.08f, 0.06f));
            p.Fill(cx - 60, 142, 120, 30, banner[c]);
            p.Fill(cx - 60, 142, 120, 12, RGB(1, 1, 1, 0.18f));
            Icon(c, cx, 157, 28);
        }
        for (int i = 0; i < kCols * kRows; ++i) DrawHero(p, i);
        // who you are about to raid, and what they are holding
        {
            const std::string who = "Next raid: " + Game().oppName + "   " + gfx::FmtInt(Game().oppTrophies) + " trophies";
            p.Fill(122, 566, 1036, 42, RGB(0.95f, 0.89f, 0.72f, 0.97f));
            p.Fill(122, 566, 1036, 2, RGB(0.55f, 0.38f, 0.18f, 0.5f));
            p.Fill(122, 606, 1036, 2, RGB(0.55f, 0.38f, 0.18f, 0.5f));
            gfx::DrawText(p, 140, 572, 17, who, ink);
            const std::string stores = "stores " + gfx::FmtInt(Game().oppLoot[0]) + " food  " + gfx::FmtInt(Game().oppLoot[1]) +
                                       " wood  " + gfx::FmtInt(Game().oppLoot[2]) + " stone  " + gfx::FmtInt(Game().oppLoot[3]) + " gold";
            gfx::DrawText(p, 140, 590, 14, stores, RGB(0.42f, 0.30f, 0.16f));
            const float k = rerollHot_ ? 1.06f : 1.f;
            Rect r{ rerollR_.x - rerollR_.w * (k - 1) / 2, rerollR_.y - rerollR_.h * (k - 1) / 2, rerollR_.w * k, rerollR_.h * k };
            p.Fill(r.x, r.y, r.w, r.h, RGB(0.35f, 0.22f, 0.10f));
            p.Fill(r.x, r.y, r.w, r.h * 0.5f, RGB(0.52f, 0.34f, 0.16f));
            gfx::DrawTextCentered(p, r.x + r.w / 2, r.y + 5, 17, "Find another", RGB(1.f, 0.95f, 0.8f));
        }


        // close seal
        float k = closeHot_ ? 1.1f : 1.f;
        p.Disc(kCloseX + 2, kCloseY + 3, 33 * k, RGB(0, 0, 0, 0.35f));
        p.Disc(kCloseX, kCloseY, 31 * k, RGB(0.55f, 0.06f, 0.06f));
        p.Disc(kCloseX, kCloseY, 26 * k, RGB(0.82f, 0.12f, 0.10f));
        p.RotRect(kCloseX, kCloseY, 8, 34 * k, 0.785f, RGB(1.f, 0.9f, 0.85f)); p.RotRect(kCloseX, kCloseY, 8, 34 * k, -0.785f, RGB(1.f, 0.9f, 0.85f));

        // Battle button
        bool ok = Game().hero >= 0;
        float bk = (battleHot_ && ok) ? 1.06f : 1.f;
        Rect b{ battleR_.x - battleR_.w * (bk - 1) / 2, battleR_.y - battleR_.h * (bk - 1) / 2, battleR_.w * bk, battleR_.h * bk };
        Color base = ok ? RGB(0.26f, 0.68f, 0.26f) : RGB(0.45f, 0.47f, 0.50f);
        p.Fill(b.x - 4, b.y - 4, b.w + 8, b.h + 8, RGB(0.08f, 0.10f, 0.08f));
        p.Fill(b.x, b.y, b.w, b.h, Mul(base, 0.8f));
        p.Fill(b.x, b.y, b.w, b.h * 0.5f, base);
        p.Fill(b.x, b.y + b.h - 5, b.w, 5, Mul(base, 0.6f));
        gfx::DrawTextCentered(p, b.x + b.w / 2, b.y + b.h / 2 - 17, 34, "Battle!", RGB(1, 1, 1));

        if (toastT_ > 0) {
            float a = std::min(1.f, toastT_);
            float tw = p.TextWidth(toast_, 22) + 40;
            p.Fill(640 - tw / 2, 502, tw, 42, RGB(0.05f, 0.06f, 0.1f, 0.8f * a));
            gfx::DrawTextCentered(p, 640, 510, 22, toast_, RGB(1, 0.95f, 0.75f, a));
        }
    }

private:
    static constexpr int kCols = 6, kRows = 3;
    static constexpr float kColW = 1000.f / 6, kCloseX = 1128.f, kCloseY = 62.f;
    static constexpr const char* kCiv[kCols] = { "Teutonic Order", "Britons", "Byzantines", "Franks", "Kievan Rus", "Saracens" };

    static int Index(int i) { return i; }                      // i = col * kRows + row
    static std::string Roman(int row) { return row == 0 ? "I" : (row == 1 ? "II" : "III"); }
    // which heroes are unlocked (first hero of every civ, plus a few more)
    static bool Unlocked(int i) {
        int c = i / kRows, r = i % kRows;
        if (r == 0) return true;
        return (c == 1 && r == 1) || (c == 2 && r >= 1) || (c == 3 && r >= 1);
    }
    static float ColX(int c) { return 160.f + kColW * (c + 0.5f); }
    static float RowY(int r) { return 205.f + r * 126.f; }   // three rows must clear the footer strip
    static Rect FrameRect(int i) { float cx = ColX(i / kRows), cy = RowY(i % kRows); return { cx - 58, cy - 62, 116, 124 }; }
    static float Dist(float ax, float ay, float bx, float by) { return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }
    bool Hit(const Rect& r) const { return mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h; }
    void Toast(const std::string& s) { toast_ = s; toastT_ = 2.2f; }

    void Roll(gfx::Painter& p, float x, float y, float w) {
        p.Ellipse(x + 4, y + 22, 18, 22, RGB(0.45f, 0.30f, 0.14f), 14);
        p.Ellipse(x + w - 4, y + 22, 18, 22, RGB(0.45f, 0.30f, 0.14f), 14);
        p.VGrad(x + 4, y, w - 8, 44, RGB(0.98f, 0.92f, 0.76f), RGB(0.68f, 0.50f, 0.28f));
        p.Fill(x + 4, y + 2, w - 8, 4, RGB(1, 1, 1, 0.35f));
        p.Ellipse(x + 4, y + 22, 12, 18, RGB(0.80f, 0.62f, 0.34f), 12);
        p.Ellipse(x + w - 4, y + 22, 12, 18, RGB(0.80f, 0.62f, 0.34f), 12);
    }

    // portrait (row 0..2) or civ icon (row 3) from the atlas
    void Cell(int col, int row, float cx, float cy, float size, Color tint) {
        if (!heroOk_) { gfx::Painter q{ s_->render, s_->assets->White() }; q.Fill(cx - size / 2, cy - size / 2, size, size, RGB(0.5f, 0.4f, 0.3f)); return; }
        Rect uv{ col * 128.f / 768.f, row * 128.f / 512.f, 128.f / 768.f, 128.f / 512.f };
        s_->render->DrawSprite(heroTex_, { cx + s_->uiShift - size / 2, cy - size / 2, size, size }, uv, tint);
    }
    void Icon(int civ, float cx, float cy, float size) { Cell(civ, 3, cx, cy, size, RGB(1, 1, 1)); }

    void DrawHero(gfx::Painter& p, int i) {
        int c = i / kRows, r = i % kRows;
        Rect f = FrameRect(i);
        float cx = f.x + f.w / 2, cy = f.y + f.h / 2;
        bool unlocked = Unlocked(i), sel = Game().hero == Index(i), hot = (hover_ == i);
        float k = hot && unlocked ? 1.05f : 1.f;
        float w = f.w * k, h = f.h * k, x = cx - w / 2, y = cy - h / 2;
        p.Ellipse(cx + 3, y + h - 2, w * 0.45f, 7, RGB(0.3f, 0.2f, 0.1f, 0.3f), 12);
        if (sel) { float g = 0.55f + 0.45f * std::sin(t_ * 6.f); p.Fill(x - 6, y - 6, w + 12, h + 12, RGB(1.f, 0.85f, 0.2f, 0.55f * g)); }
        Color frame = !unlocked ? RGB(0.66f, 0.60f, 0.50f, 0.8f) : (sel ? RGB(0.98f, 0.78f, 0.15f) : RGB(0.62f, 0.64f, 0.70f));
        // shield-like frame: outline, metal, dark inner
        p.Fill(x - 3, y - 3, w + 6, h + 6, RGB(0.12f, 0.12f, 0.15f, unlocked ? 1.f : 0.5f));
        p.VGrad(x, y, w, h, Mul(frame, 1.15f), Mul(frame, 0.7f));
        p.Fill(x + 6, y + 6, w - 12, h - 12, RGB(0.36f, 0.30f, 0.24f, unlocked ? 1.f : 0.6f));
        Cell(c, r, cx, cy - 2, 100.f * k, unlocked ? RGB(1, 1, 1) : RGB(0.65f, 0.62f, 0.58f, 0.55f));
        // rank pip
        gfx::DrawTextOutlined(p, x + 9, y + h - 24, 15, Roman(r), RGB(1, 1, 1));
        // info "i"
        float ix = f.x + f.w - 8, iy = f.y + f.h - 12;
        p.Disc(ix, iy, infoHover_ == i ? 14.f : 12.f, RGB(0.10f, 0.10f, 0.14f));
        p.Disc(ix, iy, 10.f, RGB(0.86f, 0.86f, 0.9f));
        gfx::DrawText(p, ix - 2, iy - 7, 14, "i", RGB(0.1f, 0.1f, 0.15f));
        if (!unlocked) {       // padlock on a dark disc, so it reads at cell size over the portrait
            const float lx = cx, ly = cy + 8;
            p.Disc(lx, ly - 4, 23.f, RGB(0.05f, 0.05f, 0.07f, 0.5f));
            for (int a = 0; a < 14; ++a) {          // shackle, dark outline then the metal
                const float a0 = gfx::kPi * (1.f + a / 14.f), a1 = gfx::kPi * (1.f + (a + 1) / 14.f);
                const Vec2 q0{ lx + 9 * std::cos(a0), ly - 7 + 10 * std::sin(a0) };
                const Vec2 q1{ lx + 9 * std::cos(a1), ly - 7 + 10 * std::sin(a1) };
                p.Line(q0, q1, 5.2f, RGB(0.10f, 0.09f, 0.08f));
                p.Line(q0, q1, 2.6f, RGB(0.94f, 0.86f, 0.62f));
            }
            p.Fill(lx - 13, ly - 7, 26, 21, RGB(0.10f, 0.09f, 0.08f));
            p.Fill(lx - 11, ly - 5, 22, 17, RGB(0.93f, 0.76f, 0.28f));
            p.Fill(lx - 11, ly - 5, 22, 5, RGB(1.f, 0.90f, 0.56f));
            p.Fill(lx - 11, ly + 8, 22, 4, RGB(0.72f, 0.56f, 0.18f));
            p.Disc(lx, ly + 2, 3.4f, RGB(0.20f, 0.14f, 0.05f));
            p.Fill(lx - 1.3f, ly + 2, 2.6f, 6, RGB(0.20f, 0.14f, 0.05f));
        }
        if (sel) {             // check badge
            p.Disc(x + w - 6, y + 4, 15, RGB(0.08f, 0.3f, 0.08f));
            p.Disc(x + w - 6, y + 4, 12, RGB(0.25f, 0.75f, 0.25f));
            p.Line({ x + w - 12, y + 4 }, { x + w - 7, y + 9 }, 3.5f, RGB(1, 1, 1));
            p.Line({ x + w - 7, y + 9 }, { x + w, y - 2 }, 3.5f, RGB(1, 1, 1));
        }
    }

    Services* s_ = nullptr;
    float t_ = 0, mx_ = 0, my_ = 0, toastT_ = 0;
    std::string toast_;
    bool heroOk_ = false, closeHot_ = false, battleHot_ = false;
    TextureHandle heroTex_ = 0;
    int hover_ = -1, infoHover_ = -1;
    Rect battleR_{}, rerollR_{};
    bool rerollHot_ = false;
};

} // namespace

void RollRaidOpponent(const std::string& name, unsigned seed) {
    const unsigned h = seed * 2654435761u + 40503u;
    Game().oppSeed = h;
    Game().oppName = name.empty() ? std::string("Raider_Jax") : name;
    Game().oppTrophies = 900 + (int)(h >> 7) % 2600;
    const float k = 0.7f + (float)((h >> 3) % 100) / 100.f;      // 0.7 - 1.7 of a base store
    Game().oppLoot[0] = (int)(42000.f * k);
    Game().oppLoot[1] = (int)(110000.f * k);
    Game().oppLoot[2] = (int)(50000.f * k);
    Game().oppLoot[3] = (int)(140.f * k);
    Game().oppValid = true;
}

std::unique_ptr<IScene> CreateHeroSelectScene() { return std::make_unique<HeroSelectScene>(); }

} // namespace cs
