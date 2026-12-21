#include "Engine.h"
#include "Gfx.h"
#include "Save.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>
#include <array>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <filesystem>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"   // https://github.com/nothings/stb (public domain)

namespace cs {

#ifdef CS_USE_GL
std::unique_ptr<IRenderDevice> CreateRenderDeviceGL();
bool CaptureFramebufferPpm(const char* path);
#define CS_CREATE_RENDER() CreateRenderDeviceGL()
#else
#define CS_CREATE_RENDER() CreateRenderDeviceD3D11()
#endif
#if defined(CS_MAC_AUDIO)
std::unique_ptr<IAudio> CreateMacAudio();
#define CS_CREATE_AUDIO() CreateMacAudio()
#elif defined(CS_SYNTH_AUDIO)
std::unique_ptr<IAudio> CreateSynthAudio();
#define CS_CREATE_AUDIO() CreateSynthAudio()
#else
#define CS_CREATE_AUDIO() CreateFmodAudio()
#endif

static double NowSec() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// ------------------------------------------------------------ AssetManager
void AssetManager::Init(IRenderDevice* dev, JobSystem* jobs, std::string root) {
    dev_ = dev; jobs_ = jobs; root_ = std::move(root);
    const uint32_t px = 0xFFFFFFFFu;
    white_ = dev_->CreateTextureRGBA8(1, 1, &px);
}

TextureHandle AssetManager::LoadTexture(const std::string& rel) {
    auto it = cache_.find(rel);
    if (it != cache_.end()) return it->second;
    cache_[rel] = white_;  // placeholder until decode finishes
    std::string path = root_ + "/" + rel;
    jobs_->Submit([this, rel, path] {
        int w, h, n;
        unsigned char* p = stbi_load(path.c_str(), &w, &h, &n, 4);
        if (!p) return;  // missing asset: keep placeholder
        Decoded d{rel, w, h, std::vector<uint8_t>(p, p + (size_t)w * h * 4)};
        stbi_image_free(p);
        // "*_packed.png": top half = colour, bottom half = alpha (grey). Survives tools that drop PNG transparency.
        if (rel.size() > 11 && rel.compare(rel.size() - 11, 11, "_packed.png") == 0 && (h % 2) == 0) {
            int h2 = h / 2;
            std::vector<uint8_t> out((size_t)w * h2 * 4);
            for (int y = 0; y < h2; ++y)
                for (int x = 0; x < w; ++x) {
                    const uint8_t* c = &d.px[((size_t)y * w + x) * 4];
                    const uint8_t* a = &d.px[((size_t)(y + h2) * w + x) * 4];
                    uint8_t* o = &out[((size_t)y * w + x) * 4];
                    o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = a[0];
                }
            d.px.swap(out); d.h = h2;
        }
        std::lock_guard<std::mutex> l(m_);
        ready_.push_back(std::move(d));
    });
    return white_;
}

void AssetManager::PumpMainThread() {
    std::vector<Decoded> batch;
    { std::lock_guard<std::mutex> l(m_); batch.swap(ready_); }
    for (auto& d : batch) {
        cache_[d.key] = dev_->CreateTextureRGBA8(d.w, d.h, d.px.data());
        sizes_[d.key] = { (float)d.w, (float)d.h };
    }
    // NOTE: scenes should re-query LoadTexture(rel) each frame (cheap map hit)
    // or subscribe to a "texture ready" event; phase 2 adds handles with indirection.
}

// ------------------------------------------------------------ settings / platform hook
static void (*g_fullscreenHook)(bool) = nullptr;
void SetFullscreenHook(void (*fn)(bool)) { g_fullscreenHook = fn; }
bool RequestFullscreen(bool on) {
    if (!g_fullscreenHook) return false;
    g_fullscreenHook(on);
    return true;
}

// Windows runs an .exe that was double-clicked inside a zip out of %TEMP%\Temp1_<name>.zip\... and deletes
// it later, taking the save folder with it. The player sees a normal game and loses the session, so say it.
// Matched on the extracted-into-Temp shape (a Temp folder under AppData, or a Temp path holding a .zip name)
// rather than any folder called Temp, so a copy the player made in C:\Temp is left alone.
static bool RunningFromZipTemp() {
    std::error_code ec;
    std::string p = std::filesystem::current_path(ec).string();
    if (ec || p.empty()) return false;
    for (char& ch : p) ch = (char)std::tolower((unsigned char)ch);
    const bool inTemp = p.find("\\temp\\") != std::string::npos || p.find("/temp/") != std::string::npos;
    if (!inTemp) return false;
    const bool underAppData = p.find("appdata\\local\\temp") != std::string::npos ||
                              p.find("appdata/local/temp") != std::string::npos;
    const bool zipName = p.find(".zip") != std::string::npos;
    return underAppData || zipName;
}

// ------------------------------------------------------------ Application
bool Application::Init(void* wnd, uint32_t w, uint32_t h, const std::string& root) {
    tempFolder_ = RunningFromZipTemp();
    pw_ = w; ph_ = h;
    jobs_.Start();

    render_ = CS_CREATE_RENDER();
    if (!render_ || !render_->Init(wnd, w, h)) return false;

    audio_ = CS_CREATE_AUDIO();
    if (!audio_->Init(root + "/audio")) std::fprintf(stderr, "Audio disabled\n");
    LoadSettings();
    ApplySettings(audio_.get());

    assets_.Init(render_.get(), &jobs_, root);

    svc_ = { render_.get(), audio_.get(), &assets_, &jobs_, {}, {} };
    svc_.uiShift = (render_->CanvasSize().x - 1280.f) * 0.5f;
    svc_.changeScene = [this](std::unique_ptr<IScene> next) { pending_ = std::move(next); };
    scene_ = CreateTitleScene();
    // Dev harness: CS_SHOT_SCENE=<name> opens that screen directly, so any screen can be
    // photographed without clicking through the title (clicks are only possible on a device).
    if (const char* sc = std::getenv("CS_SHOT_SCENE")) {
        struct Ent { const char* name; std::unique_ptr<IScene> (*make)(); };
        static const Ent kScenes[] = {
            { "home", CreateHomeScene }, { "army", CreateArmyScene }, { "build", CreateBuildScene },
            { "shop", CreateShopScene }, { "research", CreateResearchScene },
            { "campaign", CreateCampaignScene }, { "upgrade", CreateUpgradeScene },
            { "hero", CreateHeroSelectScene }, { "log", CreateBattleLogScene },
            { "settings", CreateSettingsScene }, { "goals", CreateObjectivesScene },
            { "battle", CreateVillageScene }, { "loading", CreateLoadingScene },
        };
        if (!std::strcmp(sc, "battle")) {
            // A battle castle is chosen by Game().campaignLevel, which LoadingScene normally sets from
            // CS_TEST_LEVEL. Going straight to the scene skips that, so set it here too - without it
            // every "level N" shot is the same default castle.
            if (const char* lv = std::getenv("CS_TEST_LEVEL")) {
                const int n = std::atoi(lv);
                if (n >= 1 && n <= 10) Game().campaignLevel = n - 1;
            }
            scene_ = CreateVillageScene();
        } else {
            for (const Ent& e : kScenes)
                if (!std::strcmp(sc, e.name)) { scene_ = e.make(); break; }
        }
    }
    scene_->OnEnter(svc_);
    last_ = NowSec();
    return true;
}

void Application::OnResize(uint32_t w, uint32_t h) {
    if (!w || !h || !render_) return;
    pw_ = w; ph_ = h;
    render_->Resize(w, h);
    svc_.uiShift = (render_->CanvasSize().x - 1280.f) * 0.5f;   // design space stays 1280 wide
}

void Application::OnMouse(float px, float py, bool down) {
    Vec2 c = render_->CanvasSize();
    // window pixels -> canvas coordinates, then canvas -> the 1280-wide design space
    float scale = std::min(pw_ / c.x, ph_ / c.y);
    float ox = (pw_ - c.x * scale) * 0.5f, oy = (ph_ - c.y * scale) * 0.5f;
    input_.mouseX = (px - ox) / scale - svc_.uiShift;
    input_.mouseY = (py - oy) / scale;
    if (down && !input_.mouseDown) input_.mousePressed = true;
    if (!down && input_.mouseDown) input_.mouseReleased = true;
    input_.mouseDown = down;
    // the mouse is finger 0
    input_.ptr[0].id = -1; input_.ptr[0].x = input_.mouseX; input_.ptr[0].y = input_.mouseY;
    input_.ptr[0].down = down;
    int n = 0; for (int i = 0; i < 5; ++i) if (input_.ptr[i].down) ++n;
    input_.ptrCount = n;
}

// The phone's back button used to do nothing at all: the activity stayed resumed and the screen did
// not change, which on Android reads as the app being stuck. Back now leaves the screen you are on -
// the title leaves the game, anything else goes up to the castle - and a scene with something better
// to do with it (the battle's leave-the-fight question) handles it itself.
bool Application::OnBackKey() {
    if (scene_ && scene_->OnBack()) return true;
    if (scene_ && scene_->IsTitleScreen()) return false;   // back on the title leaves the game
    pending_ = CreateHomeScene();
    return true;
}

void Application::OnPointer(int id, float px, float py, bool down) {
    Vec2 c = render_->CanvasSize();
    float scale = std::min(pw_ / c.x, ph_ / c.y);
    float ox = (pw_ - c.x * scale) * 0.5f, oy = (ph_ - c.y * scale) * 0.5f;
    float cx = (px - ox) / scale - svc_.uiShift, cy = (py - oy) / scale;

    int slot = -1, firstFree = -1;
    for (int i = 0; i < 5; ++i) {
        if (input_.ptr[i].down && input_.ptr[i].id == id) { slot = i; break; }
        if (!input_.ptr[i].down && firstFree < 0) firstFree = i;
    }
    if (down) {
        if (slot < 0) slot = firstFree;
        if (slot >= 0) { input_.ptr[slot].id = id; input_.ptr[slot].x = cx; input_.ptr[slot].y = cy; input_.ptr[slot].down = true; }
    } else if (slot >= 0) {
        input_.ptr[slot].x = cx; input_.ptr[slot].y = cy; input_.ptr[slot].down = false;
    }
    int n = 0;
    for (int i = 0; i < 5; ++i) if (input_.ptr[i].down) ++n;
    input_.ptrCount = n;

    // The first finger drives the plain mouse state too, so every existing screen keeps working
    // with a tap. Multi-finger gestures are read from ptr[] by the scenes that want them.
    bool primary = false;
    for (int i = 0; i < 5; ++i) if (input_.ptr[i].down && input_.ptr[i].id == id) primary = (i == 0 || (slot == 0));
    if (down && (slot == 0 || n == 1)) {
        input_.mouseX = cx; input_.mouseY = cy;
        if (!input_.mouseDown) input_.mousePressed = true;
        input_.mouseDown = true;
    } else if (!down && slot == 0) {
        input_.mouseX = cx; input_.mouseY = cy;
        if (input_.mouseDown) input_.mouseReleased = true;
        input_.mouseDown = false;
    } else if (down) {
        // a second finger: keep the mouse where it is, just remember it is still held
        input_.mouseDown = true;
    }
    (void)primary;
}

void Application::Frame() {
    double now = NowSec();
    double dt = std::min(now - last_, 0.25);
    last_ = now;

    // Apply a requested scene change before doing anything else this frame.
    if (pending_) {
        if (scene_) scene_->OnExit();
        scene_ = std::move(pending_);
        input_.mousePressed = input_.mouseReleased = false;
        scene_->OnEnter(svc_);
        fade_ = 1.0;                       // new scene fades up out of black
    }
    if (fade_ > 0.0) fade_ = std::max(0.0, fade_ - dt / 0.22);

    assets_.PumpMainThread();
    audio_->Update();

    // Dev harness: CS_TEST_CLICK="px,py" presses and releases the mouse at that window pixel on
    // frames 40/46, so a real tap can be photographed without a window manager.
    // CS_TEST_CLICKS="f:px,py|f:px,py|..." scripts several: press on frame f, release on f+6.
    static const char* clickEnv = std::getenv("CS_TEST_CLICK");
    static const char* clicksEnv = std::getenv("CS_TEST_CLICKS");
    static std::vector<std::array<float, 3>> clicks;   // frame, x, y
    static bool clicksParsed = false;
    static int frameCount = 0;
    if (!clicksParsed && clicksEnv) {
        clicksParsed = true;
        const char* p = clicksEnv;
        while (*p) {
            float f = 0, x = 0, y = 0;
            int used = 0;
            if (std::sscanf(p, "%f:%f,%f%n", &f, &x, &y, &used) == 3) { clicks.push_back({ f, x, y }); p += used; }
            else break;
            if (*p == '|') ++p;
        }
    }
    ++frameCount;
    for (const auto& c : clicks) {
        if (frameCount == (int)c[0]) OnMouse(c[1], c[2], true);
        else if (frameCount == (int)c[0] + 6) OnMouse(c[1], c[2], false);
    }
    if (clickEnv) {
        float px = 0, py = 0;
        if (std::sscanf(clickEnv, "%f,%f", &px, &py) == 2) {
            if (frameCount == 40) OnMouse(px, py, true);
            else if (frameCount == 46) OnMouse(px, py, false);
        }
    }

    // Dev harness: CS_TEST_PINCH="x0,y0,x1,y1" puts two fingers down at those window pixels on
    // frame 40 and spreads them apart over 20 frames, through the same OnPointer path the Android
    // build uses for SDL_FINGER*, so the village pinch-zoom gesture can be photographed.
    static const char* pinchEnv = std::getenv("CS_TEST_PINCH");
    static bool pinchParsed = false;
    static float pz0x = 0, pz0y = 0, pz1x = 0, pz1y = 0;
    if (!pinchParsed && pinchEnv) {
        pinchParsed = std::sscanf(pinchEnv, "%f,%f,%f,%f", &pz0x, &pz0y, &pz1x, &pz1y) == 4;
    }
    if (pinchParsed) {
        const float midx = (pz0x + pz1x) * 0.5f, midy = (pz0y + pz1y) * 0.5f;
        const float k = std::clamp((frameCount - 40) / 20.f, 0.f, 1.f);
        const float spread = 1.f + 0.7f * k;
        if (frameCount >= 40 && frameCount <= 60) {
            OnPointer(101, midx + (pz0x - midx) * spread, midy + (pz0y - midy) * spread, true);
            OnPointer(102, midx + (pz1x - midx) * spread, midy + (pz1y - midy) * spread, true);
        } else if (frameCount == 61) {
            OnPointer(101, midx + (pz0x - midx) * 1.7f, midy + (pz0y - midy) * 1.7f, false);
            OnPointer(102, midx + (pz1x - midx) * 1.7f, midy + (pz1y - midy) * 1.7f, false);
        }
    }

    // Dev harness: CS_TEST_TOUCH="px,py" taps with a real touch pointer (not the mouse) at that
    // window pixel: press on frame 40, release on frame 46, through OnPointer like a finger.
    static const char* touchEnv = std::getenv("CS_TEST_TOUCH");
    if (touchEnv) {
        float px = 0, py = 0, hold = 6;
        if (std::sscanf(touchEnv, "%f,%f,%f", &px, &py, &hold) >= 2) {
            if (frameCount == 40) OnPointer(201, px, py, true);
            else if (frameCount == 40 + (int)hold) OnPointer(201, px, py, false);
        }
    }

    // Dev harness: CS_TEST_TOUCHDRAG="x0,y0,x1,y1[,frames]" drags one touch pointer from the first
    // window pixel to the second between frames 40 and 40+frames, so building movement can be proved
    // with a finger rather than a mouse.
    static const char* dragEnv = std::getenv("CS_TEST_TOUCHDRAG");
    static bool dragParsed = false;
    static float dg0x = 0, dg0y = 0, dg1x = 0, dg1y = 0, dgFrames = 30;
    if (!dragParsed && dragEnv) {
        dragParsed = std::sscanf(dragEnv, "%f,%f,%f,%f,%f", &dg0x, &dg0y, &dg1x, &dg1y, &dgFrames) >= 4;
    }
    if (dragParsed) {
        const float k = std::clamp((frameCount - 40) / std::max(1.f, dgFrames), 0.f, 1.f);
        if (frameCount >= 40 && frameCount <= 40 + (int)dgFrames) {
            OnPointer(301, dg0x + (dg1x - dg0x) * k, dg0y + (dg1y - dg0y) * k, true);
        } else if (frameCount == 41 + (int)dgFrames) {
            OnPointer(301, dg1x, dg1y, false);
        }
    }

    // Dev harness: CS_TEST_CURSOR="px,py" parks the mouse at that window pixel every frame, so
    // mouse-edge camera behaviour can be photographed without a window manager.
    static const char* cursorEnv = std::getenv("CS_TEST_CURSOR");
    if (cursorEnv) {
        float px = 0, py = 0;
        if (std::sscanf(cursorEnv, "%f,%f", &px, &py) == 2) OnMouse(px, py, false);
    }

    const double step = 1.0 / 60.0;
    acc_ += dt;
    while (acc_ >= step) {
        scene_->Update((float)step, input_);
        input_.mousePressed = input_.mouseReleased = false;
        acc_ -= step;
    }
    // Dev harness: CS_SIM_STEPS runs extra fixed steps per frame so a long fight can be measured
    // in seconds instead of minutes (the simulation itself is unchanged, only the pacing).
    static const int simSteps = std::max(1, std::atoi(std::getenv("CS_SIM_STEPS") ? std::getenv("CS_SIM_STEPS") : "1"));
    for (int i = 1; i < simSteps; ++i) scene_->Update((float)step, input_);

    render_->BeginFrame({0.05f, 0.07f, 0.10f, 1});
    scene_->Render();
    // A save that cannot be written is never silent, on any screen: the banner stays up until a write
    // works again. Full-canvas width so the wider-than-16:9 canvases are covered too; the text is
    // centred at the design centre (640), which is the canvas centre once the painter shifts it.
    if (cs::SaveWriteFailed()) {
        gfx::Painter p = gfx::MakePainter(svc_);
        p.Fill(0, 118, 1280, 30, gfx::RGB(0.45f, 0.06f, 0.06f, 0.92f));
        gfx::DrawTextCentered(p, 640, 124, 19,
            "Saving failed - move the game to a folder it can write to, or the next launch loses this session",
            gfx::RGB(1.f, 0.92f, 0.88f));
    } else if (tempFolder_) {
        // Saving works here, which is the trap: the folder is Windows' temporary one and gets deleted.
        gfx::Painter p = gfx::MakePainter(svc_);
        p.Fill(0, 118, 1280, 30, gfx::RGB(0.55f, 0.33f, 0.02f, 0.94f));
        gfx::DrawTextCentered(p, 640, 124, 19,
            "This copy is running from inside the zip - extract the folder first, or Windows will delete your village",
            gfx::RGB(1.f, 0.97f, 0.9f));
    }
    if (fade_ > 0.0) {                     // fade-in overlay on the 1280x720 canvas
        Vec2 c = render_->CanvasSize();
        gfx::Painter p = gfx::MakePainter(svc_);
        p.Fill(0, 0, c.x, c.y, gfx::RGB(0.f, 0.f, 0.f, (float)fade_));
    }
#ifdef CS_USE_GL
    // Dev harness: CS_SHOT=<file.ppm> saves one frame (CS_SHOT_FRAME, default 45) before the swap and
    // exits, so a visual change can be inspected without a device or a window manager.
    static const char* shotPath = std::getenv("CS_SHOT");
    static const int shotFrame = std::atoi(std::getenv("CS_SHOT_FRAME") ? std::getenv("CS_SHOT_FRAME") : "45");
    static int frameNo = 0;
    if (shotPath && ++frameNo == shotFrame) {
        render_->FlushBatch();   // the batch tail would otherwise be missing from the shot
        if (!CaptureFramebufferPpm(shotPath)) std::fprintf(stderr, "[shot] could not write %s\n", shotPath);
        if (!std::getenv("CS_SHOT_HOLD")) std::exit(0);
    }
#endif
    render_->EndFrame();
}

void Application::Shutdown() {
    if (scene_) scene_->OnExit();
    scene_.reset();
    jobs_.Stop();
    if (audio_) audio_->Shutdown();
    if (render_) render_->Shutdown();
}

} // namespace cs
