/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI (stage 2m): the DAW personality's Mackie Control (MCU) / HUI protocol, on the USB cable "ARBI MACKIE"
 * (am_usbmidi.h; Mackie2Daw out, Daw2Mackie in). One protocol at a time (am_mk.proto).
 *
 * The bytes follow SFX MIDI Bridge (Arbi's own Stream Deck plugin, read-only reference; its notes in
 * docs/arbi-midi/smb-handshake-feedback.md): src/mcu-handshake.ts, mcu.ts, McuCodec.ts, huiHeartbeat.ts, hui.ts,
 * hui-control-definitions.ts, mcu-touch-manager.ts, actions/hui-fader.ts, throttle.ts (MeterBank).
 *
 *   MCU handshake: Device Query F0 00 00 66 id 00 F7 -> Host Connection Query F0 00 00 66 id 01 serial[7] 00 00 00 00
 *   F7 (one per id per 500 ms); Host Connection Reply (02) -> Confirm F0 00 00 66 id 03 serial[7] F7, then Go Online
 *   F0 00 00 66 id 0F F7 (Cubase / Nuendo push the whole surface state). Ids 10 11 14 15 only (05 is HUI). At start
 *   (100 ms after the personality starts) one Query on each of the 4 ids: Logic re-handshakes.
 *   HUI ping: 90 00 00 (Cubase) / 80 00 xx (Pro Tools) -> 90 00 7F; the link lost after 3 s without one: LEDs cleared.
 *   Feedback in: LEDs (notes), V-Pot rings (CC 30+n), faders (pitch bend, 14 bit), meters (D0 strip<<4 | step,
 *   decayed here: 300 ms hold, then 0.0006 / ms), the LCD (SysEx 12, 2 x 56), timecode (CC 40-49) and assignment
 *   (CC 4A-4B); HUI: switch LEDs (CC 0C zone + 2C port), faders (CC n + 20+n), rings (CC 10+n), meters (A0), display
 *   SysEx 05 00 10 / 11 / 12.
 *   Out: buttons 90 note 7F / 90 note 00 (HUI: CC 0F zone + 2F 40|port / port), V-Pots (MCU CC 10+n: CW 01-3F,
 *   CCW 41-7F; HUI CC 40+n: CW 40|n, CCW n), faders with touch (MCU 90 68+s 7F .. 80 68+s 00; HUI zone s port 0),
 *   released 250 ms after the last move. */

enum { AM_MK_MCU, AM_MK_HUI, AM_MK_N };
#define AM_MK_STRIPS 8u
#define AM_MK_TOUCH_MS 250u
#define AM_MK_QREPLY_MS 500u
#define AM_MK_START_MS 100u
#define AM_MK_HUI_LOST_MS 3000u
#define AM_MK_TRAFFIC_MS 5000u                          /* MCU without a handshake (Cubase ...): traffic = online */
#define AM_MK_VU_HOLD_MS 2000u                          /* a level shown as sent until the next; none for 2 s: falling (a DAW
                                                         * that stopped sending; Live's sends only changes, 10 / s) */
#define AM_MK_SIDE_MS 300u                              /* HUI: a quieter right side replaces the left's after this */
static const uint8_t AM_MK_IDS[4] = {0x10, 0x11, 0x14, 0x15};
static const uint8_t AM_MK_SERIAL[7] = {'A', 'R', 'B', 'I', 'S', 'M', 'K'};

typedef struct {
    uint8_t proto;                                      /* AM_MK_MCU / AM_MK_HUI */
    uint8_t active;                                     /* the DAW personality uses it */
    uint8_t id;                                         /* MCU: the id the host talks to (0x14 until it asks) */
    uint8_t confirmed;                                  /* MCU: the handshake done */
    uint32_t start_ms;                                  /* the proactive queries due (| 1; 0 none) */
    uint32_t qry_ms[4];                                 /* MCU: the last Query sent per id (| 1) */
    uint32_t rx_ms, ping_ms;                            /* the last traffic / HUI ping (| 1) */
    uint8_t hui_on;                                     /* HUI: pings arriving */
    char lcd[112];                                      /* MCU scribble strips: 2 rows x 8 x 7 */
    char tc[10], asgn[2];                               /* MCU timecode (tc[0] the rightmost), assignment */
    uint16_t tcdot;
    uint8_t ring[AM_MK_STRIPS];                         /* the V-Pot rings' raw value (pos 0-3, mode 4-5, centre 6) */
    uint16_t fader[AM_MK_STRIPS + 1u];                  /* the fader positions (14 bit), [8] master */
    uint16_t fknown;                                    /* the host has sent the fader (bit per strip) */
    uint8_t vu[AM_MK_STRIPS + 2u];                      /* the meter step 0..12; [8] [9] MASTER L R (D1: some DAWs) */
    uint32_t vu_ms[AM_MK_STRIPS + 2u];
    uint32_t vgen;                                      /* meter changes seen (the meters alone redrawn) */
    uint8_t prof;                                       /* MCU: whose button codes (AM_MKD_*) */
    uint8_t shift_dn;                                   /* the host holds SHIFT down */
    uint8_t over;                                       /* MCU overload bits */
    uint8_t led[16];                                    /* MCU LED per note 0..127 */
    uint8_t blink[16];                                  /* MCU LED blinking (velocity 01, the MCU spec; SMB: on) */
    uint8_t hzone, hmsb[8];                             /* HUI: the zone of the next LED, the fader MSBs */
    uint8_t hled[32];                                   /* HUI LED per zone (bit per port) */
    char hdisp[8][4], hlarge[8][10], htime[16];          /* HUI strip text, the large display, the time */
    uint16_t touched;                                   /* fader touch held (bit per strip) */
    uint32_t touch_ms[AM_MK_STRIPS + 1u];
    uint16_t touch_rel[AM_MK_STRIPS + 1u];              /* the touch's release after the last move (fader 250, knob 300 ms) */
    uint32_t gen;                                       /* changes seen (the screen redraws) */
    uint32_t n_rx, n_tx, n_query, n_confirm, n_ping;    /* (the tests) */
} am_mk_t;
static am_mk_t am_mk;

/* ---- out, on the Mackie cable ---- */
static void am_mk_short(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint8_t c = am_cable;
    am_cable = AM_CBL_MACKIE;
    am_midi_short(st, d1, d2);
    am_cable = c;
    am_mk.n_tx++;
}
/* a SysEx message (F0 .. F7 included) as USB-MIDI packets: CIN 4 per 3 bytes, the end 5 / 6 / 7 */
static void am_mk_sysex(const uint8_t *b, uint32_t n)
{
    uint32_t i = 0;
    while (i < n) {
        uint32_t k = n - i, cin;
        if (k > 3u) {
            k = 3u;
            cin = 4u;
        } else {
            cin = k == 1u ? 5u : k == 2u ? 6u : 7u;
        }
        am_usb_put(cin | (uint32_t)AM_CBL_MACKIE << 4 | (uint32_t)b[i] << 8 | (k > 1u ? (uint32_t)b[i + 1u] << 16 : 0u) |
                   (k > 2u ? (uint32_t)b[i + 2u] << 24 : 0u));
        i += k;
    }
    am_mk.n_tx++;
}
static void am_mk_query(uint32_t id)                    /* Host Connection Query: 01 serial challenge 00 00 00 00 */
{
    uint8_t m[18] = {0xF0, 0x00, 0x00, 0x66, 0, 0x01};
    uint32_t i;
    m[4] = (uint8_t)id;
    for (i = 0; i < 7u; i++)
        m[6 + i] = AM_MK_SERIAL[i];
    m[13] = m[14] = m[15] = m[16] = 0;
    m[17] = 0xF7;
    am_mk_sysex(m, sizeof m);
    am_mk.n_query++;
}
static void am_mk_confirm(uint32_t id)                  /* Confirm 03 serial, then Go Online 0F */
{
    uint8_t m[14] = {0xF0, 0x00, 0x00, 0x66, 0, 0x03}, g[7] = {0xF0, 0x00, 0x00, 0x66, 0, 0x0F, 0xF7};
    uint32_t i;
    m[4] = g[4] = (uint8_t)id;
    for (i = 0; i < 7u; i++)
        m[6 + i] = AM_MK_SERIAL[i];
    m[13] = 0xF7;
    am_mk_sysex(m, sizeof m);
    am_mk_sysex(g, sizeof g);
    am_mk.n_confirm++;
}
/* the response a host computes from the challenge (SMB logs it only; here for the tests) */
static void am_mk_response(const uint8_t *c, uint8_t *r)
{
    r[0] = (uint8_t)(0x7F & (c[0] + (c[1] ^ 0x0A) - c[3]));
    r[1] = (uint8_t)(0x7F & ((c[2] >> 4) ^ (c[0] + c[3])));
    r[2] = (uint8_t)(0x7F & ((c[3] - (c[2] << 2)) ^ (c[0] | c[1])));
    r[3] = (uint8_t)(0x7F & (c[1] - c[2] + (0xF0 ^ (c[3] << 4))));
}

/* ---- the surface's controls (the personality calls these) ---- */
/* MCU note / HUI zone + port of a function; zone 0xFF: none in HUI */
typedef struct { uint8_t note, zone, port; } am_mk_fn_t;
#define AM_MK_SH 0x80u                                  /* a note / a port: pressed with SHIFT held (UNDO: REDO) */
/* the functions the SMK's buttons and pads send (MCU note: SMB's Generic.xml / mcu-glyphs.ts; HUI zone / port:
 * hui-control-definitions.ts; zone 0xFF: none in HUI). The V-Pot assign row: MCU's 8, HUI's zone 0B (no TRACK / EQ /
 * PLUG-IN / INSTRUMENT / FLIP / GLOBAL in HUI: its INPUT, SEND A-E, OUTPUT take those pads) */
enum { AM_MKF_BANK_L, AM_MKF_BANK_R, AM_MKF_CH_L, AM_MKF_CH_R, AM_MKF_REW, AM_MKF_FF, AM_MKF_STOP, AM_MKF_PLAY,
       AM_MKF_REC, AM_MKF_RTZ, AM_MKF_OPTION, AM_MKF_CYCLE, AM_MKF_MARKER, AM_MKF_UNDO, AM_MKF_SAVE, AM_MKF_CLICK,
       AM_MKF_A_TRACK, AM_MKF_A_SEND, AM_MKF_A_PAN, AM_MKF_A_EQ, AM_MKF_A_PLUG, AM_MKF_A_INST, AM_MKF_FLIP,
       AM_MKF_GLOBAL, AM_MKF_ZOOM, AM_MKF_SCRUB, AM_MKF_UP, AM_MKF_DOWN, AM_MKF_LEFT, AM_MKF_RIGHT, AM_MKF_NUDGE,
       AM_MKF_DROP, AM_MKF_REPLACE, AM_MKF_F1, AM_MKF_SHIFT = AM_MKF_F1 + 8, AM_MKF_CTRL, AM_MKF_ALT, AM_MKF_READ,
       AM_MKF_WRITE, AM_MKF_TRIM, AM_MKF_TOUCH, AM_MKF_LATCH, AM_MKF_GROUP, AM_MKF_REDO, AM_MKF_CANCEL, AM_MKF_ENTER,
       AM_MKF_SOLO, AM_MKF_NAMEVAL, AM_MKF_SMPTE, AM_MKF_V1, AM_MKF_USERA = AM_MKF_V1 + 8, AM_MKF_USERB, AM_MKF_MON,
       AM_MKF_SF1, AM_MKF_N = AM_MKF_SF1 + 8 };
static const am_mk_fn_t AM_MK_FN[AM_MKF_N] = {
    {46, 0x0A, 1}, {47, 0x0A, 3}, {48, 0x0A, 0}, {49, 0x0A, 2},   /* bank / channel < > */
    {91, 0x0E, 1}, {92, 0x0E, 2}, {93, 0x0E, 3}, {94, 0x0E, 4}, {95, 0x0E, 5},   /* REW FFWD STOP PLAY REC */
    {0xFF, 0x0F, 0},                                               /* RTZ: HUI's own; MCU: OPTION + REWIND (am_mk_rtz) */
    {71, 0x08, 5},                                                 /* OPTION */
    {86, 0x0F, 3}, {84, 0x09, 3}, {81, 0x08, 3}, {80, 0x08, 7},   /* cycle / loop, marker / mem loc, undo, save */
    {89, 0xFF, 0},                                                 /* click */
    {40, 0x0B, 1}, {41, 0x0B, 7}, {42, 0x0B, 2}, {44, 0x0B, 6},   /* assign TRACK / SEND / PAN / EQ (HUI: INPUT,
                                                                  * SEND A, PAN, SEND B) */
    {43, 0x0B, 5}, {45, 0x0B, 0}, {50, 0x0B, 4}, {51, 0x0B, 3},   /* PLUG-IN / INSTRUMENT / FLIP / GLOBAL (HUI:
                                                                  * SEND C, OUTPUT, SEND D, SEND E) */
    {100, 0x0D, 2}, {101, 0x0D, 5},                               /* ZOOM (HUI: the cursor MODE key), SCRUB */
    {96, 0x0D, 4}, {97, 0x0D, 0}, {98, 0x0D, 1}, {99, 0x0D, 3},   /* cursor up / down / left / right */
    {85, 0xFF, 0},                                                 /* NUDGE (HUI: none) */
    {87, 0x0F, 4}, {88, 0xFF, 0},                                 /* DROP (HUI: QUICKPUNCH), REPLACE (HUI: none) */
    {54, 0x1B, 0}, {55, 0x1B, 1}, {56, 0x1B, 2}, {57, 0x1B, 3},   /* F1..F8 (HUI zone 1B) */
    {58, 0x1B, 4}, {59, 0x1B, 5}, {60, 0x1B, 6}, {61, 0x1B, 7},
    {70, 0x08, 1}, {72, 0x08, 0}, {73, 0x08, 4},                  /* SHIFT CTRL ALT */
    {74, 0x18, 2}, {75, 0x18, 4}, {76, 0x18, 0}, {77, 0x18, 5}, {78, 0x18, 1}, {79, 0x19, 5},   /* READ WRITE TRIM TOUCH
                                                                  * LATCH GROUP */
    {81u | AM_MK_SH, 0x08, 3u | AM_MK_SH},                        /* REDO: SHIFT + UNDO */
    {82, 0xFF, 0}, {83, 0x14, 0}, {90, 0xFF, 0}, {52, 0xFF, 0}, {53, 0xFF, 0},   /* CANCEL ENTER SOLO NAME/VALUE SMPTE */
    {62, 0x09, 0}, {63, 0x09, 1}, {64, 0x09, 2}, {65, 0x09, 3},   /* the track views MIDI INPUTS AUDIO INSTR AUX BUSES
                                                                  * OUTPUTS USER (HUI: its windows, SUSPEND, CREATE) */
    {66, 0x09, 4}, {67, 0x09, 5}, {68, 0x19, 3}, {69, 0x19, 4},
    {102, 0xFF, 0}, {103, 0xFF, 0},                               /* USER A / B (the foot switches) */
    {61, 0x19, 1},                                                 /* MONITOR: MCU has none: F8, for the DAW to assign */
    {54u | AM_MK_SH, 0xFF, 0}, {55u | AM_MK_SH, 0xFF, 0}, {56u | AM_MK_SH, 0xFF, 0}, {57u | AM_MK_SH, 0xFF, 0},   /* SHIFT +
                                                                  * F1..F8 */
    {58u | AM_MK_SH, 0xFF, 0}, {59u | AM_MK_SH, 0xFF, 0}, {60u | AM_MK_SH, 0xFF, 0}, {61u | AM_MK_SH, 0xFF, 0},
};
static const char *const AM_MKF_NAME[AM_MKF_N] = {
    "BANK <", "BANK >", "CHAN <", "CHAN >", "REWIND", "FAST FWD", "STOP", "PLAY", "RECORD", "RETURN TO ZERO",
    "OPTION", "CYCLE", "MARKER", "UNDO", "SAVE", "CLICK", "TRACK", "SEND", "PAN", "EQ", "PLUG-IN", "INSTRUMENT",
    "FLIP", "GLOBAL", "ZOOM", "SCRUB", "UP", "DOWN", "LEFT", "RIGHT", "NUDGE", "DROP", "REPLACE", "F1", "F2", "F3",
    "F4", "F5", "F6", "F7", "F8", "SHIFT", "CTRL", "ALT", "READ", "WRITE", "TRIM", "TOUCH", "LATCH", "GROUP", "REDO",
    "CANCEL", "ENTER", "SOLO", "NAME/VAL", "SMPTE", "MIDI", "INPUTS", "AUDIO", "INSTR", "AUX", "BUSES", "OUTPUTS", "USER",
    "USER A", "USER B", "MONITOR", "SH F1", "SH F2", "SH F3", "SH F4", "SH F5", "SH F6", "SH F7", "SH F8"};
/* whose codes the MCU's buttons have: the notes are the same on every surface, what a DAW does with some is its own.
 * GENERIC: the Mackie names (Logic, REAPER, Studio One). CUBASE: SMB's Cubase Nuendo.xml. LIVE: the MackieControl script
 * of Live 12 (its consts). Only what differs; 0xFF: not there */
enum { AM_MKD_GEN, AM_MKD_CUBASE, AM_MKD_LIVE, AM_MKD_N };
static const char *const AM_MKD_NAME[AM_MKD_N] = {"MCU", "CUBASE", "LIVE"};
typedef struct { uint8_t f, note; const char *name; } am_mk_ovr_t;
static const am_mk_ovr_t AM_MK_OVR_CUBASE[] = {
    {AM_MKF_RTZ, 84, "LEFT LOC"}, {AM_MKF_SHIFT, 83, "SHIFT"}, {AM_MKF_OPTION, 0xFF, "OPTION"}, {AM_MKF_CTRL, 0xFF, "CTRL"},
    {AM_MKF_ALT, 0xFF, "ALT"}, {AM_MKF_UNDO, 70, "UNDO"}, {AM_MKF_REDO, 71, "REDO"}, {AM_MKF_SAVE, 72, "SAVE"},
    {AM_MKF_CANCEL, 73, "REVERT"}, {AM_MKF_ENTER, 79, "MOTORS"}, {AM_MKF_MARKER, 89, "ADD MRK"}, {AM_MKF_CLICK, 85, "RIGHT LOC"},
    {AM_MKF_NUDGE, 77, "PROJECT"}, {AM_MKF_DROP, 87, "PUNCH"}, {AM_MKF_REPLACE, 78, "MIXER"}, {AM_MKF_SOLO, 82, "SOLO OFF"},
    {AM_MKF_TRIM, 80, "INSTR"}, {AM_MKF_GROUP, 81, "MASTER"}, {AM_MKF_TOUCH, 0xFF, "TOUCH"}, {AM_MKF_LATCH, 0xFF, "LATCH"},
    {AM_MKF_A_TRACK, 40, "FIRST"}, {AM_MKF_A_SEND, 45, "SEND"}, {AM_MKF_A_INST, 41, "LAST"}, {AM_MKF_GLOBAL, 51, "EDIT"},
    {AM_MKF_V1, 62, "BANK 1"}, {AM_MKF_V1 + 1, 63, "BANK 2"}, {AM_MKF_V1 + 2, 64, "BANK 3"}, {AM_MKF_V1 + 3, 65, "BANK 4"},
    {AM_MKF_V1 + 4, 66, "BANK 5"}, {AM_MKF_V1 + 5, 67, "BANK 6"}, {AM_MKF_V1 + 6, 68, "BANK 7"}, {AM_MKF_V1 + 7, 69, "BANK 8"}};
static const am_mk_ovr_t AM_MK_OVR_LIVE[] = {
    {AM_MKF_RTZ, 89, "HOME"}, {AM_MKF_UNDO, 76, "UNDO"}, {AM_MKF_REDO, 79, "REDO"}, {AM_MKF_SAVE, 80, "BACK ARR"},
    {AM_MKF_CANCEL, 84, "LOC <"}, {AM_MKF_ENTER, 85, "LOC >"}, {AM_MKF_MARKER, 82, "SET LOC"}, {AM_MKF_CLICK, 90, "TO END"},
    {AM_MKF_NUDGE, 0xFF, "NUDGE"}, {AM_MKF_DROP, 87, "PNCH IN"}, {AM_MKF_REPLACE, 88, "PNCH OUT"}, {AM_MKF_SOLO, 0xFF, "SOLO"},
    {AM_MKF_READ, 74, "SESS/ARR"}, {AM_MKF_WRITE, 75, "CLIP/DEV"}, {AM_MKF_TOUCH, 77, "BROWSER"}, {AM_MKF_LATCH, 78, "DETAIL"},
    {AM_MKF_TRIM, 81, "DRAW"}, {AM_MKF_GROUP, 83, "FOLLOW"}, {AM_MKF_NAMEVAL, 52, "METERS"}, {AM_MKF_A_TRACK, 40, "I/O"},
    {AM_MKF_A_EQ, 44, "PAGE <"}, {AM_MKF_A_INST, 45, "PAGE >"}, {AM_MKF_GLOBAL, 51, "RETURNS"},
    {AM_MKF_V1, 74, "SESS/ARR"}, {AM_MKF_V1 + 1, 75, "CLIP/DEV"}, {AM_MKF_V1 + 2, 77, "BROWSER"}, {AM_MKF_V1 + 3, 78, "DETAIL"},
    {AM_MKF_V1 + 4, 81, "DRAW"}, {AM_MKF_V1 + 5, 83, "FOLLOW"}, {AM_MKF_V1 + 6, 51, "RETURNS"}, {AM_MKF_V1 + 7, 52, "METERS"},
    {AM_MKF_SF1, 62, "F9"}, {AM_MKF_SF1 + 1, 63, "F10"}, {AM_MKF_SF1 + 2, 64, "F11"}, {AM_MKF_SF1 + 3, 65, "F12"},
    {AM_MKF_SF1 + 4, 66, "F13"}, {AM_MKF_SF1 + 5, 67, "F14"}, {AM_MKF_SF1 + 6, 68, "F15"}, {AM_MKF_SF1 + 7, 69, "F16"}};
static const am_mk_ovr_t *am_mk_ovr(uint32_t f)         /* the DAW's own entry for f, 0: the generic one */
{
    const am_mk_ovr_t *o = am_mk.prof == AM_MKD_CUBASE ? AM_MK_OVR_CUBASE : AM_MK_OVR_LIVE;
    uint32_t n = am_mk.prof == AM_MKD_CUBASE ? sizeof AM_MK_OVR_CUBASE / sizeof *o : sizeof AM_MK_OVR_LIVE / sizeof *o;
    if (am_mk.proto == AM_MK_HUI || am_mk.prof == AM_MKD_GEN)
        return 0;
    for (; n--; o++)
        if (o->f == f)
            return o;
    return 0;
}
static uint32_t am_mk_note_of(uint32_t f)               /* f's MCU note (| AM_MK_SH), 0xFF none */
{
    const am_mk_ovr_t *o = am_mk_ovr(f % AM_MKF_N);
    return o ? o->note : AM_MK_FN[f % AM_MKF_N].note;
}
static const char *const AM_MKF_HWIN[8] = {"MIX", "EDIT", "TRANSP", "MEM LOC", "STATUS", "ALT WIN", "SUSPEND", "CREATE"};
static const char *const AM_MKF_HNAME[8] = {"INPUT", "SEND A", "PAN", "SEND B", "SEND C", "OUTPUT", "SEND D", "SEND E"};
static const char *am_mk_fn_name(uint32_t f)
{
    f %= AM_MKF_N;
    if (am_mk.proto == AM_MK_HUI && f >= AM_MKF_A_TRACK && f <= AM_MKF_GLOBAL)
        return AM_MKF_HNAME[f - AM_MKF_A_TRACK];
    if (am_mk.proto == AM_MK_HUI && f >= AM_MKF_V1 && f < AM_MKF_V1 + 8u)
        return AM_MKF_HWIN[f - AM_MKF_V1];
    if (am_mk.proto == AM_MK_HUI && f == AM_MKF_ZOOM)
        return "MODE (ZOOM)";
    if (am_mk.proto == AM_MK_HUI && f == AM_MKF_DROP)
        return "Q-PUNCH";                              /* (HUI's QUICKPUNCH: fits a pad cell) */
    return am_mk_ovr(f) ? am_mk_ovr(f)->name : AM_MKF_NAME[f];
}
/* a strip's buttons: MCU note base, HUI port (V-POT PUSH: MCU 0x20+s, HUI zone s port 5 "V-Sel") */
enum { AM_MKS_REC, AM_MKS_SOLO, AM_MKS_MUTE, AM_MKS_SEL, AM_MKS_VPUSH, AM_MKS_N };
static const uint8_t AM_MKS_NOTE[AM_MKS_N] = {0x00, 0x08, 0x10, 0x18, 0x20}, AM_MKS_PORT[AM_MKS_N] = {7, 3, 2, 1, 5};

static void am_mk_hui_switch(uint32_t zone, uint32_t port, uint32_t on)
{
    am_mk_short(0xB0, 0x0F, zone & 0x7Fu);
    am_mk_short(0xB0, 0x2F, ((on ? 0x40u : 0u) | (port & 0x0Fu)) & 0x7Fu);
}
static void am_mk_note(uint32_t note, uint32_t on) { am_mk_short(0x90, note & 0x7Fu, on ? 0x7Fu : 0u); }
static void am_mk_fn1(uint32_t f, uint32_t on)          /* f's own switch, no SHIFT */
{
    const am_mk_fn_t *x = &AM_MK_FN[f];
    uint32_t n = am_mk_note_of(f);
    if (am_mk.proto == AM_MK_HUI) {
        if (x->zone != 0xFFu)
            am_mk_hui_switch(x->zone, x->port & 7u, on);
    } else if (n != 0xFFu) {
        am_mk_note(n & 127u, on);
    }
    if (f == AM_MKF_SHIFT)
        am_mk.shift_dn = (uint8_t)(on != 0u);
}
static int am_mk_shifted(uint32_t f)                    /* f is a button pressed with SHIFT held */
{
    uint32_t n = am_mk_note_of(f);
    if (am_mk.proto == AM_MK_HUI)
        return AM_MK_FN[f % AM_MKF_N].zone != 0xFFu && (AM_MK_FN[f % AM_MKF_N].port & AM_MK_SH);
    return n != 0xFFu && (n & AM_MK_SH);
}
static void am_mkl_bank(int32_t d);
static void am_mk_fn(uint32_t f, uint32_t on)
{
    static uint8_t sh;                                  /* (the SHIFT pressed here; one held already is left alone) */
    f %= AM_MKF_N;
    if (on)                                             /* (LIVE meters: the bank's tracks counted) */
        am_mkl_bank(f == AM_MKF_BANK_L ? -8 : f == AM_MKF_BANK_R ? 8 : f == AM_MKF_CH_L ? -1 : f == AM_MKF_CH_R ? 1 : 0);
    if (on && am_mk_shifted(f) && !am_mk.shift_dn) {
        am_mk_fn1(AM_MKF_SHIFT, 1);
        sh = 1;
    }
    am_mk_fn1(f, on);
    if (!on && am_mk_shifted(f) && sh) {
        am_mk_fn1(AM_MKF_SHIFT, 0);
        sh = 0;
    }
}
static int am_mk_has(uint32_t f)                        /* the function exists in the protocol (and the DAW) */
{
    f %= AM_MKF_N;
    return am_mk.proto == AM_MK_HUI ? AM_MK_FN[f].zone != 0xFFu : (am_mk_note_of(f) != 0xFFu || f == AM_MKF_RTZ);
}
static const char *am_mk_not_in(void)
{
    return am_mk.proto == AM_MK_HUI ? "NOT IN HUI" : am_mk.prof == AM_MKD_CUBASE ? "NOT IN CUBASE"
           : am_mk.prof == AM_MKD_LIVE ? "NOT IN LIVE" : "NOT IN MCU";
}
static void am_mk_tap(uint32_t f)                       /* press + release at once (SMB's sendMomentary) */
{
    am_mk_fn(f, 1);
    am_mk_fn(f, 0);
}
/* RETURN TO ZERO: HUI's RTZ switch (zone 0F port 0); MCU has none: OPTION held + REWIND (Logic / Cubase: to the
 * start). on: the press, 0: the release */
static void am_mk_rtz(uint32_t on) __attribute__((unused));   /* (PATCH is CYCLE now: kept for a pad / pedal) */
static void am_mk_rtz(uint32_t on)
{
    if (am_mk.proto == AM_MK_HUI || am_mk_note_of(AM_MKF_RTZ) != 0xFFu) {   /* (Cubase: the left locator; Live: HOME) */
        am_mk_fn(AM_MKF_RTZ, on);
    } else if (on) {
        am_mk_fn(AM_MKF_OPTION, 1);
        am_mk_fn(AM_MKF_REW, 1);
    } else {
        am_mk_fn(AM_MKF_REW, 0);
        am_mk_fn(AM_MKF_OPTION, 0);
    }
}
static void am_mk_strip_btn(uint32_t kind, uint32_t s, uint32_t on)
{
    if (am_mk.proto == AM_MK_HUI)
        am_mk_hui_switch(s & 7u, AM_MKS_PORT[kind % AM_MKS_N], on);
    else
        am_mk_note(AM_MKS_NOTE[kind % AM_MKS_N] + (s & 7u), on);
}
static void am_mk_vpot(uint32_t n, int32_t d)            /* d detents, + clockwise */
{
    uint32_t a = (uint32_t)(d < 0 ? -d : d);
    if (!a)
        return;
    if (a > 63u)
        a = 63u;
    if (am_mk.proto == AM_MK_HUI)
        am_mk_short(0xB0, 0x40u + (n & 7u), (d >= 0 ? 0x40u : 0u) | a);
    else
        am_mk_short(0xB0, 0x10u + (n & 7u), (d < 0 ? 0x40u : 0u) | a);
}
static void am_mk_touch(uint32_t s, uint32_t on)
{
    if (am_mk.proto == AM_MK_HUI)
        am_mk_hui_switch(s & 7u, 0, on);
    else if (on)
        am_mk_short(0x90, s >= 8u ? 0x70u : 0x68u + s, 127);
    else
        am_mk_short(0x80, s >= 8u ? 0x70u : 0x68u + s, 0);
}
/* a fader moved to v (14 bit): touch first (held until 250 ms after the last move), then the position */
static void am_mk_fader_t(uint32_t s, uint32_t v, uint32_t rel)
{
    if (s > AM_MK_STRIPS)
        return;
    if (v > 16383u)
        v = 16383u;
    if (!((am_mk.touched >> s) & 1u)) {
        am_mk.touched |= (uint16_t)(1u << s);
        am_mk_touch(s, 1);
    }
    am_mk.touch_ms[s] = fm1_ms | 1u;
    am_mk.touch_rel[s] = (uint16_t)rel;
    if (am_mk.proto == AM_MK_HUI) {
        am_mk_short(0xB0, s & 7u, (v >> 7) & 0x7Fu);
        am_mk_short(0xB0, 0x20u + (s & 7u), v & 0x7Fu);
    } else {
        am_mk_short(0xE0u | (s & 15u), v & 0x7Fu, (v >> 7) & 0x7Fu);
    }
    am_mk.fader[s] = (uint16_t)v;                       /* (the last writer wins: the surface's own move) */
}
static void am_mk_fader(uint32_t s, uint32_t v) { am_mk_fader_t(s, v, AM_MK_TOUCH_MS); }

/* ---- what the screen / LEDs show ---- */
static int am_mk_led_note(uint32_t note) { return (am_mk.led[(note >> 3) & 15u] >> (note & 7u)) & 1; }
static int am_mk_led_fn(uint32_t f)
{
    const am_mk_fn_t *x = &AM_MK_FN[f % AM_MKF_N];
    if (am_mk.proto == AM_MK_HUI)
        return x->zone != 0xFFu && !am_mk_shifted(f) && ((am_mk.hled[x->zone & 31u] >> x->port) & 1);
    return am_mk_note_of(f) < 128u && am_mk_led_note(am_mk_note_of(f));
}
static int am_mk_blink_fn(uint32_t f)
{
    uint32_t n = am_mk_note_of(f);
    return am_mk.proto == AM_MK_MCU && n < 128u && ((am_mk.blink[(n >> 3) & 15u] >> (n & 7u)) & 1);
}
static int am_mk_led_strip(uint32_t kind, uint32_t s)
{
    if (am_mk.proto == AM_MK_HUI)
        return (am_mk.hled[s & 7u] >> AM_MKS_PORT[kind % AM_MKS_N]) & 1;
    return am_mk_led_note(AM_MKS_NOTE[kind % AM_MKS_N] + (s & 7u));
}
static int am_mk_selected(void)                         /* the strip whose SELECT LED is lit, -1 none */
{
    uint32_t s;
    for (s = 0; s < AM_MK_STRIPS; s++)
        if (am_mk_led_strip(AM_MKS_SEL, s))
            return (int)s;
    return -1;
}
/* < > : the previous / next track selected, as SMB's sendSelectPrevious / NextTrack: the neighbour strip's SELECT
 * tapped; at the bank's edge the window moves one channel first (CHANNEL < / >) and the edge strip is selected; none
 * selected: strip 1 */
static void am_mk_track_step(int dir)
{
    int s = am_mk_selected(), t;
    if (s < 0) {
        t = 0;
    } else {
        t = s + dir;
        if (t < 0) {
            am_mk_tap(AM_MKF_CH_L);
            t = 0;
        } else if (t > 7) {
            am_mk_tap(AM_MKF_CH_R);
            t = 7;
        }
    }
    am_mk_strip_btn(AM_MKS_SEL, (uint32_t)t, 1);
    am_mk_strip_btn(AM_MKS_SEL, (uint32_t)t, 0);
}
/* JOG: MCU CC 3C (SMB jogDeltaCC: CW 01-3F, CCW 40|n); HUI: CC 0D, CW 01-3F, CCW 41-7F (the HUI spec's jog wheel;
 * SMB has no HUI jog bytes) */
static void am_mk_jog(int32_t d)
{
    uint32_t a = (uint32_t)(d < 0 ? -d : d);
    if (!a)
        return;
    if (a > 63u)
        a = 63u;
    am_mk_short(0xB0, am_mk.proto == AM_MK_HUI ? 0x0Du : 0x3Cu, (d < 0 ? 0x40u : 0u) | a);
}
/* a mode key (ZOOM, MARKER, NUDGE) on, then n cursor taps (dir < 0: first, else second of the pair), then the mode as
 * it was: the key tapped on only if its LED was off, and tapped back off after */
static void am_mk_mode_steps(uint32_t mode, uint32_t neg, uint32_t pos, int32_t n)
{
    int was = am_mk_led_fn(mode);
    uint32_t i, k = (uint32_t)(n < 0 ? -n : n);
    if (!k || !am_mk_has(mode))
        return;
    if (k > 16u)
        k = 16u;
    if (!was)
        am_mk_tap(mode);
    for (i = 0; i < k; i++)
        am_mk_tap(n < 0 ? neg : pos);
    if (!was)
        am_mk_tap(mode);
}
static int am_mk_online(void)
{
    if (!am_mk.active)
        return 0;
    if (am_mk.proto == AM_MK_HUI)
        return am_mk.hui_on;
    return am_mk.confirmed || (am_mk.rx_ms && fm1_ms - (am_mk.rx_ms & ~1u) <= AM_MK_TRAFFIC_MS);
}
/* the meter 0..1000: the level as the DAW sent it, at once; none for 2 s, then falling 0.0006 of full scale a ms (SMB's
 * MeterBank's rate) so that it cannot stick */
static uint32_t am_mk_fall(uint32_t l, uint32_t since, uint32_t hold)
{
    uint32_t dt;
    if (!l || !since)
        return 0;
    dt = fm1_ms - (since & ~1u);
    if (dt <= hold)
        return l;
    dt = (dt - hold) * 6u / 10u;
    return dt >= l ? 0 : l - dt;
}
/* LIVE meters: SMK_AbletonPush (v9) running in Live next to its Mackie script sends the levels of the MCU bank's 8
 * tracks from Live's meter listeners (~40 / s, left and right: channel 11 / 12 CC 0-7, Live's scale 0..127, 0 dB at 108)
 * while the SMK asks for them (am_mkl_ask, each second). Which tracks the bank shows:
 * counted from BANK / CHANNEL pressed here, set right whenever a strip is selected (the script's selected track - the
 * strip). None for AM_MKL_MS: the DAW's own 13 steps again */
#define AM_MKL_MS 1000u
static struct {
    uint8_t l[AM_MK_STRIPS], r[AM_MK_STRIPS];
    uint32_t ms;                                        /* a level came at (| 1); 0 none */
    int16_t sel;                                        /* the script's selected track (visible + returns), -1 not known */
    int16_t off, cand;                                  /* the bank's first track; a correction seen (for 150 ms) */
    uint32_t cand_ms, req_ms;
    int16_t req_off;                                    /* the first track last asked for (-1 none) */
} am_mkl = {{0}, {0}, 0, -1, 0, -1, 0, 0, -1};
static int am_mkl_on(void) { return am_mkl.ms && fm1_ms - (am_mkl.ms & ~1u) < AM_MKL_MS; }
static int32_t am_mkl_db10(uint32_t s)                  /* strip s's LIVE level, tenths of a dB (Live's scale: 6 dB / 19);
                                                         * -1000: silent */
{
    uint32_t v = am_mkl.l[s % AM_MK_STRIPS] > am_mkl.r[s % AM_MK_STRIPS] ? am_mkl.l[s % AM_MK_STRIPS] : am_mkl.r[s % AM_MK_STRIPS];
    return v ? ((int32_t)v - 108) * 60 / 19 : -1000;
}
static uint32_t am_mkl_shown(uint32_t s)                /* .. on the MCU meters' scale (0..1000: the 12 steps' dB, between) */
{
    static const int16_t DB10[13] = {-700, -600, -500, -400, -300, -200, -140, -100, -80, -60, -40, -20, 0};
    int32_t d = am_mkl_db10(s);
    uint32_t i;
    if (d <= DB10[0])
        return 0;
    if (d >= 0)
        return 1000;
    for (i = 0; i < 12u && d >= DB10[i + 1]; i++)
        ;
    return (uint32_t)(((int32_t)i * 1000 + (d - DB10[i]) * 1000 / (DB10[i + 1] - DB10[i])) / 12);
}
static uint32_t am_mk_vu_shown(uint32_t s)
{
    s %= AM_MK_STRIPS + 2u;
    if (s < AM_MK_STRIPS && am_mkl_on())
        return am_mkl_shown(s);
    return am_mk_fall(am_mk.vu[s] * 1000u / 12u, am_mk.vu_ms[s], AM_MK_VU_HOLD_MS);
}
static int am_mkl_rx(const uint8_t *p)                  /* a message from SMK_AbletonPush on ARBI KEYS: 1 taken */
{
    uint32_t st = p[0], cc = p[1] & 127u, v = p[2] & 127u;
    if ((st == 0xBAu || st == 0xBBu) && cc < AM_MK_STRIPS) {   /* (ch 11 left, ch 12 right) */
        uint8_t *a = st == 0xBAu ? am_mkl.l : am_mkl.r;
        if (!am_mkl_on())
            am_mk.gen++;                                /* (LIVE shown: the page again) */
        am_mkl.ms = fm1_ms | 1u;
        if (a[cc] != v) {
            a[cc] = (uint8_t)v;
            am_mk.vgen++;
        }
        return 1;
    }
    if (st == 0xB8u && cc == 102u) {                    /* (the script's selected track) */
        am_mkl.sel = (int16_t)v;
        return 0;                                       /* (as before for the rest: FEEDBACK) */
    }
    return 0;
}
/* the ask (ARBI KEYS): F0 7D 'S' 'M' 'K' 01 <the bank's first track> F7. SysEx: Live gives it to the script alone, no
 * track records it (a CC would land in a MIDI clip where no script takes it) */
static void am_mkl_ask(uint32_t off)
{
    static const uint32_t K = (uint32_t)AM_CBL_KEYS << 4;
    am_usb_put(4u | K | 0xF0u << 8 | 0x7Du << 16 | (uint32_t)'S' << 24);
    am_usb_put(4u | K | (uint32_t)'M' << 8 | (uint32_t)'K' << 16 | 0x01u << 24);
    am_usb_put(6u | K | (off & 127u) << 8 | 0xF7u << 16);
}
static void am_mkl_bank(int32_t d)                      /* BANK / CHANNEL pressed here: the bank moved (as far as known) */
{
    int32_t o = am_mkl.off + d;
    am_mkl.off = (int16_t)(o < 0 ? 0 : o > 127 ? 127 : o);
}
static void am_mk_vu_set(uint32_t s, uint32_t v)        /* a level in (0..12): shown on the next frame */
{
    am_mk.vu[s] = (uint8_t)v;
    am_mk.vu_ms[s] = fm1_ms | 1u;
    am_mk.vgen++;
}
static int am_mk_vu_any(void)                           /* a meter falling (none sent for 2 s) */
{
    uint32_t s;
    for (s = 0; s < AM_MK_STRIPS + 2u; s++)
        if (am_mk.vu[s] && am_mk.vu_ms[s] && fm1_ms - (am_mk.vu_ms[s] & ~1u) > AM_MK_VU_HOLD_MS &&
            am_mk_vu_shown(s))
            return 1;
    return 0;
}
/* the timecode as SMB shows it (mcu.ts timecode()): left to right, ':' after a dotted digit, or after digits 2 / 4 / 6
 * when none is dotted, trimmed; o: 24 bytes */
static void am_mk_timecode(char *o)
{
    uint32_t i, k = 0, a;
    for (i = 10; i-- > 0;) {
        o[k++] = am_mk.tc[i] ? am_mk.tc[i] : ' ';
        if (am_mk.tcdot ? (am_mk.tcdot >> i) & 1u : (i == 2u || i == 4u || i == 6u))
            o[k++] = ':';
    }
    o[k] = 0;
    for (a = 0; o[a] == ' '; a++)
        ;
    for (i = 0; o[a + i]; i++)
        o[i] = o[a + i];
    o[i] = 0;
    while (i && o[i - 1u] == ' ')
        o[--i] = 0;
}
static char am_mk_seg(uint32_t v)                       /* MCU 7-segment character (mcu.ts segChar) */
{
    uint32_t c = v & 0x3Fu;
    return (char)(c <= 9u ? c + 0x30u : c < 0x20u ? c + 0x40u : c);
}
static char am_mk_ascii(uint32_t b) { return b >= 0x20u && b < 0x7Fu ? (char)b : ' '; }   /* (MCU LCD) */
static char am_mk_hascii(uint32_t b) { return b >= 0x20u && b <= 0x7Fu ? (char)b : ' '; }  /* (HUI: hui.ts ascii) */
static char am_mk_hui_tchar(uint32_t b, int *dot)       /* HUI time digit (hui.ts huiTimeChar) */
{
    *dot = 0;
    if (b <= 0x0Fu)
        return (char)(b <= 9u ? 0x30u + b : 0x41u + b - 10u);
    if (b <= 0x1Fu) {
        *dot = 1;
        b -= 0x10u;
        return (char)(b <= 9u ? 0x30u + b : 0x41u + b - 10u);
    }
    if (b == 0x30u) {                                   /* (a dot alone) */
        *dot = 1;
        return 0;
    }
    return ' ';
}

static void am_mk_clear(void)                           /* the host's state forgotten (another protocol, a restart) */
{
    memset(am_mk.lcd, ' ', sizeof am_mk.lcd);
    memset(am_mk.tc, ' ', sizeof am_mk.tc);
    am_mk.asgn[0] = am_mk.asgn[1] = ' ';
    am_mk.tcdot = 0;
    memset(am_mk.ring, 0, sizeof am_mk.ring);
    memset(am_mk.vu, 0, sizeof am_mk.vu);
    memset(am_mk.vu_ms, 0, sizeof am_mk.vu_ms);
    am_mk.over = 0;
    am_mk.shift_dn = 0;
    am_mk.fknown = 0;
    memset(am_mk.led, 0, sizeof am_mk.led);
    memset(am_mk.blink, 0, sizeof am_mk.blink);
    memset(am_mk.hled, 0, sizeof am_mk.hled);
    memset(am_mk.hdisp, ' ', sizeof am_mk.hdisp);
    memset(am_mk.hlarge, ' ', sizeof am_mk.hlarge);
    am_mk.htime[0] = 0;
    am_mk.gen++;
}

/* ---- in ---- */
static void am_mk_rx_sysex(const uint8_t *p, uint32_t n)   /* the bytes between F0 and F7 */
{
    uint32_t id, cmd, i, k;
    if (n < 5u || p[0] != 0x00 || p[1] != 0x00 || p[2] != 0x66)
        return;
    id = p[3];
    cmd = p[4];
    if (am_mk.proto == AM_MK_HUI) {
        if (id != 0x05u)
            return;
        i = 5;
        if (cmd == 0x00u && n > 5u) {
            cmd = p[5];
            i = 6;
        }
        if (cmd == 0x10u && i < n) {                    /* strip text: zone, 4 chars */
            uint32_t z = p[i++] & 7u;
            for (k = 0; k < 4u; k++)
                am_mk.hdisp[z][k] = i < n ? am_mk_hascii(p[i++]) : ' ';
        } else if (cmd == 0x11u) {                      /* the time: rightmost digit first */
            char t[32];
            uint32_t m = 0;
            for (k = n; k-- > i && m < 28u;) {
                int dot;
                char c = am_mk_hui_tchar(p[k], &dot);
                if (c)
                    t[m++] = c;
                if (dot)
                    t[m++] = '.';
            }
            t[m] = 0;
            while (m && t[m - 1u] == ' ')
                t[--m] = 0;
            for (k = 0; t[k] == ' '; k++)
                ;
            str_cpy(am_mk.htime, t + k, sizeof am_mk.htime);
        } else if (cmd == 0x12u) {                      /* the large display: slice, 10 chars, ... */
            while (i + 1u < n) {
                uint32_t sl = p[i++] & 7u;
                for (k = 0; k < 10u; k++)
                    am_mk.hlarge[sl][k] = i < n ? am_mk_hascii(p[i++]) : ' ';
            }
        } else {
            return;
        }
        am_mk.rx_ms = fm1_ms | 1u;
        am_mk.gen++;
        return;
    }
    if (cmd == 0x12u && n >= 6u) {                      /* the LCD (any id, as SMB's applyScribble) */
        uint32_t o = p[5] & 0x7Fu;
        for (i = 6; i < n && o < 112u; i++, o++)
            am_mk.lcd[o] = am_mk_ascii(p[i]);
        am_mk.rx_ms = fm1_ms | 1u;
        am_mk.gen++;
        return;
    }
    for (k = 0; k < 4u && AM_MK_IDS[k] != id; k++)
        ;
    if (k == 4u)
        return;                                         /* (HUI's 05 and others: not a Mackie Control query) */
    if (cmd == 0x00u) {                                 /* Device Query: our Query, one per id per 500 ms */
        if (!am_mk.qry_ms[k] || fm1_ms - (am_mk.qry_ms[k] & ~1u) >= AM_MK_QREPLY_MS) {
            am_mk.qry_ms[k] = fm1_ms | 1u;
            am_mk_query(id);
        }
    } else if (cmd == 0x02u) {                          /* Host Connection Reply: confirm, go online */
        am_mk_confirm(id);
        am_mk.id = (uint8_t)id;
        am_mk.confirmed = 1;
        am_mk.rx_ms = fm1_ms | 1u;
        am_mk.gen++;
    }
}
static void am_mk_rx_short(const uint8_t *p)
{
    uint32_t st = p[0] & 0xF0u, ch = p[0] & 15u, d1 = p[1] & 0x7Fu, d2 = p[2] & 0x7Fu;
    if (am_mk.proto == AM_MK_HUI) {
        if ((p[0] == 0x90u && d1 == 0 && d2 == 0) || (p[0] == 0x80u && d1 == 0)) {   /* the ping */
            am_mk_short(0x90, 0x00, 0x7F);
            am_mk.ping_ms = fm1_ms | 1u;
            am_mk.n_ping++;
            if (!am_mk.hui_on) {
                am_mk.hui_on = 1;
                am_mk.gen++;
            }
            return;
        }
        if (st == 0xB0u) {
            if (d1 == 0x0Cu) {
                am_mk.hzone = (uint8_t)d2;
                return;
            } else if (d1 == 0x2Cu) {
                uint32_t z = am_mk.hzone & 31u, b = 1u << (d2 & 7u);
                if ((d2 & 0x0Fu) >= 8u)
                    return;
                am_mk.hled[z] = (uint8_t)(d2 & 0x40u ? am_mk.hled[z] | b : am_mk.hled[z] & ~b);
            } else if (d1 <= 0x07u) {
                am_mk.hmsb[d1] = (uint8_t)d2;
                return;
            } else if (d1 >= 0x20u && d1 <= 0x27u) {
                am_mk.fader[d1 - 0x20u] = (uint16_t)(am_mk.hmsb[d1 - 0x20u] << 7 | d2);
                am_mk.fknown |= (uint16_t)(1u << (d1 - 0x20u));
            } else if (d1 >= 0x10u && d1 <= 0x17u) {
                am_mk.ring[d1 - 0x10u] = (uint8_t)d2;
            } else {
                return;
            }
        } else if (p[0] == 0xA0u && d1 <= 7u && (d2 >> 4) <= 1u && (d2 & 15u) <= 12u) {
            if (!(d2 >> 4) || (d2 & 15u) >= am_mk.vu[d1] || fm1_ms - (am_mk.vu_ms[d1] & ~1u) > AM_MK_SIDE_MS)
                am_mk_vu_set(d1, d2 & 15u);             /* (one bar per strip: left, or a louder right) */
            am_mk.rx_ms = fm1_ms | 1u;                  /* (a meter: the meters alone redrawn, not gen) */
            return;
        } else {
            return;
        }
        am_mk.rx_ms = fm1_ms | 1u;
        am_mk.gen++;
        return;
    }
    if (st == 0xE0u) {                                  /* a fader (ch 0-7, 8 master) */
        if (ch > AM_MK_STRIPS)
            return;
        am_mk.fader[ch] = (uint16_t)(d2 << 7 | d1);
        am_mk.fknown |= (uint16_t)(1u << ch);
    } else if (p[0] == 0xD1u) {                         /* MASTER's meter, where the DAW sends it: L / R << 4 | step */
        if ((d1 >> 4) > 1u || (d1 & 15u) > 12u)
            return;
        am_mk_vu_set(AM_MK_STRIPS + (d1 >> 4), d1 & 15u);
        am_mk.rx_ms = fm1_ms | 1u;
        return;
    } else if (p[0] == 0xD0u) {                         /* a meter: strip << 4 | step */
        uint32_t s = d1 >> 4, v = d1 & 15u;
        if (s >= AM_MK_STRIPS)
            return;
        if (v <= 12u) {
            am_mk_vu_set(s, v);
        } else if (v == 0x0Eu) {
            am_mk.over |= (uint8_t)(1u << s);
        } else if (v == 0x0Fu) {
            am_mk.over &= (uint8_t)~(1u << s);
        } else {
            return;
        }
        am_mk.vgen++;
        am_mk.rx_ms = fm1_ms | 1u;
        return;
    } else if (st == 0xB0u) {
        if (d1 >= 0x30u && d1 <= 0x37u) {
            am_mk.ring[d1 - 0x30u] = (uint8_t)d2;
        } else if (d1 >= 0x40u && d1 <= 0x49u) {
            uint32_t i = d1 - 0x40u, off = (d2 & 0x3Fu) == 0x3Fu;
            am_mk.tc[i] = off ? ' ' : am_mk_seg(d2);
            if (!off && (d2 & 0x40u))
                am_mk.tcdot |= (uint16_t)(1u << i);
            else
                am_mk.tcdot &= (uint16_t)~(1u << i);
        } else if (d1 == 0x4Au || d1 == 0x4Bu) {
            am_mk.asgn[d1 - 0x4Au] = (d2 & 0x3Fu) == 0x3Fu ? ' ' : am_mk_seg(d2);
        } else {
            return;
        }
    } else if (st == 0x90u || st == 0x80u) {            /* LED: note on > 0 on; note off / 0 off */
        uint32_t b = 1u << (d1 & 7u);
        if (st == 0x90u && d2)
            am_mk.led[d1 >> 3] |= (uint8_t)b;
        else
            am_mk.led[d1 >> 3] &= (uint8_t)~b;
        if (st == 0x90u && d2 == 1u)
            am_mk.blink[d1 >> 3] |= (uint8_t)b;
        else
            am_mk.blink[d1 >> 3] &= (uint8_t)~b;
    } else {
        return;
    }
    am_mk.rx_ms = fm1_ms | 1u;
    am_mk.gen++;
}

/* ---- the adapter ---- */
static void am_mcu_start(void)
{
    am_mk.active = 1;
    am_mk.confirmed = 0;
    am_mk.hui_on = 0;
    am_mk.rx_ms = am_mk.ping_ms = 0;
    memset(am_mk.qry_ms, 0, sizeof am_mk.qry_ms);
    if (!am_mk.id)
        am_mk.id = 0x14;
    am_mk_clear();
    am_mk.start_ms = am_mk.proto == AM_MK_MCU ? fm1_ms | 1u : 0u;   /* (the proactive queries, 100 ms on) */
}
static void am_mcu_release_all(void)
{
    uint32_t s;
    for (s = 0; s <= AM_MK_STRIPS; s++)
        if ((am_mk.touched >> s) & 1u)
            am_mk_touch(s, 0);
    am_mk.touched = 0;
}
static void am_mcu_send(const am_msg_t *m)
{
    if (m->type != AM_M_ACTIVATE)
        return;
    if (m->val) {
        am_mcu_start();
    } else {
        am_mcu_release_all();
        am_mk.active = 0;
    }
}
static void am_mcu_on_rx(const uint8_t *p, uint32_t n)
{
    if (!am_mk.active)
        return;
    am_mk.n_rx++;
    if (n == 3u && (p[0] & 0x80u))
        am_mk_rx_short(p);
    else
        am_mk_rx_sysex(p, n);
}
static void am_mcu_poll(void)
{
    uint32_t s, k;
    if (!am_mk.active)
        return;
    if (am_mk.start_ms && fm1_ms - (am_mk.start_ms & ~1u) >= AM_MK_START_MS) {
        am_mk.start_ms = 0;
        if (am_mk.proto == AM_MK_MCU)
            for (k = 0; k < 4u; k++)
                am_mk_query(AM_MK_IDS[k]);
    }
    for (s = 0; s <= AM_MK_STRIPS; s++)                 /* touch released 250 ms after the last move */
        if (((am_mk.touched >> s) & 1u) && fm1_ms - (am_mk.touch_ms[s] & ~1u) >= am_mk.touch_rel[s]) {
            am_mk.touched &= (uint16_t)~(1u << s);
            am_mk_touch(s, 0);
        }
    if (am_mk.proto == AM_MK_HUI && am_mk.hui_on && fm1_ms - (am_mk.ping_ms & ~1u) > AM_MK_HUI_LOST_MS) {
        am_mk.hui_on = 0;                               /* the link lost: no stale LEDs */
        memset(am_mk.hled, 0, sizeof am_mk.hled);
        am_mk.gen++;
    }
}
static void am_mk_set_proto(uint32_t pr)                /* MCU <-> HUI (one at a time) */
{
    am_mcu_release_all();
    am_mk.proto = (uint8_t)(pr % AM_MK_N);
    if (am_mk.active)
        am_mcu_start();
}

static const am_proto_t AM_PROTO_MCU = {"MCU/HUI", am_mcu_send, am_mcu_on_rx, am_mcu_poll};
