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
constexpr int kBuildingN = kBuildingCount;

class BuildScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        t_ = 0.f;
        s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Build 1" }, true);
        msg_.clear();
        msgT_ = 0.f;
        hasSave_ = LoadGame(save_) && save_.exists;
        if (hasSave_) {
            for (int i = 0; i < 3; ++i) res_[i] = save_.resources[i];
        } else {
            for (int i = 0; i < 3; ++i) res_[i] = 1000.f;
        }
    }

    static Rect BtnRect(int i) { Rect r = RowRect(i); return Rect{ r.x + r.w - 130.f, r.y + 5.f, 120.f, 36.f }; }

    int Age() const { return AgeOfSave(save_); }
    bool AgeLocked(int i) const { return Age() < BuildingAgeRequired(i, 1); }

    bool CanAfford(const BuildingDef& d) const {
        return res_[0] >= d.costFood && res_[1] >= d.costWood && res_[2] >= d.costStone;
    }

    // A building with no price at all is the tutorial's one-off: the wiki builds the Barracks in
    // the tutorial and never sells another, and the base layout already places one. Without this
    // the free Barracks row sold unlimited free barracks.
    bool AlreadyHave(int i) const {
        const BuildingDef& d = kBuildings[i];
        if (d.costFood || d.costWood || d.costStone) return false;
        return save_.built[i] > 0 || hasSave_;
    }

    // Kept separate from CanAfford so the row can show "AGE n" instead of a price problem.
    bool CanBuy(int i) const { return !AgeLocked(i) && !AlreadyHave(i) && CanAfford(kBuildings[i]); }

    // Buying starts a builder immediately when the building is placed, so with all four going up a
    // green BUILD only answers "No builders free". Same family as the Upgrade row: say it up front.
    int BusyBuilders() const {
        int busy = 0;
        for (const auto& b : save_.buildings) if (b.remaining_secs > 0.f) busy++;
        return busy;
    }

    // Buildings bought but not placed yet already own a builder: the Home screen starts one the
    // moment it puts them down. Counting only what is under construction let a player with nothing
    // building buy every row in one visit and then watch five builds start at once against a HUD
    // that says 4 - the capacity has to count these too.
    int PendingBuilds() const {
        int n = 0;
        for (int i = 0; i < cs::kSaveBuildTypes; ++i) n += save_.built[i];
        return n;
    }

    int BuildersUsed() const { return BusyBuilders() + PendingBuilds(); }

    void TryBuild(int i) {
        s_->audio->PlayEvent("ui/click");
        const BuildingDef& d = kBuildings[i];
        if (AgeLocked(i)) {
            msg_ = std::string(d.name) + " requires Age " + std::to_string(BuildingAgeRequired(i, 1));
            msgT_ = 2.f;
            return;
        }
        if (AlreadyHave(i)) { msg_ = std::string("You already have the ") + d.name; msgT_ = 2.f; return; }
        if (!CanAfford(d)) { msg_ = std::string("Not enough resources for ") + d.name; msgT_ = 2.f; return; }
        // check builder capacity, counting the buildings bought here that are still waiting to be
        // placed - they own a builder the moment the Home screen puts them down
        if (BuildersUsed() >= cs::kBuilderCap) {
            msg_ = std::string("No builders free (" + std::to_string(BuildersUsed()) + "/" +
                               std::to_string(cs::kBuilderCap) + ") - place what you have bought first");
            msgT_ = 2.5f;
            return;
        }
        res_[0] -= d.costFood; res_[1] -= d.costWood; res_[2] -= d.costStone;
        if (!hasSave_) { save_ = SaveData{}; save_.exists = true; hasSave_ = true; }
        for (int k = 0; k < 3; ++k) save_.resources[k] = res_[k];
        save_.built[i]++;
        SaveGame(save_);
        msg_ = std::string(d.name) + " built (" + std::to_string(save_.built[i]) + " ready to place)";
        msgT_ = 2.f;
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        if (msgT_ > 0.f) msgT_ -= dt;
        mx_ = in.mouseX;
        my_ = in.mouseY;
        backHot_ = Hit(backR_);
        for (int i = 0; i < kBuildingN; ++i) rowHot_[i] = Hit(RowRect(i));

        if (!in.mouseReleased) return;
        if (backHot_) {
            s_->changeScene(CreateHomeScene());
            return;
        }
        for (int i = 0; i < kBuildingN; ++i)
            if (Hit(BtnRect(i))) { TryBuild(i); break; }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        DrawGround(p);
        DrawTop(p);
        DrawList(p);
        DrawInfo(p);
        if (msgT_ > 0.f) gfx::DrawTextCentered(p, 450, 112, 26, msg_, RGB(1.f, 0.95f, 0.6f));
    }

private:
    static Rect RowRect(int i) { return Rect{ 32.f, 160.f + i * 50.f, 840.f, 46.f }; }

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
        gfx::DrawTextCentered(p, 640, 22, 36, "BUILD", RGB(1, 1, 1));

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


    // What each building is for. The list only has room for a name and a price, so a new player had no
    // way to tell a Mill from a Lumber Camp; the right-hand panel says it, and also shows the price and
    // the build time of whatever the cursor is on.
    static const char* Blurb(int i) {
        static const char* k[10] = {
            "Trains infantry, the backbone of an attack.",
            "Trains archers, who shoot from behind the front line.",
            "Trains cavalry, fast riders that break a gate.",
            "Needed to reach the higher ages of your castle.",
            "Adds wood to your stores every second.",
            "Adds food to your stores every second.",
            "Raises how much wood you can hold.",
            "Adds stone to your stores every second.",
            "Raises how much stone you can hold.",
            "Shoots at raiders who reach your walls.",
        };
        return (i >= 0 && i < 10) ? k[i] : "";
    }

    // Greedy word wrap at the panel's inner width, so no blurb can run off the panel.
    void WrapLines(gfx::Painter& p, const std::string& text, float size, float width,
                   std::vector<std::string>& out) const {
        std::string line;
        size_t i = 0;
        while (i < text.size()) {
            size_t j = text.find(' ', i);
            if (j == std::string::npos) j = text.size();
            const std::string word = text.substr(i, j - i);
            const std::string tryLine = line.empty() ? word : line + " " + word;
            if (!line.empty() && p.TextWidth(tryLine, size) > width) { out.push_back(line); line = word; }
            else line = tryLine;
            i = j + 1;
        }
        if (!line.empty()) out.push_back(line);
    }

    void DrawInfo(gfx::Painter& p) {
        p.Bevel(884, 156, 372, 520, RGB(0.52f, 0.48f, 0.42f));
        int sel = -1;
        for (int i = 0; i < kBuildingN; ++i) if (rowHot_[i]) { sel = i; break; }
        if (sel < 0) {
            gfx::DrawTextCentered(p, 1070, 170, 26, "BUILDING", RGB(1, 1, 1));
            p.Fill(908, 206, 324, 2, RGB(0.1f, 0.1f, 0.12f, 0.5f));
            std::vector<std::string> lines;
            WrapLines(p, "Point at a building to see what it does and what it costs.", 17, 324, lines);
            float y = 250.f;
            for (auto& l : lines) { gfx::DrawTextCentered(p, 1070, y, 17, l, RGB(0.92f, 0.94f, 0.98f)); y += 26.f; }
            return;
        }
        const BuildingDef& d = kBuildings[sel];
        float nameSize = 26.f;
        while (nameSize > 16.f && p.TextWidth(d.name, nameSize) > 340.f) nameSize -= 1.f;
        gfx::DrawTextCentered(p, 1070, 168 + (26.f - nameSize) * 0.5f, nameSize, d.name, RGB(1, 1, 1));
        p.Fill(908, 206, 324, 2, RGB(0.1f, 0.1f, 0.12f, 0.5f));

        std::vector<std::string> lines;
        WrapLines(p, Blurb(sel), 17, 324, lines);
        float y = 230.f;
        for (auto& l : lines) { gfx::DrawTextCentered(p, 1070, y, 17, l, RGB(0.92f, 0.94f, 0.98f)); y += 26.f; }

        // price, on its own baseline so the icons line up with the numbers
        float cy = std::max(y + 18.f, 316.f);
        static const Color cc[3] = { RGB(0.95f, 0.3f, 0.25f), RGB(1.f, 0.72f, 0.22f), RGB(0.4f, 0.65f, 1.f) };
        const int cost[3] = { d.costFood, d.costWood, d.costStone };
        const bool any = cost[0] > 0 || cost[1] > 0 || cost[2] > 0;
        gfx::DrawTextOutlined(p, 908, cy, 17, any ? "Cost" : "Free", any ? RGB(0.9f, 0.9f, 0.95f) : RGB(0.75f, 1.f, 0.75f));
        float x = 908.f + p.TextWidth(any ? "Cost" : "Free", 17) + 16.f;
        for (int i = 0; i < 3; ++i) {
            if (cost[i] <= 0) continue;
            const std::string v = gfx::FmtInt(cost[i]);
            p.Diamond(x + 8, cy + 9, 15, 15, cc[i]);
            gfx::DrawTextOutlined(p, x + 20, cy, 17, v, RGB(1.f, 0.92f, 0.62f));
            x += 26 + p.TextWidth(v, 17) + 12;
        }

        // build time
        const int secs = BuildingUpgradeSeconds(sel, 0);
        const std::string t = (secs >= 60) ? (std::to_string(secs / 60) + "m " + std::to_string(secs % 60) + "s")
                                           : (std::to_string(secs) + "s");
        gfx::DrawTextOutlined(p, 908, cy + 34, 17, "Build time", RGB(0.9f, 0.9f, 0.95f));
        gfx::DrawTextOutlined(p, 1196 - p.TextWidth(t, 17), cy + 34, 17, t, RGB(1.f, 0.95f, 0.7f));
        // how many you already have
        const int have = save_.built[sel];
        if (have > 0) {
            gfx::DrawTextOutlined(p, 908, cy + 68, 17, std::to_string(have) + " waiting to be placed", RGB(0.7f, 1.f, 0.7f));
        }
    }

    void DrawList(gfx::Painter& p) {
        p.Bevel(24, 150, 840, 532, RGB(0.52f, 0.48f, 0.42f));
        static const Color cc[3] = { RGB(0.95f, 0.3f, 0.25f), RGB(1.f, 0.72f, 0.22f), RGB(0.4f, 0.65f, 1.f) };
        for (int i = 0; i < kBuildingN; ++i) {
            Rect row = RowRect(i);
            if (rowHot_[i]) p.Fill(row.x, row.y, row.w, row.h, RGB(1.f, 1.f, 1.f, 0.12f));
            else if (i & 1) p.Fill(row.x, row.y, row.w, row.h, RGB(0.06f, 0.07f, 0.09f, 0.30f));
            else p.Fill(row.x, row.y, row.w, row.h, RGB(0.04f, 0.05f, 0.07f, 0.18f));
            const BuildingDef& d = kBuildings[i];
            gfx::DrawTextOutlined(p, row.x + 24, row.y + 11, 24, d.name, RGB(1, 1, 1));
            // Only the resources a building actually costs: a row of "900 / 0 / 0" reads like broken data.
            if (d.costFood > 0)  DrawCost(p, row.x + 300, row.y + 12, d.costFood, cc[0]);
            if (d.costWood > 0)  DrawCost(p, row.x + 450, row.y + 12, d.costWood, cc[1]);
            if (d.costStone > 0) DrawCost(p, row.x + 600, row.y + 12, d.costStone, cc[2]);
            Rect b = BtnRect(i);
            const bool locked = AgeLocked(i);
            const bool noBuilder = !locked && !AlreadyHave(i) && BuildersUsed() >= cs::kBuilderCap;
            bool ok = CanBuy(i) && !noBuilder, hot = Hit(b);
            p.Bevel(b.x, b.y, b.w, b.h, !ok ? RGB(0.40f, 0.40f, 0.42f) : hot ? RGB(0.30f, 0.78f, 0.30f) : RGB(0.20f, 0.62f, 0.22f));
            gfx::DrawTextCentered(p, b.x + b.w / 2, b.y + 6, 20,
                locked ? ("AGE " + std::to_string(BuildingAgeRequired(i, 1)))
                       : (AlreadyHave(i) ? "BUILT" : (noBuilder ? ("BUSY " + std::to_string(BuildersUsed()) + "/" + std::to_string(cs::kBuilderCap)) : "BUILD")),
                ok ? RGB(1, 1, 1) : RGB(0.7f, 0.7f, 0.7f));
            if (save_.built[i] > 0) {
                // Right-aligned against the food column: at a fixed x it ran into long names
                // like "Watch Tower".
                const std::string cnt = "x" + std::to_string(save_.built[i]);
                gfx::DrawTextOutlined(p, row.x + 268 - p.TextWidth(cnt, 20), row.y + 11, 20, cnt, RGB(0.7f, 1.f, 0.7f));
            }
        }
    }

    Services* s_ = nullptr;
    float t_ = 0.f, mx_ = 0.f, my_ = 0.f;
    float res_[3] = {};
    SaveData save_;
    bool hasSave_ = false;
    std::string msg_;
    float msgT_ = 0.f;
    bool backHot_ = false;
    bool rowHot_[kBuildingN] = {};
    Rect backR_{ 24, 18, 70, 70 };
};

}

std::unique_ptr<IScene> CreateBuildScene() { return std::make_unique<BuildScene>(); }

}
