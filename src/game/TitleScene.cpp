#include <algorithm>
#include <cmath>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"

namespace cs {
namespace {

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;

class TitleScene final : public IScene {
public:
    bool IsTitleScreen() const override { return true; }
    void OnEnter(Services& s) override {
        s_ = &s;
        s.audio->LoadBankAsync("Title.bank");
        s.audio->PlayMusic({ "Britons - Intro", "Britons - Keep" }, true);
    }

    void Update(float dt, const InputState& in) override {
        t_ += dt;

        if (!musicStarted_ && s_->audio->IsBankLoaded("Title.bank")) {
            s_->audio->PlayEvent("event:/Music/Title");
            musicStarted_ = true;
        }

        playRect_ = { 540, 610, 200, 70 };
        gearRect_ = { kCanvasW - 96, 24, 72, 72 };
        gearHot_ = in.mouseX >= gearRect_.x && in.mouseX <= gearRect_.x + gearRect_.w &&
                   in.mouseY >= gearRect_.y && in.mouseY <= gearRect_.y + gearRect_.h;
        if (gearHot_ && in.mouseReleased) { SetSettingsReturn(0); s_->changeScene(CreateSettingsScene()); return; }
        playHot_ = in.mouseX >= playRect_.x && in.mouseX <= playRect_.x + playRect_.w &&
                   in.mouseY >= playRect_.y && in.mouseY <= playRect_.y + playRect_.h;
        if (playHot_ && in.mouseReleased) OnPlayPressed();
    }

    void Render() override {
        auto& r = *s_->render;
        const Rect full{0, 0, 1, 1};
        gfx::Painter p = gfx::MakePainter(*s_);

        // ---- Background: one full-scene image scaled to COVER the window. Deliberately
        // still: the title screen does not follow the mouse.
        {
            TextureHandle tex = s_->assets->LoadTexture(kBg);
            bool placeholder = tex == s_->assets->White();
            Vec2 sz = s_->assets->TextureSize(kBg);
            float iw = sz.x > 0 ? sz.x : kCanvasW;
            float ih = sz.y > 0 ? sz.y : kCanvasH;
            // Cover the real canvas, not the 1280-wide design space: on a phone wider than 16:9 the
            // design space is only part of the screen, and sizing to it left a bare strip down one side.
            const Vec2 cv = s_->render->CanvasSize();
            float scale = std::max(cv.x / iw, cv.y / ih) * 1.04f;
            float w = iw * scale, h = ih * scale;
            float x = (cv.x - w) * 0.5f;
            float y = (cv.y - h) * 0.5f;
            r.DrawSprite(tex, { x, y, w, h }, full,
                         placeholder ? Color{0.35f, 0.45f, 0.55f, 1} : Color{1, 1, 1, 1});
        }

        // ---- PLAY button: a gold plate in a bronze frame, with a slow breath so it reads as the one
        // thing to press. The hit rect stays playRect_; the plate is drawn a little larger than it.
        {
            const float breath = 1.f + 0.012f * std::sin(t_ * 2.2f);
            const float k = (playHot_ ? 1.06f : 1.f) * breath;
            const float w = playRect_.w * k, h = playRect_.h * k;
            const Rect d{ playRect_.x + (playRect_.w - w) * 0.5f, playRect_.y + (playRect_.h - h) * 0.5f, w, h };
            p.Ellipse(d.x + d.w * 0.5f, d.y + d.h + 12.f, d.w * 0.54f, 13.f, gfx::RGB(0, 0, 0, 0.32f), 16);
            p.Bevel(d.x - 7, d.y - 7, d.w + 14, d.h + 14, gfx::RGB(0.46f, 0.32f, 0.13f));      // bronze frame
            const Color top = playHot_ ? gfx::RGB(1.f, 0.95f, 0.62f) : gfx::RGB(1.f, 0.89f, 0.46f);
            const Color bot = playHot_ ? gfx::RGB(0.94f, 0.66f, 0.16f) : gfx::RGB(0.83f, 0.55f, 0.10f);
            p.VGrad(d.x, d.y, d.w, d.h, top, bot);
            p.Fill(d.x, d.y, d.w, d.h * 0.38f, gfx::RGB(1, 1, 1, 0.22f));                      // gloss
            p.Fill(d.x + 3, d.y + 3, d.w - 6, 2, gfx::RGB(1, 0.98f, 0.80f, 0.85f));            // top glint
            p.Fill(d.x, d.y + d.h - 4, d.w, 4, gfx::RGB(0.44f, 0.25f, 0.04f, 0.7f));           // lower lip
            gfx::DrawTextCentered(p, d.x + d.w * 0.5f, d.y + d.h * 0.5f - 16.f, 42, "PLAY",
                                  gfx::RGB(0.24f, 0.13f, 0.02f));
        }

        // ---- settings gear, top right: music / sound volume and the window mode
        {
            const Rect g = gearRect_;
            p.Fill(g.x - 3, g.y - 3, g.w + 6, g.h + 6, gfx::RGB(0.06f, 0.08f, 0.06f, 0.55f));
            p.Fill(g.x, g.y, g.w, g.h, gearHot_ ? gfx::RGB(0.30f, 0.36f, 0.30f, 0.92f) : gfx::RGB(0.18f, 0.22f, 0.18f, 0.82f));
            const float cx = g.x + g.w / 2, cy = g.y + g.h / 2;
            const Color steel = gfx::RGB(0.86f, 0.88f, 0.9f);
            for (int i = 0; i < 8; ++i) {                       // teeth
                const float a = (float)i * gfx::kPi / 4.f;
                p.RotRect(cx + std::cos(a) * 22.f, cy + std::sin(a) * 22.f, 9.f, 9.f, a, steel);
            }
            p.Disc(cx, cy, 19.f, steel);
            p.Disc(cx, cy, 8.f, gfx::RGB(0.18f, 0.22f, 0.18f));
        }
    }

private:
    void OnPlayPressed() {
        s_->changeScene(CreateLoadingScene());
    }

    static constexpr const char* kBg = "title/bg_battlefield.png";

    Services* s_ = nullptr;
    Rect playRect_{}, gearRect_{};
    bool playHot_ = false, gearHot_ = false, musicStarted_ = false;
    float t_ = 0, mx_ = 0, my_ = 0;
};

} // namespace

std::unique_ptr<IScene> CreateTitleScene() { return std::make_unique<TitleScene>(); }

} // namespace cs
