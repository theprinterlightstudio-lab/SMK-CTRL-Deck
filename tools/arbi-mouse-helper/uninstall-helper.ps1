# SPDX-License-Identifier: GPL-3.0-only
# SMK CTRL Deck: uninstall (what install-helper.ps1 made). Documents\SMK37_Mouse (the saved spots, titles, PATCH
# pages and their backups) is KEPT. A taskbar pin is removed with right-click > Unpin from taskbar.
$ErrorActionPreference = 'Continue'
$dst = Join-Path $env:LOCALAPPDATA 'SMK CTRL Deck'
$exe = Join-Path $dst 'SMKCtrlDeck.exe'
Get-Process -Name 'SMKCtrlDeck' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } | Stop-Process -Force
Start-Sleep -Milliseconds 500
foreach ($f in 'Programs', 'Desktop', 'Startup') {
    foreach ($n in 'SMK CTRL Deck.lnk', 'ARBI Mouse Helper.lnk') {
        $l = Join-Path ([Environment]::GetFolderPath($f)) $n
        if (Test-Path $l) { Remove-Item $l -Force; Write-Host "Removed $l" }
    }
}
if (Test-Path $dst) { Remove-Item $dst -Recurse -Force; Write-Host "Removed $dst" }
Write-Host "Kept: $([Environment]::GetFolderPath('MyDocuments'))\SMK37_Mouse (pads.ini, fxpages.ini, patch.ini, backup)"
Write-Host "Loopback MIDI ports made on the PORTS tab are kept (Windows MIDI Services)."
