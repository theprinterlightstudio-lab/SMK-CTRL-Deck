# SMK CTRL Deck Helper - macOS Version

A native macOS companion application for the SMK-37 firmware helper communication.

## Project Structure

```
SMKCtrlDeck-Mac/
├── SMKCtrlDeck/              # Swift package
│   ├── Sources/
│   │   ├── Views/            # SwiftUI views
│   │   ├── Models/           # Data models
│   │   ├── Services/         # MIDI, USB, networking
│   │   └── Utilities/        # Helpers
│   ├── Tests/                # Unit tests
│   └── Package.swift         # Package manifest
├── Resources/                # Images, strings
└── Documentation/            # Guides, API docs
```

## Features (Planned)

- [ ] MIDI communication with SMK-37
- [ ] USB relay for FM1 Link
- [ ] Deck display preview
- [ ] Patch editor (macOS native)
- [ ] Real-time status monitoring
- [ ] Multi-window interface

## Development

### Requirements
- macOS 12.0+
- Xcode 14.0+
- Swift 5.7+

### Build
```bash
swift build
swift test
```

### Run
```bash
swift run SMKCtrlDeck
```

## Status

**Current:** Setting up project structure for macOS native app
**Previous:** Windows C# WinForms version (fully functional)

---
See: `../arbi-mouse-helper/` for Windows reference implementation
