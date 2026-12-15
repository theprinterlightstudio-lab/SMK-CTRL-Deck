#!/bin/bash
# ARBI MIDI Build Environment Setup for Linux/macOS
#
# Usage: ./setup-build.sh [--verbose] [--auto-install]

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
print_warning() { echo -e "${YELLOW}[!]${NC} $@"; }

# Parse arguments
VERBOSE=false
AUTO_INSTALL=false

while [[ $# -gt 0 ]]; do
    case $1 in
        --verbose) VERBOSE=true; shift ;;
        --auto-install) AUTO_INSTALL=true; shift ;;
        *) echo "Unknown option: $1"; exit 1 ;;
    esac
done

# Title
echo "════════════════════════════════════════════════════════════"
echo -e "${BLUE}  ARBI MIDI Build Environment Setup${NC}"
echo "════════════════════════════════════════════════════════════"
echo ""

SUCCESS=0
FAILURE=0

# 1. Check Python
print_info "Checking Python installation..."
if command -v python3 &> /dev/null; then
    PY_VERSION=$(python3 --version 2>&1)
    print_success "Python found: $PY_VERSION"
    export PYTHON_CMD=python3
    ((SUCCESS++))
elif command -v python &> /dev/null; then
    PY_VERSION=$(python --version 2>&1)
    print_success "Python found: $PY_VERSION"
    export PYTHON_CMD=python
    ((SUCCESS++))
else
    print_error "Python not found"
    echo "  → Install: brew install python3 (macOS) or sudo apt-get install python3 (Linux)"
    ((FAILURE++))
fi

# 2. Check Pillow
print_info "Checking Pillow installation..."
if $PYTHON_CMD -c "import PIL" 2>/dev/null; then
    PIL_VERSION=$($PYTHON_CMD -c "import PIL; print(PIL.__version__)")
    print_success "Pillow found: $PIL_VERSION"
    ((SUCCESS++))
else
    print_warning "Pillow not found"
    if [ "$AUTO_INSTALL" = true ]; then
        print_info "Installing Pillow..."
        $PYTHON_CMD -m pip install Pillow --quiet
        if [ $? -eq 0 ]; then
            print_success "Pillow installed"
            ((SUCCESS++))
        else
            print_error "Failed to install Pillow"
            ((FAILURE++))
        fi
    else
        echo "  → Install: pip3 install Pillow"
        ((FAILURE++))
    fi
fi

# 3. Check Git
print_info "Checking Git installation..."
if command -v git &> /dev/null; then
    GIT_VERSION=$(git --version)
    print_success "Git found: $GIT_VERSION"
    ((SUCCESS++))
else
    print_error "Git not found"
    echo "  → Install: brew install git (macOS) or sudo apt-get install git (Linux)"
    ((FAILURE++))
fi

# 4. Check JieLi Toolchain
print_info "Checking JieLi Toolchain..."
TOOLCHAIN_PATH="$HOME/.jieli/toolchain"
TOOLCHAIN_BIN="$TOOLCHAIN_PATH/pi32v2/bin/clang"

if [ -f "$TOOLCHAIN_BIN" ]; then
    print_success "JieLi Toolchain found: $TOOLCHAIN_PATH"
    export JIELI_TOOLCHAIN="$TOOLCHAIN_PATH"
    ((SUCCESS++))
else
    print_warning "JieLi Toolchain not found at: $TOOLCHAIN_PATH"

    if [ -f "./toolchain.tar.xz" ]; then
        print_info "Found ./toolchain.tar.xz, extracting..."
        mkdir -p "$HOME/.jieli"
        tar -xf ./toolchain.tar.xz -C "$HOME/.jieli"

        if [ -f "$TOOLCHAIN_BIN" ]; then
            print_success "Toolchain extracted successfully"
            export JIELI_TOOLCHAIN="$TOOLCHAIN_PATH"
            ((SUCCESS++))
        else
            print_error "Extraction failed or binary not found"
            ((FAILURE++))
        fi
    else
        echo "  → Either extract manually or run: tools/get_toolchain.sh"
        ((FAILURE++))
    fi
fi

# 5. Check AC79 SDK
print_info "Checking AC79 SDK..."
SDK_PATHS=(
    "$HOME/ac79"
    "$HOME/fw-AC79_AIoT_SDK"
    "$HOME/fw-AC79_AIoT_SDK-release-AC79NN_SDK_V1.2.0"
)

SDK_FOUND=false
for SDK_PATH in "${SDK_PATHS[@]}"; do
    if [ -f "$SDK_PATH/cpu/wl82/tools/uboot.boot" ]; then
        print_success "AC79 SDK found: $SDK_PATH"
        export AC79_SDK="$SDK_PATH"
        SDK_FOUND=true
        ((SUCCESS++))
        break
    fi
done

if [ "$SDK_FOUND" = false ]; then
    print_warning "AC79 SDK not found in standard locations"
    echo "  Checked:"
    for path in "${SDK_PATHS[@]}"; do
        echo "    - $path"
    done
    ((FAILURE++))
fi

# 6. Create environment file
print_info "Creating build environment file..."
cat > .env.sh << 'EOF'
#!/bin/bash
# Auto-generated build environment configuration
# Source this file to set up the build environment

export PYTHON=${PYTHON_CMD:-python3}
export JIELI_TOOLCHAIN="${HOME}/.jieli/toolchain"
export AC79_SDK="${AC79_SDK:-${HOME}/ac79}"
export MODEL="${MODEL:-elite}"

echo "[✓] Build environment loaded"
EOF

chmod +x .env.sh
print_success "Build environment file created: .env.sh"
((SUCCESS++))

# Summary
echo ""
echo "════════════════════════════════════════════════════════════"
echo -e "${BLUE}Setup Summary${NC}"
echo "════════════════════════════════════════════════════════════"
echo ""
echo -e "${GREEN}✓ OK:   $SUCCESS${NC}"
echo -e "${RED}✗ FAIL: $FAILURE${NC}"
echo ""

if [ $FAILURE -eq 0 ]; then
    print_success "Build environment is ready!"
    echo ""
    print_info "Next steps:"
    echo "  1. Source environment: source .env.sh"
    echo "  2. Build Elite variant:   MODEL=elite ./build-all.sh"
    echo "  3. Build Pro variant:     MODEL=pro ./build-all.sh"
    echo "  4. Build MKE variant:     MODEL=mke ./build-all.sh"
    echo "  5. Build all variants:    ./build-all.sh --all"
    exit 0
else
    print_error "Build environment setup incomplete!"
    echo ""
    print_info "To fix:"
    echo "  1. Install missing dependencies"
    if [ "$AUTO_INSTALL" = false ]; then
        echo "  2. Run: ./setup-build.sh --auto-install"
    fi
    echo "  3. See BUILD_ENVIRONMENT.md for manual setup"
    exit 1
fi
