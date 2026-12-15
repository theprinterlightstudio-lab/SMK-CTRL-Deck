#Requires -Version 5.0
<#
.SYNOPSIS
    Build and release ARBI MIDI firmware with versioning

.DESCRIPTION
    Builds all firmware variants and copies them to the release folder
    with proper versioning and git tagging.

.PARAMETER Version
    Version string (e.g., v1.0.0)
    If not provided, generates from git commit

.PARAMETER NoTag
    Skip git tagging

.PARAMETER DryRun
    Show what would be done without actually doing it

.EXAMPLE
    .\release-build.ps1 -Version v1.1.0
    .\release-build.ps1  # Auto-version from commit
#>

param(
    [string]$Version,
    [switch]$NoTag,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"

# Colors
$GREEN = "[32m"
$RED = "[31m"
$BLUE = "[36m"
$YELLOW = "[33m"
$RESET = "[0m"

function Write-Success { Write-Host "${GREEN}[✓]${RESET} $args" }
function Write-Error-Red { Write-Host "${RED}[✗]${RESET} $args" }
function Write-Info { Write-Host "${BLUE}[i]${RESET} $args" }
function Write-Warning { Write-Host "${YELLOW}[!]${RESET} $args" }

Write-Host ""
Write-Host "════════════════════════════════════════════════════════════"
Write-Host "${BLUE}  ARBI MIDI Release Builder${RESET}"
Write-Host "════════════════════════════════════════════════════════════"
Write-Host ""

# Configuration
$ReleaseDir = "SMK-CTRL-Deck-Release\dist"
$BuildDir = "build"

# 1. Determine version
if (-not $Version) {
    $CommitHash = git rev-parse --short HEAD
    $CommitDate = git log -1 --format=%ci $CommitHash | Cut-Object -Property Substring -ArgumentList 0, 10
    $Version = "auto-$(Get-Date -Format yyyyMMdd)-$CommitHash"
    Write-Info "Auto-generated version: $Version"
} else {
    Write-Success "Using version: $Version"
}

# 2. Verify firmware exists
Write-Info "Checking firmware files..."
$FirmwareFiles = @(
    "$BuildDir\arbi-midi-smk37-elite.fwsc",
    "$BuildDir\arbi-midi-smk37-pro.fwsc",
    "$BuildDir\arbi-midi-smk37-mke.fwsc"
)

$AllExist = $true
foreach ($fw in $FirmwareFiles) {
    if (Test-Path $fw) {
        $size = (Get-Item $fw).Length / 1KB
        Write-Success "Found: $fw ({0:F0} KB)" -f $size
    } else {
        Write-Error-Red "Missing: $fw"
        $AllExist = $false
    }
}

if (-not $AllExist) {
    Write-Host ""
    Write-Info "Build firmware first:"
    Write-Host "  .\build-all.ps1 -All"
    exit 1
}

# 3. Create release folder if needed
if (-not (Test-Path $ReleaseDir)) {
    Write-Info "Creating release folder: $ReleaseDir"
    New-Item -ItemType Directory -Force -Path $ReleaseDir | Out-Null
}

# 4. Copy firmware to release
Write-Host ""
Write-Info "Copying firmware to release..."

if ($DryRun) {
    foreach ($fw in $FirmwareFiles) {
        $filename = Split-Path $fw -Leaf
        $dest = Join-Path $ReleaseDir $filename
        Write-Host "  [DRY] Copy: $fw → $dest"
    }
} else {
    foreach ($fw in $FirmwareFiles) {
        $filename = Split-Path $fw -Leaf
        $dest = Join-Path $ReleaseDir $filename
        Copy-Item $fw -Destination $dest -Force
        Write-Success "Copied: $filename"
    }
}

# 5. Create release manifest
$Manifest = @{
    version = $Version
    timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
    commit = git rev-parse HEAD
    branch = git rev-parse --abbrev-ref HEAD
    files = @{
        elite = "arbi-midi-smk37-elite.fwsc"
        pro = "arbi-midi-smk37-pro.fwsc"
        mke = "arbi-midi-smk37-mke.fwsc"
    }
    checksums = @{}
}

foreach ($fw in $FirmwareFiles) {
    $filename = Split-Path $fw -Leaf
    $hash = (Get-FileHash $fw -Algorithm SHA256).Hash
    $Manifest.checksums[$filename] = $hash
}

$ManifestPath = Join-Path $ReleaseDir "MANIFEST.json"

if ($DryRun) {
    Write-Host "  [DRY] Create: $ManifestPath"
} else {
    $Manifest | ConvertTo-Json | Set-Content $ManifestPath
    Write-Success "Created manifest: MANIFEST.json"
}

# 6. Git tag (if not skipped)
if (-not $NoTag -and -not $DryRun) {
    Write-Host ""
    Write-Info "Creating git tag: $Version"

    $TagMessage = @"
Release: ARBI MIDI Firmware $Version

Firmware variants:
  - Elite: arbi-midi-smk37-elite.fwsc
  - Pro: arbi-midi-smk37-pro.fwsc
  - MKE: arbi-midi-smk37-mke.fwsc

Features:
  - DAW Mode MCU/HUI switching fix
  - Full 4-protocol cycling: MCU → HUI → ABLETON → FL

Build date: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')
"@

    git tag -a $Version -m $TagMessage
    Write-Success "Tagged: $Version"
}

# 7. Summary
Write-Host ""
Write-Host "════════════════════════════════════════════════════════════"
Write-Info "Release Summary"
Write-Host "════════════════════════════════════════════════════════════"
Write-Host ""
Write-Host "Version:         $Version"
Write-Host "Release Dir:     $ReleaseDir"
Write-Host "Firmware Files:  3 (Elite, Pro, MKE)"
Write-Host "Checksums:       SHA256 calculated"
Write-Host "Manifest:        MANIFEST.json"

if (-not $DryRun) {
    Write-Host "Git Tag:         $(if ($NoTag) { 'Not created' } else { "Created: $Version" })"
} else {
    Write-Host "Git Tag:         [DRY] Would create: $Version"
}

Write-Host ""

if ($DryRun) {
    Write-Warning "DRY RUN MODE - No files were actually created"
    Write-Host ""
    Write-Info "To perform the actual release, run:"
    Write-Host "  .\release-build.ps1 -Version $Version"
} else {
    Write-Success "Release prepared successfully!"
    Write-Host ""
    Write-Info "Release contents at: $ReleaseDir"
    ls -lh $ReleaseDir | Select-Object Name, Length | ForEach-Object {
        Write-Host "  • $($_.Name) ($($_.Length/1KB | %{'{0:F0}' -f $_}) KB)"
    }
    Write-Host ""
    Write-Info "Next steps:"
    Write-Host "  1. Test firmware on hardware"
    Write-Host "  2. Push tag: git push origin $Version"
    Write-Host "  3. Create GitHub release from tag"
}
