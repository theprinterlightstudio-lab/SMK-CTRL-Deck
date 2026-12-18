/* SPDX-License-Identifier: GPL-3.0-only */
/* DAW MODE's ABLETON PUSH (GLOBE + FADER BANK): the SMK as the controller of the remote script SMK_AbletonPush
 * (SMK_AbletonPush/smk_ableton_push.py). Live: Settings > Link, Tempo & MIDI, Control Surface SMK_AbletonPush, input and
 * output ARBI MIDI (Port 2) = the USB cable AM_CBL_KEYS. Everything is a CC on channel 9 (0xB8), the same number both
 * ways (the script's CC_* constants): the control to Live, its state back (abl.v).
 *
 *   KNOB BANK  the previous page, FADER BANK the next (round): 1 PUSH (the pads big), 2 PUSH KNOBS (the same controls,
 *              the knobs big), 3 MIXER, 4 PARAM, 5 STRIP; the page's name top right
 *   K1-K8      1, 2: PAN 1-4, the active rows, the track box, the track, the tempo; 3: VOL 1-4, PAN 1-4; 4: PARAM 1-8;
 *              5: the selected track's VOL PAN SEND A SEND B, MASTER, MASTER PAN, the track, the tempo
 *   F1-F4      VOL 1-4 of the track box (every page)
 *   the box    4 scenes x 4 tracks (Live's frame, page 1's grid); the pads play two of its scenes, the active rows
 *   pads       every page: 1-4 / 9-12 the clips of the active rows, 5 / 13 launch those scenes, 6 ARM, 7 REC, 8 / 16
 *              the active rows up / down (at the box's edge the box moves), 14 PLAY, 15 STOP ALL (clips)
 *              page 3: 1-4 MUTE, 9-12 SOLO of the box's tracks; 16: 1-4 become ARM, 8: MUTE again
 *              page 4 (PARAM): 1 the device on / off (yellow), 2 HOT SWAP (orange; tapped: on / off, held: while held),
 *              3 (blue) Mouse Mode's knobs and screen on / off (on: blinking green), 4-6 the device's first 3 on / off
 *              parameters (magenta), 7 / 8 the previous / next device, 9-16 devices 1-8 (selected, appointed, shown in
 *              Live; the one picked again: its next 8 parameters). Top left the device's name, the knobs the parameters'
 *              names and values as Live shows them (the script's texts: CC 34 the slot, 35 a character, 36 the end)
 *   PATCH      the pads play notes (MIDI CTRL's: 36.. the bottom row, 44.. the top, its channel and curve) for drums and
 *              samples, on ARBI MIDI (Port 1: the port Live's tracks listen to); again: the clips. Not on pages 3, 4
 *   < >        the track; GLOBE held, page 4: the previous / next device, into racks; PARA rewind, FX forward, SEQ stop, SEQ PLAY, SEQ REC;
 *              BT tap tempo, lit on the beat while Live plays
 *   pedal      PEDAL SETUP's: PLAY / STOP (CC 74 as PLAY), else CC 37: the action + 1 (TAP), + 33 held / + 65 let go
 *              (MOMENTARY); OFF: CC 64 as MIDI CTRL's
 *   GLOBE      tapped (before: nothing, a modifier alone): PEDAL SETUP (the pedal's action, TAP / MOMENTARY, Live's
 *              transport states); again, KNOB BANK, FADER BANK: closed. Held with KNOB BANK, FADER BANK, PARA, < >: as before
 *   PARAM's pad 3 (its Mouse Mode): K1-K6 Mouse Mode's, K7 the scroll wheel (up / down; no left / right here), K8 the
 *              AI KNOB: turns the control last clicked in Live, any (CC 9: 64 + the turn; the script answers its name, text
 *              22, its value, text 23)
 *   OCT- OCT+  PARAM: its half A / B, the pair of banks' first / second 8 parameters (CC 65: 1 / 127); "PARAM A" /
 *              "PARAM B" top right (CC 103: the bank, from 1; odd A, even B), the bank's name a moment. The device's pad
 *              (9-16) again: the next pair, A (after the last: the first). The other pages: the keys' octave
 *   SEQ REC    PARAM: held (0.4 s, or a knob / pad meanwhile): LEARN. Click a control of the device in Live (its name in
 *              the header), then turn K1-K8 or press pad 4-6: it is that knob's / pad's (the script keeps it per device
 *              type and bank). OCT- held + a knob / pad: that one back to Live's own; OCT+: all of the device's back. Let
 *              go: done; tapped: RECORD as on the other pages. CC 39: 127 / 0 learn on / off, 1-8 knob, 9-11 pad (+ 32:
 *              cleared), 64 all cleared; CC 18 / 19 back: the learned ones (bits: knobs 1-7; knob 8, pads 4-6)
 *   GLOBE + PARA  MIDI CTRL's Mouse Mode (am_mouse.c), its settings, knobs and pads; the faders, the transport and the
 *              keys stay this mode's. PARA held + a pad saves its position; PARA tapped, KNOB BANK, GLOBE + PARA: back
 * The keys, OCT- OCT+ and the wheels play as in DAW MODE. */
#define AM_ABL_CH 8u
#define AM_ABL_LOST_MS 3500u                            /* (the script's heartbeat: 1 s) */
#define AM_ABL_SHOW_MS 1000u                            /* page 1: a value in its knob's cell after a move */
enum {
    AM_AC_VOL = 1, AM_AC_PAN = 5, AM_AC_PARAM = 10, AM_AC_SVOL = 20, AM_AC_SPAN, AM_AC_SENDA, AM_AC_SENDB, AM_AC_MASTER,
    AM_AC_MPAN, AM_AC_TOGGLE = 26, AM_AC_NTOGGLE = 29, AM_AC_DSCENE = 30, AM_AC_DBOX, AM_AC_DTRACK, AM_AC_DTEMPO,
    AM_AC_AI = 9, AM_AC_LMASK = 18, AM_AC_LMASK2 = 19,
    AM_AC_TSLOT = 34, AM_AC_TCHAR, AM_AC_TEND, AM_AC_SONG, AM_AC_SONGST, AM_AC_LEARN, AM_AC_PAD = 40,
    AM_AC_PBANK = 103,
    AM_AC_DEVON = 56, AM_AC_HOTSWAP, AM_AC_DEVPICK, AM_AC_TRKPREV = 60,
    AM_AC_TRKNEXT, AM_AC_DEVPREV, AM_AC_DEVNEXT, AM_AC_DEVBANK = 65, AM_AC_TAP, AM_AC_BEAT, AM_AC_DEV, AM_AC_NDEV,
    AM_AC_REW = 71, AM_AC_FWD, AM_AC_STOP,
    AM_AC_PLAY, AM_AC_REC, AM_AC_METER = 76, AM_AC_DB = 80, AM_AC_ARM = 86, AM_AC_NPARAM = 90, AM_AC_NTRACK, AM_AC_NSEND, AM_AC_ACTIVE, AM_AC_CTL, AM_AC_TRACK = 102,
    AM_AC_SCENE = 104, AM_AC_BOX, AM_AC_BPM_HI, AM_AC_BPM_LO, AM_AC_SMETER = 108, AM_AC_HELLO = 110,
    AM_AC_MUTE = 112, AM_AC_SOLO = 116
};
/* AM_AC_DEVON: pressed 127 (the device on / off), back 127 on / 0 off; AM_AC_HOTSWAP: 127 on, 1 off, back 127 / 0;
 * AM_AC_DEVPICK: 1..8 the device (0: let go). From the script: AM_AC_PAD + row * 4 + track the box's 16 clips; AM_AC_ACTIVE the first active row (0..2); AM_AC_CTL + n
 * the control pads 5-8, 13-16. Their states: */
enum { AM_AS_OFF = 0, AM_AS_READY = 50, AM_AS_QUEUED = 100, AM_AS_REC = 110, AM_AS_ON = 127 };
enum { AM_AK_NUM, AM_AK_VOL, AM_AK_PAN, AM_AK_REL };
typedef struct { uint8_t cc, kind; char name[8]; } am_abl_ctl_t;
enum { AM_ABP_CLIPS, AM_ABP_KNOBS, AM_ABP_TRACKS, AM_ABP_DEVICE, AM_ABP_SEL, AM_ABP_N };
static const char *const AM_ABP_NAME[AM_ABP_N] = {"PUSH", "PUSH KNOBS", "MIXER", "PARAM", "STRIP"};
#define AM_ABL_SWAP_MS 500u                             /* PARAM's pad 2 held this long: HOT SWAP while held */
enum { AM_APP_ON = 0, AM_APP_SWAP = 1, AM_APP_MOUSE = 2, AM_APP_TOG = 3, AM_APP_PREV = 6, AM_APP_NEXT = 7 };  /* PARAM's
                                                                                                  * pads (3-5 toggles) */
/* the script's texts: 0 the device's name, 1-8 the parameters' names, 9-11 the toggles', 12-19 the parameters' values,
 * 20 LEARN's: the control clicked in Live ("" none, "!" not the device's), 21 the bank's name (Live's) */
enum { AM_AT_DEV = 0, AM_AT_PNAME = 1, AM_AT_TNAME = 9, AM_AT_PTEXT = 12, AM_AT_LEARN = 20, AM_AT_BANK, AM_AT_AINAME,
       AM_AT_AITEXT, AM_AT_N };   /* (22, 23: the AI KNOB's control: its name, its value) */
#define AM_ABL_LEARN_MS 400u                            /* SEQ REC held this long on PARAM: LEARN */
#define AM_ABL_BANK_MS 1500u                            /* a new bank: its name in the header this long */
static const am_abl_ctl_t AM_ABL_KNOB[4][8] = {
    {{5, AM_AK_PAN, "PAN"}, {6, AM_AK_PAN, "PAN"}, {7, AM_AK_PAN, "PAN"}, {8, AM_AK_PAN, "PAN"},
     {AM_AC_DSCENE, AM_AK_REL, "SCENE"}, {AM_AC_DBOX, AM_AK_REL, "BOX"}, {AM_AC_DTRACK, AM_AK_REL, "TRACK"},
     {AM_AC_DTEMPO, AM_AK_REL, "TEMPO"}},
    {{1, AM_AK_VOL, "VOL"}, {2, AM_AK_VOL, "VOL"}, {3, AM_AK_VOL, "VOL"}, {4, AM_AK_VOL, "VOL"},
     {5, AM_AK_PAN, "PAN"}, {6, AM_AK_PAN, "PAN"}, {7, AM_AK_PAN, "PAN"}, {8, AM_AK_PAN, "PAN"}},
    {{10, AM_AK_NUM, "PARAM"}, {11, AM_AK_NUM, "PARAM"}, {12, AM_AK_NUM, "PARAM"}, {13, AM_AK_NUM, "PARAM"},
     {14, AM_AK_NUM, "PARAM"}, {15, AM_AK_NUM, "PARAM"}, {16, AM_AK_NUM, "PARAM"}, {17, AM_AK_NUM, "PARAM"}},
    {{AM_AC_SVOL, AM_AK_VOL, "VOLUME"}, {AM_AC_SPAN, AM_AK_PAN, "PAN"}, {AM_AC_SENDA, AM_AK_NUM, "SEND A"},
     {AM_AC_SENDB, AM_AK_NUM, "SEND B"}, {AM_AC_MASTER, AM_AK_VOL, "MASTER"}, {AM_AC_MPAN, AM_AK_PAN, "MST PAN"},
     {AM_AC_DTRACK, AM_AK_REL, "TRACK"}, {AM_AC_DTEMPO, AM_AK_REL, "TEMPO"}}};
static const char *const AM_ABL_CTLN[8] = {"SCENE", "ARM", "REC", "UP", "SCENE", "PLAY", "STOP", "DOWN"};   /* (as on the
                                                                                               * pads: 7 REC, 15 STOP) */
static struct {
    uint8_t page, linked;                               /* AM_ABP_*; the script answers */
    uint8_t v[128];                                     /* per CC: the value, as sent or as the script said */
    uint8_t drums, arm;                                 /* PATCH: the pads play notes; page 3: pads 1-4 ARM, not MUTE */
    uint16_t held;                                      /* pads held .. */
    uint8_t hold[16];                                   /* .. what each sent: a CC, 0x80 + a note, 0 nothing */
    uint32_t rx_ms, hello_ms, say_ms;
    uint32_t beat, beat_ms;                             /* the place in the beat, 0..999, at beat_ms */
    const am_abl_ctl_t *say;                            /* the control moved last: page 1 shows its value */
    uint8_t peek, blink;                                /* PARAM's pad 3 on: Mouse Mode's knobs; its LED's phase */
    char dname[17], pname[8][10], tname[3][6], ptext[8][10];     /* the script's texts (above) */
    char tbuf[21];                                      /* .. one coming: its slot, its length */
    uint8_t tslot, tlen;
    uint8_t pset, gdown;                                /* PEDAL SETUP shown; GLOBE down (tapped: it) */
    uint8_t ped_dn;                                     /* the pedal's action down (MOMENTARY: its release owed) */
    uint8_t swap, swap_was;                             /* PARAM's pad 2 held: HOT SWAP's; on before it */
    uint32_t swap_ms;
    uint8_t texts;                                      /* the script sends texts (its names: what exists) */
    uint8_t lrn;                                        /* SEQ REC on PARAM: 1 down, 2 LEARN */
    uint32_t lrn_ms, bname_ms;
    char lname[21], bname[13];                          /* LEARN's control; the bank's name (shown from bname_ms) */
    char ainame[10], aitext[10];                        /* the AI KNOB's control: its name, its value */
    uint8_t mr[4], stereo;                              /* MIXER: the right sides (CC 76-79 on channel 10; none: the left) */
    uint8_t smr;                                        /* STRIP: the selected track's right side (CC 108 on channel 10) */
} abl;

static void am_abl_cc(uint32_t cc, uint32_t v)
{
    am_txc = AM_CBL_KEYS;
    am_tx(am_midi_proto(), AM_M_CC, AM_ABL_CH, cc, v, 0);
}
static const am_abl_ctl_t *am_abl_ctl(uint32_t k)
{
    return &AM_ABL_KNOB[abl.page <= AM_ABP_KNOBS ? 0u : abl.page - 1u][k & 7u];
}
static int am_abl_avail(const am_abl_ctl_t *c)
{
    if (!abl.linked)
        return 0;
    if (c->cc >= AM_AC_VOL && c->cc < AM_AC_PAN)
        return (uint32_t)(c->cc - AM_AC_VOL) < abl.v[AM_AC_NTRACK];
    if (c->cc >= AM_AC_PAN && c->cc < AM_AC_PAN + 4u)
        return (uint32_t)(c->cc - AM_AC_PAN) < abl.v[AM_AC_NTRACK];
    if (c->cc >= AM_AC_PARAM && c->cc < AM_AC_PARAM + 8u)   /* (a bank with a gap: no name there) */
        return (uint32_t)(c->cc - AM_AC_PARAM) < abl.v[AM_AC_NPARAM] && (!abl.texts || abl.pname[c->cc - AM_AC_PARAM][0]);
    if (c->cc == AM_AC_SENDA || c->cc == AM_AC_SENDB)
        return (uint32_t)(c->cc - AM_AC_SENDA) < abl.v[AM_AC_NSEND];
    return 1;
}
static void am_abl_name(const am_abl_ctl_t *c, char *b, uint32_t n)   /* "PAN 5": the track's number, not the knob's */
{
    str_cpy(b, c->name, n);
    if (c->cc < AM_AC_PARAM) {
        str_cpy(b + str_len(b), " ", n - str_len(b));
        fmt_int(b + str_len(b), (int32_t)abl.v[AM_AC_BOX] + 1 + (c->cc - 1) % 4);
    } else if (c->cc < AM_AC_PARAM + 8u && abl.pname[c->cc - AM_AC_PARAM][0]) {  /* Live's name for it */
        str_cpy(b, abl.pname[c->cc - AM_AC_PARAM], n);
    } else if (c->cc < AM_AC_PARAM + 8u) {
        str_cpy(b + str_len(b), " ", n - str_len(b));
        fmt_int(b + str_len(b), c->cc - AM_AC_PARAM + 1);
    }
}
static void am_abl_range(char *b, uint32_t from, uint32_t len)        /* "5-8" */
{
    fmt_int(b, (int32_t)from + 1);
    str_cpy(b + str_len(b), "-", 2);
    fmt_int(b + str_len(b), (int32_t)(from + len));
}
static void am_abl_text(const am_abl_ctl_t *c, char *b)               /* the value, 9 characters at most */
{
    int32_t v = abl.v[c->cc];
    if (!am_abl_avail(c)) {
        str_cpy(b, "--", 10);
    } else if (c->cc >= AM_AC_PARAM && c->cc < AM_AC_PARAM + 8u && abl.ptext[c->cc - AM_AC_PARAM][0]) {
        str_cpy(b, abl.ptext[c->cc - AM_AC_PARAM], 10);  /* (Live's own: "-6.0 dB", "440 Hz", "On") */
    } else if (c->kind == AM_AK_VOL) {                  /* the script's dB: 0 silent, else dB + 110 */
        v = abl.v[AM_AC_DB + (c->cc < AM_AC_PAN ? c->cc - AM_AC_VOL : c->cc == AM_AC_SVOL ? 4u : 5u)];
        if (!v) {
            str_cpy(b, "-INF", 10);
        } else {
            fmt_int(b, v - 110);
            str_cpy(b + str_len(b), "dB", 3);
        }
    } else if (c->kind == AM_AK_PAN) {                  /* Live's: 50L .. C .. 50R */
        if (v == 64) {
            str_cpy(b, "C", 10);
        } else {
            fmt_int(b, v < 64 ? (64 - v) * 50 / 64 : (v - 64) * 50 / 63);
            str_cpy(b + str_len(b), v < 64 ? "L" : "R", 2);
        }
    } else if (c->cc == AM_AC_DSCENE) {
        am_abl_range(b, (uint32_t)abl.v[AM_AC_SCENE] + abl.v[AM_AC_ACTIVE], 2);
    } else if (c->cc == AM_AC_DBOX) {
        am_abl_range(b, abl.v[AM_AC_BOX], 4);
    } else if (c->cc == AM_AC_DTRACK) {
        fmt_int(b, (int32_t)abl.v[AM_AC_TRACK] + 1);
    } else if (c->cc == AM_AC_DTEMPO) {                 /* BPM * 10 in two CCs */
        int32_t t = (int32_t)abl.v[AM_AC_BPM_HI] << 7 | abl.v[AM_AC_BPM_LO];
        fmt_int(b, t / 10);
        str_cpy(b + str_len(b), ".", 2);
        fmt_int(b + str_len(b), t % 10);
    } else {
        fmt_int(b, v * 100 / 127);
        str_cpy(b + str_len(b), "%", 2);
    }
}
static void am_abl_moved(const am_abl_ctl_t *c)
{
    abl.say = c;
    abl.say_ms = fm1_ms;
    am.dirty |= AM_D_CARDS;
}
static void am_abl_hello(void)                          /* asks the script for everything */
{
    abl.hello_ms = fm1_ms;
    am_abl_cc(AM_AC_HELLO, 127);
}
static void am_abl_start(void)
{
    memset(&abl, 0, sizeof abl);
    am_abl_hello();
    am.dirty |= AM_D_ALL;
}
static int am_abl_peeking(void) { return AM_ABL() && abl.peek; }
static int am_abl_drums(void) { return abl.drums && abl.page != AM_ABP_TRACKS && abl.page != AM_ABP_DEVICE; }
static uint32_t am_abl_note(uint32_t p) { return p >= 8u ? 36u + (p - 8u) : 44u + p; }
static int am_abl_tog(uint32_t p)                       /* PARAM's pads 4-6: the device has that toggle */
{
    return p >= AM_APP_TOG && p < AM_APP_TOG + 3u && p - AM_APP_TOG < abl.v[AM_AC_NTOGGLE] &&
           (!abl.texts || abl.tname[p - AM_APP_TOG][0]);
}
static int am_abl_learned(uint32_t k)                   /* LEARN: knob 0-7, pad 4-6 as 8-10, is the user's */
{
    return (((uint32_t)abl.v[AM_AC_LMASK2] << 7 | abl.v[AM_AC_LMASK]) >> k) & 1u;
}
static void am_abl_learn_on(void)
{
    if (abl.lrn == 1u) {
        abl.lrn = 2;
        abl.lname[0] = 0;
        am_abl_cc(AM_AC_LEARN, 127);
        am.dirty |= AM_D_ALL;
    }
}
static void am_abl_learn_off(void)
{
    if (abl.lrn == 2u)
        am_abl_cc(AM_AC_LEARN, 0);
    if (abl.lrn)
        am.dirty |= AM_D_ALL;
    abl.lrn = 0;
}
/* LEARN on: a knob / pad 4-6 takes the control clicked in Live (OCT- held: back to Live's own); OCT+ all back. 1: taken */
static int am_abl_learn_ev(const am_ev_t *e)
{
    uint32_t clr = am_btn_held(AM_B_OCT_DN) ? 32u : 0u;
    if (e->kind == AM_EV_ENC && e->id < 8u && e->val) {
        am_abl_learn_on();
        am_abl_cc(AM_AC_LEARN, 1u + e->id + clr);
        return 1;
    }
    if (e->kind == AM_EV_PAD && e->id < 16u) {
        abl.held = (uint16_t)(e->val ? abl.held | 1u << e->id : abl.held & ~(1u << e->id));
        if (e->val && e->id >= AM_APP_TOG && e->id < AM_APP_TOG + 3u) {
            am_abl_learn_on();
            am_abl_cc(AM_AC_LEARN, 9u + e->id - AM_APP_TOG + clr);
        }
        am.dirty |= AM_D_PADS;
        return 1;
    }
    if (e->kind == AM_EV_BTN && (e->id == AM_B_OCT_UP || e->id == AM_B_OCT_DN || e->id == AM_B_KNOB_BANK ||
                                 e->id == AM_B_FADER_BANK || e->id == AM_B_PATCH)) {
        if (e->id == AM_B_OCT_UP && e->val) {
            am_abl_learn_on();
            am_abl_cc(AM_AC_LEARN, 64);
        }
        return 1;
    }
    return e->kind == AM_EV_ENC;
}
/* the transport pads at the same places on every page but PARAM: pad 6 ARM, 7 REC, 14 PLAY, 15 STOP (the script's
 * pads 15 REC, 7 STOP clips: swapped here, the script unchanged) */
static uint32_t am_abl_lpad(uint32_t p)
{
    return abl.page != AM_ABP_DEVICE && (p == 6u || p == 14u) ? p ^ 8u : p;
}
static uint32_t am_abl_pad_cc(uint32_t p)               /* what pad p sends to the script; 0: its own function */
{
    if (abl.page == AM_ABP_DEVICE)
        return p >= 8u ? AM_AC_DEVPICK : p == AM_APP_ON ? AM_AC_DEVON : p == AM_APP_PREV ? AM_AC_DEVPREV
               : p == AM_APP_NEXT ? AM_AC_DEVNEXT : am_abl_tog(p) ? AM_AC_TOGGLE + p - AM_APP_TOG : 0u;
    if (abl.page == AM_ABP_TRACKS) {
        if ((p & 7u) == 7u)
            return 0;
        if ((p & 7u) < 4u)
            return (p >= 8u ? AM_AC_SOLO : abl.arm ? AM_AC_ARM : AM_AC_MUTE) + (p & 3u);
    }
    return AM_AC_PAD + am_abl_lpad(p);
}
static void am_abl_swap(int on)                         /* HOT SWAP on / off */
{
    abl.v[AM_AC_HOTSWAP] = (uint8_t)(on ? 127u : 0u);
    am_abl_cc(AM_AC_HOTSWAP, on ? 127u : 1u);
}
static const char *const AM_AP_NAME[AM_AP_N] = {"PLAY/STOP", "RECORD", "SESS REC", "OVERDUB", "STOP", "LOOP",
                                                "METRONOME", "TAP TEMPO", "UNDO", "CAPTURE", "SCENE", "CLIP", "OFF CC64"};
static void am_abl_peek_off(void);
/* GLOBE tapped (ABLETON PUSH's own pages, its PARAM mouse; not MIDI CTRL's Mouse Mode): PEDAL SETUP opens / closes */
static int am_abl_globe(void)
{
    if (AM_ABL_MOUSE() && !abl.peek)
        return 0;
    am_abl_peek_off();
    am_abl_stop();
    abl.pset = (uint8_t)!abl.pset;
    am.dirty |= AM_D_ALL;
    return 1;
}
static void am_abl_ped_set(uint32_t a, uint32_t mom)    /* PEDAL SETUP's pick: kept (saved 3 s later) */
{
    if (abl.ped_dn)
        return;                                         /* (the pedal down: changed after its release) */
    am.aped = (uint8_t)(a % AM_AP_N | (mom ? AM_AP_MOM : 0u));
    am_save_later(AM_SAVE_NAV_MS);
    am.dirty |= AM_D_CARDS | AM_D_PADS;
}
/* the pedal: its action in Live (TAP: on the press; MOMENTARY: held on, let go off); OFF: 0, CC 64 as MIDI CTRL's */
static int am_abl_pedal(uint32_t on)
{
    uint32_t a = am.aped & 0x7Fu, mom = (am.aped & AM_AP_MOM) != 0;
    if (!on && abl.ped_dn) {                            /* (its release: the action it started, whatever is picked now) */
        uint32_t d = abl.ped_dn - 1u;
        abl.ped_dn = 0;
        if (d >= 0x40u)
            am_abl_cc(AM_AC_SONG, 65u + (d & 0x3Fu));
        else
            am_abl_cc(d == 0x3Fu ? AM_AC_PLAY : AM_AC_SONG, 0u);
        return 1;
    }
    if (a == AM_AP_OFF || am.pedal || !on)
        return a != AM_AP_OFF && !am.pedal;
    if (a == AM_AP_PLAYSTOP && !mom) {                  /* (as before: the script's PLAY) */
        am_abl_cc(AM_AC_PLAY, 127u);
        abl.ped_dn = 0x3Fu + 1u;
    } else {
        am_abl_cc(AM_AC_SONG, (mom ? 33u : 1u) + a);
        abl.ped_dn = (uint8_t)((mom ? 0x40u : 0u) + a + 1u);
    }
    return 1;
}
static void am_abl_peek_off(void)                       /* PARAM's Mouse Mode off: PARAM again, the button up */
{
    if (!abl.peek)
        return;
    abl.peek = 0;
    if (AM_ABL_MOUSE())
        am_page_to(am.mret);
    am.dirty |= AM_D_ALL;
}
static void am_abl_pad_release(uint32_t p)              /* (what it started, whatever the page is now) */
{
    uint32_t h = abl.hold[p];
    abl.hold[p] = 0;
    abl.held &= (uint16_t)~(1u << p);
    if (p == AM_APP_SWAP && abl.swap) {                 /* tapped: on / off; held: was on while held */
        int held = fm1_ms - abl.swap_ms >= AM_ABL_SWAP_MS;
        abl.swap = 0;
        if (held ? !abl.swap_was : abl.swap_was)
            am_abl_swap(0);
    }
    if (h & 0x80u) {
        am_txc = AM_CBL_MIDI;
        am_tx(am_midi_proto(), AM_M_NOTE_OFF, AM_PAD_CH(), h & 127u, 0, 0);
    } else if (h) {
        am_abl_cc(h, 0);
    }
}
static void am_abl_pad_press(uint32_t p, uint32_t vel)
{
    abl.held |= (uint16_t)(1u << p);
    if (am_abl_drums()) {
        uint32_t n = am_abl_note(p);
        abl.hold[p] = (uint8_t)(0x80u | n);
        am_txc = AM_CBL_MIDI;
        am_tx(am_midi_proto(), AM_M_NOTE_ON, AM_PAD_CH(), n, am_vc_eval(am.kb.vc[1], vel), 0);
        return;
    }
    abl.hold[p] = (uint8_t)am_abl_pad_cc(p);
    if (abl.page == AM_ABP_DEVICE) {
        if (abl.hold[p]) {
            am_abl_cc(abl.hold[p], p >= 8u ? p - 7u : 127u);
        } else if (p == AM_APP_SWAP) {
            abl.swap = 1;
            abl.swap_was = (uint8_t)(abl.v[AM_AC_HOTSWAP] != 0);
            abl.swap_ms = fm1_ms;
            if (!abl.swap_was)
                am_abl_swap(1);
        } else if (p == AM_APP_MOUSE && abl.peek) {    /* Mouse Mode's knobs and screen: on / off */
            am_abl_peek_off();
        } else if (p == AM_APP_MOUSE && !AM_ABL_MOUSE()) {
            uint8_t km = am.kmret;
            abl.peek = 1;
            am.mret = am.page;
            am_page_to(AM_PG_MOUSE);
            am.kmret = km;
        }                                               /* (pads 4-6 without a toggle: nothing) */
        return;
    }
    if (abl.hold[p])
        am_abl_cc(abl.hold[p], 127);
    else
        abl.arm = p == 15u;                             /* page 3: pad 16 ARM, pad 8 MUTE */
}
static void am_abl_stop(void)                           /* the pads held let go */
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        am_abl_pad_release(i);
    am_abl_peek_off();
    am_abl_learn_off();
}
/* the place in the beat now, 0..999: run here at Live's tempo, as the script's word comes only every 100 ms or so */
static uint32_t am_abl_beat(void)
{
    uint32_t bpm10 = (uint32_t)abl.v[AM_AC_BPM_HI] << 7 | abl.v[AM_AC_BPM_LO], dt = fm1_ms - abl.beat_ms;
    return (abl.beat + (dt % 60000u) * bpm10 % 600000u / 600u) % 1000u;
}
static void am_abl_beat_rx(uint32_t v)                  /* Live's place, 0..127: far off: taken; else drawn a quarter nearer */
{
    int32_t now = (int32_t)am_abl_beat(), d = (int32_t)(v * 1000u / 128u) - now;
    if (d > 500)
        d -= 1000;
    else if (d < -500)
        d += 1000;
    if (d >= -80 && d <= 80)
        d /= 4;
    abl.beat = (uint32_t)(now + d + 1000) % 1000u;
    abl.beat_ms = fm1_ms;
}
static void am_abl_poll(void)
{
    if (abl.linked && fm1_ms - abl.rx_ms >= AM_ABL_LOST_MS) {
        abl.linked = 0;
        am.dirty |= AM_D_ALL;
    }
    if (abl.say && fm1_ms - abl.say_ms >= AM_ABL_SHOW_MS) {
        abl.say = 0;
        am.dirty |= AM_D_CARDS;
    }
    if (!abl.linked && fm1_ms - abl.hello_ms >= 1000u)
        am_abl_hello();
    if ((abl.peek || abl.lrn == 2u) && ((fm1_ms / 250u) & 1u) != abl.blink) {   /* PARAM's Mouse Mode on: pad 3
                                                                                 * blinks; LEARN: SEQ REC */
        abl.blink ^= 1u;
        am.dirty |= AM_D_PADS;
    }
    if (abl.lrn == 1u && fm1_ms - abl.lrn_ms >= AM_ABL_LEARN_MS)
        am_abl_learn_on();
    if (abl.bname_ms && fm1_ms - abl.bname_ms >= AM_ABL_BANK_MS) {
        abl.bname_ms = 0;
        am.dirty |= AM_D_HEAD;
    }
    fm1_led[AM_B_BT] = (uint8_t)(abl.linked && abl.v[AM_AC_PLAY] ? am_abl_beat() < 250u : am_btn_held(AM_B_BT));
    fm1_led[AM_B_PARA] = (uint8_t)AM_ABL_MOUSE();
    fm1_led[AM_B_PATCH] = (uint8_t)am_abl_drums();
    fm1_led[AM_B_SEQ_PLAY] = (uint8_t)(abl.linked && abl.v[AM_AC_PLAY]);
    fm1_led[AM_B_SEQ_REC] = (uint8_t)(abl.lrn == 2u ? !((fm1_ms / 250u) & 1u) : abl.linked && abl.v[AM_AC_REC]);
}
static void am_abl_knob(uint32_t k, int32_t d)
{
    const am_abl_ctl_t *c = am_abl_ctl(k);
    int32_t v;
    if (!am_abl_avail(c))
        return;
    if (c->kind == AM_AK_REL) {
        v = d < -63 ? -63 : d > 63 ? 63 : d;
        am_abl_cc(c->cc, (uint32_t)(64 + v));
    } else {
        v = (int32_t)abl.v[c->cc] + am_accel(k & 7u, d);
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        abl.v[c->cc] = (uint8_t)v;
        am_abl_cc(c->cc, (uint32_t)v);
    }
    am_abl_moved(c);
}
static const uint8_t AM_ABL_BTN[AM_NBTN] = {
    [AM_B_LEFT] = AM_AC_TRKPREV, [AM_B_RIGHT] = AM_AC_TRKNEXT, [AM_B_BT] = AM_AC_TAP,
    [AM_B_PARA] = AM_AC_REW, [AM_B_FX] = AM_AC_FWD,
    [AM_B_SEQ] = AM_AC_STOP, [AM_B_SEQ_PLAY] = AM_AC_PLAY, [AM_B_SEQ_REC] = AM_AC_REC};
/* an event in ABLETON PUSH: 1 = taken (the keys, wheels, GLOBE and what it is held with: not) */
static int am_abl_event(const am_ev_t *e)
{
    uint32_t on = e->val != 0;
    if (e->kind == AM_EV_BTN && e->id == AM_B_GLOBE) {  /* tapped alone: PEDAL SETUP (held with another: as before) */
        if (on) {
            abl.gdown = 1;
            am.globe_used = 0;
        } else if (abl.gdown) {
            abl.gdown = 0;
            if (!am.globe_used)
                am_abl_globe();
        }
        return 0;
    }
    if (abl.pset) {                                     /* PEDAL SETUP: K1 / < > the action, K2 / pad 16 the mode, pads
                                                         * 1-13 the action; KNOB BANK, FADER BANK: closed; PATCH: GLOBAL */
        uint32_t a = am.aped & 0x7Fu, mom = (am.aped & AM_AP_MOM) != 0;
        if (e->kind == AM_EV_ENC && e->id < 2u && e->val) {
            if (e->id == 0u)
                am_abl_ped_set(e->val > 0 ? (a + 1u < AM_AP_N ? a + 1u : a) : (a ? a - 1u : 0u), mom);
            else
                am_abl_ped_set(a, e->val > 0);
            return 1;
        }
        if (e->kind == AM_EV_ENC)
            return 1;
        if (e->kind == AM_EV_PAD && e->id < 16u) {
            abl.held = (uint16_t)(on ? abl.held | 1u << e->id : abl.held & ~(1u << e->id));
            if (on && e->id < AM_AP_N)
                am_abl_ped_set(e->id, mom);
            else if (on && e->id == 15u)
                am_abl_ped_set(a, !mom);
            am.dirty |= AM_D_PADS;
            return 1;
        }
        if (e->kind == AM_EV_BTN && (e->id == AM_B_LEFT || e->id == AM_B_RIGHT) && !am_btn_held(AM_B_GLOBE)) {
            if (on)
                am_abl_ped_set(e->id == AM_B_RIGHT ? (a + 1u) % AM_AP_N : (a + AM_AP_N - 1u) % AM_AP_N, mom);
            return 1;
        }
        if (e->kind == AM_EV_BTN && (e->id == AM_B_KNOB_BANK || e->id == AM_B_FADER_BANK) && !am_btn_held(AM_B_GLOBE)) {
            if (on) {
                abl.pset = 0;
                abl.held = 0;
                am.dirty |= AM_D_ALL;
            }
            return 1;
        }
        if (e->kind == AM_EV_BTN && e->id == AM_B_PATCH)
            return 1;
    }
    if (abl.peek && AM_ABL_MOUSE()) {                   /* PARAM's Mouse Mode: the knobs Mouse Mode's, the rest this
                                                         * mode's; KNOB BANK / FADER BANK: off, then the page */
        if (e->kind == AM_EV_ENC && e->id == 7u) {      /* K8: the AI KNOB (Live's control clicked last) */
            int32_t d = e->val < -63 ? -63 : e->val > 63 ? 63 : e->val;
            if (d) {
                am_abl_cc(AM_AC_AI, (uint32_t)(64 + d));
                am.khot_ms[7] = fm1_ms | 1u;
                am.dirty |= AM_D_CARDS;
            }
            return 1;
        }
        if (e->kind == AM_EV_ENC && e->id == 6u) {      /* K7: the wheel up / down (Mouse Mode's K8) */
            am_ev_t w = *e;
            w.id = 7;
            am.khot_ms[6] = fm1_ms | 1u;
            return am_ctrl_event(&w);
        }
        if (e->kind == AM_EV_ENC)
            return am_ctrl_event(e);
        if (e->kind == AM_EV_BTN && on && (e->id == AM_B_KNOB_BANK || e->id == AM_B_FADER_BANK) &&
            !am_btn_held(AM_B_GLOBE))
            am_abl_peek_off();
        else if (e->kind == AM_EV_BTN && (e->id == AM_B_PATCH || (e->id == AM_B_PARA && am_btn_held(AM_B_GLOBE))))
            return 1;
    } else if (e->kind == AM_EV_BTN && e->id == AM_B_PARA && on && am_btn_held(AM_B_GLOBE)) {
        am.globe_used = 1;
        if (AM_ABL_MOUSE()) {
            am_page_to(am.mret);
        } else {
            uint8_t km = am.kmret;                      /* (MIDI CTRL's own way back: kept) */
            am_abl_stop();
            am.mret = am.page;
            am_page_to(AM_PG_MOUSE);
            am.kmret = km;
        }
        am.para_dn = 0;
        return 1;
    }
    if (abl.page == AM_ABP_DEVICE && !AM_ABL_MOUSE() && e->kind == AM_EV_BTN && e->id == AM_B_SEQ_REC) {
        if (on && !abl.lrn) {                           /* PARAM: held LEARN, tapped RECORD (at its release) */
            abl.lrn = 1;
            abl.lrn_ms = fm1_ms;
        } else if (!on && abl.lrn == 1u) {
            abl.lrn = 0;
            am_abl_cc(AM_AC_REC, 127);
            am_abl_cc(AM_AC_REC, 0);
        } else if (!on) {
            am_abl_learn_off();
        }
        return 1;
    }
    if (abl.lrn && abl.page == AM_ABP_DEVICE && !AM_ABL_MOUSE() && am_abl_learn_ev(e))
        return 1;
    if (AM_ABL_MOUSE() && !abl.peek) {
        if (e->kind == AM_EV_ENC || e->kind == AM_EV_PAD ||
            (e->kind == AM_EV_BTN && (e->id == AM_B_PARA || (am.page == AM_PG_PADS && (e->id == AM_B_LEFT ||
                                                                                     e->id == AM_B_RIGHT)))))
            return am_ctrl_event(e);
        if (e->kind == AM_EV_BTN && e->id == AM_B_PATCH)
            return 1;
        if (e->kind == AM_EV_BTN && e->id == AM_B_KNOB_BANK && !am_btn_held(AM_B_GLOBE)) {
            if (on)
                am_page_to(am.mret);
            return 1;
        }
    }
    switch (e->kind) {
    case AM_EV_ENC:
        if (e->id < 8u)
            am_abl_knob(e->id, e->val);
        return 1;
    case AM_EV_FADER:
        if (e->id < 4u) {
            const am_abl_ctl_t *c = &AM_ABL_KNOB[1][e->id];
            uint32_t v = (uint32_t)(e->val < 0 ? 0 : e->val > 127 ? 127 : e->val);
            if (!am_abl_avail(c))
                return 1;
            abl.v[c->cc] = (uint8_t)v;
            am_abl_cc(c->cc, v);
            am_abl_moved(c);
        }
        return 1;
    case AM_EV_PAD:
        if (e->id < 16u) {
            am_abl_pad_release(e->id);
            if (on)
                am_abl_pad_press(e->id, (uint32_t)e->val);
            am.dirty |= AM_D_PADS;
        }
        return 1;
    case AM_EV_PEDAL:                                   /* PEDAL SETUP's action (a sustain from before this mode: its
                                                         * release) */
        return am_abl_pedal(on);
    case AM_EV_BTN:
        if ((e->id == AM_B_LEFT || e->id == AM_B_RIGHT) && am_btn_held(AM_B_GLOBE)) {   /* (other pages: as without GLOBE) */
            uint32_t next = e->id == AM_B_RIGHT;
            am.globe_used = 1;
            am_abl_cc((abl.page == AM_ABP_DEVICE ? AM_AC_DEVPREV : AM_AC_TRKPREV) + next, on ? 127u : 0u);
            return 1;
        }
        if (e->id == AM_B_GLOBE || am_btn_held(AM_B_GLOBE))
            return 0;
        if (e->id == AM_B_KNOB_BANK || e->id == AM_B_FADER_BANK) {  /* the previous / next page */
            if (on) {
                abl.page = (uint8_t)((abl.page + (e->id == AM_B_FADER_BANK ? 1u : AM_ABP_N - 1u)) % AM_ABP_N);
                am.dirty |= AM_D_ALL;
            }
        } else if ((e->id == AM_B_OCT_DN || e->id == AM_B_OCT_UP) && abl.page == AM_ABP_DEVICE) {
            int up = e->id == AM_B_OCT_UP;              /* PARAM: the previous / next 8 parameters */
            if (on && !am_btn_held(up ? AM_B_OCT_DN : AM_B_OCT_UP))
                am_abl_cc(AM_AC_DEVBANK, up ? 127u : 1u);
        } else if (e->id == AM_B_OCT_DN || e->id == AM_B_OCT_UP) {      /* the keys' octave, as MIDI CTRL's */
            int up = e->id == AM_B_OCT_UP;
            int32_t o = am.oct + (up ? 1 : -1);
            if (on && !am_btn_held(up ? AM_B_OCT_DN : AM_B_OCT_UP) && o >= -3 && o <= 3) {  /* (both: the UBOOT combo) */
                am.oct = (int8_t)o;
                am_say_num("OCTAVE", o);
            }
        } else if (e->id == AM_B_PATCH) {
            if (on && abl.page != AM_ABP_TRACKS && abl.page != AM_ABP_DEVICE) {
                abl.drums = !abl.drums;
                am.dirty |= AM_D_ALL;
            }
        } else if (e->id < AM_NBTN && AM_ABL_BTN[e->id]) {
            am_abl_cc(AM_ABL_BTN[e->id], on ? 127u : 0u);
        }
        return 1;
    default:
        return 0;
    }
}
/* a message the script sent (on ARBI KEYS = Port 2) */
static void am_abl_rx(const uint8_t *p)
{
    uint32_t cc = p[1] & 127u, v = p[2] & 127u;
    if (p[0] == (0xB0u | (AM_ABL_CH + 1u)) && cc >= AM_AC_METER && cc < AM_AC_METER + 4u) {
        abl.stereo = 1;                                 /* a right side (script v7): as Live sent it, the next frame */
        if (abl.mr[cc - AM_AC_METER] != v) {
            abl.mr[cc - AM_AC_METER] = (uint8_t)v;
            if (abl.page == AM_ABP_TRACKS)
                am.dirty |= AM_D_METER;
        }
        return;
    }
    if (p[0] == (0xB0u | (AM_ABL_CH + 1u)) && cc == AM_AC_SMETER) {   /* (script v8) STRIP's meter, its right side */
        if (abl.smr != v) {
            abl.smr = (uint8_t)v;
            if (abl.page == AM_ABP_SEL)
                am.dirty |= AM_D_METER;
        }
        return;
    }
    if (p[0] != (0xB0u | AM_ABL_CH))
        return;
    abl.rx_ms = fm1_ms;
    if (!abl.linked) {
        abl.linked = 1;
        am.dirty |= AM_D_ALL;
    }
    if (cc == AM_AC_BEAT) {
        am_abl_beat_rx(v);
        return;
    }
    if (cc == AM_AC_TSLOT) {                            /* a text: its slot, its characters, its end */
        abl.tslot = (uint8_t)v;
        abl.tlen = 0;
        return;
    }
    if (cc == AM_AC_TCHAR) {
        if (abl.tlen < sizeof abl.tbuf - 1u)
            abl.tbuf[abl.tlen++] = (char)(v >= 32u && v < 127u ? v : '?');
        return;
    }
    if (cc == AM_AC_TEND) {
        uint32_t k = abl.tslot;
        abl.tbuf[abl.tlen] = 0;
        if (k < AM_AT_LEARN)
            abl.texts = 1;                              /* (the device's names: what it has) */
        if (k == AM_AT_LEARN) {
            str_cpy(abl.lname, abl.tbuf, sizeof abl.lname);
            am.dirty |= AM_D_HEAD;
        } else if (k == AM_AT_AINAME || k == AM_AT_AITEXT) {
            str_cpy(k == AM_AT_AINAME ? abl.ainame : abl.aitext, abl.tbuf, sizeof abl.ainame);
            am.dirty |= AM_D_CARDS;
        } else if (k == AM_AT_BANK) {
            char nb[sizeof abl.bname];
            uint32_t q = 0;
            str_cpy(nb, abl.tbuf, sizeof nb);
            while (nb[q] && nb[q] == abl.bname[q])
                q++;
            if (nb[q] != abl.bname[q]) {                /* (a new bank: its name a moment) */
                str_cpy(abl.bname, nb, sizeof abl.bname);
                abl.bname_ms = abl.bname[0] ? fm1_ms | 1u : 0u;
                am.dirty |= AM_D_HEAD;
            }
        } else if (k == AM_AT_DEV)
            str_cpy(abl.dname, abl.tbuf, sizeof abl.dname);
        else if (k < AM_AT_TNAME)
            str_cpy(abl.pname[k - AM_AT_PNAME], abl.tbuf, sizeof abl.pname[0]);
        else if (k < AM_AT_PTEXT)
            str_cpy(abl.tname[k - AM_AT_TNAME], abl.tbuf, sizeof abl.tname[0]);
        else if (k < AM_AT_N)
            str_cpy(abl.ptext[k - AM_AT_PTEXT], abl.tbuf, sizeof abl.ptext[0]);
        abl.tslot = 0xFFu;
        am.dirty |= k == AM_AT_DEV ? AM_D_HEAD : k < AM_AT_TNAME || k >= AM_AT_PTEXT ? AM_D_CARDS : AM_D_PADS;
        return;
    }
    if (cc == AM_AC_HELLO || abl.v[cc] == v)
        return;
    if (cc >= AM_AC_METER && cc < AM_AC_METER + 4u) {   /* (a level: the mixer page's alone) */
        abl.v[cc] = (uint8_t)v;                         /* (as Live sent it: its bar alone, on the next frame) */
        if (abl.page == AM_ABP_TRACKS)
            am.dirty |= AM_D_METER;
        return;
    }
    if (cc == AM_AC_SMETER) {                           /* (script v8) the selected track's level, left: STRIP's meter */
        abl.v[cc] = (uint8_t)v;
        if (abl.page == AM_ABP_SEL)
            am.dirty |= AM_D_METER;
        return;
    }
    abl.v[cc] = (uint8_t)v;
    am.dirty |= AM_D_CARDS | AM_D_PADS | (cc == AM_AC_DEV || cc == AM_AC_NDEV || cc == AM_AC_PBANK ? AM_D_HEAD : 0u);
}
static void am_abl_title(char *b, uint32_t n)
{
    if (abl.pset) {
        str_cpy(b, "PEDAL SETUP", n);
        return;
    }
    if (abl.lrn == 2u) {
        str_cpy(b, "LEARN", n);
        return;
    }
    if (!abl.linked) {
        str_cpy(b, "NO LIVE", n);
        return;
    }
    str_cpy(b, abl.page == AM_ABP_CLIPS && abl.drums ? "PUSH DRUMS" : AM_ABP_NAME[abl.page % AM_ABP_N], n);
    if (abl.page == AM_ABP_DEVICE && abl.v[AM_AC_PBANK] && str_len(b) + 2u < n)   /* "PARAM A" / "PARAM B" */
        str_cpy(b + str_len(b), abl.v[AM_AC_PBANK] & 1u ? " A" : " B", 3);
}
/* the header's left side on PARAM: the device's name (else ABLETON PUSH); 1 = given */
static int am_abl_head(char *b, uint32_t n)
{
    if (AM_ABLV() && !abl.pset && abl.lrn == 2u && abl.page == AM_ABP_DEVICE) {   /* LEARN: the control clicked */
        str_cpy(b, !abl.lname[0] ? "CLICK A CONTROL" : abl.lname[0] == '!' && !abl.lname[1] ? "NOT THIS DEVICE" : abl.lname, n);
        return 1;
    }
    if (!AM_ABLV() || abl.pset || abl.page != AM_ABP_DEVICE || !abl.linked || !abl.v[AM_AC_NDEV] || !abl.dname[0])
        return 0;
    str_cpy(b, abl.bname_ms ? abl.bname : abl.dname, n);
    return 1;
}
/* PARAM pad 3's K8: AI KNOB over the control clicked in Live (none: CLICK ONE); turned: its name over its value */
static void am_abl_ai_card(am_card_t *c, int hot)
{
    int known = abl.linked && abl.ainame[0];
    if (hot && known)
        am_card_field(c, abl.ainame, abl.aitext[0] ? abl.aitext : "--", -1, 1u);
    else
        am_card_field(c, "AI KNOB", !abl.linked ? "NO LIVE" : known ? abl.ainame : "CLICK ONE", -1, hot ? 1u : 0u);
}
static void am_abl_cards(am_card_t *out)
{
    uint32_t i;
    if (abl.pset) {                                     /* PEDAL SETUP: the action, the mode, Live's states */
        static const char *const ST[6] = {"PLAY", "RECORD", "S.REC", "OVDUB", "LOOP", "METRO"};
        uint32_t a = am.aped & 0x7Fu;
        am_card_set(&out[0], "ACTION", AM_AP_NAME[a % AM_AP_N], "", -1, 0);
        am_card_set(&out[1], "MODE", a == AM_AP_OFF ? "CC 64" : am.aped & AM_AP_MOM ? "HOLD" : "TAP", "", -1, 0);
        for (i = 0; i < 6u; i++)
            am_card_set(&out[2u + i], ST[i], !abl.linked ? "--" : (abl.v[AM_AC_SONGST] >> i) & 1u ? "ON" : "OFF", "",
                        -1, !abl.linked || !((abl.v[AM_AC_SONGST] >> i) & 1u));
        return;
    }
    for (i = 0; i < 8u; i++) {
        const am_abl_ctl_t *c = am_abl_ctl(i);
        char n[16], t[16];
        int ok = am_abl_avail(c);
        am_abl_name(c, n, sizeof n);
        am_abl_text(c, t);
        am_card_set(&out[i], n, t, "", ok && c->kind != AM_AK_REL ? (int32_t)abl.v[c->cc] * 1000 / 127 : -1, !ok);
        if (abl.page == AM_ABP_DEVICE && am_abl_learned(i))
            out[i].hot = 1;                             /* (LEARN's: a dot on the card) */
        if (abl.page == AM_ABP_CLIPS) {                 /* page 1: the names; a knob moved: its value, a fader: the
                                                         * volume in its track's cell */
            int hot = abl.say && (abl.say == c || abl.say == &AM_ABL_KNOB[1][i]) && (i < 4u || abl.say == c);
            if (hot)
                am_abl_text(abl.say, t);
            str_cpy(out[i].title, hot ? t : n, sizeof out[i].title);
            out[i].hot = (uint8_t)hot;
            out[i].dim = 0;
        }
    }
}
static int am_abl_is_clip(uint32_t p) { return (p & 7u) < 4u; }
static uint32_t am_abl_clip(uint32_t k)                 /* the state of the box's clip k (row * 4 + track) */
{
    return abl.linked && k < 16u ? abl.v[AM_AC_PAD + k] : AM_AS_OFF;
}
static void am_abl_clip_rgb(uint32_t s, uint8_t *rgb)   /* 0 0 0: an empty slot */
{
    static const uint8_t GREEN[3] = {0, 230, 40}, RED[3] = {255, 0, 0}, AMBER[3] = {255, 120, 0}, YELLOW[3] = {255, 230, 0},
                         NONE[3] = {0, 0, 0};
    memcpy(rgb, s == AM_AS_ON ? GREEN : s == AM_AS_REC ? RED : s == AM_AS_QUEUED ? YELLOW : s ? AMBER : NONE, 3);
}
/* a pad's colour, its LED and its card on the screen */
static void am_abl_pad_rgb(uint32_t p, uint8_t *rgb)
{
    static const uint8_t WHITE[3] = {230, 230, 230}, NONE[3] = {0, 0, 0};
    /* the controls at rest / on: pads 5-8, 13-16 */
    static const uint8_t REST[2][4][3] = {{{26, 26, 28}, {50, 0, 0}, {54, 44, 0}, {70, 70, 70}},
                                          {{26, 26, 28}, {0, 44, 54}, {50, 0, 0}, {70, 70, 70}}};
    static const uint8_t ON[2][4][3] = {{{0, 230, 40}, {255, 0, 0}, {255, 0, 0}, {0, 230, 40}},
                                        {{0, 230, 40}, {0, 200, 255}, {255, 0, 0}, {0, 230, 40}}};
    static const uint8_t DRUM[3] = {70, 0, 100};
    /* page 3: the track playing / muted (Live's number button), SOLO, ARM at rest / on; the pads 8, 16: not picked / picked */
    static const uint8_t TRK[4][2][3] = {{{255, 120, 0}, {44, 22, 0}}, {{0, 20, 48}, {0, 130, 255}}, {{50, 0, 0}, {255, 0, 0}},
                                         {{40, 40, 42}, {230, 230, 230}}};
    uint32_t held = (abl.held >> p) & 1u, s;
    const uint8_t *c;
    if (abl.pset) {                                     /* PEDAL SETUP: pads 1-13 the actions (the one picked bright),
                                                         * 16 the mode (amber: MOMENTARY) */
        static const uint8_t PICK[2][3] = {{0, 30, 40}, {0, 200, 255}}, MODE[2][3] = {{40, 40, 42}, {255, 140, 0}};
        c = p < AM_AP_N ? PICK[p == (am.aped & 0x7Fu)] : p == 15u ? MODE[(am.aped & AM_AP_MOM) != 0] : NONE;
        memcpy(rgb, held ? WHITE : c, 3);
        return;
    }
    if (abl.page == AM_ABP_DEVICE) {                    /* PARAM: on / off yellow, HOT SWAP orange, the mouse blue (held:
                                                         * blinking green), the device's arrows, the devices 1-8 */
        static const uint8_t YEL[2][3] = {{50, 44, 0}, {255, 230, 0}}, ORA[2][3] = {{54, 22, 0}, {255, 110, 0}},
                             BLUE[3] = {0, 90, 255}, GRN[2][3] = {{0, 0, 0}, {0, 230, 40}}, ARROW[3] = {70, 70, 70},
                             DEV[2][3] = {{0, 30, 40}, {0, 200, 255}}, MAG[2][3] = {{48, 0, 40}, {255, 0, 200}},
                             CYAN[3] = {0, 120, 160};
        int dev = abl.linked && abl.v[AM_AC_NDEV];
        c = NONE;
        if (p == AM_APP_ON && dev)
            c = YEL[held || abl.v[AM_AC_DEVON]];
        else if (p == AM_APP_SWAP && abl.linked)
            c = ORA[held || abl.v[AM_AC_HOTSWAP]];
        else if (p == AM_APP_MOUSE)
            c = abl.peek ? GRN[!((fm1_ms / 250u) & 1u)] : BLUE;
        else if (abl.lrn == 2u && p >= AM_APP_TOG && p < AM_APP_TOG + 3u)
            c = held ? WHITE : CYAN;                    /* (LEARN: pads 4-6 take a control too) */
        else if (am_abl_tog(p) && abl.linked)
            c = MAG[held || abl.v[AM_AC_TOGGLE + p - AM_APP_TOG]];
        else if ((p == AM_APP_PREV || p == AM_APP_NEXT) && dev)
            c = held ? WHITE : ARROW;
        else if (p >= 8u && abl.linked && p - 8u < abl.v[AM_AC_NDEV])
            c = held ? WHITE : DEV[abl.v[AM_AC_DEV] == p - 7u];
        memcpy(rgb, c, 3);
        return;
    }
    if (am_abl_drums()) {
        memcpy(rgb, held ? WHITE : DRUM, 3);
        return;
    }
    if (abl.page == AM_ABP_TRACKS && ((p & 7u) == 7u || (p & 7u) < 4u)) {
        s = am_abl_pad_cc(p);
        if (!s)
            c = TRK[3][(p == 15u) == (abl.arm != 0)];
        else if (!abl.linked || (p & 3u) >= abl.v[AM_AC_NTRACK])
            c = NONE;
        else
            c = TRK[p >= 8u ? 1 : abl.arm ? 2 : 0][abl.v[s] != 0];
        memcpy(rgb, c, 3);
        return;
    }
    if (am_abl_is_clip(p)) {
        if (held)
            memcpy(rgb, WHITE, 3);
        else
            am_abl_clip_rgb(am_abl_clip((abl.v[AM_AC_ACTIVE] + (p >> 3)) * 4u + (p & 3u)), rgb);
        return;
    }
    p = am_abl_lpad(p);                                 /* (pads 7, 15: REC, STOP clips swapped) */
    s = abl.v[AM_AC_CTL + (p >> 3) * 4u + (p & 3u)];
    if (!abl.linked)
        c = NONE;
    else
        c = held || s >= AM_AS_QUEUED ? ON[p >> 3][(p & 7u) - 4u] : REST[p >> 3][(p & 7u) - 4u];
    memcpy(rgb, c, 3);
}
static const char *am_abl_clip_text(uint32_t s)
{
    return s == AM_AS_ON ? "PLAY" : s == AM_AS_REC ? "REC" : s == AM_AS_QUEUED ? "NEXT" : s ? "CLIP" : "";
}
static void am_abl_ctl_text(uint32_t k, char *b, uint32_t n)          /* the control pads 5-8, 13-16; "SCENE 3" */
{
    str_cpy(b, AM_ABL_CTLN[k & 7u], n);
    if ((k & 3u) == 0u) {
        str_cpy(b + str_len(b), " ", n - str_len(b));
        fmt_int(b + str_len(b), (int32_t)abl.v[AM_AC_SCENE] + abl.v[AM_AC_ACTIVE] + 1 + (int32_t)(k >> 2));
    }
}
/* the small pads' labels: page 3's "1" "S1" "A1" (the track's number; lit: not muted) and the picks; "" the others */
static void am_abl_small_text(uint32_t p, char *b, uint32_t n)
{
    static const char *const PARAM[8] = {"ON", "HOT", "MSE", "", "", "", "<", ">"};
    static const char *const PED[AM_AP_N] = {"P/S", "REC", "SREC", "OVR", "STP", "LOOP", "MET", "TAP", "UND", "CAP",
                                            "SCN", "CLIP", "OFF"};
    b[0] = 0;
    if (abl.pset) {
        str_cpy(b, p < AM_AP_N ? PED[p] : p == 15u ? (am.aped & AM_AP_MOM ? "HLD" : "TAP") : "", n);
        return;
    }
    if (abl.page == AM_ABP_DEVICE) {                    /* PARAM: what the pads do, the toggles' names (4 letters);
                                                         * 9-16 the devices' numbers */
        if (am_abl_tog(p) && abl.linked && am_abl_learned(8u + p - AM_APP_TOG) && n > 1u) {
            b[0] = '*';                                 /* (LEARN's: marked) */
            str_cpy(b + 1, abl.tname[p - AM_APP_TOG], n - 1u < 4u ? n - 1u : 4u);
        } else if (am_abl_tog(p) && abl.linked)
            str_cpy(b, abl.tname[p - AM_APP_TOG], n < 5u ? n : 5u);
        else if (abl.lrn == 2u && p >= AM_APP_TOG && p < AM_APP_TOG + 3u)
            str_cpy(b, "LRN", n);
        else if (p < 8u)
            str_cpy(b, PARAM[p], n);
        else if (abl.linked && p - 8u < abl.v[AM_AC_NDEV])
            fmt_int(b, (int32_t)p - 7);
        return;
    }
    if (abl.page != AM_ABP_TRACKS)
        return;
    if ((p & 7u) == 7u) {
        str_cpy(b, p == 15u ? "ARM" : "M/S", n);
    } else if ((p & 7u) < 4u) {
        str_cpy(b, p >= 8u ? "S" : abl.arm ? "A" : "", n);
        fmt_int(b + str_len(b), (int32_t)abl.v[AM_AC_BOX] + 1 + (int32_t)(p & 3u));
    }
}
