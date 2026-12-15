# SMK CTRL Deck v1.0 — Comprehensive Firmware Modes Guide

## Table of Contents
1. [Quick Navigation](#quick-navigation)
2. [Firmware Modes Overview](#firmware-modes-overview)
3. [CTRL DECK Mode](#ctrl-deck-mode)
4. [DAW Mode](#daw-mode)
5. [FM REMOTE Mode](#fm-remote-mode)
6. [PATCH Pages Mode](#patch-pages-mode)
7. [Advanced Features](#advanced-features)
8. [Button Combinations Reference](#button-combinations-reference)
9. [Coordinate System](#coordinate-system)
10. [Troubleshooting](#troubleshooting)

---

## Quick Navigation

**Switch Modes:** Press `GLOBE` + rotate `KNOB BANK` (Knob 7)

---

## Firmware Modes Overview

The SMK-37 with ARBI MIDI firmware has **three main modes**, each with unique functionality:

### Mode 1: CTRL DECK Mode
**Primary use:** Stream Deck replacement, mouse control, DAW transport
- Press `GLOBE` and rotate `KNOB BANK` to cycle to this mode
- 16 pads for triggering commands
- 8 knobs for continuous control
- Full mouse and keyboard support

### Mode 2: FM REMOTE Mode  
**Primary use:** FM1 MPE synthesizer control (Work In Progress)
- Dedicated controls for FM1 MPE synthesis parameters
- MIDI CC mapping for real-time synthesis
- Encoder-based parameter adjustment

### Mode 3: DAW Mode
**Primary use:** Professional DAW control surface
- Implements Mackie Control Surface protocol
- 3 pages with different control layouts
- Faders, V-Pots, and navigation controls
- Compatible with all major DAWs (Ableton, Cubase, Logic, Pro Tools, Reaper, etc.)

---

## CTRL DECK Mode

### Overview
CTRL DECK is the main control surface mode offering maximum flexibility for custom commands, mouse control, and keyboard shortcuts.

### Button Layout

```
┌─────────────────────────────────────────┐
│          OCTAVE+ (up)                   │
│                                          │
│  PAD 1-4    PAD 5-8    KNOB 1-4         │
│  PAD 9-12   PAD 13-16  KNOB 5-8         │
│                                          │
│  PATCH  PARA  FX  SEQ  SEQ PLAY  SEQ REC│
│          OCTAVE- (down)                  │
└─────────────────────────────────────────┘
```

### Transport Controls (Hold PATCH button)

| Button | Function | MIDI Output |
|--------|----------|-------------|
| **PATCH** | Return to Zero (Rewind to start) | CC #0 (Track position) |
| **PARA** | Rewind 5 seconds | CC #1 (Rewind control) |
| **FX** | Forward 5 seconds | CC #2 (Forward control) |
| **SEQ** | Stop | CC #3 (Stop) |
| **SEQ PLAY** | Play / Pause (toggle) | CC #4 (Play toggle) |
| **SEQ REC** | Record | CC #5 (Record) |

### Pad Controls (16 Pads)
Each pad can be assigned to:
- **MIDI CC** — Send controller values (CC 0-127) on any channel
- **MIDI Note** — Trigger notes with velocity
- **Mouse Actions** — Click (left/right/middle), move, drag
- **Keyboard Shortcuts** — Ctrl+Z, Shift+N, etc.
- **Text Strings** — Type predefined text
- **Multi-Actions** — Combine multiple commands in sequence
- **SysEx Messages** — Send custom MIDI system exclusive data

### Knob Controls (8 Knobs)

| Feature | Control |
|---------|---------|
| **Rotation** | Send CC values or trigger step sequencing |
| **Press** | Toggle mode, toggle features, or confirm |
| **Relative Mode** | Endless rotation with acceleration |
| **Absolute Mode** | Direct value setting (0-127) |

### KNOB 7 (KNOB BANK / Mode Switch)
- **Rotate CW** → Next mode (CTRL DECK → FM REMOTE → DAW → CTRL DECK)
- **Rotate CCW** → Previous mode
- **Hold + rotate** → Adjust tempo/zoom

### KNOB 8 (Navigation / Volume)
- **Rotate CW** → Increase value / Next page
- **Rotate CCW** → Decrease value / Previous page
- **Press** → Select / Confirm
- **Press + hold** → Enter setup mode

### Common Button Combinations

| Combination | Action |
|-------------|--------|
| `GLOBE` | Enter mode selection |
| `GLOBE` + `KNOB BANK` (K7) | Cycle through modes |
| `OCTAVE+` | Show knobs large, pads small |
| `OCTAVE-` | Return to normal view |
| `PATCH + hold` | Show page map (if in PATCH pages) |
| `PARA + hold` | Enter mouse control mode |
| `SEQ REC + hold` | Record mouse coordinates |

---

## DAW Mode

### Overview
DAW Mode implements the Mackie Control Surface protocol, making your SMK-37 a professional DAW controller compatible with all major DAWs.

### Three Page Layout

#### **Page 1: Fader Page**
Faders for mixing and track volume control.

| Control | Function |
|---------|----------|
| **Pads 1-8** | MUTE tracks 1-8 |
| **Pads 9-16** | SOLO tracks 1-8 |
| **Pads 9-16 (hold)** | ARM record for tracks 1-8 |
| **Knobs 1-8** | 8 Faders (channel volume) |
| **KNOB BANK ><** | Switch pages forward/backward |

#### **Page 2: V-Pot Page**
Parameterized rotary encoders for pan, EQ, sends, and more.

| Control | Function |
|---------|----------|
| **Knobs 1-8** | V-Pot 1-8 (Pan, EQ, Sends, Reverb, etc.) |
| **Pads 1-8** | Select V-Pot 1-8 for editing |
| **Pads 9-16** | V-Pot Assign Mode (cycle through available parameters) |
| **Pad 15 (special)** | FLIP Mode (swap channel and parameter assignment) |
| **KNOB BANK ><** | Switch pages forward/backward |

#### **Page 3: Navigation Page**
Transport and navigation for timeline and track management.

| Knob | Function |
|------|----------|
| **K1** | JOG wheel (scrub timeline) |
| **K2** | ZOOM Timeline (horizontal zoom) |
| **K3** | ZOOM Vertical (vertical zoom in DAW) |
| **K4** | Track Select (select previous/next track) |
| **K5** | Marker Select (jump between markers) |
| **K6** | NUDGE (fine timing adjustment) |
| **K7** | BANK (bank select for tracks) |
| **K8** | Channel Select (select previous/next channel) |

### DAW Mode Button Reference

| Button | Function |
|--------|----------|
| `PATCH` | MCU: Return to home position |
| `PARA` | MCU: Edit pan mode |
| `FX` | MCU: Flip channel/param view |
| `SEQ` | MCU: Stop |
| `SEQ PLAY` | MCU: Play |
| `SEQ REC` | MCU: Record |

---

## FM REMOTE Mode

### Overview
FM REMOTE is dedicated to controlling the FM1 MPE synthesizer with optimized layouts for synthesis parameters.

### Controls

| Control | Parameter |
|---------|-----------|
| **Pads 1-8** | Oscillator parameters (pitch, volume, etc.) |
| **Pads 9-16** | Filter and envelope parameters |
| **Knobs 1-4** | LFO 1-4 rates |
| **Knobs 5-8** | Filter cutoff and resonance |

### MIDI Integration
- All controls send MPE-compatible MIDI data
- Per-note expression support
- Real-time parameter morphing

---

## PATCH Pages Mode

### Overview
PATCH Pages is the most powerful mode, allowing 16 fully customizable pages with 8 knobs and 16 pads per page. Each control is programmable via the Helper application.

### Accessing PATCH Pages

1. **From any mode:** Press `PATCH` button
2. **Switch pages:** Press `< >` (left/right) navigation buttons
3. **View page map:** Hold `PATCH` (pads show which pages have content)
4. **Quick jump:** Hold `PATCH` + tap a pad to go to that page

### Page Selection & Navigation

| Button | Function |
|--------|----------|
| `PATCH` (tap) | Go to next PATCH page with content |
| `PATCH` (hold) | Show page map on all 16 pads |
| `< >` (left/right) | Navigate between PATCH pages |
| `KNOB BANK` | Return to knobs/faders mode |

### Per-Page Customization

Each PATCH page has:
- **16 Pads** — Fully customizable (see Control Types below)
- **8 Knobs** — Fully customizable (see Control Types below)
- **Page Title** — Visible at the top of the display
- **Slot Titles** — 8-character names for each knob/pad

### Available Control Types

#### **Pad Controls**
1. **MIDI CC** — Send CC values (0-127) on any channel (1-16)
   - Toggle mode: tap to toggle 0↔127
   - Value mode: controls send 0 at release, 127 at press

2. **MIDI Note** — Send note on/off with velocity
   - Velocity: 0-127 (adjustable per pad)
   - Channel: 1-16
   - Note: C-2 to G8

3. **Mouse Click** — Left/right/middle click at current position
   - Single click
   - Double click
   - Click and drag to specified coordinate

4. **Mouse Move** — Move pointer to X,Y coordinate
   - Relative: move from current position
   - Absolute: move to fixed screen position

5. **Keyboard Shortcut** — Send key combinations
   - Single keys: A-Z, 0-9, function keys
   - Modifiers: Ctrl, Shift, Alt, Windows
   - Combinations: Ctrl+Z, Shift+Ctrl+S, etc.

6. **Text String** — Type predefined text
   - Any text up to 256 characters
   - Respects keyboard layout (US)
   - Useful for email, URLs, code snippets

7. **Multi-Action / Sequence** — Execute multiple steps
   - Define up to 16 steps per pad
   - Support for delays between steps
   - Combine multiple MIDI CCs, notes, mouse moves, keyboard input
   - Example: "Press key, wait 100ms, click mouse, wait 50ms, type text"

8. **SysEx Message** — Send raw MIDI system exclusive data
   - Up to 48 bytes per message
   - Support for multiple SysEx commands in sequence
   - Useful for synth initialization, patch selection

9. **Plugin Action** — Use Helper application plugins
   - Media play/pause
   - System volume control
   - Custom actions

#### **Knob Controls**
1. **MIDI CC** — Send CC values (0-127)
   - Encoder style (endless rotation)
   - Relative: each detent changes value by fixed amount
   - Absolute: knob position directly maps to 0-127

2. **Mouse Move** — Move pointer by increments
   - Horizontal (left/right) 
   - Vertical (up/down)
   - Adjustable speed (1-16x)

3. **Mouse Drag** — Move with mouse button held
   - Snap to coordinate then drag
   - Free drag from current position
   - Supports L/R/middle mouse buttons
   - Speed adjustable (1-16x)

4. **Keyboard Shortcuts** — Trigger repeatedly
   - Hold and turn knob to trigger repeatedly
   - Useful for Ctrl+Z (undo) while scrubbing

5. **Plugin Action** — Integration with Helper plugins
   - Volume control with display
   - Media control (play, next, previous)
   - Custom actions

### Page Map Display

When you **hold PATCH**, the SMK displays a visual page map on all 16 pads:

- **White pad** = Currently active page
- **Colored pads** = Pages with content (red=MIDI, green=mouse, blue=keys, etc.)
- **Gray pads** = Empty pages

**While holding PATCH:**
- Tap a **colored pad** = Jump to that page
- Tap `< >` = Navigate through pages
- Release PATCH = Return to current page view

---

## Advanced Features

### Coordinate System & Mouse Control

The SMK CTRL Deck supports precise mouse coordinate control, allowing you to:
- Save specific screen locations (e.g., plugin knob position)
- Assign knobs to control those coordinates
- Use coordinates for automated mouse-driven tasks

#### **Two Coordinate Modes**

1. **Screen Relative**
   - Coordinates fixed to screen position
   - X=0, Y=0 is top-left corner
   - Maximum: 1920×1080 (or your screen resolution)
   - Use for: Fixed UI elements, plugin windows

2. **Window Relative**
   - Coordinates relative to a specific window
   - Works if the window is moved
   - Useful for: Floating plugins, resizable windows

#### **Recording Coordinates**

**Method 1: Using PARA Button**
1. Navigate to any PATCH page
2. Hold `PARA` + press a Pad (1-16)
3. Move your mouse to the desired screen position
4. The coordinate is now saved and assigned to that pad
5. Use in Helper to edit the exact position

**Method 2: Using SEQ REC**
1. Navigate to PATCH Page > FX Page
2. Hold `SEQ REC`
3. Hold `FX` and rotate a knob (K1-K8)
4. Move your mouse to desired position
5. Release all buttons
6. Coordinate is saved to that knob

**Method 3: Manual Entry**
1. Open SMK CTRL Deck Helper
2. Navigate to PATCH page editor
3. Click on a knob/pad
4. Enter X, Y coordinates manually
5. Set coordinate mode (Screen/Window relative)
6. Click SYNC to send to SMK

### FX Page - Coordinate Assignment

The **FX Page** is special for assigning mouse coordinates to knobs:

**Setup:**
1. Press `PATCH` to enter PATCH pages
2. Navigate to **FX Page** (usually page 15-16)
3. Pads control which pages to show

**Assignment:**
1. Hold `FX` button
2. Rotate a knob (K1-K8) while hovering over target coordinate
3. The knob is now assigned to control that coordinate
4. Each knob rotation moves the mouse relative to saved coordinate

**Use Cases:**
- Control synth plugin parameters via mouse
- Automate fader positions in DAW
- Create macro controls linking multiple parameters

---

## Button Combinations Reference

### Global Navigation

| Combination | Result |
|-------------|--------|
| `GLOBE` | Enter mode selection (press + hold) |
| `GLOBE` + `K7 (KNOB BANK)` CW | Next mode |
| `GLOBE` + `K7 (KNOB BANK)` CCW | Previous mode |
| `OCTAVE+` | Zoom knobs (show knobs large, pads small) |
| `OCTAVE-` | Zoom out (return to normal 16-pad view) |

### PATCH Page Navigation

| Combination | Result |
|-------------|--------|
| `PATCH` (tap) | Next PATCH page with content |
| `PATCH` (hold) | Display page map on pads |
| `PATCH` + `Pad 1-16` (while held) | Jump to that page |
| `< >` (hold PATCH) | Previous / next page |
| `KNOB BANK` | Return to knobs view |

### Mouse & Recording Controls

| Combination | Result |
|-------------|--------|
| `PARA` | Enter mouse mode (transport controls) |
| `PARA` + `Pad 1-16` (hold) | Record mouse coordinate to that pad |
| `SEQ REC` (hold) | Enter coordinate recording mode |
| `SEQ REC` + `FX` + `K1-K8` | Record coordinate to knob |

### DAW Mode Controls

| Combination | Result |
|-------------|--------|
| `PATCH` | MCU: Return to home |
| `PARA` | MCU: Edit pan |
| `FX` | MCU: Flip view |
| `SEQ` | MCU: Stop |
| `SEQ PLAY` | MCU: Play |
| `SEQ REC` | MCU: Record |

---

## Coordinate System

### Understanding X, Y Values

```
Screen coordinates (top-left origin):
    X = 0                    X = 1920 (width)
    Y = 0 (top)
    ┌─────────────────────┐
    │                     │
    │   Your Plugin       │
    │   Knob at (500, 300)│
    │                     │
    └─────────────────────┘
    Y = 1080 (height)
```

### Coordinate Range

- **X-axis:** 0 to 1920 (or your monitor width)
- **Y-axis:** 0 to 1080 (or your monitor height)
- **Storage:** 16-bit values (0-65535)

### Saving Coordinates Workflow

1. **Identify target** — Which knob/fader in plugin do you want to control?
2. **Record position** — Use PARA + Pad or SEQ REC method
3. **Verify** — Check Helper app to confirm coordinate
4. **Assign to control** — Set as knob drag destination in Helper
5. **Test** — Turn knob slowly to verify mouse movement

---

## Troubleshooting

### Modes Not Switching
- **Issue:** GLOBE button not responding
- **Fix:** Hold GLOBE longer (1-2 seconds), then rotate K7
- **Alternative:** Check firmware is loaded (look for splash screen)

### Pads Not Sending MIDI
- **Issue:** Pads are silent
- **Fix:** 
  1. Check Helper app — are pads assigned?
  2. Verify MIDI channel (1-16) in Helper
  3. Check Host DAW is receiving MIDI
  4. Try different MIDI note/CC number

### Mouse Coordinates Not Working
- **Issue:** Knob doesn't move mouse
- **Fix:**
  1. Coordinate might not be recorded — use PARA method
  2. Check coordinate values in Helper (X, Y should be > 0)
  3. Verify screen resolution matches (coordinate might be off-screen)
  4. Try entering coordinates manually in Helper

### Knobs Not Responding
- **Issue:** Knob turns but no output
- **Fix:**
  1. Check knob type in Helper (should not be "NONE")
  2. Verify speed setting (1-16)
  3. Try a different knob to isolate hardware issue
  4. Hold knob 2 seconds to reset calibration

### Pages Stuck / Not Saving
- **Issue:** Changes to PATCH pages don't persist
- **Fix:**
  1. Click SYNC in Helper after editing
  2. Wait 1 second after SYNC before powering off
  3. Check Helper is connected (USB green light)
  4. Try reboot SMK-37 (hold SEQ REC + power)

### Coordinate Drift
- **Issue:** Mouse moves to wrong position each time
- **Fix:**
  1. Record coordinate again (PARA method)
  2. Use absolute coordinates (not relative)
  3. Close and reopen target window/plugin
  4. Update SMK firmware to latest version

---

## Tips & Best Practices

### CTRL DECK Setup
1. Keep frequently used commands on pads 1-4
2. Use multi-actions for complex workflows
3. Assign transport to FX buttons (they're physical buttons)
4. Test all coordinates before assigning to knobs

### DAW Mode Setup
1. Use Page 1 for mixing (faders)
2. Use Page 2 for detailed editing (V-Pots)
3. Use Page 3 for navigation (transport)
4. Assign knobs to parameters you adjust frequently

### PATCH Pages Organization
1. Page 1: Most-used commands
2. Pages 2-5: Software-specific (DAW, plugins)
3. Pages 6-10: Effects control
4. Pages 11-16: Utilities, coordinates, macros

### Performance Tips
1. Pre-assign all coordinates before recording session
2. Test multi-actions in standalone mode first
3. Keep coordinate list under 100 total
4. Use MIDI note triggers for fast launches

---

## Version Information
- **Firmware:** ARBI MIDI v1.0
- **Compatible:** SMK-37 (Elite, Pro, MKE)
- **Helper:** SMKCtrlDeck.exe v1.0
- **Last Updated:** 2026-12-14

---

**For more help, visit:** https://github.com/theprinterlightstudio-lab/SMK-CTRL-Deck
