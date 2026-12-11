#!/bin/sh
# ARBI MIDI host test (learn, the settings record, the screens). Needs gcc and the generated fonts: run
# ./build-arbi-midi.sh once first (build/arbi-midi/gen). Screens: build/arbi-midi/screens/*.ppm (+ .png with PIL).
set -e
cd "$(dirname "$0")/../../.."
OUT=build/arbi-midi/test
mkdir -p "$OUT" build/arbi-midi/screens
gcc -std=gnu11 -O1 -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable \
    -Ifirmware/src -Ifirmware/arbi_midi -Ibuild/arbi-midi/gen firmware/arbi_midi/test/am_test.c -o "$OUT/am_test"
"$OUT/am_test" build/arbi-midi/screens
python3 -c "
import glob
try:
    from PIL import Image
except ImportError:
    raise SystemExit(0)
for f in glob.glob('build/arbi-midi/screens/*.ppm'):
    Image.open(f).resize((480, 480), Image.NEAREST).save(f[:-4] + '.png')
"
