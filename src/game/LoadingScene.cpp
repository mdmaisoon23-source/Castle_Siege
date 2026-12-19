#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include "../engine/Engine.h"
#include "../engine/Gfx.h"

namespace cs {
namespace {

constexpr float kCanvasW = 1280.f, kCanvasH = 720.f;

// Black "Loading..." screen with a ring of spinning swords (original vector art drawn with quads).
class LoadingScene final : public IScene {
public:
    void OnEnter(Services& s) override { s_ = &s; }

    void Update(float dt, const InputState&) override {
        t_ += dt;
        // Phase 2: wait for real work here (network login, asset streaming). For now: minimum show time.
        if (!switched_ && t_ >= kMinSeconds) {
            switched_ = true;
            // Dev harness: CS_TEST_LEVEL=7 drops straight into that campaign castle, so a level's
            // layout can be looked at without clearing the ones before it.
            if (const char* lv = std::getenv("CS_TEST_LEVEL")) {
                const int n = std::atoi(lv);
                if (n >= 1 && n <= 10) { Game().campaignLevel = n - 1; s_->changeScene(CreateVillageScene()); return; }
            }
            s_->changeScene(CreateHomeScene());
        }
    }

    void Render() override {
        gfx::Painter p = gfx::MakePainter(*s_);
        p.Fill(0, 0, kCanvasW, kCanvasH, gfx::RGB(0, 0, 0));

        // The ring used to be a small sword over a 180px gap. It is drawn 1.7x bigger and sits
        // higher, so the screen reads as a loading mark rather than a speck above the text.
        const float cx = kCanvasW / 2, cy = 300.f;

        // Swords appear one by one (1..6) and the whole ring keeps turning, then it restarts.
        const int   kMax = 6;
        const float cycle = 2.4f;
        float phase = std::fmod(t_, cycle) / cycle;
        int   count = 1 + (int)(phase * kMax);
        if (count > kMax) count = kMax;
        float spin = t_ * 2.6f;

        for (int i = 0; i < count; ++i) {
            float ang = spin + i * (2.f * gfx::kPi / kMax);
            DrawSword(p, cx, cy, ang);
        }

        gfx::DrawTextCentered(p, kCanvasW / 2, 500, 40, "Loading...", gfx::RGB(1, 1, 1));

        // One control hint, rotated per launch. The screen is up for three seconds on every start, which is
        // the only place a player who skipped the docs will read how the battle controls work.
        {
            static const char* kTips[] = {
                "Tap a wall or building to send your next squad at it.",
                "Tap a hero's slot when it says SKILL! to fire that hero's ability.",
                "Move mode lets you drag any building to a free spot in the courtyard.",
                "Gold from battles buys resource crates in the Shop.",
                "A first clear of a campaign castle pays 3 pennants for the Hall of Heroes.",
            };
            const int n = (int)(sizeof(kTips) / sizeof(kTips[0]));
            // Chosen once per launch (the clock, so it changes run to run), never per frame - a tip that
            // re-rolled every frame would strobe.
            static const char* const tip = kTips[(std::size_t)std::time(nullptr) % (std::size_t)n];
            gfx::DrawTextCentered(p, kCanvasW / 2, 588, 22, tip, gfx::RGB(0.92f, 0.82f, 0.55f, 0.9f));
        }
    }

private:
    // One sword, hilt near the ring centre, blade pointing outward at `angle` (0 = straight up).
    static void DrawSword(gfx::Painter& p, float cx, float cy, float angle) {
        float ca = std::cos(angle), sa = std::sin(angle);
        // local coords: x sideways, y negative = outward
        const float kS = 1.7f;   // one scale for the whole sword
        auto P = [&](float lx, float ly) { return Vec2{ cx + (lx * ca - ly * sa) * kS, cy + (lx * sa + ly * ca) * kS }; };

        const Color bladeL = gfx::RGB(0.86f, 0.89f, 0.94f);
        const Color bladeR = gfx::RGB(0.58f, 0.63f, 0.72f);
        const Color guard  = gfx::RGB(0.45f, 0.48f, 0.54f);
        const Color grip   = gfx::RGB(0.86f, 0.60f, 0.14f);
        const Color gripD  = gfx::RGB(0.55f, 0.36f, 0.08f);

        // blade (two shaded halves + pointed tip)
        p.Quad(P(-8, -34), P(0, -34), P(0, -88), P(-8, -76), bladeL);
        p.Quad(P(0, -34), P(8, -34), P(8, -76), P(0, -88), bladeR);
        // cross guard
        p.Quad(P(-15, -34), P(15, -34), P(15, -28), P(-15, -28), guard);
        // grip (striped)
        p.Quad(P(-3.5f, -28), P(3.5f, -28), P(3.5f, -12), P(-3.5f, -12), grip);
        p.Quad(P(-3.5f, -23), P(3.5f, -23), P(3.5f, -21), P(-3.5f, -21), gripD);
        p.Quad(P(-3.5f, -17), P(3.5f, -17), P(3.5f, -15), P(-3.5f, -15), gripD);
        // pommel
        p.Quad(P(-5, -12), P(5, -12), P(5, -7), P(-5, -7), guard);
    }

    static constexpr float kMinSeconds = 3.0f;

    Services* s_ = nullptr;
    float t_ = 0;
    bool switched_ = false;
};

} // namespace

std::unique_ptr<IScene> CreateLoadingScene() { return std::make_unique<LoadingScene>(); }

} // namespace cs
