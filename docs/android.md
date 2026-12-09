# Android port

The game is SDL2 + OpenGL, so the port reuses the desktop code: the same scenes, the same
renderer (a GLES 3.0 shader variant behind `CS_GLES`), the same procedural audio backend.

## What exists

- `android/` - a normal Gradle app module: manifest, `MainActivity` (extends `SDLActivity`), and
  `build.gradle` pointing CMake at the repo root.
- `CMakeLists.txt` - an `ANDROID` branch that fetches SDL2 (pinned `release-2.30.9`) with
  `FetchContent`, builds the game as `libmain.so` against `GLESv3`, `log` and `android`.
- `src/engine/RenderDevice_GL.cpp` - GLES 3.0 shaders (`#version 300 es`, `precision mediump`)
  when `__ANDROID__` is defined; `GL_MULTISAMPLE` is skipped because GLES has no such toggle.
- `src/platform/main_sdl.cpp` - on Android it asks for a GLES 3.0 context and `chdir`s to the app's
  internal storage before starting, because that is the only writable place and the game reads
  `assets/...` and writes `save/castle.sav` relative to the working directory.
- `MainActivity` unpacks the APK's asset folder into `files/assets/` on first launch (an APK's
  assets are not files), so the game finds its art. A failed unpack is not fatal: the game draws
  procedural placeholders when art is missing.

## Build with Gradle (normal path)

```bash
# once: JDK 17, Android SDK with platform 34 + build-tools 34, NDK 27
scripts/fetch_sdl_android.sh          # copies SDL's Java bridge (org.libsdl.app) into android/
cd android
gradle assembleDebug                  # or open the android/ folder in Android Studio
```
The APK lands in `android/app/build/outputs/apk/debug/`.

## Build without Gradle

`scripts/build_android_apk.sh` does the whole pipeline by hand (CMake + NDK, `javac`, `d8`,
`aapt2`, `zipalign`, `apksigner`) and needs no Gradle:

```bash
ANDROID_NDK=/path/to/android-ndk-r27 \
ANDROID_SDK=/path/to/sdk \
JAVAC=/path/to/jdk/bin/javac \
KEYTOOL=/path/to/jdk/bin/keytool \
scripts/build_android_apk.sh
```
Output: `build-android-apk/CastleSiege.apk`, debug-signed (install with `adb install`).

## What is verified, and what is not

Verified on 2026-12-09 on a Linux box with NDK r27, build-tools 34.0.0 and JDK 17:

- the native game compiles and links for `arm64-v8a` against SDL2 2.30.9 (`libmain.so`);
- `javac` + `d8` produce `classes.dex` from `MainActivity` and SDL's Java bridge;
- `aapt2` packages the manifest, the dex, the three arm64 libraries and the asset tree;
- `apksigner verify` passes, and `aapt2 dump badging` reports package
  `org.instinct.castlesiege`, launchable `MainActivity`, `uses-gl-es 0x30000`, minSdk 21,
  targetSdk 34.

NOT verified, because this machine has no device or emulator (no `/dev/kvm`):

- the game actually running on a phone: GLES shader compile on a real driver, touch mapping
  (SDL turns touches into mouse events, which the UI already uses), audio output, frame rate;
- the first-launch asset unpack on a real device, and the save file landing in internal storage;
- the back button and app pause/resume behaviour.

Install the built APK on a 64-bit Android phone (Android 5.0+) to check those.

## Known gaps

- Only `arm64-v8a` is built by the script; add ABIs with `ABI=armeabi-v7a` or `x86_64`.
- No on-screen scaling work: the canvas is 1280x720 and the renderer letterboxes to the drawable
  size, so a phone in landscape shows the same framing as the desktop window.
- No Android-specific UI (no immersive-mode handling beyond the fullscreen theme, no safe-area
  insets for notched phones).
- App icon is the default; the label is "Castle Siege".
