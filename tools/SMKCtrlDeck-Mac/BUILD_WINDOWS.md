# Building Windows Installer for SMK CTRL Deck

## Prerequisites

```bash
# Node.js 16+
node --version

# npm 7+
npm --version
```

## Setup

1. **Clone/navigate to project:**
   ```bash
   cd SMKCtrlDeck-Mac
   ```

2. **Install dependencies:**
   ```bash
   npm install
   ```

## Build Steps

### 1. Build Application

```bash
npm run build
```

This compiles:
- TypeScript main process → `build/main/`
- React renderer → `build/renderer/`

### 2. Build Windows Installer

**NSIS Installer + Portable EXE:**
```bash
npm run dist:win
```

**Output:**
- `dist/SMK CTRL Deck Setup 2.0.0.exe` - NSIS Installer
- `dist/SMK CTRL Deck-2.0.0-portable.exe` - Portable EXE

**NSIS Only:**
```bash
npx electron-builder --win --nsis
```

**Portable Only:**
```bash
npx electron-builder --win --portable
```

## Installation Assets

Place icons in `src/assets/`:
- `icon.ico` - App icon (256x256 or larger)
- `installer-icon.ico` - Installer icon
- `uninstaller-icon.ico` - Uninstaller icon
- `installer-header.ico` - Installer banner

**Icon Requirements:**
- ICO format with multiple resolutions (16, 32, 48, 64, 128, 256)
- Use online converter if needed: https://convertio.co/png-ico/

## Testing the Installer

1. **Run the installer:**
   ```bash
   dist/SMK\ CTRL\ Deck\ Setup\ 2.0.0.exe
   ```

2. **Verify:**
   - Start Menu shortcuts created
   - Desktop shortcut created
   - App launches successfully
   - Registry entries created: `HKLM\Software\ARBI\SMK CTRL Deck`

3. **Uninstall:**
   - Remove via Control Panel → Programs → SMK CTRL Deck
   - Or run uninstaller from Start Menu

## Development Build

For testing without full installer:

```bash
npm run start
```

Runs the app directly without building installer.

## Signing (Optional)

For code signing on Windows:

1. Create certificate (or purchase one)
2. Add to `package.json`:
   ```json
   "win": {
     "certificateFile": "path/to/cert.pfx",
     "certificatePassword": "password"
   }
   ```

## Troubleshooting

**NSIS not found:**
- Download: https://nsis.sourceforge.io/
- Add to PATH or update electron-builder config

**Build fails with TypeScript errors:**
```bash
npm run type-check    # Check for errors
npm run build:main    # Rebuild main
npm run build:renderer # Rebuild renderer
```

**Icon issues:**
- Ensure ICO files exist in `src/assets/`
- Try PNGs (electron-builder converts them)
- Use online ICO generator if needed

## Release Checklist

- [ ] Update version in `package.json`
- [ ] Run `npm run type-check`
- [ ] Test with `npm run dev`
- [ ] Build with `npm run build`
- [ ] Create installer: `npm run dist:win`
- [ ] Test installer on clean Windows VM
- [ ] Test uninstaller
- [ ] Sign executable (if applicable)
- [ ] Upload to releases

## Next: Mac & Linux

```bash
npm run dist:mac      # macOS DMG + ZIP
npm run dist:linux    # Linux AppImage + DEB
npm run dist          # All platforms
```

---

**Current Status:** ✅ Scaffolding complete
**Next:** Add app icon assets, then build
