# SFX MIDI Bridge: handshake and DAW feedback, as the ARBI MIDI MCU/HUI port must do them (2026-12-10)

Source (read-only, nothing written, built or run there): `G:\Arbi Backup\SD Plugin\Balite Branch\Sourcecode\src`.
Byte sequences below are SMB's; the SMK's firmware (`am_proto_mcu.c`, stage 2m) is to send and accept the same bytes,
and its host tests replay them. See also `smb-mcu-hui-audit.md` (the overview) in this folder.

## 1. MCU handshake (`mcu-handshake.ts`)

| step | direction | bytes |
|---|---|---|
| Device Query | host -> surface | `F0 00 00 66 <id> 00 F7` (7 bytes) |
| Host Connection Query | surface -> host | `F0 00 00 66 <id> 01 <serial 7> <challenge 4> F7` (18 bytes) |
| Host Connection Reply | host -> surface | `F0 00 00 66 <id> 02 <serial 7> <response 4> F7` (18 bytes) |
| Host Connection Confirm | surface -> host | `F0 00 00 66 <id> 03 <serial 7> F7` (15 bytes) |
| Go Online | surface -> host | `F0 00 00 66 <id> 0F F7`, sent right after the Confirm |

- Device ids: `0x10` Logic Control, `0x11` Logic Control XT, `0x14` Mackie Control, `0x15` Mackie Control XT.
  SMB answers only these four; SysEx with id `0x05` (HUI) is never taken as an MCU query (cross-protocol guard).
- Serial: `53 46 58 4D 49 44 49` ("SFXMIDI"). Challenge: `00 00 00 00`.
  The SMK: its own 7-byte serial (proposal "ARBISMK"), challenge `00 00 00 00`.
- The response maths (logged only, SMB always confirms):
  `r0 = 7F & (c0 + (c1 ^ 0A) - c3)`, `r1 = 7F & ((c2 >> 4) ^ (c0 + c3))`, `r2 = 7F & (c3 - (c2 << 2) ^ (c0 | c1))`,
  `r3 = 7F & (c1 - c2 + (F0 ^ (c3 << 4)))`. For the zero challenge the host replies `0A 00 00 70`.
- Timing:
  - The answer to a Device Query is rate-limited to one per id per 500 ms (Logic sends bursts while not connected).
  - At start (SMB: 100 ms after the first action registers; the SMK: when the MCU personality starts or the USB
    link comes up) a proactive Host Connection Query is sent once for each of the 4 ids, so Logic re-handshakes
    after the surface restarted.
  - A "stalled" warning after 10 queries answered without a Reply within 10 s (diagnostic only).
- Go Online `0F`: makes Cubase / Nuendo push the whole surface state (LCD, rings, faders, LEDs) after the handshake.
- "Connected" for DAWs that never handshake (Cubase, Reaper, Studio One...): real inbound MCU traffic
  (LCD, faders, meters, timecode) counts as connected (`mcu-traffic-monitor.ts`).
- Go offline: SMB has no handler for a host "go offline" message and sends none; nothing to match.
- Universal Device Inquiry (`F0 7E 7F 06 01 F7`): SMB does not answer it. (The SMK's firmware does not either today;
  adding a reply is optional and harmless, not SMB behaviour.)

## 2. HUI ping (`huiHeartbeat.ts`, `hui.ts`)

- Ping in: `90 00 00` (Cubase) or `80 00 xx` (Pro Tools sends `80 00 40`); any note off on note 0 counts.
- Reply: `90 00 7F` on every ping (not an echo of the ping).
- Only accepted on the HUI input port: MCU rec-arm note 0 (`90 00 00`) is byte-identical, so a ping on any other
  port is ignored. One protocol at a time on the SMK makes this simple: in MCU mode no HUI reply, ever.
- Link: connected on the first ping; disconnected after 3000 ms without one (checked every 500 ms); reconnect on the
  next ping. On disconnect all HUI switch LEDs are cleared (no stale feedback).

## 3. Feedback (host -> surface)

### MCU (`mcu.ts`, `McuCodec.ts`, `mcu-button-state.ts`, `mcu-fader-state.ts`)
- Button LEDs: note on, velocity > 0 = on; note off or velocity 0 = off. SMB stores 0/1 only (the MCU spec's
  velocity 1 = blink is shown as on). Notes `0x18-0x1F` = the strips' SELECT (also the selected strip).
  LED state lives until the host changes it; it is not kept over a restart (the host re-sends after the handshake).
- V-Pot ring: CC `0x30+n` (n 0-7). Value: bits 0-3 position (0 off, 1-11 the LED), bits 4-5 mode
  (0 single dot, 1 boost/cut, 2 wrap, 3 spread), bit 6 the centre LED. Pan: Studio One sends mode 0 + centre,
  Cubase mode 1 + centre: the centre bit is the reliable "pan" signal.
- Faders: pitch bend `E0|ch`, ch 0-7 strips, 8 master, 14-bit `(d2 << 7) | d1`. The host sends a position only
  when it moves it (automation, bank change, another surface); it never echoes the surface's own moves.
  Last writer wins (host overwrites a local move). Not motorised on the SMK: the fader picks up (soft takeover)
  after the host moved it.
- Touch (surface -> host): `90 68+n 7F` on, `90 68+n 00` off (master `70`); SMB releases 250 ms after the last move.
- Meters: channel pressure `D0`, data `(strip << 4) | step`, step 0-C level, E overload on, F overload off.
  The surface decays the meter itself: SMB holds the level 300 ms then falls 0.0006 of full scale per ms
  (about 1.7 s from full to zero); peak cap held 1200 ms, then 0.0007 per ms. Meter mode enable (surface -> host,
  optional): `F0 00 00 66 14 20 <ch> <mode> F7`.
- Scribble strips: `F0 00 00 66 <id> 12 <offset> <ascii...> F7` into a 112-char buffer (2 rows x 56: 8 strips x
  7 chars per row; row 2 starts at 56). Bytes outside `20..7E` are shown as a space; writes stop at 112.
- Timecode: CC `0x40-0x49` = digits right to left (0x40 the rightmost), assignment CC `0x4A-0x4B` (2 digits).
  Value: bits 0-5 the character (0-9 raw digits -> '0'-'9', <0x20 -> +0x40 ('@', A-O...), else ASCII), bit 6 the
  dot after the digit; `0x3F` / `0x7F` = blank. With no dots sent, separators after digits 2, 4, 6.
- V-Pot out (surface -> host): CC `0x10+n`, value CW `01-3F`, CCW `41-7F` (0x40 | ticks); push = note `0x20+n`.
  Jog: CC `0x3C`, same signed format.
- Reconnect / full refresh: proactive Query at start; Go Online after Confirm; display buffers kept per device and
  cleared on request; nothing else is asked of the host.

### HUI (`hui.ts`, `HuiCodec.ts`)
- Switch LEDs in: `B0 0C <zone>` then `B0 2C <0x40 if on | port>`. Switches out: `B0 0F <zone>`, `B0 2F <0x40|port>`.
- Faders: CC `0x00+ch` MSB then CC `0x20+ch` LSB (14-bit), in and out.
- V-Pot out: CC `0x40+n`, value `0x40 | ticks` = CW (the opposite of MCU), `ticks` = CCW.
  Ring in: CC `0x10+n`, low nibble position 0-11, bits 4-5 mode (SMB marks this experimental).
- Meters: poly pressure `A0 <ch 0-7> <side << 4 | level 0-C>` (side 0 left, 1 right).
- Display SysEx `F0 00 00 66 05 00 <cmd>`: `10` strip text `<zone> <4 chars>`; `11` time display, digit codes
  rightmost first (0-F hex digits, +0x10 = with a dot, 0x20 space, 0x30 a lone dot); `12` large display
  `<slice 0-7> <10 chars>` groups. Characters outside `20..7F` are shown as a space.
- On link loss: the LED cache is cleared.

## 4. Echo and value tracking (used by stage 2l, MIDI CTRL)
- `local-echo.ts`: a message the surface sent and that comes back within 250 ms (32 kept; kind | channel | d1 | d2;
  a note's on and off both recorded; the port is not part of it) is its own echo, not host feedback.
- `absolute-value-tracker.ts`: host feedback sets the value an absolute knob continues from ("host anchored");
  feedback never causes an output.
- `sfxTakeover.ts`: pickup: a control sends again once its position reaches the host's value (tolerance); host
  updates stop counting once picked up.

## 5. Ports (`midi-engine.ts`, `protocol-analyzer/virtual-ports.ts`)
- SMB opens system ports by name with RtMidi (`@julusian/midi`), a scored case-insensitive / substring match.
- It does not create user-facing virtual ports on Windows: RtMidi's WinMM back end has none. `openVirtualPort` is used
  only for its protocol simulator (macOS / Linux). Ports like Mackie2Daw come from outside SMB.
- An output that fails to open (in use by another app on WinMM, or vanished) is retried after 3 s, the wait doubled
  per failure up to a cap; "not found" is logged once per absence; the port list is reconciled every 3 s.
- On this PC (checked read-only): Windows MIDI Services is installed and running (build 26300) and already has
  MIDI 1.0 basic loopbacks named Mackie2Daw, Daw2Mackie, MidiKeys_IN, MidiKeys_OUT, SD2ProTools, ProTools2SD,
  DawTrack2StreamDeck, StreamDeck2DawTrack (`%ProgramData%\Microsoft\MIDI\WindowsMidiServices.midiconfig.json`).
  `midi.exe basic-loopback create -n <name> -s` makes one that survives a service restart.
