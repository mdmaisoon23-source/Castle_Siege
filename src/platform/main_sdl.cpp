// SDL2 entry point (macOS / Linux dev build). Same cs::Application API as the Win32 entry.
#include <SDL.h>
#include <cstdio>
#include <cstring>
#include "../engine/Engine.h"
#include "../engine/Save.h"
#ifdef __ANDROID__
#include <SDL_system.h>
#include <unistd.h>
#include <jni.h>
#endif

#ifdef __ANDROID__
// MainActivity asks this before it lets an imported file replace the player's village: the same
// strict parser the game runs at startup, on the candidate file, with no recovery side effects.
extern "C" JNIEXPORT jboolean JNICALL
Java_org_instinct_castlesiege_MainActivity_nativeSaveParses(JNIEnv* env, jclass, jstring path) {
    if (path == nullptr) return JNI_FALSE;
    const char* p = env->GetStringUTFChars(path, nullptr);
    if (p == nullptr) return JNI_FALSE;
    const bool ok = cs::SaveFileParses(p);
    env->ReleaseStringUTFChars(path, p);
    return ok ? JNI_TRUE : JNI_FALSE;
}
#endif

int main(int argc, char** argv) {
    // Headless check used to prove the import gate: ./CastleSiege --check-save <file>
    // exits 0 when the game could load that file, 1 when it could not.
    if (argc == 3 && std::strcmp(argv[1], "--check-save") == 0) {
        const bool ok = cs::SaveFileParses(argv[2]);
        std::printf(ok ? "PASS\n" : "REFUSE\n");
        return ok ? 0 : 1;
    }
#ifdef __ANDROID__
    // The APK's assets are unpacked to the app's files directory by MainActivity, and that is
    // also the only place we may write: run from there so "assets/..." and "save/..." resolve.
    if (const char* dir = SDL_AndroidGetInternalStoragePath()) { if (chdir(dir) != 0) std::fprintf(stderr, "chdir %s failed\n", dir); }
#endif
    // Fingers arrive as SDL_FINGER*; without this hint SDL also synthesises a mouse event for each
    // one, which would double every tap. Desktop mice still send SDL_MOUSE*.
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) std::fprintf(stderr, "Audio init failed: %s\n", SDL_GetError());  // optional

#ifdef __ANDROID__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);   // GLES 3.0
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);  // required on macOS
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    // Smooth (anti-aliased) edges: try 4x MSAA first, fall back to none if the GPU refuses.
    SDL_Window* win = nullptr;
    SDL_GLContext ctx = nullptr;
    for (int samples : {
#ifdef __ANDROID__
        0                                   // phones pick their own; MSAA on ES is driver-dependent
#else
        4, 0
#endif
    }) {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples ? 1 : 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);
        // Dev harness: CS_WINDOW=WxH opens the desktop window at another size, so a phone-shaped
        // canvas (wider than 16:9) can be photographed without a device.
        int ww = 1280, wh = 720;
#ifndef __ANDROID__
        if (const char* wsz = std::getenv("CS_WINDOW")) {
            int a = 0, b = 0;
            if (std::sscanf(wsz, "%dx%d", &a, &b) == 2 && a >= 320 && b >= 240) { ww = a; wh = b; }
        }
#endif
        win = SDL_CreateWindow("Castle Siege", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
#ifdef __ANDROID__
            1280, 720, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
#else
            ww, wh, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
#endif
        if (!win) continue;
        ctx = SDL_GL_CreateContext(win);
        if (ctx) break;
        SDL_DestroyWindow(win);
        win = nullptr;
    }
    if (!win) { std::fprintf(stderr, "Window: %s\n", SDL_GetError()); return 1; }
    if (!ctx) { std::fprintf(stderr, "GL context: %s\n", SDL_GetError()); return 1; }
    SDL_GL_SetSwapInterval(1);

    // The settings screen asks for window mode through this hook; F11 does the same anywhere.
    static SDL_Window* g_win = nullptr;
    g_win = win;
    cs::SetFullscreenHook(+[](bool on) {
        if (g_win) SDL_SetWindowFullscreen(g_win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    });

    int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
    cs::Application app;
    if (!app.Init(win, dw, dh, "assets")) { std::fprintf(stderr, "Engine init failed\n"); return 1; }

    // SDL reports mouse in window points; the engine wants drawable pixels (differs on Retina).
    auto toPixels = [&](int x, int y, float& px, float& py) {
        int ww, wh, w2, h2; SDL_GetWindowSize(win, &ww, &wh); SDL_GL_GetDrawableSize(win, &w2, &h2);
        px = x * (float)w2 / ww; py = y * (float)h2 / wh;
    };

    // Dev harness: CS_TEST_RESIZE="WxH:frame" resizes the window mid-run, so the live re-layout
    // (SDL_WINDOWEVENT_SIZE_CHANGED -> OnResize) can be photographed and clicked through instead of
    // only being reached by a real user dragging the window edge or pressing F11.
    int rsW = 0, rsH = 0, rsFrame = -1;
    if (const char* rs = std::getenv("CS_TEST_RESIZE")) {
        int f = 0;
        if (std::sscanf(rs, "%dx%d:%d", &rsW, &rsH, &f) == 3 && rsW >= 320 && rsH >= 240 && f >= 0) rsFrame = f;
    }
    long frameNo = 0;

    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            float px, py;
            switch (e.type) {
            case SDL_QUIT: running = false; break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    SDL_GL_GetDrawableSize(win, &dw, &dh);
                    app.OnResize(dw, dh);
                }
                break;
            case SDL_MOUSEMOTION:
                toPixels(e.motion.x, e.motion.y, px, py);
                app.OnMouse(px, py, (e.motion.state & SDL_BUTTON_LMASK) != 0);
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (e.button.button == SDL_BUTTON_LEFT) { toPixels(e.button.x, e.button.y, px, py); app.OnMouse(px, py, true); }
                break;
            case SDL_MOUSEBUTTONUP:
                if (e.button.button == SDL_BUTTON_LEFT) { toPixels(e.button.x, e.button.y, px, py); app.OnMouse(px, py, false); }
                break;
            case SDL_FINGERDOWN:
            case SDL_FINGERMOTION:
            case SDL_FINGERUP: {
                int w2, h2; SDL_GL_GetDrawableSize(win, &w2, &h2);   // tFinger coords are 0..1
                float fx = e.tfinger.x * (float)w2, fy = e.tfinger.y * (float)h2;
                bool down = e.type != SDL_FINGERUP;
                app.OnPointer((int)e.tfinger.fingerId, fx, fy, down);
                break;
            }
            case SDL_KEYDOWN:
                if (e.key.keysym.sym == SDLK_AC_BACK) {          // the phone's back button / gesture
                    if (!app.OnBackKey()) running = false;
                }
                if (e.key.keysym.sym == SDLK_F11) {                 // fullscreen anywhere, saved like the toggle
                    cs::Settings().fullscreen = !cs::Settings().fullscreen;
                    cs::ApplySettings(nullptr);   // volume unchanged here; the window mode is what moved
                    cs::SaveSettings();
                }
                break;
            }
        }
        if (rsFrame >= 0 && frameNo == rsFrame) SDL_SetWindowSize(win, rsW, rsH);
        ++frameNo;
        app.Frame();  // swaps buffers (vsync-paced)
    }

    app.Shutdown();
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
