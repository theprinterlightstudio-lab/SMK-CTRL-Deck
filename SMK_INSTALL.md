# SMK Ableton Push - Full Control Surface Installation

## Features Included

✅ **2×4 Clip/Scene Grid** (8 clip slots)  
✅ **8-Track Mixer** (Volume faders 1-8)  
✅ **Master Track Control**  
✅ **8 Device Parameters** (Real-time automation)  
✅ **Full Transport** (Play, Stop, Record, Tempo)  
✅ **Navigation System** (Jog, Zoom, Scrub, Nudge, Markers, Bank, Channel)  

## 1. Copy Folder to Ableton Remote Scripts

### Windows
```powershell
# Find your Ableton folder
$ableton = "$env:APPDATA\Ableton\Live 11.1\Remote Scripts"

# Copy the SMK_AbletonPush folder (adjust version as needed)
Copy-Item "SMK_AbletonPush" -Destination $ableton -Recurse -Force

# Verify it copied
Test-Path "$ableton\SMK_AbletonPush\__init__.py"
```

### macOS/Linux
```bash
cp SMK_AbletonPush.py ~/Library/Preferences/Ableton/Live\ 11.1/Remote Scripts/
```

## 2. Restart Ableton Live

**Close Ableton completely** (not just minimize) and reopen it.

## 3. Configure in Ableton

1. Go to **Preferences → Link, Tempo, MIDI**
2. Under **Control Surfaces**, click **[+]**
3. Select **"SMK_AbletonPush"** from dropdown
4. Set both Input and Output to **"ARBI MIDI (Port 2)"**
   - ⚠️ **Important:** Use Port 2, not Port 1
5. Enable Remote Control checkboxes
6. Click OK

## 4. Test It

1. Create a clip in Ableton (Scene 1, Track 1)
2. Press **Pad 1** on SMK
3. Clip should launch
4. **Pad 1 LED** should illuminate green

## Troubleshooting

### Script Not Appearing
- Close Ableton completely
- Check file copied to: `C:\Users\[YOU]\AppData\Roaming\Ableton\Live 11.1\Remote Scripts\SMK_AbletonPush.py`
- File must be named exactly `SMK_AbletonPush.py`
- Restart Ableton

### LEDs Not Working
- Make sure both ports set to **"ARBI MIDI (Port 2)"**
- Not Port 1
- Create a test clip first
- Check MIDI in/out indicators flash blue

### Clips Not Triggering
- Verify clip exists in grid
- Check Pad 1 sends CC 40 on Channel 9
- Use MIDI monitor to verify

## Pad Reference

```
Row 1 (Pads 1-8):
├─ Pads 1-4 (CC 40-43):  Scene 1 clips
├─ Pad 5 (CC 44):        Scene 1 launch
├─ Pad 6 (CC 45):        Arm track
├─ Pad 7 (CC 46):        Stop all
└─ Pad 8 (CC 47):        Scene up

Row 2 (Pads 9-16):
├─ Pads 9-12 (CC 48-51): Scene 2 clips
├─ Pad 13 (CC 52):       Scene 2 launch
├─ Pad 14 (CC 53):       Play/Stop
├─ Pad 15 (CC 54):       Record
└─ Pad 16 (CC 55):       Scene down
```

## Transport Buttons

- **PATCH (CC 70):** Return to zero
- **PARA (CC 71):** Rewind
- **FX (CC 72):** Forward
- **SEQ (CC 73):** Stop
- **SEQ PLAY (CC 74):** Play
- **SEQ REC (CC 75):** Record

---

Done! You should see "SMK_AbletonPush" in Control Surfaces now. 🎵
