#!/bin/sh
# Only needed after changing src/effects.cpp. Needs: pip install ziglang
cd "$(dirname "$0")/.." && python3 -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -Oz -s -fno-exceptions -fno-rtti -std=c++17 \
  -Itools/wasm_shim -Isrc tools/fx_wasm.cpp -o web/fx.wasm && ls -l web/fx.wasm
