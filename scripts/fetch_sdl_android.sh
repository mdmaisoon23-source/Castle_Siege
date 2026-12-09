#!/usr/bin/env bash
# Copies SDL2's Java bridge (org.libsdl.app.SDLActivity) into the Android project.
# The native SDL2 library is fetched by CMake (FetchContent) at build time; the Java side is
# not, so this script pulls the same pinned release and copies the sources gradle needs.
set -euo pipefail
TAG="release-2.30.9"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/android/app/src/main/java/org/libsdl"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

echo "Fetching SDL2 $TAG ..."
git clone --depth 1 --branch "$TAG" https://github.com/libsdl-org/SDL.git "$TMP/SDL"

mkdir -p "$DEST"
cp -r "$TMP/SDL/android-project/app/src/main/java/org/libsdl/app" "$DEST/"
echo "Copied SDL Java bridge to $DEST/app"
echo "Now build with:  cd android && ./gradlew assembleDebug"
