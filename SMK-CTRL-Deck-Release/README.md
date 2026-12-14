# SMK CTRL Deck

**ARBI MIDI Firmware + Helper Application for SMK-37 Elite**

v1.0 — Initial Release

---

## 📦 What's Included

This release contains everything you need to turn your SMK-37 Elite into a fully programmable MIDI controller:

### Firmware
- **`arbi-midi-smk37-elite.fwsc`** — ARBI MIDI firmware package
  - Enables 6 operational modes: KNOBS, FADERS, GLOBAL, FX, KEYS, PATCH
  - V2 plugin action transport for extensible control
  - Works over USB MIDI with 3 ports

### Helper Application
- **`SMKCtrlDeck.exe`** — Windows desktop editor
  - Edit PATCH page (8 programmable knobs + 16 pads)
  - Configure control types: CC, NOTE, MOUSE, KEYBOARD, PLUGIN ACTION, MULTI-ACTION
  - Save/load patch profiles
  - Auto-sync with SMK page changes
  - Built-in plugin: media keys and volume control

### Web Installer & Documentation
- **`web/index.html`** — Interactive installer page with:
  - Firmware installation guide
  - Helper setup instructions
  - Complete user guide with examples
  - View locally or host online

- **`docs/USER_GUIDE.md`** — Comprehensive documentation covering:
  - All 6 operational modes
  - PATCH page editor workflow
  - Control types and examples
  - Multi-action sequences
  - Profile management
  - Troubleshooting

---

## 🚀 Quick Start

### Installation (3 Steps)

1. **Install Firmware**
   ```bash
   py -m pip install mido python-rtmidi
   py tools/fm1_install.py arbi-midi-smk37-elite.fwsc
   ```

2. **Install Helper**
   - Run `SMKCtrlDeck.exe` (no installation required)

3. **Edit Your First PATCH Page**
   - Connect SMK to computer via USB
   - Open Helper → navigate to PATCH page
   - Click a knob → set control type (e.g., CC, NOTE, PLUGIN ACTION)
   - Click SYNC

### View Documentation
- **Windows:** Double-click `web/index.html` to open in your browser
- **Online:** Host on a web server for remote access

---

## 📖 Features

### Modes & Pages

| Mode | Function | Editable |
|------|----------|----------|
| **KNOBS** | 8 rotary encoders | No (presets) |
| **FADERS** | 8 sliders/faders | No (presets) |
| **GLOBAL** | Pad drums, octave, dynamics | No (presets) |
| **FX** | Effects control | No (presets) |
| **KEYS** | Keybed configuration | No (presets) |
| **PATCH** | 8 knobs + 16 pads, full control | **YES** (via Helper) |

### PATCH Page Control Types

- **CC** — MIDI continuous controller (volume, filters, panning)
- **NOTE** — MIDI note on/off (drums, instruments)
- **MOUSE** — Cursor movement, clicks, scrolling
- **KEYBOARD** — Hotkeys and key combinations
- **PLUGIN ACTION** — Media control, volume, extensible plugins
- **MULTI-ACTION** — Combine multiple actions with delays

### Built-in Plugin: com.arbi.deck

```
Media Actions:
  - media.playpause  (press: toggle; turn: one per detent)
  - media.next       (press: next; turn: one per detent)
  - media.prev       (press: prev; turn: one per detent)

Audio:
  - volume           (turn: ±2% per detent; press: toggle mute)
                     (feedback: "VOL 85%" on knob card + LED)
```

### Profile Management

- Save PATCH page configurations as `.ini` files
- Load profiles to quickly restore setups
- Share profiles with other SMK users
- Full version control support

---

## 📋 System Requirements

### For Firmware Installation
- Python 3.8+ with `mido` and `python-rtmidi`
- Windows, macOS, or Linux
- SMK-37 Elite hardware

### For Helper Application
- Windows 7, 8, 10, or 11
- .NET Framework 4.0+ (included by default)
- ARBI MIDI firmware on SMK-37 Elite

---

## 📚 Documentation

| File | Purpose |
|------|---------|
| `web/index.html` | Interactive installer with step-by-step guides and user guide |
| `docs/USER_GUIDE.md` | Detailed reference documentation (all features, workflows, examples) |
| `README.md` | This file — overview and quick start |

**Start Here:** Open `web/index.html` in your browser for the full experience.

---

## 🔧 Troubleshooting

### SMK Not Detected
- Check USB cable and port
- Try different USB port on computer
- Restart Helper application

### Firmware Installation Fails
- Run `py tools/fm1_install.py --info` to check port
- Ensure SMK is in normal mode (not UBOOT)

### Changes Don't Sync
- Verify SMK is on PATCH page
- Check Helper status bar shows "V2 Online"
- Try disconnecting and reconnecting USB

**More Help:** See `docs/USER_GUIDE.md` → Troubleshooting section.

---

## 📝 License

- **Firmware (ARBI MIDI)**: GPL-3.0-only
- **Helper Application (SMK CTRL Deck)**: GPL-3.0-only
- **Web Installer**: GPL-3.0-only (based on FM-1 OTA by Leo Kuroshita)

See LICENSE file in the source repository for details.

---

## 🤝 Contributing & Support

- **GitHub:** [github.com/arbibarbarona/smk-ctrl-deck](https://github.com/arbibarbarona/smk-ctrl-deck)
- **Issues:** Report bugs and feature requests on GitHub
- **Community:** Join the FM-1 / Felucca community forums

---

## ✨ What's New in v1.0

**Initial Release Features:**
- ✅ 6 operational modes (KNOBS, FADERS, GLOBAL, FX, KEYS, PATCH)
- ✅ Full PATCH page editor in Helper
- ✅ Control types: CC, NOTE, MOUSE, KEYBOARD, PLUGIN ACTION, MULTI-ACTION
- ✅ Built-in com.arbi.deck plugin (media keys, volume)
- ✅ V2 plugin action transport protocol (extensible)
- ✅ Profile save/load
- ✅ Auto page sync between SMK and Helper
- ✅ Metal knob graphics on PATCH page (matches SMK hardware)
- ✅ LED feedback display

**Future Roadmap:**
- Third-party plugin SDK
- More built-in plugins (Ableton control, Reaper integration, etc.)
- macOS/Linux Helper port
- Mobile app for remote editing

---

**Made with ❤️ by Arbi**

*ARBI MIDI turns your SMK-37 Elite into a powerful, programmable MIDI controller for music production, live performance, and beyond.*
