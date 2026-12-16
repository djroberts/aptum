#!/usr/bin/env bash
# Build the Aptum VST3 and install it into the user VST3 folder.
#
#   ./build.sh            Release build + install
#   ./build.sh debug      Debug build + install
#   ./build.sh clean      Remove the build directory first, then Release build
#
# Env overrides:
#   JUCE_DIR=/path/to/JUCE      JUCE checkout (default ~/projects/audio/JUCE, else fetched)
#   UNIVERSAL=1                 Build arm64 + x86_64

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$ROOT/build"
CONFIG="Release"
PLUGIN_NAME="Aptum"
VST3_DEST="$HOME/Library/Audio/Plug-Ins/VST3"

for arg in "$@"; do
    case "$arg" in
        debug|Debug)   CONFIG="Debug" ;;
        release)       CONFIG="Release" ;;
        clean)         echo "==> Cleaning $BUILD_DIR"; rm -rf "$BUILD_DIR" ;;
        *) echo "Unknown argument: $arg"; exit 1 ;;
    esac
done

# Locate cmake (Homebrew is often not on PATH in non-login shells)
CMAKE="$(command -v cmake || true)"
if [[ -z "$CMAKE" ]]; then
    for c in /opt/homebrew/bin/cmake /usr/local/bin/cmake /Applications/CMake.app/Contents/bin/cmake; do
        [[ -x "$c" ]] && CMAKE="$c" && break
    done
fi
[[ -z "$CMAKE" ]] && { echo "cmake not found - install it (brew install cmake)"; exit 1; }

CMAKE_ARGS=(-S "$ROOT" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$CONFIG")
[[ -n "${JUCE_DIR:-}" ]] && CMAKE_ARGS+=(-DJUCE_DIR="$JUCE_DIR")
[[ "${UNIVERSAL:-0}" == "1" ]] && CMAKE_ARGS+=(-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64")

if command -v ninja >/dev/null 2>&1 && [[ ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
    CMAKE_ARGS+=(-G Ninja)
fi

echo "==> Configuring ($CONFIG)"
"$CMAKE" "${CMAKE_ARGS[@]}"

echo "==> Building ${PLUGIN_NAME}_VST3"
"$CMAKE" --build "$BUILD_DIR" --config "$CONFIG" --target "${PLUGIN_NAME}_VST3" -j "$(sysctl -n hw.ncpu)"

BUNDLE="$BUILD_DIR/${PLUGIN_NAME}_artefacts/$CONFIG/VST3/${PLUGIN_NAME}.vst3"
[[ -d "$BUNDLE" ]] || { echo "Build output not found: $BUNDLE"; exit 1; }

echo "==> Installing to $VST3_DEST"
mkdir -p "$VST3_DEST"
rm -rf "$VST3_DEST/${PLUGIN_NAME}.vst3"
cp -R "$BUNDLE" "$VST3_DEST/"

# Ad-hoc sign so hosts on Apple Silicon will load it
codesign --force --deep --sign - "$VST3_DEST/${PLUGIN_NAME}.vst3" >/dev/null 2>&1 || true

echo "==> Done: $VST3_DEST/${PLUGIN_NAME}.vst3"
