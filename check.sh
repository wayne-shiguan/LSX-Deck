#!/bin/bash
# No hardware, speaker commands or library edits. Run after ./build.sh.
set -euo pipefail
cd "$(dirname "$0")"
PY=build/airenv/bin/python
test -x "$PY" || { echo 'Run ./build.sh first.' >&2; exit 1; }
dir=$(mktemp -d "$PWD/build/checks.XXXXXX")
native=(/usr/bin/clang++ -std=c++17 -O2 -fobjc-arc -framework Cocoa -framework CoreAudio -framework AVFoundation -framework ApplicationServices)
for check in player_policy startup mixer recovery pipe_recovery; do
    "${native[@]}" "checks/$check.mm" -o "$dir/$check"
    "$dir/$check"
done
"$PY" -I -B checks/transport_sandbox.py
/usr/bin/clang++ -std=c++17 -O2 checks/sound.cpp -o "$dir/sound"
"$dir/sound"
for check in profile controls presets timing_stress longplay verify_alac; do
    "$PY" -I -B "checks/$check.py"
done
if [[ "${1:-}" == "--panel" || "${1:-}" == "--stress-meters" ]]; then
    "${native[@]}" -DMIXER_PROOF src/Deck.mm -o "$dir/panel"
    "$dir/panel" "$1"
fi
