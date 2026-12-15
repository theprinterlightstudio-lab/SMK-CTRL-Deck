# SMK CTRL Deck Helper — Comprehensive User Guide

## Table of Contents
1. [Getting Started](#getting-started)
2. [Interface Overview](#interface-overview)
3. [Basic Workflow](#basic-workflow)
4. [PATCH Page Editor](#patch-page-editor)
5. [Control Configuration](#control-configuration)
6. [Advanced Features](#advanced-features)
7. [Keyboard Shortcuts](#keyboard-shortcuts)
8. [Troubleshooting](#troubleshooting)

---

## Getting Started

### Installation

1. **Download** SMKCtrlDeck.exe from the [SMK CTRL Deck v1.0 Release](https://theprinterlightstudio-lab.github.io/SMK-CTRL-Deck/)
2. **No installation needed** — it's a portable executable
3. **Run** SMKCtrlDeck.exe directly
4. **Connect** your SMK-37 via USB
5. The Helper will auto-detect your device

### First Launch

When you first run SMK CTRL Deck Helper:

1. **Device Detection** — The Helper scans for connected SMK-37 devices
2. **Auto-Connect** — Once found, it automatically connects
3. **Status Display** — Shows green "Connected" if successful
4. **Load Current Settings** — Helper displays whatever settings are currently on your SMK
5. **Ready to Edit** — You can now edit PATCH pages and sync back to device

### System Requirements

- **OS:** Windows 7, 8, 10, or 11
- **.NET Framework:** 4.0 or later (built-in on Windows 7+)
- **USB:** Standard USB 2.0 or later
- **RAM:** 256 MB minimum

---

## Interface Overview

### Main Window Layout

```
┌─────────────────────────────────────────────────────────┐
│  SMK CTRL Deck Helper - Connected to SMK-37 (Elite)    │
├─────────────────────────────────────────────────────────┤
│  File  Edit  View  Help                                  │
├─────────────────────────────────────────────────────────┤
│  [Page Selector] ◄ Page 1 ► [Page Title Input]  SYNC    │
├─────────────────────────────────────────────────────────┤
│                                                          │
│  ┌─ 16 Pads ────────────────┐  ┌─ 8 Knobs ──────────┐ │
│  │                            │  │                    │ │
│  │  [Pad 1] [Pad 2] ...      │  │  [K1] [K2] ...    │ │
│  │  [Pad 3] [Pad 4] ...      │  │  [K5] [K6] ...    │ │
│  │  ...                       │  │  ...               │ │
│  │  [Pad 15] [Pad 16]        │  │  [K7] [K8]        │ │
│  │                            │  │                    │ │
│  └────────────────────────────┘  └────────────────────┘ │
│                                                          │
│  ┌─ Control Editor ──────────────────────────────────┐  │
│  │ Control: [Pad 1 - name]                           │  │
│  │ Type: [Dropdown ▼] ← Select control type         │  │
│  │ [Control-specific options below]                  │  │
│  │ [Properties for selected type]                    │  │
│  │                                                    │  │
│  │ [Clear] [Help]  [Apply] [SYNC to SMK]           │  │
│  └────────────────────────────────────────────────────┘ │
│                                                          │
│  Status: Ready | Sync pending: 0 | SMK: OK             │
└─────────────────────────────────────────────────────────┘
```

### Top Menu Bar

- **File**
  - Open Profile — Load a previously saved .ini profile
  - Save Profile — Save current page as .ini file
  - Save All Profiles — Save all 16 pages
  - Export — Export as text for backup
  - Exit — Close application

- **Edit**
  - Clear Page — Erase all controls on current page
  - Reset All Pages — Factory reset all 16 pages
  - Undo — Undo last change
  - Redo — Redo last undone change

- **View**
  - Show Screen Preview — Display current SMK screen
  - Zoom In/Out — Adjust interface size
  - Fullscreen — Maximize Helper window
  - Dark/Light Mode — Toggle theme

- **Help**
  - Documentation — Open this guide
  - Keyboard Shortcuts — List all shortcuts
  - About — Version information

### Page Controls

- **Page Selector** — Dropdown showing all 16 PATCH pages
- **Page Navigation** — `◄` Previous, `►` Next buttons
- **Page Title** — Text field (8 characters max, visible on SMK display)
- **Page Thumbnail** — Visual preview of pads/knobs on page

### Control Grid

- **Pads Section** (left) — 16 clickable pad buttons (4×4 grid)
- **Knobs Section** (right) — 8 clickable knob buttons (2 rows of 4)
- **Color Coding:**
  - Gray = Not configured
  - Blue = MIDI control
  - Green = Mouse control
  - Yellow = Keyboard control
  - Red = Text/Macro
  - Cyan = Plugin action

### Control Editor Panel

**What appears here depends on what you click:**

1. **Control Name** — 8-character display name (shown on SMK)
2. **Control Type** — Dropdown to select:
   - MIDI CC
   - MIDI Note
   - Mouse Click
   - Mouse Move
   - Mouse Drag
   - Keyboard Shortcut
   - Text String
   - Multi-Action (Sequence)
   - SysEx
   - Plugin Action

3. **Type-Specific Options** — Change based on selected type
4. **Preview** — Shows what will happen when triggered
5. **Action Buttons:**
   - **[Clear]** — Remove configuration from this control
   - **[Help]** — Context help for this control type
   - **[Apply]** — Save changes locally
   - **[SYNC to SMK]** — Send to device immediately

### Status Bar (Bottom)

- **Status** — Current state (Ready, Syncing, Error, etc.)
- **Sync Pending** — Number of changes awaiting upload
- **SMK Status** — Device connection status (OK, Disconnected, Error)
- **Battery Level** — SMK battery percentage (if supported)

---

## Basic Workflow

### Step 1: Connect & Load

1. **Launch Helper** and wait for connection (should auto-connect)
2. **Verify** green "Connected" status appears
3. **Select Page** — Click Page 1 in the selector
4. **Wait** — Helper loads current settings from SMK (1-2 seconds)

### Step 2: Configure a Pad

1. **Click** a pad button in the grid (e.g., Pad 1)
2. **Control Editor** appears with current settings
3. **Change Type** — Select from Type dropdown (e.g., "MIDI CC")
4. **Set Properties** — Fill in values:
   - For MIDI CC: Choose CC# (0-127) and Channel (1-16)
   - For Note: Choose note (C-2 to G8) and velocity
   - For Mouse: Choose click type and coordinates
   - etc.
5. **Name It** — Enter 8-character name (optional)
6. **Apply** — Click [Apply] to save locally
7. **Sync** — Click [SYNC to SMK] to send to device

### Step 3: Test

1. **Touch SMK** — Press the pad you just configured
2. **Verify** — Check that your DAW/application responds
3. **Adjust** — Go back to step 2 if needed, change values, re-sync

### Step 4: Configure Next Control

1. **Repeat** steps 2-3 for each control you want to set up
2. **Switch Pages** — Use `►` button to move to next page
3. **Organize** — Group related controls on same page

### Step 5: Save Your Work

1. **File → Save Profile** — Save current page as .ini file
2. **File → Save All Profiles** — Save all 16 pages
3. **Name** — Give profile meaningful name (e.g., "Ableton Setup", "Synth Controls")

---

## PATCH Page Editor

### Understanding Pages

Your SMK has **16 PATCH Pages**, each containing:
- **16 Pads** — Buttons that trigger actions
- **8 Knobs** — Rotary encoders for continuous control
- **Page Title** — 8-character name shown on SMK display
- **Slot Titles** — Names for each pad/knob (editable in Helper)

### Page Organization Tips

**Example Setup:**

```
Page 1:   General Purpose (transport, volume, etc.)
Pages 2-5: DAW Controls (by DAW type)
Pages 6-9: Synth Controls (organized by plugin)
Pages 10-13: Effects Controls
Pages 14-16: Utilities & Macros
```

### Creating a New Page

1. **Select Empty Page** — Choose page 2-16 (page 1 is usually default)
2. **Name It** — Enter title in "Page Title" field
3. **Add Controls** — Click pads/knobs one by one
4. **Configure Each** — Set type, MIDI data, etc.
5. **Save** — File → Save Profile
6. **Sync** — Click [SYNC to SMK]

### Duplicating a Page

1. **Select Source Page** — Go to page you want to copy
2. **Edit → Duplicate Page** — Creates copy on next empty page
3. **Rename** — Change title if desired
4. **Modify** — Edit individual controls as needed
5. **Sync** — Send both pages to SMK

### Page Navigation on SMK

- **Press PATCH** — Go to next page with content
- **Hold PATCH** — See page map (shows which pages have content)
- **Hold PATCH + tap pad** — Jump directly to that page number
- **Press ◄ or ►** — Navigate between all pages (empty or not)

---

## Control Configuration

### MIDI CC (Continuous Controller)

**Used for:** Faders, volume, pan, effects parameters, any continuous value 0-127

**Configuration:**

```
Type: MIDI CC
├─ CC Number: [0-127]           ← Which controller (0=Bank, 7=Volume, 10=Pan)
├─ MIDI Channel: [1-16]          ← Which channel to send on
├─ Min Value: [0]                ← Range bottom
├─ Max Value: [127]              ← Range top
├─ Behavior: [ ] Toggle mode     ← Tap to toggle 0↔127
├─ Behavior: [ ] Latch mode      ← Stay on until tapped again
└─ Speed: [5]                    ← For knobs: 1-16 (sensitivity)
```

**Examples:**

| CC# | Function | Channel | Use Case |
|-----|----------|---------|----------|
| 7 | Channel Volume | 1-16 | Master volume, track volume |
| 10 | Pan | 1-16 | Stereo panning |
| 1 | Modulation | 1-16 | Filter sweep, vibrato |
| 11 | Expression | 1-16 | Dynamic control |
| 64 | Sustain Pedal | 1-16 | Hold note |
| 91 | Reverb | 1-16 | Reverb amount |
| 93 | Chorus | 1-16 | Chorus amount |

**Common CC Numbers Reference:**

```
0-31:   Banks & controls
32-63:  Coarse controls (LSB for 0-31)
64-95:  Switches & modes
96-101: Increment/decrement
102-119: Controls
120:    All Sound Off
121:    Controller Reset
122:    Local Control
123:    All Notes Off
124:    Omni Mode Off
125:    Omni Mode On
126:    Mono Mode
127:    Poly Mode
```

### MIDI Note

**Used for:** Triggering notes, drum pads, synth notes

**Configuration:**

```
Type: MIDI Note
├─ Note: [C-2 to G8]             ← Which note to play
├─ Octave: [-2 to 8]             ← Display octave separately
├─ MIDI Channel: [1-16]          ← Which channel
├─ Velocity: [1-127]             ← Note force (127 = loudest)
├─ Release Behavior: [ ] Release ← Note off when pad released
├─ Trigger: (All Notes Off after sending)
└─ Duration: [milliseconds]      ← How long to hold note
```

**Examples:**

| Note | MIDI#  | Use Case |
|------|--------|----------|
| C4 | 60 | Middle C (default for many synths) |
| A4 | 69 | Concert A (tuning reference) |
| C1 | 36 | Kick drum (Channel 10) |
| D1 | 38 | Snare drum (Channel 10) |
| F#1 | 42 | Hi-hat (Channel 10) |

**Channel 10 (Drums):**
SMK sends notes on Channel 10 (MIDI drums). Standard drum mapping:
- C1 (36) = Kick
- D1 (38) = Snare
- F#1 (42) = Hi-hat
- G1 (43) = Hi-hat (open)
- A1 (45) = Tom (high)
- B1 (47) = Tom (mid)
- etc.

### Mouse Click

**Used for:** Click buttons, select controls, trigger actions

**Configuration:**

```
Type: Mouse Click
├─ Click Type: [Left / Right / Middle] ← Which button
├─ Location: 
│   ├─ X Coordinate: [0-1920]    ← Horizontal position
│   ├─ Y Coordinate: [0-1080]    ← Vertical position
│   └─ Mode: (Screen/Window relative)
├─ Timing:
│   ├─ Click Duration: [50ms]     ← How long to hold
│   └─ Double-Click: [ ]          ← Click twice
└─ Behavior: (Hold for drag)
```

**Use Cases:**

| Scenario | Setup |
|----------|-------|
| Click plugin button | Enter X,Y of button, left click |
| Right-click menu | Enter X,Y, select "Right click" |
| Double-click file | Enable "Double-Click" option |
| Click & hold | Use "Mouse Drag" type instead |

**Recording Coordinates:**

1. Click [Record Coordinates]
2. Move mouse to desired location
3. Click [Confirm]
4. Coordinates are saved

### Mouse Move

**Used for:** Position mouse at specific location, hover over controls

**Configuration:**

```
Type: Mouse Move
├─ X Coordinate: [0-1920]        ← Horizontal
├─ Y Coordinate: [0-1080]        ← Vertical
├─ Mode: (Screen/Window relative)
├─ Timing:
│   ├─ Move Duration: [100ms]    ← How fast to move
│   └─ Style: (Linear / Accelerate)
└─ Behavior: (Move only, don't click)
```

**Window Relative vs Screen Relative:**

- **Screen Relative:** X=0,Y=0 is top-left of monitor
  - Use for: Fixed UI elements, full-screen windows
  - Survives: Window movement, resolution changes (sometimes)

- **Window Relative:** Coordinates relative to target window
  - Use for: Floating windows, resizable plugins
  - Survives: Window being moved around
  - Requires: Helper to know which window (automated)

### Mouse Drag

**Used for:** Drag faders, draw strokes, adjust parameters

**Configuration:**

```
Type: Mouse Drag
├─ From Coordinates:
│   ├─ X: [starting position]
│   └─ Y: [starting position]
├─ To Coordinates:
│   ├─ X: [ending position]
│   └─ Y: [ending position]
├─ Duration: [milliseconds]      ← How long drag takes
├─ Button: [Left / Right / Middle]
├─ Speed: [1-16]                 ← Knob sensitivity (if knob)
├─ Behavior:
│   ├─ [ ] Snap to coordinate    ← Move mouse first, then drag
│   ├─ [ ] Hold button            ← Keep button pressed between drags
│   └─ [ ] Return after drag      ← Move mouse back after drag
```

**Example Workflow:**

```
Scenario: Drag filter cutoff knob in synth plugin
1. Record "From" coordinate (where fader starts)
2. Record "To" coordinate (where fader ends)
3. Set Duration: 200ms (smooth movement)
4. Enable "Snap to coordinate"
5. Each knob turn = proportional drag motion
```

### Keyboard Shortcut

**Used for:** Send key combinations, trigger DAW shortcuts

**Configuration:**

```
Type: Keyboard Shortcut
├─ Key: [A-Z, 0-9, F1-F12, etc.]
├─ Modifiers:
│   ├─ [ ] Ctrl / Command
│   ├─ [ ] Shift
│   ├─ [ ] Alt
│   └─ [ ] Windows / Super
├─ Timing:
│   ├─ Press Duration: [50ms]
│   └─ Release Delay: [0ms]
└─ Behavior: (Type once per pad press)
```

**Common DAW Shortcuts:**

| DAW | Shortcut | Purpose |
|-----|----------|---------|
| Ableton | Ctrl+Z | Undo |
| Ableton | Ctrl+Shift+Z | Redo |
| Ableton | Spacebar | Play/Pause |
| Logic | Cmd+Z | Undo |
| Logic | Cmd+Option+I | Inspector |
| Reaper | Ctrl+Z | Undo |
| Reaper | Alt+P | Play |
| Pro Tools | Ctrl+Z | Undo |

**Special Keys:**

| Key | Code |
|-----|------|
| Enter/Return | RETURN |
| Space | SPACE |
| Backspace | BACKSPACE |
| Tab | TAB |
| Delete | DELETE |
| Escape | ESCAPE |
| Arrows | UP, DOWN, LEFT, RIGHT |
| Function Keys | F1-F12 |

### Text String

**Used for:** Type email, URLs, code snippets, messages

**Configuration:**

```
Type: Text String
├─ Text Content: [Your text here (up to 256 chars)]
├─ Typing Speed: [50ms between chars]
├─ Behavior:
│   ├─ [ ] Auto-paste (use Ctrl+V)
│   ├─ [ ] Include line breaks
│   └─ [ ] Caps lock toggle
└─ Preview: [Shows what will be typed]
```

**Examples:**

```
Control | Text
--------|------
Pad 1   | arbi@example.com
Pad 2   | https://github.com/theprinterlightstudio-lab/SMK-CTRL-Deck
Pad 3   | console.log("Hello World");
Pad 4   | SELECT * FROM users WHERE id = ?
```

**Tips:**

- Text is typed at ~50ms per character (matches human speed)
- Useful for: Email templates, URLs, code snippets, passwords
- Note: Keyboard layout must be US (or matching your OS setting)

### Multi-Action Sequence

**Used for:** Execute multiple commands in sequence with timing

**Configuration:**

```
Type: Multi-Action / Sequence
├─ Sequence Name: [Up to 16 characters]
├─ Number of Steps: [1-16]
├─
├─ Step 1: [Type] [Parameters] [Delay: Xms]
├─ Step 2: [Type] [Parameters] [Delay: Xms]
├─ Step 3: [Type] [Parameters] [Delay: Xms]
├─ ...
├─
├─ Each Step Can Be:
│   ├─ MIDI CC send
│   ├─ MIDI Note on/off
│   ├─ Mouse move
│   ├─ Mouse click
│   ├─ Key press
│   ├─ Text string
│   └─ Delay (100-5000ms)
│
└─ [Add Step] [Remove Step] [Reorder]
```

**Example 1: "Increase Volume & Pan Left"**

```
Step 1: Send MIDI CC #7 (Volume) = 100, Channel 1 [0ms delay]
Step 2: Wait [100ms]
Step 3: Send MIDI CC #10 (Pan) = 50, Channel 1 [0ms delay]
```

**Example 2: "Open Browser & Go to Website"**

```
Step 1: Key shortcut: Windows + R (Open Run)
Step 2: Wait [300ms] (let dialog appear)
Step 3: Type text: "chrome https://github.com"
Step 4: Key press: RETURN
Step 5: Wait [2000ms]
Step 6: Key shortcut: F11 (Fullscreen)
```

**Example 3: "DAW Workflow - New Track + Record"**

```
Step 1: Key: Ctrl+Shift+T (New track in Ableton)
Step 2: Wait [200ms]
Step 3: Send MIDI Note C4 on Channel 1 (trigger sampler)
Step 4: Wait [100ms]
Step 5: Key: Ctrl+R (Record)
Step 6: Send MIDI CC #120 (All Notes Off) [cleanup]
```

**Step Timing:**

- **0ms** — Execute immediately after previous step
- **100-500ms** — Wait for dialogs/windows to appear
- **1000ms+** — Wait for processes to complete
- **Max** — 5000ms (5 seconds) per step

### SysEx Message

**Used for:** Send raw MIDI system exclusive data for synth initialization

**Configuration:**

```
Type: SysEx Message
├─ Manufacturer ID: [3 hex bytes]
├─ Device ID: [hex byte]
├─ Message Data: [hex bytes]
├─ Message: F0 [manufacturer] [device] [data] F7
├─ Bytes: [Up to 48 bytes]
├─ Format: (Hexadecimal)
├─
├─ Common Manufacturer IDs:
│   ├─ 41 = Roland
│   ├─ 43 = Yamaha
│   ├─ 42 = Kawai
│   └─ 7E = Universal non-realtime
│
└─ [Paste from File] [Validate] [Clear]
```

**Example: Roland MT-32 Master Volume**

```
F0 41 10 16 12 7F 00 01 00 7E F7
│  │  │  │  │  │  │  │  │
│  │  │  │  │  │  │  │  └─ Master Volume = 7E (126/127)
│  │  │  │  │  │  │  └──── Parameter
│  │  │  │  │  │  └─────── Checksum
│  │  │  │  │  └────────── Reserved
│  │  │  │  └───────────── Command
│  │  │  └──────────────── Device Model
│  │  └───────────────── Device ID
│  └────────────────── Manufacturer (Roland)
└─────────────────── SysEx Start
```

**How to Use:**

1. Find synth's SysEx documentation
2. Identify the message you want to send
3. Enter hex values in "Message Data" field
4. Click [Validate] to check syntax
5. Test by pressing pad on SMK

### Plugin Action

**Used for:** Integration with Helper built-in plugins and system actions

**Configuration:**

```
Type: Plugin Action
├─ Plugin: [Dropdown]
│   ├─ Media Control
│   ├─ System Audio
│   ├─ Application Launch
│   └─ Custom Plugin
├─
├─ Action: [Depends on plugin]
│   For Media Control:
│   ├─ media.play
│   ├─ media.pause
│   ├─ media.playpause
│   ├─ media.next
│   ├─ media.previous
│   ├─ media.volumeup
│   └─ media.volumedown
│
│   For System Audio:
│   ├─ volume.increase
│   ├─ volume.decrease
│   ├─ volume.mute
│   └─ volume.set [0-100]
│
└─ [ ] Show result on SMK display
```

**Examples:**

```
Control | Plugin | Action | Purpose
--------|--------|--------|----------
Pad 1   | Media  | Play/Pause | Play/stop music
Pad 2   | Media  | Next | Skip to next track
Pad 3   | Audio  | Volume up | Increase system volume
Pad 4   | Audio  | Mute | Toggle mute
```

---

## Advanced Features

### Screen Preview Window

**Purpose:** See what your SMK screen shows in real-time

**Usage:**

1. **View → Show Screen Preview**
2. A floating window appears showing SMK's display
3. Updates in real-time as you navigate pages
4. Shows pads in color, knob values, etc.

**Information Displayed:**

```
┌─────────────────────┐
│   PAGE 1: MIXING    │
├─────────────────────┤
│ ┌───────────────┐  PAD/KNOB │
│ │ MASTER    127 │  STATUS   │
│ │ BASS      089 │           │
│ │ DRUMS     102 │  Volume:  │
│ │ LEAD      075 │  127      │
│ │ BASS      089 │           │
│ │ DRUMS     102 │  Pan:     │
│ │ ........      │  063      │
│ │ ........      │           │
│ └───────────────┘           │
└─────────────────────────────┘
```

### Coordinate Recording Utility

**Purpose:** Record precise mouse coordinates for CLICK and DRAG controls

**How to Use:**

1. Click **[Record Coordinates]** button in Control Editor
2. A helper window appears (semi-transparent overlay)
3. Move your mouse to target location
4. The window shows **X, Y** in real-time
5. Click **[Confirm]** when positioned correctly
6. Coordinates are auto-filled in the current control

**Accuracy Tips:**

- Use at same resolution you'll use in DAW
- Record the **center** of a knob or button
- For dragging, record both **start** and **end** points
- Test by playing the control and checking mouse position

### Profile Management

#### **What is a Profile?**

A profile is a saved configuration file (.ini format) containing all settings for one or all 16 pages.

#### **Saving Profiles**

**Current Page Only:**
1. File → Save Profile
2. Choose filename (e.g., "Ableton_Mixing")
3. Saved to: `C:\Users\[YourName]\Documents\SMKCtrlDeck\Profiles\`

**All Pages:**
1. File → Save All Profiles
2. Enter set name (e.g., "Studio Setup")
3. Creates folder with 16 .ini files

#### **Loading Profiles**

1. File → Open Profile
2. Browse to .ini file
3. Click [Open]
4. Settings load into Helper
5. Click [SYNC to SMK] to send to device

#### **Example Profile Library:**

```
My Profiles/
├─ Ableton_Mixing/
│  ├─ Page_01_Transport.ini
│  ├─ Page_02_Mixing.ini
│  ├─ Page_03_EQ.ini
│  └─ ...
├─ Reaper_Setup/
│  ├─ Page_01_Transport.ini
│  ├─ Page_02_Routing.ini
│  └─ ...
├─ Synth_FM1/
│  ├─ Page_01_Oscillators.ini
│  ├─ Page_02_Filters.ini
│  └─ ...
└─ General/
   ├─ Media_Control.ini
   └─ System_Volume.ini
```

### Batch Operations

#### **Clear All Pages**

1. Edit → Reset All Pages
2. Confirmation dialog appears
3. All 16 pages are erased
4. Click [SYNC] to send to device

**Use Case:** Starting from scratch after major reorganization

#### **Duplicate Page**

1. Select source page
2. Edit → Duplicate Page
3. Creates copy on next empty page
4. Modify as needed
5. Sync to device

**Use Case:** Creating similar pages (e.g., different DAWs with same structure)

#### **Export Settings**

1. File → Export
2. Choose format:
   - Text (readable) — For documentation
   - JSON (portable) — For backup/sharing
   - CSV (spreadsheet) — For analysis
3. Saves to file for backup

### Keyboard Shortcuts

**Helper Application Shortcuts:**

| Shortcut | Action |
|----------|--------|
| `Ctrl+O` | Open Profile |
| `Ctrl+S` | Save Profile |
| `Ctrl+Shift+S` | Save All |
| `Ctrl+Z` | Undo |
| `Ctrl+Y` | Redo |
| `Ctrl+N` | New Page |
| `Ctrl+D` | Duplicate Page |
| `Ctrl+L` | Sync to SMK (Load to Device) |
| `F5` | Refresh Device Status |
| `F1` | Help |
| `F12` | Show Screen Preview |
| `1-6` | Quick select pages (1=Page1, 2=Page2, etc.) |
| `Tab` | Switch between Pads/Knobs view |
| `Spacebar` | Test selected control (simulate press) |
| `Del` | Clear selected control |
| `Esc` | Deselect control |

---

## Troubleshooting

### Device Connection Issues

**Problem:** "SMK-37 not found"

**Solutions:**
1. Check USB cable — try different USB port
2. Restart Helper — close and reopen
3. Update drivers — Windows → Device Manager
4. Check Device Manager:
   - Should show "FM1" or "SMK-37" device
   - No yellow warning icons
5. Restart SMK-37 — hold power button 3 seconds
6. Try different USB cable (data cable, not charge-only)

### Sync Not Working

**Problem:** Changes don't appear on SMK after SYNC

**Solutions:**
1. Check status bar — should say "Syncing..." then "Ready"
2. Wait 2 seconds after clicking SYNC
3. Look for red error messages
4. Verify SMK is connected (green light on device)
5. Try syncing single page instead of all
6. Check if page is locked (some pages may be read-only)

### Controls Not Responding on SMK

**Problem:** Pad/knob pressed but nothing happens

**Solutions:**
1. Verify control is configured:
   - Open in Helper
   - Type should not be "NONE"
   - Should have values filled in
2. Check MIDI settings:
   - For CC: Verify CC# and Channel
   - For Note: Verify Note and Channel
   - Open DAW MIDI monitor to see if SMK is sending
3. Test in Helper:
   - Click control in Helper grid
   - Click [Test] button
   - Should show what will be sent
4. Try different control type:
   - Temporarily change to simpler type (e.g., MIDI Note)
   - Test to isolate hardware issue

### Mouse Coordinates Not Working

**Problem:** Knob doesn't move mouse, or moves to wrong location

**Solutions:**
1. Re-record coordinates:
   - Use [Record Coordinates] button
   - Hover exactly where you want
   - Confirm position
2. Check screen resolution:
   - Coordinates outside screen bounds won't work
   - Verify X < 1920, Y < 1080
3. Test with absolute coordinates first:
   - Use Screen Relative mode
   - Then try Window Relative
4. Manual entry:
   - Enter X and Y manually
   - Start with simple values (100, 100)
   - Gradually adjust

### Pages Not Saving

**Problem:** Changes lost after restart

**Solutions:**
1. Click [SYNC to SMK]:
   - Must sync, not just apply locally
   - Status should show "Syncing..."
2. Wait after syncing:
   - Don't disconnect SMK for 2 seconds after SYNC
   - Device needs time to write to flash
3. Save Profile separately:
   - File → Save Profile
   - Keeps backup on computer
4. Check SMK storage:
   - Might have reached page limit
   - Delete unused pages to make room

### Text Not Typing Correctly

**Problem:** Text comes out garbled or incomplete

**Solutions:**
1. Check keyboard layout:
   - SMK assumes US layout
   - Other layouts may send wrong characters
2. Reduce typing speed:
   - Increase delay between characters
   - Some apps can't keep up
3. Use Ctrl+V paste instead:
   - In Helper, enable "Auto-paste" option
   - Text goes to clipboard instead of typing
4. Test in Notepad first:
   - Verify text appears correctly
   - Then try in target application

### High CPU Usage

**Problem:** Helper or SMK running slowly

**Solutions:**
1. Disable Screen Preview:
   - Close the preview window
   - Updates every frame (can be CPU-intensive)
2. Reduce grid refresh:
   - View → Reduce preview updates
3. Close other applications:
   - Free up system RAM
   - Close web browsers, music players
4. Update firmware:
   - Might be firmware bug
   - Check for firmware updates

### Device "Stuck" or Unresponsive

**Problem:** SMK doesn't respond to button presses or screen freezes

**Solutions:**
1. Soft reset SMK:
   - Hold SEQ REC button for 3 seconds
   - Device should restart
2. Disconnect/reconnect USB:
   - Full power cycle
   - Wait 5 seconds
   - Reconnect
3. Clear cache (if supported):
   - Edit → Clear Cache
4. Factory reset:
   - Edit → Reset All Pages
   - Reload default firmware
5. Contact Support:
   - Provide error messages/screenshots
   - GitHub Issues: https://github.com/theprinterlightstudio-lab/SMK-CTRL-Deck/issues

---

## Tips & Best Practices

### Organization

1. **One Purpose Per Page**
   - Page 1: Transport
   - Page 2: Mixing
   - Page 3: EQ/Effects
   - etc.

2. **Consistent Pad Placement**
   - Pad 1-4: Most-used commands
   - Pad 5-8: Secondary commands
   - Pad 9-16: Modifiers, toggles

3. **Meaningful Names**
   - 8-character limit
   - Use abbreviations
   - Examples: "MASTER", "REV AMT", "PLAY", "REC"

### Performance

1. **Avoid Excessive Delays**
   - Multi-actions should complete in <2 seconds
   - Longer sequences can stack up

2. **Test Complex Sequences**
   - Create in Helper first
   - Test each step
   - Then sync to device

3. **Coordinate Precision**
   - Record at same resolution you'll use
   - Don't move window position after recording

### Security & Backup

1. **Regular Backups**
   - File → Save All Profiles monthly
   - Keep copies on USB drive

2. **Profile Versioning**
   - Name profiles with dates: "Setup_2026-12-14"
   - Keep previous versions

3. **Cloud Backup** (Optional)
   - Save profiles to Google Drive/OneDrive
   - Auto-sync for safety

---

## Appendix

### MIDI Channel Guide

**Standard MIDI Channels:**

- **Channel 1-9:** Melodic instruments
- **Channel 10:** Drums (standard for all DAWs)
- **Channel 11-16:** More melodic instruments

**Default Synth Channel Usage:**

| Channel | Instrument |
|---------|-----------|
| 1 | Main synth |
| 2 | Bass |
| 3 | Pads |
| 4 | Leads |
| 5-9 | Additional melodic |
| 10 | Drums (kick, snare, hi-hat, etc.) |
| 11-16 | Percussion, effects |

### DAW Shortcut Reference

**Ableton Live:**
- Ctrl+Z — Undo
- Ctrl+Y — Redo
- Spacebar — Play/Pause
- Shift+Spacebar — Stop
- Ctrl+Shift+T — New MIDI track

**Logic Pro:**
- Cmd+Z — Undo
- Cmd+Y — Redo
- Spacebar — Play
- Cmd+Down — Add track
- Cmd+Option+I — Show inspector

**Reaper:**
- Ctrl+Z — Undo
- Ctrl+Y — Redo
- Spacebar — Play
- Ctrl+T — New MIDI track
- Alt+T — Insert track at end

**Pro Tools:**
- Ctrl+Z — Undo
- Ctrl+Shift+Z — Redo
- Spacebar — Play
- Ctrl+Shift+N — New MIDI track

**Studio One:**
- Ctrl+Z — Undo
- Ctrl+Y — Redo
- Spacebar — Play
- Ctrl+Shift+Spacebar — Record

---

## Version Information

- **Helper:** SMKCtrlDeck v1.0
- **Firmware:** ARBI MIDI v1.0
- **Compatible:** SMK-37 (Elite, Pro, MKE)
- **Last Updated:** 2026-12-14

---

**For support, visit:** https://github.com/theprinterlightstudio-lab/SMK-CTRL-Deck

**Report issues:** https://github.com/theprinterlightstudio-lab/SMK-CTRL-Deck/issues
