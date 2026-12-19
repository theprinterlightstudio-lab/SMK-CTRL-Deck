@echo off
rem SMK CTRL Deck (was ARBI Mouse Helper): builds SMKCtrlDeck.exe here with Windows' own .NET Framework 4 C# compiler (no install).
rem The exe's icon: arbi-mouse-helper.ico (made by ArbiMouseHelper.exe --make-icon; drawn in the code, class Art).
setlocal
set CSC=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe
if not exist "%CSC%" set CSC=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe
if not exist "%CSC%" (
  echo csc.exe not found: .NET Framework 4 is part of Windows 10 / 11, see "Turn Windows features on or off".
  exit /b 1
)
set ICON=
if exist "%~dp0arbi-mouse-helper.ico" set ICON=/win32icon:"%~dp0arbi-mouse-helper.ico"
"%CSC%" /nologo /target:winexe /optimize+ /platform:anycpu /out:"%~dp0SMKCtrlDeck.exe" %ICON% ^
  /r:System.Windows.Forms.dll /r:System.Drawing.dll "%~dp0ArbiMouseHelper.cs" "%~dp0ScreenForm.cs" "%~dp0PatchPages.cs" "%~dp0PatchEditor.cs" "%~dp0DeckTabs.cs" "%~dp0PortRelay.cs" "%~dp0Fm1Link.cs" "%~dp0V2Link.cs" "%~dp0DeckModes.cs" "%~dp0Profiles.cs" "%~dp0DeckIcons.cs" "%~dp0Companion.cs" "%~dp0PatchFaders.cs" "%~dp0PatchFaderEditor.cs" "%~dp0PatchLayout.cs" "%~dp0ThinScroll.cs" "%~dp0DeckTheme.cs"
if errorlevel 1 exit /b 1
echo built %~dp0SMKCtrlDeck.exe
