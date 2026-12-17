#Requires -Version 5.0
# Quick build script - builds all 3 variants

$ErrorActionPreference = "Stop"

Write-Host "===== ARBI MIDI Firmware Build =====" -ForegroundColor Cyan
Write-Host ""

# Set environment with correct SDK path
$env:PYTHON = "py"
$env:JIELI_TOOLCHAIN = "$env:USERPROFILE\.jieli\toolchain"
$env:AC79_SDK = "$env:USERPROFILE\fw-AC79_AIoT_SDK"

Write-Host "[i] Environment:" -ForegroundColor Blue
Write-Host "  Python: $env:PYTHON"
Write-Host "  Toolchain: $env:JIELI_TOOLCHAIN"
Write-Host "  SDK: $env:AC79_SDK"
Write-Host ""

# Verify SDK
if (-not (Test-Path "$env:AC79_SDK\cpu\wl82\tools\uboot.boot")) {
    Write-Host "[X] SDK incomplete - uboot.boot not found" -ForegroundColor Red
    Write-Host "  Expected: $env:AC79_SDK\cpu\wl82\tools\uboot.boot"
    exit 1
}

Write-Host "[OK] SDK verified" -ForegroundColor Green
Write-Host ""

# Build all variants
$BuildDir = "build"
$OutputPrefix = "arbi-midi-smk37-"
$Models = @('elite', 'pro', 'mke')
$SuccessCount = 0

foreach ($variant in $Models) {
    Write-Host "Building $variant..." -ForegroundColor Cyan
    $env:MODEL = $variant

    if (& py tools/build_arbi_midi.py) {
        $fw = "$BuildDir\$OutputPrefix$variant.fwsc"
        if (Test-Path $fw) {
            $size = (Get-Item $fw).Length / 1KB
            Write-Host "[OK] $OutputPrefix$variant.fwsc ($([int]$size) KB)" -ForegroundColor Green
            $SuccessCount++
        }
    } else {
        Write-Host "[X] Build failed for $variant" -ForegroundColor Red
    }
    Write-Host ""
}

# Summary
Write-Host "===== Build Complete =====" -ForegroundColor Cyan
Write-Host "Success: $SuccessCount / 3" -ForegroundColor Green
Write-Host ""

if ($SuccessCount -eq 3) {
    Write-Host "[OK] All firmware built successfully!" -ForegroundColor Green
    Write-Host ""
    Write-Host "Firmware:" -ForegroundColor Green
    ls -lh "$BuildDir\$OutputPrefix*.fwsc" | ForEach-Object {
        Write-Host "  - $($_.Name) ($([int]($_.Length/1KB)) KB)"
    }
    Write-Host ""
    Write-Host "Publish to release:" -ForegroundColor Green
    Write-Host "  .\publish-release.ps1 -All"
    exit 0
} else {
    Write-Host "[X] Build incomplete" -ForegroundColor Red
    exit 1
}
