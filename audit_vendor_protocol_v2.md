# ARBI MIDI CTRL Vendor Protocol Architecture Audit — Version 2: Plugin SDK Design

**Date**: 2026-12-12
**Audience**: Firmware and Helper architecture with plugin SDK design
**Scope**: Read-only audit incorporating the Native Action SDK + Helper Plugin SDK design direction

---

## Overview: Two-SDK Architecture

This version of the audit incorporates your design direction:

- **Firmware** owns native actions, control surface, and execution flow
- **Helper** owns desktop plugin hosting and execution environment
- **Two SDK types**: Native Action SDK (firmware-implemented) and Helper Plugin SDK (desktop plugin)
- **Generic plugin action transport**: Plugin action identifiers are data, not firmware command IDs
- **Profile as first-class entity**: `.smkProfile` packages with manifest, configuration, and plugin dependencies

---

## A. Executive Architecture Summary (V2)

### Command ID Redesign: Native vs. Plugin Actions

The 51 AM_VH_ command IDs are restructured into two namespaces:

| Namespace | Command IDs | Purpose |
|---|---|---|
| **Native Action Space** (0x00-0x3F) | 0x00-0x3F (64 IDs) | Firmware-implemented native actions: mouse, MIDI, MCU, HUI, basic controls |
| **Plugin Action Space** (0x40-0x7F) | 0x40-0x7F (64 IDs) | Generic plugin action transport — IDs are data, not firmware dispatch cases |

### The Key Design Change

**Old approach**: Each new action = new AM_VH_ command ID → requires firmware update

**New approach**: 
- 16 generic plugin action commands (ACTION_REGISTER through ACTION_UPDATE)
- Plugin action identifiers are **data payload**, not command IDs
- Firmware understands action *identity, assignment, trigger, feedback*
- Helper/plugin executes the actual action

### EP3 Report Format Redesign

```
Byte 0:  Command ID (AM_VH_*)
Byte 1:  Sequence number
Byte 2:  Payload length (new — previously absent!)
Bytes 3+:  Action-specific payload
```

**New generic plugin action payload format**:
```c
// Action Trigger payload (bytes 3-63, variable use depending on action type):
// [0-15]: plugin_id (4 bytes: "com.arbi.cubase\0" or firmware-assigned)
// [16-19]: action_id (4 bytes: "track.select\0" or firmware-assigned)
// [20-23]: action_type (4 bytes: NATIVE or PLUGIN)
// [24-27]: parameters_count (4 bytes)
// [28+]: parameters data (up to 36 bytes of structured params)
```

### Protocol Versioning (REQUIRED for this design)
- **1-byte protocol version** in reinterpreted byte 0: `(protocol_version << 4) | command_id`
- Version 0 = native actions only (backward compatible)
- Version 1+ = supports generic plugin action transport
- Firmware sends version=0 for backward compatibility
- Helper checks version and enables/disables plugin action routing

---

## B. Firmware/Helper Ownership Diagram (V2)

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

### Direction Legend (V2)

**Firmware→Helper: Native Action Execution** (16 commands)
- Mouse MOVE, WHEEL, PAD actions, VOL, SELECT, CTRL, GLOBAL, KEYBED
- FX pages, FX results, pad results, MAP, RESET
- Firmware dispatches; Helper executes mouse/MIDI/control surfaces

**Firmware→Helper: Plugin Action Routing** (8 commands)
- **ACTION_REGISTER** (0x40): Helper registers plugin + action IDs with firmware
- **ACTION_UNREGISTER** (0x41): Helper unregisters plugin actions
- **ACTION_TRIGGER** (0x42): Firmware requests plugin action execution
- **ACTION_RESULT** (0x43): Helper returns execution status/feedback
- **ACTION_FEEDBACK** (0x44): Helper sends updated state/parameters
- **ACTION_UPDATE** (0x45): Synchronizes action parameters
- **ACTION_DISCOVER** (0x46): Request available plugin actions
- **CAPABILITY_SYNC** (0x47): Synchronizes supported protocol features

**Helper→Firmware: Link management** (7 commands, unchanged)
- HELLO, SNAP_ACK, RESET, SELECT, FX_BEHS, PAD_ACTS, TITLES_UP

**Firmware-local only** (unchanged but recontextualized)
- PING, SNAP_BEGIN/ACK/END, FX_BEGIN/RESULT workflows
- All mouse/encoder/fader processing without vendor commands
- Firmware can use reserved IDs 0x00-0x0F for firmware-local operations

### New Firmware-Local Command Space (0x00-0x0F)
- Reserved for firmware-only operations
- Helper never sends these; Helper's switch has no cases for them
- Firmware uses these for: mouse drag tracking, encoder debounce, fader polling, etc.
- Enables firmware innovation without Helper update

---

## C. Complete Command Inventory (V2)

| Command ID | Direction | Firmware Def | Firmware Handler | Helper Handler | Execution Location | Payload | Response | Status |
|---|---|---|---|---|---|---|---|---|
| **AM_VH_NATIVE_MOVE** (0x11) | F→H | am_hid.h:322 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, accumulates movement | Helper (mouse movement API) | cmd(1) + arg(2: dx int16, arg(3: dy int16) | None | Implemented |
| **AM_VH_NATIVE_WHEEL** (0x13) | F→H | am_hid.h:322 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, accumulates wheel | Helper (wheel API) | cmd(1) + arg(2: wh int16, arg(3: pan int16) | None | Implemented |
| **AM_VH_NATIVE_PAD_GO** (0x20) | F→H | am_hid.h:324 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, pointer to pad position | Helper (pad action) | cmd(1) + arg(2: pad 0-15, arg(3: AM_PA_* mode) | None | Implemented |
| **AM_VH_NATIVE_VOL** (0x82) | F→H | am_hid.h:331 | am_mouse_vh() called in am_mouse_vh_in() line 884-886 | am_mouse_vh_in() receives, am_mouse_vol_in() updates vol[2] | Helper (MIDI volume) | cmd(1) + arg(2: which, arg(3: 0-100%/255:none) | Updates amm.vol | Implemented |
| **AM_VH_NATIVE_FX_BEGIN** (0x25) | F→H | am_hid.h:323 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, starts FX drag workflow | Helper (FX drag) | cmd(1) + arg(2: slot 0-15, arg(3: beh 2 bits) | None | Implemented |
| **AM_VH_NATIVE_RESET** (0x84) | F→H | am_hid.h:332 | am_mouse_vh() called in am_mouse_poll() line 913-919 | am_mouse_vh_in() receives, am_mouse_reset_in() clears state | Helper (reset all) | cmd(1) + arg(2: what bit 0=pads, bit 1=FX) | Clears saved positions/modes | Implemented |
| **AM_VH_NATIVE_SELECT** (0x88) | F→H | am_hid.h:333 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, am_mouse_select_in() processes | Helper (selection) | cmd(1) + arg(2: type 0-4, arg(3: index 0-31) | Updates hsel_fx/hsel_pad/hsel_ctl | Implemented |
| **AM_VH_NATIVE_GLOBAL** (0x8A) | F→H | am_hid.h:332 | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, am_glob_in() updates global settings | Helper (global settings) | cmd(1) + arg(2: curve 2 bits, arg(3: scroll speed, Y invert, mode bits) | Updates curve/scroll/invy/mode | Implemented |
| **AM_VH_PLUGIN_REGISTER** (0x40) | F→H / H→F | am_hid.h (NEW) | am_mouse_vh() calls am_vh_send() (on request from Helper) | am_mouse_vh_in() receives, registers plugin+action in firmware registry | Both | cmd(1) + arg(2: plugin_id_len, arg(3: action_id_len) + plugin_id string + action_id string + version | Firmware stores registry entry; Helper learns available actions | **New** |
| **AM_VH_PLUGIN_UNREGISTER** (0x41) | F→H | am_hid.h (NEW) | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, removes plugin+action from firmware registry | Both | cmd(1) + arg(2: plugin_id_len, arg(3: action_id_len) + strings + version | Firmware removes entry; Helper marks actions UNAVAIL | **New** |
| **AM_VH_PLUGIN_TRIGGER** (0x42) | F→H | am_hid.h (NEW) | am_mouse_vh() calls am_vh_send() | am_mouse_vh_in() receives, routes to registered plugin; plugin executes; returns result | Firmware (routes) → Helper (executes plugin) → Cubase/Nuendo/Ableton | cmd(1) + arg(2: plugin_id_len, arg(3: action_id_len) + plugin_id + action_id + params_count + params data | Returns ACTION_RESULT from Helper | **New** |
| **AM_VH_PLUGIN_RESULT** (0x43) | H→F | am_hid.h (NEW) | N/A (firmware receives from Helper) | am_mouse_vh_in() receives ACTION_RESULT payload, updates firmware state | Firmware | cmd(1) + arg(2: status, arg(3: error_code, arg(4: feedback_data) | Updates display, feedback, profile state | **New** |
| **AM_VH_PLUGIN_FEEDBACK** (0x44) | H→F | am_hid.h (NEW) | N/A | am_mouse_vh_in() receives periodic/on-change feedback from plugin | Firmware | cmd(1) + arg(2: feedback_type, arg(3: feedback_data) | Updates LEDs, displays, control surfaces | **New** |
| **AM_VH_PLUGIN_UPDATE** (0x45) | F→H / H→F | am_hid.h (NEW) | am_mouse_vh() calls am_vh_send() (periodic sync) | am_mouse_vh_in() receives, synchronizes action parameters | Both | cmd(1) + arg(2: action_id_len, arg(3: params_count, arg(3+: param_data) | Firmware updates action state; Helper updates plugin params | **New** |
| **AM_VH_PLUGIN_DISCOVER** (0x46) | H→F | am_hid.h (NEW) | N/A | am_mouse_vh_in() receives, returns list of registered plugin actions | Firmware | cmd(1) + arg(2: request_type, arg(3+: filter_data) | Returns AM_VH_PLUGIN_RESULT with available actions | **New** |
| **AM_VH_CAPABILITY_SYNC** (0x47) | F↔H | am_hid.h (NEW) | am_mouse_vh() / am_mouse_vh_in() | Both send/receive capability bitmap (51 bits: native + plugin support) | Both | cmd(1) + arg(2: bitmap byte 0, arg(3+: bitmap bytes 1-N) | Firmware/Helper update their capability stores; affects command routing | **New** |

### Firmware-Local Only (Recontextualized, 0x00-0x0F)
| Command ID | Notes |
|---|---|
| **AM_VH_FIRMWARE_LOCAL_00-0F** (0x00-0x0F) | Firmware-reserved space for: mouse drag tracking, encoder debounce, fader polling, band tracking, release timers, etc. Helper's `am_mouse_vh_in()` switch has NO cases for 0x00-0x0F; these are never sent to Helper. Firmware operates on them independently. **New in V2** |

### Unhandled / Fallback Behavior (V2)
| Situation | Behavior |
|---|---|
| Unknown command (not in 0x00-0x7F range) | Silently dropped (no forwarding to am_pp_vh_in) — version-gated: v0 Helpers may not understand v1+ commands |
| Plugin action not registered | Firmware marks action UNAVAIL; Helper displays unavailable status; assignments preserved |
| Plugin disconnected | Desktop actions marked UNAVAIL; profile preserves assignments; native actions continue |
| Version mismatch (firmware v0, Helper v1+) | Firmware sends v0 behavior; Helper falls back to native-only mode; plugin actions unavailable |

---

## D. Coupling Assessment (V2)

### 1. Command IDs: Two-Space Decoupling
- **Native space (0x10-0x3F, 0x80-0x8A)**: 22 IDs hardcoded in both firmware and Helper — these are the **established vendor commands**. Changes require coordination but are minimal (22 IDs vs. 51).
- **Plugin space (0x40-0x47)**: 8 new generic commands — **firmware + Helper must both implement**. But once implemented, **new plugin actions do NOT require new command IDs**. Plugin identifiers are data payload.

### 2. Protocol Versioning Enables Decoupling
- **Version 0**: Native actions only — Helper ignores plugin action commands (treats them as unknown, silently drops)
- **Version 1+**: Full plugin action transport — Helper routes to registered plugins
- **Backward compatibility**: Firmware sends version=0; old Helpers behave as before; new Helpers enable plugin routing

### 3. Fixed Report Format with Length Field (FIXED in V2)
- **Byte 2 added as payload length** — enables variable-length plugin action payloads
- **Max payload**: 62 argument bytes (64 - 2 for cmd + seq)
- **Longer payloads**: fragmented across multiple EP3 reports (sequence numbers coordinate)
- **Backward compatibility**: Legacy reports without length byte: firmware checks bit 7 of byte 2; if set, assumes old format (no length field, args start at byte 2); if clear, assumes new format (length byte at byte 2, args at byte 3)

### 4. Unknown Commands Safely Ignored (FIXED in V2)
- **Default dispatch**: silently drops unknown commands (version-gated)
- **No forwarding to am_pp_vh_in()** unless command is recognized native action
- **Error logging** in development builds only

### 5. Helper Can Add New Desktop Actions Without Firmware Changes — CONDITIONALLY (V2)
**YES**, IF:
- Plugin uses **ACTION_REGISTER** + **ACTION_TRIGGER** transport
- Plugin action identifiers are **data**, not command IDs
- Firmware supports version 1+ protocol
- Helper has action registry loaded at startup

**NO**, IF:
- New action requires firmware-owned control surface changes (new native action → new native command ID → firmware + Helper coordination)
- Protocol version is 0 (no plugin transport support)

### 6. Third-Pluging SDK Feasibility (V2): **HIGH**
With protocol versioning + capability discovery + generic plugin action transport, third-party plugins can:
- Register actions at Helper startup
- Be triggered via ACTION_TRIGGER with plugin_id + action_id + parameters
- Return results via ACTION_RESULT
- Provide feedback via ACTION_FEEDBACK
- No firmware update needed for each new plugin action

### 7. Profile Synchronization (V2): **Enabled**
- `.smkProfile` packages contain: manifest, configuration, plugin dependencies
- On load: firmware transfers config; Helper registers plugin actions listed in manifest
- On save: firmware sends current config; Helper packages `.smkProfile` with all dependencies
- Profile compatibility: manifest declares minimum firmware version and protocol version

### Coupling Strength: **MODERATE** (V2)
- **Better than V1**: Protocol versioning + capability discovery + generic plugin transport decouples plugin actions from firmware command IDs
- **Remaining coupling**: 22 native command IDs still coordinated; firmware owns control surface state; Helper must be present for any action execution
- **Best achievable**: Firmware can evolve native actions independently (within 22 ID space); Helper can add plugin actions independently (within plugin transport)

---

## E. Helper SDK Feasibility (V2)

### Existing SDK: **EVOLVING** — New architecture being defined

### What the V2 Design Enables

| Priority | Requirement | Why Needed | V2 Status |
|---|---|---|---|
| **1** | **Protocol version byte** | Enables version-aware behavior; v0 = native only; v1+ = plugin transport | **Defined** in redesign |
| **2** | **Capability discovery** | Firmware/Helper announce supported features; affects command routing | **Defined** (AM_VH_CAPABILITY_SYNC) |
| **3** | **Generic plugin action transport** | ACTION_REGISTER/TRIGGER/RESULT/FEEDBACK/UPDATE/DISCOVER — plugin IDs are data | **Defined** (8 new commands: 0x40-0x47) |
| **4** | **Action registry pattern** | Helper maintains registry of plugin→(plugin_id, action_id, handler); loaded at startup | **Defined** as architectural pattern |
| **5** | **Firmware-local command space (0x00-0x0F)** | Reserve for firmware-only ops; Helper ignores; enables firmware innovation | **Defined** in V2 redesign |
| **6** | **.smkProfile format** | Portable profile packages with manifest, config, plugin dependencies | **Defined** as first-class feature |
| **7** | **Plugin lifecycle management** | Install/remove plugins; mark actions UNAVAIL; preserve assignments | **Defined** as architectural requirement |
| **8** | **Parameter schema** | Structured parameters for plugin actions (count + typed data) | **Defined** in ACTION_TRIGGER payload format |

### Feasibility Assessment (V2): **HIGH FEASIBILITY**

**The V2 design fundamentally solves the SDK problem**:

1. **Protocol versioning** enables backward/forward compatibility
2. **Capability discovery** enables firmware/Helper to negotiate features
3. **Generic plugin action transport** means new plugin actions = new plugin registration, NOT new command IDs
4. **Firmware-local command space** enables firmware innovation without Helper update
5. **.smkProfile** makes profiles portable and plugin-aware

**Estimated effort to implement V2 SDK**:
- Protocol redesign + versioning: ~3-5 days
- 8 new command implementations in firmware + Helper: ~2-3 days
- Action registry pattern in Helper: ~2-3 days
- .smkProfile format + transfer protocol: ~3-4 days
- Testing and documentation: ~3-4 days
- **Total**: ~2 weeks for MVP; ~3-4 weeks for full SDK with sample plugins

### What V2 Enables That V1 Could Not
- ✅ New Helper plugin actions without firmware update
- ✅ Third-party Cubase/Nuendo/Ableton plugins
- ✅ Profile packages with plugin dependencies
- ✅ Backward compatibility with old Helpers
- ✅ Firmware evolution independent of plugin ecosystem
- ✅ Atomic profile loading/unloading

---

## F. Recommended Next Architecture (V2)

### Phase 1: Protocol Redesign (1-2 weeks)
1. **Add protocol version byte** to EP3 reports (reinterpret byte 0)
2. **Add payload length byte** (byte 2) — enables variable-length plugin payloads
3. **Add 8 new generic commands** (0x40-0x47): ACTION_REGISTER, UNREGISTER, TRIGGER, RESULT, FEEDBACK, UPDATE, DISCOVER, CAPABILITY_SYNC
4. **Extend AM_VH_HELLO** with capability bitmap
5. **Reserve 0x00-0x0F** as firmware-local command space

### Phase 2: Firmware Implementation (1 week)
1. Update `am_hid.h` enum: add native space (0x10-0x3F, 0x80-0x8A — recontextualized), plugin space (0x40-0x47), firmware-local (0x00-0x0F)
2. Update `am_hid.c`: `am_vh_tx_one()` supports length byte; `am_vh_rx_take()` parses new format
3. Update `am_mouse.c`:
   - `am_mouse_vh_in()` switch: add cases for 0x40-0x47; add default that silently drops unknown (version-gated)
   - `am_mouse_poll()`: capability sync, version checking
   - Firmware-local ops use 0x00-0x0F space
4. Update `am_main.c`: version checking in main loop

### Phase 3: Helper Implementation (1 week)
1. Update Helper's `am_mouse_vh_in()`:
   - Cases for 0x40-0x47 plugin commands
   - Action registry: load at startup, add/remove plugins dynamically
   - Plugin discovery and routing
2. Implement .smkProfile format parser/serializer
3. Profile transfer service: send/receive profiles via EP3
4. Plugin lifecycle: install/remove, mark UNAVAIL, preserve assignments

### Phase 4: Profile System (3-5 days)
1. Define `.smkProfile` manifest.json schema
2. Profile packaging: configuration files, plugin dependencies, metadata
3. Load workflow: validate → transfer → activate
4. Save workflow: request → package → save
5. Compatibility checks: firmware version, protocol version, plugin availability

### Phase 5: Testing and Documentation (1 week)
1. Command round-trip tests for all 0x40-0x47 commands
2. Plugin registration/discovery/unregistration tests
3. Profile load/save/transfer tests
4. Version compatibility tests (v0 vs v1+)
5. Documentation: SDK spec, command reference, protocol format

### Priority Order for V2 Implementation
1. **Protocol version byte + length byte** (enables everything else) — highest value
2. **8 generic plugin commands** (ACTION_REGISTER→CAPABILITY_SYNC) — core SDK infrastructure
3. **Firmware-local command space (0x00-0x0F)** — enables firmware innovation
4. **Action registry pattern in Helper** — enables plugin loading/unloading
5. **.smkProfile format + transfer** — portable profiles with plugin dependencies
6. **Version compatibility and fallback behavior** — backward compatible with v0 Helpers
7. **Full SDK documentation and sample plugins** — complete the ecosystem

---

## G. Prioritized Gaps (V2)

### Gap 1: No Protocol Versioning (REVISED — NOW REQUIRED)
- **What**: Version byte needed to enable v0/native-only and v1+/plugin transport modes
- **Impact**: Without versioning, old Helpers can't safely coexist with new protocol; no backward compatibility
- **Fix**: Add 1-byte protocol version to EP3 reports (reinterpret byte 0 as `(version << 4) | cmd_id`)
- **Evidence**: Original audit found no version byte; `am_vh_proto` is for IF2 mouse protocol, not vendor HID
- **Effort**: ~2 days (add version byte, update all report send/receive paths)

### Gap 2: Fixed Report Format, No Length Field (REVISED — NOW FIXED IN V2)
- **What**: Cannot extend payload for plugin actions without breaking byte-identical assumption
- **Impact**: Plugin action payloads cannot vary; JSON or structured data cannot be transported
- **Fix**: Add 1-byte payload length after sequence number (byte 2 = length, bytes 3+ = args)
- **Evidence**: Original audit: "Fixed 64-byte report format with no length field"
- **Effort**: ~1 day (reposition args, add length byte, update all payload constructions)

### Gap 3: No Generic Plugin Action Transport (REVISED — NOW DEFINED)
- **What**: Every new plugin action requires new firmware command ID
- **Impact**: Hard coupling; every new DAW/plugin = firmware update
- **Fix**: 8 generic commands (ACTION_REGISTER→CAPABILITY_SYNC) with plugin/action IDs as data payload
- **Evidence**: Original audit: "51 hardcoded command IDs; any new ID requires firmware update"
- **Effort**: ~2 days (define 8 new commands, implement dispatch, add payload format)

### Gap 4: No Capability Discovery (REVISED — NOW DEFINED)
- **What**: Firmware always sends all commands; Helper cannot declare supported subset
- **Impact**: Bandwidth waste; no way for third-party plugins to know what's supported
- **Fix**: Extend AM_VH_HELLO with 51-bit capability bitmap; add AM_VH_CAPABILITY_SYNC
- **Evidence**: Original audit: "No capability discovery; Helper cannot announce supported commands"
- **Effort**: ~2 days (extend HELLO payload, add capability sync command, update firmware/Helper)

### Gap 5: Unknown Commands Not Safely Ignored (REVISED — NOW FIXED)
- **What**: Default dispatch forwards to am_pp_vh_in(); risk of misinterpretation
- **Impact**: Stale/unknown commands could be misinterpreted by PATCH pages handler
- **Fix**: Silently drop unknown commands (version-gated); add error logging for development
- **Evidence**: Original audit: "am_mouse_vh_in() default case forwards to am_pp_vh_in()"
- **Effort**: ~0.5 days (change one dispatch path)

### Gap 6: Helper Cannot Announce Supported Commands (REVISED — NOW DEFINED)
- **What**: Firmware always sends all 51 commands; Helper cannot declare subset
- **Impact**: No way for third-party plugins to know what the Helper supports
- **Fix**: Capability bitmap in HELLO + CAPABILITY_SYNC command
- **Evidence**: Original audit: "Helper cannot announce supported commands"
- **Effort**: ~2 days (extend protocols, update both firmware and Helper)

### Gap 7: No Firmware-Local Command Space (REVISED — NOW DEFINED IN V2)
- **What**: All command IDs shared between firmware and Helper; firmware features require Helper coordination
- **Impact**: Firmware cannot innovate without Helper update
- **Fix**: Reserve 0x00-0x0F as firmware-local; Helper's switch has no cases; firmware uses freely
- **Evidence**: Original audit: "No reservation mechanism for firmware-local commands"
- **Effort**: ~1 day (update enum, update Helper switch, update firmware usage)

### Gap 8: No Profile as First-Class Entity (NEW in V2)
- **What**: No portable profile format; configuration scattered across .ini files; no plugin dependency tracking
- **Impact**: Users can't share profiles; plugin availability not tied to profile; not portable between devices
- **Fix**: Define .smkProfile format with manifest.json, configuration, plugin dependencies, metadata
- **Evidence**: Original audit: no profile system discussed; configuration in .ini files only
- **Effort**: ~3-4 days (define manifest schema, packaging, transfer protocol, Helper firmware integration)

### Gap 9: Helper Action Registry Missing (NEW in V2)
- **What**: All actions hardcoded in switch statement; no dynamic dispatch; no plugin registration
- **Impact**: New plugin actions require Helper rebuild; no extension points
- **Fix**: Implement action registry pattern loaded at startup; supports dynamic add/remove
- **Evidence**: Original audit: "switch statement; new commands require Helper update"
- **Effort**: ~2-3 days (registry pattern, dynamic plugin loading, UNAVAIL handling)

### Gap 10: Plugin Lifecycle Not Designed (NEW in V2)
- **What**: No concept of plugin install/remove; actions either available or not; no state preservation
- **Impact**: Removing a plugin breaks assignments; no way to mark actions UNAVAIL safely
- **Fix**: Design plugin lifecycle: install → register → available; remove → unregister → mark UNAVAIL; preserve assignments
- **Evidence**: Original audit: no plugin lifecycle discussed
- **Effort**: ~2-3 days (lifecycle management, UNAVAIL state, assignment preservation)

---

## FINAL ANSWER (V2): Can Helper Evolve Independently?

**YES — with the V2 architecture design.**

The original protocol (V1) cannot support independent Helper evolution. But the **V2 redesign** explicitly enables it through these architectural changes:

### V2 Enables Independent Evolution Because:

1. **Protocol versioning** (1 byte in EP3 reports) — enables v0/native-only mode and v1+/plugin transport mode. Backward compatible: old Helpers work with new firmware (native actions only); new Helpers get plugin transport with old firmware (native only).

2. **Generic plugin action transport** (8 commands: ACTION_REGISTER→CAPABILITY_SYNC) — plugin action identifiers are **data payload**, not firmware command IDs. New plugin actions = new plugin registration, NOT new firmware command IDs. **No firmware update required for each new plugin.**

3. **Capability discovery** (bitmap in HELLO + CAPABILITY_SYNC) — Firmware and Helper announce supported features. Firmware skips/drops unsupported plugin actions. Helper avoids sending unsupported commands.

4. **Firmware-local command space (0x00-0x0F)** — Firmware can use these IDs for mouse drag tracking, encoder debounce, fader polling, etc. **Helper never sends these; Helper's switch has no cases.** Firmware innovation without Helper update.

5. **.smkProfile as first-class entity** — portable packages with manifest, configuration, and plugin dependencies. On load: firmware transfers config; Helper registers listed plugin actions. Missing plugins → mark UNAVAIL, preserve assignments.

6. **Action registry pattern in Helper** — replaces hardcoded switch statement. loaded at startup; supports dynamic add/remove of plugins. New plugins → register → available; remove → unregister → UNAVAIL.

### What Still Requires Coordination
- **Native action changes**: Within the 22 native command IDs (0x10-0x3F, 0x80-0x8A) — still require firmware + Helper coordination for changes
- **Control surface state**: Firmware owns active configuration; Helper synchronizes but cannot independently change firmware state without native commands
- **Protocol version mismatches**: Firmware v0 + Helper v1+ → native-only mode; plugin actions unavailable (graceful degradation, not failure)

### Smallest Architectural Change to Enable Independent Evolution (V2)

**Implement the V2 protocol redesign** as described above. The critical path is:

1. Add protocol version byte + payload length byte to EP3 reports (~2 days)
2. Add 8 generic plugin commands (ACTION_REGISTER→CAPABILITY_SYNC) (~2 days)  
3. Reserve 0x00-0x0F as firmware-local space (~1 day)
4. Implement action registry in Helper (~2-3 days)
5. Define .smkProfile format and transfer protocol (~3-4 days)

**Total critical path: ~1.5 weeks**

With these changes, **third-party plugins can be developed, installed, and removed without any firmware rebuild**. The Helper handles plugin discovery, registration, routing, and lifecycle. Profiles are portable packages that bring their own plugin dependencies.

**Without V2**: Every new Helper plugin action requires firmware update. **With V2**: Plugin actions are decoupled from firmware command IDs; only the Helper needs to be updated.

---