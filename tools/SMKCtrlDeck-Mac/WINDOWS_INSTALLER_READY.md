# Windows Installer - Ready to Build! 🎉

## ✅ Files Created

```
✓ package.json              - Updated with NSIS build config
✓ nsis-installer.nsh        - NSIS installer script
✓ build-windows.bat         - Batch build script
✓ BUILD_WINDOWS.md          - Detailed build guide
✓ WINDOWS_PORT_SUMMARY.md   - Windows port overview
```

## 🚀 Quick Build

### Option 1: Batch Script (Recommended)

```bash
# Navigate to project
cd "G:\FM1 Emulated\FM1 Dev\FM1 MPE\SMK37\ARBI-MIDI-CTRL\tools\SMKCtrlDeck-Mac"

# Run build script
build-windows.bat

# Output: dist/SMK CTRL Deck Setup *.exe + portable .exe
```

### Option 2: Manual NPM Commands

```bash
# Install dependencies (first time only)
npm install

# Build application
npm run build

# Create installer
npm run dist:win

# Output: dist/SMK CTRL Deck Setup *.exe + dist/SMK CTRL Deck-*-portable.exe
```

## 📋 What Gets Built

**NSIS Installer** (`dist/SMK CTRL Deck Setup 2.0.0.exe`)
- User-friendly installation wizard
- Supports custom install path
- Creates Start Menu shortcuts
- Creates Desktop shortcut
- Adds to Add/Remove Programs
- Uninstall support

**Portable EXE** (`dist/SMK CTRL Deck-2.0.0-portable.exe`)
- No installation needed
- Runs from USB or any location
- Useful for testing/demos

## 🎨 App Icon Setup

**Current Status:** Icons not yet added (optional)

To add custom icons, create:
- `src/assets/icon.ico` (256x256 or larger)
- `src/assets/installer-icon.ico` (optional)
- `src/assets/uninstaller-icon.ico` (optional)

**Without icons:** electron-builder will use Electron's default icon

## 📊 Build Configuration

```
buildResources: src/assets/
output: dist/
productName: SMK CTRL Deck
appId: com.arbi.smk-ctrl-deck
version: 2.0.0
```

## ✨ Next Steps After Build

1. **Test installer:**
   ```bash
   dist/"SMK CTRL Deck Setup 2.0.0.exe"
   ```

2. **Verify installation:**
   - Check `C:\Program Files\SMK CTRL Deck\`
   - Verify Start Menu shortcuts
   - Verify Desktop shortcut
   - Launch the app

3. **Test uninstaller:**
   - Control Panel → Programs → SMK CTRL Deck
   - Or: Start Menu → SMK CTRL Deck → Uninstall

4. **Test portable:**
   ```bash
   dist/"SMK CTRL Deck-2.0.0-portable.exe"
   ```

## 🔧 Troubleshooting

**npm not found:**
```bash
# Install Node.js from: https://nodejs.org/
# Then restart terminal/PowerShell
```

**Build fails - check TypeScript:**
```bash
npm run type-check
npm run build:main
npm run build:renderer
```

**NSIS not found:**
- Download: https://nsis.sourceforge.io/
- Or: `choco install nsis` (if Chocolatey installed)

**Missing dependencies:**
```bash
npm install --no-save
npm run build
```

## 📦 Release Distribution

After successful build:

1. Copy `dist/SMK CTRL Deck Setup 2.0.0.exe` to release directory
2. Copy `dist/SMK CTRL Deck-2.0.0-portable.exe` to release directory
3. Create GitHub release with both files
4. Update version in `package.json` for next release

## 🎯 Development Workflow

```bash
# During development (hot reload):
npm run dev

# Type checking:
npm run type-check

# Build for testing:
npm run build

# Create final installer:
npm run dist:win
```

## 📝 Version Updates

To release a new version:

1. Update `package.json` version:
   ```json
   "version": "2.1.0"
   ```

2. Rebuild:
   ```bash
   npm run build
   npm run dist:win
   ```

3. Output files will reflect new version:
   - `SMK CTRL Deck Setup 2.1.0.exe`
   - `SMK CTRL Deck-2.1.0-portable.exe`

## ✅ Installer Checklist

- [ ] Run `npm install`
- [ ] Run `npm run build`
- [ ] Run `npm run dist:win`
- [ ] Test NSIS installer on Windows
- [ ] Test portable EXE
- [ ] Verify uninstall
- [ ] Check registry entries created
- [ ] Verify Start Menu shortcuts
- [ ] Sign executable (optional)
- [ ] Upload to releases

---

**Status:** ✅ Ready to build!
**Next:** Run `build-windows.bat` or `npm run dist:win`
