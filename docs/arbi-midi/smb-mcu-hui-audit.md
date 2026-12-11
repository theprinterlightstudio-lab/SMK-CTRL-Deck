# SFX MIDI Bridge: MCU/HUI read-only audit (2026-12-10)
Source: G:\Arbi Backup\SD Plugin\Balite Branch\Sourcecode (HEAD 9d6750c; nothing changed, nothing built or run there). Paths are relative to Sourcecode/.

1. Language and licence
- TypeScript on Node, an Elgato Stream Deck plugin (package "sfx-midi-streamdeck" 1.1.0-rc1). Vitest tests.
- Pure protocol code: src/mcu.ts 298 lines, src/hui.ts 296, McuCodec.ts 120, HuiCodec.ts 133, mcu-handshake.ts 322, huiHeartbeat.ts 230, hui-control-definitions.ts 307.
- State and app layer: mcu-state 219, mcu-vpot-state 134, mcu-fader-state 63, mcu-touch-manager 108, mackie-profile 843, host-fingerprint 395, SurfaceManager 923.
- No LICENSE file, no "license" field in package.json, no SPDX or copyright headers. It is Arbi's own unlicensed code, so Arbi as the author can relicense it as GPL-3.0. No third-party code is copied in.
- The comments credit public references (MeestorX hui-protocol.md, swift-midi-controlsurfaces, TouchMCU, mackie-hui-osc). Those were consulted as facts, not copied.

2. Messages
MCU (src/mcu.ts):
- Header comment at lines 6-17.
- Fader: pitch bend per channel, E0|ch, ch 0-7 strips and 8 master, 14-bit (faderBytes 27-34).
- Touch: notes 0x68+n, master 0x70, vel 127/0 (37-41). Auto-release after 250 ms (mcu-touch-manager.ts:23).
- V-Pot out: CC 0x10+n, CW 1..63, CCW 0x40+n (51-56). Push: note 0x20+n (57-59).
- Ring in: CC 0x30+n, mode in bits 4-5, position 0-11, bit 6 = centre (63-73).
- Jog: CC 0x3C, same signed format (217-221).
- Meter: D0 with (strip<<4)|step, steps 0-C; E and F are overload (131-146). Enable: F0 00 00 66 14 20 ch mode F7 (45-47).
- LCD: F0 00 00 66 id 12 offset ascii F7 into 2x56 chars (196-213).
- Timecode CC 0x40-0x49 and assignment CC 0x4A-0x4B, 7-segment decode and dot bit (240-298).
- Buttons and notes:
  - Select is notes 0x18-0x1F (McuCodec.ts:59).
  - Bank/channel notes 0x2E-0x31 (mcu-state.ts:40-45).
  - Full 40-90 table in com.sfx.midi.sdPlugin/assets/mackieLayouts/Generic.xml: assign 40-45, banks 46-51, display 52-53, F1-8 54-61, global 62-69, modifiers 70-73, automation 74-79, utilities 80-83, marker 84-90.
  - Transport 91-95, cursor 96-99, zoom 100, scrub 101 (src/mcu-glyphs.ts:24-37).
  - Per-DAW XMLs for 13 DAWs are in the same folder.
- Rec/solo/mute 0x00-0x17 are standard but have no named constant here.
HUI (src/hui.ts):
- Ping in: 90 00 00 (Cubase) or 80 00 40 (Pro Tools). Reply: 90 00 7F (31-37).
- Fader: CC ch MSB plus CC 0x20+ch LSB (41-56).
- Switch out: CC 0F zone plus CC 2F port|0x40 pressed (60-65). LED in: CC 0C plus CC 2C (87-96).
- V-Pot out: CC 0x40+n with bit 6 = CW, the opposite of MCU (107-112). Ring in at CC 0x10+n is marked experimental (117-124).
- Meter: A0 ch side<<4|level (136-148).
- Display: F0 00 00 66 05 00 10/11/12 (184-221). Time digits rightmost first (254-296).
- Zone/port table: src/hui-control-definitions.ts. Strips are zones 0-7 with ports touch 0, select 1, mute 2, solo 3, auto 4, vsel 5, insert 6, rec 7 (63-90). Zones 08-1D for the rest; transport is zone 0E (145-160).

3. Handshake and DAW-specific code
- MCU (src/mcu-handshake.ts:9-25):
  - Host query: F0 00 00 66 id 00. The surface sends 01 serial7 challenge4. The host replies 02. The surface confirms 03.
  - The surface ids are 10/11/14/15 (line 41). The serial is "SFXMIDI" (26) and the challenge 0000 (32).
  - The response maths is at 43-60. It is computed only to log; the code always confirms.
  - At start it sends a proactive 01 query on every id (149-169). It answers only 66 10/11/14/15 SysEx and ignores HUI 66 05 (219-228).
- HUI (src/huiHeartbeat.ts): replies to every ping; marks the link down after 3 s with no ping, polling every 500 ms (42-45); clears LED state on disconnect (79).
- DAW-specific: src/host-fingerprint.ts:97-200 scores the observed traffic to choose Studio One, Logic, Reaper, Cubase or Generic. Examples: Reaper's LED flush at start, touch echo 0x2A in Reaper and 0x2C in Cubase (63-82). Per-DAW button layouts come from the XMLs.
- Ring centre bit: Studio One versus Cubase (src/mcu.ts:74-92).
- Timecode digits differ in Reaper and Studio One (mcu.ts:224-293).
- Pro Tools: HUI only.

4. Feedback, banking, select, LEDs
- Parsing: McuCodec.parse (McuCodec.ts:68-102) decodes fader, meter, ring, select, button LED, timecode and LCD. HuiCodec.parse (HuiCodec.ts:81-108) decodes ping, fader, switch LED, ring, meter and display.
- Banking (src/mcu-state.ts:142-145): tracked locally from the bank and channel notes sent. Bank moves ±8, channel ±1. MCU gives no absolute track number.
- Selection follows the DAW's select LED (notes 0x18-0x1F).
- LEDs: a note at vel 127 is on and 0 is off. HUI LEDs are cached per zone/port.

5. Tests
- 573 *.test.ts files under test/, about 64 of them for MCU/HUI.
- Main ones: test/mcu-handshake.test.ts, test/hui-protocol-certification.test.ts, test/hui-transport-loopback.test.ts, test/actions/mcu-*.test.ts and test/actions/hui-*.test.ts. Fixtures are in test/fixtures.
- Run: cd Sourcecode; npx vitest run (package.json "test": "vitest run"). A subset: npx vitest run test/mcu-handshake.test.ts.
- I did not run them: vitest writes a cache inside the repo.

6. Porting to C (74 KB RAM)
- Pure logic, portable directly: mcu.ts and hui.ts encode/decode, the codecs' parse, the handshake builders and response maths, heartbeat timing, the HUI zone table, the bank and select tracking, and the touch auto-release.
- App-bound, to leave behind:
  - Stream Deck SDK, the logger, midiEngine ports and SVG graphics.
  - Fingerprinting (a heuristic over a time window; optional, use one fixed "Generic" profile).
  - XML profile parsing (replace with a const table).
  - The multi-device (XT) maps and per-port registries.
- Estimate:
  - MCU only, C: about 600-900 lines. Roughly 4-6 KB code plus about 0.5 KB RAM (LCD 112 B, timecode 12 B, 8 rings, 9 faders, LED bits).
  - MCU+HUI: about 1,100-1,500 lines. Roughly 8-11 KB code plus about 1 KB RAM (HUI display 32+80 B, switch LED bits 30x8).
  - The SMK UI to show it (scribble names, meters) comes on top.
- Hardware need: MCU/HUI expects its own MIDI port, so a second USB MIDI cable (jack) is needed so notes and CCs don't mix. HUI needs a ping reply within about 1 s.
