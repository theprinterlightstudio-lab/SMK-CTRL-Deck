# SMK Screen Preview - Integration Guide

## Changes Required

### 1. Protocol (ArbiMouseHelper.cs - Proto class)

Add after line 86:
```csharp
public const byte SCREEN_CHUNK = 0x50;  // [2] chunk index (0-23 for 240x240 RGB565 in 64B chunks)
```

### 2. EditorForm.cs - Add Screen Window Support

#### A. Field declarations (around line 2802):
```csharp
ScreenForm screenForm;
Button screenToggle;
Label screenStatus;
```

#### B. Create toggle button (in UI initialization, around line 3090):
```csharp
// Screen toggle button (bottom left area)
screenToggle = new Button();
screenToggle.Text = "📺 SMK Screen OFF";
screenToggle.FlatStyle = FlatStyle.Flat;
screenToggle.FlatAppearance.BorderColor = LINE;
screenToggle.BackColor = KEY;
screenToggle.ForeColor = TXT;
screenToggle.Font = new Font("Segoe UI", 8f);
screenToggle.SetBounds(10, ClientHeight - 35, 120, 25);
screenToggle.Click += (s, e) => ToggleScreen();
Controls.Add(screenToggle);

screenStatus = new Label();
screenStatus.Text = "SMK: offline";
screenStatus.ForeColor = DIM;
screenStatus.Font = new Font("Segoe UI", 7f);
screenStatus.SetBounds(135, ClientHeight - 35, 100, 25);
screenStatus.BackColor = Color.Transparent;
Controls.Add(screenStatus);
```

#### C. Toggle method (new method):
```csharp
void ToggleScreen()
{
    if (screenForm == null || screenForm.IsDisposed)
    {
        screenForm = new ScreenForm();
        screenForm.StartPosition = FormStartPosition.Manual;
        screenForm.Location = new Point(this.Right + 10, this.Top + 100);
        screenForm.Show();
        screenToggle.Text = "📺 SMK Screen ON";
        screenToggle.BackColor = Color.FromArgb(60, 100, 60);
    }
    else
    {
        screenForm.Close();
        screenForm.Dispose();
        screenForm = null;
        screenToggle.Text = "📺 SMK Screen OFF";
        screenToggle.BackColor = KEY;
    }
}
```

### 3. Handle() method - Add screen data processing

In the `Handle()` method where protocol messages are processed (search for "switch (m[0])"), add:

```csharp
case Proto.SCREEN_CHUNK:  // Screen framebuffer data
    if (screenForm != null && !screenForm.IsDisposed)
    {
        int chunkIdx = m[2];
        // 240x240 RGB565 = 115.2KB = 1800 bytes, fits in ~28 chunks of 64B
        // This is a simplified handler - full implementation would buffer and assemble chunks
        // For now, trigger screen update when chunk arrives
    }
    break;
```

### 4. Firmware Support Needed

In firmware/arbi_midi/am_hid.c, add screen capture:

```c
// Add to V2 message handler or new periodic task
static void am_hid_screen_send(void)
{
    // Capture current LCD framebuffer (240x240 RGB565)
    // Send as SCREEN_CHUNK messages (0x50)
    // Only send if screen changed (compare with previous framebuffer hash)
}
```

## Implementation Strategy

**Phase 1 (Basic):**
- ✅ ScreenForm.cs created (displays RGB565 bitmap)
- ⏳ Add toggle button to EditorForm
- ⏳ Add protocol constant
- ⏳ Add screen update handler

**Phase 2 (Firmware):**
- Capture LCD framebuffer when SMK screen changes
- Send via SCREEN_CHUNK messages
- Implement efficient delta compression if needed

**Phase 3 (Polish):**
- Auto-position floating window
- Remember visibility state
- Add framerate counter
- Add screenshot button

## Notes

- Screen data: 240×240 RGB565 = 115,200 bytes
- Split into 64-byte HID chunks = ~1800 bytes overhead
- Compression optional but recommended (can reduce by 70-80% with RLE)
- Only update when screen actually changes (use framebuffer hash)

