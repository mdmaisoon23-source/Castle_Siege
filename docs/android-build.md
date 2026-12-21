# Building the Android arm64 APK on a rebuildable box

The box is wiped by a rebuild, so everything below has to be re-created. Two cores, and each
shell call is capped at two minutes, so nothing long-running survives a call: the configure step
must fit in one call and the native compile resumes across calls.

## 1. Toolchain (once per box rebuild), all under /workspace/tc
- JDK 17: Adoptium `jdk-17.0.21.1+2` -> /workspace/tc/jdk-17.0.21.1+2
- NDK r27c: `android-ndk-r27c-linux.zip` -> /workspace/tc/android-ndk-r27c
- build-tools: `build-tools_r34-linux.zip` unpacks to `android-14`; rename to
  /workspace/tc/sdk/build-tools/34.0.0 (leave no other directory under build-tools, the script
  picks the last one by version sort)
- platform: `platform-34-ext7_r03.zip` -> /workspace/tc/sdk/platforms/android-34/android.jar
- `sdkmanager` is broken on this box (ClassNotFoundException). Fetch the zips directly and delete
  them afterwards; they are over 1 GB together and /workspace has a 1 GB budget.
- SDL2 source: `git clone --depth 1 --branch release-2.30.9 https://github.com/libsdl-org/SDL.git /workspace/sdl-src`

## 2. Signing key
Materialise the release keystore from the vault with `tools vault write-file` (item
"Castle Siege release keystore (base64 backup)" is the base64 copy; the plain key and its password
are separate items). The build script's defaults are CASTLE_KS and CASTLE_KS_PASS_FILE pointing at
the vault paths under /home/sandbox/.vault/. Never print, echo or commit either file, and delete the
copied token/key files when the build is done. Cert must be 99:E6:3B:9C:...:43:22 (release key).

## 3. Configure (must finish inside one call)
Cold configure for Android takes 70-120s on two cores and a killed configure starts over, so the
SDL libc/math checks are pre-seeded from /workspace/cfgflags.txt (every function bionic really has,
as -DHAVE_<NAME>=1). Configure once, then it is cached:

    cd /workspace/Castle_Siege
    env FETCHCONTENT_SOURCE_DIR_SDL2=/workspace/sdl-src cmake -S . -B build-android \
      -DCMAKE_TOOLCHAIN_FILE=/workspace/tc/android-ndk-r27c/build/cmake/android.toolchain.cmake \
      -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-21 -DCMAKE_BUILD_TYPE=Release \
      $(cat /workspace/cfgflags.txt)

If build-android/CMakeCache.txt is missing after a call, the configure was killed: delete
build-android and retry. A cache that was configured for the host (the link line shows /usr/bin/c++
and libSDL2-2.0.so.0) is a dead cache - delete it, never build from it.

## 4. Build, package and sign
    env FETCHCONTENT_SOURCE_DIR_SDL2=/workspace/sdl-src \
      ANDROID_NDK=/workspace/tc/android-ndk-r27c ANDROID_SDK=/workspace/tc/sdk \
      JAVAC=/workspace/tc/jdk-17.0.21.1+2/bin/javac KEYTOOL=/workspace/tc/jdk-17.0.21.1+2/bin/keytool \
      ABI=arm64-v8a bash scripts/build_android_apk.sh

Output: build-android-apk/CastleSiege.apk. Re-running the script is safe: configure is cached and
the native compile continues where the last call stopped.

## 5. Check before publishing
    /workspace/tc/sdk/build-tools/34.0.0/aapt2 dump badging build-android-apk/CastleSiege.apk | head -1
    /workspace/tc/jdk-17.0.21.1+2/bin/keytool -printcert -jarfile build-android-apk/CastleSiege.apk
    unzip -l build-android-apk/CastleSiege.apk | grep lib/arm64-v8a

## Builds so far
- 0.9 2026-12-21b, asset 915576453 (CastleSiege-android-arm64-emulator-verified-only.apk),
  13,508,706 bytes. No battle-loss fix, no import guard. Superseded.
- 0.9 2026-12-21c, asset 916417376 (CastleSiege-android-arm64-0.9-2026-12-21c.apk),
  13,520,994 bytes, sha256 65dbe18deeae73a7bbf806f976dadcb3d2d94c540f2f0a996802f25948bf3ee9,
  versionCode 202612213. Has the battle-loss fix and the IMPORT SAVE guard. Never run on a phone.

## Verify the version string inside the binary, not just the manifest

The version shown on the Settings screen comes from src/game/Version.h, which only SettingsScene.cpp
includes, while android:versionName comes from the manifest. On this box an edit to Version.h did not
always update its mtime, so make skipped SettingsScene.cpp and the APK shipped the previous version
string: 21d, 21e, 21f and 21g all read "0.9 2026-12-21c" on the Settings screen even though their
manifests were right. The build script now touches Version.h and SettingsScene.cpp before building,
and every build should be checked with:

    unzip -p build-android-apk/CastleSiege.apk lib/arm64-v8a/libmain.so > /tmp/m.so
    strings /tmp/m.so | grep -o '0\.9  2026-12-2[0-9][a-z]' | sort | uniq -c
