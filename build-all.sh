#!/bin/bash
# ARBI MIDI Build Script for Linux/macOS
#
# Usage:
#   ./build-all.sh                      # Build Elite
#   ./build-all.sh --model pro          # Build Pro
#   ./build-all.sh --model mke          # Build MKE
#   ./build-all.sh --all                # Build all variants
#   ./build-all.sh --all --verbose      # With detailed output
#   ./build-all.sh --clean --all        # Clean and rebuild

set -e

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
BLUE='\033[0;36m'
YELLOW='\033[1;33m'
NC='\033[0m'

# Functions
print_success() { echo -e "${GREEN}[✓]${NC} $@"; }
print_error() { echo -e "${RED}[✗]${NC} $@"; }
print_info() { echo -e "${BLUE}[i]${NC} $@"; }
print_header() { echo -e "${BLUE}════ $@ ════${NC}"; }

# Configuration
BUILD_DIR="./build"
OUTPUT_PREFIX="arbi-midi-smk37-"
MODELS=()
VERBOSE=false
CLEAN=false

# Parse arguments
while [[ $# -gt 0 ]]; do
    case $1 in
        --model) MODELS=("$2"); shift 2 ;;
        --all) MODELS=("elite" "pro" "mke"); shift ;;
        --verbose) VERBOSE=true; shift ;;
        --clean) CLEAN=true; shift ;;
        --help)
            echo "Usage: $0 [OPTIONS]"
            echo "Options:"
            echo "  --model <name>   Build specific variant: elite, pro, mke"
            echo "  --all            Build all variants"
            echo "  --verbose        Show detailed build output"
            echo "  --clean          Clean build directory first"
            echo "  --help           Show this help message"
            exit 0
            ;;
        *) echo "Unknown option: $1"; exit 1 ;;
    esac
done

# Default to elite if no model specified
if [ ${#MODELS[@]} -eq 0 ]; then
    MODELS=("elite")
fi

# 1. Header
echo ""
print_header "ARBI MIDI Build System"
echo "Build started: $(date '+%Y-%m-%d %H:%M:%S')"
echo ""

# 2. Verify environment
print_info "Verifying build environment..."

if [ ! -f ".env.sh" ]; then
    print_error "Build environment file not found (.env.sh)"
    echo "  → Run: ./setup-build.sh"
    exit 1
fi

source .env.sh
echo ""

# Verify critical paths
if [ ! -f "$JIELI_TOOLCHAIN/pi32v2/bin/clang" ]; then
    print_error "Toolchain not found: $JIELI_TOOLCHAIN"
    exit 1
fi

if [ ! -d "$AC79_SDK" ]; then
    print_error "AC79 SDK not found: $AC79_SDK"
    exit 1
fi

# 3. Clean if requested
if [ "$CLEAN" = true ]; then
    print_info "Cleaning build directory..."
    rm -rf "$BUILD_DIR"
    print_success "Build directory cleaned"
    echo ""
fi

# 4. Create build directory
mkdir -p "$BUILD_DIR"

# 5. Build variants
SUCCESS_COUNT=0
FAIL_COUNT=0

for MODEL in "${MODELS[@]}"; do
    print_header "Building $MODEL variant"
    print_info "Model: $MODEL"
    print_info "Output: $BUILD_DIR/${OUTPUT_PREFIX}${MODEL}.fwsc"
    echo ""

    # Set model environment
    export MODEL

    BUILD_START=$(date +%s)

    if [ "$VERBOSE" = true ]; then
        # Show all output
        if $PYTHON tools/build_arbi_midi.py; then
            BUILD_END=$(date +%s)
            BUILD_TIME=$((BUILD_END - BUILD_START))

            FIRMWARE_FILE="$BUILD_DIR/${OUTPUT_PREFIX}${MODEL}.fwsc"
            if [ -f "$FIRMWARE_FILE" ]; then
                FILE_SIZE=$(($(stat -f%z "$FIRMWARE_FILE" 2>/dev/null || stat -c%s "$FIRMWARE_FILE" 2>/dev/null) / 1024))

                print_success "$MODEL build completed"
                echo "  File: ${OUTPUT_PREFIX}${MODEL}.fwsc ($FILE_SIZE KB)"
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
    else
        # Capture output, show only errors and summary
        if OUTPUT=$($PYTHON tools/build_arbi_midi.py 2>&1); then
            BUILD_END=$(date +%s)
            BUILD_TIME=$((BUILD_END - BUILD_START))

            FIRMWARE_FILE="$BUILD_DIR/${OUTPUT_PREFIX}${MODEL}.fwsc"
            if [ -f "$FIRMWARE_FILE" ]; then
                FILE_SIZE=$(($(stat -f%z "$FIRMWARE_FILE" 2>/dev/null || stat -c%s "$FIRMWARE_FILE" 2>/dev/null) / 1024))

                print_success "$MODEL build completed"
                echo "  File: ${OUTPUT_PREFIX}${MODEL}.fwsc ($FILE_SIZE KB)"
                echo "  Time: ${BUILD_TIME}s"
                ((SUCCESS_COUNT++))
            else
                print_error "Firmware file not created: $FIRMWARE_FILE"
                ((FAIL_COUNT++))
            fi
        else
            print_error "Build failed for $MODEL variant"
            echo ""
            echo "Build output:"
            echo "$OUTPUT"
            ((FAIL_COUNT++))
        fi
    fi

    echo ""
done

# 6. Summary
echo "════════════════════════════════════════════════════════════"
print_info "Build Summary"
echo "════════════════════════════════════════════════════════════"
echo ""
echo -e "${GREEN}✓ Success: $SUCCESS_COUNT${NC}"
echo -e "${RED}✗ Failed:  $FAIL_COUNT${NC}"
echo ""

if [ -f "$BUILD_DIR"/${OUTPUT_PREFIX}*.fwsc ]; then
    print_info "Firmware packages:"
    ls -lh "$BUILD_DIR"/${OUTPUT_PREFIX}*.fwsc | awk '{printf "  • %s (%s)\n", $9, $5}'
fi

echo ""

if [ $FAIL_COUNT -eq 0 ]; then
    print_success "All builds completed successfully!"
    echo ""
    print_info "Next steps:"
    echo "  1. Test on hardware"
    echo "  2. Flash: py tools/fm1_install.py build/${OUTPUT_PREFIX}${MODELS[0]}.fwsc"
    echo "  3. Verify: GLOBE + FADER BANK cycles MCU → HUI → ABLETON → FL"
    exit 0
else
    print_error "Some builds failed!"
    echo ""
    print_info "Troubleshooting:"
    echo "  1. Run: ./setup-build.sh --verbose"
    echo "  2. Check BUILD_ENVIRONMENT.md"
    echo "  3. Use --verbose flag for detailed output"
    exit 1
fi
