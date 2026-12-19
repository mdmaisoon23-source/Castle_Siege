#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <initializer_list>
#include <string>
#include <vector>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#include "../engine/Save.h"
#include "Raid.h"

namespace cs {
namespace {

using gfx::RGB;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
constexpr const char* kTroops = "ui/troops_packed.png";     // 7 cells of 128px
constexpr const char* kHeroes = "ui/heroes_packed.png";     // 6 columns x 4 rows of 128px (3 hero rows per civ)
constexpr const char* kAtlas  = "home/atlas_packed.png";     // 1280x640, 160px cells
// atlas cells (cx, cy, x0, y0, x1, y1) for the little resource / trophy icons
struct Ic { int cx, cy, x0, y0, x1, y1; };
constexpr Ic kFood{ 160, 480, 22, 13, 136, 150 }, kWood{ 320, 480, 5, 5, 155, 148 }, kStone{ 480, 480, 5, 19, 155, 148 }, kCrown{ 800, 480, 7, 17, 151, 143 };

struct Entry {
    bool defense = false, good = false;
    int raidIdx = -1;                 // index into SaveData::raids, for watching a past raid back
    int raiderIdx = 0;                // which name in the raider table hit this castle
    long long when = 0;               // when it happened (seeds the revenge match)
    std::string title, who; int trophies = 0, percent = 0, stars = 0, delta = 0, hero = 3;
    int troops[6] = {}; int loot[4] = {}; float fill[4] = {}; std::string ago;
};

// No invented history: the Defense Log shows only raids that really happened to this castle.
// (Earlier builds fell back to three sample rows here, which told a brand-new player that
// strangers had already looted 50k food - wrong, and confusing on the first day.)

static std::string Ago(long long when) {
    long long d = std::max(0LL, (long long)std::time(nullptr) - when);
    char b[32];
    if (d < 60) std::snprintf(b, sizeof b, "%llds ago", d);
    else if (d < 3600) std::snprintf(b, sizeof b, "%lldm%02llds ago", d / 60, d % 60);
    else if (d < 86400) std::snprintf(b, sizeof b, "%lldh%02lldm ago", d / 3600, (d / 60) % 60);
    else std::snprintf(b, sizeof b, "%lldd %lldh ago", d / 86400, (d / 3600) % 24);
    return b;
}

class BattleLogScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        s.audio->PlayMusic({ "Battle Chests", std::string(CivName(Game().hero)) + " - Keep" }, true);
        if (const char* tb = std::getenv("CS_TEST_LOGTAB")) tab_ = std::atoi(tb) ? 1 : 0;      // dev: open the attack log
        if (const char* sc = std::getenv("CS_TEST_LOGSCROLL")) scroll_ = (float)std::atof(sc);  // dev: photograph lower rows
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt; toastT_ = std::max(0.f, toastT_ - dt);
        mx_ = in.mouseX; my_ = in.mouseY;
        tabHot_[0] = Hit(TabRect(0)); tabHot_[1] = Hit(TabRect(1));
        closeHot_ = Hit(CloseRect());
        // drag to scroll the list
        if (in.mousePressed && my_ > 170) { dragging_ = true; dragY_ = my_; dragMoved_ = 0; }
        if (dragging_ && in.mouseDown) {
            float d = my_ - dragY_; dragY_ = my_; dragMoved_ += std::fabs(d);
            scroll_ = std::clamp(scroll_ + d, -MaxScroll(), 0.f);
        }
        // action buttons on each row
        actHot_ = -1; watchHot_ = -1;
        std::vector<Entry> rows = Rows();
        for (int r = 0; r < (int)rows.size(); ++r) {
            if (my_ <= 170) continue;
            if (Hit(ActRect(r))) actHot_ = r;
            else if (rows[r].raidIdx >= 0 && Hit(WatchRect(r))) watchHot_ = r;
        }
        if (in.mouseReleased) {
            bool wasDrag = dragging_ && dragMoved_ > 8.f;
            dragging_ = false;
            if (closeHot_) { s_->changeScene(CreateHomeScene()); return; }
            for (int i = 0; i < 2; ++i) if (tabHot_[i]) { tab_ = i; scroll_ = 0; return; }
            if (!wasDrag && watchHot_ >= 0) {              // watch that raid back, exactly as it happened
                Game().replayRaid = rows[watchHot_].raidIdx;
                s_->changeScene(CreateHomeScene());
                return;
            }
            if (!wasDrag && actHot_ >= 0) {
                const Entry& e = rows[actHot_];
                if (e.defense) {                                            // revenge: raid the player who hit you
                    cs::RollRaidOpponent(cs::RaiderName(e.raiderIdx), (unsigned)(e.when ^ (e.when >> 32)));
                    s_->changeScene(CreateHeroSelectScene());
                }
                else {   // "Fight again": a new battle with the same hero, so it goes through hero select
                         // like every other battle instead of dropping straight into a live fight.
                    Game().hero = e.hero;
                    s_->changeScene(CreateHeroSelectScene());
                }
            }
        }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        atlasOk_ = s_->assets->TextureSize(kAtlas).x > 0;  atlas_ = s_->assets->LoadTexture(kAtlas);
        troopsOk_ = s_->assets->TextureSize(kTroops).x > 0; troops_ = s_->assets->LoadTexture(kTroops);
        heroOk_ = s_->assets->TextureSize(kHeroes).x > 0; heroTex_ = s_->assets->LoadTexture(kHeroes);

        // dim starry backdrop
        p.VGrad(0, 0, kCanvasW, kCanvasH, RGB(0.04f, 0.06f, 0.12f), RGB(0.10f, 0.14f, 0.24f));
        for (int i = 0; i < 40; ++i)
            p.Disc(gfx::Hash01(i * 3) * kCanvasW, gfx::Hash01(i * 3 + 1) * kCanvasH, 1.2f + 1.5f * gfx::Hash01(i), RGB(1, 1, 1, 0.25f));
        p.Fill(150, 0, 980, kCanvasH, RGB(0.08f, 0.10f, 0.18f, 0.85f));

        // records
        std::vector<Entry> rows = Rows();
        if (rows.empty()) gfx::DrawTextCentered(p, 640, 360, 28, tab_ == 1 ? "No battles yet - go fight!" : "No raids yet - nobody has attacked your castle", RGB(1, 1, 1));
        for (int r = 0; r < (int)rows.size(); ++r) DrawEntry(p, rows[r], RowY(r), r);
        if (MaxScroll() > 0.f) {                       // the list scrolls by drag; say so, on its own strip
            const char* hint = "drag the list to scroll";
            float hw = p.TextWidth(hint, 19) + 36;
            p.Fill(640 - hw / 2, kCanvasH - 40, hw, 32, RGB(0.05f, 0.06f, 0.10f, 0.82f));
            gfx::DrawTextCentered(p, 640, kCanvasH - 34, 19, hint, RGB(1, 1, 1, 0.85f));
        }

        // header strip + stone tabs (drawn on top so the list scrolls under them)
        p.Fill(150, 0, 980, 172, RGB(0.08f, 0.10f, 0.18f));
        static const char* names[2] = { "Defense Log", "Attack Log" };   // the blank third tab was a stub
        for (int i = 0; i < 2; ++i) {
            Rect r = TabRect(i); bool sel = (i == tab_);
            float k = tabHot_[i] ? 1.04f : 1.f;
            float w = r.w * k, h = r.h * k, x = r.x - (w - r.w) / 2, y = r.y - (h - r.h) / 2;
            if (sel) p.Bevel(x - 7, y - 7, w + 14, h + 14, RGB(1.f, 0.72f, 0.12f));
            p.Bevel(x, y, w, h, RGB(0.70f, 0.71f, 0.75f));
            gfx::DrawTextCentered(p, x + w / 2, y + h / 2 - 14, 26, names[i], RGB(1, 1, 1));
        }
        // close
        Rect c = CloseRect(); float ck = closeHot_ ? 1.08f : 1.f;
        p.Bevel(c.x - 6, c.y - 6, c.w + 12, c.h + 12, RGB(0.66f, 0.67f, 0.72f));
        float cx = c.x + c.w / 2, cy = c.y + c.h / 2;
        p.RotRect(cx, cy, 14, 56 * ck, 0.785f, RGB(0.85f, 0.10f, 0.08f)); p.RotRect(cx, cy, 14, 56 * ck, -0.785f, RGB(0.85f, 0.10f, 0.08f));

        if (toastT_ > 0) {
            float a = std::min(1.f, toastT_), w = p.TextWidth(toast_, 24) + 40;
            p.Fill(640 - w / 2, 640, w, 44, RGB(0.05f, 0.06f, 0.1f, 0.8f * a));
            gfx::DrawTextCentered(p, 640, 648, 24, toast_, RGB(1, 0.95f, 0.75f, a));
        }
    }

private:
    static constexpr float kRowH = 212.f;
    float RowY(int r) const { return 184.f + r * kRowH + scroll_; }
    // The Defense Log reads the raids that actually happened to this castle (game/Raid.h).
    static std::vector<Entry> RaidRows() {
        std::vector<Entry> v;
        cs::SaveData save;
        if (!cs::LoadGame(save) || !save.exists || save.raids.empty()) return v;
        int maxLoot = 1;
        for (const cs::SavedRaid& r : save.raids)
            for (int i = 0; i < 3; ++i) maxLoot = std::max(maxLoot, r.lost[i]);
        for (int ri = 0; ri < (int)save.raids.size(); ++ri) {
            const cs::SavedRaid& r = save.raids[ri];          // already newest first
            Entry e; e.defense = true; e.good = r.held != 0;
            e.raidIdx = r.seed ? ri : -1;                     // only raids with a recorded fight can be watched
            e.raiderIdx = r.attacker; e.when = r.when;
            e.title = r.held ? "Your defense held!" : "Your defense lost!";
            e.who = cs::RaiderName(r.attacker);
            e.percent = r.percent; e.stars = r.stars; e.ago = Ago(r.when);
            for (int k = 0; k < 6; ++k) e.troops[k] = r.army[k];
            for (int k = 0; k < 3; ++k) { e.loot[k] = r.lost[k]; e.fill[k] = (float)r.lost[k] / (float)maxLoot; }
            e.loot[3] = r.gold; e.fill[3] = (float)r.gold / (float)maxLoot;
            v.push_back(e);
        }
        return v;
    }

    std::vector<Entry> Rows() const {
        if (tab_ == 0) {
            return RaidRows();        // only real raids - no invented history for a new player
        }
        std::vector<Entry> v;
        const auto& h = BattleHistory();
        for (int i = (int)h.size() - 1; i >= 0; --i) {                 // newest first
            const BattleRecord& r = h[i]; Entry e;
            e.defense = false; e.good = r.win; e.title = r.win ? "Victory!" : "Defeat!"; e.who = r.who; e.trophies = r.trophies;
            e.percent = r.percent; e.stars = r.stars; e.delta = r.delta; e.hero = r.hero; e.ago = Ago(r.when);
            for (int k = 0; k < 6; ++k) e.troops[k] = r.troops[k];
            for (int k = 0; k < 4; ++k) { e.loot[k] = r.loot[k]; e.fill[k] = r.fill[k]; }
            v.push_back(e);
        }
        return v;
    }
    float MaxScroll() const { return std::max(0.f, (float)Rows().size() * kRowH - (kCanvasH - 184.f) + 10.f); }
    Rect TabRect(int i) const {
        static const float xs[2] = { 200.f, 470.f };
        return { xs[i], 40.f, 250.f, 100.f };
    }
    Rect CloseRect() const { return { 1012.f, 44.f, 84.f, 92.f }; }
    Rect ActRect(int r) const { return { 990.f, RowY(r) + 40, 108.f, 52.f }; }
    Rect WatchRect(int r) const { return { 990.f, RowY(r) + 100, 108.f, 46.f }; }

    bool Hit(const Rect& r) const { return mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h; }
    void Toast(const std::string& s) { toast_ = s; toastT_ = 2.2f; }

    void Icon(const Ic& d, float cx, float cy, float size) {
        if (!atlasOk_) return;
        float bw = (float)(d.x1 - d.x0), bh = (float)(d.y1 - d.y0), k = size / std::max(bw, bh);
        float x = cx - ((d.x0 + d.x1) * 0.5f) * k, y = cy - ((d.y0 + d.y1) * 0.5f) * k;
        Rect uv{ d.cx / 1280.f, d.cy / 640.f, 160.f / 1280.f, 160.f / 640.f };
        s_->render->DrawSprite(atlas_, { x + s_->uiShift, y, 160.f * k, 160.f * k }, uv, RGB(1, 1, 1));
    }

    void Bar(gfx::Painter& p, float x, float y, float w, float frac, Color a, Color b, const std::string& txt) {
        p.Fill(x - 2, y - 2, w + 4, 30, RGB(0.18f, 0.12f, 0.08f));
        p.Fill(x, y, w, 26, RGB(0.62f, 0.62f, 0.66f));
        p.VGrad(x, y, w * std::clamp(frac, 0.f, 1.f), 26, a, b);
        p.Fill(x, y, w, 8, RGB(1, 1, 1, 0.14f));
        gfx::DrawText(p, x + 8, y + 3, 19, txt, RGB(1, 1, 1));
    }

    void DrawEntry(gfx::Painter& p, const Entry& e, float y, int row) {
        if (y > kCanvasH || y + kRowH < 150) return;
        const float x = 170.f, w = 940.f, h = kRowH - 10.f;
        // card
        p.Fill(x + 4, y + 6, w, h, RGB(0, 0, 0, 0.35f));
        p.VGrad(x, y, w, h, RGB(0.97f, 0.97f, 0.98f), RGB(0.80f, 0.81f, 0.85f));
        p.VGrad(x, y, 250, h, e.good ? RGB(0.62f, 0.86f, 0.55f, 0.55f) : RGB(1.f, 0.62f, 0.45f, 0.55f), RGB(1, 1, 1, 0.f));
        // headline
        gfx::DrawTextOutlined(p, x + 22, y + 14, 22, e.title, e.good ? RGB(0.55f, 0.95f, 0.35f) : RGB(1.f, 0.55f, 0.15f));
        // percent + stars + trophy change
        gfx::DrawTextOutlined(p, x + 50, y + 54, 56, std::to_string(e.percent) + "%", RGB(1, 1, 1));
        for (int s = 0; s < 3; ++s) p.Star(x + 62 + s * 52.f, y + 134, 24, s < e.stars ? RGB(1.f, 0.82f, 0.12f) : RGB(0.75f, 0.75f, 0.78f));
        const bool showTrophies = !(e.defense && e.trophies == 0 && e.delta == 0);
        if (showTrophies) {
            Icon(kCrown, x + 56, y + 170, 36);
            gfx::DrawTextOutlined(p, x + 84, y + 154, 32, (e.delta > 0 ? "+" : "") + std::to_string(e.delta), RGB(1, 1, 1));
        }
        // opponent (green platform badge + name) and trophies
        // opponent badge: the raider's hero portrait in a metal frame. A flat tile of any colour reads as a
        // missing texture, so this shows the actual hero art the raid was fought with.
        {
            const float bs = 34.f, bx = x + 288, by = y + 8;
            p.Fill(bx - 2, by - 2, bs + 4, bs + 4, RGB(0.10f, 0.10f, 0.13f));
            p.Fill(bx, by, bs, bs, RGB(0.52f, 0.48f, 0.40f));
            int hi = e.hero < 0 || e.hero > 17 ? 3 : e.hero;
            if (heroOk_) {
                Rect uv{ (hi / 3) * 128.f / 768.f, (hi % 3) * 128.f / 512.f, 128.f / 768.f, 128.f / 512.f };
                s_->render->DrawSprite(heroTex_, { bx + 2 + s_->uiShift, by + 2, bs - 4, bs - 4 }, uv, RGB(1, 1, 1));
            }
        }
        gfx::DrawTextOutlined(p, x + 328, y + 14, 22, e.who, RGB(1, 1, 1));
        if (showTrophies) {
            std::string tr = gfx::FmtInt(e.trophies);
            gfx::DrawTextOutlined(p, x + 668 - p.TextWidth(tr, 24), y + 12, 24, tr, RGB(1, 1, 1));
            Icon(kCrown, x + 692, y + 28, 36);
        }
        // time
        gfx::DrawTextOutlined(p, x + w - 22 - p.TextWidth(e.ago, 20), y + 14, 20, e.ago, RGB(1, 1, 1));
        // troops used
        for (int i = 0; i < 6; ++i) {
            float cx = x + 322 + i * 66.f, cy = y + 84;
            if (troopsOk_) s_->render->DrawSprite(troops_, { cx + s_->uiShift - 30, cy - 30, 60, 60 }, { i * 128.f / 1152.f, 0.f, 128.f / 1152.f, 1.f }, RGB(1, 1, 1));
            gfx::DrawTextOutlined(p, cx + 10, cy - 38, 18, "x" + std::to_string(e.troops[i]), RGB(1, 1, 1));
        }
        // loot
        Icon(kFood, x + 296, y + 134, 36);   Bar(p, x + 330, y + 120, 200, e.fill[0], RGB(0.92f, 0.22f, 0.20f), RGB(0.65f, 0.08f, 0.08f), gfx::FmtInt(e.loot[0]));
        Icon(kWood, x + 580, y + 134, 36);   Bar(p, x + 610, y + 120, 200, e.fill[1], RGB(1.f, 0.66f, 0.15f), RGB(0.85f, 0.42f, 0.04f), gfx::FmtInt(e.loot[1]));
        Icon(kStone, x + 296, y + 176, 36);  Bar(p, x + 330, y + 162, 200, e.fill[2], RGB(0.35f, 0.65f, 1.f), RGB(0.12f, 0.35f, 0.80f), gfx::FmtInt(e.loot[2]));
        // Gold, drawn the way gold is drawn everywhere else (a yellow diamond, shop and University
        // headers included). It used to be a purple slab here, so the fourth chip read as a mystery currency.
        p.Diamond(x + 582, y + 176, 26, 26, RGB(1.f, 0.82f, 0.25f));
        Bar(p, x + 610, y + 162, 200, e.fill[3], RGB(1.f, 0.85f, 0.32f), RGB(0.80f, 0.58f, 0.10f), gfx::FmtInt(e.loot[3]));
        // revenge / fight-again button
        Rect a = ActRect(row); bool hot = (actHot_ == row);
        float k = hot ? 1.07f : 1.f, bw = a.w * k, bh = a.h * k, bx = a.x - (bw - a.w) / 2, by = a.y - (bh - a.h) / 2;
        p.Bevel(bx, by, bw, bh, hot ? RGB(0.80f, 0.82f, 0.87f) : RGB(0.68f, 0.70f, 0.76f));
        // "Replay" promised a re-run and delivered a fresh fight against a new opponent; it is "Fight again".
        gfx::DrawTextCentered(p, bx + bw / 2, by + bh / 2 - (e.defense ? 12.f : 10.f), e.defense ? 22.f : 17.f,
                              e.defense ? "Revenge" : "Fight again", RGB(1, 0.9f, 0.4f));
        if (e.defense && e.raidIdx >= 0) {                 // watch this raid back
            Rect w = WatchRect(row); bool wh = (watchHot_ == row);
            float wk = wh ? 1.05f : 1.f;
            p.Bevel(w.x - (w.w * (wk - 1)) / 2, w.y - (w.h * (wk - 1)) / 2, w.w * wk, w.h * wk, wh ? RGB(0.60f, 0.78f, 0.92f) : RGB(0.46f, 0.60f, 0.74f));
            gfx::DrawTextCentered(p, w.x + w.w / 2, w.y + w.h / 2 - 11, 20, "Watch", RGB(0.05f, 0.08f, 0.12f));
        }
    }

    Services* s_ = nullptr;
    float t_ = 0, mx_ = 0, my_ = 0, toastT_ = 0, scroll_ = 0, dragY_ = 0, dragMoved_ = 0;
    std::string toast_;
    int tab_ = 0, actHot_ = -1, watchHot_ = -1;
    bool tabHot_[2] = {}, closeHot_ = false, dragging_ = false, atlasOk_ = false, troopsOk_ = false, heroOk_ = false;
    TextureHandle atlas_ = 0, troops_ = 0, heroTex_ = 0;
};

} // namespace

// ---- history, kept in battlelog.txt next to the game so it survives restarts
static std::vector<BattleRecord>& Hist() { static std::vector<BattleRecord> v; return v; }
static bool g_loaded = false;
static const char* kLogFile = "battlelog.txt";
static void LoadHist() {
    if (g_loaded) return; g_loaded = true;
    FILE* f = std::fopen(kLogFile, "r"); if (!f) return;
    char who[64];
    for (;;) {
        BattleRecord r; int win;
        int n = std::fscanf(f, "%d %d %d %d %d %d %lld %63s %d %d %d %d %d %d %d %d %d %d %f %f %f %f", &win, &r.percent, &r.stars, &r.delta, &r.trophies, &r.hero, &r.when, who,
                            &r.troops[0], &r.troops[1], &r.troops[2], &r.troops[3], &r.troops[4], &r.troops[5], &r.loot[0], &r.loot[1], &r.loot[2], &r.loot[3],
                            &r.fill[0], &r.fill[1], &r.fill[2], &r.fill[3]);
        if (n != 22) break;
        r.win = win != 0; r.who = who; Hist().push_back(r);
    }
    std::fclose(f);
}
static void SaveHist() {
    FILE* f = std::fopen(kLogFile, "w"); if (!f) return;
    for (const auto& r : Hist())
        std::fprintf(f, "%d %d %d %d %d %d %lld %s %d %d %d %d %d %d %d %d %d %d %f %f %f %f\n", r.win ? 1 : 0, r.percent, r.stars, r.delta, r.trophies, r.hero, r.when, r.who.c_str(),
                     r.troops[0], r.troops[1], r.troops[2], r.troops[3], r.troops[4], r.troops[5], r.loot[0], r.loot[1], r.loot[2], r.loot[3],
                     r.fill[0], r.fill[1], r.fill[2], r.fill[3]);
    std::fclose(f);
}
void RecordBattle(const BattleRecord& r) { LoadHist(); Hist().push_back(r); if (Hist().size() > 30) Hist().erase(Hist().begin()); SaveHist(); }
const std::vector<BattleRecord>& BattleHistory() { LoadHist(); return Hist(); }

std::unique_ptr<IScene> CreateBattleLogScene() { return std::make_unique<BattleLogScene>(); }

} // namespace cs
