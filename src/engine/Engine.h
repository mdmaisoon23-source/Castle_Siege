#pragma once
// Castle Siege engine - core interfaces (phase 1)
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace cs {

struct Vec2  { float x = 0, y = 0; };
struct Rect  { float x = 0, y = 0, w = 0, h = 0; };
struct Color { float r = 1, g = 1, b = 1, a = 1; };
using TextureHandle = uint32_t;

// ---------------------------------------------------------------- JobSystem
class JobSystem {
public:
    void Start(unsigned workers = 0) {
        if (!workers) workers = std::max(1u, std::thread::hardware_concurrency() - 1);
        running_ = true;
        for (unsigned i = 0; i < workers; ++i)
            threads_.emplace_back([this] { Worker(); });
    }
    void Stop() {
        { std::lock_guard<std::mutex> l(m_); running_ = false; }
        cv_.notify_all();
        for (auto& t : threads_) t.join();
        threads_.clear();
    }
    void Submit(std::function<void()> job) {
        { std::lock_guard<std::mutex> l(m_); jobs_.push(std::move(job)); }
        cv_.notify_one();
    }
private:
    void Worker() {
        for (;;) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> l(m_);
                cv_.wait(l, [this] { return !running_ || !jobs_.empty(); });
                if (!running_ && jobs_.empty()) return;
                job = std::move(jobs_.front()); jobs_.pop();
            }
            job();
        }
    }
    std::vector<std::thread> threads_;
    std::queue<std::function<void()>> jobs_;
    std::mutex m_;
    std::condition_variable cv_;
    bool running_ = false;
};

// ---------------------------------------------------------------- RHI
class IRenderDevice {
public:
    virtual ~IRenderDevice() = default;
    virtual bool Init(void* nativeWindow, uint32_t w, uint32_t h) = 0;
    virtual void Resize(uint32_t w, uint32_t h) = 0;
    virtual TextureHandle CreateTextureRGBA8(uint32_t w, uint32_t h, const void* pixels) = 0;
    virtual void BeginFrame(const Color& clear) = 0;
    // dst in virtual canvas units (1280x720), uv in 0..1
    virtual void DrawSprite(TextureHandle tex, const Rect& dst, const Rect& uv, const Color& tint) = 0;
    // Arbitrary (rotated / skewed) quad. Corners in order: top-left, top-right, bottom-right, bottom-left.
    virtual void DrawQuad(TextureHandle tex, const Vec2 corners[4], const Rect& uv, const Color& tint) = 0;
    virtual void EndFrame() = 0;
    // Push any geometry still batched to the back buffer without presenting it. Only the CS_SHOT
    // harness needs this: a screenshot taken before EndFrame would otherwise miss the tail of the
    // batch and look like missing text. Backends that draw immediately can leave it alone.
    virtual void FlushBatch() {}
    virtual Vec2 CanvasSize() const = 0;
    virtual void Shutdown() = 0;
};
std::unique_ptr<IRenderDevice> CreateRenderDeviceD3D11();
// Later: CreateRenderDeviceMetal(), CreateRenderDeviceGLES()

// ---------------------------------------------------------------- Audio
class IAudio {
public:
    virtual ~IAudio() = default;
    virtual bool Init(const std::string& bankDir) = 0;
    virtual void LoadBankAsync(const std::string& file) = 0;
    virtual bool IsBankLoaded(const std::string& file) = 0;
    virtual void PlayEvent(const std::string& path) = 0;
    // Background music from assets/audio/music/*.mp3: plays the names in order; the whole list repeats if loop.
    virtual void PlayMusic(const std::vector<std::string>& playlist, bool loop) { (void)playlist; (void)loop; }
    virtual void StopMusic() {}
    // 0..1 each; the synth scales its event voices by sfx and its music line by music.
    virtual void SetVolume(float music, float sfx) { (void)music; (void)sfx; }
    virtual void Update() = 0;
    virtual void Shutdown() = 0;
};
std::unique_ptr<IAudio> CreateFmodAudio();

// ---------------------------------------------------------------- Input
// One finger (or the mouse, which counts as finger 0). Coordinates are canvas units, already
// converted to the 1280-wide design space, so scenes never deal with screen pixels.
struct Pointer {
    int   id = -1;
    float x = 0, y = 0;
    bool  down = false;
};

struct InputState {
    float mouseX = 0, mouseY = 0;  // canvas units
    bool  mouseDown = false, mousePressed = false, mouseReleased = false;
    Pointer ptr[5];                // live pointers; ptr[0] mirrors the mouse on desktop
    int  ptrCount = 0;
};

// ---------------------------------------------------------------- Assets
class AssetManager {
public:
    void Init(IRenderDevice* dev, JobSystem* jobs, std::string root);
    // Returns a placeholder immediately, swaps to real texture when decoded.
    TextureHandle LoadTexture(const std::string& relPath);
    void PumpMainThread();  // uploads decoded pixels to GPU on the render thread
    TextureHandle White() const { return white_; }
    // Pixel size of a loaded texture; (0,0) until it has finished loading.
    Vec2 TextureSize(const std::string& relPath) const {
        auto it = sizes_.find(relPath);
        return it == sizes_.end() ? Vec2{} : it->second;
    }
private:
    struct Decoded { std::string key; int w, h; std::vector<uint8_t> px; };
    std::unordered_map<std::string, Vec2> sizes_;
    IRenderDevice* dev_ = nullptr; JobSystem* jobs_ = nullptr; std::string root_;
    TextureHandle white_ = 0;
    std::unordered_map<std::string, TextureHandle> cache_;
    std::mutex m_; std::vector<Decoded> ready_;
};

// ---------------------------------------------------------------- Scenes
struct Services;

class IScene {
public:
    virtual ~IScene() = default;
    virtual void OnEnter(Services&) = 0;
    virtual void Update(float dt, const InputState&) = 0;
    virtual void Render() = 0;
    virtual void OnExit() {}
    // The phone's back button. Return true when the scene did something with it; false lets the
    // application decide - leave the game from the title, otherwise go back up to the castle.
    virtual bool OnBack() { return false; }
    virtual bool IsTitleScreen() const { return false; }
};

struct Services {
    IRenderDevice* render; IAudio* audio; AssetManager* assets; JobSystem* jobs;
    float uiShift = 0.f;   // design-space -> canvas offset on screens wider than 16:9
    // Ask the application to switch scenes (applied safely at the start of the next frame).
    std::function<void(std::unique_ptr<IScene>)> changeScene;
};

std::unique_ptr<IScene> CreateTitleScene();
std::unique_ptr<IScene> CreateLoadingScene();
std::unique_ptr<IScene> CreateHomeScene();      // your castle (screen after Loading)
std::unique_ptr<IScene> CreateArmyScene();
std::unique_ptr<IScene> CreateBuildScene();
std::unique_ptr<IScene> CreateShopScene();     // gold shop (Home -> Shop)
std::unique_ptr<IScene> CreateResearchScene(); // University research (Home -> Research)
std::unique_ptr<IScene> CreateCampaignScene(); // campaign levels (Home -> Campaign)
std::unique_ptr<IScene> CreateUpgradeScene();   // upgrade placed buildings (Home -> Upgrade)
std::unique_ptr<IScene> CreateHeroSelectScene(); // "Select your heroes for battle!" (Home -> Attack)
std::unique_ptr<IScene> CreateBattleLogScene();  // Defense / Attack record
std::unique_ptr<IScene> CreateVillageScene();   // the attack / battle screen
std::unique_ptr<IScene> CreateSettingsScene();  // music / sound volume, window mode
std::unique_ptr<IScene> CreateObjectivesScene(); // the goal list (Home -> Goals)
// Where the settings screen's back arrow returns to: 0 = title screen, 1 = your castle.
void SetSettingsReturn(int which);

// ---------------------------------------------------------------- settings
// Music and sound volume plus the window mode, kept in save/settings.txt so they survive a restart.
struct GameSettings {
    float music = 0.7f, sfx = 0.9f;
    bool fullscreen = false;
};
GameSettings& Settings();
void LoadSettings();                 // read save/settings.txt (missing keys keep their default)
void SaveSettings();
void ApplySettings(IAudio* audio);   // push the volumes to the audio backend and the window mode to the platform

// The platform layer registers this so a scene can toggle the window; false when it has no hook.
void SetFullscreenHook(void (*fn)(bool));
bool RequestFullscreen(bool on);

// Small shared game state (survives scene changes).
struct BattleRecord {                           // one of YOUR attacks, saved to battlelog.txt
    bool win = false; int percent = 0, stars = 0, delta = 0, trophies = 0, hero = 3;
    int troops[6] = {}, loot[4] = {};
    float fill[4] = {};
    long long when = 0;                         // unix time
    std::string who;
};
void RecordBattle(const BattleRecord& r);       // called by the battle when it ends
const std::vector<BattleRecord>& BattleHistory();
inline const char* CivName(int hero) {         // civilisation of a hero index (matches the soundtrack names)
    static const char* n[6] = { "Teutonic Order", "Britons", "Byzantines", "Franks", "Kievan Rus", "Saracens" };
    return n[(hero < 0 ? 3 : hero / 3) % 6];
}
struct GameState {
    int hero = 3;              // chosen hero index = civ*3+row; 3 = Britons I, -1 = none
    int campaignLevel = -1;    // >= 0 while a campaign level is being fought, -1 for a random battle
    // The player you are matched against for a random raid: their name, trophies and the stores
    // you can carry off. Rolled again for every battle, so "the attacker's side" has a face.
    bool oppValid = false;
    std::string oppName;
    int oppTrophies = 0;
    int oppLoot[4] = {};       // food, wood, stone, gold in their stores
    unsigned oppSeed = 0;
    int replayRaid = -1;       // >= 0 while Home should open the replay of a past raid from the log
    // The village's storage caps (food, wood, stone), published by HomeScene::RecomputeEconomy so the
    // screens that have no cell list - the Shop and the battle loot bank - clamp against the same
    // numbers the HUD prints as "Max". The defaults are the clone's base caps, used before Home runs.
    float storageMax[3] = { 150000.f, 150000.f, 67500.f };
};
inline GameState& Game() { static GameState g; return g; }

// Matches you against a named player (used by the Defense Log's Revenge, so you raid the player who
// raided you). Fills Game().oppName / oppTrophies / oppLoot / oppSeed deterministically from the seed.
void RollRaidOpponent(const std::string& name, unsigned seed);

// ---------------------------------------------------------------- Application
class Application {
public:
    bool Init(void* nativeWindow, uint32_t w, uint32_t h, const std::string& assetRoot);
    void Frame();                       // call once per OS loop iteration
    void OnResize(uint32_t w, uint32_t h);
    void OnMouse(float px, float py, bool down);   // pixel coords
    void OnPointer(int id, float px, float py, bool down);   // touch pointer, pixel coords
    bool OnBackKey();                   // Android back button: true keeps the app running
    void Shutdown();
private:
    JobSystem jobs_;
    std::unique_ptr<IRenderDevice> render_;
    std::unique_ptr<IAudio> audio_;
    AssetManager assets_;
    std::unique_ptr<IScene> scene_;
    std::unique_ptr<IScene> pending_;
    double fade_ = 0.0;                 // 1 = just switched scenes, 0 = fully faded in
    Services svc_{};
    InputState input_{};
    uint32_t pw_ = 1, ph_ = 1;
    double last_ = 0, acc_ = 0;
    bool tempFolder_ = false;           // started from inside a zip: Windows runs it out of %TEMP%
};

} // namespace cs
