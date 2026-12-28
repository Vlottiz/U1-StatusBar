#!/bin/sh
# Needs ArduinoJson in lib/ or .pio/libdeps (run "pio run" once first).
cd "$(dirname "$0")/.." || exit 1
J=$(ls -d lib/ArduinoJson/src .pio/libdeps/*/ArduinoJson/src 2>/dev/null | head -1)
g++ -std=c++17 -Itools/wasm_shim -Isrc -I"$J" tests/steps_test.cpp -o build/steps_test && build/steps_test
R1=$?
g++ -std=c++17 -Itests -Isrc -I"$J" tests/ports_test.cpp -o build/ports_test || exit 1
python3 tests/ports_server.py >/dev/null & P=$!
sleep 1; build/ports_test; R2=$?
kill $P
g++ -std=c++17 -Itools/wasm_shim -Isrc -I"$J" tests/night_test.cpp -o build/night_test && build/night_test; R3=$?
exit $((R1 + R2 + R3))
