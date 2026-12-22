# Phase 3.2 Implementation Plan — WASM Emulator Integration

**Sprint:** Display Sprint (Continuation)  
**Date Created:** 2026-12-22  
**Status:** Planning & Prerequisite Setup  

---

## Executive Summary

Phase 3.2 integrates the real firmware WASM emulator into Device Studio, enabling two independent modes:
1. **Virtual Simulation** — JS-based semantic device (Phase 3.1, complete)
2. **Firmware Execution** — Real WASM firmware running actual code

This requires extracting shared infrastructure and implementing firmware hosting in the web UI.

---

## Prerequisites Status

### ✅ Available
- Firmware source (`firmware/arbi_midi/`) with WASM compilation capability
- Virtual device simulation (`web/emu/vdevice.js` - described, not yet implemented)
- Electron helper scaffold (`tools/SMKCtrlDeck-Mac/` - React + TypeScript)
- Screen renderer shared (`Screen` class - described)
- Manifest system (Phase 2 - for compatibility checking)
- Phase 1-3.1 audits & specifications complete

### ❌ Missing (Must Create)
- `web/emu/worklet.js` — AudioWorklet processor for WASM execution
- `web/emu/felucca.wasm` — Firmware compiled to WebAssembly
- `web/emu/firmware_host.js` — Shared firmware hosting module
- `web/emu/screen.js` — Shared RGB565 -> Canvas renderer
- `web/emu/vdevice.js` — Virtual device simulation
- `web/device_studio.html` — Device Studio shell page

---

## Implementation Phases

### Phase 3.2.0 — Foundation (This Sprint)
Build the shared infrastructure needed by both modes.

**Deliverables:**
1. **`web/emu/screen.js`** — Shared LCD renderer
   - RGB565 → RGBA conversion
   - Canvas scaling with aspect lock
   - Methods: `draw(fb)`, `resize(w, h)`

2. **`web/emu/vdevice.js`** — Virtual device simulation
   - State model: home, page, menu, track, engine, preset, playing, bank, 8 knobs, buttons, keys
   - Input events: `pressButton`, `turnKnob`, `tick`
   - Frame rendering: semantic → 240x240 RGB565 buffer
   - `snapshot()` for UI display
   - Tests: 20+ assertions covering state transitions

3. **`web/emu/firmware_host.js`** — Firmware execution abstraction
   - `FirmwareHost` class with:
     - `load(wasm, sectors)` — Initialize WASM worklet
     - `sendInput(type, data)` — Send buttons, knobs, MIDI
     - `onFrame(cb)` — Listen for LCD frames
     - `snapshot()` — Get current device state
   - AudioWorklet lifecycle management
   - Flash sector persistence

4. **Tests** (`web/test_vdevice.mjs`, `web/test_firmware_host.mjs`)
   - Virtual device: 20/20 state transition tests
   - Firmware host: load, input, frame lifecycle tests

**Effort:** 12-16 hours

### Phase 3.2.1 — Device Studio Integration (Next Sprint)
Wire the two modes into a single page.

**Deliverables:**
1. **`web/device_studio.html`** — Device Studio shell
   - Mode toggle: Virtual ↔ Firmware
   - Shared manifest panel (Phase 2)
   - Mode-specific controls (virtual: inputs; firmware: preset list)
   - LCD canvas (shared `Screen` renderer)
   - Device state display (from `snapshot()`)

2. **Integration tests**
   - Both modes render identically for same state
   - Mode switching clears input state
   - Manifest compatibility shown in both modes

**Effort:** 6-8 hours

### Phase 3.2.2 — WASM Build Pipeline (Parallel)
Compile firmware to WebAssembly.

**Deliverables:**
1. **`web/emu/build.sh`** — Build script
   - Compile firmware/arbi_midi/ to WebAssembly
   - Strip unused symbols
   - Export `felucca.wasm` to web/emu/
   - Flash sectors as embedded data

2. **Build validation**
   - WASM size < 2 MB
   - Worklet loads in AudioContext
   - `ex._initialize()`, `ex.web_master()` work
   - Frame output matches hardware

**Effort:** 4-6 hours (depends on existing WASM tools)

---

## Technical Requirements

### WASM Compilation
Firmware already has web entry points (from Phase 3 audit):
- `web_nor_erase()` — Flash erase
- `web_master()` — Firmware main
- `web_boot()` — Boot sequence
- `web_sysex` / `web_sysex_out` — Editor protocol

Requires:
- JieLi / AC79 SDK WASM target (or equivalent cross-compiler)
- Flash sector initialization
- AudioWorklet I/O glue

### Browser Requirements
- AudioContext (user gesture to start)
- AudioWorklet module loading (same origin)
- SharedArrayBuffer (for real-time performance)
- localStorage (for flash persistence)

### Reusable Modules
```
web/
├── emu/
│   ├── screen.js           (LCD rendering)
│   ├── vdevice.js          (Virtual device simulation)
│   ├── firmware_host.js    (Firmware execution abstraction)
│   ├── worklet.js          (AudioWorklet processor)
│   ├── felucca.wasm        (Firmware binary)
│   └── build.sh            (WASM build script)
├── device_studio.html      (Device Studio page)
├── fw_manifest.js          (Phase 2 - manifest compatibility)
├── test_vdevice.mjs        (20+ tests)
└── test_firmware_host.mjs  (Lifecycle tests)
```

---

## Success Criteria

### Phase 3.2.0 (Foundation)
- [ ] `screen.js` renders 240x240 RGB565 to canvas
- [ ] `vdevice.js` state model matches firmware state
- [ ] 20/20 virtual device tests pass
- [ ] `firmware_host.js` interfaces are defined
- [ ] No firmware changes

### Phase 3.2.1 (Integration)
- [ ] Device Studio loads in browser
- [ ] Mode toggle works (Virtual ↔ Firmware)
- [ ] Both modes show same 240x240 LCD
- [ ] Manifest panel shows compatibility
- [ ] No visual regressions

### Phase 3.2.2 (WASM)
- [ ] `felucca.wasm` builds and < 2 MB
- [ ] Worklet loads in AudioContext
- [ ] Frame messages match firmware LCD output
- [ ] Flash persistence works

---

## Dependencies

### Must Be Done First
1. WASM compilation pipeline (Phase 3.2.2)
2. Shared `Screen` renderer (Phase 3.2.0)
3. Virtual device simulation (Phase 3.2.0)

### Can Be Done In Parallel
- Firmware host abstraction (Phase 3.2.0)
- Device Studio UI (Phase 3.2.1)
- Integration tests

### After Phase 3.2
- Full web emulator page (`web/emu/index.html`)
- Display specification export
- Cross-platform preview (Mac/Win)

---

## Risks & Mitigations

| Risk | Mitigation |
|------|-----------|
| WASM compilation unavailable | Pre-build on another system; focus on JS parts first |
| AudioWorklet + WASM interaction complex | Start with virtual device; firmware can wait a sprint |
| Flash persistence breaks state | Test with known snapshot; use localStorage |
| LCD output mismatch (firmware vs virtual) | Side-by-side screenshot comparison tests |

---

## Recommended Approach

**Sprint 1 (This week):** Foundation
- Build `screen.js` and `vdevice.js` from spec
- Write 20+ virtual device tests
- Define `firmware_host.js` interface
- **Do NOT start WASM compilation yet**

**Sprint 2 (Next week):** Integration
- Implement `firmware_host.js` mock (no real WASM)
- Build `device_studio.html` with mode toggle
- Test virtual mode end-to-end
- Parallel: Set up WASM build pipeline

**Sprint 3:** WASM
- Compile firmware to WASM
- Wire real `felucca.wasm` into `firmware_host`
- Compare firmware LCD output with virtual
- End-to-end testing

---

## References

- **Phase 3.2 Audit:** `Standalone SMK CTRL Deck/PHASE3_2_ARCHITECTURE_AUDIT.md`
- **Phase 3.1 Report:** `Standalone SMK CTRL Deck/PHASE3_2_1_VALIDATION.md`
- **Virtual Device Spec:** Sections 3.1-3.3 of audit
- **Firmware Hosting Spec:** Section 3.2 of audit

---

## Sign-Off

**Author:** Claude  
**Status:** Planning complete, ready for Sprint 1 (Phase 3.2.0)  
**Effort Estimate:** 22-30 hours total (3 sprints)  
**Confidence:** Medium (depends on WASM toolchain availability)

**Next Step:** Start Phase 3.2.0 — Build `screen.js` and `vdevice.js` 🎯
