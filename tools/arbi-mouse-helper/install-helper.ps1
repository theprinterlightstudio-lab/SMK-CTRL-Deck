# SPDX-License-Identifier: GPL-3.0-only
# SMK CTRL Deck (was ARBI Mouse Helper): install for this Windows user (no admin rights needed).
#   copies SMKCtrlDeck.exe to %LOCALAPPDATA%\SMK CTRL Deck\
#   Start Menu + Desktop shortcuts "SMK CTRL Deck" (AppUserModelID ARBI.SMKCtrlDeck: the taskbar groups and pins it);
#   starts with Windows (Startup folder shortcut) unless -NoStartup; GLOBAL > HELPER has the same checkbox
#   the old ARBI Mouse Helper: stopped, its shortcuts removed (Start Menu, Desktop, Startup, a taskbar pin's .lnk);
#   its folder %LOCALAPPDATA%\ARBI Mouse Helper is moved aside to "ARBI Mouse Helper (old <date>)" (delete it when
#   you like). Saved spots, titles and PATCH pages stay in Documents\SMK37_Mouse (both versions use it).
# Run: install-helper.bat   or   powershell -ExecutionPolicy Bypass -File install-helper.ps1 [-NoStartup]
param([switch]$NoStartup, [switch]$Startup)
$ErrorActionPreference = 'Stop'
$src = Join-Path $PSScriptRoot 'SMKCtrlDeck.exe'
if (-not (Test-Path $src)) { Write-Host "SMKCtrlDeck.exe not found next to this script: run build-helper.bat first."; exit 1 }
$dst = Join-Path $env:LOCALAPPDATA 'SMK CTRL Deck'
$exe = Join-Path $dst 'SMKCtrlDeck.exe'

$running = @(Get-Process -Name 'SMKCtrlDeck', 'ArbiMouseHelper', 'ArbiMouseHelper-stage2e' -ErrorAction SilentlyContinue)
if ($running.Count -gt 0) {
    Write-Host "Stopping the running helper ($($running.Count)) so the new one can start..."
    $running | Stop-Process -Force
    Start-Sleep -Milliseconds 700
}

# the old name: its shortcuts removed, its program folder moved aside (not deleted)
$oldLinks = @((Join-Path ([Environment]::GetFolderPath('Programs')) 'ARBI Mouse Helper.lnk'),
              (Join-Path ([Environment]::GetFolderPath('Desktop')) 'ARBI Mouse Helper.lnk'),
              (Join-Path ([Environment]::GetFolderPath('Startup')) 'ARBI Mouse Helper.lnk'),
              (Join-Path $env:APPDATA 'Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\ARBI Mouse Helper.lnk'))
$hadStartup = Test-Path $oldLinks[2]
foreach ($l in $oldLinks) { if (Test-Path $l) { Remove-Item $l -Force; Write-Host "Removed the old shortcut $l" } }
$oldDir = Join-Path $env:LOCALAPPDATA 'ARBI Mouse Helper'
if (Test-Path $oldDir) {
    $aside = Join-Path $env:LOCALAPPDATA ("ARBI Mouse Helper (old " + (Get-Date -Format 'yyyy-MM-dd HHmmss') + ")")
    Move-Item $oldDir $aside
    Write-Host "Moved the old program folder to $aside"
}

New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item $src $exe -Force
Write-Host "Copied to $exe"

function New-HelperLink([string]$lnk) {
    $p = Start-Process -FilePath $exe -ArgumentList @('--shortcut', "`"$lnk`"") -Wait -PassThru
    if ($p.ExitCode -ne 0 -or -not (Test-Path $lnk)) { throw "could not write $lnk" }
    Write-Host "Shortcut: $lnk"
}
New-HelperLink (Join-Path ([Environment]::GetFolderPath('Programs')) 'SMK CTRL Deck.lnk')
New-HelperLink (Join-Path ([Environment]::GetFolderPath('Desktop')) 'SMK CTRL Deck.lnk')
$pinned = Join-Path $env:APPDATA 'Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\SMK CTRL Deck.lnk'
if (Test-Path $pinned) { New-HelperLink $pinned }
$boot = Join-Path ([Environment]::GetFolderPath('Startup')) 'SMK CTRL Deck.lnk'
if ($NoStartup) { if (Test-Path $boot) { Remove-Item $boot; Write-Host "Start with Windows: off" } }
else { New-HelperLink $boot; Write-Host "Start with Windows: on" }

# (Explorer may still show an old or blank icon from its cache: refresh it)
$ie = Join-Path $env:WINDIR 'System32\ie4uinit.exe'
if (Test-Path $ie) {
    Start-Process -FilePath $ie -ArgumentList '-ClearIconCache' -Wait -ErrorAction SilentlyContinue
    Start-Process -FilePath $ie -ArgumentList '-show' -Wait -ErrorAction SilentlyContinue
}
Start-Process -FilePath $exe -WorkingDirectory $dst
Write-Host ""
Write-Host "SMK CTRL Deck is running (taskbar button + tray icon). Double-click the tray icon: the editor."
Write-Host "An old ARBI Mouse Helper pin on the taskbar: right-click it > Unpin, then pin SMK CTRL Deck."
