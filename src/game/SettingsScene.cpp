// Settings: music and sound volume plus the window mode, reachable from the title screen.
// The values live in save/settings.txt so they survive a restart, and every change applies
// immediately - you hear the music drop while you drag the bar down.
#include <algorithm>
#include "Version.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"
#ifdef __ANDROID__
#include "../platform/AndroidSave.h"
#endif

namespace cs {
namespace {

using gfx::RGB;

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;
constexpr const char* kFile = "save/settings.txt";

GameSettings g_set;
bool g_loaded = false;
int g_returnTo = 0;      // 0 = title, 1 = castle

float Clamp01(float v) { return std::clamp(v, 0.f, 1.f); }

class SettingsScene final : public IScene {
public:
    void OnEnter(Services& s) override {
        s_ = &s;
        LoadSettings();
        s.audio->PlayMusic({ std::string(CivName(Game().hero)) + " - Build 1" }, true);
        ApplySettings(s.audio);
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;
        mx_ = in.mouseX; my_ = in.mouseY;
        const GameSettings& g = Settings();
        // hover state for every hit target
        musicDown_ = Hit(MusicDownRect()); musicUp_ = Hit(MusicUpRect());
        sfxDown_ = Hit(SfxDownRect());     sfxUp_ = Hit(SfxUpRect());
        window_ = Hit(WindowRect());       backHot_ = Hit(backR_);
#ifdef __ANDROID__
        exportHot_ = Hit(ExportRect());    importHot_ = Hit(ImportRect());
#endif
#ifdef __ANDROID__
        if (msgT_ > 0) msgT_ -= dt;
#endif
        if (!in.mouseReleased) return;
        if (backHot_) {
            SaveSettings();
            s_->changeScene(g_returnTo == 1 ? CreateHomeScene() : CreateTitleScene());
            return;
        }
        if (musicDown_ || musicUp_) {
            Settings().music = Clamp01(g.music + (musicUp_ ? 0.1f : -0.1f));
            s_->audio->PlayEvent("ui/click");
            ApplySettings(s_->audio); SaveSettings(); return;
        }
        if (sfxDown_ || sfxUp_) {
            Settings().sfx = Clamp01(g.sfx + (sfxUp_ ? 0.1f : -0.1f));
            s_->audio->PlayEvent("ui/click");
            ApplySettings(s_->audio); SaveSettings(); return;
        }
#ifdef __ANDROID__
        // On a phone the window is always fullscreen, so those two buttons are the save file instead:
        // export a copy to Downloads (so it can be sent anywhere) and import one back.
        if (exportHot_) { s_->audio->PlayEvent("ui/click"); msg_ = cs::android::CallString("exportSave"); msgT_ = 8.f; return; }
        if (importHot_) { s_->audio->PlayEvent("ui/click"); msg_ = "Choose a save file..."; msgT_ = 8.f; cs::android::ImportSave(); return; }
#else
        if (window_) {
            Settings().fullscreen = !g.fullscreen;
            s_->audio->PlayEvent("ui/click");
            ApplySettings(s_->audio); SaveSettings(); return;
        }
#endif
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        // same grass as the rest of the game so the screen belongs
        p.VGrad(0, 0, kCanvasW, kCanvasH, RGB(0.40f, 0.70f, 0.24f), RGB(0.52f, 0.80f, 0.30f));
        for (int i = 0; i < 200; ++i) {
            float x = gfx::Hash01(i * 3) * kCanvasW, y = gfx::Hash01(i * 3 + 1) * kCanvasH;
            float sway = std::sin(t_ * 1.6f + i) * 1.5f;
            Color c = (i & 1) ? RGB(0.30f, 0.56f, 0.16f, 0.65f) : RGB(0.62f, 0.85f, 0.38f, 0.6f);
            p.Tri({ x - 3, y }, { x + 3, y }, { x + sway, y - 7 }, c);
        }
        p.Fill(0, 0, kCanvasW, 96, RGB(0.05f, 0.07f, 0.10f, 0.35f));
        StoneButton(p, backR_, backHot_);
        {
            const float bx = backR_.x + backR_.w / 2, by = backR_.y + backR_.h / 2;
            p.Tri({ bx - 24, by }, { bx + 2, by - 22 }, { bx + 2, by + 22 }, RGB(0.15f, 0.55f, 0.15f));
            p.Quad({ bx, by - 9 }, { bx + 22, by - 9 }, { bx + 22, by + 9 }, { bx, by + 9 }, RGB(0.2f, 0.72f, 0.2f));
        }
        gfx::DrawTextCentered(p, 640, 26, 38, "SETTINGS", RGB(1, 1, 1));

        const GameSettings& g = Settings();
        p.Bevel(320, 150, 640, 430, RGB(0.52f, 0.48f, 0.42f));
        p.Fill(334, 164, 612, 402, RGB(0.14f, 0.12f, 0.10f));

        VolumeRow(p, "MUSIC", g.music, 210, MusicDownRect(), MusicUpRect(), musicDown_, musicUp_);
        VolumeRow(p, "SOUND", g.sfx, 330, SfxDownRect(), SfxUpRect(), sfxDown_, sfxUp_);

#ifdef __ANDROID__
        // Save file: export a copy the player can send anywhere, and import one back.
        // labelled and on the same grid as the volume rows: without the label the two buttons were
        // the only unlabelled controls on the screen and read as a mystery pair
        gfx::DrawTextOutlined(p, 360, 464, 26, "SAVE", RGB(1, 1, 1));
        for (int i = 0; i < 2; ++i) {
            Rect r = i == 0 ? ExportRect() : ImportRect();
            bool hot = i == 0 ? exportHot_ : importHot_;
            p.Bevel(r.x, r.y, r.w, r.h, hot ? RGB(0.34f, 0.80f, 0.34f) : RGB(0.34f, 0.46f, 0.60f));
            gfx::DrawTextCentered(p, r.x + r.w / 2, r.y + 14, 24, i == 0 ? "EXPORT SAVE" : "IMPORT SAVE", RGB(1, 1, 1));
        }
#else
        // on the same grid as the two volume rows: label column 360, control column 500, rows 120 apart
        gfx::DrawTextOutlined(p, 360, 464, 26, "WINDOW", RGB(1, 1, 1));
        Rect w = WindowRect();
        p.Bevel(w.x, w.y, w.w, w.h, window_ ? RGB(0.30f, 0.78f, 0.30f) : RGB(0.34f, 0.40f, 0.60f));
        gfx::DrawTextCentered(p, w.x + w.w / 2, w.y + 14, 24, g.fullscreen ? "FULLSCREEN" : "WINDOWED", RGB(1, 1, 1));
#endif

#ifdef __ANDROID__
        if (msgT_ > 0 && !msg_.empty()) {
            float a = std::min(1.f, msgT_);
            float fs = 20.f;                                  // shrink to fit rather than run off the screen
            while (fs > 12.f && p.TextWidth(msg_, (int)fs) > 900.f) fs -= 1.f;
            float mw = p.TextWidth(msg_, (int)fs) + 32;
            p.Fill(640 - mw / 2, 500, mw, 36, RGB(0.05f, 0.06f, 0.1f, 0.75f * a));
            gfx::DrawTextCentered(p, 640, 507, (int)fs, msg_, RGB(1, 0.95f, 0.75f, a));
        } else
            gfx::DrawTextCentered(p, 640, 520, 18, "Pinch to zoom, drag to pan the village", RGB(0.85f, 0.88f, 0.8f));
        gfx::DrawTextCentered(p, 640, 546, 15, cs::kGameVersion, RGB(0.62f, 0.66f, 0.72f));
#else
        gfx::DrawTextCentered(p, 640, 530, 18, "F11 switches fullscreen at any time", RGB(0.85f, 0.88f, 0.8f));
        gfx::DrawTextCentered(p, 640, 554, 15, cs::kGameVersion, RGB(0.62f, 0.66f, 0.72f));
#endif
        gfx::DrawTextCentered(p, 640, 620, 20, "Changes are saved as you make them", RGB(0.9f, 0.88f, 0.8f));
    }

private:
    static Rect backR_;
    static Rect MusicDownRect() { return { 500, 226, 56, 52 }; }
    static Rect MusicUpRect()   { return { 858, 226, 56, 52 }; }
    static Rect SfxDownRect()   { return { 500, 346, 56, 52 }; }
    static Rect SfxUpRect()     { return { 858, 346, 56, 52 }; }
    static Rect WindowRect()    { return { 500, 450, 414, 52 }; }
#ifdef __ANDROID__
    static Rect ExportRect()    { return { 500, 450, 200, 52 }; }
    static Rect ImportRect()    { return { 714, 450, 200, 52 }; }
#endif

    bool Hit(const Rect& r) const { return mx_ >= r.x && mx_ <= r.x + r.w && my_ >= r.y && my_ <= r.y + r.h; }

    void StoneButton(gfx::Painter& p, const Rect& r, bool hot) {
        float k = hot ? 1.06f : 1.0f;
        float w = r.w * k, h = r.h * k, x = r.x - (w - r.w) / 2, y = r.y - (h - r.h) / 2;
        p.Ellipse(x + w / 2 + 3, y + h + 1, w * 0.55f, 8, RGB(0, 0, 0, 0.3f), 14);
        p.Bevel(x, y, w, h, hot ? RGB(0.78f, 0.80f, 0.85f) : RGB(0.64f, 0.66f, 0.72f));
    }

    void VolumeRow(gfx::Painter& p, const char* label, float v, float y, Rect minus, Rect plus, bool mHot, bool pHot) {
        gfx::DrawTextOutlined(p, 360, y + 14, 26, label, RGB(1, 1, 1));
        StoneButton(p, minus, mHot);
        StoneButton(p, plus, pHot);
        // the hyphen glyph sits small and low next to a 30px plus, so the minus is a bar
        p.Fill(minus.x + minus.w / 2 - 9, minus.y + minus.h / 2 - 2, 18, 4, RGB(1, 1, 1));
        gfx::DrawTextCentered(p, plus.x + plus.w / 2, plus.y + 12, 30, "+", RGB(1, 1, 1));
        // ten blocks, filled to the current volume
        const float bx = 574, bw = 200, step = bw / 10.f;
        const int lit = (int)std::lround(v * 10.f);
        for (int i = 0; i < 10; ++i) {
            const bool on = i < lit;
            p.Fill(bx + i * step + 2, y + 12, step - 4, 28,
                   on ? RGB(0.35f, 0.80f, 0.35f) : RGB(0.24f, 0.26f, 0.30f));
        }
        gfx::DrawTextOutlined(p, 786, y + 14, 22, std::to_string(lit * 10) + "%", RGB(1.f, 0.95f, 0.7f));
    }

    Services* s_ = nullptr;
    float t_ = 0.f, mx_ = 0.f, my_ = 0.f;
    bool musicDown_ = false, musicUp_ = false, sfxDown_ = false, sfxUp_ = false, window_ = false, backHot_ = false;
#ifdef __ANDROID__
    bool exportHot_ = false, importHot_ = false;
    std::string msg_; float msgT_ = 0.f;
#endif
};

Rect SettingsScene::backR_{ 24, 18, 70, 70 };

} // namespace

GameSettings& Settings() { return g_set; }
void SetSettingsReturn(int which) { g_returnTo = which; }

void LoadSettings() {
    if (g_loaded) return;
    g_loaded = true;
    if (FILE* f = std::fopen(kFile, "r")) {
        char key[32];
        float v;
        while (std::fscanf(f, "%31s %f", key, &v) == 2) {
            const std::string k(key);
            if (k == "music") g_set.music = Clamp01(v);
            else if (k == "sfx") g_set.sfx = Clamp01(v);
            else if (k == "fullscreen") g_set.fullscreen = v > 0.5f;
        }
        std::fclose(f);
    }
}

void SaveSettings() {
    std::error_code ec;                      // a fresh install has no save/ directory yet
    std::filesystem::create_directories("save", ec);
    if (FILE* f = std::fopen(kFile, "w")) {
        std::fprintf(f, "music %.3f\nsfx %.3f\nfullscreen %d\n", g_set.music, g_set.sfx, g_set.fullscreen ? 1 : 0);
        std::fclose(f);
    }
}

void ApplySettings(IAudio* audio) {
    LoadSettings();
    if (audio) audio->SetVolume(g_set.music, g_set.sfx);
    RequestFullscreen(g_set.fullscreen);
}

std::unique_ptr<IScene> CreateSettingsScene() { return std::make_unique<SettingsScene>(); }

} // namespace cs
