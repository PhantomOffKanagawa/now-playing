#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
for side in 32 64; do
  name=clock
  if [ "$side" = 64 ]; then name=clock64; fi
"${WASI_SDK_PATH:-.tools/wasi}/bin/clang++" -DARTPANEL_SIDE="$side" -std=c++17 -Oz -fno-exceptions -fno-threadsafe-statics -mexec-model=reactor -Wl,--export=preview -Wl,--export=background -Wl,--strip-all -Ifirmware/components/artpanel dashboard/preview.cpp -o build/$name.wasm
cp build/$name.wasm dashboard/$name.wasm
chmod 644 dashboard/$name.wasm
done
node dashboard/bundle.mjs
