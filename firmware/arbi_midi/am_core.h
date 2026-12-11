/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the types every part shares. Included once by arbi_midi.c (one compilation unit).
 *
 *   physical control --(am_map.c: the personality's map)--> action --(personality)--> message
 *   message --(protocol adapter: send)--> USB MIDI / PANEL SysEx / (MCU, HUI: later)
 *   received MIDI / SysEx --(adapter: on_rx)--> the personality's state, the screen
 */
#pragma once

/* ---- physical events (am_main.c reads the HAL, the personality maps them) ---- */
enum {
    AM_EV_KEY,          /* id: keybed key 0..36 (0 = the lowest C); val: velocity 1..127, 0 = release */
    AM_EV_ENC,          /* id: encoder 0..7 (K1..K8); val: detents, + clockwise */
    AM_EV_FADER,        /* id: fader 0..3; val: 0..127 */
    AM_EV_BTN,          /* id: button 0..17 (smk_input.h ids); val: 1 press, 0 release */
    AM_EV_BEND,         /* val: -8192..8191 */
    AM_EV_MODW,         /* val: 0..127 */
    AM_EV_PAD,          /* id: hardware pad 0..15 (0..7 top row, 8..15 bottom row, left to right); val velocity / 0 */
    AM_EV_PEDAL,        /* the sustain pedal: val 1 down, 0 up */
};
typedef struct { uint8_t kind, id; int16_t val; } am_ev_t;

/* SMK-37 button ids (firmware/hal/smk_input.h SMK_BTNC: the printed names) */
enum {
    AM_B_KNOB_BANK = 0, AM_B_FADER_BANK = 1, AM_B_LEFT = 2, AM_B_RIGHT = 3, AM_B_OCT_DN = 4, AM_B_OCT_UP = 5,
    AM_B_ARP = 6, AM_B_NOTE_REPEAT = 7, AM_B_SCALE = 8, AM_B_CHORD = 9, AM_B_GLOBE = 10, AM_B_BT = 11,
    AM_B_PATCH = 12, AM_B_PARA = 13, AM_B_FX = 14, AM_B_SEQ = 15, AM_B_SEQ_PLAY = 16, AM_B_SEQ_REC = 17,
    AM_NBTN = 18
};

/* ---- actions: what a control does in a personality (am_map.c tables) ---- */
enum {
    AM_A_NONE,          /* nothing (yet) */
    AM_A_NOTE,          /* a key: note (base + key + octave) on ch */
    AM_A_CC_ENC,        /* an encoder: its CC num, an absolute 0..127 value the detents move */
    AM_A_CC_ABS,        /* a fader / the mod wheel: CC num = the value */
    AM_A_BEND,          /* pitch bend on ch */
    AM_A_OCT,           /* num 0: octave down, 1: up */
    AM_A_PANEL_BTN,     /* FM-1 PANEL: the FM-1 button label num (panel.c B_FX ..) held while this is */
    AM_A_PANEL_ENC,     /* FM-1 PANEL: encoder role num (0 SELECT 1 ALGORITHM 2 PRESETS 3..6 KNOB 1..4) */
    AM_A_RESERVED,      /* kept for later (KNOB BANK in Remote: the personality switch with GLOBE) */
    AM_A_PANEL_VOL,     /* FM-1 PANEL op 4 (stage 3): num 0 MASTER (detents), 1..4 track 1..4's volume (a fader 0..127) */
    AM_A_PANEL_KEYS,    /* FM-1 REMOTE: the keybed plays MIDI notes / presses the FM-1's own keys over PANEL */
    AM_A_TODO,          /* a later stage's function (banks, learn, pads, PC arrows, TRS OUT ..) */
};
typedef struct { uint8_t type, ch, num; } am_act_t;

/* ---- messages to a protocol adapter ---- */
enum {
    AM_M_NOTE_ON, AM_M_NOTE_OFF, AM_M_CC, AM_M_BEND, AM_M_PANIC,   /* standard MIDI */
    AM_M_PC,            /* program change: d1 program 0..127 */
    AM_M_PANEL_BTNS,    /* val: the FM-1 button labels held (bit per label) */
    AM_M_PANEL_ENC,     /* d1: role 0..6, val: detents */
    AM_M_ACTIVATE,      /* the personality starts / stops using the adapter (val 1 / 0) */
    AM_M_PANEL_KEYS,    /* val: the FM-1 keys held (bit n = key n, F3 .. G5) */
    AM_M_PANEL_VOL,     /* d1: 0 MASTER (val: detents), 1..4 a track's volume (val 0..127) */
};
typedef struct { uint8_t type, ch, d1, d2; int32_t val; } am_msg_t;

/* ---- a protocol adapter: send() takes messages, on_rx() the frames received, poll() its timers ---- */
typedef struct {
    const char *name;
    void (*send)(const am_msg_t *m);
    void (*on_rx)(const uint8_t *p, uint32_t n);   /* a channel message (n 3, USB-MIDI packet bytes 1..3) or a
                                                    * SysEx frame (the 7-bit bytes between F0 and F7) */
    void (*poll)(void);
} am_proto_t;

/* ---- personalities ---- */
enum { AM_P_DUMB, AM_P_REMOTE, AM_P_MCU, AM_P_COUNT };

/* ---- the knob cards (am_ui.c): what each of the 8 shows ---- */
typedef struct {
    char label[10], val[10], unit[6];
    int16_t ratio;      /* 0..1000, -1: no arc */
    uint8_t dim;        /* 1: unavailable */
    uint8_t learn;      /* 1: learn shows this control's CC number large (val), highlighted */
    uint8_t kind;       /* AM_CK_*: a knob; an endless knob (RELATIVE: ratio is the needle); the CW / CCW card */
    uint8_t hot;        /* AM_CK_CW: the side just sent, lit (1 CW, 2 CCW; 0 none) */
    char aux[10];       /* AM_CK_CW: the CCW line ("CC20"); label is the CW line ("CC20"), val / unit their values */
    char cc[6];         /* a titled knob: its CC ("CC20"), small after the value */
    uint8_t frame;      /* 1: a thick yellow frame (SEQ REC + < >: picked for its title) */
    char title[16];     /* AM_CK_FX: a title (helper-typed, up to 15): drawn in lines of 5 instead of val / unit */
    uint16_t tcol;      /* .. its colour (the page's pad colour, readable) */
} am_card_t;
enum { AM_CK_KNOB, AM_CK_ENDLESS, AM_CK_CW, AM_CK_FIELD, AM_CK_FX };   /* (AM_CK_FIELD: a flat edit card; AM_CK_FX: an FX
                                                                      * page slot: label "K3", val SNAP / SCRL / "-", unit
                                                                      * UP DN / L R, aux "W" for WINDOW) */

#define AM_NCARD 8u
