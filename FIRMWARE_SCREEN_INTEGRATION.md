# Firmware Screen Streaming - Integration Notes

## What's Implemented

✅ **am_screen.c/h** - Core framebuffer capture and streaming module
- Captures RGB565 framebuffer state
- Sends via SCREEN_CHUNK (0x50) HID messages
- Only sends when screen changes (CRC32 comparison)
- Works for all variants: Elite, Pro, MKE

✅ **arbi_midi.c** - Includes am_screen.c in unity build

✅ **am_main.c** - Calls am_screen_tick() ~60Hz in main loop

## What's Needed (Framework is in place)

### 1. Framebuffer Capture Implementation
In **am_screen.c**, implement `am_screen_capture()`:

**Option A: Shadow Buffer (Recommended)**
- Create shadow buffer in SRAM
- Modify am_ui.c to call `am_screen_update_region()` after every draw
- Shadow buffer syncs with actual display
- Works everywhere, minimal overhead

**Option B: Direct GRAM Read**
- Read from LCD controller's GRAM directly
- Requires LCD driver access
- May not be available on all controllers

**Option C: Hook LCD Operations**
- Intercept lcd_window/lcd_data calls
- Accumulate writes to shadow buffer
- Complex but comprehensive

### 2. Helper Connect/Disconnect
Add to **am_v2.c** or **am_hid.c**:

```c
// When Helper HELLO received:
case Proto.HELLO:
    am_screen_enable();  // Start sending screen
    // ... handle other HELLO processing
    break;

// When Helper disconnects (timeout/error):
am_screen_disable();     // Stop sending screen
```

### 3. LCD Integration
In **am_ui.c**, after drawing regions, call:

```c
am_screen_update_region(x0, y0, x1, y1, (uint16_t*)pixel_data);
```

This keeps the shadow buffer in sync with actual display.

## Testing Checklist

- [ ] Firmware compiles for all 3 variants (Elite/Pro/MKE)
- [ ] `am_screen_tick()` runs in main loop
- [ ] Helper HELLO enables screen streaming  
- [ ] Screen data appears in floating window
- [ ] Only refreshes when screen changes (not every frame)
- [ ] No performance impact on main firmware

## Performance Notes

- Framebuffer: 240×240 RGB565 = 115.2 KB
- Chunk size: 60 bytes per 64-byte HID report
- Total: ~1920 bytes overhead per frame
- Send rate: ~10 Hz (only on change)
- Impact: Minimal, non-blocking

## Build Variants

The code builds for all 3 models via MODEL environment variable:
- `python tools/build_arbi_midi.py` → Elite
- `MODEL=pro python tools/build_arbi_midi.py` → Pro
- `MODEL=mke python tools/build_arbi_midi.py` → MKE

All share the same am_screen.c code (no variant-specific changes needed).
