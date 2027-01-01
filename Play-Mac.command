#!/bin/bash
# A local developer build. All cartridge data stays on this Mac.
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
[ "$(uname -s)" = Darwin ] || { echo "Run this launcher on macOS." >&2; exit 1; }
for tool in git python3 cmake ninja glslangValidator spirv-cross xcrun; do
    command -v "$tool" >/dev/null || {
        echo "Missing $tool. Install Xcode, then run brew install cmake ninja glslang spirv-cross" >&2
        exit 1
    }
done
xcrun -sdk macosx --find metal >/dev/null || { echo 'Install the Metal Toolchain in Xcode > Settings > Components.' >&2; exit 1; }

pin=beb4c571e256dd5b59a7cddc3982976b5610b665
engine="$root/build/nativeshvc-$pin"
mkdir -p build
if [ ! -e "$engine/.git" ]; then
    git init -q "$engine"
fi
if ! git -C "$engine" cat-file -e "$pin^{commit}" 2>/dev/null; then
    git -C "$engine" fetch --depth 1 https://github.com/jeff-strutb/nativeshvc.git "$pin"
fi
git -C "$engine" checkout -q --detach "$pin"
ct="$root/native/ct"
data="$ct/assets/game.dat"
app="$root/build/mac/ct.app"
if [ "${1:-}" = --compile-only ]; then
    # CI compiles and links the app and shaders without any cartridge data.
    [ ! -e "$data" ] && [ ! -e "$app" ] || { echo 'Use a fresh checkout for CI.' >&2; exit 1; }
    mkdir -p "$ct/assets"
    touch "$data"
    trap 'rm -f "$data" "$app/Contents/Resources/game.dat"' EXIT
elif [ ! -s "$data" ]; then
    python3 native/ct/tools/mac_cartridges.py
    python3 native/ct/tools/convert.py
fi
cmake -S native/ct -B build/mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DNSHVC_ROOT="$engine" -DNSHVC_HOST=macos -DNSHVC_RENDER=metal
cmake --build build/mac --target ct
if [ "${1:-}" = --compile-only ]; then exit 0; fi
# CMake's post-link copy does not run on a data-only update.
if ! cmp -s "$data" "$app/Contents/Resources/game.dat"; then
    cp "$data" "$app/Contents/Resources/game.dat"
fi
codesign --force --sign - "$app"
if [ "${1:-}" = --check ]; then
    python3 native/ct/tools/mac_audio_check.py "$app/Contents/MacOS/ct"
else
    open "$app"
fi
