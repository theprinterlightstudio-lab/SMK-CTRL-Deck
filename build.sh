#!/bin/bash
# ARBI MIDI Firmware Build Script

set -e

# Environment setup
export PYTHON=python3
export JIELI_TOOLCHAIN=$HOME/.jieli/toolchain
export AC79_SDK=$HOME/fw-AC79_AIoT_SDK
export JIELI_DOCKER=0

# Get model from argument or default to all
MODEL_ARG=${1:-all}

echo ""
echo "===== ARBI MIDI Firmware Build ====="
echo ""

# Build variants
if [ "$MODEL_ARG" = "all" ]; then
    echo "[i] Building all variants (elite, pro, mke)..."
    echo ""

    for model in elite pro mke; do
        echo "Building $model..."
        MODEL=$model python3 tools/build_arbi_midi.py
        echo ""
    done

    echo "[OK] All builds complete!"
    echo ""
    ls -lh build/arbi-midi-smk37-*.fwsc
else
    echo "[i] Building $MODEL_ARG variant..."
    MODEL=$MODEL_ARG python3 tools/build_arbi_midi.py

    echo ""
    echo "[OK] Build complete!"
    echo ""
    ls -lh build/arbi-midi-smk37-$MODEL_ARG.fwsc
fi

echo ""
echo "✓ Firmware ready in build/ folder"
