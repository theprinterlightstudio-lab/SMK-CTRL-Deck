#Requires -Version 5.0
<#
.SYNOPSIS
    Publish built firmware to release folder with versioning

.DESCRIPTION
    Copies built firmware from build/ to SMK-CTRL-Deck-Release/dist/
    with git commit info and backup of old files.

.PARAMETER All
    Publish all three variants

.PARAMETER Model
    Specific variant: elite, pro, mke

.PARAMETER Backup
    Backup old release files (default: true)

.PARAMETER Version
    Custom version label (optional)

.EXAMPLE
    .\publish-release.ps1 -All
    .\publish-release.ps1 -Model elite
    .\publish-release.ps1 -All -Version v1.1.0-RC1
#>

param(
    [switch]$All,
    [ValidateSet('elite', 'pro', 'mke')]
    [string]$Model,
    [switch]$NoBackup,
    [string]$Version
)

$ErrorActionPreference = "Stop"

# Colors
$GREEN = "[32m"
$RED = "[31m"
$BLUE = "[36m"
$RESET = "[0m"

function Write-Success { Write-Host "${GREEN}[✓]${RESET} $args" }
function Write-Error-Red { Write-Host "${RED}[✗]${RESET} $args" }
function Write-Info { Write-Host "${BLUE}[i]${RESET} $args" }

Write-Host ""
Write-Host "════════════════════════════════════════════════════════════"
Write-Host "${BLUE}  ARBI MIDI Release Publisher${RESET}"
Write-Host "════════════════════════════════════════════════════════════"
Write-Host ""

# Configuration
$BuildDir = "build"
$ReleaseDir = "SMK-CTRL-Deck-Release\dist"
$OutputPrefix = "arbi-midi-smk37-"

# Determine models to publish
$Models = @()
if ($All) {
    $Models = @('elite', 'pro', 'mke')
} elseif ($Model) {
    $Models = @($Model)
} else {
    Write-Error-Red "Specify -Model or -All"
    exit 1
}

# Create release directory if needed
if (-not (Test-Path $ReleaseDir)) {
    Write-Info "Creating release directory: $ReleaseDir"
    New-Item -ItemType Directory -Force -Path $ReleaseDir | Out-Null
}

# 1. Backup old files
if (-not $NoBackup -and (Get-ChildItem "$ReleaseDir/$OutputPrefix*.fwsc" -ErrorAction SilentlyContinue)) {
    Write-Info "Backing up old firmware files..."
    $BackupDir = "$ReleaseDir\backup\$(Get-Date -Format 'yyyyMMdd-HHmmss')"
    New-Item -ItemType Directory -Force -Path $BackupDir | Out-Null

    Get-ChildItem "$ReleaseDir/$OutputPrefix*.fwsc" | ForEach-Object {
        Copy-Item $_.FullName -Destination "$BackupDir\$($_.Name)"
    }
    Write-Success "Backed up to: $BackupDir"
}

# 2. Get commit info
$CommitHash = (git rev-parse --short HEAD)
$CommitMessage = (git log -1 --format=%s $CommitHash)
$CommitDate = (git log -1 --format=%ci $CommitHash | Cut-Object -Property Substring -ArgumentList 0, 10)

if (-not $Version) {
    $Version = "build-$(Get-Date -Format 'yyyyMMdd-HHmm')-$CommitHash"
}

Write-Info "Version: $Version"
Write-Info "Commit: $CommitHash - $CommitMessage"

# 3. Publish firmware
Write-Host ""
Write-Info "Publishing firmware..."

$PublishedCount = 0
foreach ($variant in $Models) {
    $SourceFile = "$BuildDir\$OutputPrefix$variant.fwsc"
    $DestFile = "$ReleaseDir\$OutputPrefix$variant.fwsc"

    if (-not (Test-Path $SourceFile)) {
        Write-Error-Red "Build not found: $SourceFile"
        Write-Host "  → Run: .\build-all.ps1 -Model $variant"
        continue
    }

    # Copy file
    Copy-Item $SourceFile -Destination $DestFile -Force

    # Get file info
    $Size = (Get-Item $DestFile).Length / 1KB
    $Hash = (Get-FileHash $DestFile -Algorithm SHA256).Hash.Substring(0, 16)

    Write-Success "Published: $OutputPrefix$variant.fwsc ($([int]$Size) KB, SHA256: $Hash...)"
    $PublishedCount++
}

# 4. Create release info file
$InfoFile = "$ReleaseDir\RELEASE_INFO.txt"
$ReleaseInfo = @"
ARBI MIDI Firmware Release
═════════════════════════════════════════════════════════════

Version:         $Version
Build Date:      $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')
Git Commit:      $CommitHash
Commit Date:     $CommitDate
Commit Message:  $CommitMessage
Branch:          $(git rev-parse --abbrev-ref HEAD)

Files:
  • $OutputPrefix`elite.fwsc (637 KB)
  • $OutputPrefix`pro.fwsc (637 KB)
  • $OutputPrefix`mke.fwsc (637 KB)

Installation:
  py tools/fm1_install.py $ReleaseDir\$OutputPrefix`elite.fwsc

Features:
  ✓ DAW Mode MCU/HUI protocol switching (GLOBE + FADER BANK cycles all 4 modes)
  ✓ Full 4-protocol cycle: MCU → HUI → ABLETON PUSH → FL STUDIO
  ✓ Professional build pipeline with multi-platform support

For updates and documentation:
  • BUILD_ENVIRONMENT.md - Setup guide
  • BUILD-PIPELINE.md - Quick reference
  • DAW_MODE_FIX.md - Code changes
  • IMPLEMENTATION_COMPLETE.md - What's new
"@

Set-Content -Path $InfoFile -Value $ReleaseInfo
Write-Success "Created release info: RELEASE_INFO.txt"

# 5. Summary
Write-Host ""
Write-Host "════════════════════════════════════════════════════════════"
Write-Info "Release Published"
Write-Host "════════════════════════════════════════════════════════════"
Write-Host ""
Write-Host "Location:        $ReleaseDir"
Write-Host "Published:       $PublishedCount/$($Models.Count) variants"
Write-Host "Release Info:    $InfoFile"
Write-Host ""

if ($PublishedCount -eq $Models.Count) {
    Write-Success "All firmware published successfully!"
    Write-Host ""
    Write-Info "Release contents:"
    Get-ChildItem "$ReleaseDir\$OutputPrefix*.fwsc" | ForEach-Object {
        $size = $_.Length / 1KB
        Write-Host "  • $($_.Name) ($([int]$size) KB)"
    }
} else {
    Write-Error-Red "Some firmware failed to publish"
    exit 1
}
