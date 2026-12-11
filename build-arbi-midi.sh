#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build ARBI MIDI, the SMK-37 Elite controller firmware (firmware/arbi_midi/), with build.sh's toolchain.
#   ./build-arbi-midi.sh               -> build/arbi-midi-smk37-elite.fwsc (identity SMK-37 Elite_900)
#   JIELI_TOOLCHAIN  JieLi Linux toolchain (default: ~/.jieli/toolchain)
#   AC79_SDK         JieLi AC79 SDK files (default: ~/ac79 if it has cfg_tool.bin, else ~/fw-AC79_AIoT_SDK)
# ARBI MPE 1 SMK37 (./build.sh) is a separate build; this one never writes its files in build/.
set -e
cd "$(dirname "$0")"
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
if [ -z "$AC79_SDK" ]; then
    if [ -f "$HOME/ac79/cpu/wl82/tools/cfg_tool.bin" ]; then AC79_SDK="$HOME/ac79"; else AC79_SDK="$HOME/fw-AC79_AIoT_SDK"; fi
fi
export AC79_SDK
PY="${PYTHON:-python3}"

"$PY" -c 'import PIL' 2>/dev/null || { echo "build-arbi-midi.sh: $PY has no Pillow (pip3 install Pillow)"; exit 1; }
[ -x "$JIELI_TOOLCHAIN/pi32v2/bin/clang" ] || { echo "build-arbi-midi.sh: no toolchain in $JIELI_TOOLCHAIN (run tools/get_toolchain.sh)"; exit 1; }
[ -f "$AC79_SDK/cpu/wl82/tools/uboot.boot" ] || { echo "build-arbi-midi.sh: no JieLi AC79 SDK in $AC79_SDK"; exit 1; }
if [ "$(uname -s)" != Linux ] || [ "$(uname -m)" != x86_64 ]; then
    docker info >/dev/null 2>&1 || { echo "build-arbi-midi.sh: Docker is not running"; exit 1; }
fi
exec "$PY" tools/build_arbi_midi.py "$@"
