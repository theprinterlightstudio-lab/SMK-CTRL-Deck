#!/bin/bash
#
# Firmware WASM Build Script
# Compiles firmware/arbi_midi to WebAssembly for browser execution
#
# Usage: ./web/emu/build.sh
# Output: web/emu/felucca.wasm
#

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$(dirname "$SCRIPT_DIR")")"
BUILD_DIR="$PROJECT_ROOT/build/wasm"
OUTPUT="$SCRIPT_DIR/felucca.wasm"

echo "=== Firmware WASM Build ==="
echo "Project: $PROJECT_ROOT"
echo "Output: $OUTPUT"
echo ""

# Check for required tools
echo "Checking dependencies..."

if ! command -v emcc &> /dev/null; then
  echo "ERROR: emcc (Emscripten compiler) not found"
  echo "Install: https://emscripten.org/docs/getting_started/downloads.html"
  exit 1
fi

if ! command -v wasm-opt &> /dev/null; then
  echo "WARNING: wasm-opt not found (optimization skipped)"
  HAVE_WASM_OPT=0
else
  HAVE_WASM_OPT=1
fi

echo "✓ emcc found: $(emcc --version | head -1)"
test $HAVE_WASM_OPT -eq 1 && echo "✓ wasm-opt found"
echo ""

# Create build directory
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

echo "=== Stage 1: Compile Firmware to WASM ==="

# Compile firmware C source to WASM
# This assumes:
# - Firmware has web entry points (web_*, _initialize, etc.)
# - Firmware compiles with Emscripten
# - Single translation unit or pre-compiled object files

FIRMWARE_SRCS="$PROJECT_ROOT/firmware/arbi_midi/*.c"

emcc \
  -O3 \
  -s WASM=1 \
  -s TOTAL_MEMORY=65536 \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s EXPORTED_FUNCTIONS='["_initialize","_malloc","_free","_web_tick","_web_boot","_web_master","_web_button_down","_web_button_up","_web_key_down","_web_key_up","_web_knob_turn","_web_midi_rx","_web_sysex_in","_web_sysex_out","_web_get_fb","_web_get_leds","_web_get_cards","_web_nor_erase"]' \
  -s EXPORTED_RUNTIME_METHODS='["cwrap","getValue","setValue"]' \
  -I "$PROJECT_ROOT/firmware/hal" \
  -I "$PROJECT_ROOT/firmware/src" \
  $FIRMWARE_SRCS \
  -o felucca_raw.js

echo "✓ Compilation complete"
echo ""

# Convert JS/WASM to pure WASM
echo "=== Stage 2: Extract WASM ==="

if [ ! -f "felucca_raw.wasm" ]; then
  echo "ERROR: WASM file not generated"
  exit 1
fi

# If we need JS glue code, keep it; otherwise just use WASM
if [ -f "felucca_raw.js" ]; then
  echo "✓ Found JS glue code (felucca_raw.js)"
fi

cp felucca_raw.wasm felucca.wasm
echo "✓ WASM extracted: felucca.wasm"
echo ""

# Optimize if available
echo "=== Stage 3: Optimize ==="

if [ $HAVE_WASM_OPT -eq 1 ]; then
  wasm-opt -O3 felucca.wasm -o felucca.wasm
  echo "✓ Optimized with wasm-opt"
else
  echo "⚠ Skipping optimization (wasm-opt not found)"
fi

echo ""

# Check size
SIZE=$(wc -c < felucca.wasm)
SIZE_KB=$((SIZE / 1024))

echo "=== Build Complete ==="
echo "Output: $OUTPUT"
echo "Size: $SIZE_KB KB ($SIZE bytes)"
echo ""

if [ $SIZE_KB -gt 2048 ]; then
  echo "⚠ WARNING: WASM binary is large (>2MB)"
  echo "  Consider: strip symbols, reduce features, use LTO"
fi

# Copy to output location
cp felucca.wasm "$OUTPUT"

echo "✓ Copied to: $OUTPUT"
echo ""
echo "Next: Load in browser with FirmwareHost.load()"
