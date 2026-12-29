#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -ne 2 ]; then
  echo "usage: tests/run_portable.sh /path/to/GoWR.exe /path/to/decompressed_r_ui.wad"
  exit 1
fi
exe="$(realpath "$1")"; raw="$(realpath "$2")"
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
flags=(-std=c++17 -O2 -Wall -Wextra -Werror -pthread -Isrc)
for t in test_signatures test_state test_menu test_math test_primitives test_settings; do
  g++ "${flags[@]}" "tests/$t.cpp" -o "$tmp/$t"
done
g++ "${flags[@]}" -DNC_TEST_RETURN_ADDRESS tests/test_integration.cpp src/Fov.cpp src/Orbit.cpp src/Cinematics.cpp -o "$tmp/test_integration"
"$tmp/test_state"
"$tmp/test_math"
"$tmp/test_primitives"
"$tmp/test_settings"
"$tmp/test_integration" "$exe"
"$tmp/test_signatures" "$exe"
"$tmp/test_menu" "$raw" "$tmp/menu.luac"
python3 tools/verify_menu.py "$raw" "$tmp/menu.luac"
