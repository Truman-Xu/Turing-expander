#!/bin/zsh
# Usage: ./flash.sh [path/to/file.uf2]   (defaults to the Turing Machine build)
# Put the Computer in loader mode first (hold button behind main knob, tap Reset/Load).
UF2="${1:-$(dirname $0)/firmware/build/TuringForWorkshop.uf2}"
[[ -f "$UF2" ]] || { echo "No UF2 at $UF2"; exit 1; }
echo "Waiting for RPI-RP2 drive..."
for i in {1..60}; do [[ -d /Volumes/RPI-RP2 ]] && break; sleep 1; done
[[ -d /Volumes/RPI-RP2 ]] || { echo "RPI-RP2 not found — enter loader mode and retry"; exit 1; }
cp -X "$UF2" /Volumes/RPI-RP2/ && echo "Flashed $(basename $UF2). (Ignore macOS 'not ejected properly'.)"
