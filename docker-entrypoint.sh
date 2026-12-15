#!/bin/bash
# ARBI MIDI Docker Build Entrypoint
# Handles building firmware for specified variants inside Docker container

set -e

# Color codes
RED='\033[0;31m'
GREEN='\033[0;32m'
BLUE='\033[0;36m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Functions
print_success() { echo -e "${GREEN}[✓]${NC} $@"; }
print_error() { echo -e "${RED}[✗]${NC} $@"; }
print_info() { echo -e "${BLUE}[i]${NC} $@"; }
print_warning() { echo -e "${YELLOW}[!]${NC} $@"; }

# Configuration
BUILD_DIR="/app/build"
MODELS=()
MODEL_ARG="${1:-elite}"

# Parse arguments
case "$MODEL_ARG" in
    elite|pro|mke)
        MODELS=("$MODEL_ARG")
        ;;
    all)
        MODELS=("elite" "pro" "mke")
        ;;
    *)
        print_error "Unknown model: $MODEL_ARG"
        echo "Usage: docker run arbi-midi-build [elite|pro|mke|all]"
        exit 1
        ;;
esac

print_info "Docker Build Environment for ARBI MIDI"
echo ""

# 1. Verify environment
print_info "Verifying build environment..."

if ! command -v python3 &> /dev/null; then
    print_error "Python 3 not found"
    exit 1
fi
print_success "Python: $(python3 --version)"

if ! python3 -c "import PIL" 2>/dev/null; then
    print_error "Pillow not installed"
    exit 1
fi
print_success "Pillow: $(python3 -c 'import PIL; print(PIL.__version__)')"

if [ ! -f "$JIELI_TOOLCHAIN/pi32v2/bin/clang" ]; then
    print_error "JieLi Toolchain not found: $JIELI_TOOLCHAIN"
    exit 1
fi
print_success "JieLi Toolchain: $JIELI_TOOLCHAIN"

if [ ! -d "$AC79_SDK" ]; then
    print_warning "AC79 SDK not found: $AC79_SDK"
    print_warning "Build may fail if SDK is required"
fi
print_info "AC79 SDK: $AC79_SDK"

echo ""

# 2. Build variants
SUCCESS_COUNT=0
FAIL_COUNT=0

for MODEL in "${MODELS[@]}"; do
    print_info "Building $MODEL variant..."

    export MODEL
    export PYTHON=python3
    export JIELI_TOOLCHAIN
    export AC79_SDK

    BUILD_START=$(date +%s)

    if python3 tools/build_arbi_midi.py; then
        BUILD_END=$(date +%s)
        BUILD_TIME=$((BUILD_END - BUILD_START))

        FIRMWARE_FILE="$BUILD_DIR/arbi-midi-smk37-${MODEL}.fwsc"

        if [ -f "$FIRMWARE_FILE" ]; then
            FILE_SIZE=$(stat -f%z "$FIRMWARE_FILE" 2>/dev/null || stat -c%s "$FIRMWARE_FILE" 2>/dev/null || echo "unknown")
            FILE_SIZE_KB=$((FILE_SIZE / 1024))

            print_success "$MODEL build completed"
            echo "  File: arbi-midi-smk37-${MODEL}.fwsc ($FILE_SIZE_KB KB)"
            echo "  Time: ${BUILD_TIME}s"
            ((SUCCESS_COUNT++))
        else
            print_error "Firmware file not created: $FIRMWARE_FILE"
            ((FAIL_COUNT++))
        fi
    else
        print_error "Build failed for $MODEL variant"
        ((FAIL_COUNT++))
    fi

    echo ""
done

# 3. Summary
echo "════════════════════════════════════════════════════════════"
print_info "Build Summary"
echo "════════════════════════════════════════════════════════════"
echo ""
echo -e "${GREEN}✓ Success: $SUCCESS_COUNT${NC}"
echo -e "${RED}✗ Failed:  $FAIL_COUNT${NC}"
echo ""

if [ -f "$BUILD_DIR"/arbi-midi-smk37-*.fwsc ]; then
    print_info "Firmware packages:"
    ls -lh "$BUILD_DIR"/arbi-midi-smk37-*.fwsc | awk '{print "  • " $9 " (" $5 ")"}'
fi

echo ""

if [ $FAIL_COUNT -eq 0 ]; then
    print_success "All builds completed successfully!"
    exit 0
else
    print_error "Some builds failed!"
    exit 1
fi
