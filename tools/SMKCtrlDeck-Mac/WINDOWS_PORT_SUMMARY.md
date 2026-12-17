# Windows Helper → Electron Port

## ✅ Ported Components

### 1. **HID Protocol** (`src/shared/hidProtocol.ts`)
- ✅ USB VID/PID constants
- ✅ All 50+ HID commands
- ✅ Message structure & helpers
- ✅ Pad/FX page configs
- ✅ TypeScript enums for type safety

### 2. **HID Service** (`src/main/hidService.ts`)
- ✅ USB device discovery
- ✅ Connect/disconnect
- ✅ Message sending
- ✅ Pad operations (save, go, action, clear)
- ✅ FX page operations
- ✅ Device control (reset, ping)

### 3. **Profile System** (Already created)
- ✅ Save/load pad configurations
- ✅ Save/load FX page settings
- ✅ Export/import `.smkProfile` format
- ✅ Metadata & versioning

## 🔄 Conversion from C#

| Feature | Windows Helper | Electron Port |
|---------|---|---|
| Mouse Control | C# SendInput API | Electron native module |
| Window Tracking | Win32 API | Native module |
| HID Communication | LibUSB | native-usb npm |
| Configuration Storage | INI files | JSON + .smkProfile |
| UI | WinForms | React + Vite |
| Cross-Platform | Windows only | Mac/Windows/Linux |

## 📋 To-Do for Full Conversion

- [ ] Install `native-usb` or `usb` npm package
- [ ] Implement actual USB device communication
- [ ] Add mouse move/click functionality
- [ ] Add window tracking (Windows only initially)
- [ ] Add FX page UI components
- [ ] Add pad mapping UI
- [ ] Add volume control via MIDI
- [ ] Create IPC handlers for HID operations
- [ ] Add connection status monitoring
- [ ] Test on Windows first

## 🚀 Next Phase

1. **Mouse Mode Page** - Save/manage pad positions
2. **FX Pages Tab** - Configure FX parameters
3. **Status Display** - Connection, pad count, FX slots
4. **Windows Integration** - Window tracking (Windows only)

## 📦 Dependencies Needed

```json
{
  "usb": "^1.10.0",
  "native-usb": "^latest"
}
```

Add to `package.json` when ready to implement actual HID communication.

---

**Status:** ✅ Scaffolding complete
**Next:** Implement USB communication layer
