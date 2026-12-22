#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"
#include "BuildingData.h"

namespace cs {
namespace {

using gfx::RGB;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
constexpr int kMaxLevel = 10;
constexpr int kVisibleRows = 10;

// Base-layout names live in HomeScene; mirror the layout chars here so buildings
// loaded from the save (which only stores type == -1 for base pieces) still get a name.
const char* BaseNameAt(int gx, int gy) {
    static const char* rows[8] = {
        "TWWWWGWT",
        "WFFMLLOW",
        "WSHKKBAW",
        "WCYKKUQW",
        "G......G",
        "WFFMYUHW",
        "WLLO.CBW",
        "TWGWWWWT",
    };
    if (gx < 0 || gx >= 8 || gy < 0 || gy >= 8) return nullptr;
    switch (rows[gy][gx]) {
    case 'K': return "Keep"; case 'B': return "Barracks"; case 'A': return "Archery Range"; case 'S': return "Stable";
    case 'C': return "Church"; case 'Q': return "Quarry"; case 'L': return "Lumber Yard"; case 'M': return "Mill";
    case 'F': return "Farm"; case 'O': return "Silo"; case 'H': return "Store House"; case 'U': return "Guard House";
    case 'T': return "Archer Tower"; case 'Y': return "Well"; case 'W': return "Wall"; case 'G': return "Gate"; default: return nullptr;
    }
}

class UpgradeScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        t_ = 0.f;
        s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Build 1" }, true);
        msg_.clear();
        msgT_ = 0.f;
        scroll_ = 0;
        hasSave_ = LoadGame(save_) && save_.exists;
        for (int i = 0; i < 3; ++i) res_[i] = hasSave_ ? save_.resources[i] : 0.f;
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        if (msgT_ > 0.f) msgT_ -= dt;
        mx_ = in.mouseX; my_ = in.mouseY;
        backHot_ = Hit(backR_);

        // tick construction timers
        int was_busy = 0;
        for (auto& b : save_.buildings) {
            if (b.remaining_secs > 0.f) {
                b.remaining_secs -= dt * kTimeScale;
                if (b.remaining_secs <= 0.f) {
                    if (b.is_upgrade && b.level < kMaxLevel) {
                        ++b.level;
                        for (int k = 0; k < 3; ++k) save_.resources[k] = res_[k];
                    }
                    b.remaining_secs = 0.f;
                    // the upgrade is over: clearing the flag keeps the save honest (a finished building
                    // used to be written back as `is_upgrade 1` with a zero timer)
                    b.is_upgrade = false;
                    save_.exists = true;
                    SaveGame(save_);
                }
                was_busy++;
            }
        }
        builders_busy_ = was_busy;

        const int n = (int)save_.buildings.size();
        const int maxScroll = std::max(0, n - kVisibleRows);
        scroll_ = std::clamp(scroll_, 0, maxScroll);

        Rect track = TrackRect();
        float thumbH = n > kVisibleRows ? std::max(30.f, track.h * kVisibleRows / n) : track.h;
        Rect thumb{ track.x, track.y + (n > kVisibleRows ? (track.h - thumbH) * scroll_ / (n - kVisibleRows) : 0.f), track.w, thumbH };
        upHot_ = Hit(UpRect());
        downHot_ = Hit(DownRect());
        thumbHot_ = n > kVisibleRows && Hit(thumb);

        if (!in.mouseDown) dragScroll_ = false;
        if (in.mousePressed) {
            if (thumbHot_) { dragScroll_ = true; dragOff_ = my_ - thumb.y; }
            else if (n > kVisibleRows && Hit(track))
                scroll_ += my_ < thumb.y ? -kVisibleRows : kVisibleRows;
        }
        if (dragScroll_ && n > kVisibleRows) {
            float t = (my_ - dragOff_ - track.y) / std::max(1.f, track.h - thumbH);
            scroll_ = (int)std::lround(std::clamp(t, 0.f, 1.f) * (n - kVisibleRows));
        }

        rowHot_ = -1;
        for (int j = 0; j < kVisibleRows; ++j) {
            int i = scroll_ + j;
            if (i >= n) break;
            if (Hit(RowRect(j))) rowHot_ = i;
        }

        if (!in.mouseReleased) return;
        if (backHot_) { s_->changeScene(CreateHomeScene()); return; }
        if (upHot_) { scroll_ = std::max(0, scroll_ - 1); return; }
        if (downHot_) { scroll_ = std::min(maxScroll, scroll_ + 1); return; }
        for (int j = 0; j < kVisibleRows; ++j) {
            int i = scroll_ + j;
            if (i >= n) break;
            if (Hit(BtnRect(j))) { TryUpgrade(i); break; }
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
    static Rect RowRect(int j) { return Rect{ 228.f, 160.f + j * 50.f, 816.f, 46.f }; }
    static Rect BtnRect(int j) {
        Rect r = RowRect(j);
        return Rect{ r.x + r.w - 122.f, r.y + 5.f, 112.f, 36.f };   // inside the row, never over the panel edge
    }
    static Rect UpRect() { return Rect{ 1074, 150, 44, 40 }; }
    static Rect DownRect() { return Rect{ 1074, 612, 44, 40 }; }
    static Rect TrackRect() { return Rect{ 1090, 196, 14, 404 }; }

    bool Hit(const Rect& r) const {
        return mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h;
    }

    const char* NameOf(int i) const {
        const SavedBuilding& b = save_.buildings[i];
        if (b.type >= 0) return BuildingName(b.type);
        if (const char* n = BaseNameAt(b.gx, b.gy)) return n;
        return "Building";
    }

    int Age() const { return AgeOfSave(save_); }

    static bool IsKeep(const SavedBuilding& b) {
        if (b.type >= 0) return false;
        const char* n = BaseNameAt(b.gx, b.gy);
        return n && std::string(n) == "Keep";
    }

    // Age gating only applies to the ten buildable types; the Keep and the other
    // base-layout pieces (walls, gates, towers, storage) are never gated.
    bool AgeGated(int i) const {
        const SavedBuilding& b = save_.buildings[i];
        return b.type >= 0 && b.level < kMaxLevel && Age() < BuildingAgeRequired(b.type, b.level + 1);
    }

    // Spec seconds -> the time the player waits, the same way the University screen prints it.
    static std::string FmtTime(float specSecs) {
        const int real = (int)std::lround(specSecs / kTimeScale);
        if (real < 60) return std::to_string(real) + "s";
        char buf[32];
        std::snprintf(buf, sizeof buf, "%dm %02ds", real / 60, real % 60);
        return buf;
    }

    void UpgradeCostOf(const SavedBuilding& b, int out[3]) const {
        if (IsKeep(b)) { out[0] = 0; out[1] = KeepUpgradeCostWood(b.level); out[2] = 0; }
        else BuildingUpgradeCost(b.type, b.level, out);
    }

    bool CanAfford(int i) const {
        const SavedBuilding& b = save_.buildings[i];
        if (b.level >= kMaxLevel) return false;
        if (AgeGated(i)) return false;
        int cost[3]; UpgradeCostOf(b, cost);
        return res_[0] >= cost[0] && res_[1] >= cost[1] && res_[2] >= cost[2];
    }

    void TryUpgrade(int i) {
        SavedBuilding& b = save_.buildings[i];
        if (b.level >= kMaxLevel) { msg_ = "Already at max level"; msgT_ = 2.f; return; }
        if (b.remaining_secs > 0.f) { msg_ = "Already under construction"; msgT_ = 2.f; return; }
        if (builders_busy_ >= cs::kBuilderCap) { msg_ = "No builders free"; msgT_ = 2.f; return; }
        if (AgeGated(i)) {
            msg_ = "Requires Age " + std::to_string(BuildingAgeRequired(b.type, b.level + 1));
            msgT_ = 2.f;
            return;
        }
        int cost[3]; UpgradeCostOf(b, cost);
        if (res_[0] < cost[0] || res_[1] < cost[1] || res_[2] < cost[2]) {
            msg_ = "Not enough resources to upgrade"; msgT_ = 2.f; return;
        }
        s_->audio->PlayEvent("ui/click");
        for (int k = 0; k < 3; ++k) res_[k] -= cost[k];
        b.remaining_secs = IsKeep(b) ? (float)KeepUpgradeSeconds(b.level) : (float)BuildingUpgradeSeconds(b.type, b.level);
        b.total_secs = b.remaining_secs;
        b.is_upgrade = true;
        builders_busy_++;
        save_.exists = true;
        for (int k = 0; k < 3; ++k) save_.resources[k] = res_[k];
        SaveGame(save_);
        msg_ = std::string(NameOf(i)) + " upgrade started";
        msgT_ = 2.f;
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
        for (int i = 0; i < 3; ++i) {
            float x = std::fmod(t_ * (12.f + i * 5.f) + i * 500.f, kCanvasW + 600.f) - 300.f;
            p.Ellipse(x, 230.f + i * 170.f, 230, 64, RGB(0.05f, 0.18f, 0.05f, 0.09f), 16);
        }
    }

    void DrawTop(gfx::Painter& p) {
        p.Fill(0, 0, kCanvasW, 86, RGB(0.05f, 0.07f, 0.10f, 0.35f));
        StoneButton(p, backR_, backHot_);
        float bx = backR_.x + backR_.w / 2, by = backR_.y + backR_.h / 2;
        p.Tri({ bx - 24, by }, { bx + 2, by - 22 }, { bx + 2, by + 22 }, RGB(0.15f, 0.55f, 0.15f));
        p.Quad({ bx, by - 9 }, { bx + 22, by - 9 }, { bx + 22, by + 9 }, { bx, by + 9 }, RGB(0.2f, 0.72f, 0.2f));
        gfx::DrawTextCentered(p, 640, 22, 36, "UPGRADE", RGB(1, 1, 1));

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

    void DrawCost(gfx::Painter& p, float x, float y, int value, Color col) {
        p.Diamond(x + 9, y + 10, 16, 16, col);
        gfx::DrawTextOutlined(p, x + 22, y, 20, gfx::FmtInt(value), RGB(1.f, 0.92f, 0.62f));
    }

    void DrawScroll(gfx::Painter& p) {
        const int n = (int)save_.buildings.size();
        if (n <= kVisibleRows) return;
        const int maxScroll = n - kVisibleRows;

        StoneButton(p, UpRect(), upHot_ && scroll_ > 0);
        float ux = UpRect().x + UpRect().w / 2, uy = UpRect().y + UpRect().h / 2;
        p.Tri({ ux - 10, uy + 5 }, { ux + 10, uy + 5 }, { ux, uy - 8 }, scroll_ > 0 ? RGB(1, 1, 1) : RGB(0.45f, 0.45f, 0.45f));

        StoneButton(p, DownRect(), downHot_ && scroll_ < maxScroll);
        float dx = DownRect().x + DownRect().w / 2, dy = DownRect().y + DownRect().h / 2;
        p.Tri({ dx - 10, dy - 5 }, { dx + 10, dy - 5 }, { dx, dy + 8 }, scroll_ < maxScroll ? RGB(1, 1, 1) : RGB(0.45f, 0.45f, 0.45f));

        Rect track = TrackRect();
        float thumbH = std::max(30.f, track.h * kVisibleRows / n);
        Rect thumb{ track.x, track.y + (track.h - thumbH) * scroll_ / maxScroll, track.w, thumbH };
        p.Fill(track.x - 2, track.y - 2, track.w + 4, track.h + 4, RGB(0.08f, 0.09f, 0.11f, 0.7f));
        p.Fill(track.x, track.y, track.w, track.h, RGB(0.25f, 0.27f, 0.31f));
        p.Bevel(thumb.x, thumb.y, thumb.w, thumb.h, thumbHot_ ? RGB(0.82f, 0.84f, 0.88f) : RGB(0.64f, 0.66f, 0.72f));
    }

    void DrawList(gfx::Painter& p) {
        p.Bevel(220, 150, 840, 532, RGB(0.52f, 0.48f, 0.42f));
        static const Color cc[3] = { RGB(0.95f, 0.3f, 0.25f), RGB(1.f, 0.72f, 0.22f), RGB(0.4f, 0.65f, 1.f) };
        const int n = (int)save_.buildings.size();
        if (n == 0) {
            gfx::DrawTextCentered(p, 640, 380, 26, "No buildings to upgrade", RGB(1.f, 0.95f, 0.75f));
            DrawScroll(p);
            return;
        }
        for (int j = 0; j < kVisibleRows; ++j) {
            int i = scroll_ + j;
            if (i >= n) break;
            Rect row = RowRect(j);
            if (rowHot_ == i) p.Fill(row.x, row.y, row.w, row.h, RGB(1.f, 1.f, 1.f, 0.12f));
            else if (j & 1) p.Fill(row.x, row.y, row.w, row.h, RGB(0.06f, 0.07f, 0.09f, 0.30f));
            else p.Fill(row.x, row.y, row.w, row.h, RGB(0.04f, 0.05f, 0.07f, 0.18f));

            const SavedBuilding& b = save_.buildings[i];
            gfx::DrawTextOutlined(p, row.x + 24, row.y + 11, 24, NameOf(i), RGB(1, 1, 1));
            gfx::DrawTextOutlined(p, row.x + 230, row.y + 12, 22, "Lv " + std::to_string(b.level), RGB(1.f, 0.9f, 0.5f));

            bool maxed = b.level >= kMaxLevel;
            const bool gated = AgeGated(i);
            // A building that is already going up cannot take another upgrade, so the row must not offer
            // one: it used to show a live green UPGRADE and answer "Already under construction" on a tap.
            const bool building = b.remaining_secs > 0.f;
            if (!maxed && building) {
                gfx::DrawTextOutlined(p, row.x + 340, row.y + 12, 22,
                                      "Building - " + FmtTime(b.remaining_secs) + " left", RGB(1.f, 0.85f, 0.55f));
            } else if (!maxed) {
                int cost[3]; UpgradeCostOf(b, cost);
                // A zero cost column is noise: draw only what the next level actually asks for.
                if (cost[0] > 0) DrawCost(p, row.x + 340, row.y + 12, cost[0], cc[0]);
                if (cost[1] > 0) DrawCost(p, row.x + 480, row.y + 12, cost[1], cc[1]);
                if (cost[2] > 0) DrawCost(p, row.x + 620, row.y + 12, cost[2], cc[2]);
            } else {
                gfx::DrawTextOutlined(p, row.x + 340, row.y + 12, 22, "MAX LEVEL", RGB(1.f, 0.92f, 0.62f));
            }

            Rect btn = BtnRect(j);
            bool ok = CanAfford(i) && !building, hot = Hit(btn) && ok;
            p.Bevel(btn.x, btn.y, btn.w, btn.h, !ok ? RGB(0.40f, 0.40f, 0.42f) : hot ? RGB(0.30f, 0.78f, 0.30f) : RGB(0.20f, 0.62f, 0.22f));
            std::string lbl = building ? FmtTime(b.remaining_secs)
                             : maxed ? "MAX"
                             : (gated ? "AGE " + std::to_string(BuildingAgeRequired(b.type, b.level + 1)) : "UPGRADE");
            gfx::DrawTextCentered(p, btn.x + btn.w / 2, btn.y + 9, 16, lbl, ok ? RGB(1, 1, 1) : RGB(0.7f, 0.7f, 0.7f));   // 20px ran onto both bevels
        }
        DrawScroll(p);
    }

    Services* s_ = nullptr;
    float t_ = 0.f, mx_ = 0.f, my_ = 0.f;
    float res_[3] = {};
    SaveData save_;
    bool hasSave_ = false;
    std::string msg_;
    float msgT_ = 0.f;
    bool backHot_ = false, upHot_ = false, downHot_ = false, thumbHot_ = false;
    bool dragScroll_ = false;
    float dragOff_ = 0.f;
    int scroll_ = 0, rowHot_ = -1;
    int builders_busy_ = 0;
    Rect backR_{ 24, 18, 70, 70 };
};

}

std::unique_ptr<IScene> CreateUpgradeScene() { return std::make_unique<UpgradeScene>(); }

}
