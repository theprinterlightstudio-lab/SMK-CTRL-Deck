@echo off
rem SMK CTRL Deck: install for this user (install-helper.ps1); starts with Windows (add -NoStartup for not).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install-helper.ps1" %*
pause
