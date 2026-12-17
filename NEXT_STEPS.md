# Next Steps - Building Firmware with DAW Mode Fix

## Status ✓ Complete

### What Was Done
1. ✓ **Identified the issue**: DAW Mode cycling was broken (stuck on ABLETON PUSH/FL STUDIO)
2. ✓ **Fixed the code**: Modified `firmware/arbi_midi/am_personality.c` to restore full 4-mode cycling
3. ✓ **Committed changes**: Git commit `feeccdc` with the DAW Mode fix
4. ✓ **Updated documentation**: Added DAW_MODE_FIX.md and BUILD_SUMMARY.md

### Code Changes Summary
**File: `firmware/arbi_midi/am_personality.c`**
- Line 50-53: Updated documentation
- Line 3330: Corrected control documentation  
- Line 3766-3775: **Main fix** - Restored full DAW mode cycling using modulo arithmetic

**Result**: GLOBE + FADER BANK now cycles MCU → HUI → ABLETON PUSH → FL STUDIO → (loop)

## Building the Firmware

### Prerequisites ✓
- ✓ Python 3 (`py` launcher)
- ✓ Pillow (installed)
- ✓ JieLi Toolchain (extracted to `~/.jieli/toolchain`)
- ✗ AC79_SDK (SDK path needs verification)

### AC79_SDK Issue

The build system is looking for `uboot.boot` in the SDK directory. The SDK appears to be incomplete.

**Current SDK Location:**
```
~/fw-AC79_AIoT_SDK-release-AC79NN_SDK_V1.2.0
```

**Solution Options:**

**Option 1: Use WSL with Docker**
The build script mentions support for Docker on non-Linux systems. If Docker is installed:
```bash
# Docker will handle the cross-compilation
cd G:/FM1\ Emulated/FM1\ Dev/FM1\ MPE/SMK37/ARBI-MIDI-CTRL
export PYTHON=py MODEL=elite
bash ./build-arbi-midi.sh
```

**Option 2: Obtain Complete AC79_SDK**
Download from JieLi or the project's upstream (ARBI MPE 1):
```
# The complete SDK should be at:
~/ac79/cpu/wl82/tools/uboot.boot
# Or 
~/fw-AC79_AIoT_SDK/cpu/wl82/tools/uboot.boot
```

**Option 3: Use Existing Build System**
If the ARBI MPE 1 SMK37 project is available locally, use its build infrastructure:
```bash
cd ../../../ARBI_MPE_1_SMK37/
./build.sh  # This builds the full ARBI MPE tree
```

### Manual Build Commands

Once AC79_SDK is properly configured:

```bash
cd "G:/FM1 Emulated/FM1 Dev/FM1 MPE/SMK37/ARBI-MIDI-CTRL"

# Set environment variables
export PYTHON=py
export JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"
export AC79_SDK="$HOME/ac79"  # or correct SDK path

# Build all 3 variants
MODEL=elite bash ./build-arbi-midi.sh
# → build/arbi-midi-smk37-elite.fwsc

MODEL=pro bash ./build-arbi-midi.sh
# → build/arbi-midi-smk37-pro.fwsc

MODEL=mke bash ./build-arbi-midi.sh
# → build/arbi-midi-smk37-mke.fwsc
```

### Expected Output

Each build should produce:
- `build/arbi-midi-smk37-{elite,pro,mke}.fwsc` (~637 KB compressed)
- Build output showing:
  - Successfully compiled firmware
  - Generated fonts and assets
  - Created firmware package
  - Verified checksums

## Verification Steps

After building, verify the firmware contains the fix:

**1. Check firmware package integrity:**
```bash
ls -lh build/arbi-midi-smk37-*.fwsc
# Should show 3 files, each ~637 KB
```

**2. Verify source contains the fix:**
```bash
grep -n "cycle DAW modes MCU" firmware/arbi_midi/am_personality.c
# Should find line with the new comment
```

**3. Confirm git history:**
```bash
git log --oneline -n 5
# Should show: feeccdc DAW Mode: restore GLOBE + FADER BANK...
```

## Installation & Testing

Once firmware is built:

### Flash Firmware
```bash
# Using the installation tool (Windows)
py tools/fm1_install.py build/arbi-midi-smk37-elite.fwsc
```

### Test on Hardware
1. **Power on SMK-37** (with ARBI MIDI firmware)
2. **Enter DAW MODE**:
   - Press `GLOBE + KNOB BANK` to reach DAW MODE (from MIDI CTRL)
3. **Test full cycle**:
   - Press `GLOBE + FADER BANK` repeatedly
   - Should see splashes for: MCU → HUI → ABLETON PUSH → FL STUDIO → MCU
4. **Connect to DAW**:
   - Test MCU protocol with Cubase/Logic/etc
   - Test HUI protocol with Pro Tools
   - Test ABLETON PUSH with Ableton Live
   - Test FL STUDIO with FL Studio

### Verify Settings Persist
1. Switch to HUI using `GLOBE + FADER BANK`
2. Power off SMK-37
3. Power on and enter DAW MODE
4. Should return to HUI (last selected protocol)

## Troubleshooting

**If build fails with "no toolchain":**
- Verify: `ls -la ~/.jieli/toolchain/pi32v2/bin/clang`
- If file exists but bash reports error, check Windows file permissions
- May need to re-extract: `cd ~/.jieli && tar -xf /path/to/toolchain.tar.xz`

**If build fails with "no AC79_SDK":**
- Verify SDK location has the structure: `cpu/wl82/tools/uboot.boot`
- Try setting explicit path: `export AC79_SDK=/path/to/sdk`
- Or use Docker if available

**If firmware flashing fails:**
- Verify firmware package: `file build/arbi-midi-smk37-elite.fwsc`
- Should report: compressed data, XZ
- Check SMK-37 is in bootloader or updatable state
- Try manufacturer's updater to restore stock, then retry

## Success Indicators ✓

After successful build and test:
- [ ] Firmware builds without errors (3 variants)
- [ ] `GLOBE + FADER BANK` cycles all 4 DAW modes
- [ ] Splash screens show: MCU, HUI, ABLETON PUSH, FL STUDIO
- [ ] Can switch between MCU and HUI without getting stuck
- [ ] Entering DAW MODE starts at MCU (not ABLETON PUSH)
- [ ] Settings persist across power cycles
- [ ] All 3 hardware variants work identically

## Files Modified

```
firmware/arbi_midi/am_personality.c
├─ Line 50-53: Documentation
├─ Line 3330: Control comments
└─ Line 3766-3775: Main fix (8 lines)
   └─ Now uses: (am.dawm + 1u) % AM_DW_N
```

**Git Commit:** `feeccdc` on branch `feat/keys-channel-shortcuts`

## Support & Questions

For issues with:
- **Build system**: Check ARBI MIDI README.md § Build section
- **AC79_SDK**: Check ARBI MPE 1 SMK37 project for complete SDK
- **Firmware flashing**: See docs/arbi-midi/HARDWARE-TEST-STAGE3.md
- **DAW protocols**: See docs/arbi-midi/smb-handshake-feedback.md (MCU/HUI specs)

## Related Documentation

- `DAW_MODE_FIX.md` - Detailed explanation of the code fix
- `BUILD_SUMMARY.md` - Complete build documentation
- `firmware/arbi_midi/README.md` - Stage descriptions and build instructions
- `docs/arbi-midi/smb-handshake-feedback.md` - MCU/HUI protocol details
