/* SPDX-License-Identifier: GPL-3.0-only */
 /* .smkProfile format definition - portable profile packages for ARBI MIDI CTRL V2
  *
  * Package structure: <name>.smkProfile (ZIP archive) containing:
  *   manifest.json  - Schema version, profile metadata, plugin dependencies
  *   profile.ini    - Profile configuration (pages, banks, controls)
  *   actions.ini    - Registered plugin actions
  *   controls.ini   - Control surface configuration
  *   banks.ini      - Bank definitions
  *   pages.ini      - Page definitions (PATCH page, etc.)
  *   display.ini    - Display configuration
  *   midi.ini       - MIDI configuration
  *   mackie.ini     - Mackie control configuration
  *   mouse.ini      - Mouse configuration
  *   macros.ini     - Macro definitions
  *   plugins/       - Plugin binary/assets directory
  *   assets/        - Logo, icons, images
  *
  * Portability: Profile stores stable identities (reverse-DNS), NOT runtime handles.
  *   Action IDs: com.arbi.cubase, track.select, etc.
  *   Plugin IDs: com.arbi.vst3, com.arbi.ladspa, etc.
  */

#ifndef SMKPROFILE_H
#define SMKPROFILE_H

#include <stdint.h>

/* ---------------------------------------------------------------
 * manifest.json schema version and fields
 * --------------------------------------------------------------- */

/* Schema version for manifest format */
#define SMKPROFILE_MANIFEST_SCHEMA_VERSION 2

typedef struct {
    uint16_t schema_version;    /* Must be SMKPROFILE_MANIFEST_SCHEMA_VERSION */
    char profile_id[32];        /* Reverse-DNS profile identifier, e.g. "com.arbi.cubasepro" */
    char name[64];              /* Human-readable profile name */
    char version[16];           /* Profile version, e.g. "1.0.0" */
    char description[128];      /* Human-readable description */
    char firmware_min[16];      /* Minimum firmware version required */
    char protocol_min[16];      /* Minimum protocol version required */
    uint16_t protocol_major;    /* Protocol version major (V2 = 2) */
    uint16_t protocol_minor;    /* Protocol version minor */
    /* Plugin dependencies (reverse-DNS, action IDs) */
    struct {
        char plugin_id[32];    /* Reverse-DNS plugin identifier */
        char action_id[32];    /* Action identifier within plugin */
        uint8_t  count;        /* Number of actions for this plugin */
    } plugins[8];              /* Max 8 plugin dependencies */
    uint8_t  plugin_count;     /* Actual number of plugin entries */
    /* File checksums for verification */
    uint32_t manifest_crc32;   /* CRC32 of manifest.json content */
    uint32_t profile_crc32;    /* CRC32 of profile directory content */
} smkprofile_manifest_t;

/* ---------------------------------------------------------------
 * Configuration file formats
 * --------------------------------------------------------------- */

/* profile.ini - Page/Bank/Control configuration */
#define SMKPROFILE_MAX_PAGES 8
#define SMKPROFILE_MAX_BANKS 8
#define SMKPROFILE_MAX_CONTROLS 32

typedef struct {
    char page_id[16];      /* e.g. "patch", "performance" */
    uint8_t  knob_count;   /* Number of knobs on this page */
    uint8_t  pad_count;    /* Number of pads on this page */
    uint8_t  fader_count;  /* Number of faders on this page */
    uint16_t bank_map[SMKPROFILE_MAX_BANKS]; /* Bank indices per control */
} smkprofile_page_config_t;

/* actions.ini - Registered plugin action mappings */
#define SMKPROFILE_MAX_ACTIONS 64

typedef struct {
    char action_id[32];      /* e.g. "track.select", "mute" */
    char plugin_id[32];      /* e.g. "com.arbi.cubase" */
    uint8_t  control_id;     /* Physical control index (knob/pad/fader) */
    uint8_t  action_type;    /* Type: 0=NATIVE, 1=PLUGIN_TRIGGER, 2=PLUGIN_UPDATE */
    uint8_t  parameters[16]; /* Action-specific parameters */
    uint8_t  parameter_count; /* Number of parameters stored */
} smkprofile_action_t;

/* controls.ini - Per-control mapping */
typedef struct {
    char control_id[16];     /* e.g. "K1", "K8", "F1" */
    char action_id[32];      /* Registered action ID */
    uint8_t  control_type;   /* 0=ENCODER, 1=PAD, 2=FADER, 3=BUTTON */
    uint8_t  bank_index;     /* Bank index */
    uint8_t  page_index;     /* Page index */
} smkprofile_control_t;

/* banks.ini - Bank definitions */
#define SMKPROFILE_BANK_NAME_MAX 16

typedef struct {
    char bank_id[8];         /* e.g. "BANK_A" */
    char bank_name[SMKPROFILE_BANK_NAME_MAX];
    uint8_t  control_start;  /* First control index */
    uint8_t  control_count;  /* Number of controls in bank */
} smkprofile_bank_t;

/* pages.ini - Page definitions */
typedef struct {
    char page_id[16];        /* e.g. "patch", "performance" */
    char page_name[32];      /* Human-readable name */
    uint8_t  knob_count;     /* Number of knobs */
    uint8_t  pad_count;      /* Number of pads */
    uint8_t  fader_count;    /* Number of faders */
    uint8_t  button_count;   /* Number of buttons */
} smkprofile_page_t;

/* ---------------------------------------------------------------
 * .smkProfile archive structure
 * --------------------------------------------------------------- */

#define SMKPROFILE_MAGIC 0x504B4D53 /* "PKMS" - smkProfile signature */
#define SMKPROFILE_VERSION 1

typedef struct {
    uint32_t magic;          /* 0x504B4D53 */
    uint16_t version;        /* 1 */
    uint16_t flags;          /* Reserved */
    char     profile_id[32]; /* From manifest */
    char     name[64];       /* From manifest */
    uint16_t manifest_len;   /* Length of manifest.json */
    /* Followed by: manifest.json, then config files, then plugins/assets */
} smkprofile_archive_header_t;

/* ---------------------------------------------------------------
 * Action registry (firmware-side) - V2 Plugin SDK
 * --------------------------------------------------------------- */

/* Action states (as defined in Architecture.md) */
#define SMKPROFILE_ACTION_AVAILABLE  0
#define SMKPROFILE_ACTION_ACTIVE     1
#define SMKPROFILE_ACTION_UNAVAIL    2

/* Firmware action registry entry */
typedef struct {
    char plugin_id[32];      /* Plugin identifier */
    char action_id[32];      /* Action identifier */
    uint8_t  state;          /* SMKPROFILE_ACTION_* */
    uint8_t  handle;         /* Runtime action handle (0xFF = unavailable) */
    uint8_t  trigger_count;  /* Number of times action was triggered */
    uint32_t last_trigger_ms; /* Timestamp of last trigger */
    uint8_t  parameters[16]; /* Current parameter values */
    uint8_t  parameter_count; /* Number of parameters */
} smkprofile_action_registry_t;

/* Firmware action registry (global, max entries) */
#define SMKPROFILE_ACTION_REGISTRY_MAX 8

extern smkprofile_action_registry_t smkprofile_action_registry[SMKPROFILE_ACTION_REGISTRY_MAX];

/* Registry operations */
extern int smkprofile_action_register(const char *plugin_id, const char *action_id);
extern int smkprofile_action_unregister(const char *plugin_id, const char *action_id);
extern int smkprofile_action_set_state(const char *plugin_id, const char *action_id, uint8_t state);
extern int smkprofile_action_get_state(const char *plugin_id, const char *action_id, uint8_t *state);
extern int smkprofile_action_trigger(const char *plugin_id, const char *action_id, uint8_t *result);

/* ---------------------------------------------------------------
 * Helper-defined command IDs (V2 Plugin Transport namespace)
 * These are sent from Helper to Firmware via EP3 vendor link
 * --------------------------------------------------------------- */

/* V2 Plugin Transport commands (0x40-0x4F) */
#define AM_VH_ACTION_REGISTER   0x40
#define AM_VH_CAPABILITY_SYNC   0x41
#define AM_VH_ACTION_TRIGGER    0x42
#define AM_VH_ACTION_RESULT     0x43
#define AM_VH_ACTION_FEEDBACK   0x44
#define AM_VH_ACTION_UPDATE     0x45
#define AM_VH_ACTION_DISCOVER   0x46
#define AM_VH_ACTION_UNAVAILABLE 0x47

/* ---------------------------------------------------------------
 * Helper Action Registry messages (V2 protocol)
 *
 * Message format (from Helper to Firmware, via am_vh_send):
 *   Byte 0: Command (AM_VH_ACTION_REGISTER, etc.)
 *   Byte 1: Sequence ID (incremented per message)
 *   Byte 2: Payload length
 *   Byte 3: N/A (padding/reserved)
 *   Bytes 4..: Payload (variable, max 60 bytes)
 *
 * ACTION_REGISTER payload:
 *   [0..31]   plugin_id (null-terminated, padded)
 *   [32..63]  action_id (null-terminated, padded)
 *
 * CAPABILITY_SYNC payload:
 *   [0]       capability bitmap (bit n = capability n supported)
 *   [1..6]    reserved
 *   [7]       action_count (number of actions this helper can execute)
 *
 * ACTION_TRIGGER payload:
 *   [0..31]   plugin_id
 *   [32..63]  action_id
 *   [64..79]  param_count (u16) + param data
 *
 * ACTION_RESULT payload (from Firmware to Helper):
 *   [0]       result: 0=SUCCESS, 1=FAILED, 2=BUSY, 3=UNAVAILABLE,
 *                         4=INVALID_PARAMETERS, 5=TIMEOUT, 6=UNSUPPORTED
 *   [1..32]   plugin_id (if error, who failed)
 *   [33..64]  action_id
 *   [65]      param_count
 *   [66..]    param data / feedback
 *
 * ACTION_FEEDBACK payload:
 *   [0..31]   action_id
 *   [32..63]  feedback data (parameter values, LED states, etc.)
 *
 * ACTION_UPDATE payload:
 *   [0..31]   action_id
 *   [32..63]  parameter data to synchronize
 *--------------------------------------------------------------- */

#endif /* SMKPROFILE_H */