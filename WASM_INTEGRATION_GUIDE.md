# WASM Integration Guide — From Firmware to Browser

**Goal:** Compile firmware to WebAssembly and run in Device Studio  
**Time:** ~30 minutes  
**Status:** Phase 3.2.2 (Framework complete, awaiting compilation)

---

## Overview

```
Firmware (C)
    ↓ [emcc - Emscripten Compiler]
    ↓
felucca.wasm (240-500 KB)
    ↓ [Copy to web/emu/]
    ↓
Device Studio
    ├─ Mode: Virtual (working now)
    └─ Mode: Firmware (after WASM)
```

---

## Step 1: Install Emscripten

Emscripten is the compiler that turns C code into WebAssembly.

### macOS
```bash
brew install emscripten
emcc --version  # Verify
```

### Windows (WSL)
```bash
# Install Emscripten SDK
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install latest
./emsdk activate latest
source ./emsdk_env.sh

# Add to ~/.bashrc or ~/.zshrc for persistence:
# source ~/emsdk/emsdk_env.sh

emcc --version  # Verify
```

### Linux (Ubuntu/Debian)
```bash
sudo apt-get update
sudo apt-get install emscripten
emcc --version  # Verify
```

### Docker (if native install doesn't work)
```bash
docker run -it --rm -v $(pwd):/src emscripten/emsdk
# Then run build.sh inside container
```

---

## Step 2: Prepare Firmware

The firmware needs to export specific functions for WASM to call.

### Required Exports

Your firmware must have these C functions:

```c
// Initialization
void _initialize(void);
void web_boot(void);

// Main loop
void web_tick(void);

// Input handling
void web_button_down(uint8_t index);
void web_button_up(uint8_t index);
void web_key_down(uint8_t index);
void web_key_up(uint8_t index);
void web_knob_turn(uint8_t index, int8_t delta);

// MIDI
void web_midi_rx(uint8_t status, uint8_t data1, uint8_t data2);

// SysEx
void web_sysex_in(const uint8_t *data, uint16_t len);
uint8_t *web_sysex_out(void);

// Output
uint16_t *web_get_fb(void);    // 240x240 RGB565 framebuffer
uint8_t *web_get_leds(void);   // LED state
void *web_get_cards(void);     // Knob card data

// Flash
void web_nor_erase(uint32_t addr, uint32_t len);

// Memory management (auto-exported)
void *malloc(size_t size);
void free(void *ptr);
```

If your firmware doesn't have these, add stubs:

```c
// In firmware/src/web_stubs.c (new file)

#ifdef WASM

void web_tick(void) { }
void web_button_down(uint8_t i) { }
void web_button_up(uint8_t i) { }
// ... etc

#endif
```

---

## Step 3: Compile to WASM

### Option A: Use Build Script (Recommended)

```bash
cd web/emu
./build.sh
```

**Output:** `web/emu/felucca.wasm` (if successful)

### Option B: Manual Compilation

```bash
emcc \
  -O3 \
  -s WASM=1 \
  -s TOTAL_MEMORY=65536 \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s EXPORTED_FUNCTIONS='["_initialize","_malloc","_free","_web_tick","_web_boot","_web_button_down","_web_button_up","_web_key_down","_web_key_up","_web_knob_turn","_web_midi_rx","_web_sysex_in","_web_sysex_out","_web_get_fb","_web_get_leds","_web_nor_erase"]' \
  -I firmware/hal \
  -I firmware/src \
  firmware/arbi_midi/*.c \
  -o web/emu/felucca.wasm
```

### Expected Output

```
✓ emcc found: emscripten/X.X.X
✓ wasm-opt found
=== Stage 1: Compile Firmware to WASM ===
...
✓ Compilation complete
=== Stage 2: Extract WASM ===
✓ WASM extracted: felucca.wasm
=== Stage 3: Optimize ===
✓ Optimized with wasm-opt
=== Build Complete ===
Output: web/emu/felucca.wasm
Size: 240 KB (240000 bytes)
```

---

## Step 4: Test in Browser

### Start HTTP Server

```bash
cd web
python -m http.server 8000
```

### Open Device Studio

```
http://localhost:8000/device_studio.html
```

### Verify WASM Loading

Open browser console (F12):
```
✓ WASM firmware found
Device Studio Controls:
  Arrow Up/Down: Knob 0
  0-9: Buttons
  Mode: Virtual (always ready), Firmware (needs felucca.wasm)
```

### Test Virtual Mode (Should Already Work)

1. Click "Virtual" button (should be active)
2. Click "Power On"
3. Press arrow keys to turn knob
4. Watch LCD display update

### Test Firmware Mode (After WASM)

1. Click "Firmware" button (should be enabled if WASM found)
2. Click "Power On"
3. Watch for firmware to load in status bar
4. Test same controls as virtual mode

---

## Step 5: Troubleshooting

### "WASM firmware not found"

**Problem:** `web/emu/felucca.wasm` doesn't exist

**Solution:**
1. Run `web/emu/build.sh`
2. Check for errors in build output
3. Ensure emcc is in PATH: `which emcc`

### "Firmware load failed: Failed to fetch WASM"

**Problem:** HTTP server can't serve WASM file

**Solution:**
1. Check file exists: `ls -la web/emu/felucca.wasm`
2. Check permissions: `chmod 644 web/emu/felucca.wasm`
3. Restart HTTP server
4. Clear browser cache: Ctrl+Shift+Delete

### "Error: memory access out of bounds"

**Problem:** WASM memory too small or firmware accessing invalid memory

**Solution:**
1. Increase memory in build.sh: `-s TOTAL_MEMORY=131072`
2. Recompile: `web/emu/build.sh`
3. Test virtual mode first (shows same display logic)

### "WASM binary is large (>2MB)"

**Problem:** Compiled WASM is too large

**Solutions:**
1. Ensure wasm-opt is installed: `brew install binaryen`
2. Use `-O3` optimization in emcc
3. Strip unused firmware features
4. Use Link Time Optimization (LTO): `-s LTO=1`

### Device Studio shows "not implemented"

**Problem:** Old Device Studio code hasn't been reloaded

**Solution:**
1. Hard refresh: Ctrl+Shift+R (or Cmd+Shift+R on Mac)
2. Clear browser cache
3. Restart HTTP server

### Audio context error

**Problem:** `AudioContext` initialization failed

**Solutions:**
1. Click firmware button after page loads (requires user gesture)
2. Run on HTTPS (some browsers require it)
3. Check browser console for error details

---

## Step 6: Verification Checklist

After WASM loads, verify everything works:

### Virtual Mode
- [ ] "Virtual" button clickable
- [ ] "Power On" starts animation
- [ ] Arrow keys turn knob 0
- [ ] Battery indicator visible
- [ ] Knob cards update
- [ ] Screenshot works

### Firmware Mode
- [ ] "Firmware" button clickable (if WASM present)
- [ ] Firmware mode loads without errors
- [ ] LCD displays same visual structure
- [ ] Battery indicator visible
- [ ] "Power On" starts firmware
- [ ] Inputs reach firmware (use browser console)

### Both Modes
- [ ] Mode switching works
- [ ] State resets on mode change
- [ ] Status bar shows active mode
- [ ] Performance stats update
- [ ] Screenshot works in both modes

---

## Step 7: What to Test Next

### Firmware Validation
```javascript
// In browser console:
// 1. Switch to firmware mode
// 2. Power on
// 3. Check these functions work:

device.pressButton(0);      // Should update firmware state
device.turnKnob(0, 1);      // Should move knob
device.snapshot();          // Should show firmware state
```

### Display Comparison
1. Set both modes to same knob values
2. Take screenshot from each mode
3. Compare LCD rendering
4. Should look identical

### Real Hardware
1. Load firmware on SMK-37
2. Compare behavior to Device Studio
3. Test MIDI input/output
4. Verify battery display

---

## Build Files Reference

| File | Purpose | Status |
|------|---------|--------|
| `web/emu/build.sh` | WASM compiler script | ✅ Ready |
| `web/emu/worklet.js` | AudioWorklet processor | ✅ Ready |
| `web/emu/screen.js` | LCD renderer | ✅ Ready |
| `web/emu/vdevice.js` | Virtual device | ✅ Ready |
| `web/emu/firmware_host.js` | Firmware abstraction | ✅ Ready |
| `web/device_studio.html` | UI shell | ✅ Updated |
| `web/emu/felucca.wasm` | Compiled firmware | 🔄 Generate with build.sh |

---

## Commands Reference

```bash
# Check emcc installed
emcc --version

# Build WASM
cd web/emu && ./build.sh

# Start dev server
cd web && python -m http.server 8000

# Test virtual mode
# → http://localhost:8000/device_studio.html
# → Click "Virtual"
# → Click "Power On"

# Test firmware mode
# → Verify felucca.wasm exists
# → Click "Firmware"
# → Click "Power On"
```

---

## Next Steps

After WASM is working:

1. **Real Hardware Testing** — Load firmware on SMK-37, compare behavior
2. **Performance Tuning** — Measure CPU load, optimize if needed
3. **Feature Validation** — Test all knobs, buttons, MIDI
4. **SysEx Integration** — Wire up editor protocol if needed
5. **Asset Export** — Export fonts/icons for desktop preview

---

## Support

**Problem?** Check:
1. Browser console (F12) for error messages
2. Build output for compilation errors
3. File permissions: `chmod 644 *.wasm`
4. Emscripten version: `emcc --version` (should be recent)

**Success?** Next: Commit WASM and integration to git!

---

**Goal:** Get Device Studio running with both virtual and firmware modes ✅

Good luck! 🚀
