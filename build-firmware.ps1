#Requires -Version 5.0
# ARBI MIDI Firmware Build Script
# Usage: .\build-firmware.ps1 -All
#        .\build-firmware.ps1 -Model elite

param(
    [ValidateSet('elite', 'pro', 'mke')]
    [string]$Model = 'elite',
    [switch]$All
)

$ErrorActionPreference = "Stop"

Write-Host ""
Write-Host "===== ARBI MIDI Firmware Build =====" -ForegroundColor Cyan
Write-Host ""

# Configuration
$BuildDir = "build"
$OutputPrefix = "arbi-midi-smk37-"

# Set environment
Write-Host "[i] Setting up environment..."
$env:PYTHON = "py"
$env:JIELI_TOOLCHAIN = "$env:USERPROFILE\.jieli\toolchain"
$env:AC79_SDK = "$env:USERPROFILE\fw-AC79_AIoT_SDK"
$env:JIELI_DOCKER = "0"  # Disable Docker, use native toolchain

# Verify toolchain
if (-not (Test-Path "$env:JIELI_TOOLCHAIN\pi32v2\bin\clang")) {
    Write-Host "[X] Toolchain not found at: $env:JIELI_TOOLCHAIN" -ForegroundColor Red
    exit 1
}

# Determine models
$Models = @()
if ($All) {
    $Models = @('elite', 'pro', 'mke')
} else {
    $Models = @($Model)
}

# Build each model
$SuccessCount = 0
foreach ($variant in $Models) {
    Write-Host ""
    Write-Host "Building $variant..." -ForegroundColor Cyan

    $env:MODEL = $variant

    if (& py tools/build_arbi_midi.py) {
        $fw = "$BuildDir\$OutputPrefix$variant.fwsc"
        if (Test-Path $fw) {
            $size = (Get-Item $fw).Length / 1KB
            Write-Host "[OK] Built: $OutputPrefix$variant.fwsc ($([int]$size) KB)" -ForegroundColor Green
            $SuccessCount++
        }
    } else {
        Write-Host "[X] Build failed for $variant" -ForegroundColor Red
    }
}

# Summary
Write-Host ""
Write-Host "===== Build Summary =====" -ForegroundColor Cyan
Write-Host "Success: $SuccessCount / $($Models.Count)" -ForegroundColor Green
Write-Host ""

if ($SuccessCount -eq $Models.Count) {
    Write-Host "[OK] All builds completed!" -ForegroundColor Green
    Write-Host ""
    Write-Host "Firmware location:"
    ls -lh "$BuildDir\$OutputPrefix*.fwsc" | ForEach-Object { Write-Host "  - $($_.Name) ($([int]($_.Length/1KB)) KB)" }
    exit 0
} else {
    Write-Host "[X] Some builds failed" -ForegroundColor Red
    exit 1
}
