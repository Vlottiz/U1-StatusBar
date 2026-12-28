#!/bin/sh
# Needs ArduinoJson in lib/ or .pio/libdeps (run "pio run" once first).
cd "$(dirname "$0")/.." || exit 1
J=$(ls -d lib/ArduinoJson/src .pio/libdeps/*/ArduinoJson/src 2>/dev/null | head -1)
g++ -std=c++17 -Itools/wasm_shim -Isrc -I"$J" tests/steps_test.cpp -o build/steps_test && build/steps_test
