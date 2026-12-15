# ARBI MIDI Build Pipeline - Complete Guide

Professional-grade build pipeline for ARBI MIDI firmware with the DAW Mode MCU/HUI switch fix.

## Overview

This pipeline provides multiple ways to build ARBI MIDI firmware reliably:

| Tool | Platform | Use Case | Difficulty |
|------|----------|----------|-----------|
| **setup-build.ps1** + **build-all.ps1** | Windows | Easiest, automated setup | ⭐ |
| **setup-build.sh** + **build-all.sh** | Linux/macOS | Native, automated setup | ⭐⭐ |
| **Docker** | All platforms | Reproducible, no local deps | ⭐ |
| **build.bat** | Windows | Legacy support | ⭐⭐ |

---

## 🚀 Quick Start (Recommended)

### Windows PowerShell - 2 Minutes

```powershell
# 1. Run automatic setup (checks everything, downloads missing pieces)
.\setup-build.ps1

# 2. Build all firmware variants
.\build-all.ps1 -All

# Done! Firmware in: build/arbi-midi-smk37-*.fwsc
```

### Linux/macOS - 3 Minutes

```bash
# 1. Run automatic setup
chmod +x setup-build.sh
./setup-build.sh --auto-install

# 2. Build all firmware variants
chmod +x build-all.sh
./build-all.sh --all

# Done! Firmware in: build/arbi-midi-smk37-*.fwsc
```

### Docker (Any OS) - 5 Minutes

```bash
# 1. Build Docker image
docker build -t arbi-midi-build .

# 2. Build firmware inside container
docker run --rm -v $(pwd)/build:/app/build arbi-midi-build all

# Done! Firmware in: build/arbi-midi-smk37-*.fwsc
```

---

## Files Overview

### Setup & Build Scripts

```
setup-build.ps1          ← Windows: Automatic environment setup
setup-build.sh           ← Linux/macOS: Automatic environment setup

build-all.ps1            ← Windows: Build all/specific variants
build-all.sh             ← Linux/macOS: Build all/specific variants
build.bat                ← Windows legacy: Direct build (no setup)
```

### Configuration & Docker

```
.buildenv                ← Build environment variables
.env.sh                  ← Generated environment file (after setup)
Dockerfile               ← Docker build container definition
docker-entrypoint.sh     ← Docker build entry point script
```

### Documentation

```
BUILD_ENVIRONMENT.md     ← Detailed setup & troubleshooting (START HERE)
BUILD-PIPELINE.md        ← This file - Quick reference guide
BUILD_SUMMARY.md         ← Technical details & verification
DAW_MODE_FIX.md          ← Code changes explanation
NEXT_STEPS.md            ← Post-build instructions
```

---

## Detailed Usage

### Setup-Build Scripts

These scripts verify and configure your build environment automatically.

**Windows (PowerShell):**

```powershell
# Automatic setup with diagnostics
.\setup-build.ps1

# With verbose output
.\setup-build.ps1 -Verbose

# Expected output:
# [✓] Python launcher (py) found: Python 3.14.4
# [✓] Pillow is installed
# [✓] Git found: git version 2.46.0.windows.1
# [✓] JieLi Toolchain found: C:\Users\...\toolchain
# [✓] AC79 SDK found: C:\Users\...\ac79
# 
# [✓] Build environment is ready!
```

**Linux/macOS (Bash):**

```bash
# Automatic setup with optional package install
./setup-build.sh

# With auto-install of missing packages
./setup-build.sh --auto-install

# With verbose output
./setup-build.sh --verbose

# Expected output:
# [✓] Python found: Python 3.11.6
# [✓] Pillow found: 10.1.0
# [✓] Git found: git version 2.42.0
# [✓] JieLi Toolchain found: /home/user/.jieli/toolchain
# [✓] AC79 SDK found: /home/user/ac79
#
# [✓] Build environment is ready!
```

### Build Scripts

Build ARBI MIDI firmware for Elite, Pro, and/or MKE variants.

**Windows (PowerShell):**

```powershell
# Build specific variant
.\build-all.ps1 -Model elite    # → build/arbi-midi-smk37-elite.fwsc
.\build-all.ps1 -Model pro      # → build/arbi-midi-smk37-pro.fwsc
.\build-all.ps1 -Model mke      # → build/arbi-midi-smk37-mke.fwsc

# Build all variants (recommended)
.\build-all.ps1 -All

# With verbose output
.\build-all.ps1 -All -Verbose

# Clean and rebuild
.\build-all.ps1 -All -Clean

# Expected output:
# ════ Building elite variant ════
# [✓] elite build completed
#   File: arbi-midi-smk37-elite.fwsc (637 KB)
#   Time: 180s
#
# [✓] All builds completed successfully!
# Firmware packages created:
#   • build/arbi-midi-smk37-elite.fwsc (637 KB)
#   • build/arbi-midi-smk37-pro.fwsc (637 KB)
#   • build/arbi-midi-smk37-mke.fwsc (637 KB)
```

**Linux/macOS (Bash):**

```bash
# Build specific variant
./build-all.sh --model elite    # → build/arbi-midi-smk37-elite.fwsc
./build-all.sh --model pro      # → build/arbi-midi-smk37-pro.fwsc
./build-all.sh --model mke      # → build/arbi-midi-smk37-mke.fwsc

# Build all variants (recommended)
./build-all.sh --all

# With verbose output
./build-all.sh --all --verbose

# Clean and rebuild
./build-all.sh --clean --all

# Get help
./build-all.sh --help
```

### Docker Build

For reproducible builds without local dependency setup.

```bash
# Build Docker image (one time)
docker build -t arbi-midi-build .

# Build specific variant
docker run --rm -v $(pwd)/build:/app/build arbi-midi-build elite

# Build all variants
docker run --rm -v $(pwd)/build:/app/build arbi-midi-build all

# With custom environment
docker run --rm \
  -e VERBOSE=true \
  -v $(pwd)/build:/app/build \
  arbi-midi-build elite

# Interactive shell inside container
docker run --rm -it -v $(pwd):/app arbi-midi-build /bin/bash
# Then: cd /app && MODEL=elite python3 tools/build_arbi_midi.py
```

### Legacy Build (Windows Batch)

If PowerShell scripts don't work:

```batch
# Note: This requires manual environment setup first
# Set PYTHON, JIELI_TOOLCHAIN, AC79_SDK environment variables

build.bat                # Builds Elite variant
SET MODEL=pro && build.bat    # Builds Pro variant
SET MODEL=mke && build.bat    # Builds MKE variant
```

---

## Environment Variables

You can override settings via environment variables:

```powershell
# Windows PowerShell
$env:MODEL = 'pro'
$env:VERBOSE = 'true'
$env:JIELI_TOOLCHAIN = 'C:\custom\toolchain'
$env:AC79_SDK = 'C:\custom\ac79-sdk'
.\build-all.ps1
```

```bash
# Linux/macOS
export MODEL=pro
export VERBOSE=true
export JIELI_TOOLCHAIN=/custom/toolchain
export AC79_SDK=/custom/ac79-sdk
./build-all.sh
```

| Variable | Default | Options | Purpose |
|----------|---------|---------|---------|
| `MODEL` | elite | elite, pro, mke, all | Variant to build |
| `VERBOSE` | false | true, false | Show build details |
| `PYTHON` | py/python3 | auto | Python interpreter |
| `JIELI_TOOLCHAIN` | ~/.jieli/toolchain | /path/to/toolchain | Compiler location |
| `AC79_SDK` | ~/ac79 | /path/to/sdk | SDK location |

---

## Output Verification

After building, verify the firmware:

```bash
# Check files exist and size
ls -lh build/arbi-midi-smk37-*.fwsc

# Should show approximately:
# -rw-r--r--  1 user  staff  637K Dec 15 17:50 arbi-midi-smk37-elite.fwsc
# -rw-r--r--  1 user  staff  637K Dec 15 17:52 arbi-midi-smk37-pro.fwsc
# -rw-r--r--  1 user  staff  637K Dec 15 17:54 arbi-midi-smk37-mke.fwsc

# Verify file type (should be XZ compressed)
file build/arbi-midi-smk37-elite.fwsc

# Check firmware contains the fix
strings build/arbi-midi-smk37-elite.fwsc | grep -i "MCU\|HUI\|ABLETON" | head -3
```

---

## Troubleshooting Quick Reference

| Problem | Solution |
|---------|----------|
| "Python not found" | Install from https://www.python.org/ (Windows) or `brew install python3` (macOS) |
| "Pillow not installed" | Run setup script again, or `pip3 install Pillow` |
| "Toolchain not found" | Run setup script with verbose: `.\setup-build.ps1 -Verbose` |
| "AC79 SDK not found" | Check `BUILD_ENVIRONMENT.md` manual setup section |
| "Build times out" | Normal (10-15 min), try with smaller variant first |
| Docker permission error | Linux only: `sudo usermod -aG docker $USER` then logout/login |

For detailed troubleshooting, see **BUILD_ENVIRONMENT.md**.

---

## CI/CD Integration

### GitHub Actions

```yaml
name: Build Firmware
on: [push, pull_request]

jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3
      - name: Build with Docker
        run: |
          docker build -t arbi-midi-build .
          docker run --rm -v $PWD/build:/app/build arbi-midi-build all
      - uses: actions/upload-artifact@v3
        with:
          name: firmware
          path: build/arbi-midi-smk37-*.fwsc
```

### GitLab CI

```yaml
build_firmware:
  image: docker:latest
  services:
    - docker:dind
  script:
    - docker build -t arbi-midi-build .
    - docker run --rm -v $CI_PROJECT_DIR/build:/app/build arbi-midi-build all
  artifacts:
    paths:
      - build/arbi-midi-smk37-*.fwsc
```

---

## Success Checklist

After building, verify:

- [ ] No errors in build output
- [ ] Firmware files exist: `build/arbi-midi-smk37-*.fwsc`
- [ ] Each file is approximately 637 KB
- [ ] File type is XZ compressed: `file *.fwsc`
- [ ] Git commit contains DAW fix: `git log --oneline | head -1`

```bash
# All-in-one verification
ls -lh build/arbi-midi-smk37-*.fwsc && \
file build/arbi-midi-smk37-elite.fwsc && \
git log --oneline -n 1 | grep -i daw && \
echo "✓ All checks passed"
```

---

## Next Steps

1. **Test Firmware**
   - Flash to SMK-37: `py tools/fm1_install.py build/arbi-midi-smk37-elite.fwsc`
   - See: `docs/arbi-midi/HARDWARE-TEST-STAGE3.md`

2. **Verify DAW Mode Fix**
   - Enter DAW MODE (GLOBE + KNOB BANK)
   - Press GLOBE + FADER BANK repeatedly
   - Should cycle: MCU → HUI → ABLETON PUSH → FL STUDIO → (back to MCU)

3. **Test with DAW**
   - Connect to Cubase/Logic/Pro Tools/etc (MCU/HUI)
   - Test Ableton Live (ABLETON PUSH mode)
   - Test FL Studio (FL STUDIO mode)

---

## Support & Help

**Setup issues?**
- See: BUILD_ENVIRONMENT.md § Troubleshooting

**Code issues?**
- See: DAW_MODE_FIX.md (what changed)

**Build system issues?**
- See: BUILD_PIPELINE.md (this file)

**Hardware/firmware issues?**
- See: docs/arbi-midi/

---

## Build System Architecture

```
User Request
     ↓
┌─────────────────────────────────┐
│  setup-build.{ps1|sh}          │  ← Verify/setup environment
│  - Check Python               │
│  - Check Pillow              │
│  - Extract toolchain         │
│  - Locate SDK                │
│  - Create .env.sh            │
└─────────────────────────────────┘
     ↓ (environment ready)
┌─────────────────────────────────┐
│  build-all.{ps1|sh}            │  ← Build firmware
│  - Load .env.sh               │
│  - For each MODEL:            │
│  - Set environment variables  │
│  - Run build_arbi_midi.py     │
│  - Verify output files        │
└─────────────────────────────────┘
     ↓ (compilation complete)
   build/
   ├── arbi-midi-smk37-elite.fwsc
   ├── arbi-midi-smk37-pro.fwsc
   └── arbi-midi-smk37-mke.fwsc
```

**Docker Alternative:**
```
docker build .
     ↓
Dockerfile
├─ ubuntu:22.04
├─ Python + Pillow
├─ Extract toolchain.tar.xz
└─ Set up AC79_SDK
     ↓
docker run → docker-entrypoint.sh → build_arbi_midi.py
     ↓
build/arbi-midi-smk37-*.fwsc
```

---

**Last Updated:** 2026-12-15  
**Build System Version:** 1.0  
**Status:** ✓ Production Ready
