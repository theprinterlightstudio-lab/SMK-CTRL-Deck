# Release Structure

This folder contains everything needed to install and use SMK CTRL Deck.

## 📁 Folder Layout

```
SMK-CTRL-Deck-Release/
├── README.md                          Overview & quick start
├── INSTALL.md                         Detailed installation steps
├── STRUCTURE.md                       This file
│
├── dist/                              Binaries & packages
│   ├── arbi-midi-smk37-elite.fwsc    Firmware package (651 KB)
│   └── SMKCtrlDeck.exe               Helper application (380 KB)
│
├── web/                               Web installer & documentation
│   ├── index.html                    Interactive installer page
│   ├── fm1ota.js                     OTA protocol implementation
│   └── fm1pkg.js                     Package utilities
│
└── docs/                              Detailed documentation
    └── USER_GUIDE.md                 Comprehensive user guide
```

## 📄 File Descriptions

### Root Files

| File | Purpose | Size |
|------|---------|------|
| `README.md` | Overview, quick start, feature summary | 6 KB |
| `INSTALL.md` | Step-by-step installation & troubleshooting | 5 KB |
| `STRUCTURE.md` | This file — folder organization | — |

### `/dist/` — Binaries

| File | Purpose | Size | Type |
|------|---------|------|------|
| `arbi-midi-smk37-elite.fwsc` | ARBI MIDI firmware package | 651 KB | Binary |
| `SMKCtrlDeck.exe` | Windows Helper application (portable) | 371 KB | Executable |

**Total binaries:** 1,022 KB

### `/web/` — Web Installer

| File | Purpose | Size | Type |
|------|---------|------|------|
| `index.html` | Interactive installer with 3 tabs: Firmware, Helper, Guide | 19 KB | HTML |
| `fm1ota.js` | USB MIDI OTA protocol (from FM-1 project) | 10 KB | JavaScript |
| `fm1pkg.js` | Firmware package utilities | 11 KB | JavaScript |

**Total web files:** 40 KB

**Usage:** Open `index.html` in a modern web browser (Chrome, Firefox, Edge) to access:
- Firmware installation guide (Python-based)
- Helper application setup
- Full user guide with examples

### `/docs/` — Documentation

| File | Purpose | Size | Type |
|------|---------|------|------|
| `USER_GUIDE.md` | Complete reference documentation | 18 KB | Markdown |

**Contents:**
- Installation instructions
- All 6 operational modes (KNOBS, FADERS, GLOBAL, FX, KEYS, PATCH)
- PATCH page editor workflow
- Control types: CC, NOTE, MOUSE, KEYBOARD, PLUGIN ACTION, MULTI-ACTION
- Built-in plugin (com.arbi.deck): media keys and volume
- Multi-action sequences with examples
- Profile management
- Troubleshooting guide
- Pro tips

---

## 🚀 Usage Flow

### For New Users: Start Here

1. **Open `web/index.html`** in your browser
   - Interactive 3-tab interface
   - Firmware Installation tab (step-by-step guide)
   - Helper Setup tab (installation instructions)
   - User Guide tab (reference & examples)

2. **Install Firmware**
   - Follow guide in `web/index.html` → Firmware tab
   - Uses `dist/arbi-midi-smk37-elite.fwsc`

3. **Install Helper**
   - Run `dist/SMKCtrlDeck.exe` (no installation needed)
   - Portable Windows application

4. **Learn & Configure**
   - Refer to `web/index.html` → User Guide tab
   - Or read `docs/USER_GUIDE.md` for detailed reference

### For Offline Use

If you can't access `web/index.html` in a browser:

1. Read `README.md` for overview
2. Follow `INSTALL.md` for step-by-step firmware/helper installation
3. Consult `docs/USER_GUIDE.md` for feature reference and examples

---

## 📊 Release Statistics

| Category | Value |
|----------|-------|
| Total Files | 8 |
| Total Size | ~1,075 KB (~1 MB) |
| Firmware Package | 651 KB (compressed FWSC) |
| Helper Application | 371 KB (portable exe) |
| Web Installer | 40 KB |
| Documentation | 29 KB (Markdown + HTML) |

---

## ✅ What You Get

✅ **Firmware:**
- ARBI MIDI for SMK-37 Elite
- 6 operational modes
- V2 plugin action protocol

✅ **Helper Application:**
- Windows desktop editor
- Full PATCH page customization
- Control types: CC, NOTE, MOUSE, KEYBOARD, PLUGIN ACTION, MULTI-ACTION
- Built-in plugin: media keys and volume control
- Profile save/load

✅ **Installation & Setup:**
- Python-based firmware installer
- Portable Helper (no Windows installer needed)
- Interactive web guide

✅ **Documentation:**
- Quick start guide
- Installation instructions
- Comprehensive user manual
- Troubleshooting guide
- Example workflows

---

## 🔒 Licenses

All components are GPL-3.0-only licensed:

- **Firmware (ARBI MIDI)**: GPL-3.0-only
- **Helper (SMK CTRL Deck)**: GPL-3.0-only
- **Web Installer**: GPL-3.0-only (based on FM-1 OTA by Leo Kuroshita)

See the main repository for full license text.

---

## 🌐 Online vs. Offline

### Online Hosting (GitHub Pages, etc.)

Upload the entire folder to your web server. Users can:
- Download firmware and helper directly
- Read documentation online
- Use interactive installer

### Offline Use

Extract all files to a local folder. Users can:
- Read README.md and INSTALL.md
- Read USER_GUIDE.md for reference
- Use firmware and helper (no internet needed)
- Save web/index.html locally for reference (may lose some styling if CSS not included)

---

## 🔄 Version Updates

When releasing v1.1 or later:

1. Update version number in `README.md` and `INSTALL.md`
2. Update `STRUCTURE.md` to reflect any file changes
3. Keep old `.fwsc` versions in a subfolder if needed (for rollback)
4. Update `USER_GUIDE.md` with new features
5. Test all documentation links

---

## 📞 Support

- **GitHub:** [github.com/arbibarbarona/smk-ctrl-deck](https://github.com/arbibarbarona/smk-ctrl-deck)
- **Issues:** Report bugs and feature requests
- **Email:** arbibarbarona@gmail.com

---

**Ready to distribute! 🎯**
