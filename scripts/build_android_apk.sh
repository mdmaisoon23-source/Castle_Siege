#!/usr/bin/env bash
# Builds a debug-signed Castle Siege APK without Gradle.
# Needs: the Android NDK, an Android SDK with build-tools + a platform (for android.jar), a JDK,
# and network access the first time (CMake fetches SDL2).
#
#   ANDROID_NDK=/path/to/android-ndk-r27 \
#   ANDROID_SDK=/path/to/sdk \
#   JAVAC=/path/to/jdk/bin/javac \
#   scripts/build_android_apk.sh
#
# Output: build-android-apk/CastleSiege.apk
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${ANDROID_NDK:?set ANDROID_NDK to an NDK install}"
: "${ANDROID_SDK:?set ANDROID_SDK to an SDK install containing build-tools/ and platforms/}"
JAVAC="${JAVAC:-javac}"
KEYTOOL="${KEYTOOL:-keytool}"
ABI="${ABI:-arm64-v8a}"
ANDROID_PLATFORM="${ANDROID_PLATFORM:-android-21}"
BUILD="${BUILD_DIR:-$ROOT/build-android}"
WORK="${WORK_DIR:-$ROOT/build-android-apk}"

BT="$(ls -d "$ANDROID_SDK"/build-tools/* | sort -V | tail -1)"
PLATFORM_JAR="$(ls "$ANDROID_SDK"/platforms/*/android.jar | sort -V | tail -1)"
echo "build-tools: $BT"
echo "android.jar: $PLATFORM_JAR"

echo "== 1/7 configure + build the native library ($ABI)"
# The version string lives in src/game/Version.h and is only compiled into SettingsScene.cpp. An
# edit to that header did not always update its mtime on this box, make then skipped the file and
# the APK shipped the previous version string while the manifest said the new one. Touch both so the
# string in the binary always matches the manifest.
touch "$ROOT/src/game/Version.h" "$ROOT/src/game/SettingsScene.cpp"
cmake -S "$ROOT" -B "$BUILD" \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$ABI" -DANDROID_PLATFORM="$ANDROID_PLATFORM" -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "$BUILD" -j"$(nproc)" > /dev/null
SDL_LIB="$(find "$BUILD" -name libSDL2.so | head -1)"
ls -l "$BUILD/libmain.so" "$SDL_LIB"

echo "== 2/7 stage java sources"
rm -rf "$WORK"; mkdir -p "$WORK/classes" "$WORK/dex" "$WORK/lib/$ABI"
cp -r "$ROOT/android/app/src/main/java/." "$WORK/java"
SDL_JAVA="$BUILD/_deps/sdl2-src/android-project/app/src/main/java/org/libsdl/app"
if [ -d "$SDL_JAVA" ]; then
    mkdir -p "$WORK/java/org/libsdl"
    cp -r "$SDL_JAVA" "$WORK/java/org/libsdl/app"
else
    echo "!! SDL java bridge missing at $SDL_JAVA (run scripts/fetch_sdl_android.sh first)"; exit 1
fi

echo "== 3/7 compile java"
find "$WORK/java" -name '*.java' > "$WORK/sources.txt"
"$JAVAC" --release 8 -encoding UTF-8 -nowarn -classpath "$PLATFORM_JAR" -d "$WORK/classes" @"$WORK/sources.txt"

echo "== 4/7 dex"
find "$WORK/classes" -name '*.class' > "$WORK/classes.txt"
"$BT/d8" --lib "$PLATFORM_JAR" --min-api 21 --output "$WORK/dex" @"$WORK/classes.txt"

echo "== 5/7 package resources, dex and native libraries"
# the launcher icon set lives in android/app/src/main/res, so it has to be compiled and linked in
"$BT/aapt2" compile --dir "$ROOT/android/app/src/main/res" -o "$WORK/res.zip"
# aapt2 wants the package in the manifest; Gradle's namespace supplies it, so inject it here only.
sed 's|<manifest \(xmlns:android="[^"]*"\)|<manifest \1 package="org.instinct.castlesiege"|' \
    "$ROOT/android/app/src/main/AndroidManifest.xml" > "$WORK/AndroidManifest.xml"
"$BT/aapt2" link -o "$WORK/base.apk" -I "$PLATFORM_JAR" \
    --manifest "$WORK/AndroidManifest.xml" \
    -R "$WORK/res.zip" --auto-add-overlay \
    -A "$ROOT/assets" --min-sdk-version 21 --target-sdk-version 34
cp "$BUILD/libmain.so" "$SDL_LIB" "$WORK/lib/$ABI/"
CXX_SHARED="$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so"
[ -f "$CXX_SHARED" ] && cp "$CXX_SHARED" "$WORK/lib/$ABI/"
python3 - "$WORK" <<'PY'
import os, sys, zipfile
work = sys.argv[1]
apk = os.path.join(work, "base.apk")
with zipfile.ZipFile(apk, "a", zipfile.ZIP_DEFLATED) as z:
    z.write(os.path.join(work, "dex", "classes.dex"), "classes.dex")
    for root, _, files in os.walk(os.path.join(work, "lib")):
        for f in files:
            p = os.path.join(root, f)
            z.write(p, os.path.relpath(p, work))
print("added dex + native libraries")
PY

echo "== 6/7 align"
"$BT/zipalign" -f 4 "$WORK/base.apk" "$WORK/aligned.apk"

echo "== 7/7 sign"
# Signed with the user's PRIVATE release key, kept outside the repository. Never sign with a key
# that is in the repo (or in its history): Castle_Siege is public, so such a key is public and
# anyone could forge an update. Every build from here on uses this same key, so each APK installs
# over the previous one.
KS="${CASTLE_KS:-/home/sandbox/.vault/castle-release/castle-release.keystore}"
KSPASSFILE="${CASTLE_KS_PASS_FILE:-/home/sandbox/.vault/castle-release/password}"
if [ ! -f "$KS" ] || [ ! -f "$KSPASSFILE" ]; then
    echo "ERROR: private release keystore or password file missing ($KS / $KSPASSFILE)" >&2
    echo "Refusing to sign. Do not fall back to a repo keystore or a generated key." >&2
    exit 1
fi
KSPASS="$(cat "$KSPASSFILE")"
"$BT/apksigner" sign --ks "$KS" --ks-pass "pass:$KSPASS" --key-pass "pass:$KSPASS" \
    --out "$WORK/CastleSiege.apk" "$WORK/aligned.apk"
"$BT/apksigner" verify "$WORK/CastleSiege.apk" && echo "signature ok"
echo "== signing certificate"
"$BT/apksigner" verify --print-certs "$WORK/CastleSiege.apk" | grep -E "SHA-256 digest" | head -1
ls -l "$WORK/CastleSiege.apk"
