# ARBI MIDI Build Environment Setup & Pipeline

Complete guide for setting up and building ARBI MIDI firmware with the DAW Mode fix.

## Table of Contents

1. [Quick Start](#quick-start)
2. [Build Methods](#build-methods)
3. [Automatic Setup](#automatic-setup-recommended)
4. [Manual Setup](#manual-setup)
5. [Docker Setup](#docker-setup)
6. [Troubleshooting](#troubleshooting)

---

## Quick Start

### Windows (PowerShell) - Easiest ✓

```powershell
# 1. Run automatic setup (one time only)
.\setup-build.ps1

# 2. Build all variants
.\build-all.ps1 -All

# 3. Firmware created in: build/arbi-midi-smk37-*.fwsc
```

### Linux/macOS - Using Docker

```bash
# 1. Build Docker image (one time only)
docker build -t arbi-midi-build .

# 2. Build all variants
docker run --rm -v $(pwd)/build:/app/build arbi-midi-build all
```

---

## Build Methods

| Method | OS | Complexity | Speed | Setup Time |
|--------|----|-----------:|------:|----------:|
| **PowerShell Scripts** | Windows | ★☆☆ | Fast | 2 min |
| **Bash Scripts** | Linux/Mac | ★★☆ | Fast | 5 min |
| **Docker** | All | ★☆☆ | Slower | 10 min |

---

## Automatic Setup (Recommended)

### Windows PowerShell (Easiest)

**Step 1: Run Setup Script**

```powershell
cd "path/to/ARBI-MIDI-CTRL"
.\setup-build.ps1 -Verbose
```

This script will:
- ✓ Check Python installation (or install it)
- ✓ Install Pillow if missing
- ✓ Verify Git
- ✓ Extract JieLi Toolchain if available locally
- ✓ Locate AC79 SDK
- ✓ Create `.env.sh` configuration file

**Expected Output:**
```
════════════════════════════════════════════════════════════
  ARBI MIDI Build Environment Setup
════════════════════════════════════════════════════════════

[✓] Python launcher (py) found: Python 3.14.4
[✓] Pillow is installed
[✓] Git found: git version 2.46.0.windows.1
[✓] JieLi Toolchain found: C:\Users\username\.jieli\toolchain
[✓] AC79 SDK found: C:\Users\username\ac79
...
✓ OK:    6
✗ FAIL:  0

[✓] Build environment is ready!

Next steps:
  1. Build Elite variant:   MODEL=elite .\build-all.ps1
  2. Build Pro variant:     MODEL=pro .\build-all.ps1
  3. Build MKE variant:     MODEL=mke .\build-all.ps1
  4. Build all variants:    .\build-all.ps1 -All
```

**Step 2: Build Firmware**

```powershell
# Build specific variant
.\build-all.ps1 -Model elite

# Or build all three variants
.\build-all.ps1 -All

# With verbose output
.\build-all.ps1 -All -Verbose
```

**Step 3: Verify Output**

```powershell
# Check firmware files created
ls -lh build/arbi-midi-smk37-*.fwsc

# Should output:
# -rw-r--r-- 1 user  staff  637K Dec 15 17:50 arbi-midi-smk37-elite.fwsc
# -rw-r--r-- 1 user  staff  637K Dec 15 17:52 arbi-midi-smk37-pro.fwsc
# -rw-r--r-- 1 user  staff  637K Dec 15 17:54 arbi-midi-smk37-mke.fwsc
```

---

## Manual Setup

### For users without automatic setup or on Linux/macOS

#### 1. Install Python & Dependencies

**Windows:**
```powershell
# Download from https://www.python.org/downloads/
# Or use package manager:
choco install python
```

**macOS:**
```bash
brew install python3
```

**Linux (Ubuntu/Debian):**
```bash
sudo apt-get install python3 python3-pip python3-dev
```

#### 2. Install Pillow

```bash
# All platforms
pip3 install Pillow
# Or
py -m pip install Pillow
```

#### 3. Install JieLi Toolchain

**Option A: From local archive (if included)**

```bash
# Windows (PowerShell)
mkdir -p $env:USERPROFILE\.jieli
cd $env:USERPROFILE\.jieli
tar -xf path/to/toolchain.tar.xz

# Linux/macOS
mkdir -p ~/.jieli
cd ~/.jieli
tar -xf /path/to/toolchain.tar.xz
```

**Option B: Download (if available)**

```bash
# Check ARBI MPE project for SDK/toolchain URLs
# Then extract to ~/.jieli/toolchain
```

#### 4. Obtain AC79 SDK

The SDK should contain: `cpu/wl82/tools/uboot.boot`

**Standard locations:**
- `~/ac79/`
- `~/fw-AC79_AIoT_SDK/`
- `~/fw-AC79_AIoT_SDK-release-AC79NN_SDK_V1.2.0/`

If none found, check ARBI MPE 1 SMK37 project for SDK details.

#### 5. Set Environment Variables

**Windows (PowerShell - add to profile):**

```powershell
$profile = $PROFILE.CurrentUserCurrentHost
Add-Content $profile @"
`$env:PYTHON = 'py'
`$env:JIELI_TOOLCHAIN = "`$env:USERPROFILE\.jieli\toolchain"
`$env:AC79_SDK = "`$env:USERPROFILE\ac79"
"@
```

**Linux/macOS (add to ~/.bashrc or ~/.zshrc):**

```bash
export PYTHON=python3
export JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"
export AC79_SDK="$HOME/ac79"
```

#### 6. Build Firmware

**Using build script:**

```bash
cd path/to/ARBI-MIDI-CTRL
MODEL=elite py tools/build_arbi_midi.py
MODEL=pro py tools/build_arbi_midi.py
MODEL=mke py tools/build_arbi_midi.py
```

**Or using build-all script:**

```bash
# Windows
.\build-all.ps1 -Model elite

# Linux/macOS
bash build-all.sh -m elite
```

---

## Docker Setup

### For reproducible builds without local dependencies

#### 1. Build Docker Image

```bash
cd path/to/ARBI-MIDI-CTRL

# Build image (one time)
docker build -t arbi-midi-build .

# Or with custom name
docker build -t my-firmware-builder .
```

#### 2. Build Firmware Inside Container

**Single variant:**

```bash
# Build Elite
docker run --rm -v $(pwd)/build:/app/build arbi-midi-build elite

# Build Pro
docker run --rm -v $(pwd)/build:/app/build arbi-midi-build pro

# Build MKE
docker run --rm -v $(pwd)/build:/app/build arbi-midi-build mke
```

**All variants:**

```bash
docker run --rm -v $(pwd)/build:/app/build arbi-midi-build all
```

#### 3. Firmware Output

Built firmware files appear in `./build/` directory on your host:
- `build/arbi-midi-smk37-elite.fwsc`
- `build/arbi-midi-smk37-pro.fwsc`
- `build/arbi-midi-smk37-mke.fwsc`

### Docker Advanced Usage

**Interactive shell inside container:**

```bash
docker run --rm -it -v $(pwd):/app arbi-midi-build /bin/bash
# Then run: MODEL=elite python3 tools/build_arbi_midi.py
```

**Keep container for inspection:**

```bash
docker run --name arbi-build -v $(pwd)/build:/app/build arbi-midi-build elite
docker logs arbi-build  # View build output
docker exec arbi-build ls -la /app/build  # Check files
docker rm arbi-build  # Cleanup when done
```

**Build with custom environment:**

```bash
docker run --rm \
  -e MODEL=elite \
  -e VERBOSE=true \
  -v $(pwd)/build:/app/build \
  arbi-midi-build
```

---

## Troubleshooting

### "Python not found"

**Windows:**
```powershell
# Check if py launcher is available
py --version

# If not, install from https://www.python.org/
# Or reinstall with "Add Python to PATH" checked
```

**Linux/macOS:**
```bash
# Check Python installation
which python3
python3 --version

# If not found, install:
# macOS: brew install python3
# Ubuntu: sudo apt-get install python3
```

### "Pillow not installed"

```bash
# Install via pip
pip3 install Pillow

# Or on Windows
py -m pip install Pillow

# Verify
python3 -c "import PIL; print(PIL.__version__)"
```

### "Toolchain not found"

```bash
# Windows - extract from local archive
mkdir -p $env:USERPROFILE\.jieli
cd $env:USERPROFILE\.jieli
tar -xf D:\path\to\toolchain.tar.xz

# Verify
dir $env:USERPROFILE\.jieli\toolchain\pi32v2\bin\clang

# On Linux/macOS
ls ~/.jieli/toolchain/pi32v2/bin/clang
```

### "AC79 SDK not found"

**Check if file exists:**

```bash
# Windows
Test-Path "$env:USERPROFILE\ac79\cpu\wl82\tools\uboot.boot"

# Linux/macOS
ls ~/ac79/cpu/wl82/tools/uboot.boot
```

**Try alternative locations:**

```bash
# Windows (PowerShell)
$sdkPaths = @(
    "$env:USERPROFILE\ac79",
    "$env:USERPROFILE\fw-AC79_AIoT_SDK",
    "$env:USERPROFILE\fw-AC79_AIoT_SDK-release-AC79NN_SDK_V1.2.0"
)
foreach ($path in $sdkPaths) {
    if (Test-Path "$path\cpu\wl82\tools\uboot.boot") {
        $env:AC79_SDK = $path
        Write-Host "SDK found at: $path"
        break
    }
}
```

### Docker build fails

**Check Docker is running:**

```bash
docker ps
# If error, start Docker:
# Windows: Start Docker Desktop app
# macOS: open /Applications/Docker.app
# Linux: sudo systemctl start docker
```

**Check permissions:**

```bash
# Linux - add user to docker group
sudo usermod -aG docker $USER
```

**Rebuild image (clear cache):**

```bash
docker build --no-cache -t arbi-midi-build .
```

### Build fails with linker errors

This usually means the AC79_SDK path is incorrect:

```bash
# Verify environment
echo $AC79_SDK
ls "$AC79_SDK/cpu/wl82/tools/uboot.boot"

# If path is wrong, set it explicitly
export AC79_SDK="/correct/path/to/ac79"
```

### Build times out or takes too long

Build can take 10-15 minutes depending on system. This is normal.

**On slow systems:**

```bash
# Docker build (slower first time, then cached)
docker build -t arbi-midi-build .  # ~15-20 min first time, 1 min cached
```

---

## CI/CD Integration

### GitHub Actions Example

```yaml
name: Build ARBI MIDI Firmware

on: [push, pull_request]

jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3
      
      - name: Build with Docker
        run: |
          docker build -t arbi-midi-build .
          docker run --rm -v ${{ github.workspace }}/build:/app/build \
            arbi-midi-build all
      
      - name: Upload Artifacts
        uses: actions/upload-artifact@v3
        with:
          name: firmware
          path: build/arbi-midi-smk37-*.fwsc
```

---

## Environment Variables Reference

| Variable | Purpose | Example |
|----------|---------|---------|
| `PYTHON` | Python interpreter | `py` or `python3` |
| `JIELI_TOOLCHAIN` | Toolchain path | `~/.jieli/toolchain` |
| `AC79_SDK` | AC79 SDK path | `~/ac79` |
| `MODEL` | Hardware variant | `elite`, `pro`, `mke` |
| `VERBOSE` | Verbose output | `true` or `false` |

---

## Build Verification Checklist

After building, verify:

- [ ] No build errors in output
- [ ] `build/arbi-midi-smk37-*.fwsc` files exist
- [ ] File sizes are ~637 KB each
- [ ] Can read file header: `file build/*.fwsc`
- [ ] Git shows DAW Mode fix commit: `git log --oneline | grep DAW`

---

## Support & Help

**For build issues:**
1. Run setup with verbose: `.\setup-build.ps1 -Verbose`
2. Check troubleshooting section above
3. Review full build logs (not truncated)
4. See BUILD_ENVIRONMENT.md (this file) for detailed setup

**For firmware issues:**
- See `docs/arbi-midi/` for protocol specs
- Check `firmware/arbi_midi/README.md` for stage descriptions
- Review `DAW_MODE_FIX.md` for the specific fix

---

**Last Updated:** 2026-12-15  
**ARBI MIDI Project Version:** Stage 3  
**Build System Version:** 1.0
