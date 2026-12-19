# Touch plan (Android)

Written after he played the arm64 build on his phone (19 Dec). Four complaints, one cause: the
input layer knows a single mouse pointer and the renderer letterboxes to 16:9.

Do them in this order. Verify each on the x86_64 emulator with real touch (`adb shell input`),
not the desktop mouse; say plainly which could not be verified.

## 1. Edge-to-edge landscape

- `android/app/src/main/java/.../MainActivity.java`: apply immersive sticky in `onCreate` and
  again in `onWindowFocusChanged`:
  `SYSTEM_UI_FLAG_IMMERSIVE_STICKY | SYSTEM_UI_FLAG_FULLSCREEN | SYSTEM_UI_FLAG_HIDE_NAVIGATION
  | SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | SYSTEM_UI_FLAG_LAYOUT_STABLE`.
  On API 30+ also `WindowCompat`-style `setDecorFitsSystemWindows(false)` (or
  `getWindow().setDecorFitsSystemWindows(false)`).
- Manifest/theme: `android:windowLayoutInDisplayCutoutMode="shortEdges"` so the notch area is drawn
  into; keep `sensorLandscape`.
- Canvas: today `RenderDevice_GL.cpp` / `RenderDevice_D3D11.cpp` return a constant 1280x720
  `CanvasSize()` and the viewport is a `min()` letterbox. Change to **height-locked**:
  `canvasW = clamp(720 * pw / ph, 1280, 1920)`, `canvasH = 720`, and the viewport fills the
  drawable (`scale = ph / 720`). Desktop with a 16:9 window is unchanged (canvasW stays 1280).
- Screen -> canvas mapping in `Application::OnMouse` must use the same numbers: `scale = ph / 720`,
  `ox = 0` (fill, not letterbox), so a tap lands where the finger is on wide screens.
- HUD anchoring: `HomeScene` hard-codes the right-hand button column at x = 1160 (`goalsR_ = {1160,
  186, 86, 86}` and friends). Anchor those to `canvasW - 120`; left column stays at 30. Centred
  text uses `canvasW / 2`. Check other scenes for the same right-edge assumption.
- `SettingsScene.cpp:99` prints "F11 switches fullscreen at any time". On Android draw
  "Pinch to zoom, drag to pan" instead (`#ifdef __ANDROID__`).

## 2. Pinch zoom and drag to pan (home village)

- `engine/Engine.h`: `InputState` gains up to 5 pointers (`id, x, y, down`) plus per-pointer
  pressed/released; keep `mouseX/mouseY` as pointer 0 so every existing scene keeps working.
- `platform/main_sdl.cpp`: handle `SDL_FINGERDOWN/FINGERMOTION/FINGERUP` (SDL gives 0..1
  normalised coords -> multiply by the drawable size), and set `SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0")`
  so one touch does not arrive twice. Mouse events stay for desktop.
- `HomeScene`: a camera with `zoom_` (1.0 default, clamp 0.6..1.6) applied around the field centre,
  plus pan offsets. Two fingers: distance ratio -> zoom, midpoint delta -> pan. One finger on
  ground -> pan; a tap (no movement beyond ~8px) -> select. Turn the mouse-edge camera off on
  touch (`#ifdef __ANDROID__`) and keep it on desktop.
- Clamp pan so the world edges never come inside the field rect, and clamp zoom so the map cannot
  shrink below the field.

## 3. Moving a building

- On pointer down over a building record the grab offset in world coordinates and keep it: the
  piece must move with the finger, not jump to its centre.
- While dragging: snap to the tile grid, test the footprint (bounds + overlap with other pieces),
  and draw it green when valid, red when not, with the grid cell highlight.
- Release: place when valid, revert to the start position when not. The rest of the UI keeps
  running (no blocking modal, no camera jump).

## 4. Map boundary

- Define a square buildable area in tiles and draw ground inside it, water outside, all the way to
  the world edge. Refuse placement outside the square (`Can't place it there`) and clamp the camera
  pan to the world, not to the screen.

## Not verified until a real phone

arm64 has never run on hardware here. The emulator is x86_64, software rendered, and its
touchscreen is synthesised by `adb shell input`, which cannot produce a true two-finger pinch -
for pinch I will drive two fingers through `adb shell input motionevent`/`sendevent` if the image
supports it, and otherwise say plainly that pinch was only checked by code path.
