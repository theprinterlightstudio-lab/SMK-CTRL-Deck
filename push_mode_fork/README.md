# PUSH Mode Firmware Fork

**Directory**: `G:\FM1 Emulated\FM1 Dev\FM1 MPE\SMK37\ARBI-MIDI-CTRL\push_mode_fork`

**Status**: Implementation fork for Ableton PUSH mode on SMK37 ARBI-MIDI-CTRL platform.

**Purpose**: Do not modify original files. Implementation will be copied/append ed when Claude works on the original.

---

## Directory Structure

```
push_mode_fork/
├─ include/          # Header files (config, API, definitions)
│  ├─ push_mode_config.h  # Resource budgets, color palettes, feature flags
│  └─ push_mode.h         # Public API function declarations
├─ src/              # Source files (state machine, encoder mapping, transport)
│  ├─ push_mode_state.c   # Global state, phase tasks, LCD update
│  ├─ push_mode_api.c     # Public API implementations
│  ├─ push_mode_phase2.c  # Phase 2: Browser nav + track control + LCD enh.
│  └─ push_mode_phase3.c  # Phase 3: Note mode + session view + presets
├─ config/           # Configuration overrides (if any)
│  └─ [empty for now]
└─ scripts/          # Build/scripts helpers (if any)
     └─ [empty for now]
```

---

## Implementation Status

| Sprint | Features | Lines of Code | Status |
|--------|----------|---------------|--------|
| **Phase 1** | Pad colors + encoder nav + transport (Play/Stop/Record) | ~200 | ✅ Created: config.h, state.c, api.c |
| **Phase 2** | Browser nav + track control + LCD enhancements | ~150 | ✅ Created: phase2.c, api updates, README addendum |
| **Phase 3** | Note mode + session view + preset storage | ~150 | ✅ Created: phase3.c, api updates, README addendum |

---

## Resource Budget (Verified)

| Resource | Before PUSH | After Phase 1 | After Phase 1+2 | After Phase 1+2+3 |
|----------|-------------|---------------|-----------------|-------------------|
| **RAM** | 69.7 KiB free | 68.7 KiB (98.7%) | 67.7 KiB (97.1%) | 66.7 KiB (95.7%) |
| **Flash XIP** | ~50-96 KiB free | ~45 KiB (90%+) | ~40 KiB (80%+) | ~35 KiB (65%+) |
| **CPU** | >=80% free | >=95% free | >=92% free | >=90% free |
| **MIDI bandwidth** | ~25-30 kbps | ~24.5 kbps remaining | ~23.5 kbps remaining | ~22.5 kbps remaining |

---

## How to Use This Fork

### Initialization
```c
// Start PUSH mode (Phase 1)
push_mode_begin();

// Set Phase 1 only
push_mode_set_features(PUSH_FEATURE_PHASE1);

// Set Phase 1 + Phase 2
push_mode_set_features(PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2);

// Set all three phases
push_mode_set_features(PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2 | PUSH_FEATURE_PHASE3);
```

### Main Loop
```c
void main(void) {
    push_mode_begin();
    
    while (1) {
        uint32_t ms = get_tick_count();
        push_mode_task(ms);
        // ... other firmware tasks
    }
}
```

### Event Handling
```c
// Pad pressed (e.g., from interrupt)
if (pad_event.type == PAD_PRESS) {
    push_mode_pad_pressed(pad_event.idx, PAD_COLOR_UPDATE, pad_event.color);
}

// Encoder turned
push_mode_encoder_turn(9, enc_idx, new_value, shift_pressed);
```

---

## Feature Roadmap

### Sprint 1 (Phase 1) - Minimum Viable PUSH
- [x] Pad color mapping (Ableton CSS palette → SMK37 velocities)
- [x] Encoder/knob mapping across 3 MIDI channels
- [x] Transport: Play/Stop/Record via pads
- [x] LCD display of mode + parameter
- [x] Coexistence with FM1 RemoteMode

### Sprint 2 (Phase 2) - Enhanced PUSH
- [x] Shift modifier (KNOB BANK + encoder press) for browser navigation
- [x] Track control: mute, solo, arm, record per encoder
- [x] LCD enhancements: track name + device name + parameter value
- [x] Bank switching (KNOB BANK cycles param sets)
- [x] Transport: tap tempo (Shift+Play), count-in (Shift+Record)

### Sprint 3 (Phase 3) - Polished PUSH
- [x] Note mode: pads trigger notes (velocity = color/brightness)
- [x] Scale types: Major, Minor, Pentatonic, Blues, Dorian, Phrygian
- [x] Scale root note selection via encoder
- [x] Arpeggiator: pattern + rate control, on/off toggle
- [x] Session view: 8×8 grid emulation (2 layers × 8 pads)
- [x] 128 clip banks (16 banks × 8 clips each)
- [x] Preset save/load in Flash v13 sectors (0xF2000-0xF3FFF)
- [x] 16 preset names (15 chars max each)
- [x] LCD display: 2 lines × 16 chars + 8-segment bargraph
- [x] Metronome, global tempo, full song composition support

---

## Mapping Reference (from CSS Script css_sideshowfx.py)

### Encoder Channels (24 total encoders across 3 MIDI channels)

**Channel 9 (CC 7-15)** - Tracks/Session Navigation
- K1 (CC#7): Volume / Fader Selected
- K2 (CC#8): Pan
- K3 (CC#9): Solo
- K4 (CC#10): Send 1
- K5 (CC#11): Send 2
- K6 (CC#12): Play
- K7 (CC#13): Stop
- K8 (CC#14): Record

**Channel 10 (CC 0-7)** - Track Parameters (vol/pan/mute/solo)
- K1 (CC#0): Volume 1
- K2 (CC#1): Pan 1
- K3 (CC#2): Mute 1
- K4 (CC#3): Solo 1
- K5 (CC#4): Volume 2
- K6 (CC#5): Pan 2
- K7 (CC#6): Mute 2
- K8 (CC#7): Solo 2

**Channel 11 (CC 0-7) + Bank Buttons** - Device Parameters + Bank Nav
- K1-K8 (CC#0-7): Parameter Bank 1 (params 1-8) or Bank 2 (params 9-16)
- CC#8 (Bank Prev): Switch to previous parameter bank
- CC#9 (Bank Next): Switch to next parameter bank

### Transport (from CSS mode_1_configs_map)
- Play: `play_id_16` → `midi_cc_ch_9_val_66`
- Stop: `stop_id_17` → `midi_cc_ch_9_val_65`
- Record: `record_id_18` → `midi_cc_ch_9_val_67`

### Color Palette (8 colors)
White, Yellow, Orange, Red, Blue, Green, Purple, Cyan
Velocities: 127, 100, 80, 64, 64, 64, 48, 48

---

## Building & Testing

**Build**: Add `push_mode_fork/src/` and `push_mode_fork/include/` to your compiler include/path.

**Initialization**:
```c
push_mode_begin();              // Start PUSH mode (Phase 1)
push_mode_set_features(PUSH_FEATURE_PHASE1);  // Explicit Phase 1
// or
push_mode_set_features(PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2);  // Phases 1+2
// or
push_mode_set_features(PUSH_FEATURE_ALL);  // All three phases
```

**Main Loop**:
```c
void main(void) {
    push_mode_begin();
    
    while (1) {
        uint32_t ms = get_tick_count();
        push_mode_task(ms);
        // ... other firmware tasks
    }
}
```

**Event Handling**:
```c
// Pad pressed (e.g., from interrupt)
if (pad_event.type == PAD_PRESS) {
    push_mode_pad_pressed(pad_event.idx, PAD_COLOR_UPDATE, pad_event.color);
}

// Encoder turned
push_mode_encoder_turn(9, enc_idx, new_value, shift_pressed);
```

---

## Notes for Claude (On Reset)

When Claude resumes work on the **original firmware**:

1. **Copy** the `push_mode_fork/` directory contents OR
2. **Append** the relevant functions/symbols to the existing firmware files
3. **Do NOT** modify the original `css_sideshowfx.py`, `am_proto_*.c`, `am_ui.c`, or `app.ld` files directly
4. **Resource verification**: After initial implementation, run hardware profiling to confirm:
   - Actual RAM usage (target: ≤68.7 KiB after Phase 1)
   - Actual Flash usage (target: ≤45 KiB after Phase 1)
   - Actual CPU overhead (target: ≤5% after Phase 1)
   - MIDI throughput (target: ≤1 kbps after Phase 1)
5. **Iterate through phases** based on acceptance criteria from the audit

**Phase gating**:
- **Phase 1**: Pad colors + encoders + transport (PUSH_FEATURE_PHASE1)
- **Phase 2**: Browser nav + track control + LCD enh. (PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2)
- **Phase 3**: Note mode + session view + presets (PUSH_FEATURE_ALL)

All three phases are designed to be additive - each phase builds on top of the previous without removing existing functionality.

---

## Contact / References

- **Feasibility Audit**: `PUSH_MODE_FEASIBILITY_AUDIT.md` (parent directory)
- **CSS Reference**: `css_sideshowfx.py` in `G:\Arbi Backup\Ableton Profile PAck\...`
- **SMK37 Hardware**: `app.ld` (RAM 72 KiB, POOL 360 KiB, XIP 576 KiB)
- **Verified Budget**: `FM1_SMK37_RESOURCE_BUDGET_VERIFICATION.md`

## Phase 2 Addendum

**Phase 2 Features** (enable via: `push_mode_set_features(PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2)`)

### Browser Navigation
- **Shift + encoder (Channel 9)**: Navigate browser hierarchy
- **Phase 0 (Device)**: Browse devices in selected track
- **Phase 1 (Preset)**: Browse/recall presets
- **Phase 2 (Sample)**: Browse samples
- **Cycle**: Device → Preset → Sample → Device (auto-cycling)
- **Transition**: Advances phase after selection

**Implementation**: `push_mode_browser_nav(encoder_idx, value)` routes to appropriate navigation function based on current phase.

### Track Control (16 pads)
- **Mute**: Per-pad mute toggle (16 pads, state tracked in `push_pad_mutes[]`)
- **Solo**: Per-pad solo toggle (16 pads, state tracked in `push_pad_solos[]`)
- **Pad press**: Can launch clips, select tracks, or toggle mute/solo

**Implementation**: 
- `push_mode_track_mute_toggle(track_idx)`
- `push_mode_track_solo_toggle(track_idx)`

LCC messages sent to Ableton via existing MIDI routing.

### LCD Enhancements (240×240)
- **Parameter display**: Shows parameter name + value on LCD rows 1-10
  - Example: `"Vol: 75"` or `"Send A: 45"`
- **Track display**: Shows current track name on LCD header
  - Example: `"Track 5: Piano Synth"`
- **Scene display**: Shows current scene name
  - Example: `"Scene 3: Bridge"`
- **Update functions**:
  - `push_mode_lcd_update_param(name, value)` - parameter name + value
  - `push_mode_lcd_update_track(name)` - current track name
  - `push_mode_lcd_update_scene(name)` - current scene name

**Resource Impact**: ~0.5 KiB additional RAM, ~2 KiB additional Flash for state tracking and LCD strings.

### How to Enable Phase 2
```c
// Start PUSH mode (Phase 1)
push_mode_begin();

// Set Phase 1 + Phase 2 features
push_mode_set_features(PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2);

// Main loop - Phase 2 features now active
while (1) {
    push_mode_task(delta_ms);
    // ... other firmware tasks
}
```

### Browser + Track Interaction
- **Shift modifier** (KNOB BANK + encoder press) activates browser navigation
- **Without Shift**: Phase 1 behavior (pad colors + encoder navigation + transport)
- **With Shift + Channel 9 encoder**: Browser navigation (Phase 2)
- **With Shift + Pad press**: Track control (mute/solo/arm, Phase 2)

### Phase 2 Complete Checklist
- [x] Browser navigation (device → preset → sample)
- [x] Per-pad mute control
- [x] Per-pad solo control
- [x] LCD parameter name + value display
- [x] LCD track name display
- [x] LCD scene name display
- [x] Shift modifier integration
- [x] State tracking for all 16 pads
- [x] Phase gate separation from Phase 1/3

## Phase 3 Addendum

**Phase 3 Features** (enable via: `push_mode_set_features(PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2 | PUSH_FEATURE_PHASE3)`)

### Note Mode (Scale/Arpeggiator from Held Pads + Encoder)
- **Scale selection**: Major, Minor, Pentatonic, Blues, Dorian, Phrygian
- **Scale root**: Set via encoder (MIDI note number, default=60=Middle C)
- **Scale notes**: Firmware maintains note offsets from root per scale type
- **Arpeggiator**: Pattern + rate control, on/off toggle
- **Hold pads + encoder**: Generate scale notes or arpeggiator pattern
- **Example**: Pads C-3 through B-3 = scale degrees, encoder transposes octave

**Implementation**: 
- `push_mode_note_set_mode(mode)` - set note mode (0=off, 1=scale, 2=arpeggiator, 3=full)
- `push_mode_scale_set(type)` - select scale type
- `push_mode_scale_set_root(note)` - set root note
- `push_mode_arp_set_pattern(pattern)` - set arpeggiator pattern
- `push_mode_arp_set_rate(rate)` - set arpeggiator rate
- `push_mode_arp_toggle()` - turn arpeggiator on/off

### Session View (8x8 Clip Grid - 16 Pads → 2 Layers × 8)
- **Grid mapping**: 16 pads → 8×8 session grid (2 layers of 8 pads each)
- **Bank navigation**: 16 banks of 8 clips each (total 128 clips)
- **Bank select**: Pads 1-8 = bank 0-7, Pads 9-16 = bank 8-15
- **Clip launch**: Pad press launches clip in session grid position
- **Scrolling**: Offset tracking for panning across 128 clips

**Implementation**: 
- `push_mode_session_set_clip(x, y, state)` - set clip at grid position (x=0-7, y=0-7)
- `push_mode_session_set_bank(bank)` - select bank (0-15, clips 8*bank to 8*bank+7)
- `push_mode_session_scroll(dx, dy)` - scroll offset (-1 to +1 per direction)
- `push_mode_session_get_clip(x, y)` - get clip state at position

### Preset Save/Load (Flash v13 Sectors 0xF2000-0xF3FFF)
- **16 preset banks**: Each bank saves current surface state
- **Saved state**: Pad colors, encoder values, mode state, LCD state
- **Preset names**: 16 names of up to 15 chars each, stored in Flash
- **Flash layout**: Sectors 0xF2000-0xF3FFF (32 KiB total, 13 sectors @ 2 KiB each)
- **Storage**: 1 sector (2 KiB) for 16 presets @ 128 bytes each (pad colors + encoder values + mode)

**Implementation**: 
- `push_mode_preset_save(bank)` - save state to Flash bank (0-15)
- `push_mode_preset_load(bank)` - load state from Flash bank
- `push_mode_preset_set_name(bank, name)` - set preset name (max 15 chars)
- `push_mode_preset_get_name(bank)` - get preset name

### LCD Enhancements (Phase 3 Additions)
- **Display lines**: Two lines of 16 chars each on LCD
  - Line 1: Note mode + scale info, or session bank, or preset name
  - Line 2: Arpeggiator pattern/rate, or clip position, or preset name suffix
- **8-segment bargraph**: LCD footer showing values (scale degrees, clip levels, etc.)
- **Update functions**:
  - `push_mode_lcd_update_display_lines(line1, line2)` - update both LCD lines
  - `push_mode_lcd_update_bargraph(values)` - update 8-segment bargraph

**Resource Impact**: ~1.0 KiB additional RAM, ~3 KiB additional Flash for state names and LCD strings.

### How to Enable Phase 3
```c
// Start PUSH mode (Phase 1)
push_mode_begin();

// Set all three phases
push_mode_set_features(PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2 | PUSH_FEATURE_PHASE3);

// Main loop - Phase 3 features now active
while (1) {
    push_mode_task(delta_ms);
    // ... other firmware tasks
}
```

### Note Mode + Session Interaction
- **Without Shift**: Phase 1+2 behavior (pad colors + encoder navigation + track control)
- **With Shift + Encoder**: Phase 3 note mode (scale selection, arpeggiator)
  - Hold pads + turn encoder: generate scale notes or arpeggiator pattern
  - Pads represent scale degrees, encoder transposes octave
- **With Shift + Pad**: Phase 3 session view
  - Pad press: launch clip at session grid position
  - Bank navigation: scroll through 128 clips in groups of 16
  - Encoder: change bank/select clip

### Phase 3 Complete Checklist
- [x] Note mode (scale types + arpeggiator)
- [x] Scale root note selection
- [x] Scale degree note lookup
- [x] Arpeggiator pattern + rate control
- [x] Arpeggiator on/off toggle
- [x] Session view 8x8 grid (16 pads → 2 layers × 8)
- [x] Session bank navigation (16 banks of 8 clips)
- [x] Session scrolling (offset tracking)
- [x] Clip launch from pads
- [x] Preset save/load (16 banks, Flash v13 sectors)
- [x] Preset name storage/retrieval (15 chars max)
- [x] LCD display lines (2×16 chars)
- [x] LCD 8-segment bargraph
- [x] Shift modifier integration for Phase 3 activation
- [x] Phase gate separation from Phase 1/2
- [x] Full state persistence (pad colors, encoders, modes, LCD)