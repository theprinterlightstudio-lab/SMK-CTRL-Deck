# Ableton Push SMK-37 Script Installation Script
# Automatically installs script to correct Ableton Live folder
# Usage: .\install-ableton.ps1

param(
    [string]$AbletonVersion = $null,
    [switch]$ShowMenu = $false,
    [switch]$DryRun = $false
)

function Get-AbletonVersions {
    $appDataPath = $env:APPDATA
    $abletonBase = Join-Path $appDataPath "Ableton"

    if (-not (Test-Path $abletonBase)) {
        return @()
    }

    Get-ChildItem -Path $abletonBase -Directory -Filter "Live*" |
        Sort-Object -Property Name -Descending |
        ForEach-Object { $_.Name }
}

function Select-AbletonVersion {
    param([string[]]$Versions)

    if ($Versions.Count -eq 0) {
        Write-Host "❌ No Ableton Live installations found!" -ForegroundColor Red
        Write-Host ""
        Write-Host "Please ensure Ableton Live is installed and has been run at least once."
        exit 1
    }

    if ($Versions.Count -eq 1) {
        Write-Host "✓ Found Ableton version: $($Versions[0])" -ForegroundColor Green
        return $Versions[0]
    }

    Write-Host ""
    Write-Host "Multiple Ableton versions found:" -ForegroundColor Cyan
    for ($i = 0; $i -lt $Versions.Count; $i++) {
        Write-Host "  $($i + 1). $($Versions[$i])"
    }

    Write-Host ""
    $choice = Read-Host "Select version (1-$($Versions.Count))"

    if ($choice -match '^\d+$' -and $choice -ge 1 -and $choice -le $Versions.Count) {
        return $Versions[[int]$choice - 1]
    }

    Write-Host "❌ Invalid selection" -ForegroundColor Red
    exit 1
}

function Install-Script {
    param(
        [string]$AbletonVersion,
        [string]$ScriptSource,
        [bool]$DryRun
    )

    # Determine script path
    $appDataPath = $env:APPDATA
    $remoteScriptsPath = Join-Path $appDataPath "Ableton\$AbletonVersion\Remote Scripts"
    $scriptDestPath = Join-Path $remoteScriptsPath "ableton_push_smk"

    # Verify paths
    if (-not (Test-Path $remoteScriptsPath)) {
        Write-Host "❌ Remote Scripts folder not found:" -ForegroundColor Red
        Write-Host "   $remoteScriptsPath"
        exit 1
    }

    if (-not (Test-Path $ScriptSource)) {
        Write-Host "❌ Script source folder not found:" -ForegroundColor Red
        Write-Host "   $ScriptSource"
        exit 1
    }

    # Show what will be done
    Write-Host ""
    Write-Host "Installation Details:" -ForegroundColor Cyan
    Write-Host "  Source:      $ScriptSource"
    Write-Host "  Destination: $scriptDestPath"
    Write-Host "  Ableton:     $AbletonVersion"
    Write-Host ""

    # Check if already installed
    if (Test-Path $scriptDestPath) {
        Write-Host "⚠️  Script already installed at destination" -ForegroundColor Yellow
        Write-Host ""
        $confirm = Read-Host "Overwrite existing installation? (Y/N)"

        if ($confirm -notmatch '^[Yy]') {
            Write-Host "Cancelled." -ForegroundColor Yellow
            exit 0
        }

        Write-Host "Removing old installation..." -ForegroundColor Yellow
        if (-not $DryRun) {
            Remove-Item -Path $scriptDestPath -Recurse -Force | Out-Null
        }
    }

    # Copy script
    if ($DryRun) {
        Write-Host "🔍 DRY RUN: Would copy script..." -ForegroundColor Cyan
    } else {
        Write-Host "📋 Copying script..." -ForegroundColor Cyan
        Copy-Item -Path $ScriptSource -Destination $scriptDestPath -Recurse -Force

        if ($?) {
            Write-Host "✓ Script copied successfully" -ForegroundColor Green
        } else {
            Write-Host "❌ Failed to copy script" -ForegroundColor Red
            exit 1
        }
    }

    # Verify installation
    if (-not $DryRun) {
        $initFile = Join-Path $scriptDestPath "__init__.py"
        if (Test-Path $initFile) {
            Write-Host "✓ Installation verified" -ForegroundColor Green
        } else {
            Write-Host "❌ Installation verification failed" -ForegroundColor Red
            exit 1
        }
    }

    return $scriptDestPath
}

function Show-NextSteps {
    param([string]$InstallPath)

    Write-Host ""
    Write-Host "✅ Installation Complete!" -ForegroundColor Green
    Write-Host ""
    Write-Host "Next Steps:" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "1. Close Ableton Live completely (not just minimize)"
    Write-Host "   - Fully close the application"
    Write-Host ""
    Write-Host "2. Reopen Ableton Live"
    Write-Host "   - Script will be loaded automatically"
    Write-Host ""
    Write-Host "3. Configure in Ableton:"
    Write-Host "   - Go to Preferences → Link, Tempo, MIDI"
    Write-Host "   - Under 'Control Surfaces', click [+]"
    Write-Host "   - Select 'Ableton Push SMK' from dropdown"
    Write-Host "   - Set Input: SMK-37"
    Write-Host "   - Set Output: SMK-37"
    Write-Host ""
    Write-Host "4. Click OK and restart Ableton"
    Write-Host ""
    Write-Host "Script Location:" -ForegroundColor Cyan
    Write-Host "  $InstallPath"
    Write-Host ""
    Write-Host "For more info, see QUICKSTART.md" -ForegroundColor Cyan
}

# Main execution
function Main {
    Clear-Host
    Write-Host "╔════════════════════════════════════════╗" -ForegroundColor Cyan
    Write-Host "║ Ableton Push SMK-37 Script Installer   ║" -ForegroundColor Cyan
    Write-Host "╚════════════════════════════════════════╝" -ForegroundColor Cyan
    Write-Host ""

    # Get current script directory
    $scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
    $abletonPushDir = Join-Path $scriptDir "ableton_push_smk"

    # Verify script exists
    if (-not (Test-Path $abletonPushDir)) {
        Write-Host "❌ Script folder not found:" -ForegroundColor Red
        Write-Host "   $abletonPushDir"
        exit 1
    }

    # Get Ableton versions
    $versions = @(Get-AbletonVersions)

    # Select version
    if ($AbletonVersion) {
        $selected = $AbletonVersion
    } else {
        $selected = Select-AbletonVersion -Versions $versions
    }

    # Install
    $installPath = Install-Script -AbletonVersion $selected -ScriptSource $abletonPushDir -DryRun $DryRun

    # Show next steps
    Show-NextSteps -InstallPath $installPath

    Write-Host ""
    Read-Host "Press Enter to exit"
}

# Run main
Main
