#!/bin/sh
# Build and run the tests on this computer. Needs only a C++17 compiler.
set -e
cd "$(dirname "$0")"
mkdir -p bin
CXX="${CXX:-c++}"

"$CXX" -std=c++17 -Wall -Wextra -o bin/test_protocol test_protocol.cpp
./bin/test_protocol

C=../components/dav_rf
"$CXX" -std=c++17 -Wall -Wextra -Wno-unused-parameter -I stubs -o bin/test_component \
  test_component.cpp "$C/dav_rf.cpp" "$C/fan/dav_rf_fan.cpp" "$C/light/dav_rf_light.cpp" \
  "$C/switch/dav_rf_tree_switch.cpp" "$C/button/dav_rf_button.cpp"
./bin/test_component
