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

Verified on 2026-12-19 on a Linux box with no `/dev/kvm` (2 cores, 1 GB RAM), NDK r27c,
build-tools 34.0.0, JDK 17 and the SDK's own emulator:

- the whole pipeline in `scripts/build_android_apk.sh` runs end to end for `arm64-v8a` and for
  `x86_64`, and `apksigner verify` passes on both;
- on an Android 7 (API 24) x86_64 emulator the APK installs, launches and renders. The title
  screen comes up, a tap on PLAY lands on the home village with the HUD, resources and buttons
  drawn, and the process stays up. That exercises the parts that could not be checked by building:
  SDL running `SDL_main` out of `libmain.so`, the GLES 3.0 context and shaders, the first-launch
  asset unpack into internal storage, the `chdir`, and touch arriving as mouse events.

Re-verified again at commit 4eb55e0 (after the save-recovery, gate-torch and campaign-replay
changes): installed, launched, tapped through to the home village with the torches burning at the
gates, touch working. The published arm64 APK is built from that commit.

Re-verified after the save-recovery change (commit 3fc9484): the x86_64 build was installed again,
launched, tapped through to the home village (the raid card from the earlier session came up with
its "Watch replay" button, so the save loaded and the defence record survived), and the process
stayed up. The arm64 APK published on the release is built from that same commit.

Still NOT verified:

- an arm64 phone. The emulator refuses ARM guests on an x86 host, so the phone build has never
  run. It is the same source and the same assets with only the ABI changed, but that is not the
  same as having run it;
- audio output, frame rate on a real GPU driver, pause/resume and the back button.

Install `build-android-apk/CastleSiege.apk` on a 64-bit Android phone (5.0+) to close those.
### Trying to run the arm64 build on this box (Dec 19)

The SDK does offer an `arm64-v8a` image for API 24 and it downloads fine, but the emulator refuses
it on an x86 host: `FATAL | QEMU2 emulator does not support arm64 CPU architecture`. There is no
KVM here either, so no path to executing arm64 code on this machine. What was checked instead, on
the arm64 artefacts themselves: `libmain.so` and `libSDL2.so` are both ELF64 AArch64, and every
`DT_NEEDED` entry resolves - `libSDL2.so` and `libc++_shared.so` ship inside the APK, the rest
(`libGLESv3`, `libGLESv2`, `libGLESv1_CM`, `libOpenSLES`, `liblog`, `libandroid`, `libm`, `libdl`,
`libc`) are platform libraries present since API 21. That rules out the common arm64 packaging
failures (wrong ABI, missing dependency) but it is not the same as running it.

The arm64 APK is published on the `windows-latest` release as
`CastleSiege-android-arm64-emulator-verified-only.apk`, with the caveat written into the release
notes. It is built by hand, so it does not follow the code automatically the way the Windows zip
does: rebuild it with `scripts/build_android_apk.sh` and re-upload after any change worth shipping.



## Emulator recipe (software emulation, no KVM)

The emulator refuses an x86_64 image without a hardware accelerator unless software emulation is
forced explicitly, and `avdmanager` would not create an AVD against a hand-assembled SDK (it reports
"Valid system image paths are: null"), so the AVD is written by hand:

```bash
export ANDROID_I_WANT_MY_TCG=yes        # QEMU TCG; boots in about two minutes on 2 cores
mkdir -p ~/.android/avd/siege.avd       # plus siege.ini and config.ini (below)
$ANDROID_SDK/emulator/emulator -avd siege -no-window -no-audio -no-snapshot \
    -accel off -gpu swiftshader_indirect -memory 1024 -no-metrics &
adb install -r build-android-apk/CastleSiege.apk
adb shell am start -n org.instinct.castlesiege/.MainActivity
adb shell screencap -p /sdcard/shot.png && adb pull /sdcard/shot.png .
```

`config.ini` needs `abi.type=x86_64`, `image.sysdir.1=system-images/android-24/default/x86_64/`,
`hw.cpu.arch=x86_64`, `hw.ramSize=512`, `hw.lcd.width=1280`, `hw.lcd.height=720`; `siege.ini`
points `path` at the `.avd` directory and sets `target=android-24`. Build the APK for the emulator
with `ABI=x86_64 scripts/build_android_apk.sh`, and wipe `build-android/` first: the CMake cache
keeps the previous ABI and the link then fails with "incompatible with elf_x86_64".

## Known gaps

- Only `arm64-v8a` is built by the script; add ABIs with `ABI=armeabi-v7a` or `x86_64`.
- No on-screen scaling work: the canvas is 1280x720 and the renderer letterboxes to the drawable
  size, so a phone in landscape shows the same framing as the desktop window.
- No Android-specific UI (no immersive-mode handling beyond the fullscreen theme, no safe-area
  insets for notched phones).
- App icon is the default; the label is "Castle Siege".

### Rebuilt again (20 Dec 2026, 03:50 IST)

The settings, save-file and Shop changes above, same asset and filename: 13,455,458 bytes, sha256
`b3c5da41...c1dedec`, asset id 907947184, certificate still `99e63b9c...b0914322`, arm64 only, downloaded
back and re-hashed. Verified on the API 24 emulator with the x86_64 build of the same source: it boots,
PLAY opens the village, the home gear opens Settings, and EXPORT SAVE writes a timestamped .sav. On API 24
that export lands in the app's external files folder (the API 29+ branch writes to Downloads); the screen
says which path it used.
The save row was then re-shot after its label change (emu_settings_save_label.png): SAVE | EXPORT SAVE |
IMPORT SAVE sits on the volume-row grid with no overlap.

### Rebuilt from 6413a95 (20 Dec 2026, 03:05 IST)

Rebuilt the arm64 APK from `6413a95` and replaced the asset on the `windows-latest` release under the same
filename, so the download link is unchanged:
`https://github.com/mdmaisoon23-source/Castle_Siege/releases/download/windows-latest/CastleSiege-android-arm64-emulator-verified-only.apk`
(13,455,458 bytes, sha256 `e476b525...ae2089a1`, asset id 907805988; `apksigner verify` passes and the
certificate is the release key `99e63b9c...b0914322`). Downloaded back from the release and re-hashed, so the
published bytes are the built bytes. It carries the Attack Log "Fight again" button and the building panel's
Max / Age N plates. Still not run on a real phone; the x86_64 build of the same commit is what the API 24
emulator boots.

### Rebuilt from b52397a (19 Dec 2026, 12:37 IST)

Rebuilt the arm64 APK from commit `b52397a` and replaced the asset on the `windows-latest`
release under the same filename, so the download link is unchanged:
`https://github.com/mdmaisoon23-source/Castle_Siege/releases/download/windows-latest/CastleSiege-android-arm64-emulator-verified-only.apk`
(13,040,291 bytes, sha256 `8a45b67b...98a68e6a`; `apksigner verify` passes, and the APK carries
only `lib/arm64-v8a/`). It includes the day's work: consumable troops in campaign battles, the
peace-treaty `-1` sentinel fix, the Shop Cost/You get labels, and the Defence Log no longer
inventing raids on a fresh save. Still not run on a real phone.

## APK signing (settled 2026-12-19 13:35)
Until commit 931e7f5 the build script generated a throwaway key inside the build folder
(`KS="$WORK/debug.keystore"`), which is wiped on every build, so every APK up to and including the
12:38 icon build had a different signing key. From 931e7f5 on the script signs with
`android/debug.keystore`, committed in the repo.

Measured certificate SHA-256 of the shipped APKs:
- b52397a arm64 (the APK installed on his phone): e92a2538...0a69bf8
- icon build, 12:38: 09ab448c...2f6011
- 13:34 arm64 build, first with the committed key: b5162a2a...a7e82c (= the keystore's own cert)

Consequence: installing any post-931e7f5 APK over the pre-931e7f5 copy fails with a signature
mismatch; uninstall once, then every later build installs over the previous one.

## The release signing key: where it lives and how to restore it

Every APK from 13:39 on Dec 19 is signed with the user's private release key, so each one installs over the
previous one. If that key is lost, the next build cannot update over the copy on his phone and the village
starts again, which is why it is backed up in two places rather than one.

**On this machine** (the working copy the build reads):

    /home/sandbox/.vault/castle-release/castle-release.keystore   the keystore
    /home/sandbox/.vault/castle-release/password                  its password, one line, no trailing newline needed

`scripts/build_android_apk.sh` reads them through `CASTLE_KS` and `CASTLE_KS_PASS_FILE`, which default to those
paths, and refuses to sign at all if either is missing - there is no fallback key, deliberately.

**In the vault** (encrypted, off this machine - the backup that survives losing this disk):

- `Castle Siege release signing key` - the password, stored as the entry's password.
- `Castle Siege release keystore (base64 backup)` - the keystore itself, base64 in the entry's username field.

**Restore recipe** (no secret ever goes on a command line):

    base64 -d <the base64 text from the vault entry> > /tmp/restore/castle-release.keystore
    # write the password to /tmp/restore/password, one line
    CASTLE_KS=/tmp/restore/castle-release.keystore CASTLE_KS_PASS_FILE=/tmp/restore/password \
        bash scripts/build_android_apk.sh
    apksigner verify --print-certs build-android-apk/CastleSiege.apk | grep 'SHA-256 digest'

The certificate must match the published APK's. Two traps, both hit while proving this on Dec 19:

- the password file must be ONE line: the script does `KSPASS="$(cat "$KSPASSFILE")"` and passes
  `--ks-pass "pass:$KSPASS"`, so a two-line file silently becomes a wrong password;
- `apksigner --ks-pass file:PATH` wants one password per line and errors with "end of file reached" on a
  one-line file when `--key-pass file:` points at the same path - give it two lines for that form.

Proved Dec 19: the base64 from the vault decodes to bytes identical to the live keystore, a full build signed
with the restored copy passes `apksigner verify`, and its certificate matches the published APK.
