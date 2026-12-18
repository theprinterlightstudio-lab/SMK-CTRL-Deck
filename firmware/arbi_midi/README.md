# ARBI MIDI (SMK-37 Elite), stage 3: MIDI CTRL (per-knob config, keybed, play buttons, FX and PATCH pages, titles) + 3 USB MIDI ports + DAW MODE (MCU / HUI, 3 pages, DAW PEDAL) + FM1 REMOTE (SMK side) + Mouse Mode (pads, pad modes, volume) + the SMK CTRL Deck editor

ARBI MIDI is a separate firmware personality for the SMK-37. It turns the SMK-37 into a MIDI controller and has no synth.
It shares the hardware layer, display code and update path with ARBI MPE 1 SMK37 but is built on its own:

```sh
./build-arbi-midi.sh          # -> build/arbi-midi-smk37-elite.fwsc (identity SMK-37 Elite_900)
```

`tools/build_arbi_midi.py` imports `tools/build.py`. It reuses the same toolchain, `app.ld` (SMK app slot
0x97400), update loader and flash map. Its objects go to `../arbi-midi/` (the SMK37 folder beside this repo), so the ARBI MPE build's files are never written.

## Personalities (GLOBE held + KNOB BANK: next)

| Personality | |
| --- | --- |
| MIDI CTRL | The controller below, over USB MIDI. |
| FM1 REMOTE | Stage 3 (SMK side). Keys, wheels and pedal as MIDI CTRL (FADER BANK: KEYS PANEL, the keybed presses the FM-1's own keys F3..G5). PANEL (cmd 84): keepalive `54 01 02` every second; op 3 the buttons held, the keys held (the 16 pads = the FM-1's white keys), detents (K2..K8, < > SELECT); op 4 K1 MASTER and F1..F4 the track volumes; op 7 the face on K5..K8 and the FM-1's LEDs on the buttons and pads. CHORD = ENV, GLOBE = GLO, KNOB BANK reserved. |
| DAW MODE (MCU / HUI) | Stage 2m: a Mackie Control or HUI surface on the ARBI MACKIE port (below). The keybed, wheels and pedal still play MIDI on ARBI KEYS. |

## MIDI CTRL (stage 2)

**Notes and expression**
- Keys play notes with velocity on ch 1 (C3 = 48; OCTAVE-/+ shift ±3).
- Pitch wheel: bend. Mod wheel: CC 1. Pedal: CC 64.
- Pads play GM drums on ch 10: the bottom row is notes 36..43 and the top row 44..51, left to right. Pads are lit dim and bright while held.
- With 3 or more notes held, the bottom strip names the chord: major, m, dim, aug, sus2, sus4, 6, m6, 7, maj7, m7, m7b5, dim7, add9 or 9. An inversion shows its bass after a slash (C/E).

**Pages and banks**
- **Knob grid** (2 × 4 cards): KNOB BANK returns to it; pressed again on the grid it moves to the next knob bank (A > B > C > D > A).
- **Fader page** (4 vertical faders): FADER BANK opens it; pressed again on the page it moves to the next fader bank.
- The header shows the page and bank, e.g. "KNOBS B" or "FADERS C". The KNOB BANK and FADER BANK LEDs show the page.
- Default CC numbers:
  - Knobs: A 20-27, B 28-35, C 36-43, D 44-51.
  - Faders: A 52-55, B 56-59, C 60-63, D 64-67.
- Every bank keeps its own knob values and each fader's last value sent.

**Knobs**
- Knobs are endless. Acceleration depends on the time between detents (`am_accel`):

  | Time between detents | Step per detent |
  | --- | --- |
  | 60 ms or more | 1 |
  | 40-59 ms | 2 |
  | 25-39 ms | 4 |
  | 15-24 ms | 8 |
  | under 15 ms | 12 |

- A direction change starts again at 1. Values clamp at 0..127, and each knob is handled on its own. The same curve applies in learn.

**Faders**
- Soft takeover after a bank change: a fader sends only once it reaches, or crosses, that bank's last value. Until then
  the fader page shows the cap grey and yellow marks at the target.
- On the knob grid, moving a fader replaces the keyboard strip with 4 horizontal faders. The one moved is shown in
  colour with its CC and value. The strip returns after 1.5 s without fader movement, or when a key is played.

**Program change**
- < and > send program change -1 / +1 on ch 1, from 0 to 127 and clamped at both ends.
- "PROGRAM n" shows large in the strip for 1.5 s.

## CC learn (MIDI CTRL)

- Hold **SEQ REC**. Its LED lights and the footer reads "LEARN: RELEASE SEQ REC TO KEEP".
- On the knob grid, turning a knob changes its CC number in the knob bank shown, using the acceleration curve.
  No MIDI is sent while learning. The knob's card shows LEARN and the CC number large in a red frame, and the rest dim.
- Moving a fader (on either page) makes its position its CC number in the fader bank shown.
- Release SEQ REC to keep the changes. The footer then says e.g. "K3 = CC 74 +2". Banks do not change while SEQ REC is held.
  A tap of SEQ REC on its own does nothing.

## Knob modes and the GLOBAL page

Each knob has its own mode (see "Knob and fader config"). The names and order follow the SFX MIDI Bridge (SMB) MIDI Dial.

| Mode | What a detent sends |
|---|---|
| ABSOLUTE | The value 0..127, as before. STEP: DYNAMIC (acceleration) or FIXED (1 per detent). |
| RELATIVE | A step n (1..63) on the knob's CC. No value is kept. STEP as above. |
| CW / CCW | One message per detent: the Clockwise CC# + value, or the Counter-CW CC# + value. No acceleration. |

Relative formats (FORMAT row):

| Format | CW | CCW | SMB |
|---|---|---|---|
| SIGNED BIT (default) | n | 64 + n | "Relative (Scrub / Jog)" |
| BIN OFFSET | 64 + n | 64 − n | "Relative CC (63/64/65)" |
| 2'S COMP | n | 128 − n | not in SMB |
- **GLOBE tapped** (pressed and released with no KNOB BANK in between) opens GLOBAL. GLOBE closes it and goes back
  to the page you came from. KNOB BANK closes it to the knob grid, FADER BANK to the fader page. GLOBE + KNOB BANK
  still switches the personality.
- On GLOBAL, < and > pick a row (not program change) and any knob changes it. Each bank has MODE, FORMAT and STEP
  rows. They are shortcuts that set all 8 knobs of the bank. A row reads "MIXED" while the 8 knobs differ; the first
  turn then sets all 8 to K1's value. The strip explains the value picked.
- Defaults: both CW / CCW CC numbers are the knob's own CC, CW 127, CCW 0.
- Learn on a CW / CCW knob (SEQ REC + turn) sets both CC numbers together and keeps the values.
- Cards: RELATIVE shows an endless knob (the arc lit round the needle), "CC31" and "REL SB", or the last step ("+4 SB")
  for 0.6 s. CW / CCW shows ▶ CC + value over ◀ CC + value, and the side just sent lights in the knob's colour.
  A titled knob shows its title, with the CC number small after the value.

## Knob and fader config (stage 2c)

Every knob, in every bank, has its own mode, format, step, CC, CW / CCW CC and value, and title. Every fader has its
own CC and title.

1. Hold **SEQ REC** (MIDI learn, as before). Press **<** or **>** to pick a knob K1..K8 on the knob grid, or a fader
   F1..F4 on the fader page. The picked card gets a yellow frame.
2. Release **SEQ REC**. The config page opens with the header "K3 CONFIG A" (control, bank). Releasing without an
   arrow ends learn as before.
3. The rows are flat cards, with no dial images. < and > pick the row (yellow frame). Turning any knob changes it
   (CC numbers and values with acceleration). Only the rows the mode uses are shown:
   - ABSOLUTE: MODE, CC, STEP, TITLE
   - RELATIVE: MODE, CC, FORMAT, STEP, TITLE
   - CW / CCW: MODE, CW CC, CW VAL, CCW CC, CCW VAL, TITLE
   - a fader: CC, TITLE
4. On the TITLE row the keybed types: keys 1-26 = A-Z, 27-36 = 0-9, the top C = space. The strip shows the letter of
   each key. OCT- deletes the last character, OCT+ clears. A title holds at most 8 characters and must fit the card
   in the small font ("TITLE FULL"): 6-8 ordinary letters fit, wide letters such as W or M fit fewer. Empty = "CC20".
5. **SEQ REC** saves ("K3 SAVED"; the flash 1 s later) and goes back. **GLOBE** cancels ("K3 NOT CHANGED").
   While the page is open, the keys and pads send no notes and the octave does not change. Faders still send.

## The strip

- A fader moved on the knob grid shows the 4 faders for 1.5 s. A wheel moved shows pitch bend (centred bar, ±) and
  the mod wheel (CC 1 bar) for 1.5 s, on both pages. A key brings the keyboard back.
- Flicker fix: a fader at rest wobbles 1 step on the ADC, which re-showed the strip, moved its highlight and sent a CC.
  A 1-step change now counts only within 150 ms of a real move, or at 0 / 127. A change of 2 or more always counts.

## Mouse Mode (stages 2d, 2e, 2f)

**PARA** tapped on the knob grid or the fader page opens Mouse Mode (header "MOUSE"); tapped again it goes back.
**PARA held** (400 ms) opens the PAD MOUSE page while held. KNOB BANK / FADER BANK leave too. In FM1 REMOTE, PARA keeps
its EDIT mapping.

| Knob | Does |
|---|---|
| K1 SNAP L R | With the PC helper: the pointer position is taken (and "X,Y" put on the clipboard), LEFT down, X moves; after the release time LEFT up and the pointer goes back. No helper: a K3 drag. |
| K2 SNAP UP DN | The same for Y (CW up; GLOBAL INVERT Y: CW down). |
| K3 DRAG L R | First detent: LEFT down (a report with no movement); each detent moves X (CW right). |
| K4 DRAG UP DN | The same for Y: CW up (INVERT Y: CW down). |
| K5 MOVE L R / K6 MOVE UP DN | The pointer only, no button (K6: INVERT Y too). |
| K7 SCROLL L R | Horizontal wheel (AC Pan), CW right. |
| K8 SCROLL UP DN | Wheel, CW up. |

| Fader | Does in Mouse Mode |
|---|---|
| F1, F2 | Their MIDI CCs, as on the other pages. |
| F3 INPUT VOL | With the helper: the Windows default recording (mic) device's level, 0..127 -> 0..100 %. No helper: nothing ("INPUT VOL (NO HELPER)"; there is no standard HID key for an input level). |
| F4 SYSTEM VOL | With the helper: the Windows default playback device's level. No helper: the HID Volume Up / Down keys, one tap per 1/50 of the travel in the direction moved (plus 3 at an end, so 0 and 100 % are reached); "VOL (NO HELPER)". |

- F3 / F4 send no MIDI CC in Mouse Mode (after leaving, their CC faders pick up again). Soft takeover: entering Mouse
  Mode asks the helper for both levels; a fader takes over once it reaches or crosses the level (a level changed in the
  Windows mixer: takeover again).
- Moving F3 or F4 takes the **whole screen**: "SYSTEM VOL" / "INPUT VOL", the level big, a horizontal fader (the level
  in the fader's colour; before takeover grey, the level marked in yellow and "MOVE THE FADER TO THE MARK"). 350 ms
  without a move it goes back to the Mouse page. An ADC wobble (1 step back and forth) does not keep it open.
- LEFT is let go **MOUSE RELEASE** ms (default 200) after the **last** drag (K3/K4) or snap (K1/K2) detent; each
  detent restarts it.
- Speed: 5 bands by the time between detents (>=120 ms, >=60, >=30, >=15, faster). MOUSE CURVE px per detent: FINE
  1 1 2 4 8, NORMAL 1 2 4 8 16, FAST 1 3 6 12 24. SCROLL SPEED: SLOW 1 1 1 2 3, NORMAL 1 1 2 3 5, FAST 1 2 3 5 8.
- K1/K2 run entirely through the helper (SnapBegin -> ack -> moves -> SnapEnd, one ordered stream), so the press, moves,
  release and snap can not overtake each other. No ack within 100 ms: a plain HID drag ("NO HELPER: PLAIN DRAG").
- **Pads** (no notes in Mouse Mode): a pad with a saved position moves the pointer there and does its action (HOVER,
  CLICK, RIGHT CLICK, DOUBLE CLICK). PARA held + a pad saves the current pointer position for that pad (the helper
  writes `Documents\SMK37_Mouse\pads.ini`). Pad LEDs: a saved pad in its own colour (16 colours), the others dark.
- **Pad MODE**: ABSOLUTE (a screen point) or WINDOW (a point inside a window: saved relative to the window in front,
  or to the top-level window under the pointer when that is another one, e.g. a floating plugin editor; pressed, the
  helper finds that window again by exe + exact title, then exe + class + title start, then exe + class when only one,
  restores it if minimised, brings it to the front (tray option, on by default) and goes to its top-left + the offset).
  "PAD n WINDOW NOT FOUND" / "PAD n OUTSIDE WINDOW" (the window is smaller now): no click. A W badge marks WINDOW pads.
- **PAD MOUSE page** (PARA held): < > picks a pad (white frame), K1 its action, K2 turned twice clears it, K3 its MODE
  (a saved pad is converted on the same spot; when it can not be: "PAD n RESAVE"). GLOBAL NEW PAD MODE: the mode of a
  pad saved the first time (default ABSOLUTE).
- Leaving Mouse Mode or a USB suspend lets the button go at once (a snap: ended, pointer back).
- The keys and wheels go on playing MIDI.
- GLOBAL rows: MOUSE CURVE, MOUSE RELEASE (100..500 ms), SCROLL SPEED, INVERT Y (K2, K4, K6), NEW PAD MODE, NEW FX MODE. Saved in
  the record (v8, with the pads' actions and modes and which pads have a position, so the LEDs show before the helper
  connects).

USB: two HID interfaces after the audio + MIDI interfaces (IF 0 audio control and IF 1 MIDI on EP1 unchanged):
IF 2 boot mouse on EP2 IN (8 bytes, 1 ms), report ID 1 the mouse (buttons, X, Y, wheel, AC Pan), report ID 2 the
consumer Volume Up / Down keys (boot protocol: the 3-byte mouse only); IF 3 vendor HID (usage page 0xFF00, 64-byte
reports, EP3 IN + OUT interrupt, 1 ms): the link to the PC helper. HID, not MIDI, because Windows lets several programs
open a HID device while the DAW holds the MIDI port. VID / PID, bcdDevice, strings and the update path are unchanged.
firmware/src/usb.c is not edited (tools/build_arbi_midi.py USB_HID edits its generated copy).

### SMK CTRL Deck (was ARBI Mouse Helper; tools/arbi-mouse-helper)

**Renamed and redesigned (helper only; the firmware is stage 2p's).** `build-helper.bat` now builds `SMKCtrlDeck.exe`
(ArbiMouseHelper.cs, PatchPages.cs, PatchEditor.cs, DeckTabs.cs, PortRelay.cs). `install-helper.bat` installs it to
%LOCALAPPDATA%\SMK CTRL Deck\ with "SMK CTRL Deck" shortcuts (AppUserModelID ARBI.SMKCtrlDeck); it stops an old
ARBI Mouse Helper, removes its shortcuts (Start Menu, Desktop, Startup, a taskbar pin's .lnk) and moves its folder
aside to "ARBI Mouse Helper (old <date>)". The data stays in Documents\SMK37_Mouse (both names use it).

- **One window.** The editor is the window (taskbar button with the green / grey dot); the tray icon opens it
  (double-click, or "Open SMK CTRL Deck"). It starts minimised. The small window is gone: its content is
  GLOBAL > HELPER (status, saved counts, clipboard / bring-to-front / Start with Windows, pads folder, reset, Exit).
- **Every tab in the PATCH PAGES layout:** a list on the left (FX pages, mouse pads, knob / fader banks, GLOBAL
  sections, SMK ports), the SMK's controls as tiles in the middle, the inspector on the right. Dark dropdowns
  everywhere. The actions library shows only on FX PAGES, MOUSE PADS and KNOBS + FADERS, with only the actions
  that drop on that tab.
- **MOUSE PADS** shows the Mouse Mode's fixed knobs (K1 SNAP H, K2 SNAP V, K3 DRAG H, K4 DRAG V, K5 MOVE H,
  K6 MOVE V, K7 SCROLL H, K8 SCROLL V) and faders (F3 INPUT VOL, F4 SYSTEM VOL).
- **KNOBS + FADERS:** a banner when the SMK did not send its knobs (an older firmware); CW / CCW knobs on two lines.
- **PATCH PAGES:** knob tiles in two lines (no clipped text), a bigger steps list, the help behind
  "? HOW PATCH PAGES WORK".
- **KEYBED:** the long note moved under the velocity curve (it covered the NOTE REPEAT row).
- **PORTS (new):** the SMK's 3 USB ports and their loopbacks (ArbiMidi_OUT / ArbiMidi_IN, ArbiKeys_OUT /
  ArbiKeys_IN, Mackie2Daw / Daw2Mackie), read from `midi.exe basic-loopback list` and the MIDI device list.
  "Create missing ports..." runs `midi.exe basic-loopback create -n <name> -s` only for the missing names, after a
  confirm box listing them; nothing is removed or renamed, MidiKeys_* are never touched. "Relay on" (off by default,
  saved in Documents\SMK37_Mouse\ports.ini) copies SMK port -> loopback and back verbatim (SysEx too), retrying a
  missing port every 3 s, doubling up to 30 s. Use either the USB ports or the loopbacks in a DAW, not both.

#### The earlier text (ARBI Mouse Helper)

`build-helper.bat` compiles `ArbiMouseHelper.exe` with Windows' own .NET Framework 4 C# compiler (close a running
helper first: Exit in its window or tray menu). Install it for this user with `install-helper.bat` (add `-Startup` to
start it with Windows): it goes to %LOCALAPPDATA%\ARBI Mouse Helper\ with Start Menu and Desktop shortcuts (AppUserModelID
ARBI.MouseHelper, so its taskbar button can be pinned: right-click it > Pin to taskbar; Windows does not let programs
pin themselves). `uninstall-helper.bat` removes it and keeps Documents\SMK37_Mouse. Running, it has a window with its
own taskbar button (a green / grey dot on its icon: SMK linked or not; starts minimised; X minimises it, Exit quits)
and a tray icon (the same icon and dot; the exe carries the icon, tools/arbi-mouse-helper/arbi-mouse-helper.ico):
the status, the version, pads and FX spots saved, "Snap: copy X,Y to the clipboard", "Window pads / FX knobs: bring
the window to the front", "Start with Windows", "Open pads folder", "Reset all saved coordinates..." (Pads only / FX
pages only / Everything; both ini copied to Documents\SMK37_Mouse\backup\yyyyMMdd-HHmmss\ first; the SMK is told at
once or when it next connects: pad LEDs off, FX cards "-"), Exit. Starting it a second time shows the window. To keep
the tray icon visible on Windows 11: Settings > Personalization > Taskbar > Other system tray icons > ARBI Mouse
Helper On. It finds the SMK by VID 1209 / PID 0001 and usage page 0xFF00 and reconnects by itself; it is per-monitor DPI
aware (physical pixels on every monitor). The volumes go through Windows Core Audio (the default playback / recording
device). `--selftest` checks the ini (both modes), the protocol, window matching, offsets, conversions and the volume
mapping without the SMK; `--demo-window` opens its own window, saves a WINDOW point in it, moves it, minimises and
restores it and finds the point again (no clicks); `--find` says whether the SMK's helper interface is there.
Limits: a helper not run as administrator can not focus
or click into windows of programs that run as administrator; plugins drawn inside one DAW window (not their own
window) are one window to it, so a WINDOW pad follows the DAW window, not the plugin inside it.

## FX pages (stage 2g, MIDI CTRL)

- FX tapped (from the knob or fader page, Mouse Mode or a PATCH page) opens the FX pages; FX tapped again goes back
  to where they were opened from, KNOB BANK / FADER BANK to those pages, PARA to the knob side last shown (knobs,
  faders or Mouse Mode) and PATCH to the PATCH pages (the FX LED is lit while they show). In FM1 REMOTE, FX stays
  the FM-1's FX.
- PATCH, PARA and FX each lead to their own pages from the others: PATCH the PATCH pages, FX the FX pages, PARA the
  knob side (the knob grid, the faders or Mouse Mode, whichever was shown last; there PARA toggles knobs <-> Mouse).
- 16 pages, one per pad: a pad picks its page ("FX PAGE 5"); the pads play no notes here, the keys still do. Pad
  LEDs: the page shown bright white, pages with a saved knob in their colour, empty pages dark.
- Each page has 8 knob slots (K1..K8). A slot holds a saved pointer position and a behaviour: DRAG SNAP UP DN (the
  default), DRAG SNAP L R, SCROLL UP DN, SCROLL L R. Cards: "K3", SNAP / SCRL, UP DN / L R, a W badge for WINDOW,
  "-" when empty; a slot lights while it is used.
- Play (FX not held): turning a saved knob makes the helper move the pointer to the slot's saved spot, then press
  LEFT and drag (DRAG SNAP, accelerated as Mouse Mode, CW up / right, INVERT Y applies) or turn the wheel (SCROLL, no
  button); MOUSE RELEASE ms after the last detent LEFT goes up and the pointer snaps to the saved spot again (WINDOW:
  the window's top-left now + the offset), not back to where it was before the knob was turned. Another knob
  ends the one on first. Empty slot: "P5 K3 NOT SET"; no helper: "NO HELPER" and nothing happens.
- Assign (FX held): the first detent of a knob saves the pointer for that slot ("P5 K3 SAVED") and picks it (yellow
  frame). FX held + < > steps the picked slot's behaviour. FX held + SEQ REC held + a knob clears that slot.
- GLOBAL NEW FX MODE (default WINDOW): a slot is saved in the window under the pointer (e.g. a floating plugin
  editor) or the one in front, and follows that window; ABSOLUTE saves a screen point. Pads keep NEW PAD MODE.
- The faders keep sending their CCs on the FX pages.
- The helper keeps the slots in Documents\SMK37_Mouse\fxpages.ini ([Page1_K1]..[Page16_K8]); the SMK keeps which
  slots are saved, WINDOW or not, the behaviours and the page in its record (v8) and gets the helper's map on connect.

## Titles (stage 2h): names typed in the helper, kept on the SMK

- In the helper window (or the tray menu), **Edit titles...** opens two tabs. **FX pages**: pick a page (1-16), type a
  page name and a title for each of K1..K8, laid out like the SMK's 2 x 4 cards with a preview. **Pads**: a title
  for each of the 16 pads. Up to 15 characters: A-Z, 0-9, space and `- + / . #` (typing is upper case; anything else
  is not accepted). **Save and send to the SMK** keeps them in the ini files (`Name=` in each `[PadN]` /
  `[PageN_Kk]`, `[Pages] PageN=` for the page names) and sends them.
- The SMK keeps the titles in its own flash record and shows them without the helper. Sent on connect: titles typed
  while the SMK was away go exactly (an empty one clears it); otherwise only a merge (the SMK keeps titles the
  helper lacks). After link-up the SMK sends its titles back (TITLES_UP), and the helper takes those where it has
  none, so a reinstalled helper gets them back.
- An FX card with a title shows the title large, in lines of 5 (a break at a space, a word longer than 5 cut,
  3 lines at most; 1-2 lines in the medium font, 3 in the small one), and the behaviour small under it
  (SNAP UD, SNAP LR, SCRL UD, SCRL LR, or "-" when no spot is saved). The text is the page's pad colour (a dark
  one lightened).
- An FX page with a name: the header shows "FX 5" and the name one font size up (19 px), in the page's colour;
  too long, "FX 5" becomes "5", then the name is cut.
- The pad page: each pad tile shows its title small in the pad's colour (cut to fit); the header line shows the
  chosen pad's title.
- A title stays until it is typed again. Saving a spot again, changing behaviour or mode, clearing a spot and
  **Reset all saved coordinates** keep it; the reset dialog has "Also clear their titles" (off by default).
- The knob and fader config titles (the per-knob config, MIDI CTRL) keep their 8-character limit: the knob cards
  there have no room for the 3-line layout next to the value bar.
- Protocol: TITLES 0x85 (helper to SMK): [2] kind (0 FX slots, 1 pads, 2 FX pages) | 0x80 exactly, [3] first,
  [4] n 1..3, 16 B each from [5]. TITLES_UP 0x31 (SMK to helper): the same layout.
- Flash: their own 4 KB record (magic "MAT1", version 1, CRC), two sectors taking turns at 0xF0000..0xF1FFF,
  written 1 s after the last change and only when something changed.

## The helper's editor (stage 2i): Stream Deck style, both ways

- Tray menu or the helper window: **Open editor...** The left side draws the SMK's controls as keys. **FX PAGES**: the
  page's K1..K8 (as the SMK's 2 x 4 cards) and the 16 pads (the pages; click one). **MOUSE PADS**: the 16 pads; the
  Mouse Mode knobs and fader 4 are listed (fixed jobs). Each key shows what is saved, always: a picture around the
  spot (taken when it is saved, `Documents\SMK37_Mouse\thumbs\`), the title in the page's / pad's colour, the
  behaviour, W for WINDOW, the coordinate. Empty keys are dashed.
- Select a key: it is framed here and on the SMK (an FX slot: the SMK shows its page). Use a control on the SMK (turn
  an FX knob, save with FX held, pick a page with a pad, press a mouse pad): the editor selects it.
- The editor follows the SMK's page: whatever page the SMK shows (MIDI CTRL), the editor opens the same tab, with the
  same knob / fader bank, FX page or PATCH page (KNOBS, FADERS, a control's CONFIG: KNOBS + FADERS; GLOBAL; MOUSE and
  its pads: MOUSE PADS; FX: FX PAGES; KEYS: KEYBED; PATCH: PATCH). It also jumps there when the editor opens.
- **Ctrl + left-click** anywhere outside the editor saves the spot for the selected key (WINDOW: the window under the
  pointer); that click does not reach the program under it. A yellow tip follows the pointer while Ctrl is held.
  Esc deselects; Delete clears the spot (the title stays).
- The inspector: title (15), page name, behaviour / action, mode, X / Y (ABSOLUTE) or DX / DY (WINDOW) typed or
  nudged (arrows; Shift: 10 px), the window (program / title / class, typed or **Pick window** + Ctrl+click), whether
  it is open now, **TEST** (the pointer to the spot, no click), Clear spot.
- The actions library: every action ARBI MIDI has. Drag a knob behaviour (DRAG SNAP / SCROLL) onto an FX knob, a pad
  action (HOVER / CLICK / RIGHT / DOUBLE) onto a mouse pad; anything else says why not (the MIDI CTRL knob and fader
  pages come to the editor later). Drag a key onto another: moved (swapped); Ctrl-drag: copied (title and picture too).
- Spots (Ctrl+click, typed, nudged, a window picked, moved, cleared) are kept and sent at once. Titles, behaviours,
  modes and page names wait for **Save and send to SMK** (a dot marks them; **Auto-send** sends each at once).
- Protocol: SELECT 0x88 (kind 0 FX slot, 1 pad, 2 FX page, 255 none, 254 the editor closed), FX_BEHS 0x86 (32 B, 2 bits
  per slot), PAD_ACTS 0x87 (16 action bytes) helper to SMK; SELECT_UP 0x32 (only while the editor is open) and
  FX_BEHS_UP 0x33 (after link-up; the helper ignores it when it has just sent its own) SMK to helper.
- The installer turns Start with Windows on (-NoStartup: off), writes the shortcuts (and a pinned taskbar one) with a
  fresh icon file, and clears Explorer's icon cache. The helper marks its tray icon as always shown (Windows 11) and
  writes `Documents\SMK37_Mouse\helper.log` (start, exit, link, errors; a crash also shows a message).

### Stage 2j: KNOBS + FADERS and GLOBAL in the editor

- **KNOBS + FADERS** tab: a knob bank (A-D, 8 knobs as the SMK's 2 x 4) and a fader bank (A-D, 4 faders). Each key: the
  title (or "CC20") in its column's colour, what it sends (ABSOLUTE / RELATIVE format / CW-CCW CCs), the step. The
  inspector: title (8: A-Z 0-9 space), mode, CC, relative format, step, CW / CCW CC + value; a fader: CC, title.
  Select one: the SMK shows its bank and page and frames it; turn a knob / move a fader on the SMK (MIDI CTRL): the
  editor selects it. Library: CC ABSOLUTE (knobs, faders), RELATIVE SB / BIN / 2C, CW / CCW, STEP DYNAMIC / FIXED onto a
  knob; knob onto knob swaps (Ctrl: copies). PROGRAM CHANGE / NOTE, keys, text, multi-actions: listed, not yet.
- **GLOBAL** tab: per bank MODE / FORMAT / STEP for all 8 knobs (MIXED while they differ), Mouse Mode pointer speed,
  button release, scroll speed, invert Y, new pad / FX save mode.
- These live on the SMK: the helper reads them (CTRL_GET 0x8B at link-up: CTRL_UP 0x34 x 16, GLOBAL_UP 0x35), keeps the
  last seen in `Documents\SMK37_Mouse\midi.ini`, sends edits with Save and send (CTRL 0x89, 3 controls per report;
  GLOBAL 0x8A). The SMK checks each (a title wider than its card, a value out of range: kept as it was) and sends back
  what it has; the editor says which it kept. Changes made on the SMK go up within 50 ms. SELECT / SELECT_UP kind 3
  (knob, bank * 8 + knob) and 4 (fader, bank * 4 + fader).

### Stage 2k: the scale-aware keybed and the velocity curves (MIDI CTRL)

- **Scale**: ROOT (C..B) and SCALE (CHROMATIC = off, MAJOR, NATURAL / HARMONIC / MELODIC MINOR, DORIAN, PHRYGIAN, LYDIAN,
  MIXOLYDIAN, LOCRIAN, MAJ / MIN PENTA, BLUES, WHOLE TONE; the FM-1's SCL tables). **MODE**: SNAP (an off-scale key plays
  the nearest scale note, the lower on a tie), MAP (the keys play the scale's degrees one after the other: all 37 in the
  scale), MUTE (off-scale keys silent). Keybed CHANNEL, TRANSPOSE -24..+24, OCT- / OCT+ as before. A note outside 0..127
  plays nothing. A key's note off is always the note it started (a scale / channel changed while held: the same note).
- **Per key** (editor): SCALE (as above), NOTE (its own, whatever the octave), CC (the velocity or 127, 0 at the release:
  MIDI Remote buttons), OFF. The per-key slot leaves room for KEY / MULTI actions later.
- **Velocity curves** (keys; pads too): LINEAR, SOFT, HARD, FIXED (a value), CUSTOM (4 points at the inputs 1 43 85 127, a
  smooth curve through them: the MPE fork's keybed curve maths, copied to `am_keys.c`).
- **SMK**: the header shows "C MAJ SNAP" for "ARBI MIDI" while a scale is on; the keyboard strip greys off-scale keys and
  marks the root (blue); chord names from the notes sent. GLOBAL page rows KEY ROOT, KEY SCALE, KEY MODE, KEY CURVE,
  PAD CURVE; on a curve row SEQ REC opens the curve view (K1-K4 the points, K5 the preset, K6 FIXED; the last velocity as
  a dot; SEQ REC / GLOBE back).
- **Editor KEYBED tab**: root / scale / mode / channel / transpose, the 37 keys (what each plays at OCT 0, grey off-scale,
  root bar, purple overrides, orange while the SMK plays them), the key picked's override, the KEYS / PADS curve with
  draggable points and the live velocity dot. Kept in `Documents\SMK37_Mouse\keybed.ini`.
- Settings record **v9** (the keybed: 128 bytes of the reserved space); a v8..v4 record is migrated (the keybed at its
  defaults: CHROMATIC SNAP, ch 1, LINEAR).
- Link: CTRL_GET bit 2; KEYBED 0x8C / KEYBED_UP 0x36 (part 0 the settings, all or nothing; 1 / 2 keys 1-19 / 20-37,
  per key); KEYS_UP 0x37 (the keys sounding, the last velocity in / out).

### Stage 2l: DAW feedback (MIDI CTRL)

What the DAW sends to the SMK's MIDI port now drives it (GLOBAL row **DAW FEEDBACK**: ON / PALETTE / OFF; saved):
- **Pads**: a note (or CC) on channel 10 with a pad's note (36.. the bottom row, 44.. the top) sets its LED: 0 off,
  1-63 dim, 64-127 bright, in the pad's colour; PALETTE: the value picks one of 16 colours (by eighths: 1-7 a faint white,
  8 red .. 120 white). A pad held still shows bright orange; let go, the DAW's state again.
- **Knobs** (ABSOLUTE) and **faders** take the value of a CC on channel 1 with their CC number (every bank): a knob goes
  on from there; a fader of the bank shown is picked up again (soft takeover) unless it already stands there.
- **Our own messages coming back** (a MIDI thru, the DAW's echo) are not feedback: what the SMK sent in the last 250 ms
  (32 kept; a note's on and off) is ignored, SFX MIDI Bridge's `local-echo.ts` rule. Per-key CCs have no LED: nothing.
- **Editor**: GLOBAL tab DAW FEEDBACK; the KNOBS + FADERS cards show the values the SMK has (played or set by the DAW).
- Link: GLOBAL / GLOBAL_UP byte [8] the mode; VALUES_UP 0x38 (32 knob values, 16 fader values; CTRL_GET bit 0, then
  on a change). The settings record stays v9 (the mode in its reserved space, 0 = ON).
- The MCU / HUI work follows SFX MIDI Bridge (Arbi's own code, GPL-3.0 here):
  `docs/arbi-midi/smb-handshake-feedback.md` has its handshake / ping / feedback bytes.

### Stages 2m / 2n: 3 USB MIDI ports, PAD PORT, DAW MODE (MCU / HUI)

**Ports.** The SMK is now one USB MIDI device with 3 ports each way (bcdDevice 03.01, so Windows sees a new device;
a DAW may need its ports ticked again once):

| USB port (in and out) | What goes out | What comes in | Helper's virtual ports (Port Manager, later) |
| --- | --- | --- | --- |
| ARBI MIDI | knobs, faders, pads (PAD PORT = ARBI MIDI), program change | DAW feedback (pads, knobs, faders) | ArbiMidi_OUT / ArbiMidi_IN |
| ARBI KEYS | keybed notes, per-key CCs, wheels, pedal (pads if PAD PORT = ARBI KEYS) | pad LEDs when the pads are here | ArbiKeys_OUT / ArbiKeys_IN |
| ARBI MACKIE | MCU / HUI (DAW MODE only) | MCU / HUI from the DAW | Mackie2Daw / Daw2Mackie |

- GLOBAL row **PAD PORT**: ARBI MIDI (default) / ARBI KEYS; saved. Notes held end on the port they started on.
- Only DAW MODE answers on ARBI MACKIE; one protocol at a time (MCU or HUI).

**DAW MODE (stage 2n, Arbi's layout).** Everything goes over MCU (or HUI) on ARBI MACKIE; the DAW is authoritative
(what it sends back overwrites what the SMK shows). GLOBE + KNOB BANK cycles the personalities; GLOBE + FADER BANK
switches MCU <-> HUI (saved). MIDI CTRL is unchanged.

| SMK | DAW MODE | MCU bytes | HUI bytes |
| --- | --- | --- | --- |
| FADER BANK / KNOB BANK | next / previous page: GROUP A (tracks 1-4), GROUP B (5-8), V-POTS, NAV | (none) | (none) |
| OCTAVE- / + | BANK < > | `90 2E` / `90 2F` 7F, 00 | zone 0A ports 1 / 3 |
| < > | previous / next track selected | the neighbour strip's SELECT tapped (`90 18+s 7F`, `90 18+s 00`); at the bank's edge CHANNEL < / > (`90 30` / `90 31`) first, then the edge strip (SMB sendSelectPrevious / NextTrack); none selected: strip 1 | the same with SELECT (zone s port 1) and CHANNEL (zone 0A ports 0 / 2) |
| SEQ PLAY | PLAY, or STOP while the DAW's PLAY LED is lit | `90 5E` / `90 5D` | zone 0E port 4 / 3 |
| SEQ REC | RECORD | `90 5F` | zone 0E port 5 |
| PATCH | CYCLE (was RETURN TO ZERO) | `90 56 7F` / `90 56 00` (CYCLE, as SCALE) | CYCLE / LOOP (zone 0F port 3) |
| PARA / FX | REWIND / FAST FWD | `90 5B` / `90 5C` | zone 0E ports 1 / 2 |
| SEQ, SCALE, CHORD, BT, ARP, NOTE REPEAT | STOP, CYCLE, MARKER, UNDO, SAVE, CLICK | 93, 86, 84, 81, 80, 89 | 0E/3, 0F/3, 09/3, 08/3, 08/7, none |
| F1-F4 on GROUP A / B | the group's 4 track faders, soft takeover | as F1 below | as F1 below |
| F1 (V-POTS, NAV) | the selected track's fader (SELECT LED lit; none: "SEL OFF BANK") | touch `90 68+s 7F`, `E0+s`, `80 68+s 00` 250 ms on | touch zone s port 0, CC s + 20+s |
| F2 / F3 (V-POTS, NAV) | the selected track's send 1 / 2 (below) | V-Pot of the selected strip in SEND | not available |
| F4 (V-POTS, NAV) | MASTER | fader 9: `90 70 7F`, `E8`, `80 70 00` | none (HUI has no master fader) |

The faders are picked up: once the DAW has set a fader, the SMK fader sends nothing until it comes within 2 (of 127)
of it. On GROUP A / B passing it is enough, and a grey arrow shows where a waiting fader stands.

| Page | K1..K8 | Upper pads 1-8 | Lower pads 1-8 |
| --- | --- | --- | --- |
| GROUP A / B | K1-K4 the group's track faders, relative from the DAW's value (`E0+s`; touch at the first detent, released 300 ms after the last); K5-K8 its V-Pots (pan while the DAW's assign is PAN) | 1-4 MUTE, 5-8 REC ARM | 9-12 SOLO, 13-16 SELECT |
| V-POTS | V-Pots 1-8 (MCU `B0 10+n`, HUI `B0 40+n`), rings on screen | V-POT SELECT 1-8 (the V-Pot's push: `90 20+s`; HUI zone s port 5) | ASSIGN: TRACK SEND PAN EQ PLUG-IN INSTRUMENT FLIP GLOBAL (MCU 40 41 42 44 43 45 50 51); HUI: INPUT, SEND A, PAN, SEND B, SEND C, OUTPUT, SEND D, SEND E (zone 0B) |
| NAV | K1 JOG (MCU `B0 3C`, HUI `B0 0D`; accelerated; scrubs when SCRUB is on), K2 ZOOM < >, K3 ZOOM up / down, K4 TRACK (as < >), K5 MARKER < >, K6 NUDGE < >, K7 BANK, K8 CHANNEL | ZOOM SCRUB MARKER CYCLE CLICK DROP REPLACE SAVE | F1-F8 (MCU 54-61, HUI zone 1B) |

- NAV's mode knobs (K2 K3 K5 K6): the mode key (ZOOM 100, MARKER 84, NUDGE 85) is tapped on only if its LED is off,
  then one cursor tap per detent (96-99), then tapped off again. HUI: ZOOM is the cursor MODE key (zone 0D port 2);
  MARKER and NUDGE steps, CLICK, REPLACE, FLIP have no HUI key; DROP is QUICKPUNCH there. The HUI jog byte (`B0 0D`,
  CW 01-3F, CCW 41-7F) is from the HUI spec (SMB has no HUI jog bytes): check it in Pro Tools.
- **F2 / F3 sends (MCU only)**: the first move notes which V-Pot assign is lit, taps SEND if it is not (the V-Pots then
  drive send slot 1; F3 taps SEND once more for slot 2), sends the fader's movement as V-Pot ticks on the selected strip,
  and 500 ms after the last move taps the assign that was lit before. Limits: relative only (no absolute send level
  comes back, the strip's ring shows it while SEND is up); the slot step on a second SEND press is how Cubase and Logic
  behave, to check on each DAW; the V-Pot assign changes on the DAW for that half second.
- **Screen**: the top line shows the link, the page and the position (NAV: BEATS or SMPTE); a message takes the link's
  place for a moment (no footer in DAW MODE). GROUP A / B show 4 channel strips (the header's A / B: which): scribble rows
  0 and 1 large (HUI: its 4 characters and the track number), pan, M / S / R, the fader's arrow (amber while touched) on
  the meter, the selected track framed in white. V-POTS shows 8 cards, 2 rows of 4: the
  scribble rows and the ring as a bar in the DAW's ring mode (the line where it stands; pan filled from the middle, a
  level from the left, a spread both ways) with <L / <C> / R>, LEVEL or WIDTH under it, the selected track framed in white, and the 8 assignment buttons (pads
  9-16) under them, lit by the DAW. NAV
  shows the position in large segment digits and a timeline: the playhead fixed in the middle and the ruler moving under it (bars and
  beats in 4/4, or seconds when the MCU SMPTE LED is lit; MCU / HUI send no markers or song length, so the ruler is
  relative to the current position only), the jog / scrub direction and speed, large SCRUB /
  ZOOM / CYCLE lights and the knob names in 2 rows of 4 under it.
- **Transport card** (the bottom 48 lines, every page): PATCH CYCLE (a loop icon, lit by the DAW's CYCLE LED), PARA REWIND, FX FAST FWD, SEQ PLAY STOP / PLAY, SEQ REC
  RECORD, lit by the DAW's LEDs (RTZ blue, REWIND / FAST FWD yellow, PLAY green, REC red; blinking when the DAW sends velocity 01),
  white for 150 ms on a press, each with its SMK button name. CYCLE did not fit beside the names: its state is on NAV
  and the SCALE button's LED. The SMK's button LEDs follow the same DAW LEDs.
- What moved from 2m: the pad-row / fader text is the line above the transport card (NAV).
- **Handshake (MCU)**: 100 ms after DAW MODE starts, a Host Connection Query on ids 10, 11, 14, 15 (serial `ARBISMK`,
  challenge 00 00 00 00). A Device Query (`F0 00 00 66 id 00 F7`) is answered once per id per 500 ms; a Host
  Connection Reply (02) gets the Confirm (03) and Go Online (0F). Id 05 is HUI's, not answered.
- **HUI ping**: `90 00 00` or `80 00 xx` -> `90 00 7F`. No ping for 3 s: offline, the LEDs cleared.
- **Feedback**: LEDs on the pads and on the SMK's button LEDs (PLAY, REC, STOP, ...), V-Pot rings, the DAW's fader
  positions, meters (exactly as the DAW sends them, up or down, drawn on the next frame (15 ms): only the bars that
  change, ~1 ms a strip's against ~54 ms for the page; none sent for 2 s: falling, so that none sticks; Live's
  MackieControl sends a level only when it changes, 10 / s), overload, the scribble strips (MCU
  2 x 7 characters, HUI 4), timecode (dots or 2/4/6 separators) and the 2-character assignment, the HUI time.
- All bytes follow SFX MIDI Bridge (`docs/arbi-midi/smb-handshake-feedback.md`); test section 32 replays them and
  every mapping above, MCU and HUI.
- The settings record stays v9: PAD PORT and the MCU / HUI choice are in its reserved space.

### Stage 2o: the play buttons ARP, NOTE REPEAT, SCALE, CHORD (MIDI CTRL)

In MIDI CTRL the four buttons above the pads each turn one thing on or off with a tap (the button's LED shows it) and
open its page when held 500 ms. On a page, a tap of the same button or GLOBE goes back; another button held switches
page; KNOB / FADER BANK leave. DAW MODE keeps its own meaning for these buttons.

- **ARP**: K1 pattern (UP, DOWN, UP DOWN, RANDOM, AS PLAYED), K2 rate (1/4..1/32, triplets), K3 gate %, K4 octaves 1-4,
  K5 latch, K6 BPM. The arp follows the DAW's USB MIDI clock (START restarts the pattern), else its own BPM.
- **NOTE REPEAT**: K1 rate, K2 gate %, K3 BPM. Held keys, chords and pads play again at the rate; on a pad the pad's
  pressure is the velocity of the repeats. With the arp on too, the arp wins and repeat waits ("(RPT)").
- **SCALE**: tap = CHROMATIC <-> the last scale. Page: K1 root, K2 scale, K3 SNAP / MAP / MUTE, K4 transpose, K5 key
  curve, K6 pad curve, K7 keybed channel; SEQ REC opens the curve view (< > keys / pads).
- **CHORD**: each key plays a chord on its note. Page: K1 type (DIATONIC = the scale's own), K2 feel, K3 inversion,
  K4 voicing, K5 strum ms. With CHORD on, pads 9-16 latch the type (MAJ MIN DIM AUG SUS2 SUS4 7 MAJ7; the same
  again = DIATONIC; MIN held = MIN7) and pads 1-8 the feel (BLOCK, STRUM UP / DOWN, UP SLOW, UP/DN ALT, HARP,
  HUMANIZE LIGHT / HEAVY). The pad LEDs show what is latched.
- The header shows the chips that are on, e.g. "D DOR C BLOCK ARP 1/16" (shortened to fit).
- Every note started is ended exactly once (a key's chord, the arp note, a repeat whose gate already ended it),
  whatever is switched meanwhile; the host test checks this for every combination it plays.
- Record v10 (am_kx_t, 16 B; v4..v9 records migrate with everything off). The helper's KEYBED tab has CHORD, ARP and
  NOTE REPEAT rows (KEYBED part 3, 15 bytes, both ways); SCALE is the keybed's scale.
- Swing is not in this stage.

## Stage 2q: ports and channels

- Every MIDI CTRL source has its own USB port: KEYS (the keybed, its chords, arp, repeat and per-key CCs), BEND, MOD WHEEL,
  PEDAL, KNOBS, FADERS, PADS. Each is ARBI MIDI, ARBI KEYS or BOTH; the default is BOTH (sent on ARBI MIDI, then on
  ARBI KEYS). ARBI MACKIE stays DAW MODE's only.
- Channels: the keybed (KEY CH, as before), the bend, mod wheel, pedal and pads (default 10) on GLOBAL; each knob and
  fader on its config page (a CHANNEL row before TITLE) and in the helper's inspector.
- Feedback is taken from either port. The pads match their channel and port; a knob or fader matches its CC and
  channel. The echo rule is unchanged.
- GLOBAL gains 11 rows (36): 7 PORT rows, then KEYS CH, BEND CH, MODW CH, PEDAL CH, PADS CH. A change ends the notes held
  on the port and channel they started on.
- Record v11: `sport[8]` and `sch[4]` from the reserved bytes; `knob_ch` / `fader_ch` now used. A v10..v4 record migrates
  to BOTH and channel 1 (pads 10; ARBI KEYS kept where PAD PORT had it). `padport` is still written for older readers.
- Editor protocol: the step byte of CTRL / CTRL_UP carries the channel in bits 4..7. GLOBAL / GLOBAL_UP gain [7] = 1,
  then the 7 ports and 4 channels; an older helper's GLOBAL ([7] 0) leaves them as they are.

## Stage 2p: PATCH pages (`am_patch.c`)

- MIDI CTRL gains 16 PATCH pages, each with 16 pads and 8 knobs. The keys, wheels and faders still play on them.
- The PATCH button:
  - Tapped on the knob, fader, Mouse Mode, FX or KEYS pages: opens the PATCH page shown last.
  - Tapped on a PATCH page: goes to the next page that has something on it.
  - Held: the pads show the page map (the current page white, pages with something in their colour).
  - Held + a pad: opens that page. Held + < >: the page before or after.
- On a PATCH page: < > go to the page before or after; KNOB BANK and FADER BANK go back to those pages; PARA goes
  back to the knob side last shown (the knob grid, the faders or Mouse Mode); FX opens the FX pages (FX tapped there:
  back to this PATCH page).
- What a pad can do:
  - MIDI CC (pressed and let-go values) or MIDI NOTE, each with a port, a channel and an optional TOGGLE.
  - MOUSE MOVE to a point.
  - CLICK, RIGHT CLICK or MIDDLE CLICK, either where the pointer is or at a set point. The button stays down while
    the pad is held, so a drag works.
  - SHORTCUT: the keys stay down while the pad is held.
  - KEY STRING: typed with the US layout, optionally with ENTER pressed at the end. Typed as a hand would: each
    character (and each shortcut tap of a multi-action) waits 20 ms before the next step (`AM_PP_TYPE_MS`), so no
    letter is lost.
  - OPEN APP: the helper opens it.
  - MULTI-ACTION: a list of steps, on the pad's PORT. A step is a shortcut tap, keys down, all keys up, typed text
    (optionally ENTER after it), a delay, a CC, a note, a click (click, down or up), a pointer move, the wheel, an
    app or a SysEx.
  - SYSEX (AM_PK_SYSEX): a SysEx message typed in hex (F0 / F7 added when missing, 48 bytes at most) sent on the
    pad's port (ARBI MIDI, ARBI KEYS or both). Kept as `AM_SO_SX` steps, two bytes each; the run sends it at its F7.
  - Window points: a point (MOVE, CLICK at a point, a drag's start or target, a MOVE step) picked in WINDOW mode is
    kept by the helper as the window (program, title, class) and the offset from its top-left. The SMK's sequence
    has a SPOT step (`AM_SO_SPOT`): it asks the helper where that spot is now (`AM_VH_PP_SPOT_UP`), waits for the
    answer (`AM_VH_PP_SPOT_AT`, 400 ms at most: "NO WINDOW ANSWER"; "WINDOW NOT FOUND"), and puts the pointer there
    (a drag's target: glided in 4 steps, the button held). A MOVE / CLICK pad with a window point runs such a sequence
    (`AM_PC_WIN`); a CLICK's button still goes up with the pad. SCREEN mode keeps a fixed point as before.
  - CLICK + DRAG (AM_PK_DRAG): a press moves the pointer to the start, holds the button (LEFT, RIGHT or MIDDLE),
    moves to the target in 4 steps and lets go there. The helper writes it as a sequence: MOVE, BTNDN, the moves,
    BTNUP (`AM_SO_BTNDN` / `AM_SO_BTNUP`: the absolute pointer's buttons where it is, so the moves after drag).
- What a knob can do: MIDI CC (0..127), MOUSE MOVE (pointer X or Y, wheel or horizontal wheel, speed 1..16),
  CW / CCW MIDI, CW / CCW HOTKEY, or a drag (an AXIS L R / UP DN, CW right / up; SPEED 1..16; a BUTTON):
  - MOUSE DRAG: the button down where the pointer is, each detent moves it (the relative mouse).
  - CLICK DRAG: the pointer to the knob's spot first (the helper says where it is now: `AM_VH_PP_SPOT_UP`, the knob's
    id | 0x80), the button down there, each detent moves it (absolute, about a pixel a step x SPEED).
  - CLICK DRAG SNAP: CLICK DRAG, and after the button goes up the pointer back on the spot.
  - The button goes up GLOBAL MOUSE RELEASE ms after the last detent; another drag knob ends the one before; leaving
    the page lets go. No spot: "K3 NOT SET"; no helper: "NO HELPER".
  - The spot: SEQ REC held + the knob turned on the SMK (the helper takes the pointer: `AM_VH_PP_KSAVE_UP`, "K3
    SAVED", once a hold), or Pick + Ctrl+click in the Deck; POSITION OF ITS SPOT WINDOW (follows the window) or
    SCREEN.
- The Deck's PATCH tab:
  - Right-click a pad or knob: Copy, Paste, Clear (Ctrl+C, Ctrl+V, Del). A pad pastes onto a pad and a knob onto
    a knob, on this page or another; everything is copied (action, title, colour, steps). ITS OWN colour becomes the
    colour it showed, so it looks the same where it lands.
  - Drag a pad onto another: the two swap; Ctrl-drag copies. The same for knobs.
  - Pick (a point, a drag's start or target, a MOVE step's point): press it, then Ctrl+click the spot anywhere
    outside the Deck (that click is not passed on). POSITION OF A CTRL+CLICK: WINDOW (the default: kept in the window
    under the pointer and found again wherever it has moved) or SCREEN (a fixed point). Typed X / Y: a screen point.
  - A knob's BIG VIEW ON THE SMK WHILE TURNED: AUTO, ENCODER or ARROWS. (Kept in the record; the SMK no longer shows a
    big view, so it has no effect.)
  - Every shortcut has a box under it: click it and press the combination on the PC's keyboard (CTRL, SHIFT, ALT,
    WIN + a key). Windows keeps some WIN combinations for itself; set those with the boxes above.
- The screen:
  - The header shows "PATCH n", or the page's name in its colour.
  - The 8 knobs are two short rows (K1..K4, K5..K8): a set knob shows its title, or what it does in yellow; an
    empty one "K5" in grey. A knob being turned lights in its colour.
  - Under them, the page's 16 pads as a 4 x 4 grid of rounded cards down to the footer, with their number and title
    (or what they do). Each card is the colour its LED shows (white while held or toggled on; the page map, with the
    pages' names, while PATCH is held); an empty pad is outlined, and the pad last pressed is framed white.
  - A knob turned updates its own card only; nothing is shown over the pads.
  - PATCH held + OCT+: the knobs big. The header stays; under it the 2 x 4 knob cards of the main page (the metal
    knob, its title or K1..K8, a CC's value and CC number, or what the knob does with an endless needle), and the
    page's 16 pads small under them in two rows of 8 (pad 1 top left, pad 9 below it) to the bottom of the screen,
    in their LED colours: no strip, no footer. < > still step the pages. PATCH held + OCT-: the
    page with its pads again. From another page, either combination opens PATCH that way. OCT+ / OCT- alone still
    set the octave.
  - The footer shows the last pad used (for 3 s), or the help while PATCH is held (the pads take the strip's room).
  - The pads light in their colour when set, white while held or toggled on, and stay dark when empty.
- USB: the HID interface gains two reports.
  - ID 3 is a keyboard (8 modifier bits and 6 keys).
  - ID 4 is an absolute pointer (3 buttons, X and Y 0..32767 on the main screen).
  - The descriptor is 183 B. EP2 still sends at most 8 B.
- Storage: the SMK map's two free windows, both checked at compile time (`arbi_midi.c`).
  - 0xED000..0xEFFFF: three sectors taking turns for the PAGES record (16 pages × 248 B) and the POOL record
    (64 sequences × 16 steps × 3 B). Each has a header and a CRC-32. A save goes to the sector that holds neither
    live record and is read back before it counts, so a power cut during a save leaves the old record.
  - 0xFE000..0xFEFFF: the 8-character slot titles (16 × 24). This is a single sector: a power cut during that write
    loses them (tested). The helper keeps the master copy and sends them again when the SMK's CRC (`PP_INFO_UP`)
    differs.
  - Page names are kept in the titles record (kind 3).
  - Saves happen 1 s after the last change.
- Editor protocol (`am_hid.h`): PP_PADS, PP_KNOBS, PP_SEQ, PP_STITLES and PP_GET go to the SMK. PP_PADS_UP, PP_KNOBS_UP,
  PP_SEQ_UP, PP_STITLES_UP, PP_INFO_UP and PP_RUN come back. SELECT_UP has three new kinds: 5 (a PATCH pad), 6 (a knob)
  and 7 (a page). A set the SMK refuses is echoed back unchanged.
- Helper: a PATCH PAGES tab, built from `PatchPages.cs` (the model and the link) and `PatchEditor.cs` (the tab).
  - The pages are listed on the left and the 8 knobs and 16 pads in the middle; the inspector is on the right. It
    holds the title (8 characters), the colour, the action and its fields, a 3-second point picker, and the step list
    for multi-actions.
  - `Documents\SMK37_Mouse\patch.ini` is the master copy. At link-up the SMK's pages are read, and only what differs
    is sent. A PC with no patch.ini adopts the SMK's pages.

## Stage 2r: what a knob's card shows (SHOW)

Each MIDI CTRL knob has a **SHOW** setting (the knob config page's last row, SEQ REC + < > on a knob; or the Deck's
KNOBS + FADERS inspector, "SHOW ON THE SMK"):

| SHOW | The SMK's card |
| --- | --- |
| FULL (default) | as before: the dial, value, format / the CW and CCW lines |
| TITLE | the title alone (or "CC20" without one), in the knob's colour; the card lights while it is turned |
| KNOB (CW / CCW knobs only) | one endless knob whose needle steps each way, "CW" / "CCW" a moment after a turn, instead of the two lines |

- What it sends is unchanged. KNOB on a knob that is not CW / CCW is kept as FULL.
- Link: CTRL byte [3] bits 1..2 (bit 0 STEP, bits 4..7 the channel); GLOBAL_UP byte [7] = 2 says the SMK has SHOW
  (the Deck greys the field out for an older SMK: "flash stage 2r").
- Settings record **v12** (`kdisp[4][8]`); a v11 record is read with every card FULL. Tests: 1043 checks.

## Stage 2s: DAW MODE's sustain pedal (DAW PEDAL)

Two GLOBAL rows (last on the SMK's GLOBAL page; in the Deck: GLOBAL > SMK SETTINGS):

- **DAW PEDAL**: OFF (CC 64), **PLAY/STOP** (default), PLAY, STOP, RECORD, CYCLE, MARKER, CLICK, UNDO, SAVE, DROP.
- **DAW PEDAL MODE**: **TAP** (default; each press does it; PLAY/STOP stops while the DAW's PLAY LED is lit) or
  MOMENTARY (down does it, up does it again: CYCLE / CLICK on while held; PLAY/STOP plays while held, stops on release).

Only DAW MODE (ARBI MACKIE, MCU or HUI) uses it; MIDI CTRL and the other modes send CC 64 as before. A pedal held as
CC 64 when the setting changes still sends its CC 64 release.

- Link: GLOBAL_UP [7] = 3, [19] the function, [20] the mode (21 bytes; 19 before). GLOBAL takes them when [9] >= 3; a
  2q / 2r editor ([9] 1) leaves them alone.
- Settings record v12 (two bytes from the reserved area); a v11 record reads PLAY/STOP, TAP. Tests: 1067 checks.
- (Deck fix with this stage: a GLOBAL_UP with [7] 2 or 3 no longer drops the ports and channels.)

## v13: the stock shortcuts, KEYS CH FROM, OMNI, SPLIT, the mode takeover (MIDI CTRL)

The SMK-37 stock firmware's shortcuts: a key pressed while GLOBE, ARP or SCALE is held sets something instead of
playing. Keys are named by their printed note at OCT 0 (key 1 = 48 .. key 37 = 84; the octave, transpose and scale do
not move them). The button's release then does nothing else (no GLOBAL page, no on / off, no page); another key while
it is held does nothing; a key already sounding before the button ends as usual.

| Held | Keys | Sets |
| --- | --- | --- |
| GLOBE | 48-63 | the keys' MIDI channel 1-16 (KEYS CH FROM SMK; HOST: refused, "CHANNEL SET BY HOST") |
| GLOBE | 64-71 | SYNC PRESET 1-8: ARBI MIDI has no presets yet, the screen says so |
| GLOBE | 72 / 73-78 | OMNI OFF / OMNI 1-4, 5-8, 9-12, 13-16, 1-8, 9-16 (an ARBI addition) |
| GLOBE | 84 | RESET: every note ended, CC 64 0 + CC 123 on all 16 channels, both ports |
| GLOBE + CHORD | any | SPLIT at that key (it and above: the upper zone); the same key again: SINGLE > 4 CH > OFF |
| ARP | 48-54 | pattern UP, DOWN, UP DN IN (INCL: ends twice), UP DN (EXCL), RANDOM, PLAYED (ORDER), REPEAT (each note twice) |
| ARP | 55 / 56 | OCTAVES +1 (4: back to 1) / LATCH on-off |
| ARP | 57 / 58 | GATE +10 / -10 % |
| ARP | 59 | TAP: two taps 250..1500 ms apart set the tempo (240..40 BPM) |
| ARP | 60 / 61 | SWING +5 / -5 % (50..75 %: the 2nd step of each pair late; the ARP page's K7 too) |
| ARP | 62 / 63 | BPM +1 / -1 |
| ARP | 72-79 | RATE 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T |
| SCALE | 72-83 | the ROOT C..B (a scale off: turned on, the one it had) |

- **KEYS CH FROM** (GLOBAL page, last row; the Deck's KEYBED tab "CHANNEL FROM"): **SMK** (default: GLOBE + keys on
  the fly, the SCALE page's K7, the GLOBAL KEYS CH row, the Deck) or **HOST** (the Deck alone; the SMK's own ways are
  refused, K7 dim). Changing the channel ends the notes held on the channel they started on.
- **OMNI** (for layering sounds): the keys (and the arp, chords, repeat), the sustain pedal, the mod wheel and pitch
  bend play on every channel of the group at once (the pedal's release goes where its press went).
  Faders 1-4 send CC 7 VOLUME on 4 of its channels; in OMNI 1-8 / 9-16 KNOB BANK flips the faders to the other 4
  ("FADERS 5-8"). Pad n (top row 1-8, bottom row 9-16) switches channel n on / off in the group: lit on, dim off,
  pads outside the group dark (the drum notes are off while OMNI is on). A group picked: every channel on again.
- **SPLIT**: SINGLE: lower zone ch 1, upper ch 2. 4 CH: lower zone layered on ch 1-4, upper on ch 5-8; pads 1-8, the
  faders and KNOB BANK work as in OMNI 1-8. ARP and CHORD play the lower zone only (the upper zone plays plain notes);
  SCALE, transpose, curves and NOTE REPEAT apply to both; the pedal, mod wheel and bend go to both zones (SINGLE: ch 1
  and 2; 4 CH: 1-8). OMNI and SPLIT turn each other off.
- **The mode takeover**: each of these (and OMNI's pads) fills the screen with the mode's name and its value for
  500 ms, then the page comes back whole; the footer says it too.
- Link: KEYBED / KEYBED_UP part 0 gains byte 18 = 0x80 | KEYS CH FROM, part 3 byte 16 = 0x80 | the swing (an older
  Deck's 0: left as it was; an older SMK ignores them).
- Settings record v13 (5 bytes from the reserved area: KEYS CH FROM, swing, OMNI, SPLIT, its key; OMNI's channel
  on / off pads are not saved). v12 and v11 records are read as before (v11 had been missing from the load path).
  Tests: 1301 checks.

### v13: the GLOBAL page's tabs, velocity zones, the wheels' calibration, DAW PEDAL, the PATCH pedal

- **GLOBAL tabs** (OCT- / OCT+ while the GLOBAL page is open; the header names the tab): **SETTINGS** (the rows as
  before), **MODES** (OMNI, SPLIT, SPLIT KEY, KEYS CH, KEYS CH FROM, ARP SWING, DAW PEDAL, DAW PEDAL MODE), **ZONES**
  (OMNI; then per channel of the layers: PLAYS, VEL LOW, VEL HIGH, RESCALE), **CALIBRATE** (WHEEL CAL, the raw
  readings live, BEND DEAD BAND, KEY CURVE, PAD CURVE: SEQ REC there opens the curve view, K1-K4 its 4 points).
- **ZONES** (layering): a channel of OMNI's group (or SPLIT 4 CH's 1-8) plays a note only when its velocity is in
  its window LOW..HIGH; RESCALE stretches LOW..HIGH to 1..127 there. A note-off goes only to the channels its note-on
  went to. PLAYS is the same switch as that channel's pad.
- **WHEEL CAL**: with both wheels at rest, SEQ REC (or a knob turned right) starts measuring: the bend's centre and
  the mod's rest are what they read then; move the pitch wheel fully both ways, the mod wheel fully up and back;
  SEQ REC keeps it (a wheel moved less than 20 steps: left as it was). Nothing is sent meanwhile; leaving the tab drops
  it. Turned left: AUTOMATIC again (the stock way: the centre at power-on, the range as reached). The dead band
  (1..40, 8) applies both ways.
- **DAW PEDAL** (DAW MODE): after OFF .. DROP, any of the 41 Mackie buttons (MCU names; HUI's where they differ).
  TAP: a press of it; MOMENTARY: held down while the pedal is.
- **PATCH pedal**: each PATCH page has a sustain pedal slot (the Deck: PATCH PAGES, SUSTAIN PEDAL under the pads),
  any pad action (MIDI CC / note, mouse, shortcut, key string, app, multi-action, SysEx, plugin action). On that
  page the pedal does it; a page without one (or any other page): CC 64 as before.
- Kept: OMNI, SPLIT, swing, KEYS CH FROM in the settings record (v13); the zones, the calibration and the 16 PATCH
  pedals in the titles record's spare room (0xF0000; a record written before has 0s there: the defaults), saved 1 s
  after a change.
- Link: `AM_VH_MODES` (0x97) / `AM_VH_MODES_UP` (0x44), CTRL_GET bit 3 (am_hid.h); `AM_VH_PP_PADS` / `PADS_UP` first
  16, n 1 for a page's pedal (an older Deck ignores it). The Deck: GLOBAL > MODES + ZONES and CALIBRATE (DeckModes.cs).

### Modes: the 800 ms splash; DAW MODE's ABLETON PUSH and FL STUDIO; SMK SCREEN

- **Splash**: every mode entered shows its name on the whole screen for 800 ms, then its page: MIDI CTRL, FM1 REMOTE,
  MCU (or HUI), ABLETON PUSH, FL STUDIO.
- **GLOBE + KNOB BANK**: MIDI CTRL > FM1 REMOTE > DAW MODE (MCU; HUI when the GLOBAL page's MODES tab says DAW
  PROTOCOL HUI) > MIDI CTRL.
- **GLOBE + FADER BANK**, from any mode: ABLETON PUSH; again FL STUDIO; again ABLETON PUSH. Kept: the record's
  `mkproto` (bits 0..1: 0 MCU, 1 HUI as before, 2 ABLETON PUSH, 3 FL STUDIO; bit 2 DAW PROTOCOL HUI).
- **FL STUDIO**: FL's own Mackie Control support (Options > MIDI Settings: the ARBI MACKIE input and output, controller
  type *Mackie Control Universal*); the SMK speaks MCU, as MACKIE CONTROL, under FL's name.
- **ABLETON PUSH** (`am_ableton.c`): the SMK drives the remote script `SMK_AbletonPush`
  (`SMK_AbletonPush/smk_ableton_push.py`; Live: Control Surface SMK_AbletonPush, input and output ARBI MIDI Port 2).
  Every control is a CC on channel 9, the same number both ways (the script's `CC_*`, the firmware's `AM_AC_*`).
  **KNOB BANK** the previous page, **FADER BANK** the next (round); the page's name top right:

  | Page | Knobs | Pads |
  | --- | --- | --- |
  | 1 PUSH | PAN 1-4, SCENE, BOX, TRACK, TEMPO (the pads big) | 1-4 / 9-12 the clips of two rows, 5 / 13 their scenes, 6 ARM, 7 REC, 8 / 16 rows up / down, 14 PLAY, 15 STOP (all clips); the same four on PUSH KNOBS, MIXER, STRIP; PATCH: drums |
  | 2 PUSH KNOBS | the same, the knobs big | as page 1 |
  | 3 MIXER | VOL 1-4, PAN 1-4 | 1-4 MUTE (16: ARM), 9-12 SOLO |
  | 4 PARAM | the device's 8 parameters, titled with Live's names, their values as Live shows them ("-6.0 dB", "440 Hz"; % until a text arrives); top left the device's name | 1 device on / off (CC 56, yellow) · 2 HOT SWAP (CC 57 127 on / 1 off, orange; tapped: on / off, held: on while held) · 3 (blue) Mouse Mode's knobs and screen on / off (on: blinking green; KNOB / FADER BANK or leaving the mode: off, the mouse button up) · 4-6 the device's first 3 on / off parameters, found by the script (CC 26-28, count CC 29; magenta bright on, dim off, dark none) · 7 / 8 previous / next device (CC 62 / 63) · 9-16 devices 1-8 (CC 58 = 1-8: selected, appointed, shown and focused in Live; the one picked again: its next 8 parameters) |
  | 5 STRIP | the selected track's VOL PAN SEND A SEND B, MASTER, MASTER PAN, TRACK, TEMPO | as page 1 |

  The script's texts (CC 34 = the slot, CC 35 = one ASCII character each, CC 36 = the end): slot 0 the device's name,
  1-8 the parameters' names, 9-11 the toggles' names, 12-19 the parameters' values. Names go when they change; the
  values in batches of what changed, at most 25 a second (at once for another device or bank).
  F1-F4 VOL 1-4; < > the track (GLOBE held, PARAM: the device); PARA rewind, FX forward, SEQ stop, SEQ PLAY, SEQ REC,
  BT tap tempo; GLOBE + PARA MIDI CTRL's Mouse Mode.
  **GLOBE tapped: PEDAL SETUP** (before, a GLOBE tap alone did nothing in this mode; GLOBE held with KNOB BANK, FADER
  BANK, PARA, < > works as before). The pedal's action: PLAY/STOP (the default), RECORD, SESSION RECORD, OVERDUB, STOP,
  LOOP, METRONOME, TAP TEMPO, UNDO, CAPTURE MIDI, launch the selected SCENE, the selected CLIP, or OFF (CC 64 as MIDI
  CTRL's); K1, < > or pads 1-13 pick it. MODE (K2, pad 16): TAP (each press) or HOLD (on while held, off at the release:
  play, the records, overdub, loop, metronome; the others fire on the press). Cards 3-8: Live's PLAY, RECORD, SESSION
  RECORD, OVERDUB, LOOP, METRONOME. GLOBE again, KNOB BANK or FADER BANK: closed. Saved in the settings record (`aped`;
  a record from before: PLAY/STOP, TAP), apart from DAW MODE's pedal. To the script: PLAY/STOP TAP as before (CC 74),
  the others CC 37 = action + 1 (TAP), + 33 down / + 65 up (HOLD); Live's states back on CC 38 (bits).
  **PARAM's knobs: Live's own banks, and LEARN.** Ableton's devices show Live's parameter banks (the ones Push uses,
  "Best of" first; the bank's name shows in the header a moment after KNOB BANK); racks their macros, plug-ins their
  Configure order. **SEQ REC held on PARAM: LEARN** (tapped: RECORD, at its release). Click a control of the device in
  Live (its name in the header; NOT THIS DEVICE for another's), then turn K1-K8 or press pad 4-6: that knob / pad is it
  from now on (a pad: on / off, or bottom / top). OCT- held + a knob / pad: back to Live's own; OCT+: all of the
  device's back. Learned knobs carry a cyan dot, pads a `*`. The script keeps them per device type (and per bank) in
  Documents\SMK37_Mouse\ableton_learn.json (the day's first change keeps the file before as ableton_learn.DATE.json).
  CC 39 (SMK -> Live): 127 / 0 LEARN on / off, 1-8 knob, 9-11 pad, + 32 cleared, 64 all cleared; CC 18 / 19 back: the
  learned ones; texts 20 (the control clicked) and 21 (the bank's name).
  **PARAM's pad 3 (its Mouse Mode): K7 the scroll wheel (up / down), K8 the AI KNOB** (from the css_sideshowfx script):
  it turns the control clicked last in Live, any (a device's, the mixer's, a plug-in's), 1/127 of its range a step (a
  choice: one item), so it never jumps. Its card: AI KNOB and the control's name; turned: the name over its value.
  CC 9 (SMK -> Live): 64 + the turn; texts 22 (the name) and 23 (the value) back. Live tells a script the control
  clicked, not the one under the pointer: click it once (as with css_sideshowfx's).
  **PARAM's halves A / B: OCT- PARAM A, OCT+ PARAM B** (the keys' octave on the other pages): A the pair of banks'
  first 8 parameters, B its next 8 (Live's banks: B is bank 2, 4, ..; racks MACROS 9-16; plug-ins PARAMS 9-16; a
  device with 8: B empty, "--", learnable). Top right "PARAM A" / "PARAM B"; the bank's name a moment. More than 16:
  the device's pad (9-16) again, the next pair (A); after the last, the first. CC 65 (SMK -> Live): 1 A, 127 B; CC 103
  back: the bank, from 1. SEQ REC held + OCT- / OCT+: LEARN's clear, as before.
  **MIXER's level meters:** exactly as Live's, no smoothing, left and right as Push's own display shows them (two
  bars, green to 0 dB, red over it): the script sends them from Live's meter listeners as they change (40 / s at most
  per track; script v7; CC 76-79 the left on channel 9, the right on channel 10), the SMK draws those bars alone on
  the next frame (~1.2 ms). **STRIP's meter** (script v8): the selected track's left and right in the header, the same
  look, from CC 108 (left channel 9, right channel 10), drawn alone. The keys and wheels play as in DAW MODE.
- **DAW MODE's VU METER page** (MCU, HUI; the last page: KNOB BANK from TRACKS 1-4, FADER BANK from VIEWS): analog
  VU meters, a cream face (-20..+3 VU, red over 0), the needle with its shadow and pivot, a PEAK LED. **1 CH**: one
  meter, the track's number and name; K1-K8 turn strips 1-8's V-Pots and the meter shows the knob's track (a track
  selected after: that one; < > select, the meter follows). **4 CH GROUP A / B**: a 2 x 2 grid, K1-K4 the faders, K5-K8
  pan, as TRACKS. The pads and faders as TRACKS (the group shown, 1 CH: its track's). **OCT- / OCT+** alone: BANK < >
  (sent on release); **both tapped together** (let go within 1 s): 1 CH -> 4 CH A -> 4 CH B -> 1 CH, no BANK; held
  longer: nothing (5 s: UBOOT, as everywhere, untouched). **GLOBE tapped: CALIBRATE** (GLOBE again: back): K1 REF LEVEL
  (-24..-12 dBFS = 0 VU, default -18), K2 BALLISTICS (VU 300 ms, FAST 15 ms, PEAK), K3 NEEDLE TRIM (+-3 dB in 0.5),
  K4 PEAK LED (-12..0 dBFS, default -2); kept with the titles (am_store.c am_xt_t, 0 = the defaults: no version bump).
  MCU / HUI send 13 meter steps (0..12: -60, -50, -40, -30, -20, -14, -10, -8, -6, -4, -2, 0 dBFS), so the needle
  glides between those; it moves only where it swept (1 CH ~3 000 px a frame, 4 CH ~1 800 a meter).
- **LIVE meters in MCU / HUI** (script v9): with SMK_AbletonPush running in Live next to its Mackie script, the SMK asks
  it each second (SysEx F0 7D 'S' 'M' 'K' 01 <bank's first track> F7 on ARBI KEYS: no track records it) and the script
  sends the bank's 8 tracks' levels from Live's meter listeners (left channel 11, right channel 12, CC 0-7, 40 / s at
  most, Live's scale). The strip meters, SELECTED and the VU METER page show those (to the dB, not 13 steps), with a
  blue **LIVE** mark in the top line ("LIVE METER" on the VU face); none for 1 s: the DAW's own meters again. Which
  tracks the bank shows: counted from BANK / CHANNEL pressed on the SMK, and set right whenever a strip is selected (the
  script's selected track minus that strip, held 150 ms); visible tracks then returns, as Live's Mackie script counts.
- **SMK SCREEN** (the Deck's window, live): `FIRMWARE_SCREEN_INTEGRATION.md`.

### The Deck's FX PAGES tab

Arbi chose the earlier pad style for FX PAGES (8 knob keys on top, the 16 FX pages as coloured pads under them); the
other tabs keep the SMK CTRL Deck layout.

## Stage 3: FM1 REMOTE, the SMK side

| SMK | FM-1 (PANEL, cmd 84) |
| --- | --- |
| K1 | MASTER: op 4 c 0, the detents (+64) |
| K2 / K3 / K4 | SELECT / ALGORITHM / PRESETS detents (op 3 e0..e2) |
| K5..K8 | KNOB 1..4 (op 3 e3..e6); their cards are the FM-1's face (op 7) |
| F1..F4 | track 1..4 volume, 0..127 (op 4 c 1..4) |
| < > | SELECT one step back / on |
| the 16 pads | the FM-1's 16 white keys F3..G5 (lower row 1..8, upper 9..16: the sequencer's steps); lit / dim as the FM-1 lights those keys, orange while held |
| FADER BANK | KEYS: MIDI (notes, as before) / KEYS: PANEL (the keybed presses the FM-1's keys F3..G5; the LED lit). The keys held are let go when it changes |
| the printed buttons | the FM-1's labels (as before); their LEDs show the FM-1's (SEQ PLAY: PLAY or its green) |

- op 3's k0..k3 carry the keys held (bit n = key n, F3 = 0 .. G5 = 26); op 4 is new: `F0 7D 46 4C 54 04 c v F7`.
- The FM-1 answers PANEL on its USB device port today; the SMK plugged into the FM-1's USB host needs the FM-1
  side (stage 4: SysEx through the host port both ways, op 4).
- Leaving FM1 REMOTE or losing the link lets go of the buttons and keys and darkens the FM-1's LEDs.
- (Fixed with this stage: in DAW MODE, the octave / play-button LED code no longer switched off the DAW's LEDs on
  ARP, NOTE REPEAT, SCALE, CHORD, SEQ REC, FX and PATCH.) Tests: 1087 checks.

## V2: the plugin action transport (`am_v2.c`, work in progress)

The generic plugin action transport of `architecture.md` (5, 8), on the helper link. Nothing of V1 changes.

- Every V2 message is one report with its own command, `AM_VH_V2` (0x50, both ways): `[0x50][seq][version 2][V2 command][length][payload, 59 bytes at most]`. The V2 command IDs (0x40..0x47) live inside it, so they never meet V1's 0x40..0x43
  (VOL_SET, VOL_STEP, VOL_GET, PP_KSAVE_UP).
- The SMK speaks V2 only after the helper's CAPABILITY_SYNC (an older helper never sees a V2 report; an older SMK
  ignores the helper's). It answers with its own, then ACTION_DISCOVER.
- The helper registers each action by its stable identity (plugin id + action id, 1..27 characters each); the SMK keeps
  16 and gives each a 1-byte handle. The same identity again gets the same handle. UNREGISTER or the helper gone: the
  action is UNAVAIL, its identity kept.
- ACTION_TRIGGER goes SMK -> helper (a control assigned to the action was used: press / release / turn, a value, the
  control); the helper runs it and answers ACTION_RESULT (no answer in 1 s: TIMEOUT). The helper sends FEEDBACK
  (value, LED, text) and UPDATE (up to 16 parameter bytes).
- A report of another version, a length past the report, or a command unknown is dropped (unknown with a request
  number: answered UNSUPPORTED).
- PATCH pads and knobs of type ACTION (`am_patch.c` AM_PK_ACTION, AM_KT_ACTION; the editor's PLUGIN ACTION): their `a`
  names one of 16 plugin action slots. The slots' identities come from the helper (`AM_VH_PP_ACT`), are kept with the
  slot titles (that sector's spare room: older records read as none) and their CRC goes up in `AM_VH_PP_INFO_UP`
  [8..11] (the helper sends them again when it differs). A pad: PRESS (its velocity) and RELEASE; a knob: TURN (the
  detents). Not sent, said in the footer: NO ACTION SET, NO HELPER, HELPER NOT V2, PLUGIN NOT THERE; a result not
  SUCCESS: PLUGIN FAILED / BUSY / TIMEOUT ... The plugin's FEEDBACK text is the card's text, its LED lights the pad.
- The Deck sends ACTION pads / knobs only to an SMK that speaks V2 (an older SMK would refuse their whole page). Its own
  plugin, `com.arbi.deck`: `media.playpause`, `media.next`, `media.prev` (a press, or a key a detent), `volume` (a turn:
  2 % a detent, "VOL 42%" back on the card; a press: mute).
- Not yet: plugins from outside the Deck (loading them, their SDK), fragmentation. The helper side:
  `tools/arbi-mouse-helper/V2Link.cs`.

## Settings in the flash (`am_store.c`)

- The record is 1024 B, version 13 (1012 B used, 12 reserved; v13: KEYS CH FROM, swing, OMNI, SPLIT). It holds the knob and fader bank shown, the last
  program, and per knob (4 × 8) its CC, mode, format, step, CW / CCW CC# and value, title and card (SHOW), and per
  fader (4 × 4) its CC and title, the Mouse Mode settings and pads, the FX pages (slots saved, WINDOW, behaviours,
  page, NEW FX MODE), the keybed (v9), DAW FEEDBACK, PAD PORT and MCU / HUI (v9), the play buttons (v10), the ports
  and channels (v11) and DAW PEDAL (v12), with magic, sequence number and CRC-32. Versions 4..11 are migrated, the
  newer fields at their defaults.
- Version 3 records (256 B, stage 2b: modes per bank) are migrated by giving each bank's mode, format and step to its
  8 knobs. Version 1 and 2 records (128 B) are migrated too. The first v4 save goes to the other sector, so the old
  record stays until that save is made.
- When it is saved: 1 s after a learn or a config save, 3 s after a bank or program change, and 3 s after the
  GLOBAL page closes. Only changes are written.
- The record lives in 0xF2000..0xF3FFF, the top two sectors of the SMK map's free window. ARBI MPE uses only
  0xEB000..0xECFFF of that window, so both firmwares keep their own settings. Four records fit a sector; the two
  sectors take turns, with one erase per 4 saves.
- Host test: `firmware/arbi_midi/test/run.sh`, run after `./build-arbi-midi.sh`. It covers 1301 checks and writes the screens
  to `../arbi-midi/screens/`.
## Files

| File | |
| --- | --- |
| `arbi_midi.c` | The single compilation unit, which sets the include order. |
| `am_core.h` | Events, actions, messages, the adapter interface (`send`, `on_rx`, `poll`). |
| `am_map.c` | Control mapping engine: one table per personality (physical control → action). |
| `am_personality.c` | Personality manager: actions → messages, the switch, card and footer content. |
| `am_proto_midi.c` | Standard MIDI adapter, USB MIDI device. |
| `am_proto_panel.c` | FM-1 PANEL SysEx adapter (FM1 REMOTE: ops 3, 4, 7, keepalive). |
| `am_proto_mcu.c` | MCU / HUI adapter (DAW MODE: handshake, pages, feedback; SFX MIDI Bridge's bytes). |
| `am_usbmidi.h` | The three USB MIDI ports (cables) ARBI MIDI, ARBI KEYS, ARBI MACKIE. |
| `am_hid.h`, `am_hid.c` | The USB HID mouse (Mouse Mode) and the vendor link to the SMK CTRL Deck. |
| `am_mouse.c` | Mouse Mode: the knobs as a mouse, the pads, volume, FX pages with the Deck. |
| `am_keys.c` | The scale-aware keybed and the velocity curves (stage 2k). |
| `am_play.c` | The play buttons' maths: CHORD, ARP, NOTE REPEAT (stage 2o). |
| `am_patch.c` | The PATCH pages (stage 2p) and their records (0xED000..0xEFFFF, slot titles 0xFE000). |
| `am_ui.c` | BANNER-style screen: black header, 2 × 4 metal knob cards, note strip with mini keyboard, red footer band. |
| `am_knob.c` | The BANNER metal knob, copied from `firmware/src/ui_draw.c` (lines named in the file). |
| `am_store.c` | Settings record in the flash (v12, above) and the titles' record (0xF0000..0xF1FFF). |
| `am_chord.c` | Chord name of the notes held. |
| `test/` | Host test (`run.sh`). |
| `am_main.c` | Boot, the 10 kHz tick, inputs → events, the main loop, UBOOT and the update path. |

Reused unchanged: `firmware/hal/*`, `firmware/src/libc.c`, `lcd.c`, `gfx.c`, `ota.c`, `ota_hw.c` and `bigscreen.c` (off).
`usb.c` is used through a generated copy (`../arbi-midi/gen/am_usb.c`) that differs only in the product string,
"ARBI MIDI".

## Kept so the unit can always be updated or taken back to stock

- M-UPGRADE handshake and update (`tools/fm1_install.py`, the web installer). The package identity is the Elite's.
- Stock soft key SysEx `F0 22 24 35 7D F7`, and OCTAVE- + OCTAVE+ held 5 s, both enter UBOOT (the manufacturer's updater).
- Two failed boots in a row enter UBOOT.
- Flash writes happen only in `ota.c`'s staging area (0xBB000..0xBFFFF). The firmware never writes 0x0..0x3FFF,
  0xC0000 (BTIF), 0xC1000 (USRTRIM, read for the velocity curves) or 0xFF000, and never touches ARBI MPE's stored data.
  ARBI MIDI's own settings are written only in 0xF0000..0xF3FFF (titles 0xF0000..0xF1FFF, settings
  0xF2000..0xF3FFF; `am_store.c`), 0xED000..0xEFFFF (the PATCH pages) and 0xFE000..0xFEFFF (their slot titles), all
  checked at compile time.

## Later stages (TODO hooks in the code)

- Later: pad layers, the pedal tried on a unit, TRS MIDI OUT (needs a UART TX driver and the confirmed TX pin; see `am_proto_midi.c`).
- Stage 3: the full FM1 Remote map and feedback.
- Stage 4 (FM-1 side): USB Host SysEx pass-through and absolute MASTER / track volume controls. Until then
  PANEL reaches the FM-1 only through its USB device port, via a computer or bridge.
- MCU / HUI: try it with DAWs on the unit (Cubase, Logic, Pro Tools, Studio One); the helper's Port Manager (next).

Not tested on hardware yet.
