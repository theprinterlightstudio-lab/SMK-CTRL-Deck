# SMK CTRL Deck: User Guide

**Version 1.0** | ARBI MIDI Firmware + Helper Application for SMK-37 Elite

---

## 📋 Table of Contents

1. [Quick Start](#quick-start)
2. [Installation](#installation)
3. [Modes & Pages](#modes--pages)
4. [PATCH Page Editor](#patch-page-editor)
5. [Control Types](#control-types)
6. [Plugin Actions](#plugin-actions)
7. [Multi-Action Sequences](#multi-action-sequences)
8. [Profile Management](#profile-management)
9. [Troubleshooting](#troubleshooting)

---

## Quick Start

### Hardware Setup
- **Connect** SMK-37 Elite via USB to your computer
- **Install** ARBI MIDI firmware using the Python installer
- **Install** SMK CTRL Deck Helper application (Windows)

### Your First Page Edit
1. Open **SMKCtrlDeck.exe**
2. Navigate to **PATCH** page
3. Click a knob or pad to configure it
4. Select a **Control Type** (CC, NOTE, MOUSE, PLUGIN ACTION, etc.)
5. Set parameters
6. Click **SYNC** to send to SMK

---

## Installation

### Firmware Installation (ARBI MIDI)

#### Requirements
- Python 3.8+ with `mido` and `python-rtmidi` packages
- Windows 7+, macOS, or Linux
- SMK-37 Elite keyboard controller

#### Steps

```bash
# 1. Install Python dependencies
py -m pip install mido python-rtmidi

# 2. Check SMK connection
py tools/fm1_install.py --info

# 3. Install firmware package
py tools/fm1_install.py arbi-midi-smk37-elite.fwsc
```

#### Recovery / Downgrade
To restore stock firmware:
1. Hold **OCTAVE-** + **OCTAVE+** for 5 seconds (enters UBOOT mode)
2. Use the official SMK firmware updater

---

### Helper Application Installation (Windows)

#### Requirements
- .NET Framework 4.0+ (included in Windows 7+)
- Windows 7, 8, 10, or 11
- ARBI MIDI firmware on SMK-37 Elite

#### Steps

1. **Download** `SMKCtrlDeck.exe` from the release folder
2. **Run it** — no installer needed, it's portable
3. Connect your SMK-37 Elite via USB
4. The Helper will auto-detect your device

---

## Modes & Pages

ARBI MIDI provides multiple operational modes, each with dedicated pages:

### 🎛️ KNOBS Mode
**8 rotary encoders with optional MIDI transmission**

- Each knob sends continuous controller (CC) or pitch-bend data
- **Bank switching** changes the CC range or MIDI channel
- **Octave+** toggles knobs-only view (2×4 card grid with metadata)
- **Octave-** returns to main page
- Knobs display current value and name on small cards
- Perfect for mixing console simulation or live performance

**Default Behavior:**
- Knob 1–4: CC#20–23 (Channel 1)
- Knob 5–8: CC#24–27 (Channel 1)
- Turning a knob sends CC messages; indicator lights in real-time

**Visual Display:**
- **Knobs-Only View** (OCTAVE+): 2×4 grid of metal knob cards, each showing:
  - Knob name
  - Current value (0–127)
  - LED indicator (lit when active)
  - Small pads below (16 notes/drums)
- **Return to Main** (OCTAVE-): Full page with info and navigation

---

### 🎚️ FADERS Mode
**8 faders/sliders with MIDI control**

- Each fader sends volume (CC#7) or custom CC messages
- Touch sensing: sends note-on when grabbed, note-off when released
- Useful for mixing, volume control, or filter sweeps
- Real-time level indicators

**Characteristics:**
- Smooth, analog-like control
- Velocity-sensitive fader touch
- Can be programmed for different channels per fader
- Display shows fader name and current level

---

### 🌐 GLOBAL Mode
**System and pad configuration**

Configure global SMK settings:

- **Pad Settings** — Assign 16 pads as drum pads (Channel 10)
  - Each pad can send a note (C1–G9)
  - Velocity mapping
  - LED color feedback
- **Octave Transpose** — Shift keyboard notes up/down by octaves
- **Dynamics** — Adjust velocity response curve
- **Channels** — Set default MIDI channel for keyboard

**Example:**
- Pads 1–16 mapped to GM drum kit (Kick, Snare, Hi-Hat, Clap, etc.)
- Keyboard transposed to octave 4 by default
- Velocity curve set for realistic feel

---

### 💫 FX Mode
**Effects control page**

Dedicated effects configuration:

- Assign knobs to effect parameters
- Control reverb, delay, chorus, compression
- Real-time effect mixing

---

### 🎹 KEYS Mode
**Keyboard note output**

Keybed configuration:

- **MIDI Channel** — Choose channel 1–16
- **Octave Range** — Set starting octave (C1–C9)
- **Velocity Response** — Adjust sensitivity
- **Note Mode** — Legato, monophonic, or polyphonic

---

### 🎯 PATCH Mode ⭐ **(Most Powerful)**
**Fully programmable page (editable in Helper)**

The PATCH page is the most flexible. It includes:

#### Layout
- **8 Programmable Knobs** arranged in a 2×4 grid
- **16 Programmable Pads** in the lower section
- Each control is independently configurable
- Knobs display metal knob graphics + name/value
- Pads show color-coded indicators

#### What Each Control Can Do
Each knob or pad can be assigned to:

1. **CC (Continuous Controller)**
   - Send CC#0–127
   - Choose MIDI channel
   - Min/max range (default 0–127)
   - Smooth or stepped response

2. **NOTE**
   - Send note-on (press) and note-off (release)
   - Choose note (C0–G9)
   - MIDI channel
   - Velocity (0–127 or dynamic)

3. **MOUSE**
   - Move cursor (X/Y)
   - Click (left, middle, right)
   - Scroll wheel
   - Useful for DAW automation in screen mode

4. **KEYBOARD / TEXT**
   - Send key presses (Ctrl+C, Shift+Right Arrow, etc.)
   - Type text strings
   - Useful for hotkeys and shortcuts

5. **PLUGIN ACTION** (V2 System)
   - Run actions from installed plugins
   - Built-in: media keys (play/pause, next, prev) and volume control
   - Extensible for custom third-party plugins

6. **MULTI-ACTION / SEQUENCE**
   - Combine multiple actions into one press
   - Add delays between actions
   - Example: CC→NOTE→delay→CC (complete a workflow in one touch)

#### Example Setups

**Setup 1: Mixing Console**
- Knob 1: Fader 1 Volume (CC#7, Channel 1)
- Knob 2: Fader 2 Volume (CC#7, Channel 2)
- Knob 3: Master Volume (CC#7, Channel 10)
- Pad 1: Mute All (Multi-Action: CC#7=0 on all channels)
- Pad 2: Reset Levels (Multi-Action: CC#7=100 on channels 1–8)

**Setup 2: DJ Controller**
- Knob 1–4: Filter cutoff, resonance, delay, reverb (CC#20–23)
- Pad 1–8: Hot cues (NOTE C1–C8, Channel 10)
- Pad 9–16: Effects (PLUGIN ACTION → media.next, volume, etc.)

**Setup 3: Production Tools**
- Knob 1: LFO rate (CC#50, Channel 1)
- Knob 2: LFO depth (CC#51, Channel 1)
- Pad 1–4: Save/Load slots (MULTI-ACTION with keyboard shortcuts: Ctrl+Shift+1–4)
- Pad 5: Toggle recording (KEYBOARD: space bar)

---

## PATCH Page Editor

### Opening the Editor

1. Open **SMKCtrlDeck.exe**
2. Click **PATCH** button to navigate to PATCH page
3. Click on any knob or pad to edit it

### Editor Layout

```
┌─────────────────────────────────┐
│ PATCH Page Editor               │
├─────────────────────────────────┤
│ Control Name:    [____________] │
│ Type:            [CC ▼]         │
│                                 │
│ [CC-Specific Fields]            │
│ CC#:             [   10 ]       │
│ Channel:         [ 1   ]        │
│ Min:             [   0  ]       │
│ Max:             [ 127  ]       │
│                                 │
│ FEEDBACK:                       │
│ Display Text:    [____________] │
│ LED Color:       [Red ▼]        │
│                                 │
│ [SYNC] [Cancel]                 │
└─────────────────────────────────┘
```

### Common Workflows

#### Adding a CC Control

1. Click target knob or pad
2. Set **Name** (e.g., "Volume", "Filter")
3. Select **Type** → **CC**
4. Set **CC#** (e.g., 7 for volume)
5. Set **Channel** (e.g., 1–16)
6. Click **SYNC**

#### Adding a NOTE Control

1. Click target pad
2. Set **Name** (e.g., "Kick")
3. Select **Type** → **NOTE**
4. Set **Note** (e.g., C1)
5. Set **Channel** (e.g., 10 for drums)
6. Click **SYNC**

#### Adding a Plugin Action

1. Click target knob or pad
2. Set **Name** (e.g., "Volume")
3. Select **Type** → **PLUGIN ACTION**
4. Select **Plugin** → **com.arbi.deck**
5. Select **Action** → **volume**
6. Click **SYNC**

---

## Control Types

### CC (Continuous Controller)

Send MIDI CC messages (0–127 range).

**Fields:**
- **CC#**: 0–127 (which parameter)
- **Channel**: 1–16
- **Min/Max**: Map knob/fader range (e.g., knob 0–127 → CC values 20–80)
- **Response**: Smooth (default) or Stepped

**Example:**
- Knob sends CC#7 (volume) on Channel 1
- When knob is at minimum (0°), CC value = 0 (silent)
- When knob is at maximum (360°), CC value = 127 (loudest)

---

### NOTE

Send note-on and note-off messages.

**Fields:**
- **Note**: C0–G9 (all playable notes)
- **Channel**: 1–16
- **Velocity**: Static (0–127) or dynamic (use pressure/velocity)
- **Trigger**: Pad press sends note-on; release sends note-off

**Example:**
- Pad 1 sends NOTE C1 (kick drum) on Channel 10 (drums)
- Press pad: Note-On (velocity = 100)
- Release pad: Note-Off

---

### MOUSE

Move cursor or trigger mouse clicks in screen-driven DAWs.

**Modes:**
- **Move**: X/Y offset per turn/press
- **Click**: Left, middle, or right button
- **Scroll**: Scroll wheel up/down
- **Drag**: Hold and drag (press + hold = drag, release = drop)

**Example:**
- Knob 1 (turn) moves mouse horizontally (10 pixels per step)
- Knob 1 (press) clicks at current position
- Perfect for adjusting automation curves or screen controls

---

### KEYBOARD / TEXT

Send keyboard shortcuts or text input.

**Modes:**
- **Keys**: Ctrl+C, Alt+Tab, Shift+Right, etc.
- **Text**: Type a string (e.g., "loop_v2.wav" for file naming)
- **Combo**: Modifier key + main key

**Example:**
- Pad 1: Ctrl+Z (undo)
- Pad 2: Ctrl+Shift+S (save as)
- Pad 3: Type "bounce" (for bounce-to-track)

---

### PLUGIN ACTION (V2 System)

Run actions from installed plugins. Built-in actions include:

#### com.arbi.deck (Built-in Plugin)

| Action | Type | Behavior |
|--------|------|----------|
| **media.playpause** | Media | Press: toggle play/pause; Turn: one per detent |
| **media.next** | Media | Press: next track; Turn: one per detent |
| **media.prev** | Media | Press: previous track; Turn: one per detent |
| **volume** | Audio | Turn: ±2% per detent; Press: toggle mute; Shows "VOL n%" on card |

**Example:**
- Knob 1: Assigned to `com.arbi.deck / volume`
- Turn knob left: volume decreases 2% per step
- Turn knob right: volume increases 2% per step
- Press knob: mute/unmute system audio
- Knob card shows "VOL 85%" (current volume)

---

### MULTI-ACTION / SEQUENCE

Combine multiple actions into one control.

**Supported Sub-Actions:**
- CC message
- NOTE message
- Keyboard shortcut
- Delay (wait X ms)
- Text input

**Example Sequence:**

```
1. CC#7 = 100 (Channel 1)   [Set volume to 100%]
2. Wait 100ms
3. NOTE C4 (Channel 1)       [Play note C4]
4. CC#64 = 127 (Channel 1)   [Press sustain pedal]
```

**Result:** One pad press executes all actions in order.

---

## Plugin Actions

### Built-in Plugin: com.arbi.deck

The Helper comes with a built-in plugin for common media and audio tasks.

#### Available Actions

```
Plugin ID: com.arbi.deck

Actions:
  - media.playpause    (press → toggle; turn → one per detent)
  - media.next         (press → next; turn → one per detent)
  - media.prev         (press → prev; turn → one per detent)
  - volume             (turn → ±2% per detent; press → toggle mute; feedback on card)
```

#### Usage

1. Open **PATCH** page editor
2. Click target knob
3. Set **Type** → **PLUGIN ACTION**
4. Select **Plugin** → **com.arbi.deck**
5. Select **Action** → (choose one above)
6. Click **SYNC**

#### Feedback

- **volume** action sends feedback:
  - **Text**: "VOL 85%" (displayed on knob card)
  - **LED**: Green (muted → red)
  - Useful for seeing current volume without looking at system tray

---

## Multi-Action Sequences

### Creating a Multi-Action

1. Click target pad
2. Set **Type** → **MULTI-ACTION**
3. Click **Add Action** to build sequence:

#### Sub-Action Types

| Type | Params | Example |
|------|--------|---------|
| CC | CC#, Channel, Value | CC#7, Channel 1, Value 100 |
| NOTE | Note, Channel, Velocity | C4, Channel 1, Velocity 100 |
| KEY | Key, Modifiers | Space (or Ctrl+Z) |
| WAIT | Milliseconds | 100 (wait 100ms) |
| TEXT | String | "my_preset_01" |

### Example Workflows

#### Multi-Action 1: "Bounce Track"
```
1. KEY: Ctrl+Shift+B  (DAW bounce hotkey)
2. WAIT: 50ms
3. KEY: Return        (confirm dialog)
```
Result: One pad press bounces the track and auto-confirms.

---

#### Multi-Action 2: "Setup Kit"
```
1. CC#7, Channel 1, Value 80   (Track 1 volume to 80%)
2. CC#7, Channel 2, Value 70   (Track 2 volume to 70%)
3. CC#7, Channel 3, Value 90   (Track 3 volume to 90%)
4. WAIT: 100ms
5. KEY: Ctrl+Home              (Go to start of session)
```
Result: One pad press sets up mixing levels and positions playhead.

---

#### Multi-Action 3: "Fire Drum Hit + FX"
```
1. NOTE: C1, Channel 10, Velocity 120   (Kick drum)
2. WAIT: 10ms
3. CC#20, Channel 1, Value 100          (Send to reverb)
4. WAIT: 50ms
5. CC#20, Channel 1, Value 0            (Remove reverb)
```
Result: One pad fires a drum hit with a reverb tail that fades.

---

## Profile Management

### Saving a Profile

1. Edit your PATCH page in the Helper
2. Click **File** → **Save As**
3. Choose a folder and filename (e.g., `my_mixing_kit.ini`)
4. The profile is saved with all knob/pad settings

### Loading a Profile

1. Open the Helper
2. Click **File** → **Open**
3. Select a `.ini` profile file
4. The editor loads all settings
5. Click **SYNC** to send to SMK

### Sharing Profiles

Profiles are plain `.ini` files; you can:
- **Email** them to other SMK users
- **Upload** to cloud storage or repositories
- **Version control** them with Git for backup

### Example Profile Structure

```ini
[PATCH]
Knob.0.Name=Master Volume
Knob.0.Type=PLUGIN ACTION
Knob.0.Plugin=com.arbi.deck
Knob.0.Action=volume

Knob.1.Name=Filter Cutoff
Knob.1.Type=CC
Knob.1.CC=74
Knob.1.Channel=1
Knob.1.Min=0
Knob.1.Max=127

Pad.0.Name=Kick
Pad.0.Type=NOTE
Pad.0.Note=C1
Pad.0.Channel=10
Pad.0.Velocity=100

...
```

---

## Troubleshooting

### SMK Not Detected

**Problem:** Helper shows "SMK not connected"

**Solutions:**
1. Check USB cable — try a different port
2. Check **Device Manager** — look for USB MIDI device
3. Restart the Helper application
4. Try a different USB port on your computer
5. If on Linux/Mac, ensure udev rules are configured for USB MIDI

---

### Firmware Installation Fails

**Problem:** `py tools/fm1_install.py` fails with "port not found"

**Solutions:**
1. Run `py tools/fm1_install.py --info` to list ports
2. Verify SMK is in MIDI mode (not UBOOT)
3. Try `--port COM3` (or your detected port) explicitly:
   ```bash
   py tools/fm1_install.py --port COM3 arbi-midi-smk37-elite.fwsc
   ```
4. On Mac/Linux, use `/dev/tty.usb*` instead

---

### Changes Not Syncing to SMK

**Problem:** Edited PATCH page, but SMK doesn't update after clicking SYNC

**Solutions:**
1. Ensure SMK is on **PATCH page** (use Page buttons)
2. Check Helper status bar — should say "Connected" and "V2 Online"
3. If V2 shows "off", check firmware version (may need reinstall)
4. Try clicking **SYNC** again
5. Try disconnecting and reconnecting USB

---

### PLUGIN ACTION Shows "Not Available"

**Problem:** Plugin action shows "SMK says PLUGIN NOT THERE"

**Solutions:**
1. Ensure ARBI MIDI firmware is installed (not stock FM-1)
2. Check firmware version supports V2 (commit 82735d4+)
3. The Helper may need to resync with SMK:
   - Close Helper
   - Unplug SMK
   - Wait 2 seconds
   - Reconnect SMK
   - Reopen Helper
4. Check Helper status bar for V2 version

---

### Knobs Display Incorrectly / Flicker

**Problem:** Knobs on PATCH page flicker or don't display

**Solutions:**
1. Click **OCTAVE-** to return to main view
2. Navigate back to PATCH page
3. If still flickering, try restarting Helper
4. Update firmware to latest (commit 82735d4+)

---

### Volume Control Not Working

**Problem:** `com.arbi.deck / volume` action doesn't change system volume

**Solutions:**
1. Check Windows Sound Settings — ensure audio device is set
2. Verify volume is not muted at OS level
3. Try a different audio output device
4. Restart Windows audio service:
   ```bash
   net stop Audiosrv
   net start Audiosrv
   ```

---

## Tips & Tricks

### 🎯 Pro Tips

1. **Use Bank Switching** — Assign different knob CCs per bank to access more controls
2. **Layer Pages** — KNOBS, FADERS, and PATCH pages can work together
3. **LED Feedback** — Set LED color in PATCH editor to visually confirm actions
4. **Backup Profiles** — Save profiles regularly in case of accidental edits
5. **Test Multi-Actions** — Use short waits (10–50ms) between actions to avoid DAW drops
6. **Watch the Feedback** — PLUGIN ACTION responses tell you if device is ready

### 🎨 Color Codes (LED Feedback)

- **Green** — Ready / enabled
- **Red** — Error / disabled
- **Yellow** — Waiting / in progress
- **Blue** — Muted or off

---

## Advanced: Custom Third-Party Plugins

Future versions of ARBI MIDI may support third-party plugins. When available:

1. **Install** plugin package (`.dll` or similar)
2. **Discover** in Helper → auto-detects new actions
3. **Register** actions with SMK on first use
4. **Assign** to PATCH controls like built-in actions

(Plugin SDK documentation coming soon.)

---

## Support & Resources

- **GitHub:** [arbibarbarona/smk-ctrl-deck](https://github.com/arbibarbarona/smk-ctrl-deck)
- **Issues:** Report bugs and feature requests on GitHub
- **Community:** Join the FM-1 / SMK user community

---

**Happy controlling! 🎛️**
