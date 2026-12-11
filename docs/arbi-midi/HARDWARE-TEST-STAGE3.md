# ARBI MIDI stage 3: first hardware test

The first time ARBI MIDI runs on an SMK-37 Elite. Work top to bottom: the early sections check that the unit can be
updated and taken back, the later ones the features. Tick each box; for a failure note what you did, what the screen
showed and, for MIDI, what a MIDI monitor (MIDI-OX, Protokol) received.

| | |
| --- | --- |
| Firmware | `build/arbi-midi-smk37-elite.fwsc`, sha256 `01d7a4b6f0f6dcbbb3b3a87262c2ae4d6b0876b378e1eb01f83dda2ff18bea16` (ARBI-MIDI-CTRL `511bacc`) |
| Deck | `tools/arbi-mouse-helper/SMKCtrlDeck.exe` built by `build-helper.bat` at `511bacc`: sha256 `bbb1903ef5731415f13701511550ff1737126e66df0f3ce5310ac8b7fbbf1803` (each build stamps its own build time, so a rebuild changes the hash); selftest 159 PASS, 0 FAIL |
| Host test | 1087 checks, 0 failed |

## 0. Before you flash

- [ ] The stock SMK-37 Elite package and the manufacturer's updater are on this PC (the way back).
- [ ] Note what the unit runs now (stock, ARBI MPE 1, ...) so you can put it back.
- [ ] `py -m pip install mido python-rtmidi` (for `tools/fm1_install.py`).
- [ ] Install the Deck built here: `tools/arbi-mouse-helper/install-helper.bat`. The installed deck3 is older than the
      firmware and drops the ports and channels on some GLOBAL updates. (The Start Menu shortcut "SMK CTRL Deck"
      currently points to a missing folder; the install recreates it.)
- [ ] A sustain pedal to hand, if you have one (the pedal code has never run on a unit).

## 1. Install and boot

- [ ] In PowerShell, in the ARBI-MIDI-CTRL folder: `py tools/fm1_install.py --info` finds the keyboard and prints
      its identity (SMK-37 Elite).
- [ ] `py tools/fm1_install.py build/arbi-midi-smk37-elite.fwsc` finishes; the keyboard restarts.
- [ ] The screen shows ARBI MIDI's knob grid (black header, 2 × 4 knob cards, red footer). No flicker, no garbled text.
- [ ] Power off and on: it boots the same way (two failed boots in a row would enter UBOOT instead).

## 2. The way back works (do this before anything else)

- [ ] Hold OCTAVE- + OCTAVE+ for 5 s: the unit enters UBOOT, and the manufacturer's updater sees it.
- [ ] With the manufacturer's updater, install the stock package; the unit boots stock firmware.
- [ ] From stock, `py tools/fm1_install.py build/arbi-midi-smk37-elite.fwsc` again; it boots ARBI MIDI.
- [ ] From ARBI MIDI itself: `py tools/fm1_install.py --info` finds it (port "ARBI MIDI"), so later updates work.
      (`fm1_install.py` talks to a running firmware, not to UBOOT.)

If either step fails, stop and go back to the firmware you noted in section 0.

## 3. USB

- [ ] Windows lists the device as "ARBI MIDI" with 3 MIDI ports: ARBI MIDI, ARBI KEYS, ARBI MACKIE (Windows may name
      the 2nd and 3rd "MIDIIN2 (ARBI MIDI)" / "MIDIIN3 (ARBI MIDI)").
- [ ] A HID mouse appears too (Device Manager > Mice).
- [ ] The Deck links: the dot on its taskbar icon turns green; the knob titles come over from the SMK.

## 4. MIDI CTRL basics (MIDI monitor on ARBI MIDI and ARBI KEYS)

- [ ] Keys: notes with velocity on ch 1, C3 = 48; soft and hard presses give different velocities.
- [ ] OCTAVE- / +: shifts ±3 octaves, then stops.
- [ ] Pitch wheel: bend, back to centre (8192) on release. Mod wheel: CC 1, 0..127.
- [ ] Pedal: CC 64 127 / 0. If it reads backwards, note the pedal model (either polarity should work).
- [ ] Pads: ch 10, bottom row 36..43, top row 44..51; lit while held.
- [ ] Knobs K1..K8 on bank A: CC 20..27; slow turns step 1, fast turns accelerate; clamp at 0 and 127.
- [ ] KNOB BANK cycles A > B > C > D (CC 28.., 36.., 44..); each bank keeps its values.
- [ ] FADER BANK opens the fader page; faders A: CC 52..55. After a bank change a fader sends only once it reaches
      its last value (grey cap, yellow marks until then).
- [ ] < > send program change -1 / +1; "PROGRAM n" shows.
- [ ] 3+ notes held: the strip names the chord (C, Cm7, C/E ...).

## 5. Learn and the flash

- [ ] Hold SEQ REC, turn K3: its card shows LEARN and a CC in a red frame; nothing is sent. Release: the footer says
      "K3 = CC n".
- [ ] Hold SEQ REC, move F1: it takes the fader's position as its CC.
- [ ] Wait 3 s, power off and on: the learned CCs, the bank shown and the last program are kept.
- [ ] GLOBE tapped opens GLOBAL; change K1's MODE to RELATIVE; GLOBE closes it. After a power cycle it is still
      RELATIVE.

## 6. Pages

- [ ] PARA tapped: Mouse Mode (header MOUSE). K5 / K6 move the pointer, K7 / K8 scroll. PARA again leaves.
- [ ] PARA held: PAD MOUSE page while held.
- [ ] FX tapped: the FX pages; FX again leaves.
- [ ] PATCH tapped: the PATCH page shown last.
- [ ] ARP, NOTE REPEAT, SCALE, CHORD: each does what the KEYS page shows (hold a chord with ARP on: it arpeggiates).
- [ ] A title typed in the Deck shows on the knob's card, and stays after a power cycle.

## 7. DAW MODE (one DAW is enough for now)

- [ ] GLOBE held + KNOB BANK until DAW MODE. In the DAW add a Mackie Control on ARBI MACKIE (in and out).
- [ ] The DAW connects (the handshake) and stays connected (no "surface offline" after a minute).
- [ ] KNOB BANK steps the pages 1 FADERS, 2 V-POTS, 3 NAVIGATION; moving a control in the DAW updates the SMK.
- [ ] OCTAVE- / + bank the strips; < > select the previous / next track.
- [ ] F1 moves the selected track's fader, F4 the master.
- [ ] SEQ PLAY plays, and stops while the DAW plays; SEQ REC records; PARA / FX rewind / fast forward.
- [ ] Pedal (DAW PEDAL default PLAY/STOP, TAP): a press plays, the next stops.
- [ ] The keybed still plays notes on ARBI KEYS while DAW MODE is on.
- [ ] HUI: GLOBE + FADER BANK switches MCU <-> HUI; repeat the handshake in a DAW that speaks HUI (Pro Tools), if you
      have one.

## 8. FM1 REMOTE (only partly testable)

Until stage 4 the FM-1 answers PANEL only on its USB device port, so the SMK must reach it through a computer or
bridge (both on USB to the PC, the PANEL SysEx relayed). Plugging the SMK into the FM-1's USB host port does not work yet.

- [ ] GLOBE held + KNOB BANK until FM1 REMOTE: the footer shows the link state.
- [ ] With a bridge: K2..K8 turn the FM-1's SELECT / ALGORITHM / PRESETS / KNOB 1..4; the pads press its keys F3..G5.
- [ ] Leaving FM1 REMOTE lets go of every button and key on the FM-1.

## Results

| Section | Pass / fail | Notes |
| --- | --- | --- |
| 1 Install | | |
| 2 Way back | | |
| 3 USB | | |
| 4 Basics | | |
| 5 Learn / flash | | |
| 6 Pages | | |
| 7 DAW MODE | | |
| 8 FM1 REMOTE | | |
