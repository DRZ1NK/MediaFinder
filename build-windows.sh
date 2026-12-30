#!/usr/bin/env bash
# Run in the "MSYS2 UCRT64" shell. Makes a folder you can copy anywhere: dist/
set -euo pipefail
cd "$(dirname "$0")"

cmake -S . -B build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-windows

rm -rf dist
mkdir dist
cp build-windows/mediafinder.exe dist/
windeployqt6 --release dist/mediafinder.exe

# windeployqt only copies Qt. Add the other DLLs (libsodium, FFmpeg, compiler runtime, ...).
find dist -name '*.exe' -o -name '*.dll' | xargs ldd | awk '/\/ucrt64\//{print $3}' | sort -u |
    xargs -I{} cp -n {} dist/ || true
echo "Built: dist/mediafinder.exe"
