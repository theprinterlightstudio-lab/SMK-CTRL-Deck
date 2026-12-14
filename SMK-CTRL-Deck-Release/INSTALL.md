# Installation Guide

## 📦 Firmware Installation

### Prerequisites
- Python 3.8+ installed
- Packages: `mido`, `python-rtmidi`
- SMK-37 Elite connected via USB
- Windows, macOS, or Linux

### Step 1: Install Python Packages

**Windows (PowerShell):**
```powershell
py -m pip install mido python-rtmidi
```

**macOS/Linux:**
```bash
python3 -m pip install mido python-rtmidi
```

### Step 2: Check SMK Connection

```bash
py tools/fm1_install.py --info
```

You should see output like:
```
Found: COM3 "SMK-37 Elite" (ota-smk37-elite)
```

### Step 3: Install Firmware

```bash
py tools/fm1_install.py arbi-midi-smk37-elite.fwsc
```

**Expected output:**
```
Installing to: COM3 (SMK-37 Elite)
Stage 1: Loading... [████████████████] 100%
Stage 2: Writing... [████████████████] 100%
Install complete! Restart device.
```

After installation, the SMK should reboot and display the ARBI MIDI splash screen.

### Step 4: Verify Installation

- Look for ARBI MIDI logo on SMK display
- Press each mode button (KNOBS, FADERS, GLOBAL, FX, KEYS, PATCH)
- All pages should display correctly

---

## 🖥️ Helper Application Setup

### Prerequisites
- Windows 7, 8, 10, or 11
- .NET Framework 4.0+ (included by default)
- ARBI MIDI firmware on SMK-37 Elite

### Step 1: Run the Helper

1. Locate `SMKCtrlDeck.exe` in the release folder
2. Double-click to run (no installation required)
3. First launch may take a few seconds

### Step 2: Connect Your SMK

1. Plug SMK-37 Elite into USB port on your computer
2. Helper will auto-detect and show connection status
3. You should see "Connected ✓" in the status bar

### Step 3: Navigate to PATCH Page

1. Click the **PATCH** button at the top of the Helper window
2. You should see the current PATCH configuration from your SMK
3. If SMK page is different, Helper will sync automatically

### Step 4: Edit a Control

1. Click on any **knob** (top 2×4 grid) or **pad** (bottom section)
2. The editor panel appears on the right
3. Set the **Control Type** (CC, NOTE, MOUSE, KEYBOARD, PLUGIN ACTION, etc.)
4. Configure parameters (CC#, channel, etc.)
5. Click **SYNC** to send to SMK
6. Changes should appear immediately on the SMK

### Step 5: Save Your Profile (Optional)

1. Click **File** → **Save As**
2. Choose a filename (e.g., `my_setup.ini`)
3. Profile is saved with all your settings

---

## 🔙 Recovery / Downgrade

If you need to restore stock firmware:

### Method 1: UBOOT Mode (Recommended)

1. Hold **OCTAVE-** + **OCTAVE+** for 5 seconds
2. SMK enters UBOOT mode (you'll see a different boot screen)
3. Use the **official SMK firmware updater** to install stock firmware
4. Restart SMK when done

### Method 2: Fresh Installation

1. Reinstall ARBI MIDI or stock firmware:
   ```bash
   py tools/fm1_install.py arbi-midi-smk37-elite.fwsc  # Install latest ARBI MIDI
   # OR
   py tools/fm1_install.py stock-firmware.fwsc         # Install stock (obtain from JieLi)
   ```

---

## ❓ Common Issues

### "Port not found" Error

**Problem:**
```
ERROR: SMK not found (checked COM3, COM5)
```

**Solution:**
1. Unplug SMK USB cable
2. Wait 2 seconds
3. Reconnect USB cable
4. Verify port in Windows Device Manager (Ports section)
5. Try again

### "Invalid model" Error

**Problem:**
```
ERROR: Device is SMK-37 Pro, expected SMK-37 Elite
```

**Solution:**
- This firmware is for **SMK-37 Elite only**
- Do not install on SMK-37 Pro or other models
- Use the appropriate firmware for your model

### Helper Shows "Not Connected"

**Problem:**
- Helper can't find SMK even though it's plugged in

**Solution:**
1. Check Windows Sound & Audio Devices:
   - Right-click volume icon → Sound settings
   - Scroll to Inputs → verify "SMK-37 Elite" is listed
2. If not listed:
   - Unplug SMK
   - Restart computer
   - Plug SMK back in
3. Try running Helper as Administrator:
   - Right-click `SMKCtrlDeck.exe` → Run as administrator

### PATCH Page Doesn't Sync

**Problem:**
- Edited control, clicked SYNC, but SMK doesn't update

**Solution:**
1. Verify you're on PATCH page (look at SMK display)
2. Close Helper completely
3. Unplug SMK
4. Wait 3 seconds
5. Plug SMK back in
6. Reopen Helper
7. Try SYNC again

---

## 📚 Next Steps

1. **Read the Full Guide:** Open `web/index.html` or `docs/USER_GUIDE.md`
2. **Configure Your PATCH Page:** See examples in USER_GUIDE.md
3. **Explore Modes:** Try KNOBS, FADERS, KEYS, etc. on your SMK
4. **Save Your Profile:** Use File → Save As in Helper to backup your config

---

## 🎯 Quick Command Reference

### Firmware
```bash
# Check port
py tools/fm1_install.py --info

# Install ARBI MIDI
py tools/fm1_install.py arbi-midi-smk37-elite.fwsc

# Install from custom port
py tools/fm1_install.py --port COM5 arbi-midi-smk37-elite.fwsc
```

### Helper
```bash
# Run portable app (Windows)
SMKCtrlDeck.exe

# Run as admin (if connection issues)
runas /user:Administrator SMKCtrlDeck.exe

# Self-test (verify installation)
SMKCtrlDeck.exe --selftest
```

---

## 📞 Support

If you encounter issues:

1. **Check troubleshooting** in `docs/USER_GUIDE.md`
2. **Report issues** on GitHub: [github.com/arbibarbarona/smk-ctrl-deck](https://github.com/arbibarbarona/smk-ctrl-deck)
3. **Contact:** arbibarbarona@gmail.com

---

**Happy controlling! 🎛️**
