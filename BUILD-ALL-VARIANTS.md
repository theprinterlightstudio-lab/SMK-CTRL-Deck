# Building SMK CTRL Deck for All Variants

This guide explains how to build **SMK CTRL Deck** firmware for all three SMK-37 variants.

## Variants

- **SMK-37 Elite** (default)
- **SMK-37 Pro** (no MIDI IN due to key matrix)
- **SMK-37 MKE** (alternative model)

## Prerequisites

```powershell
py -m pip install mido python-rtmidi Pillow
```

Ensure you have:
- Python 3.8+ with Pillow
- JieLi toolchain at `~\.jieli\toolchain`
- AC79 SDK at `~\fw-AC79_AIoT_SDK`

## Build All Variants

### From PowerShell (Recommended)

```powershell
cd "G:\FM1 Emulated\FM1 Dev\FM1 MPE\SMK37\ARBI-MIDI-CTRL"

# Build Elite
Write-Host "Building SMK-37 Elite..." -ForegroundColor Cyan
python tools/build_arbi_midi.py
Copy-Item build/arbi-midi-smk37-elite.fwsc SMK-CTRL-Deck-Release/dist/arbi-midi-smk37-elite.fwsc -Force
Write-Host "✅ Elite built" -ForegroundColor Green

# Build Pro (no MIDI IN)
Write-Host "Building SMK-37 Pro..." -ForegroundColor Cyan
$env:MODEL = "pro"
python tools/build_arbi_midi.py
Copy-Item build/arbi-midi-smk37-pro.fwsc SMK-CTRL-Deck-Release/dist/arbi-midi-smk37-pro.fwsc -Force
Write-Host "✅ Pro built" -ForegroundColor Green

# Build MKE
Write-Host "Building SMK-37 MKE..." -ForegroundColor Cyan
$env:MODEL = "mke"
python tools/build_arbi_midi.py
Copy-Item build/arbi-midi-smk37-mke.fwsc SMK-CTRL-Deck-Release/dist/arbi-midi-smk37-mke.fwsc -Force
Write-Host "✅ MKE built" -ForegroundColor Green

Write-Host "`nAll variants built successfully!" -ForegroundColor Green
```

### From Bash/WSL

```bash
cd "/g/FM1 Emulated/FM1 Dev/FM1 MPE/SMK37/ARBI-MIDI-CTRL"

# Build Elite
echo "Building SMK-37 Elite..."
python tools/build_arbi_midi.py
cp build/arbi-midi-smk37-elite.fwsc SMK-CTRL-Deck-Release/dist/

# Build Pro
echo "Building SMK-37 Pro..."
MODEL=pro python tools/build_arbi_midi.py
cp build/arbi-midi-smk37-pro.fwsc SMK-CTRL-Deck-Release/dist/

# Build MKE
echo "Building SMK-37 MKE..."
MODEL=mke python tools/build_arbi_midi.py
cp build/arbi-midi-smk37-mke.fwsc SMK-CTRL-Deck-Release/dist/

echo "✅ All variants built!"
```

## Flashing to Your SMK

After building, flash each variant:

```powershell
cd "G:\FM1 Emulated\FM1 Dev\FM1 MPE\SMK37\ARBI-MIDI-CTRL"

# Flash Elite
py tools/fm1_install.py --info                           # Verify connection
py tools/fm1_install.py build/arbi-midi-smk37-elite.fwsc

# Flash Pro (if you have one)
py tools/fm1_install.py build/arbi-midi-smk37-pro.fwsc

# Flash MKE (if you have one)
py tools/fm1_install.py build/arbi-midi-smk37-mke.fwsc
```

**When prompted: Type `y` and press Enter to confirm**

## What Gets Built

Each variant produces a `.fwsc` file in `SMK-CTRL-Deck-Release/dist/`:

```
arbi-midi-smk37-elite.fwsc  (651 KB)  ← Your SMK
arbi-midi-smk37-pro.fwsc    (651 KB)  ← SMK-37 Pro variant
arbi-midi-smk37-mke.fwsc    (651 KB)  ← SMK-37 MKE variant
```

## Splash Screen

All variants now display: **"SMK CTRL DECK"** ✨

Changes made in:
- `firmware/arbi_midi/am_ui.c` (boot splash)
- `firmware/arbi_midi/am_main.c` (crash screen)

---

**Next:** Flash the Elite firmware to your SMK-37, verify the splash screen displays "SMK CTRL DECK", and confirm it boots correctly!
