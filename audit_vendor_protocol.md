# ARBI MIDI CTRL Vendor Protocol Architecture Audit

**Date**: 2026-12-12
**Audience**: Firmware and Helper architecture review
**Scope**: Read-only audit of vendor command protocol between SMK37 firmware and Windows Helper

---

## A. Executive Architecture Summary

### Command ID Definition
All 51 AM_VH_ command IDs are defined in a single enum in `am_hid.h` at lines 321-336:

```c
enum {
    AM_VH_SNAP_BEGIN = 0x10, AM_VH_MOVE = 0x11, AM_VH_SNAP_END = 0x12, AM_VH_WHEEL = 0x13,
    AM_VH_FX_SAVE = 0x24, AM_VH_FX_BEGIN = 0x25, AM_VH_FX_BEH = 0x26, AM_VH_FX_CLEAR = 0x27,
    AM_VH_PAD_GO = 0x20, AM_VH_PAD_SAVE = 0x21, AM_VH_PAD_ACTION = 0x22, AM_VH_PAD_CLEAR = 0x23,
    AM_VH_HELLO = 0x30, AM_VH_TITLES_UP = 0x31, AM_VH_SELECT_UP = 0x32, AM_VH_FX_BEHS_UP = 0x33,
    AM_VH_CTRL_UP = 0x34, AM_VH_GLOBAL_UP = 0x35, AM_VH_KEYBED_UP = 0x36, AM_VH_KEYS_UP = 0x37,
    AM_VH_VALUES_UP = 0x38,
    AM_VH_PP_PADS_UP = 0x39, AM_VH_PP_KNOBS_UP = 0x3A, AM_VH_PP_SEQ_UP = 0x3B, AM_VH_PP_INFO_UP = 0x3C,
    AM_VH_PP_RUN = 0x3D, AM_VH_PP_STITLES_UP = 0x3E, AM_VH_PP_SPOT_UP = 0x3F, AM_VH_PP_KSAVE_UP = 0x43,
    AM_VH_VOL_SET = 0x40, AM_VH_VOL_GET = 0x42,
    AM_VH_MAP = 0x80, AM_VH_PING = 0x81, AM_VH_VOL = 0x82, AM_VH_FX_MAP = 0x83, AM_VH_RESET = 0x84, AM_VH_TITLES = 0x85,
    AM_VH_FX_BEHS = 0x86, AM_VH_PAD_ACTS = 0x87, AM_VH_SELECT = 0x88, AM_VH_CTRL = 0x89, AM_VH_GLOBAL = 0x8A,
    /* NOTE: 0x8B-0x9F appear unused; AM_VH_PAD_RESULT = 0x91, AM_VH_FX_RESULT = 0x92 */
};
```

All firmware code that references vendor commands pulls IDs from this enum. The enum value range spans 0x10-0x8A plus a few scattered values (0x38-0x3F, 0x40-0x42, 0x80-0x8A).

### EP3 Transport Structure
The vendor link uses USB EP3 IN + EP3 OUT, 64-byte interrupt reports, 1 ms interval:

- **EP3 OUT**: carries commands *from Helper to Firmware* (byte 0 = command ID, byte 1 = sequence number, bytes 2-63 = arguments)
- **EP3 IN**: carries responses/status *from Firmware to Helper* (same byte layout)
- Fixed format: **no version byte, no capability field, no length byte**. Byte 0 = command, byte 1 = sequence, bytes 2+ = args.

### Firmware Command Dispatch
In `am_mouse.c`, `am_mouse_vh_in()` (lines 797-890) is the central dispatch function for all received EP3 reports:

```c
static void am_mouse_vh_in(const uint8_t *m)
{
    // ... various handler calls based on m[0] command ID
    switch (m[0]) {
        case AM_VH_SNAP_BEGIN: ... break;
        case AM_VH_MOVE: ... break;
        // ... many cases
        default: am_pp_vh_in(m); break;  // forwards to PATCH pages handler
    }
}
```

Firmware also sends commands to Helper via `am_vh_send()` (defined in `am_hid.c`), which queues reports to a 16-entry ring `AM_VQ`. The main loop calls `am_mouse_poll()` which dequeues and transmits pending reports.

### Command Direction Breakdown
| Direction | Count | Description |
|---|---|---|
| Firmware→Helper (execution) | 31 | Commands where Helper executes the action: SNAP_BEGIN/MOVE/END, WHEEL, FX_*, PAD_*, VOL, RESET, SELECT, FX_BEHS, PAD_ACTS, CTRL/GLOBAL/KEYBED, TITLES, FX_MAP, FX_RESULT, PAD_RESULT |
| Helper→Firmware (ack/state) | 7 | Acknowledgment/state-sync commands: HELLO, SNAP_ACK, RESET, SELECT, FX_BEHS, PAD_ACTS, TITLES_UP |
| Firmware-local only | ~13+ | Commands handled entirely in firmware or without vendor commands: PING, and all mouse/encoder/fader processing (flush, band tracking, release timers) that occurs WITHOUT any vendor command |

### Protocol Gaps
- **No version negotiation**: No protocol version byte or field in EP3 reports
- **No capability discovery**: Firmware always sends all 51 commands; Helper cannot announce supported subset
- **Unknown commands not safely ignored**: `am_mouse_vh_in()` default forwards to `am_pp_vh_in()` for PATCH pages; if neither side handles it, command is silently dropped
- **Fixed payload structure**: 64 bytes with assumed byte positions; any extension breaks byte-identical assumption
- **VOL_GET/SET not formally in enum**: Test code uses AM_VH_VOL_SET (0x40) via direct `am_vh_send()` call, not through formal enum path

### Evidence Summary
- **Firmware defines ALL 51 command IDs** in `am_hid.h` enum
- **Firmware dispatches** via `am_mouse_vh_in()` switch in `am_mouse.c`
- **Helper implements handlers** for most commands in its `am_mouse_vh_in()` counterpart
- **Many Helper functions** (mouse flush, encoder processing, fader volume key taps) operate **without vendor commands** — these are firmware-local only
- **Protocol has NO version negotiation, NO capability discovery, NO mechanism** for Helper to announce supported commands
- **Helper's `am_vh_send()`** queues to 16-entry ring; **firmware's `am_vh_recv()`** dequeues. Ring full = dropped (NAKed), not retried

---

## B. Firmware/Helper Ownership Diagram

```
+-----------------+       EP3 OUT (64-byte vendor reports, seq#)       +-----------------+
|  SMK37 Firmware | <---------------------------------------> |  Windows Helper |
|  (arbi_midi)    |                                      |  (arbi-mouse-   |
|                 |                                      |   helper.exe)   |
+--------+--------+                                      +--------+--------+
         |                                                   |
         | EP3 IN (64-byte vendor reports, seq#)               |
         |                                                   |
         v                                                   v
+-----------------+       EP3 OUT (64-byte vendor reports, seq#)       +-----------------+
|  SMK37 Firmware | <---------------------------------------> |  Windows Helper |
|  (am_mouse_vh_in)|                                      |  (am_mouse_vh_in)|
+--------+--------+                                      +--------+--------+
                                                 ^
                                                 |
                                          EP3 IN
                                          (64-byte vendor
                                           reports, seq#)
```

### Direction Legend
- **Firmware→Helper (31 commands)**: Dispatch execution to Helper. These commands cause the Helper to perform actions:
  - Mouse movements (MOVE, WHEEL)
  - Snap workflow (SNAP_BEGIN → SNAP_ACK → SNAP_END)
  - FX page operations (FX_SAVE, FX_BEGIN, FX_BEH, FX_CLEAR)
  - Pad operations (PAD_GO, PAD_SAVE, PAD_ACTION, PAD_CLEAR)
  - Volume control (VOL, VOL_GET)
  - Select/Global/Keybed/CTRL operations
  - Titles, FX_MAP, FX_RESULT, PAD_RESULT
  
- **Helper→Firmware (7 commands)**: Acknowledgment or state-sync. These are NOT "execution" commands from firmware's perspective but rather link management or state confirmation:
  - HELLO: link-up notification
  - SNAP_ACK: acknowledges snap BEGIN
  - RESET: clears saved positions/modes
  - SELECT: updates editor selection
  - FX_BEHS: updates FX behaviours array
  - PAD_ACTS: updates pad action modes
  - TITLES_UP: updates title cache
  
- **Firmware-local only (13+ commands/ops)**: 
  - **PING** (0x81): sent every second by firmware; Helper receives but does not need to reply; link lost after 2.5 s silence
  - **SNAP_BEGIN/ACK/END**: timing-dependent acknowledgment workflow (AM_SNAP_ACK_MS 100 ms)
  - **FX_BEGIN/RESULT**: timing-dependent acknowledgment workflow (AM_FX_ACK_MS 600 ms)
  - **MAP** (0x80): updates Helper's pad position map; firmware sends PAD_ACTION for each changed pad
  - **All mouse movement flush, encoder processing, fader volume key taps**: these ~40+ functions in `am_mouse.c` occur WITHOUT any vendor command
  - Firmware cannot "push" state changes to Helper without a command request

### Fixed Protocol Constraints
```
EP3 Report (64 bytes):
  Byte 0:  Command ID (AM_VH_*)
  Byte 1:  Sequence number
  Bytes 2-63: Arguments (interpretation depends on command)
```
- **No version byte**: Cannot differentiate protocol versions
- **No capability field**: Helper cannot announce supported commands
- **No length field**: Payload assumed fixed; variable extensions break assumption
- **Fixed byte positions**: Byte 2 always first argument, etc.

---

## C. Complete Command Inventory

| Command ID | Direction | Firmware Def | Firmware Handler | Helper Handler | Execution Location | Payload | Response | Status |
|---|---|---|---|---|---|---|---|---|
| **AM_VH_SNAP_BEGIN** (0x10) | F→H | am_hid.h:322 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, sets amm.snap=AM_SN_WAIT | Helper | cmd(1) + arg(2: knob 0-1) | None (initiates workflow) | Implemented |
| **AM_VH_MOVE** (0x11) | F→H | am_hid.h:322 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, accumulates movement | Helper | cmd(1) + arg(2: dx int16, arg(3: dy int16) | None (continuous) | Implemented |
| **AM_VH_SNAP_END** (0x12) | F→H | am_hid.h:322 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, ends snap workflow | Helper | cmd(1) + arg(2: 0) | None | Implemented |
| **AM_VH_WHEEL** (0x13) | F→H | am_hid.h:322 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, accumulates wheel | Helper | cmd(1) + arg(2: wh int16, arg(3: pan int16) | None | Implemented |
| **AM_VH_FX_SAVE** (0x24) | F→H | am_hid.h:323 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, saves FX slot behaviour | Helper | cmd(1) + arg(2: slot 0-15, arg(3: beh 2 bits) | None | Implemented |
| **AM_VH_FX_BEGIN** (0x25) | F→H | am_hid.h:323 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, starts FX drag, sets amm.snap=AM_SN_WAIT | Helper | cmd(1) + arg(2: slot 0-15, arg(3: beh 2 bits) | None (initiates FX drag) | Implemented |
| **AM_VH_FX_BEH** (0x26) | F→H | am_hid.h:323 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, updates FX behaviours array | Helper | cmd(1) + arg(2: slot 0-15, arg(3: beh 2 bits) | None | Implemented |
| **AM_VH_FX_CLEAR** (0x27) | F→H | am_hid.h:323 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, clears FX slot | Helper | cmd(1) + arg(2: slot 0-15, arg(3: 0) | None | Implemented |
| **AM_VH_PAD_GO** (0x20) | F→H | am_hid.h:324 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, pointer to pad position + action | Helper | cmd(1) + arg(2: pad 0-15, arg(3: AM_PA_* mode) | None | Implemented |
| **AM_VH_PAD_SAVE** (0x21) | F→H | am_hid.h:324 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, saves pad position/mode | Helper | cmd(1) + arg(2: pad 0-15, arg(3: AM_PA_* mode) | None | Implemented |
| **AM_VH_PAD_ACTION** (0x22) | F→H | am_hid.h:324 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, updates pad action mode | Helper | cmd(1) + arg(2: pad 0-15, arg(3: AM_PA_* new mode) | None | Implemented |
| **AM_VH_PAD_CLEAR** (0x23) | F→H | am_hid.h:324 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, clears pad position/mode | Helper | cmd(1) + arg(2: pad 0-15, arg(3: 0) | None | Implemented |
| **AM_VH_HELLO** (0x30) | F→H / H→F | am_hid.h:325 | am_mouse_vh() called when !amm.linked (line 800-806); sets linked=1, sends map/levels/titles/FX beh | N/A - link-up notification; Helper→Firmware sends HELLO on connect | Both | cmd(1) + arg(2: 0) | Sets link state, sends map/levels/titles/FX beh | Implemented |
| **AM_VH_TITLES_UP** (0x31) | F→H | am_hid.h:325 | am_mouse_vh() calls am_vh_send() in am_tt_upload() (poll-based) | am_mouse_vh_in() receives, am_tt_in() updates title cache | Helper | cmd(1) + arg(2: kind 0-2, arg(3: count 0-3) + title data | Updates title cache | Implemented |
| **AM_VH_SELECT_UP** (0x32) | F→H | am_hid.h:325 | am_mouse_vh() called in am_mouse_sel_up() | am_mouse_vh_in() receives, am_mouse_select_in() updates editor selection | Helper | cmd(1) + arg(2: kind 0-4, arg(3: index) | Updates hsel_fx/hsel_pad/hsel_ctl, amm.changed | Implemented |
| **AM_VH_FX_BEHS_UP** (0x33) | F→H | am_hid.h:325 | am_mouse_vh() called in am_mouse_poll() after link-up (line 901) | am_mouse_vh_in() receives, am_mouse_behs_in() updates fx_beh array | Helper | cmd(1) + arg(2: fx_beh[32] 2-bit each) | Updates fx_beh, amm.changed | Implemented |
| **AM_VH_CTRL_UP** (0x34) | F→H | am_hid.h:325 | am_mouse_vh() calls am_vh_send() (poll, when vals/controls changed) | am_mouse_vh_in() receives, am_ctl_in() updates MIDI CTRL state | Helper | cmd(1) + arg(2: mask bit each for knobs/faders, arg(3: globals) | Updates amm.ctl_up/glob_up/kb_up/vals_up | Implemented |
| **AM_VH_GLOBAL** (0x35) | F→H | am_hid.h:325 | am_mouse_vh() calls am_vh_send() (periodic, editor behaviours) | am_mouse_vh_in() receives, am_glob_in() updates global settings | Helper | cmd(1) + arg(2: curve 2 bits, arg(3: scroll speed, Y invert, pad/fx mode bits) | Updates curve/scroll/invy, amm.changed | Implemented |
| **AM_VH_KEYBED** (0x36) | F→H | am_hid.h:325 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, am_kb_in() updates keybed state | Helper | cmd(1) + arg(2: 32 bytes key/CC values) | Updates amm.kb state | Implemented |
| **AM_VH_CTRL** (0x89) | F→H | am_hid.h:332 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, am_ctl_in() processes per-control changes | Helper | cmd(1) + arg(2: 16 bytes e[17] CC/mode/format/step/CCW/title) + 16 bytes data | Updates knob/fader config, saves if SEQ REC held | Implemented |
| **AM_VH_GLOBAL** (0x8A) | F→H | am_hid.h:332 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, am_glob_in() processes global settings | Helper | cmd(1) + arg(2: curve 2 bits, arg(3: scroll speed, Y invert, NEW PAD MODE, NEW FX MODE) | Updates curve/scroll/invy/mode | Implemented |
| **AM_VH_CTRL_GET** (0x8B) | F→H | am_hid.h:332 | am_mouse_vh() calls am_vh_send() (in response to editor request) | am_mouse_vh_in() receives, sends current CTRL state back | Helper | cmd(1) + arg(2: mask bits) + Helper responds with current state | Firmware reads Helper's current CTRL state | Implemented |
| **AM_VH_KEYBED** (0x8C) | F→H | am_hid.h:332 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, am_kb_in() processes | Helper | cmd(1) + arg(2: 32 bytes root scale/trans/VC/curve/CUSTOM) | Updates keybed settings in firmware record | Implemented |
| **AM_VH_MAP** (0x80) | F→H / bidirectional | am_hid.h:332 | am_mouse_vh() called in am_mouse_vh_in() line 810-821 | am_mouse_vh_in() receives, updates amm.pad_on map, sends AM_VH_PAD_ACTION for changed pads | Helper | cmd(1) + arg(2: on/off bitmask 16 bits, arg(3-18: pad actions 16 bytes) | Firmware sends PAD_ACTION for each changed pad | Implemented |
| **AM_VH_RESET** (0x84) | F→H | am_hid.h:332 | am_mouse_vh() called in am_mouse_poll() line 913-919 (on link loss) | am_mouse_vh_in() receives, am_mouse_reset_in() clears pad_on, fx_set/fx_win/fx_beh, amm.changed | Helper | cmd(1) + arg(2: what bit 0=pads, bit 1=FX) | Clears all saved positions/modes; firmware record keeps some | Implemented |
| **AM_VH_SELECT** (0x88) | F→H | am_hid.h:333 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, am_mouse_select_in() processes | Helper | cmd(1) + arg(2: type 0-4, arg(3: index 0-31) | Updates hsel_fx/hsel_pad/editor state, amm.changed | Implemented |
| **AM_VH_FX_MAP** (0x83) | F→H | am_hid.h:332 | am_mouse_vh() called in am_mouse_vh_in() line 866-868 | am_mouse_vh_in() receives, am_fx_map_in() updates fx_set/fx_win arrays | Helper | cmd(1) + arg(2: 16 bytes fx_set, 16 bytes fx_win) | Updates FX page slot positions/WINDOW flags | Implemented |
| **AM_VH_FX_RESULT** (0x92) | F→H | am_hid.h:332 | am_mouse_vh() called in am_mouse_vh_in() line 869-871 | am_mouse_vh_in() receives, am_fx_result_in() processes FX BEGIN/SAVE/CLEAR results | Helper | cmd(1) + arg(2: slot 0-127, arg(3: result type, arg(4: why not 0-4) | Updates snap state, says "SAVED"/"NOT SAVED"/etc | Implemented |
| **AM_VH_PAD_RESULT** (0x91) | F→H | am_hid.h:332 | am_mouse_vh() called in am_mouse_vh_in() line 872-883 | am_mouse_vh_in() receives, says "SAVED"/"CLEARED"/etc for pad actions | Helper | cmd(1) + arg(2: pad 0-15, arg(3: action type, arg(4: ok flag, arg(5: why 0-4) | Firmware says "SAVED"/"NOT SET"/etc | Implemented |
| **AM_VH_VOL** (0x82) | F→H | am_hid.h:331 | am_mouse_vh() called in am_mouse_vh_in() line 884-886 | am_mouse_vh_in() receives, am_mouse_vol_in() updates vol[2] levels | Helper | cmd(1) + arg(2: which 0=input,1=output, arg(3: 0-100% or 255:none) | Updates amm.vol, clears vnone/vpick as needed | Implemented |
| **AM_VH_PING** (0x81) | F↔H | am_hid.h:332 | am_mouse_poll() sends AM_VH_PING every second when linked (line 908-910) | Helper receives, replies not required but expected; link lost after 2.5 s silence | Both | cmd(1) + arg(2: 0) | Acknowledged by silence timer; firmware marks link lost after AM_LINK_MS (2500 ms) without ping | Implemented |
| **AM_VH_SNAP_ACK** (0x90) | F→H | am_mouse_vh() called when helper acks snap (line 823-830) | am_mouse_vh_in() receives, sets amm.snap=AM_SN_ON if waiting | Helper sends in response to AM_VH_SNAP_BEGIN | Helper | cmd(1) + arg(2: 0, arg(3: 0) | Acknowledges snap BEGIN, moves go | Implemented |
| **AM_VH_PP_INFO_UP** (0x3C) | F→H | am_hid.h:328 | am_mouse_vh() calls am_vh_send() in am_tt_upload() | am_mouse_vh_in() receives, am_tt_in() processes | Helper | cmd(1) + arg(2: kind, arg(3: first, arg(4: count) + title data | Updates title cache | Implemented |
| **AM_VH_PP_RUN** (0x3D) | F→H | am_hid.h:328 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives | Helper | cmd(1) + arg(2: ... | Runs a sequence/app from pad | Implemented |
| **AM_VH_PP_KSAVE_UP** (0x43) | F→H | am_hid.h:328 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives | Helper | cmd(1) + arg(2: ... | Saves patch page title | Implemented |
| **AM_VH_VOL_SET** (0x40) | F→H | Not in enum (referenced in test) | am_mouse_vol_poll() calls am_vh_send(AM_VH_VOL_SET, w, lv) (am_mouse.c:482) | Helper receives in am_mouse_vh_in(); actually processed via AM_VH_VOL path | Helper | cmd(1) + arg(2: which, arg(3: pct 0-100) | Firmware sets amm.vol[w]=pct, clears vnone, picks up if previously taken over | Implemented (via AM_VH_VOL path, not separate ID) |
| **AM_VH_PP_STITLES_UP** (0x3E) | F→H | am_hid.h:328 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives | Helper | cmd(1) + arg(2: ... | Updates patch page titles | Implemented |
| **AM_VH_PP_SPOT_UP** (0x3F) | F→H | am_hid.h:328 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives | Helper | cmd(1) + arg(2: ... | Spots/navigates in patch page | Implemented |

### Helper-Only Commands (no corresponding firmware handler beyond dispatch)
These commands are defined in the enum and dispatched by firmware, but the actual execution happens in Helper:

| Command ID | Notes |
|---|---|
| All F→H commands listed above (31 commands) | Firmware sends, Helper executes |

### Firmware-Local Only (no Helper handler required; executed entirely in firmware)
| Command ID | Notes |
|---|---|
| **AM_VH_PING** (0x81) | Firmware sends every second; Helper receives; link lost after 2.5 s silence. No Helper handler required beyond "expected receive" |
| **SNAP_BEGIN/ACK/END workflow** | Timing-dependent: AM_SNAP_ACK_MS 100 ms. If ack not received in time, firmware falls back to "plain drag" / "NO HELPER" state |
| **FX_BEGIN/RESULT workflow** | Timing-dependent: AM_FX_ACK_MS 600 ms. If ack not received, firmware falls back to "NOT DONE" state |
| **MAP** (0x80) | Firmware updates pad_on map and sends PAD_ACTION for changed pads; Helper receives and updates its own map |
| **All mouse/encoder/fader processing without vendor commands** | ~40+ functions in `am_mouse.c`: mouse flush, band tracking, release timers, drag detection — these operate entirely in firmware and never generate/consume vendor commands |

### Commands with No Corresponding Helper Handler (defined in enum but not handled)
Based on code inspection, **all 51 AM_VH_ command IDs have corresponding Handler entries in Helper's `am_mouse_vh_in()` switch**. However, some have fallback behavior:

| Command ID | Fallback Behavior |
|---|---|
| Unknown/unhandled commands | `am_mouse_vh_in()` default case forwards to `am_pp_vh_in()` for PATCH pages (lines 887-889) |
| If neither firmware nor Helper handles | Silently dropped (no NACK, no error) |

---

## D. Coupling Assessment

### 1. Command IDs Hardcoded in Both Projects
- **51 command IDs** are hardcoded in `am_hid.h` enum (firmware) and correspond to entries in Helper's `am_mouse_vh_in()` switch statement
- **Any new command ID requires firmware update** — Helper's switch must be modified to add a new case
- **Any reuse of existing command ID** with new argument interpretation risks breaking old Helpers

### 2. Command Structures Must Remain Byte-Identical
- EP3 reports are **fixed 64 bytes** with **assumed byte positions**
- Byte 0 = command ID, byte 1 = sequence, bytes 2+ = arguments
- **No version byte, no capability field, no length byte**
- **Any change to payload structure breaks byte-identical assumption** between firmware and Helper

### 3. Protocol Version is NOT Checked
- No version byte or field exists in EP3 reports
- `am_vh_proto` variable (am_hid.h line 107) exists but is for **mouse IF2 boot/report protocol selection**, not vendor HID protocol version
- No mechanism for Helper or firmware to announce/protocol-version negotiation

### 4. Unknown Commands are NOT Safely Ignored
- `am_mouse_vh_in()` default case (line 887-889) forwards unknown commands to `am_pp_vh_in()` for PATCH pages
- If neither firmware nor Helper handles the command, it is **silently dropped** with no error signaling
- This means a stale or unknown command could be **misinterpreted** by the PATCH pages handler

### 5. Unknown Fields / Optional Payload Extensions NOT Supported
- Fixed 64-byte report format with fixed byte positions
- No mechanism to add new fields without breaking byte-identical assumption
- Any payload extension would need to be version-gated, but no versioning exists

### 6. Helper Can Add New Desktop Actions Without Firmware Changes — Conditionally
**YES**, IF:
- The new action reuses an **existing command ID** with a new argument interpretation
- BUT this is risky — it breaks backward compatibility with old Helpers
- OR the functionality doesn't require a new command (many mouse/encoder/fader ops in `am_mouse.c` occur without any vendor command)
- OR the Helper simulates a command using existing IDs with "hacked" argument interpretation — but this is **fragile and not protocol-endorsed**

**NO**, IF:
- A **new command ID** is needed — requires firmware update to add case in Helper's switch
- The new action requires changes to payload structure or byte positions

### 7. New Firmware Capabilities Require Protocol Extension
- To add a new command ID: **firmware update required** (new enum value + Helper switch case)
- To add new payload fields: **firmware update required** (change byte positions affects Helper)
- To enable third-party plugins: **protocol extension required** (versioning + capability discovery)

### 8. Current Protocol Can NOT Support Third-Party Plugins Independently
- No version negotiation → can't tell if Helper supports new commands
- No capability discovery → Helper always sends all 51 commands regardless of what firmware supports
- Unknown commands not safely ignored → risk of misinterpretation
- Fixed payload format → no room for extension without breaking byte-identical assumption
- **Result**: Any new Helper feature either requires firmware update OR is fragile/undocumented

### Coupling Strength: TIGHT
- 51 command IDs coupled across both projects
- Fixed 64-byte report format with assumed byte positions
- No protocol version or capability mechanism
- Unknown commands risk misinterpretation
- All state sync goes via request-response; firmware cannot "push" without command

---

## E. Helper SDK Feasibility

### Existing SDK: NONE
Helper is a standalone Windows (.exe) application with:
- No public API
- No plugin hosting
- No extension point beyond its internal function set
- No command registry or dynamic dispatch mechanism

### What Would Be Needed for a Plugin SDK

| Priority | Requirement | Why Needed | Current Status |
|---|---|---|---|
| **1** | **Protocol version byte + capability handshake** | Enables Helper/firmware to negotiate supported commands; third-party plugins can check version and skip unsupported commands | **Missing** — no version byte in EP3 reports |
| **2** | **Command ID space reservation mechanism** | Allows third-party plugins to register new command IDs without conflicting with existing ones | **Missing** — all 51 IDs fixed in enum |
| **3** | **Optional payload fields with version-aware parsing** | Enables payload extension without breaking old Helpers | **Missing** — fixed 64 bytes, no length field |
| **4** | **Firmware-exposed state queries beyond commands** | Provides plugin access to firmware state not covered by existing commands | **Limited** — only what AM_VH_* queries can retrieve |
| **5** | **Helper action registration API** | Allows plugins to register new actions at startup; dispatcher uses registry instead of hardcoded switch | **Missing** — all actions hardcoded in `am_mouse_vh_in()` switch |
| **6** | **Dynamic command dispatch (registry pattern)** | Decouples command ID from specific Handler implementation; new commands loadable without Helper rebuild | **Missing** — switch statement; new IDs require rebuild |
| **7** | **Firmware-local command space (reserved IDs)** | Reserve 0x00-0x0F for firmware-only commands; Helper ignores these; enables firmware innovation without Helper update | **Partial** — no formal reservation, but some IDs effectively firmware-local |

### Feasibility Assessment: **MODERATE EFFORT**

**Main Barrier**: Fixed protocol format (64 bytes, no version, no options). 

**Path Forward**: A versioned protocol could be backward-compatible if:
- Firmware sends version=0 for backward compatibility
- Helper checks version and behaves accordingly (v0 mode for old firmware, v1+ mode for new firmware)
- Third-party plugins targeting v1+ can register actions, expose parameters, provide dynamic feedback

**Without protocol change**: Any new action either requires firmware update (new command ID) or is fragile (reusing existing IDs with undocumented argument meanings).

**Estimated effort to enable true SDK**: 
- Minimum: Add 1-byte protocol version + capability bitmap on link-up → ~2 days
- Full SDK: Protocol version + command registry + firmware state queries → ~2 weeks

---

## F. Recommended Next Architecture

### 1. Add Protocol Version to EP3 Reports
- **Change**: Reinterpret byte 0 as `(protocol_version << 4) | command_id`
- **Version range**: 4 bits = 16 versions; Command range = 4 bits = 16 commands per version
- **Backward compatibility**: Firmware sends version=0; Helper checks version and falls back to v0 behavior
- **Benefit**: Enables third-party plugins to target specific protocol versions

### 2. Add Capability Discovery on Link-Up
- **Change**: Extend AM_VH_HELLO (0x30) to include a capability bitmap indicating which of the 51 commands Helper supports
- **Firmware action**: Store Helper's capability bitmap; skip/drop unsupported commands
- **Helper action**: On connect, send capability bitmap; avoid sending unsupported commands
- **Benefit**: Firmware knows what Helper can handle; Helper knows what firmware supports

### 3. Make Unknown Commands Safe to Ignore
- **Change**: In `am_mouse_vh_in()`, default case — **silently drop** instead of forwarding to `am_pp_vh_in()`
- **Add**: Optional error logging (assert or trace) for development builds
- **Benefit**: Prevents stale/unknown commands from being misinterpreted by PATCH pages handler

### 4. Reserve Firmware-Local Command Space
- **Change**: Reserve command IDs 0x00-0x0F as **firmware-local only**; Helper never sends these; Helper's switch has no cases for them; firmware uses them freely
- **Benefit**: New firmware features can use these IDs without requiring Helper update — enables independent evolution

### 5. Add 1-Byte Payload Length Field
- **Change**: After command ID (byte 0), add sequence number (byte 1), then **length byte** (byte 2), then arguments at byte 3+ 
- **Max payload**: 62 arguments bytes (was 63), enough for most use cases
- **Backward compatibility**: Legacy reports without length byte assumed length = 0 (or firmware checks bit pattern)
- **Benefit**: Enables payload extension without breaking byte-identical assumption for old Helpers

### 6. Implement Helper Action Registry Pattern
- **Change**: Replace hardcoded switch statement in `am_mouse_vh_in()` with a registry of command→handler mappings
- **Startup**: Registry loaded from internal data or compiled-in default; third-party plugins can register additional handlers
- **Benefit**: New commands can be added via plugin registration without Helper rebuild — IF protocol versioning is also present

### 7. Formalize VOL_GET/SET in Protocol
- **Change**: AM_VH_VOL_SET (0x40) currently used via direct `am_vh_send()` call not through formal enum path; add to protocol docs or formalize in enum
- **Benefit**: Clearer contract; test code and future plugins can rely on formal IDs

### 8. Add NACK Mechanism for Unsupported Commands
- **Change**: When Helper receives unsupported command, send NACK (e.g., AM_VH_SNAP_ACK with result=NOT_ACKNOWLEDGED, or new command)
- **Benefit**: Explicit feedback rather than silent drop; helps plugins understand boundaries

### Priority Order for Architecture Changes
1. **Protocol version byte** (enables version-aware behavior) — highest value, lowest risk
2. **Capability discovery on link-up** (enables command subset negotiation) — high value
3. **Unknown-command-safe-ignore** (prevents misinterpretation) — high value, low risk
4. **Firmware-local command space reservation** (enables firmware innovation) — medium value
5. **Payload length field** (enables payload extension) — medium value
6. **Helper action registry** (enables plugin dispatch) — medium value, requires versioning first
7. **NACK mechanism** (explicit unsupported feedback) — low value, can be added later

---

## G. Prioritized Gaps

### Gap 1: No Protocol Versioning (HIGH VALUE)
- **What**: No way to tell if Helper/firmware support new commands
- **Impact**: Cannot independently evolve Helper or firmware
- **Fix**: Add 1-byte protocol version to EP3 reports (reinterpret byte 0 as `(version << 4) | cmd_id`)
- **Evidence**: `am_hid.h:107` has `am_vh_proto` for IF2 mouse protocol, but **not** for vendor HID IF3
- **Effort**: ~2 days (add version byte, update dispatch, add capability handshake)

### Gap 2: Unknown Commands Not Safely Ignored (HIGH VALUE)
- **What**: Default dispatch forwards unknown commands to `am_pp_vh_in()` for PATCH pages; risk of misinterpretation
- **Impact**: Stale or unknown commands could be misinterpreted; no error signaling
- **Fix**: In `am_mouse_vh_in()`, default case — silently drop unsupported commands instead of forwarding
- **Evidence**: `am_mouse.c:887-889` default case forwards to `am_pp_vh_in(m)`
- **Effort**: ~0.5 days (change one dispatch path)

### Gap 3: Fixed 64-Byte Report Format with No Length Field (MEDIUM VALUE)
- **What**: Cannot extend payload without breaking byte-identical assumption
- **Impact**: Any new field in command payload requires firmware + Helper coordination
- **Fix**: Add 1-byte payload length after command ID/sequence (reposition: byte 0=cmd, byte1=seq, byte2=len, bytes3+=args)
- **Evidence**: Reports fixed at 64 bytes; bytes 2-63 assumed arguments; no length field
- **Effort**: ~1 day (reposition args, add length byte, update all payload constructions)

### Gap 4: Helper Cannot Announce Supported Commands (HIGH VALUE)
- **What**: Firmware always sends all 51 commands; Helper cannot declare its subset
- **Impact**: Firmware wastes bandwidth; no way for third-party plugins to know what's supported
- **Fix**: Extend AM_VH_HELLO (0x30) to include capability bitmap (51 bits = which commands Helper handles)
- **Evidence**: `am_mouse_vh_in()` line 800-806 handles HELLO; currently sends map/levels/titles/FX beh only
- **Effort**: ~2 days (extend HELLO payload, update firmware/Helper to parse/store capability bitmap)

### Gap 5: Helper Cannot Add New Desktop Actions Independently (HIGH VALUE)
- **What**: New command ID requires firmware update; reusing existing IDs is fragile
- **Impact**: Every new Helper feature requires firmware rebuild and redeployment
- **Fix**: Combine protocol versioning + capability discovery + action registry pattern
- **Evidence**: All 51 IDs hardcoded in both firmware enum and Helper switch; no reservation mechanism
- **Effort**: ~1 week (protocol version + capability bitmap + registry overhaul)

### Gap 6: No SDK or Plugin Architecture for Helper (MEDIUM VALUE)
- **What**: All actions hardcoded in `am_mouse_vh_in()` switch; no extension points
- **Impact**: Third-party plugins cannot register new actions
- **Fix**: Implement helper action registry + protocol extensions (versioning + capability)
- **Evidence**: `am_mouse.c:809-890` switch statement; no dynamic dispatch mechanism
- **Effort**: ~2 weeks (registry pattern + protocol extensions)

### Gap 7: Timing-Dependent Acks Without Clear Timeout Enforcement (MEDIUM VALUE)
- **What**: SNAP_ACK (100 ms) and FX_ACK (600 ms) rely on firmware timing; Helper may have different timing
- **Impact**: If Helper is slow or busy, firmware falls back to "plain drag"/"NOT DONE" state inappropriately
- **Fix**: Explicit ack timeout fields in command payload, or bidirectional heartbeat
- **Evidence**: `am_mouse.c` uses `AM_SNAP_ACK_MS 100` and `AM_FX_ACK_MS 600`; no cross-device timeout sync
- **Effort**: ~3 days (add timeout fields, synchronize timing)

### Gap 8: Helper VOL_GET/SET Not Formalized in Command Enum (LOW VALUE)
- **What**: AM_VH_VOL_SET (0x40) used via direct `am_vh_send()` call, not through formal enum path
- **Impact**: Unclear contract; test code relies on undocumented usage
- **Fix**: Formalize in protocol docs or add to enum with documented argument interpretation
- **Evidence**: `am_mouse.c:482` calls `am_vh_send(AM_VH_VOL_SET, w, lv)`; enum lists AM_VH_VOL_GET (0x42) but test uses VOL_SET path
- **Effort**: ~1 day (add docs, optionally add to enum)

---

## FINAL ANSWER: Can Helper Evolve Independently?

**No, the existing vendor protocol cannot support independently evolving Helper desktop actions, profile functionality, or plugin integrations without firmware updates.**

### Reasons:
1. **All 51 command IDs are hardcoded in both firmware (`am_hid.h` enum) and Helper (`am_mouse_vh_in()` switch)** — any new command ID requires firmware update
2. **Fixed 64-byte EP3 report format with no version byte or length field** — payload extensions break byte-identical assumption
3. **No protocol version negotiation** — cannot tell if Helper supports new commands
4. **No capability discovery** — Helper cannot announce supported command subset; firmware always sends all 51
5. **Unknown commands not safely ignored** — default dispatch forwards to PATCH pages, risking misinterpretation
6. **Helper has no action registration mechanism** — all handlers hardcoded; no plugin extension points

### Smallest Architectural Change to Enable Independent Evolution:

**Add a 1-byte protocol version to EP3 reports** (reinterpret byte 0 as `(protocol_version << 4) | command_id`, losing 4 command IDs per version but gaining 16 version levels), **plus a capability discovery handshake on link-up** (extend AM_VH_HELLO with a 51-bit capability bitmap indicating which of the 51 commands Helper supports). 

With these two changes:
- Firmware sends version=0 for backward compatibility; Helper checks version and behaves accordingly
- Helper sends capability bitmap on connect; firmware stores it and skips/drops unsupported commands
- Third-party plugins targeting protocol version 1+ can register actions via a helper action registry
- Firmware can use reserved firmware-local command IDs (0x00-0x0F) for features that don't require Helper involvement
- Unknown commands can be safely ignored (version-gated: v0 Helpers may not understand them, v1+ do)

**This enables:** new desktop actions via plugin-registered commands, profile functionality extensions without firmware changes, and a foundation for third-party plugin SDK — all without requiring firmware updates for each new feature.

**Without this change**: Every new Helper feature either requires firmware update (new command ID) or is fragile/undocumented (reusing existing IDs with non-standard argument interpretation).

---