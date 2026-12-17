#Requires -Version 5.0
# ARBI MIDI Firmware Build - Simple WSL wrapper

param(
    [ValidateSet('elite', 'pro', 'mke', 'all')]
    [string]$Model = 'all'
)

Write-Host ""
Write-Host "===== ARBI MIDI WSL Build =====" -ForegroundColor Cyan
Write-Host "[i] Building firmware: $Model" -ForegroundColor Blue
Write-Host ""

# Get current directory (we're already in the right place)
$cwd = (Get-Location).Path

# Convert Windows path to WSL path
$wslPath = $cwd -replace '\\', '/' -replace 'G:', '/mnt/g'

Write-Host "[i] WSL Path: $wslPath" -ForegroundColor Cyan

# Build in WSL
if ($Model -eq 'all') {
    Write-Host "[i] Building all variants..." -ForegroundColor Blue
    wsl bash -c @"
cd '$wslPath'
export PYTHON=python3
export JIELI_TOOLCHAIN=`$HOME/.jieli/toolchain
export AC79_SDK=`$HOME/fw-AC79_AIoT_SDK
export JIELI_DOCKER=0

for m in elite pro mke; do
    echo "Building `$m..."
    MODEL=`$m python3 tools/build_arbi_midi.py || exit 1
done

echo '[OK] All builds complete!'
ls -lh build/arbi-midi-smk37-*.fwsc
"@
} else {
    Write-Host "[i] Building $Model variant..." -ForegroundColor Blue
    wsl bash -c @"
cd '$wslPath'
export PYTHON=python3
export JIELI_TOOLCHAIN=`$HOME/.jieli/toolchain
export AC79_SDK=`$HOME/fw-AC79_AIoT_SDK
export JIELI_DOCKER=0

MODEL=$Model python3 tools/build_arbi_midi.py
echo '[OK] Build complete!'
ls -lh build/arbi-midi-smk37-$Model.fwsc
"@
}

if ($LASTEXITCODE -eq 0) {
    Write-Host ""
    Write-Host "[OK] Firmware built successfully!" -ForegroundColor Green
    Write-Host ""
    Write-Host "Next step: .\publish-release.ps1 -All" -ForegroundColor Green
} else {
    Write-Host ""
    Write-Host "[X] Build failed!" -ForegroundColor Red
    exit 1
}
