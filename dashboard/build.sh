#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
"${WASI_SDK_PATH:-.tools/wasi}/bin/clang++" -std=c++17 -Oz -fno-exceptions -fno-threadsafe-statics -mexec-model=reactor -Wl,--export=preview -Wl,--export=background -Wl,--strip-all -Ifirmware/components/artpanel dashboard/preview.cpp -o build/clock.wasm
cp build/clock.wasm dashboard/clock.wasm
chmod 644 dashboard/clock.wasm
node dashboard/bundle.mjs
