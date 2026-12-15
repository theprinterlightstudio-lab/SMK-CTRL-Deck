# SMK SCREEN: the SMK's screen live in the SMK CTRL Deck

The Deck's **SMK Screen** button opens a window that shows the SMK-37's 240 × 240 screen as it is drawn.
(This replaces the first attempt: a 115 KB frame buffer that did not fit the RAM, was never filled, and used report
0x50, which is the V2 envelope's.)

## How it works

- **No frame buffer on the SMK.** `firmware/src/bigscreen.c` (the MPE fork's *Big Screen*, protocol version 2) is
  turned on (`FELUCCA_BIGSCREEN 1` in `arbi_midi.c`). `lcd.c`'s `lcd_fill` / `lcd_blit` hand every rectangle they draw
  to `bs_capture`, which codes it as compressed RECT messages (colour cache + runs) into a queue in the pool (8 KiB).
  A rectangle drawn again with the same pixels is not sent again.
- **Nothing is coded or sent without a viewer.** The Deck's window sends a hello every second; without one for 3 s the
  SMK stops.
- **Over the helper link, not USB MIDI** (the DAW holds the MIDI ports). `firmware/arbi_midi/am_screen.c`:

  | Report | Direction | Bytes |
  | --- | --- | --- |
  | `AM_VH_SCREEN` 0x98 | PC → SMK | `flags` (bit 0: all of the screen again) |
  | `AM_VH_SCREEN_UP` 0x45 | SMK → PC | `f n d[n]`: a piece (n ≤ 60) of a message; f bit 0 its first piece, bit 1 its last |

  The messages are Big Screen's: `F0 7D 'B' 'S' 01 …` INFO, `02 x y w rows codes…` RECT, `03` SYNC (`F7` last).
- **Paced.** Pieces go out from the main loop only while the report ring is less than half full (4 a pass at most), so
  the editor's other reports keep their room; MIDI and the keys are never held up. Only a whole redraw (a new viewer,
  or after a message found no room) waits for the link, 100 ms at most a time.
- **The Deck** (`tools/arbi-mouse-helper/ScreenForm.cs`) puts the pieces together, decodes the RECTs into its picture
  and shows it (×2) after each SYNC.

## Tests

- Host test (`firmware/arbi_midi/test/run.sh`): a hello, a whole redraw, then changes; the decoded picture equals what
  was drawn, pixel for pixel; nothing drawn: nothing sent; no hello for 3 s: it stops.
- Deck self-test: a RECT in two pieces decoded, the SYNC counted, the hello sent.
