#Requires -Version 5.0
<#
.SYNOPSIS
    Setup build environment for ARBI MIDI firmware compilation

.DESCRIPTION
    Configures and verifies all dependencies needed to build ARBI MIDI firmware:
    - Python 3 and Pillow
    - JieLi Toolchain
    - AC79 SDK
    - Git configuration

.PARAMETER DownloadSDK
    Automatically download and extract missing SDK

.PARAMETER DownloadToolchain
    Automatically download and extract missing toolchain

.PARAMETER Verbose
    Show detailed output

.EXAMPLE
    .\setup-build.ps1
    .\setup-build.ps1 -DownloadSDK -DownloadToolchain -Verbose
#>

param(
    [switch]$DownloadSDK,
    [switch]$DownloadToolchain,
    [switch]$Verbose
)

$ErrorActionPreference = "Stop"
$WarningPreference = "Continue"

# Color functions
function Write-Error-Red { Write-Host "[✗] $args" -ForegroundColor Red }
function Write-Success-Green { Write-Host "[✓] $args" -ForegroundColor Green }
function Write-Info-Blue { Write-Host "[i] $args" -ForegroundColor Cyan }
function Write-Warning-Yellow { Write-Host "[!] $args" -ForegroundColor Yellow }

function Test-Command {
    param([string]$Command)
    $null = Get-Command $Command -ErrorAction SilentlyContinue
    return $?
}

function Test-Path-Required {
    param([string]$Path, [string]$Description)
    if (Test-Path $Path) {
        Write-Success-Green "$Description found: $Path"
        return $true
    } else {
        Write-Error-Red "$Description NOT found: $Path"
        return $false
    }
}

# Title
Write-Host "════════════════════════════════════════════════════════════" -ForegroundColor Cyan
Write-Host "  ARBI MIDI Build Environment Setup" -ForegroundColor Cyan
Write-Host "════════════════════════════════════════════════════════════" -ForegroundColor Cyan
Write-Host ""

$SuccessCount = 0
$FailureCount = 0

# 1. Check Python
Write-Info-Blue "Checking Python installation..."
if (Test-Command python) {
    $pythonVersion = python --version 2>&1
    Write-Success-Green "Python found: $pythonVersion"
    $script:PYTHON_CMD = "python"
    $SuccessCount++
} elseif (Test-Command py) {
    $pyVersion = py --version 2>&1
    Write-Success-Green "Python launcher (py) found: $pyVersion"
    $script:PYTHON_CMD = "py"
    $SuccessCount++
} else {
    Write-Error-Red "Python not found"
    Write-Host "  → Install from https://www.python.org/downloads/"
    $FailureCount++
}

# 2. Check Pillow
Write-Info-Blue "Checking Pillow (PIL) installation..."
try {
    & $PYTHON_CMD -c "import PIL; print(f'Pillow {PIL.__version__}')" -ErrorAction Stop
    Write-Success-Green "Pillow is installed"
    $SuccessCount++
} catch {
    Write-Warning-Yellow "Pillow not found"
    Write-Host "  → Installing Pillow..."
    & $PYTHON_CMD -m pip install Pillow --quiet
    if ($LASTEXITCODE -eq 0) {
        Write-Success-Green "Pillow installed successfully"
        $SuccessCount++
    } else {
        Write-Error-Red "Failed to install Pillow"
        $FailureCount++
    }
}

# 3. Check Git
Write-Info-Blue "Checking Git installation..."
if (Test-Command git) {
    $gitVersion = git --version
    Write-Success-Green "Git found: $gitVersion"
    $SuccessCount++
} else {
    Write-Error-Red "Git not found"
    Write-Host "  → Install from https://git-scm.com/"
    $FailureCount++
}

# 4. Check JieLi Toolchain
Write-Info-Blue "Checking JieLi Toolchain..."
$toolchainPath = "$env:USERPROFILE\.jieli\toolchain"
$toolchainBinary = "$toolchainPath\pi32v2\bin\clang"

if (Test-Path $toolchainBinary) {
    Write-Success-Green "JieLi Toolchain found: $toolchainPath"
    $script:JIELI_TOOLCHAIN = $toolchainPath
    $SuccessCount++
} else {
    Write-Warning-Yellow "JieLi Toolchain not found at: $toolchainPath"

    # Check for toolchain.tar.xz in project
    $toolchainArchive = ".\toolchain.tar.xz"
    if (Test-Path $toolchainArchive) {
        Write-Host "  → Found $toolchainArchive, extracting..."
        try {
            # Create directory
            New-Item -ItemType Directory -Force -Path "$env:USERPROFILE\.jieli" | Out-Null

            # Extract using tar (available in Windows 10+)
            tar -xf $toolchainArchive -C "$env:USERPROFILE\.jieli"

            if (Test-Path $toolchainBinary) {
                Write-Success-Green "Toolchain extracted successfully"
                $script:JIELI_TOOLCHAIN = $toolchainPath
                $SuccessCount++
            } else {
                Write-Error-Red "Extraction failed or binary not found"
                $FailureCount++
            }
        } catch {
            Write-Error-Red "Failed to extract toolchain: $_"
            $FailureCount++
        }
    } else {
        Write-Host "  → Run: tools/get_toolchain.sh (or download manually)"
        $FailureCount++
    }
}

# 5. Check AC79 SDK
Write-Info-Blue "Checking AC79 SDK..."
$sdkPaths = @(
    "$env:USERPROFILE\ac79",
    "$env:USERPROFILE\fw-AC79_AIoT_SDK",
    "$env:USERPROFILE\fw-AC79_AIoT_SDK-release-AC79NN_SDK_V1.2.0"
)

$sdkFound = $false
foreach ($sdkPath in $sdkPaths) {
    if (Test-Path "$sdkPath\cpu\wl82\tools\uboot.boot") {
        Write-Success-Green "AC79 SDK found: $sdkPath"
        $script:AC79_SDK = $sdkPath
        $sdkFound = $true
        $SuccessCount++
        break
    }
}

if (-not $sdkFound) {
    Write-Warning-Yellow "AC79 SDK not found in standard locations"
    Write-Host "  Checked:"
    foreach ($path in $sdkPaths) {
        Write-Host "    - $path"
    }
    Write-Host "  → Manual setup required"
    $FailureCount++
}

# 6. Create environment file
Write-Info-Blue "Creating build environment file..."
try {
    $envContent = @"
# Auto-generated build environment configuration
# Generated: $(Get-Date)

export PYTHON=`"$PYTHON_CMD`"
export JIELI_TOOLCHAIN=`"$JIELI_TOOLCHAIN`"
export AC79_SDK=`"$AC79_SDK`"
export MODEL=`"elite`"

echo "[✓] Build environment loaded"
"@

    Set-Content -Path ".env.sh" -Value $envContent -Encoding UTF8
    Write-Success-Green "Build environment file created: .env.sh"
    $SuccessCount++
} catch {
    Write-Warning-Yellow "Failed to create .env.sh: $_"
}

# 7. Summary
Write-Host ""
Write-Host "════════════════════════════════════════════════════════════" -ForegroundColor Cyan
Write-Host "Setup Summary" -ForegroundColor Cyan
Write-Host "════════════════════════════════════════════════════════════" -ForegroundColor Cyan
Write-Host "✓ OK:    $SuccessCount" -ForegroundColor Green
Write-Host "✗ FAIL:  $FailureCount" -ForegroundColor Red
Write-Host ""

if ($FailureCount -eq 0) {
    Write-Success-Green "Build environment is ready!"
    Write-Host ""
    Write-Info-Blue "Next steps:"
    Write-Host "  1. Build Elite variant:   MODEL=elite .\build-all.ps1"
    Write-Host "  2. Build Pro variant:     MODEL=pro .\build-all.ps1"
    Write-Host "  3. Build MKE variant:     MODEL=mke .\build-all.ps1"
    Write-Host "  4. Build all variants:    .\build-all.ps1 -All"
    exit 0
} else {
    Write-Error-Red "Build environment setup incomplete!"
    Write-Host ""
    Write-Info-Blue "To fix:"
    Write-Host "  1. Install missing dependencies"
    Write-Host "  2. Run setup again: .\setup-build.ps1"
    Write-Host "  3. See BUILD_ENVIRONMENT.md for manual setup"
    exit 1
}
