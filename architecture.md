# ARBI MIDI CTRL — V2 Architecture
## Plugin SDK, Third-Party Integration, and Portable Profile System

**Document:** `architecture.md`  
**Project:** ARBI MIDI CTRL — SMK37 Elite  
**Architecture:** V2 — Plugin SDK Enabled  
**Status:** Proposed Architecture / Implementation Specification

---

## 1. Executive Summary

ARBI MIDI CTRL V2 transforms the SMK37 firmware and ARBI Helper into an extensible control-surface platform.

V1 relies on a fixed set of vendor command IDs. Adding a new desktop action requires firmware changes because the firmware and Helper communicate through predefined command identifiers.

V2 introduces generic plugin action transport, protocol versioning, capability discovery, dynamic action registration, a third-party Helper Plugin SDK, and portable `.smkProfile` packages.

**Core principle:** The firmware owns the control surface and action system. The Helper owns desktop integration and plugin execution. Plugins extend the available actions without requiring firmware modifications.

### Goals

1. Allow third-party developers to create Helper plugins.
2. Add desktop actions without assigning a new firmware command ID for each action.
3. Preserve firmware ownership of physical controls and action assignments.
4. Support native firmware actions and desktop plugin actions through one action model.
5. Introduce protocol versioning and capability negotiation.
6. Support dynamic plugin registration and removal.
7. Support portable `.smkProfile` packages.
8. Provide reliable profile save, load, validation, and rollback.
9. Preserve V1 functionality where practical.
10. Allow firmware and plugin ecosystems to evolve independently.

### Expected user workflow

- Install ARBI Helper and a third-party plugin.
- Connect an SMK37.
- Discover plugin actions.
- Assign actions to physical controls.
- Save the configuration as a `.smkProfile`.
- Load the profile on another compatible SMK37.
- Use plugin actions without rebuilding firmware.

---

## 2. V1 and V2 Comparison

This comparison represents the reported audit findings and proposed V2 design.

| Aspect | V1 | V2 |
|---|---|---|
| Command IDs | 51 hardcoded vendor commands | Native and generic transport command spaces |
| Protocol version | None | Explicit versioning |
| Plugin actions | Require new firmware command IDs | Generic action transport |
| Action identity | Firmware-defined command | Plugin/action identifiers as data |
| Unknown commands | Forwarded to existing handler; potential misinterpretation | Version- and capability-gated handling |
| Capability discovery | None | HELLO capability bitmap and synchronization |
| Payload | Fixed 64-byte report | Length-aware payload and fragmentation |
| Firmware-local operations | Shared vendor command space | Reserved firmware-local command space |
| Profiles | Configuration distributed across `.ini` files | Packaged `.smkProfile` |
| Plugin availability | Fixed integration assumptions | Dynamic registration and availability state |
| Third-party SDK | Protocol barriers | Generic registration and execution model |

The V2 column describes the target architecture, not features already verified as implemented.

---

## 3. Ownership Boundaries

### 3.1 SMK37 Firmware

The firmware owns:

- Physical control input.
- Knob and fader assignments.
- Button and encoder behavior.
- Banks and pages.
- Action identities and assignments.
- Native action execution.
- Multi-action sequencing.
- Device display and feedback.
- Device-side profile configuration.
- Plugin action references.
- Availability state.
- Device capability reporting.

The firmware remains the authoritative owner of the control surface. It does not execute desktop plugin code or need to understand the internal implementation of a Windows application.

### 3.2 ARBI Helper

The Helper owns:

- Device connection management and USB vendor communication.
- Protocol negotiation and capability discovery.
- Plugin discovery, loading, and lifecycle.
- Action registration and plugin action routing.
- Desktop application integration.
- Profile import, export, and validation.
- Configuration transfer.
- Synchronization between firmware and plugins.

The Helper is the desktop host for the plugin ecosystem.

### 3.3 Third-Party Plugins

Plugins own:

- Application-specific commands.
- Desktop integration and application communication.
- Application state queries.
- Plugin-specific parameter validation.
- Execution results.
- Application-specific feedback.

Examples include Cubase Track Select, Cubase Mixer Control, Nuendo Transport, Ableton Clip Launch, Premiere Timeline Control, and custom application commands.

Plugins do not directly modify firmware configuration storage. They use the Helper's documented APIs.

---

## 4. System Architecture

```text
                         SMK37 CONTROL SURFACE
+-------------------------------------------------------------+
|                         FIRMWARE                            |
|  Physical Controls                                          |
|       |                                                     |
|       v                                                     |
|  Control Input / Event Processing                           |
|       |                                                     |
|       v                                                     |
|  Action Assignment System                                   |
|       |                                                     |
|       +----------------------+                              |
|       |                      |                              |
|       v                      v                              |
|  Native Action Engine   Plugin Action Dispatcher            |
|       |                      |                              |
|       v                      v                              |
|  Native Execution       Generic Vendor Transport            |
|                              |                              |
|  Profile Configuration      |                              |
|  Display / Feedback         |                              |
+------------------------------|------------------------------+
                               |
                         USB EP3 Vendor Link
                               |
                               v
+-------------------------------------------------------------+
|                       ARBI HELPER                            |
|  Device Manager                                              |
|  Protocol Manager                                            |
|  Capability Manager                                          |
|  Profile Manager                                             |
|  Action Registry                                             |
|  Plugin Manager                                              |
|  Action Router                                               |
|  Plugin Host                                                 |
+------------------------------|------------------------------+
                               |
                 +-------------+-------------+
                 |             |             |
                 v             v             v
             Cubase         Nuendo       Ableton
             Plugin         Plugin       Plugin
                 |             |             |
                 v             v             v
             Desktop Application Integrations
```

---

## 5. Protocol V2

### 5.1 Required capabilities

The V2 protocol must support:

1. Explicit protocol versioning.
2. Command identification.
3. Sequence coordination.
4. Payload length.
5. Variable-length logical messages.
6. Fragmentation and reassembly.
7. Capability discovery.
8. Generic plugin action transport.
9. Firmware-local operations.
10. Backward compatibility and graceful degradation.

The existing USB EP3 transport uses a fixed 64-byte report. V2 must preserve the physical report constraint while allowing larger logical messages.

### 5.2 Header design correction

The initial proposal describes:

```c
header = (version << 4) | cmd_id;
```

This is insufficient for the complete proposed command allocation. A four-bit command field provides only 16 command values per protocol version. It cannot represent 22 native commands, 8 plugin transport commands, and 16 firmware-local operations in the same command namespace.

**Recommended framing:** separate protocol version and command ID.

| Field | Size | Purpose |
|---|---:|---|
| Protocol version | 1 byte | Protocol generation |
| Command ID | 1 byte | Command identifier |
| Sequence ID | 1 byte | Message/fragment coordination |
| Payload length | 1 byte | Number of valid payload bytes |
| Payload | 60 bytes | Command arguments |

```text
Byte 0       Protocol Version
Byte 1       Command ID
Byte 2       Sequence ID
Byte 3       Payload Length
Byte 4-63    Payload
```

Maximum payload per report: **60 bytes**, not 62.

This is a proposed framing design. It must be checked against the existing EP3 USB report implementation before becoming a firmware contract.

### 5.3 Version handling

Suggested compatibility model:

- V0: Existing legacy/native protocol behavior.
- V1: Versioned generic plugin transport and capability negotiation.
- Future versions: Additional features negotiated through capability discovery.

The implementation must document how legacy reports are identified and how the Helper distinguishes them from V2 reports. Versioning must not silently reinterpret an existing report format.

### 5.4 Command namespace

The audit proposes three command spaces:

- Native actions: 22 commands.
- Generic plugin transport: 8 commands.
- Firmware-local commands: 16 reserved values (`0x00–0x0F`).

The exact numerical allocation of native commands and the compatibility mapping must be documented before implementation.

| Command | ID | Purpose |
|---|---:|---|
| ACTION_REGISTER | 0x40 | Register plugin actions with firmware |
| ACTION_UNREGISTER | 0x41 | Remove plugin actions and mark them unavailable |
| ACTION_TRIGGER | 0x42 | Request execution of a plugin action |
| ACTION_RESULT | 0x43 | Return execution result |
| ACTION_FEEDBACK | 0x44 | Update state, LEDs, and displays |
| ACTION_UPDATE | 0x45 | Synchronize action parameters |
| ACTION_DISCOVER | 0x46 | Request available plugin actions |
| CAPABILITY_SYNC | 0x47 | Synchronize firmware and Helper capabilities |

Firmware-local range:

```text
0x00–0x0F
```

These commands are reserved for operations that do not require Helper execution. The Helper must not misinterpret them as plugin requests.

The final command namespace must specify direction, ownership, version requirements, payload format, response, timeout behavior, and unknown-command behavior.

### 5.5 Unknown commands

Unknown or unsupported commands must not be forwarded to arbitrary existing handlers.

Recommended handling:

1. Check protocol version.
2. Check command namespace.
3. Check negotiated capabilities.
4. Validate payload length.
5. Dispatch only to a recognized handler.
6. Ignore or reject unsupported commands safely.

The protocol must define when an unsupported command is silently discarded and when a structured error response is appropriate.

### 5.6 Fragmentation and reassembly

A single EP3 report cannot carry every plugin configuration or profile-transfer payload. V2 therefore requires fragmentation.

Recommended logical fields:

- Message sequence ID.
- Fragment index.
- Fragment count or final-fragment indicator.
- Payload length.
- Message type.
- Transfer identifier where necessary.

Required behaviors:

- Detect missing and duplicate fragments.
- Reject invalid fragment order where ordering is required.
- Detect incomplete messages.
- Enforce maximum logical message size.
- Apply transfer timeouts.
- Prevent stale fragments from entering a later transaction.
- Support cancellation and transfer status.
- Verify final message integrity.

A CRC or equivalent integrity check should be considered for multi-report transfers. The fragmentation format must be finalized before profile transfer is implemented.

---

## 6. Capability Discovery and Negotiation

### 6.1 Purpose

Firmware and Helper must identify which features are available on both sides. This prevents a newer Helper from sending unsupported commands to older firmware and allows newer firmware to operate with a limited Helper.

### 6.2 HELLO handshake

On connection:

1. Firmware announces its protocol version.
2. Firmware announces supported native features.
3. Helper responds with its protocol version.
4. Helper announces supported generic transport features.
5. Both sides exchange capability information.
6. Helper determines which plugin actions can be registered.
7. Device enters the appropriate operating mode.

The V2 audit proposes extending HELLO with a capability bitmap.

### 6.3 Capability model

Capabilities should cover protocol version, native action support, plugin action transport, fragmentation, profile transfer, feedback, display, configuration storage, and optional hardware features.

A capability bitmap is suitable for compact negotiation. The bitmap must be versioned, and existing bit meanings must never change.

### 6.4 Graceful degradation

If the Helper does not support required V2 capabilities:

- Native actions continue to operate.
- Plugin actions remain unavailable.
- Existing assignments are preserved where possible.
- Unsupported profile features are reported.
- A firmware upgrade is not forced merely because a plugin is unavailable.

The target behavior is native-only operation rather than complete device failure.

---

## 7. Action System

### 7.1 Native Action SDK

Native actions execute directly in firmware.

| Action | Execution |
|---|---|
| Mouse MOVE | Firmware |
| Mouse WHEEL | Firmware |
| Mouse PAD | Firmware |
| VOL | Firmware |
| SELECT | Firmware |
| CTRL | Firmware |
| GLOBAL | Firmware |
| KEYBED | Firmware |
| MIDI CC | Firmware |
| MIDI Note | Firmware |
| MCU | Firmware |
| HUI | Firmware |
| Multi Actions | Firmware |

The exact action inventory must be reconciled with the existing implementation.

Native action responsibilities:

- Define action identity and parameters.
- Validate parameter values.
- Handle trigger events.
- Execute the operation.
- Provide device-side feedback.
- Persist configuration.
- Report availability.

Native actions must not require a Helper plugin for ordinary operation.

### 7.2 Helper Plugin SDK

The Helper Plugin SDK provides desktop-executed actions such as Cubase Track Select, Cubase Mixer Control, Nuendo Transport, Ableton Clip Launch, Premiere Timeline Control, and custom desktop commands.

The firmware stores the plugin action assignment and parameters.

Execution flow:

1. Firmware identifies the assigned action.
2. Firmware sends ACTION_TRIGGER.
3. Helper resolves the action handle.
4. Helper routes the request to the owning plugin.
5. Plugin performs the desktop operation.
6. Plugin returns a result.
7. Helper sends ACTION_RESULT or ACTION_FEEDBACK.
8. Firmware updates the appropriate state or display.

### 7.3 Shared action definition

Both SDKs should use a common conceptual action model:

```text
ActionDefinition
    action_id
    display_name
    description
    category
    execution_type
    parameter_schema
    feedback_schema
    availability
    version
```

`execution_type` distinguishes native firmware actions from Helper plugin actions. This distinction should not change how users assign actions to physical controls.

### 7.4 Action assignment

The firmware owns the assignment between physical controls and actions.

Example logical representation:

```text
Control:
    type: encoder
    bank: A
    index: 1

Assignment:
    action: com.arbi.cubase/track.select
    parameters:
        track: 4
        mode: 1
```

This is not the final wire format. The Helper resolves the plugin action identity to a compact transport handle.

---

## 8. Generic Plugin Action Transport

### 8.1 Design principle

Plugin identity and action identity are data, not command IDs. A new plugin action should not require a new firmware command identifier.

### 8.2 Stable plugin and action identities

Examples:

```text
com.arbi.cubase
com.arbi.nuendo
com.arbi.ableton
com.arbi.premiere
```

Action identifiers:

```text
track.select
track.mute
track.solo
transport.play
transport.stop
clip.launch
timeline.seek
```

### 8.3 Compact transport handles

Long identifiers should not be repeated in every real-time report.

- Helper and profile layer: readable plugin IDs and action IDs.
- Firmware transport layer: compact numeric handles assigned during registration.

Example:

```text
Plugin ID: com.arbi.cubase
Action ID: track.select
plugin_handle = 12
action_handle = 4
```

Numeric handles are runtime references. They must not replace stable identities in profile files. Registration must define handle assignment, persistence, invalidation, and recovery after reconnection.

### 8.4 ACTION_REGISTER

Registers a plugin and its supported actions with firmware. Registration should include plugin identity/version, action identity/version, parameter schema reference, feedback capabilities, and availability. Registration must be repeatable without creating duplicates.

### 8.5 ACTION_UNREGISTER

Removes runtime availability. When a plugin is removed or disconnected:

- Mark its actions UNAVAIL.
- Preserve assignments and parameter configuration.
- Do not execute invalid desktop operations.
- Allow inspection and reassignment.

Unregistration must not erase saved profile assignments.

### 8.6 ACTION_TRIGGER

Requests execution of a registered plugin action. The message must identify the action handle, instance or control context where required, trigger type, parameter reference or payload, and request sequence.

### 8.7 ACTION_RESULT

Returns execution status. Suggested states:

- SUCCESS
- FAILED
- BUSY
- UNAVAILABLE
- INVALID_PARAMETERS
- TIMEOUT
- UNSUPPORTED

The final protocol must define error codes and behavior.

### 8.8 ACTION_FEEDBACK

Sends state changes to firmware, including LED state, button state, display text, encoder value, meter value, application state, and action availability.

Feedback must be capability-aware.

### 8.9 ACTION_UPDATE

Synchronizes parameters after assignment or configuration changes. Firmware remains the owner of control assignments; Helper and plugin receive relevant parameter updates.

### 8.10 ACTION_DISCOVER

Requests available plugin actions. Discovery should support full discovery, plugin-specific discovery, action-specific lookup, and refresh after plugin installation or removal.

### 8.11 CAPABILITY_SYNC

Synchronizes protocol support, generic action transport, native action support, feedback capabilities, fragmentation, profile transfer, and optional device features.

---

## 9. Third-Party Helper Plugin Developer Readiness

The protocol alone is not a third-party SDK. Developers need a documented and stable way to build, install, debug, distribute, and maintain plugins. V2 must therefore include a public-facing Helper Plugin SDK.

### 9.1 Developer experience

A third-party developer should be able to:

1. Install the ARBI Helper SDK.
2. Create a plugin project.
3. Declare plugin metadata.
4. Define actions.
5. Define parameter schemas.
6. Implement action execution.
7. Return results and feedback.
8. Test without physical hardware.
9. Package the plugin.
10. Install it into ARBI Helper.

A plugin should not require firmware source access, firmware rebuilding, direct USB protocol implementation, modification of Helper internals, or knowledge of low-level EP3 framing.

The Helper SDK must abstract those details.

### 9.2 Plugin package

Recommended package structure:

```text
com.arbi.cubase.plugin
│
├── manifest.json
├── plugin entry point
├── actions/
│   ├── track_select
│   ├── track_mute
│   └── transport
├── schemas/
│   ├── track_select.schema.json
│   └── transport.schema.json
├── assets/
│   └── icons/
└── documentation/
    └── README.md
```

The package format and executable model remain implementation decisions. The architecture should not require every plugin to use the same programming language. The Helper can expose a supported plugin runtime or process interface.

### 9.3 Plugin manifest

Illustrative manifest:

```json
{
  "schema_version": 1,
  "plugin_id": "com.arbi.cubase",
  "name": "Cubase Integration",
  "version": "1.0.0",
  "author": "Developer Name",
  "description": "Cubase control-surface integration",
  "minimum_helper_version": "2.0.0",
  "minimum_protocol_version": 1,
  "actions": [
    {
      "action_id": "track.select",
      "name": "Track Select",
      "version": "1.0.0",
      "parameter_schema": "schemas/track_select.schema.json"
    },
    {
      "action_id": "track.mute",
      "name": "Track Mute",
      "version": "1.0.0"
    }
  ]
}
```

This is a proposed schema example, not an implemented format.

### 9.4 Plugin lifecycle

```text
NOT_INSTALLED
      |
      v
INSTALLED
      |
      v
VALIDATING
      |
      v
LOADING
      |
      v
REGISTERING
      |
      v
AVAILABLE
      |
      +----------+
      |          |
      v          v
 DISABLED    UNLOADING
                 |
                 v
             UNAVAILABLE
```

The lifecycle must define installation, validation, loading, registration, execution, disablement, unregistration, unloading, failure recovery, upgrade, and removal.

### 9.5 Plugin Host responsibilities

The Helper Plugin Host should provide plugin discovery/loading/unloading, action registration, parameter validation, execution routing, result and feedback handling, logging, error reporting, version checks, and isolation where practical.

A plugin must not be able to corrupt device communication by blocking the main transport loop.

### 9.6 Proposed SDK API

Conceptual TypeScript interface:

```typescript
interface ArbiPlugin {
    initialize(context: PluginContext): Promise<void>;
    getManifest(): PluginManifest;
    getActions(): PluginActionDefinition[];
    execute(
        actionId: string,
        parameters: Record<string, unknown>,
        context: ActionContext
    ): Promise<ActionResult>;
    shutdown(): Promise<void>;
}
```

Supporting interfaces:

```typescript
interface PluginContext {
    logger: Logger;
    application: ApplicationService;
    feedback: FeedbackService;
    settings: SettingsService;
}

interface PluginActionDefinition {
    actionId: string;
    name: string;
    description?: string;
    parameters: ParameterSchema;
    feedback?: FeedbackSchema;
}

interface ActionContext {
    requestId: string;
    pluginId: string;
    actionId: string;
    instanceId?: number;
}

interface ActionResult {
    success: boolean;
    status: string;
    message?: string;
    feedback?: Record<string, unknown>;
}
```

These are API design examples, not implemented interfaces.

### 9.7 Parameter schema

Supported types should include integer, number, boolean, string, enumeration, range, object, and optional values.

Example:

```json
{
  "type": "object",
  "properties": {
    "track": {
      "type": "integer",
      "minimum": 1,
      "maximum": 1000
    },
    "mode": {
      "type": "enum",
      "values": ["select", "add", "exclusive"]
    }
  },
  "required": ["track"]
}
```

The final schema must support compact transport serialization while retaining readable representations in the Helper and profile.

### 9.8 Execution and threading

The Helper must not block USB communication while a plugin performs a slow desktop operation.

1. Device transport receives ACTION_TRIGGER.
2. Helper validates the request.
3. Action Router queues execution.
4. Plugin executes asynchronously.
5. Result returns to the Action Router.
6. Helper sends ACTION_RESULT.
7. Feedback is sent separately when necessary.

The protocol must define request timeouts and cancellation.

### 9.9 Plugin security

The SDK should provide plugin identity validation, package integrity checks, permission declarations, explicit installation consent, logging, controlled access to Helper services, no unrestricted direct access to firmware configuration storage, and clear removal behavior.

The security model must be documented before public third-party distribution.

### 9.10 Developer tools

The SDK should eventually provide:

- Plugin template.
- Manifest validator.
- Schema validator.
- Mock device.
- Simulated action trigger and feedback.
- Protocol logger.
- Plugin test harness.
- Sample Cubase plugin.
- Sample generic desktop plugin.
- Developer documentation.
- Compatibility test suite.

A mock device is important because developers should not need physical SMK37 hardware to begin development.

### 9.11 Third-party readiness criteria

The SDK is not ready for public release until:

- [ ] Plugin manifest format is stable.
- [ ] Plugin lifecycle is documented.
- [ ] Action registration is implemented.
- [ ] Action execution is implemented.
- [ ] Parameter schemas are validated.
- [ ] Results and feedback are supported.
- [ ] Plugin version compatibility is enforced.
- [ ] Plugin failures do not crash the Helper.
- [ ] Plugin installation and removal are supported.
- [ ] Mock device is available.
- [ ] Sample plugin builds and runs.
- [ ] Third-party documentation is complete.
- [ ] A plugin can be developed without changing firmware.

---

## 10. ARBI Helper Architecture

The Helper should be structured as independent services.

### Device Manager

- Detect SMK37.
- Connect and disconnect.
- Track device identity.
- Manage USB communication.
- Handle reconnection.

### Protocol Manager

- Identify protocol version.
- Encode and decode reports.
- Validate headers.
- Dispatch commands.
- Manage fragmentation and sequence IDs.
- Handle timeouts.

### Capability Manager

- Receive device capabilities.
- Advertise Helper capabilities.
- Negotiate available features.
- Maintain compatibility state.

### Action Registry

- Store native and plugin action definitions.
- Resolve action identities.
- Allocate runtime handles.
- Track availability.

### Plugin Manager

- Discover installed plugins.
- Validate packages.
- Load and unload plugins.
- Register and unregister actions.
- Manage plugin versions and errors.

### Action Router

- Receive ACTION_TRIGGER.
- Resolve target action.
- Validate parameters.
- Route to the correct execution engine.
- Return results and route feedback.

### Profile Manager

- Import and export `.smkProfile`.
- Validate profile manifests.
- Resolve plugin dependencies.
- Transfer configuration.
- Manage activation transactions.
- Preserve backups.

### Feedback Manager

- Route plugin feedback to the device.
- Synchronize LEDs and displays.
- Validate hardware capabilities.
- Prevent stale feedback from overwriting newer state.

---

## 11. Profile System — `.smkProfile`

### 11.1 First-class profile entity

A profile is a complete portable representation of a control-surface configuration.

It contains profile metadata, firmware and protocol requirements, action and control assignments, bank and page configuration, plugin dependencies, plugin-specific settings, display assets, icons, and other required resources.

The profile must not depend on individual `.ini` files being manually copied.

### 11.2 Package structure

```text
cubasepro16.smkProfile
│
├── manifest.json
├── profile.ini
├── actions.ini
├── controls.ini
├── banks.ini
├── pages.ini
├── display.ini
├── midi.ini
├── mackie.ini
├── mouse.ini
├── macros.ini
│
├── plugins/
│   └── cubase/
│       └── cubase_actions.ini
│
└── assets/
    └── icons/
```

The exact configuration inventory must be reconciled with the existing firmware implementation. ZIP is a reasonable candidate archive format, but the final container format must be selected and versioned.

### 11.3 Profile manifest

Illustrative manifest:

```json
{
  "schema_version": 1,
  "profile_id": "com.arbi.profile.cubasepro16",
  "name": "Cubase Pro 16",
  "version": "1.0.0",
  "description": "Cubase Pro 16 control-surface profile",
  "firmware_min": "2.0.0",
  "protocol_min": 1,
  "plugins": [
    {
      "plugin_id": "com.arbi.cubase",
      "version_min": "1.0.0",
      "required": true,
      "actions": [
        "track.select",
        "track.mute",
        "track.solo",
        "transport.play"
      ]
    }
  ],
  "files": [
    "profile.ini",
    "actions.ini",
    "controls.ini",
    "banks.ini",
    "pages.ini"
  ]
}
```

The final manifest should include integrity information for packaged files.

### 11.4 Profile load workflow

1. User selects a `.smkProfile` in ARBI Helper.
2. Helper validates the archive.
3. Helper reads `manifest.json`.
4. Helper checks firmware compatibility.
5. Helper checks protocol compatibility.
6. Helper validates configuration files.
7. Helper checks plugin dependencies.
8. Helper identifies unavailable plugins.
9. Helper stages configuration on the device.
10. Helper transfers configuration.
11. Firmware validates staged configuration.
12. Helper registers available plugin actions.
13. Firmware and Helper synchronize capabilities and action handles.
14. Firmware commits the new configuration.
15. Display and control assignments refresh.
16. Helper reports successful activation.

Missing optional plugins should not prevent profile loading.

Missing required plugins should produce a clear warning and follow a documented policy. Preferred behavior is to preserve their assignments as UNAVAIL rather than silently deleting them.

### 11.5 Profile save workflow

1. User chooses Save Profile in ARBI Helper.
2. Helper requests current configuration from SMK37.
3. Firmware returns all supported configuration sections.
4. Helper retrieves current action assignments.
5. Helper retrieves plugin action identities and dependencies.
6. Helper gathers plugin-specific profile settings.
7. Helper gathers required assets.
8. Helper generates `manifest.json`.
9. Helper validates the package.
10. Helper packages the profile.
11. User chooses filename and save location.

Example filename: `cubasepro16.smkProfile`.

The profile should represent the actual device configuration, not an unsynchronized local Helper copy.

### 11.6 Transactional profile activation

Profile loading must be atomic from the user's perspective.

```text
CURRENT PROFILE
      |
      v
PREPARE NEW CONFIGURATION
      |
      v
TRANSFER TO INACTIVE STORAGE
      |
      v
VALIDATE CONFIGURATION
      |
      v
RESOLVE PLUGIN DEPENDENCIES
      |
      v
REGISTER AVAILABLE ACTIONS
      |
      v
COMMIT NEW CONFIGURATION
      |
      v
ACTIVATE NEW PROFILE
```

On failure:

```text
ABORT TRANSACTION
      |
      v
PRESERVE CURRENT CONFIGURATION
      |
      v
REPORT FAILURE
```

The implementation must determine whether the existing flash layout supports inactive staging and rollback. If not, a safe alternative must be designed before enabling transactional loading.

### 11.7 Profile portability

A `.smkProfile` should be portable between compatible SMK37 devices.

The profile stores stable identities, not runtime plugin handles.

When loaded on another computer:

1. Helper reads plugin dependencies.
2. Helper checks installed plugins.
3. Helper registers available actions.
4. Helper preserves missing actions as UNAVAIL.
5. User can install missing plugins later.
6. The profile can be saved again without losing unavailable assignments.

### 11.8 Profile Manager interface

The Helper should provide Load Profile, Save Profile, Save As, Export Profile, Import Profile, Active Profile indicator, Installed Profiles list, plugin dependency status, compatibility warnings, and profile backup/restore.

Profile operations must be separate from plugin installation and removal.

---

## 12. Plugin and Profile Relationship

A profile stores action references and plugin dependencies. A plugin package contains executable integration logic and action definitions. These are separate distribution units.

| Item | Plugin Package | Profile Package |
|---|---|---|
| Plugin identity | Yes | Reference |
| Action definitions | Yes | References |
| Executable integration | Yes | No |
| Action assignments | No | Yes |
| Control mappings | No | Yes |
| Parameter values | Defaults/schema | Assigned values |
| Plugin dependencies | No | Yes |
| Profile assets | No | Yes |
| Firmware configuration | No | Yes |

Installing a profile must not silently install executable plugins. Installing a plugin must not silently replace the active profile.

The Helper resolves dependencies and asks for explicit user approval where installation or permission changes are required.

---

## 13. Availability and Failure Handling

Plugin actions must remain inspectable even when their plugin is unavailable.

### 13.1 UNAVAIL state

When a plugin is not installed, disabled, disconnected, incompatible, or fails to load:

- Preserve action identity.
- Preserve action parameters.
- Preserve physical control assignment.
- Display UNAVAIL where appropriate.
- Prevent invalid execution.
- Allow inspection.
- Allow reassignment.
- Restore availability automatically when the plugin returns.

### 13.2 Failure categories

The Helper should distinguish:

- Plugin not installed.
- Plugin disabled.
- Plugin failed to load.
- Plugin version incompatible.
- Action no longer supported.
- Application unavailable.
- Application connection lost.
- Execution timeout.
- Invalid parameters.

These states should not all be represented as one generic failure.

---

## 14. Compatibility and Migration

### 14.1 V1 compatibility

The Helper should recognize legacy firmware and enter a compatible operating mode.

For V1 devices:

- Existing native actions remain usable.
- Generic plugin transport is disabled.
- V2-only profile features are reported as unsupported.
- Unsupported plugin assignments remain preserved where possible.
- Helper does not transmit V2-only commands to V1 firmware.

### 14.2 V2 compatibility

For V2 firmware:

- Negotiate supported capabilities.
- Register plugin actions.
- Support generic action transport.
- Support profile transfer when advertised.
- Use only mutually supported features.

### 14.3 Profile versioning

Profiles have an independent schema version. This allows profile format evolution without requiring protocol and firmware versions to change together.

The system must distinguish firmware version, protocol version, Helper version, plugin version, and profile schema version. These version numbers are not interchangeable.

### 14.4 Migration

The Helper should eventually provide a V1 configuration import path:

1. Read existing configuration.
2. Map supported assignments into the V2 action model.
3. Preserve native assignments.
4. Identify actions that need plugin equivalents.
5. Report unsupported settings.
6. Generate a V2 `.smkProfile`.

Migration must not silently discard unknown configuration entries.

---

## 15. Reliability and Security Requirements

### Firmware

- Validate every report and payload length.
- Reject invalid command combinations.
- Protect against stale fragments.
- Bound memory allocation.
- Handle transport timeouts.
- Preserve active configuration during failed transfers.
- Avoid executing unregistered plugin handles.

### Helper

- Validate plugin and profile packages.
- Isolate plugin execution from USB transport.
- Apply execution timeouts.
- Handle plugin crashes.
- Prevent stale feedback.
- Preserve device configuration on Helper restart.
- Log protocol and plugin failures.

### Profile integrity

The profile package should include integrity information. The Helper must verify archive structure, required files, file sizes, manifest validity, file hashes, and compatibility declarations.

Do not execute content from a profile package. Profile packages contain configuration and assets, not arbitrary executable plugin code.

### Plugin trust

Third-party plugin installation requires explicit user approval. The Helper should display plugin name, publisher, version, permissions, supported applications, and requested capabilities.

The final permission model must be defined before public third-party distribution.

---

## 16. Testing Strategy

Testing must cover firmware, Helper, protocol, plugins, and profiles.

### 16.1 Protocol tests

- Version negotiation.
- Command validation.
- Payload length validation.
- Unknown command handling.
- Capability discovery and mismatch.
- Fragmentation and reassembly.
- Duplicate and missing fragments.
- Invalid sequence IDs.
- Timeout handling.
- Reconnection.

### 16.2 Action registry tests

- Register plugin and multiple actions.
- Duplicate registration.
- Unregister plugin or individual action.
- Restore plugin.
- Invalid action handle.
- Unknown plugin.
- Capability mismatch.

### 16.3 Plugin Host tests

- Load valid plugin.
- Reject invalid manifest.
- Reject incompatible version.
- Execute action.
- Validate parameters.
- Return success and failure.
- Handle timeout and plugin crash.
- Disable and remove plugin.
- Recover after Helper restart.

### 16.4 Profile tests

- Import valid profile.
- Reject invalid archive and manifest.
- Validate firmware and protocol compatibility.
- Resolve plugin dependencies.
- Preserve unavailable assignments.
- Transfer complete configuration.
- Detect transfer failure.
- Abort transaction and roll back.
- Save current device configuration.
- Load profile on another compatible device.

### 16.5 Hardware tests

A physical SMK37 is required for final verification of EP3 framing, report delivery, fragmentation under actual USB conditions, configuration transfer, flash staging, atomic activation, power interruption during transfer, device reconnection, and native action operation during Helper disconnection.

Host-side tests alone cannot establish hardware transfer reliability.

### 16.6 Sample plugin acceptance test

The first third-party SDK acceptance plugin should be a small Cubase integration with Track Select, Track Mute, Track Solo, Transport Play, and Transport Stop.

It must be installable without modifying or rebuilding firmware.

Verify:

1. Plugin installation.
2. Action discovery.
3. Registration with firmware.
4. Physical control assignment.
5. Action triggering.
6. Desktop execution.
7. Feedback.
8. Plugin removal.
9. UNAVAIL behavior.
10. Restoration after reinstall.

---

## 17. Implementation Roadmap

The V2 audit proposes an initial critical path of approximately 1.5 weeks. Treat this as an initial engineering estimate, not a verified delivery commitment.

The order below resolves protocol and SDK dependencies before profile transfer.

### Phase 1 — Protocol Contract (Critical)

- Finalize report framing.
- Resolve command namespace.
- Define protocol version behavior.
- Define sequence coordination and payload length.
- Define fragmentation.
- Define unknown-command handling.
- Define HELLO negotiation.
- Document V1 compatibility.

**Exit criteria:** A protocol specification exists, and firmware and Helper can independently encode and decode test reports.

### Phase 2 — Shared Action Model (Critical)

- Define action identity.
- Define native and plugin action schemas.
- Define parameter and feedback types.
- Define availability.
- Define runtime handles.

**Exit criteria:** Native and plugin actions use one consistent action model.

### Phase 3 — Generic Plugin Transport (Critical)

Implement ACTION_REGISTER, ACTION_UNREGISTER, ACTION_TRIGGER, ACTION_RESULT, ACTION_FEEDBACK, ACTION_UPDATE, ACTION_DISCOVER, and CAPABILITY_SYNC.

**Exit criteria:** A simulated Helper can register and trigger a plugin action without adding a new firmware command ID.

### Phase 4 — Helper Action Registry and Plugin Host (High)

- Implement plugin discovery and manifest validation.
- Implement loading and action registration.
- Implement action routing and asynchronous execution.
- Implement feedback routing.
- Implement plugin failure handling.

**Exit criteria:** Helper loads a sample plugin and routes an SMK37 action to it.

### Phase 5 — Profile Package and Transfer (High)

- Define `.smkProfile` archive and manifest.
- Define configuration inventory and plugin dependencies.
- Implement profile import/export.
- Implement device configuration retrieval.
- Implement staged transfer, validation, activation, and rollback.

**Exit criteria:** A saved profile loads onto another compatible SMK37 without manually copying individual configuration files.

### Phase 6 — Third-Party SDK (High)

- Publish SDK interfaces, manifest, parameter schema, and lifecycle.
- Provide plugin template, mock device, and test harness.
- Provide sample Cubase plugin.
- Write developer documentation.

**Exit criteria:** An independent developer can create and install a working plugin without firmware source changes.

### Phase 7 — Public Ecosystem Readiness (Final)

- Finalize SDK versioning and plugin package format.
- Finalize permissions and compatibility policy.
- Finalize distribution process.
- Publish examples and troubleshooting documentation.

**Exit criteria:** The plugin system is stable enough for third-party development and distribution.

---

## 18. Outstanding Design Decisions

Resolve these before freezing the protocol and SDK.

| ID | Decision | Why it matters |
|---|---|---|
| D-01 | Final EP3 header format | Original nibble encoding cannot represent all proposed commands |
| D-02 | Fragmentation format | Required for large plugin messages and profile transfer |
| D-03 | Command namespace allocation | Native, plugin and firmware-local ranges must not overlap |
| D-04 | Runtime handle allocation | Handles must survive registration and reconnection correctly |
| D-05 | Plugin execution model | Determines runtime, isolation and SDK language support |
| D-06 | Plugin permission model | Required for third-party desktop execution |
| D-07 | Parameter serialization | Must support typed data within bounded transport |
| D-08 | Feedback rate and queue policy | Prevents feedback from overwhelming USB transport |
| D-09 | Profile archive format | Determines packaging and validation |
| D-10 | Flash staging strategy | Determines whether atomic activation is possible |
| D-11 | Required versus optional dependencies | Determines profile load behavior |
| D-12 | V1 migration strategy | Prevents loss of existing user configurations |
| D-13 | Profile and plugin version policy | Required for long-term portability |
| D-14 | Helper plugin runtime | Required before publishing the third-party SDK |

These are architecture decisions, not reasons to abandon the V2 direction.

---

## 19. Definition of Done

### Firmware

- [ ] Version-aware protocol.
- [ ] Safe command dispatch.
- [ ] Capability discovery.
- [ ] Generic plugin transport.
- [ ] Native action system preserved.
- [ ] Plugin action assignments stored.
- [ ] UNAVAIL state supported.
- [ ] Fragmentation and reassembly tested.
- [ ] Transactional configuration activation verified.

### Helper

- [ ] Device Manager.
- [ ] Protocol Manager.
- [ ] Capability Manager.
- [ ] Action Registry.
- [ ] Plugin Manager.
- [ ] Action Router.
- [ ] Profile Manager.
- [ ] Feedback Manager.

### Third-Party SDK

- [ ] Plugin manifest specification.
- [ ] Plugin API.
- [ ] Action definition API.
- [ ] Parameter schema.
- [ ] Feedback API.
- [ ] Plugin lifecycle.
- [ ] Mock device.
- [ ] Test harness.
- [ ] Sample plugin.
- [ ] Developer documentation.

### Profile System

- [ ] `.smkProfile` format.
- [ ] Manifest schema.
- [ ] Configuration packaging.
- [ ] Plugin dependency tracking.
- [ ] Import and export.
- [ ] Save from device.
- [ ] Load to device.
- [ ] Transactional activation.
- [ ] Rollback.
- [ ] Cross-device portability.

### Ecosystem

- [ ] Cubase sample plugin.
- [ ] Independent plugin installation.
- [ ] No firmware rebuild for new plugin actions.
- [ ] Plugin removal and UNAVAIL behavior.
- [ ] Profile portability across compatible devices.

---

## 20. Final Architectural Position

ARBI MIDI CTRL V2 is not simply a protocol update. It is a transition from a fixed-function controller architecture to an extensible control-surface platform.

The firmware remains responsible for the control surface, physical assignments, native execution, and device state.

The Helper becomes the desktop integration host and plugin manager.

Third-party developers receive a documented SDK that allows them to extend the controller without changing firmware.

The `.smkProfile` format makes the complete configuration portable and shareable.

The three foundational systems are:

1. **Native Action SDK** — Defines firmware-executed actions.
2. **Helper Plugin SDK** — Defines desktop-executed actions and third-party integrations.
3. **Profile System** — Persists and transfers complete control-surface configurations and plugin dependencies.

The defining capability of V2 is:

> A developer can create a new desktop action, package it as a Helper plugin, install it, register it with an SMK37, and assign it to a physical control without rebuilding or modifying the firmware.

That is the architectural objective against which V2 should be implemented and tested.

---

## Appendix A — Confirmed Audit Context

The following information comes from the user-supplied ARBI MIDI CTRL audit summaries. It has not been independently re-inspected in the repository during this document's preparation.

- Existing firmware and Helper use a fixed vendor command set.
- The reported V1 audit identified 51 hardcoded vendor command IDs.
- Existing communication uses fixed 64-byte EP3 reports.
- The existing system has native control-surface functionality, MIDI routing, mouse functions, and configuration persistence.
- The audit identified protocol coupling between firmware and Helper.
- The V2 audit proposed generic plugin action transport and capability discovery.
- The V2 audit proposed `.smkProfile` packages with plugin dependencies.
- The V2 audit estimated an initial implementation path of approximately 1.5 weeks.

These are reported audit findings and estimates, not independently verified implementation results.

## Appendix B — Repository Reference

Project repository:

```text
G:\FM1 Emulated\FM1 Dev\FM1 MPE\SMK37\ARBI-MIDI-CTRL
```

Audit documents referenced:

```text
audit_vendor_protocol.md
audit_vendor_protocol_v2.md
```

This architecture document is intended to become `architecture.md`.

Implementation must preserve existing source files, configuration, tests, and user changes. Any migration or protocol modification must be performed as a separate, reviewable implementation step.
