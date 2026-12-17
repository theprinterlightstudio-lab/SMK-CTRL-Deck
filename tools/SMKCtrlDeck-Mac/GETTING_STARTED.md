# SMK CTRL Deck Helper - Electron (Cross-Platform)

A modern, cross-platform companion app for the SMK-37 CTRL Deck firmware.

**Platforms:** macOS · Windows · Linux

## 🎯 Quick Start

```bash
# Install dependencies
npm install

# Run dev mode (Vite + Electron)
npm run dev

# Build for distribution
npm run dist:mac    # macOS
npm run dist:win    # Windows
npm run dist:linux  # Linux
```

## 📁 Project Structure

```
src/
├── main/           # Electron main process (Node.js)
├── renderer/       # React UI
│   ├── components/ # Reusable components
│   ├── pages/      # Page components
│   ├── services/   # MIDI, USB, networking
│   ├── hooks/      # React hooks
│   └── styles/     # CSS
└── shared/         # Shared types & constants
```

## 🔗 Key Files

- `src/main/index.ts` - Electron app entry point
- `src/renderer/App.tsx` - React root component
- `src/renderer/main.tsx` - React entry point
- `package.json` - Dependencies & build scripts
- `vite.config.ts` - Vite bundler config

## 🎨 Features (Planned)

- [ ] MIDI device discovery
- [ ] SMK-37 connection status
- [ ] Deck display preview
- [ ] Real-time monitoring
- [ ] Patch editor
- [ ] FM1 Link bridge
- [ ] System tray

## 📚 Next Steps

1. ✅ Project scaffolding complete
2. Create MIDI service (`src/renderer/services/midiService.ts`)
3. Add device discovery page
4. Integrate SMK-37 protocol
5. Add display preview
6. Build & test on platforms

## 🚀 Development Commands

```bash
npm run dev              # Start dev (watch + hot reload)
npm run build            # Build for all platforms
npm run type-check       # TypeScript validation
npm start                # Run built app
```

## 🔗 References

- [Windows version](../arbi-mouse-helper/) - C# reference implementation
- [Electron docs](https://www.electronjs.org/docs)
- [React documentation](https://react.dev)
- [Vite guide](https://vitejs.dev/guide/)

---

**Status:** ✅ Project scaffolding complete  
**Next:** Implement MIDI service layer
