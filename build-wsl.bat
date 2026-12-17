@echo off
REM ARBI MIDI Firmware Build Script for WSL
REM Usage: build-wsl.bat
REM        build-wsl.bat elite
REM        build-wsl.bat pro
REM        build-wsl.bat mke
REM        build-wsl.bat all

setlocal enabledelayedexpansion

set MODEL=%1
if "%MODEL%"=="" set MODEL=all

echo.
echo ===== ARBI MIDI WSL Build =====
echo.
echo [i] Building firmware in WSL...
echo [i] Models: %MODEL%
echo.

REM Run WSL with build commands
wsl bash -c "
set -e

# Environment setup
export PYTHON=python3
export JIELI_TOOLCHAIN=\$HOME/.jieli/toolchain
export AC79_SDK=\$HOME/fw-AC79_AIoT_SDK
export JIELI_DOCKER=0

# Prepare toolchain and SDK
mkdir -p ~/.jieli
cp -r /mnt/c/Users/arbib/fw-AC79_AIoT_SDK ~/ 2>/dev/null || true

if [ ! -d ~/.jieli/toolchain ]; then
  echo '[i] Extracting toolchain...'
  cd ~ && tar -xf /mnt/g/FM1\ Emulated/FM1\ Dev/FM1\ MPE/SMK37/ARBI-MIDI-CTRL/toolchain.tar.xz
  TC=\$(ls -d ~/.jieli/jieli-linux-toolchains-* 2>/dev/null | sort | tail -1)
  if [ -n \"\$TC\" ]; then
    ln -sfn \"\$(basename \"\$TC\")\" ~/.jieli/toolchain
    echo '[OK] Toolchain ready'
  fi
fi

# Navigate to project
cd /mnt/g/FM1\ Emulated/FM1\ Dev/FM1\ MPE/SMK37/ARBI-MIDI-CTRL

# Build models
if [ '%MODEL%' = 'all' ]; then
  MODELS='elite pro mke'
else
  MODELS='%MODEL%'
fi

SUCCESS=0
FAILED=0

for m in \$MODELS; do
  echo ''
  echo \"Building \$m...\"
  if MODEL=\$m python3 tools/build_arbi_midi.py; then
    SUCCESS=\$((SUCCESS + 1))
  else
    FAILED=\$((FAILED + 1))
  fi
done

# Summary
echo ''
echo '===== Build Summary ====='
echo \"Success: \$SUCCESS\"
echo \"Failed:  \$FAILED\"
echo ''

if [ \$FAILED -eq 0 ]; then
  echo '[OK] All builds completed!'
  ls -lh build/arbi-midi-smk37-*.fwsc
  echo ''
  echo 'Next: .\\publish-release.ps1 -All'
else
  echo '[X] Some builds failed'
  exit 1
fi
"

if errorlevel 1 (
  echo.
  echo [X] Build failed in WSL
  pause
  exit /b 1
) else (
  echo.
  echo [OK] Firmware built successfully!
  echo.
  echo Next steps:
  echo   1. .\publish-release.ps1 -All
  echo   2. Flash to SMK-37
  echo.
  pause
  exit /b 0
)
