#Requires -Version 5.0
<#
.SYNOPSIS
    Build ARBI MIDI firmware for all or specific hardware variants

.DESCRIPTION
    Builds ARBI MIDI firmware with proper environment configuration and error handling.
    Automatically detects and uses the correct Python, toolchain, and SDK paths.

.PARAMETER Model
    Hardware model to build: elite, pro, mke, or all
    Default: elite

.PARAMETER All
    Build all three variants (Elite, Pro, MKE)

.PARAMETER Verbose
    Show detailed build output

.PARAMETER SkipSetup
    Skip environment check (use if already verified)

.PARAMETER Clean
    Clean build artifacts before building

.EXAMPLE
    .\build-all.ps1                    # Build Elite variant
    .\build-all.ps1 -Model pro         # Build Pro variant
    .\build-all.ps1 -All               # Build all variants
    .\build-all.ps1 -All -Verbose      # Build all with detailed output
#>

param(
    [ValidateSet('elite', 'pro', 'mke')]
    [string]$Model = 'elite',

    [switch]$All,
    [switch]$Verbose,
    [switch]$SkipSetup,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$WarningPreference = "Continue"

# Script configuration
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildDir = Join-Path $ScriptDir "build"
$OutputPrefix = "arbi-midi-smk37-"

# Color functions
function Write-Error-Red { Write-Host "[✗] $args" -ForegroundColor Red }
function Write-Success-Green { Write-Host "[✓] $args" -ForegroundColor Green }
function Write-Info-Blue { Write-Host "[i] $args" -ForegroundColor Cyan }
function Write-Header-Cyan { Write-Host "════ $args ════" -ForegroundColor Cyan }

# Build timestamp
$BuildTimestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"

# 1. Verify Build Environment
Write-Host ""
Write-Header-Cyan "ARBI MIDI Build System"
Write-Host "Build started: $BuildTimestamp"
Write-Host ""

if (-not $SkipSetup) {
    Write-Info-Blue "Verifying build environment..."

    # Check Python
    if (Test-Path ".env.sh") {
        Write-Success-Green "Build environment file found (.env.sh)"
    } else {
        Write-Host "  → Run: .\setup-build.ps1" -ForegroundColor Yellow
        exit 1
    }
}

# Load environment
Write-Info-Blue "Loading build configuration..."
try {
    # Detect Python
    $PYTHON_CMD = "py"
    if (-not (Get-Command py -ErrorAction SilentlyContinue)) {
        $PYTHON_CMD = "python"
    }

    # Test Python and Pillow
    $pillow_check = & $PYTHON_CMD -c "import PIL" 2>&1
    if ($LASTEXITCODE -ne 0) {
        Write-Error-Red "Pillow not installed"
        exit 1
    }

    Write-Success-Green "Python: $PYTHON_CMD"

    # Set environment variables
    $env:PYTHON = $PYTHON_CMD
    $env:JIELI_TOOLCHAIN = "$env:USERPROFILE\.jieli\toolchain"
    $env:AC79_SDK = $env:AC79_SDK -or "$env:USERPROFILE\ac79"

    # Verify critical paths
    if (-not (Test-Path "$env:JIELI_TOOLCHAIN\pi32v2\bin\clang")) {
        Write-Error-Red "Toolchain not found: $env:JIELI_TOOLCHAIN"
        exit 1
    }
    Write-Success-Green "Toolchain: $env:JIELI_TOOLCHAIN"

    if (-not (Test-Path "$env:AC79_SDK")) {
        Write-Error-Red "AC79 SDK not found: $env:AC79_SDK"
        exit 1
    }
    Write-Success-Green "AC79 SDK: $env:AC79_SDK"

} catch {
    Write-Error-Red "Failed to load environment: $_"
    exit 1
}

Write-Host ""

# 2. Determine models to build
$ModelsToB = @()
if ($All) {
    $ModelsToB = @('elite', 'pro', 'mke')
} else {
    $ModelsToB = @($Model)
}

# 3. Clean if requested
if ($Clean) {
    Write-Info-Blue "Cleaning build artifacts..."
    Remove-Item -Path $BuildDir -Recurse -Force -ErrorAction SilentlyContinue | Out-Null
    Write-Success-Green "Build directory cleaned"
    Write-Host ""
}

# 4. Build function
function Build-Variant {
    param([string]$Variant)

    $FirmwareFile = "$OutputPrefix$Variant.fwsc"

    Write-Header-Cyan "Building $Variant variant"
    Write-Info-Blue "Model: $Variant"
    Write-Info-Blue "Output: build/$FirmwareFile"
    Write-Host ""

    try {
        # Set model environment
        $env:MODEL = $Variant

        # Run build
        $BuildStartTime = Get-Date

        if ($Verbose) {
            # Show all output
            & $env:PYTHON tools/build_arbi_midi.py
        } else {
            # Capture output, show summary
            $output = & $env:PYTHON tools/build_arbi_midi.py 2>&1
            if ($LASTEXITCODE -eq 0) {
                # Show last few lines
                Write-Host ($output[-5..-1] -join "`n")
            } else {
                Write-Host $output
            }
        }

        # Check if successful
        if ($LASTEXITCODE -ne 0) {
            Write-Error-Red "Build failed for $Variant"
            return $false
        }

        # Verify output file
        $firmwarePath = Join-Path $BuildDir $FirmwareFile
        if (-not (Test-Path $firmwarePath)) {
            Write-Error-Red "Firmware file not created: $FirmwareFile"
            return $false
        }

        # Get file info
        $fileSize = (Get-Item $firmwarePath).Length / 1KB
        $fileSizeFormatted = "{0:F1} KB" -f $fileSize
        $fileHash = (Get-FileHash $firmwarePath -Algorithm SHA256).Hash.Substring(0, 16)

        $BuildEndTime = Get-Date
        $BuildDuration = ($BuildEndTime - $BuildStartTime).TotalSeconds

        Write-Success-Green "Build completed: $Variant"
        Write-Host "  File: $FirmwareFile ($fileSizeFormatted)"
        Write-Host "  SHA256: $fileHash..."
        Write-Host "  Time: $([int]$BuildDuration)s"
        Write-Host ""

        return $true

    } catch {
        Write-Error-Red "Exception during build: $_"
        Write-Host $_.Exception
        return $false
    }
}

# 5. Execute builds
$SuccessCount = 0
$FailureCount = 0

foreach ($variant in $ModelsToB) {
    if (Build-Variant -Variant $variant) {
        $SuccessCount++
    } else {
        $FailureCount++
    }
}

# 6. Summary
Write-Host "════════════════════════════════════════════════════════════"
Write-Host "Build Summary" -ForegroundColor Cyan
Write-Host "════════════════════════════════════════════════════════════"
Write-Host ""
Write-Host "Builds started: $(Get-Date -Format 'HH:mm:ss')"
Write-Host "✓ Success: $SuccessCount" -ForegroundColor Green
Write-Host "✗ Failed:  $FailureCount" -ForegroundColor Red
Write-Host ""

if ($FailureCount -eq 0) {
    Write-Success-Green "All builds completed successfully!"
    Write-Host ""
    Write-Info-Blue "Firmware packages created:"
    foreach ($variant in $ModelsToB) {
        $fw = Join-Path $BuildDir "$OutputPrefix$variant.fwsc"
        if (Test-Path $fw) {
            $size = (Get-Item $fw).Length / 1KB
            Write-Host "  • $fw ({0:F0} KB)" -f $size -ForegroundColor Green
        }
    }
    Write-Host ""
    Write-Info-Blue "Next steps:"
    Write-Host "  1. Test on hardware"
    Write-Host "  2. Flash: py tools/fm1_install.py build/$OutputPrefix$Model.fwsc"
    Write-Host "  3. Verify: GLOBE + FADER BANK cycles MCU → HUI → ABLETON → FL"
    exit 0
} else {
    Write-Error-Red "Some builds failed!"
    Write-Host ""
    Write-Info-Blue "Troubleshooting:"
    Write-Host "  1. Run: .\setup-build.ps1 -Verbose"
    Write-Host "  2. Check BUILD_ENVIRONMENT.md for manual setup"
    Write-Host "  3. See build output above for specific errors"
    exit 1
}
