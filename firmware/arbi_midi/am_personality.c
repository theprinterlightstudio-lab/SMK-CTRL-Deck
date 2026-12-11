/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the personality manager. One personality at a time:
 *   MIDI CTRL   (internally DUMB) the configurable controller over USB MIDI
 *   FM1 REMOTE  the FM-1's controller: notes / wheels as MIDI, buttons and knobs over PANEL (stage 3 completes it)
 *   DAW (MCU / HUI)  stage 2m: a Mackie Control / HUI surface on ARBI MACKIE (am_proto_mcu.c, am_mcu_event)
 * GLOBE held + KNOB BANK pressed: the next personality. Each personality's map turns a physical event into an action
 * (am_map.c); here an action becomes messages for the personality's adapters.
 *
 * MIDI CTRL (stage 2):
 *  - Two pages. The KNOB GRID (2 x 4 knob cards) and the FADER PAGE (4 vertical faders). KNOB BANK: to the knob grid,
 *    on it the next knob bank (A > B > C > D > A). FADER BANK: to the fader page, on it the next fader bank. The
 *    header names the page and bank ("KNOBS B", "FADERS C").
 *  - 4 knob banks x 8, 4 fader banks x 4; each control has its CC number (defaults: knobs A 20-27, B 28-35,
 *    C 36-43, D 44-51; faders A 52-55, B 56-59, C 60-63, D 64-67) and its last value sent, per bank.
 *  - Knobs: endless, acceleration by the time between detents (am_accel). Faders: soft takeover after a bank
 *    change (a fader sends once it reaches or crosses that bank's last value; the fader page marks the target).
 *  - On the knob grid, a fader moved shows 4 horizontal faders in place of the keyboard for 1.5 s (a key: back).
 *  - < >: program change -1 / +1 on channel 1 (0..127), "PROGRAM n" in the strip for 1.5 s.
 *  - Learn: SEQ REC held, a knob turned (on the knob grid) changes its CC number in the knob bank shown, a fader moved
 *    (either page) takes its CC number from its position in the fader bank shown; no MIDI meanwhile. Released: kept,
 *    saved 1 s later (am_store.c). SEQ REC tapped alone: nothing.
 *  - The pads: GM drum notes on channel 10 (bottom row 36..43 left to right, top row 44..51), lit dim, bright while
 *    held. The pedal: CC 64. Three notes or more held: the chord's name in the note strip.
 *  - Saved: every bank's CC numbers, the banks shown and the last program (3 s after a bank or program change).
 *
 * Knob modes (stage 2c: per knob), each knob of each bank its own; named and ordered as SMB's MIDI Dial "Behaviour"
 * and "Step Mode" (Balite Branch: ui/midi-dial.html, src/dial-behavior.ts, src/midi-slots.ts):
 *  - ABSOLUTE: the value 0..127 (as before). STEP: DYNAMIC (acceleration, am_accel) or FIXED (1 per detent).
 *  - RELATIVE: no value kept; each detent sends a step n (1..63, acceleration if DYNAMIC) on the knob's CC:
 *      SIGNED BIT  CW n,      CCW 64 + n    (SMB "Relative (Scrub / Jog)", midi-slots.ts relativeMessages; default)
 *      BIN OFFSET  CW 64 + n, CCW 64 - n    (SMB "Relative CC (63/64/65)": 65 / 63 at n = 1)
 *      2'S COMP    CW n,      CCW 128 - n   (not in SMB; the other common DAW relative format)
 *    The card: an endless knob (SMB: relative behaviours draw the endless arc), the last step ("+4") briefly.
 *  - CW / CCW (SMB "Control Change (CW / CCW)"): a Clockwise CC# + value and a Counter-CW CC# + value; each detent
 *    sends one message (no acceleration), the card lights the side sent. Defaults: both CC# the knob's CC, CW 127,
 *    CCW 0. SEQ REC + turn (learn) sets both CC#s together.
 *  - KNOB CONFIG: SEQ REC held (learn), < > pick a knob (the knob grid) or fader (the fader page), a yellow frame;
 *    SEQ REC released: its config page, flat cards, one per row: MODE, CC, FORMAT (RELATIVE), STEP (ABSOLUTE /
 *    RELATIVE), CW CC, CW VAL, CCW CC, CCW VAL (CW / CCW), TITLE; a fader: CC, TITLE. < > the row, any knob turned
 *    its value; on TITLE the keybed types (keys 1-26 A-Z, 27-36 0-9, top C space), OCT- deletes, OCT+ clears. No
 *    notes or pads while it is open. SEQ REC: saved ("K3 SAVED", flash 1 s later), back; GLOBE: cancelled, back.
 *  - Titles: 8 characters at most, and no wider than the card in the small font ("TITLE FULL"); "" = "CC20".
 *  - The GLOBAL page: GLOBE tapped (pressed and released with no KNOB BANK between) opens it; GLOBE or KNOB BANK
 *    closes it (FADER BANK: to the fader page). < > the row, a knob turned changes it. Per bank MODE, FORMAT, STEP:
 *    shortcuts that set all 8 knobs of the bank ("MIXED" while they differ). Saved 3 s after the page closes.
 *  - The strip: a fader moved (knob grid) shows the 4 faders; a wheel moved, pitch bend and mod wheel (CC 1); 1.5 s
 *    or a key. A fader at rest wobbling 1 step (ADC jitter) is ignored: am_ctrl_event's fader filter. */

static const char *const AM_PERS_NAME[AM_P_COUNT] = {"MIDI CTRL", "FM1 REMOTE", "DAW MODE"};
#define AM_KEYS 37u
#define AM_MSG_MS 1500u
#define AM_SAVE_LEARN_MS 1000u                          /* a learn is saved this long after SEQ REC's release */
#define AM_SAVE_NAV_MS 3000u                            /* a bank / program change: this long after the last */
#define AM_STRIP_MS 1500u                               /* the horizontal faders, the program number: shown so long */
#define AM_DRUM_CH 9u                                   /* channel 10 */
#define AM_FJIT_MS 150u                                 /* a fader: 1-step changes count this long after a move */
#define AM_BLINK_MS 400u                                /* the title editor's cursor: on / off */
#define AM_HOT_MS 600u                                  /* a RELATIVE step / a CW-CCW side: shown on the card so long */
#define AM_GROWS_MAX 40u                                /* the global page's rows (room for later ones) */
#define AM_GROWS_SHOWN 7u                               /* .. on the screen at once (24 px each) */
enum { AM_PG_KNOBS, AM_PG_FADERS, AM_PG_GLOBAL, AM_PG_CONFIG, AM_PG_MOUSE, AM_PG_PADS, AM_PG_FX, AM_PG_KEYS, AM_PG_PATCH };   /* PADS: PARA held in
                                                                                         * MOUSE; FX: the FX pages */
#define AM_PARA_HOLD_MS 400u                            /* Mouse Mode: PARA held this long opens the pad page */
#define AM_KX_HOLD_MS 400u                              /* the MIN pad held (CHORD): MIN7 */
#define AM_KXB_HOLD_MS 500u                             /* a play button held this long: its page */
#define AM_CLK_LOST_MS 250u                             /* no MIDI clock this long: the arp / repeat on their own tempo */
enum { AM_KXP_ARP, AM_KXP_RPT, AM_KXP_SCALE, AM_KXP_CHORD };   /* the play pages (button order ARP NOTE REPEAT SCALE CHORD) */
enum { AM_GR_MODE, AM_GR_FMT, AM_GR_STEP, AM_GR_MCURVE, AM_GR_MREL, AM_GR_MSCROLL, AM_GR_MINVY, AM_GR_PMODE,
       AM_GR_FMODE, AM_GR_KROOT, AM_GR_KSCALE, AM_GR_KMODE, AM_GR_KCURVE, AM_GR_PCURVE, AM_GR_FEEDBACK, AM_GR_PORTB, AM_GR_PORTA, AM_GR_KCH, AM_GR_CHN, AM_GR_DPEDAL, AM_GR_DPMODE };   /* (KROOT..:
                                                         * the keybed) */
static const char *const AM_FBM_NAME[AM_FBM_N] = {"ON", "PALETTE", "OFF"};
static const char *const AM_DP_NAME[AM_DP_N] = {"OFF (CC 64)", "PLAY/STOP", "PLAY", "STOP", "RECORD", "CYCLE", "MARKER",
                                                "CLICK", "UNDO", "SAVE", "DROP"};   /* (stage 2s) */
static const char *const AM_DPM_NAME[AM_DPM_N] = {"TAP", "MOMENTARY"};
#define AM_KEY_BASE 48                                  /* MIDI CTRL: the lowest key's note at octave 0 (am_map.c) */                                   /* a row:
                                                         * its kind << 2 | its bank (the mouse rows: bank 0) */
/* a config row: what it sets (am_cf_rows: the rows of the mode picked) */
enum { AM_CR_MODE, AM_CR_CC, AM_CR_FMT, AM_CR_STEP, AM_CR_CWCC, AM_CR_CWVAL, AM_CR_CCWCC, AM_CR_CCWVAL, AM_CR_TITLE, AM_CR_CH, AM_CR_SHOW, AM_CR_N };
static const char *const AM_KD_NAME[AM_KD_N] = {"FULL", "TITLE", "KNOB"};   /* (stage 2r) the SHOW row */
static const char *const AM_KM_NAME[AM_KM_N] = {"ABSOLUTE", "RELATIVE", "CW / CCW"};
static const char *const AM_RF_NAME[AM_RF_N] = {"SIGNED BIT", "BIN OFFSET", "2'S COMP"};
static const char *const AM_RF_SHORT[AM_RF_N] = {"SB", "BIN", "2C"};
static uint32_t am_blink(void);
static void am_mk_pads_release(void);                  /* (DAW MODE, below) */
static void am_mk_send_end(void);

static struct {
    uint8_t pers, dirty;
    int8_t oct;                                         /* -3 .. +3 */
    uint8_t page, kbank, fbank, prog;
    uint8_t cc[AM_KBANKS][8];                           /* the knobs' values, per bank */
    uint8_t kcc[AM_KBANKS][8], fcc[AM_FBANKS][4];       /* the CC numbers */
    uint8_t fv[AM_FBANKS][4];                           /* the faders' last value sent, per bank (0xFF: none yet) */
    uint8_t fpick;                                      /* bit per fader: it sends (taken over) in the bank shown */
    uint8_t fphys[4];                                   /* the faders' positions (0xFF: not read yet) */
    uint8_t modw;
    int16_t bend;
    uint8_t key_note[AM_KEYS];                          /* the note a key sounded (+1; 0 = none): its release ends it */
    uint8_t key_cc[AM_KEYS], key_ch[AM_KEYS];           /* (MIDI CTRL) the CC a key sent (+1), the channel it sent on */
    am_kb_t kb;                                         /* MIDI CTRL: the keybed (scale, mode, curves, overrides) */
    uint8_t gcurve;                                     /* the global page: the curve view open (1 keys, 2 pads) */
    uint8_t vin, vout, vsrc, vhits;                     /* the last velocity: in, through its curve, 0 key / 1 pad, count */
    uint8_t fbmode;                                     /* DAW FEEDBACK (AM_FBM_*) */
    uint8_t sport[8];                                   /* (stage 2q) each source's port (AM_SRC_*: AM_PT_*) */
    uint8_t sch[4];                                     /* .. the bend's, mod wheel's, pedal's, pads' channel (AM_SCH_*) */
    uint8_t kch[AM_KBANKS][8], fch[AM_FBANKS][4];       /* .. each knob's, fader's channel */
    uint8_t mkpage;                                     /* DAW MODE: the page (AM_MKP_*: KNOB BANK) */
    uint8_t mkpad[16];                                  /* DAW MODE: a pad held: page * 16 + pad + 1 at its press (0 none) */
    uint32_t mkpad_ms[16];                              /* .. when it went down (| 1) */
    uint16_t mkpad_long;                                /* .. its long press sent */
    uint8_t mkplay;                                     /* SEQ PLAY held: the function it pressed (PLAY / STOP) + 1 */
    uint8_t dped, dpmode, dped_dn;                      /* (stage 2s) DAW MODE's pedal: AM_DP_*, AM_DPM_*, down now */
    int8_t mkjog;                                       /* the last JOG turn (signed ticks), shown */
    uint32_t mkjog_ms;
    uint8_t mksend;                                     /* F2 / F3 driving a send: its slot (1 / 2), 0 none */
    uint8_t mksend_prev;                                /* .. the V-Pot assign lit before (AM_MKF_* + 1, 0 none) */
    uint8_t mksend_pos[2];                              /* .. the fader's last position (+ 1; 0 not read) */
    uint32_t mksend_ms;                                 /* .. its last move (| 1) */
    uint8_t mkflash;                                    /* the transport key pressed last (AM_MKF_* + 1), flashed */
    uint32_t mkflash_ms;
    uint8_t mkblink_ph;
    uint32_t mkgen, mkdraw_ms;                          /* DAW MODE: the host state drawn, when */
    uint8_t pad_fb[16];                                 /* a pad's LED as the DAW set it (value + 1; 0 = not set) */
    uint32_t fb_in, fb_echo;                            /* DAW messages taken / ignored as our own echo (the tests) */
    uint8_t pad_note[16];                               /* the note a pad sounded (+1) */
    uint16_t pads_held;
    uint8_t pedal;
    uint8_t last_note, last_vel, any_note;
    uint32_t panel_btns;
    uint8_t rkeys;                                      /* (stage 3) FM1 REMOTE: the keybed presses the FM-1's keys */
    uint8_t rkey[AM_KEYS];                              /* .. the FM-1 key a keybed key holds (+1) */
    uint16_t rpads;                                     /* .. the pads held (the FM-1's white keys) */
    uint8_t rvol[5];                                    /* .. MASTER's last turn (1 +, 2 -); the track volumes sent */
    uint8_t learn;                                      /* SEQ REC held in MIDI CTRL */
    uint8_t learn_k, learn_f;                           /* the knobs / faders changed in this hold (bit each) */
    uint8_t learn_last;                                 /* the last changed: 0..7 K1..K8, 8..11 faders 1..4 */
    uint8_t fstrip_last;                                /* the fader the horizontal strip highlights */
    uint32_t fstrip_ms, prog_ms;                        /* shown since (|1), 0 = not shown */
    uint32_t save_ms, save_after;                       /* a save is due save_after ms after save_ms (|1) */
    uint32_t enc_ms[8];                                 /* acceleration: each knob's last detent */
    int8_t enc_dir[8];
    uint8_t kmode[AM_KBANKS][8], kfmt[AM_KBANKS][8], kfix[AM_KBANKS][8];  /* per knob: AM_KM_*, AM_RF_*, STEP FIXED */
    uint8_t kdisp[AM_KBANKS][8];                        /* (stage 2r) per knob: its card, AM_KD_* */
    uint8_t cw_cc[AM_KBANKS][8], cw_val[AM_KBANKS][8], ccw_cc[AM_KBANKS][8], ccw_val[AM_KBANKS][8];
    uint8_t kpos[AM_KBANKS][8];                         /* RELATIVE / CW-CCW: the endless needle (0..127, wraps) */
    int8_t kstep[8];                                    /* the last RELATIVE step sent; CW-CCW: +1 CW, -1 CCW */
    uint32_t khot_ms[8];                                /* .. shown since (|1), 0 = not */
    uint8_t gret;                                       /* the page the global page returns to */
    uint8_t mret;                                       /* the page Mouse Mode returns to (PARA) */
    uint8_t fxret;                                      /* the page the FX pages return to (FX tapped) */
    uint8_t pret;                                       /* (stage 2p) the page the PATCH pages came from */
    uint8_t kmret;                                      /* the knob side last shown (KNOBS, FADERS, MOUSE): PARA from
                                                         * the PATCH and FX pages goes back there */
    uint8_t fx_dn, fx_used;                             /* FX pressed on the FX pages; a knob / < > used while held */
    uint32_t fx_ms;
    uint8_t para_dn;                                    /* PARA pressed in Mouse Mode (a tap leaves, held: pads) */
    uint32_t para_ms;
    uint8_t psel;                                       /* the pad page: the pad picked (0..15) */
    uint32_t pclr_ms;                                   /* .. K2 turned once: CLEAR asked, a 2nd turn confirms */
    uint8_t mlinked;                                    /* the helper link last shown */
    uint8_t grow, gtop;                                 /* the global row picked, the first row shown */
    uint8_t globe_down, globe_used;                     /* GLOBE pressed in MIDI CTRL; KNOB BANK came meanwhile */
    uint8_t gchanged;                                   /* the global page changed something: saved when it closes */
    char kname[AM_KBANKS][8][AM_NAME_N], fname[AM_FBANKS][4][AM_NAME_N];   /* the titles ("" = "CC20") */
    uint32_t fmove_ms[4];                               /* a fader's last accepted move (its jitter filter) */
    uint32_t wstrip_ms;                                 /* the wheels in the strip since (|1), 0 = not */
    uint8_t wlast;                                      /* .. the wheel moved last: 0 pitch, 1 mod */
    uint8_t nsel;                                       /* SEQ REC + < >: the control picked to configure; 0xFF none */
    uint8_t cf_f, cf_b, cf_i, cf_ret, cf_row;           /* the config page: a fader (1) or knob, its bank, which; the
                                                         * page to go back to; the row picked (in am_cf_rows) */
    uint8_t cf_v[AM_CR_N];                              /* .. the values being set (TITLE: name_buf) */
    char name_buf[AM_NAME_N + 1];
    uint8_t name_len;                                   /* .. the title's length (the cursor at its end) */
    char msg[24];
    uint32_t msg_ms;
    /* stage 2o, the four play buttons of MIDI CTRL (ARP, NOTE REPEAT, SCALE, CHORD; am_play.c): tapped on / off, held
     * their page (AM_PG_KEYS, am.kxpage) */
    am_kx_t kx;
    uint8_t kxpage, kxret;                              /* the page shown (AM_KXP_*), the page it returns to */
    uint8_t kxb_dn, kxb_used;                           /* the 4 buttons held (bit each, from ARP), their hold used */
    uint32_t kxb_ms[4];
    uint8_t ct_dn;                                      /* CHORD: the MIN pad held (MIN7) */
    uint32_t ct_ms;
    uint8_t kn[AM_KEYS][AM_KX_NOTES];                   /* CHORD: the notes a key plays (+1), started (ksent bit) or due */
    uint16_t kdly[AM_KEYS][AM_KX_NOTES];                /* .. due this long after the key */
    uint8_t kvel[AM_KEYS][AM_KX_NOTES], kn_n[AM_KEYS], ksent[AM_KEYS];
    uint32_t kt0[AM_KEYS];
    uint8_t kv1[AM_KEYS];                               /* a key's velocity (NOTE REPEAT plays it again) */
    uint8_t kpend;                                      /* keys with a note still due */
    uint8_t kalt;                                       /* UP/DN ALT: the next chord down */
    uint32_t rng;
    uint8_t lchord[AM_KX_NOTES], lchord_n;              /* the last chord played (the header's name) */
    uint64_t kdown;                                     /* the keys held (bit each) */
    uint8_t apool[AM_ARP_POOL][2], apool_k[AM_ARP_POOL], apool_n;   /* the arp's notes (note, velocity), their key */
    uint8_t anote, ach;                                 /* the arp note sounding (+1), its channel */
    uint32_t aoff_ms;                                   /* .. its end (| 1; 0: at the next step) */
    uint8_t arun;                                       /* the arp's own clock running */
    uint32_t a_t0, astep, aidx;                         /* .. since, its steps, the pattern's place */
    uint64_t krpt_off;                                  /* NOTE REPEAT: keys whose notes its gate ended (bit each) */
    uint16_t prpt_off;                                  /* .. pads */
    uint8_t pad_vel[16];                                /* a pad's velocity (through its curve) */
    uint8_t rrun;                                       /* NOTE REPEAT's own clock running */
    uint32_t r_t0, rstep, roff_ms;                      /* .. since, its steps, its gate's end (| 1) */
    uint32_t clk_ms, clk_last, clk_iv16, clk_n;         /* MIDI clock: the last tick (| 1), the tick before, the tick
                                                         * interval (1/16 ms), ticks since START */
} am;
enum { AM_D_HEAD = 1, AM_D_CARDS = 2, AM_D_STRIP = 4, AM_D_FOOT = 8, AM_D_BODY = 16, AM_D_PADS = 32, AM_D_ALL = 63 };

static void am_say(const char *a, const char *b)       /* the footer's message for AM_MSG_MS */
{
    str_cpy(am.msg, a, sizeof am.msg);
    if (b && b[0] && str_len(am.msg) + 1u < sizeof am.msg) {
        str_cpy(am.msg + str_len(am.msg), " ", 2);
        str_cpy(am.msg + str_len(am.msg), b, sizeof am.msg - str_len(am.msg));
    }
    am.msg_ms = fm1_ms | 1u;
    am.dirty |= AM_D_FOOT;
}
static void am_say_num(const char *a, int32_t v)
{
    char n[12];
    fmt_int(n, v);
    am_say(a, n);
}

/* ---- DAW feedback (stage 2l): what the DAW sends back to MIDI CTRL. Our own messages coming back (a MIDI thru, the
 * DAW's echo) are told apart as SMB's local-echo.ts does: what was sent in the last 250 ms (32 kept, kind | channel |
 * d1 | d2; a note's on and off both) is not feedback ---- */
#define AM_ECHO_N 32u
#define AM_ECHO_MS 250u
static uint32_t am_echo_sig[AM_ECHO_N], am_echo_t[AM_ECHO_N];
static uint8_t am_echo_w;
static uint32_t am_sig(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    if (st == 0x90u && d2 == 0u)                        /* (note on velocity 0: a note off) */
        st = 0x80u;
    if (st == 0x80u)
        d2 = 0;
    return st << 24 | (ch & 15u) << 16 | (d1 & 127u) << 8 | (d2 & 127u);
}
static void am_echo_add(uint32_t sig)
{
    am_echo_sig[am_echo_w % AM_ECHO_N] = sig;
    am_echo_t[am_echo_w % AM_ECHO_N] = fm1_ms | 1u;
    am_echo_w++;
}
static int am_echo_is(uint32_t sig)
{
    uint32_t i;
    for (i = 0; i < AM_ECHO_N; i++)
        if (am_echo_t[i] && am_echo_sig[i] == sig && fm1_ms - (am_echo_t[i] & ~1u) <= AM_ECHO_MS)
            return 1;
    return 0;
}
/* the USB port (cable) of the next am_tx: ARBI MIDI unless set (the keybed, wheels, pedal: ARBI KEYS; the pads: PAD
 * PORT); am_tx uses it once */
static uint8_t am_txc;
static const char *const AM_PT_NAME[AM_PT_N] = {"ARBI MIDI", "ARBI KEYS", "BOTH"};
/* (stage 2p) the PATCH pages: am_patch.c, after this file */
static int am_pp_event(const am_ev_t *e);
static void am_pp_leave(void);
static void am_pp_poll(void);
static void am_pp_cards(am_card_t *out);
static void am_pp_head(char *b, uint32_t n);
static const char *am_pp_foot(void);
/* (stage 2q) a source's port: ARBI MIDI, ARBI KEYS or both (AM_CBL_BOTH: am_tx sends it on each) */
#define AM_CBL_BOTH 0x0Fu
static uint8_t am_src_cbl(uint32_t src)
{
    uint32_t t = am.sport[src % AM_SRC_N];
    return (uint8_t)(t == AM_PT_KEYS ? AM_CBL_KEYS : t == AM_PT_BOTH ? AM_CBL_BOTH : AM_CBL_MIDI);
}
#define AM_PAD_CBL() am_src_cbl(AM_SRC_PADS)
#define AM_KEY_CBL() am_src_cbl(AM_SRC_KEYS)
#define AM_PAD_CH() (am.sch[AM_SCH_PADS] & 15u)
static int am_cbl_is(uint32_t c, uint32_t cable)        /* a source's port includes this cable */
{
    return c == cable || (c == AM_CBL_BOTH && (cable == AM_CBL_MIDI || cable == AM_CBL_KEYS));
}
static void am_tx(const am_proto_t *p, uint32_t type, uint32_t ch, uint32_t d1, uint32_t d2, int32_t val)
{
    am_msg_t m;
    am_cable = am_txc;
    am_txc = AM_CBL_MIDI;
    if (type == AM_M_NOTE_ON) {
        am_echo_add(am_sig(0x90u, ch, d1, d2));
        am_echo_add(am_sig(0x80u, ch, d1, 0));
    } else if (type == AM_M_NOTE_OFF) {
        am_echo_add(am_sig(0x80u, ch, d1, 0));
    } else if (type == AM_M_CC) {
        am_echo_add(am_sig(0xB0u, ch, d1, d2));
    }
    m.type = (uint8_t)type;
    m.ch = (uint8_t)ch;
    m.d1 = (uint8_t)d1;
    m.d2 = (uint8_t)d2;
    m.val = val;
    if (am_cable == AM_CBL_BOTH) {                      /* (stage 2q) both ports: ARBI MIDI, then ARBI KEYS */
        am_cable = AM_CBL_MIDI;
        p->send(&m);
        am_cable = AM_CBL_KEYS;
    }
    p->send(&m);
    am_cable = AM_CBL_MIDI;
}
/* the adapter for standard MIDI in this personality (the DAW: its own, MCU) */
static const am_proto_t *am_midi_proto(void) { return &AM_PROTO_MIDI; }   /* (DAW MODE's keybed too: ARBI KEYS) */

/* a key's note (or CC) ended: what it started, on the channel it started it on (a scale changed since: the same) */
static void am_key_end(uint32_t k)
{
    int gated = (int)((am.krpt_off >> k) & 1u);         /* (NOTE REPEAT's gate ended its notes already) */
    am.krpt_off &= ~((uint64_t)1u << k);
    if (am.key_note[k] && !gated) {
        am_txc = AM_KEY_CBL();
        am_tx(am_midi_proto(), AM_M_NOTE_OFF, am.key_ch[k], am.key_note[k] - 1u, 0, 0);
    }
    if (am.key_cc[k]) {
        am_txc = AM_KEY_CBL();
        am_tx(am_midi_proto(), AM_M_CC, am.key_ch[k], am.key_cc[k] - 1u, 0, 0);
    }
    if (am.kn_n[k]) {                                   /* CHORD: the notes it started; the ones still due dropped */
        uint32_t i;
        for (i = 0; i < am.kn_n[k]; i++)
            if (((am.ksent[k] >> i) & 1u) && !gated) {
                am_txc = AM_KEY_CBL();
                am_tx(am_midi_proto(), AM_M_NOTE_OFF, am.key_ch[k], am.kn[k][i] - 1u, 0, 0);
            }
        am.kn_n[k] = 0;
        am.ksent[k] = 0;
    }
    am.key_note[k] = 0;
    am.key_cc[k] = 0;
}
/* what key k plays in MIDI CTRL (its override first, else the scale): the note / CC (-1 nothing), its kind */
static int32_t am_key_out(uint32_t k, uint32_t *kind)
{
    const uint8_t *o = am.kb.ov[k];
    *kind = o[0];
    if (o[0] == AM_KO_OFF)
        return -1;
    if (o[0] == AM_KO_NOTE || o[0] == AM_KO_CC)
        return o[1];
    *kind = AM_KO_SCALE;
    return am_kb_note(&am.kb, k, AM_KEY_BASE + 12 * am.oct);
}
static void am_vel_seen(uint32_t in, uint32_t out, uint32_t src)   /* (the editor's curve and the SMK's: the dot) */
{
    am.vin = (uint8_t)in;
    am.vout = (uint8_t)out;
    am.vsrc = (uint8_t)src;
    am.vhits++;
    if (am.gcurve)
        am.dirty |= AM_D_CARDS;
}
static void am_arp_stop(void);
static void am_notes_off(void)                          /* every note a key or pad still holds, the pedal */
{
    uint32_t k;
    am_arp_stop();
    for (k = 0; k < AM_KEYS; k++)
        am_key_end(k);
    for (k = 0; k < 16u; k++)
        if (am.pad_note[k]) {
            if (!((am.prpt_off >> k) & 1u)) {
                am_txc = AM_PAD_CBL();
                am_tx(am_midi_proto(), AM_M_NOTE_OFF, AM_PAD_CH(), am.pad_note[k] - 1u, 0, 0);
            }
            am.pad_note[k] = 0;
        }
    am.prpt_off = 0;
    am.pads_held = 0;
    if (am.pedal) {
        am_txc = am_src_cbl(AM_SRC_PEDAL);
        am_tx(am_midi_proto(), AM_M_CC, am.sch[AM_SCH_PEDAL] & 15u, 64, 0, 0);
        am.pedal = 0;
    }
    am.dirty |= AM_D_STRIP | AM_D_PADS;
}

static void am_save_later(uint32_t after)
{
    am.save_ms = fm1_ms | 1u;
    am.save_after = after;
}

/* ---- stage 2o, the play buttons' player (am_play.c's maths): CHORD keys with their feel, the arpeggiator, NOTE
 * REPEAT. Every note started is noted where it started (a key: am.key_note / am.kn; a pad: am.pad_note; the arp's:
 * am.anote) and ended from there once, whatever changed meanwhile (on / off, type, scale); a note NOTE REPEAT's gate
 * ended is marked (krpt_off / prpt_off) and not ended again */
#define AM_KX_CHORD() ((am.kx.on & AM_KXO_CHORD) != 0u)
#define AM_KX_ARP() ((am.kx.on & AM_KXO_ARP) != 0u)
#define AM_KX_RPT() ((am.kx.on & (AM_KXO_RPT | AM_KXO_ARP)) == AM_KXO_RPT)   /* (the arp on: repeat paused) */
static void am_arp_off(void)                            /* the arp note sounding: ended */
{
    if (am.anote) {
        am_txc = AM_KEY_CBL();
        am_tx(am_midi_proto(), AM_M_NOTE_OFF, am.ach, am.anote - 1u, 0, 0);
        am.anote = 0;
    }
    am.aoff_ms = 0;
}
static void am_arp_stop(void)                           /* the arp stopped, its notes forgotten */
{
    am_arp_off();
    am.apool_n = 0;
    am.arun = 0;
    am.aidx = 0;
    am.dirty |= AM_D_STRIP;
}
static void am_arp_drop_key(uint32_t k)                 /* key k's notes out of the arp */
{
    uint32_t i, j = 0;
    for (i = 0; i < am.apool_n; i++)
        if (am.apool_k[i] != k) {
            am.apool[j][0] = am.apool[i][0];
            am.apool[j][1] = am.apool[i][1];
            am.apool_k[j++] = am.apool_k[i];
        }
    am.apool_n = (uint8_t)j;
    am.dirty |= AM_D_STRIP;
}
/* NOTE REPEAT: the notes held by key k / pad p, ended (on 0) or started again (on 1) */
static void am_rpt_key(uint32_t k, int on)
{
    uint32_t i, v = am.kv1[k] ? am.kv1[k] : 100u;
    if (am.key_note[k]) {
        am_txc = AM_KEY_CBL();
        am_tx(am_midi_proto(), on ? AM_M_NOTE_ON : AM_M_NOTE_OFF, am.key_ch[k], am.key_note[k] - 1u, on ? v : 0u, 0);
    }
    for (i = 0; i < am.kn_n[k]; i++)
        if ((am.ksent[k] >> i) & 1u) {
            am_txc = AM_KEY_CBL();
            am_tx(am_midi_proto(), on ? AM_M_NOTE_ON : AM_M_NOTE_OFF, am.key_ch[k], am.kn[k][i] - 1u,
                  on ? am.kvel[k][i] : 0u, 0);
        }
}
static void am_rpt_pad(uint32_t p, int on)
{
    uint32_t v = am.pad_vel[p];
    if (p < SMK_NPAD && fm1_in.pad_press[p])            /* (the pad's pressure: the repeat's velocity) */
        v = am_vc_eval(am.kb.vc[1], fm1_in.pad_press[p]);
    am_txc = AM_PAD_CBL();
    am_tx(am_midi_proto(), on ? AM_M_NOTE_ON : AM_M_NOTE_OFF, AM_PAD_CH(), am.pad_note[p] - 1u, on ? (v ? v : 100u) : 0u, 0);
}
static int am_rpt_held(void)                            /* anything NOTE REPEAT plays */
{
    uint32_t k;
    for (k = 0; k < AM_KEYS; k++)
        if (am.key_note[k] || am.ksent[k])
            return 1;
    for (k = 0; k < 16u; k++)
        if (am.pad_note[k])
            return 1;
    return 0;
}
static void am_rpt_gate_off(void)                       /* the repeat's gate: every note held ended, marked */
{
    uint32_t k;
    for (k = 0; k < AM_KEYS; k++)
        if ((am.key_note[k] || am.ksent[k]) && !((am.krpt_off >> k) & 1u)) {
            am_rpt_key(k, 0);
            am.krpt_off |= (uint64_t)1u << k;
        }
    for (k = 0; k < 16u; k++)
        if (am.pad_note[k] && !((am.prpt_off >> k) & 1u)) {
            am_rpt_pad(k, 0);
            am.prpt_off |= (uint16_t)(1u << k);
        }
    am.roff_ms = 0;
}
static void am_rpt_restore(void)                        /* the repeat stopped: the notes its gate ended sound again */
{
    uint32_t k;
    for (k = 0; k < AM_KEYS; k++)
        if ((am.krpt_off >> k) & 1u)
            am_rpt_key(k, 1);
    for (k = 0; k < 16u; k++)
        if (((am.prpt_off >> k) & 1u) && am.pad_note[k])
            am_rpt_pad(k, 1);
    am.krpt_off = 0;
    am.prpt_off = 0;
    am.rrun = 0;
    am.roff_ms = 0;
}
static void am_rpt_step(uint32_t len_ms)                /* NOTE REPEAT: every note held again */
{
    uint32_t k;
    for (k = 0; k < AM_KEYS; k++)
        if (am.key_note[k] || am.ksent[k]) {
            if (!((am.krpt_off >> k) & 1u))
                am_rpt_key(k, 0);
            am_rpt_key(k, 1);
        }
    for (k = 0; k < 16u; k++)
        if (am.pad_note[k]) {
            if (!((am.prpt_off >> k) & 1u))
                am_rpt_pad(k, 0);
            am_rpt_pad(k, 1);
        }
    am.krpt_off = 0;
    am.prpt_off = 0;
    am.roff_ms = am.kx.rgate >= 100u ? 0u : (fm1_ms + (len_ms * am.kx.rgate + 50u) / 100u) | 1u;
}
static void am_kx_set(const am_kx_t *x)                 /* new settings: what no longer applies stops */
{
    uint32_t k;
    uint8_t was_rpt = (uint8_t)AM_KX_RPT();
    if (!(x->on & AM_KXO_ARP) && AM_KX_ARP())
        am_arp_stop();                                  /* (keys held now sound nothing until played again) */
    if (!x->latch && am.kx.latch)                       /* LATCH off: the keys let go leave the arp */
        for (k = 0; k < AM_KEYS; k++)
            if (!((am.kdown >> k) & 1u))
                am_arp_drop_key(k);
    if (x->rate != am.kx.rate || x->bpm != am.kx.bpm)
        am.arun = 0;                                    /* (the own clocks: again from now) */
    if (x->rrate != am.kx.rrate || x->bpm != am.kx.bpm)
        am.rrun = 0;
    am.kx = *x;
    if (was_rpt && !AM_KX_RPT())
        am_rpt_restore();
    am.dirty |= AM_D_HEAD | AM_D_CARDS | AM_D_STRIP | AM_D_PADS | AM_D_FOOT;
}
/* the arp: one step (len_ms its length) */
static void am_arp_step(uint32_t len_ms)
{
    uint8_t pool[AM_ARP_POOL], seq[AM_ARP_SEQ];
    uint32_t i, L, idx, vel = 100;
    for (i = 0; i < am.apool_n; i++)
        pool[i] = am.apool[i][0];
    L = am_arp_seq(am.kx.arp, pool, am.apool_n, am.kx.aoct, seq);
    am_arp_off();
    if (!L)
        return;
    idx = am.kx.arp == AM_AR_RANDOM ? am_kx_rand(&am.rng) % L : am.aidx % L;
    am.aidx++;
    for (i = 0; i < am.apool_n; i++)                    /* (its velocity: the key's that holds the note) */
        if (am.apool[i][0] % 12u == seq[idx] % 12u) {
            vel = am.apool[i][1];
            break;
        }
    am.ach = am.kb.ch;
    am.anote = (uint8_t)(seq[idx] + 1u);
    am_txc = AM_KEY_CBL();
    am_tx(am_midi_proto(), AM_M_NOTE_ON, am.ach, seq[idx], vel, 0);
    am.last_note = seq[idx];
    am.last_vel = (uint8_t)vel;
    am.any_note = 1;
    am.aoff_ms = am.kx.gate >= 100u ? 0u : (fm1_ms + (len_ms * am.kx.gate + 50u) / 100u) | 1u;
    am.dirty |= AM_D_STRIP;
}
/* a MIDI clock byte (F8 tick, FA start, FB continue, FC stop) from any cable */
static void am_clk_rx(uint32_t b)
{
    if (b == 0xFAu) {
        am.clk_n = 0xFFFFFFFFu;                         /* (the next tick: the first of the bar) */
        am.aidx = 0;
        return;
    }
    if (b == 0xFCu) {                                   /* (stopped: the own tempo again) */
        am.clk_ms = 0;
        am.arun = 0;
        am.rrun = 0;
        return;
    }
    if (b != 0xF8u)
        return;
    if (am.clk_ms && fm1_ms - am.clk_last < 200u) {     /* the tick interval, smoothed */
        uint32_t dt16 = (fm1_ms - am.clk_last) * 16u;
        am.clk_iv16 = am.clk_iv16 ? (3u * am.clk_iv16 + dt16) / 4u : dt16;
    }
    am.clk_last = fm1_ms;
    am.clk_ms = fm1_ms | 1u;
    am.clk_n++;
    if (am.pers != AM_P_DUMB)
        return;
    if (AM_KX_ARP() && am.apool_n) {
        uint32_t t = AM_RT_TICKS[am.kx.rate % AM_RT_N];
        am.arun = 0;
        if (am.clk_n % t == 0u)
            am_arp_step(t * (am.clk_iv16 ? am.clk_iv16 : 333u) / 16u);
    }
    if (AM_KX_RPT() && am_rpt_held()) {
        uint32_t t = AM_RT_TICKS[am.kx.rrate % AM_RT_N];
        am.rrun = 0;
        if (am.clk_n % t == 0u)
            am_rpt_step(t * (am.clk_iv16 ? am.clk_iv16 : 333u) / 16u);
    }
}
static int am_clk_on(void) { return am.clk_ms && fm1_ms - am.clk_last < AM_CLK_LOST_MS; }
/* MIDI CTRL, a key played (n: its note, as the scale has it; vel through its curve): CHORD and / or the arp.
 * 1: taken (no plain note) */
static int am_kx_key(uint32_t k, int32_t n, uint32_t vel, uint32_t ch)
{
    uint8_t c[AM_KX_NOTES];
    uint32_t cn, i;
    am.kv1[k] = (uint8_t)vel;
    am.krpt_off &= ~((uint64_t)1u << k);
    if (!AM_KX_CHORD() && !AM_KX_ARP())
        return 0;
    if (AM_KX_CHORD()) {
        cn = am_kx_chord(&am.kb, &am.kx, n, c);
    } else {
        c[0] = (uint8_t)n;
        cn = 1;
    }
    am.key_ch[k] = (uint8_t)ch;
    am.last_vel = (uint8_t)vel;
    if (AM_KX_CHORD() && cn) {
        memcpy(am.lchord, c, cn);
        am.lchord_n = (uint8_t)cn;
    }
    if (AM_KX_ARP()) {                                  /* the arp: the notes joined to its pool */
        if (am.kx.latch && !am.kdown)
            am.apool_n = 0;                             /* (LATCH: a new hold after all let go replaces the notes) */
        am_arp_drop_key(k);
        if (!am.apool_n)
            am.aidx = 0;
        for (i = 0; i < cn && am.apool_n < AM_ARP_POOL; i++) {
            am.apool[am.apool_n][0] = c[i];
            am.apool[am.apool_n][1] = (uint8_t)vel;
            am.apool_k[am.apool_n++] = (uint8_t)k;
        }
        am.dirty |= AM_D_STRIP | AM_D_HEAD;
        return 1;
    }
    {                                                   /* CHORD: its notes, each at its time */
        uint16_t d[AM_KX_NOTES];
        int8_t dv[AM_KX_NOTES];
        cn = am_kx_feel(&am.kx, c, cn, am.kalt, &am.rng, d, dv);
        if (am.kx.feel == AM_FL_ALT)
            am.kalt ^= 1u;
        am.kn_n[k] = (uint8_t)cn;
        am.ksent[k] = 0;
        am.kt0[k] = fm1_ms;
        for (i = 0; i < cn; i++) {
            int32_t v = (int32_t)vel + dv[i];
            am.kn[k][i] = (uint8_t)(c[i] + 1u);
            am.kdly[k][i] = d[i];
            am.kvel[k][i] = (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v);
        }
        am.kpend = 1;
        am.any_note = 1;
        am.last_note = c[0];
        am.dirty |= AM_D_STRIP | AM_D_HEAD;
    }
    return 1;
}
static void am_kx_poll(void)                            /* the chord notes due; the arp's and NOTE REPEAT's clocks */
{
    uint32_t k, i;
    if (am.kpend) {
        am.kpend = 0;
        for (k = 0; k < AM_KEYS; k++)
            for (i = 0; i < am.kn_n[k]; i++)
                if (!((am.ksent[k] >> i) & 1u)) {
                    if (fm1_ms - am.kt0[k] >= am.kdly[k][i]) {
                        am.ksent[k] |= (uint8_t)(1u << i);
                        if (!((am.krpt_off >> k) & 1u)) {   /* (the repeat's gate closed: it starts at the next step) */
                            am_txc = AM_KEY_CBL();
                            am_tx(am_midi_proto(), AM_M_NOTE_ON, am.key_ch[k], am.kn[k][i] - 1u, am.kvel[k][i], 0);
                        }
                        am.dirty |= AM_D_STRIP;
                    } else {
                        am.kpend = 1;
                    }
                }
    }
    if (am.anote && am.aoff_ms && (int32_t)(fm1_ms - (am.aoff_ms & ~1u)) >= 0)
        am_arp_off();
    if (am.pers != AM_P_DUMB)
        return;
    if (!AM_KX_ARP() || !am.apool_n) {
        if (am.anote)
            am_arp_off();
        am.arun = 0;
    } else if (!am_clk_on()) {                          /* (with the DAW's clock: am_clk_rx steps it) */
        uint32_t us = am_arp_step_us(am.kx.rate, am.kx.bpm);
        if (!am.arun) {
            am.arun = 1;
            am.a_t0 = fm1_ms;
            am.astep = 0;
        }
        if ((int32_t)(fm1_ms - (am.a_t0 + (uint32_t)((uint64_t)am.astep * us / 1000u))) >= 0) {
            am_arp_step(us / 1000u);
            am.astep++;
        }
    }
    if (!AM_KX_RPT() || !am_rpt_held()) {               /* NOTE REPEAT: from the first note held, every step again */
        am.rrun = 0;
        am.roff_ms = 0;
        am.krpt_off = 0;
        am.prpt_off = 0;
        return;
    }
    if (am.roff_ms && (int32_t)(fm1_ms - (am.roff_ms & ~1u)) >= 0)
        am_rpt_gate_off();
    if (!am_clk_on()) {
        uint32_t us = am_arp_step_us(am.kx.rrate, am.kx.bpm);
        if (!am.rrun) {
            am.rrun = 1;
            am.r_t0 = fm1_ms;
            am.rstep = 1;                               /* (the first: the note as played) */
            am.roff_ms = am.kx.rgate >= 100u ? 0u : (fm1_ms + (us / 1000u * am.kx.rgate + 50u) / 100u) | 1u;
        }
        if ((int32_t)(fm1_ms - (am.r_t0 + (uint32_t)((uint64_t)am.rstep * us / 1000u))) >= 0) {
            am_rpt_step(us / 1000u);
            am.rstep++;
        }
    }
}

/* knob acceleration: the time since this knob's last detent picks the step (a slow turn: exactly 1 per detent);
 * a turn the other way starts again at 1 */
static int32_t am_accel_step(uint32_t dt)
{
    return dt >= 60u ? 1 : dt >= 40u ? 2 : dt >= 25u ? 4 : dt >= 15u ? 8 : 12;
}
static int32_t am_accel(uint32_t k, int32_t detents)
{
    int32_t n = detents < 0 ? -detents : detents, dir = detents < 0 ? -1 : 1, step;
    uint32_t dt = fm1_ms - am.enc_ms[k];
    if (!n)
        return 0;
    if (am.enc_dir[k] != dir || !am.enc_ms[k])
        step = 1;                                       /* (a new direction, or the first detent) */
    else
        step = am_accel_step(dt / (uint32_t)n);         /* (several detents read at once: their mean interval) */
    am.enc_ms[k] = fm1_ms | 1u;
    am.enc_dir[k] = (int8_t)dir;
    return dir * n * step;
}

/* the CC number a knob goes by (CW / CCW: its CW CC#; learn sets both) */
static uint32_t am_kcc_shown(uint32_t b, uint32_t i)
{
    return am.kmode[b][i] == AM_KM_CW ? am.cw_cc[b][i] : am.kcc[b][i];
}

/* a RELATIVE step n (signed, 1..63 either way) as the CC value of format f */
static uint32_t am_rel_val(uint32_t f, int32_t n)
{
    uint32_t m = (uint32_t)(n < 0 ? -n : n);
    m = m > 63u ? 63u : m < 1u ? 1u : m;
    if (f == AM_RF_BIN)
        return n > 0 ? 64u + m : 64u - m;               /* binary offset: 64 the centre (65 / 63 a detent) */
    if (f == AM_RF_2C)
        return n > 0 ? m : 128u - m;                    /* 2's complement: 127 = -1 */
    return n > 0 ? m : 64u + m;                         /* signed bit: bit 6 the sign (65 = -1) */
}

/* the global page's rows: per knob bank MODE, FORMAT, STEP; each sets all 8 knobs of the bank */
static uint32_t am_grows(uint8_t *r)
{
    uint32_t b, n = 0;
    for (b = 0; b < AM_KBANKS; b++) {
        r[n++] = (uint8_t)(AM_GR_MODE << 2 | b);
        r[n++] = (uint8_t)(AM_GR_FMT << 2 | b);
        r[n++] = (uint8_t)(AM_GR_STEP << 2 | b);
    }
    r[n++] = AM_GR_MCURVE << 2;                         /* Mouse Mode (am_mouse.c) */
    r[n++] = AM_GR_MREL << 2;
    r[n++] = AM_GR_MSCROLL << 2;
    r[n++] = AM_GR_MINVY << 2;
    r[n++] = AM_GR_PMODE << 2;
    r[n++] = AM_GR_FMODE << 2;                          /* (the FX pages' slots) */
    r[n++] = AM_GR_KROOT << 2;                          /* the keybed (am_keys.c) */
    r[n++] = AM_GR_KSCALE << 2;
    r[n++] = AM_GR_KMODE << 2;
    r[n++] = AM_GR_KCURVE << 2;
    r[n++] = AM_GR_PCURVE << 2;
    r[n++] = AM_GR_FEEDBACK << 2;                       /* (stage 2l) */
    for (b = 0; b < 4u; b++)                            /* (stage 2q) the ports: keys, bend, mod wheel, pedal; */
        r[n++] = (uint8_t)(AM_GR_PORTA << 2 | b);
    for (b = 0; b < 3u; b++)                            /* knobs, faders, pads */
        r[n++] = (uint8_t)(AM_GR_PORTB << 2 | b);
    r[n++] = AM_GR_KCH << 2;                            /* the channels: the keybed; bend, mod wheel, pedal, pads */
    for (b = 0; b < 4u; b++)
        r[n++] = (uint8_t)(AM_GR_CHN << 2 | b);
    r[n++] = AM_GR_DPEDAL << 2;                         /* (stage 2s) DAW MODE's sustain pedal */
    r[n++] = AM_GR_DPMODE << 2;
    return n;                                           /* (38 of AM_GROWS_MAX) */
}
static uint8_t *am_grow_field(uint32_t k, uint32_t b)  /* the per-knob field a global row sets (8 bytes) */
{
    return k == AM_GR_MODE ? am.kmode[b] : k == AM_GR_FMT ? am.kfmt[b] : am.kfix[b];
}
static int am_grow_mixed(uint32_t row)                 /* the bank's 8 knobs differ in this field */
{
    const uint8_t *p;
    uint32_t i;
    if ((row >> 2) > AM_GR_STEP)
        return 0;
    p = am_grow_field(row >> 2, row & 3u);
    for (i = 1; i < 8u; i++)
        if (p[i] != p[0])
            return 1;
    return 0;
}
static void am_grow_text(uint32_t row, char *l, char *v, uint32_t n)
{
    uint32_t b = row & 3u, k = row >> 2, x = k <= AM_GR_STEP ? am_grow_field(k, b)[0] : 0u;
    if (k == AM_GR_MODE) {
        str_cpy(l, "KNOBS A", n);
        l[6] = (char)('A' + b);
        str_cpy(v, AM_KM_NAME[x], n);
    } else if (k == AM_GR_FMT) {
        str_cpy(l, "FORMAT", n);
        str_cpy(v, AM_RF_NAME[x], n);
    } else if (k == AM_GR_STEP) {
        str_cpy(l, "STEP", n);
        str_cpy(v, x ? "FIXED" : "DYNAMIC", n);
    } else if (k == AM_GR_MCURVE) {
        str_cpy(l, "MOUSE CURVE", n);
        str_cpy(v, AM_MC_NAME[amm.curve % AM_MC_N], n);
    } else if (k == AM_GR_MREL) {
        str_cpy(l, "MOUSE RELEASE", n);
        fmt_int(v, (int32_t)am_mouse_rel_ms());
        str_cpy(v + str_len(v), " MS", n - str_len(v));
    } else if (k == AM_GR_MSCROLL) {
        str_cpy(l, "SCROLL SPEED", n);
        str_cpy(v, AM_MS_NAME[amm.scroll % AM_MC_N], n);
    } else if (k == AM_GR_FMODE) {
        str_cpy(l, "NEW FX MODE", n);
        str_cpy(v, amm.fmode_def ? "WINDOW" : "ABSOLUTE", n);
    } else if (k == AM_GR_PMODE) {
        str_cpy(l, "NEW PAD MODE", n);
        str_cpy(v, amm.pmode_def ? "WINDOW" : "ABSOLUTE", n);
    } else if (k == AM_GR_KROOT) {
        str_cpy(l, "KEY ROOT", n);
        str_cpy(v, AM_PC_NAME[am.kb.root % 12u], n);
    } else if (k == AM_GR_KSCALE) {
        str_cpy(l, "KEY SCALE", n);
        str_cpy(v, AM_SC_NAME[am.kb.scale % AM_SC_N], n);
    } else if (k == AM_GR_KMODE) {
        str_cpy(l, "KEY MODE", n);
        str_cpy(v, AM_KBM_NAME[am.kb.mode % AM_KBM_N], n);
    } else if (k == AM_GR_PORTA || k == AM_GR_PORTB) {
        static const char *const PL[AM_SRC_N] = {"KEYS PORT", "BEND PORT", "MODW PORT", "PEDAL PORT", "KNOBS PORT",
                                                 "FADERS PORT", "PADS PORT"};
        uint32_t src = k == AM_GR_PORTA ? b : 4u + b;
        str_cpy(l, PL[src % AM_SRC_N], n);
        str_cpy(v, AM_PT_NAME[am.sport[src % AM_SRC_N] % AM_PT_N], n);
    } else if (k == AM_GR_KCH || k == AM_GR_CHN) {
        static const char *const CL[4] = {"BEND CH", "MODW CH", "PEDAL CH", "PADS CH"};
        str_cpy(l, k == AM_GR_KCH ? "KEYS CH" : CL[b], n);
        fmt_int(v, (int32_t)(k == AM_GR_KCH ? am.kb.ch : am.sch[b]) + 1);
    } else if (k == AM_GR_DPEDAL) {
        str_cpy(l, "DAW PEDAL", n);
        str_cpy(v, AM_DP_NAME[am.dped % AM_DP_N], n);
    } else if (k == AM_GR_DPMODE) {
        str_cpy(l, "DAW PEDAL MODE", n);
        str_cpy(v, AM_DPM_NAME[am.dpmode % AM_DPM_N], n);
    } else if (k == AM_GR_FEEDBACK) {
        str_cpy(l, "DAW FEEDBACK", n);
        str_cpy(v, AM_FBM_NAME[am.fbmode % AM_FBM_N], n);
    } else if (k == AM_GR_KCURVE || k == AM_GR_PCURVE) {
        str_cpy(l, k == AM_GR_KCURVE ? "KEY CURVE" : "PAD CURVE", n);
        str_cpy(v, AM_VC_NAME[am.kb.vc[k == AM_GR_PCURVE][0] % AM_VC_N], n);
    } else {
        str_cpy(l, "INVERT Y", n);
        str_cpy(v, amm.invy ? "ON" : "OFF", n);
    }
    if (am_grow_mixed(row))
        str_cpy(v, "MIXED", n);
}
static const char *am_grow_hint(uint32_t row)          /* the strip under the global page: what the value does */
{
    uint32_t b = row & 3u, k = row >> 2, x = k <= AM_GR_STEP ? am_grow_field(k, b)[0] : 0u;
    if (am_grow_mixed(row))
        return "KNOBS DIFFER: TURN SETS ALL 8";
    if (k == AM_GR_MODE)
        return x == AM_KM_ABS ? "ALL 8: SEND THE VALUE 0..127"
               : x == AM_KM_REL ? "ALL 8: SEND STEPS (+/-)" : "ALL 8: ONE CC + VALUE EACH WAY";
    if (k == AM_GR_FMT)
        return x == AM_RF_SB ? "RELATIVE CW 1..63  CCW 65..127"
               : x == AM_RF_BIN ? "RELATIVE CW 65..127  CCW 63..1" : "RELATIVE CW 1..63  CCW 127..65";
    if (k == AM_GR_STEP)
        return x ? "ALL 8: ONE STEP PER DETENT" : "ALL 8: FAST TURN, BIGGER STEPS";
    if (k == AM_GR_MCURVE)
        return amm.curve == AM_MC_FINE ? "MOUSE K1-K6: 1 1 2 4 8 PX" : amm.curve == AM_MC_FAST ? "MOUSE K1-K6: 1 3 6 12 24 PX"
                                                                                       : "MOUSE K1-K6: 1 2 4 8 16 PX";
    if (k == AM_GR_MREL)
        return "LEFT BUTTON UP AFTER THE LAST DRAG";
    if (k == AM_GR_MSCROLL)
        return "MOUSE K7 K8: SCROLL STEPS";
    if (k == AM_GR_FMODE)
        return amm.fmode_def ? "FX KNOBS SAVED IN THEIR WINDOW" : "FX KNOBS SAVED AS SCREEN POINTS";
    if (k == AM_GR_PMODE)
        return amm.pmode_def ? "PADS SAVED IN THE WINDOW IN FRONT" : "PADS SAVED AS SCREEN POINTS";
    if (k == AM_GR_KROOT)
        return "THE SCALE'S ROOT NOTE";
    if (k == AM_GR_KSCALE)
        return am.kb.scale == AM_SC_CHROM ? "ALL 12 NOTES: THE SCALE OFF" : "OFF-SCALE KEYS: AS KEY MODE SAYS";
    if (k == AM_GR_KMODE)
        return am.kb.mode == AM_KBM_SNAP ? "OFF-SCALE KEY: THE NEAREST NOTE"
               : am.kb.mode == AM_KBM_MAP ? "EVERY KEY THE NEXT SCALE NOTE" : "OFF-SCALE KEYS: SILENT";
    if (k == AM_GR_KCURVE || k == AM_GR_PCURVE)
        return "SEQ REC: EDIT THE CURVE";
    if (k == AM_GR_DPEDAL)
        return am.dped == AM_DP_OFF ? "DAW MODE: THE PEDAL SENDS CC 64" : am.dped == AM_DP_PLAYSTOP
               ? "DAW MODE: THE PEDAL PLAYS / STOPS" : "DAW MODE: THE PEDAL PRESSES IT";
    if (k == AM_GR_DPMODE)
        return am.dpmode == AM_DPM_TAP ? "A PRESS OF THE PEDAL DOES IT" : "HELD: ON, LET GO: OFF AGAIN";
    if (k == AM_GR_PORTA || k == AM_GR_PORTB) {
        uint32_t t = am.sport[(k == AM_GR_PORTA ? b : 4u + b) % AM_SRC_N];
        return t == AM_PT_BOTH ? "SENT ON ARBI MIDI AND ARBI KEYS" : t == AM_PT_KEYS ? "SENT ON ARBI KEYS" : "SENT ON ARBI MIDI";
    }
    if (k == AM_GR_KCH || k == AM_GR_CHN)
        return "THE MIDI CHANNEL IT SENDS ON";
    if (k == AM_GR_FEEDBACK)
        return am.fbmode == AM_FBM_ON ? "DAW: PAD LEDS OFF DIM BRIGHT, KNOBS"
               : am.fbmode == AM_FBM_PALETTE ? "DAW: PAD LED COLOUR BY VALUE, KNOBS" : "MIDI FROM THE DAW: IGNORED";
    return amm.invy ? "MOUSE K2 K4 K6 CW: POINTER DOWN" : "MOUSE K2 K4 K6 CW: POINTER UP";
}

/* the faders of the bank shown: taken over when no value was sent in it yet, or the fader stands at that value */
static void am_fpick_bank(void)
{
    uint32_t i, v;
    am.fpick = 0;
    for (i = 0; i < 4u; i++) {
        v = am.fv[am.fbank][i];
        if (v == 0xFFu || am.fphys[i] == 0xFFu || (am.fphys[i] > v ? am.fphys[i] - v : v - am.fphys[i]) <= 1u)
            am.fpick |= (uint8_t)(1u << i);
    }
}

/* learn ends: what was changed stays, a save is due; the message names it ("K3 = CC 74", "F2 = CC 11 +1") */
static void am_learn_end(void)
{
    uint32_t n = 0, i;
    char b[24], v[8];
    if (!am.learn)
        return;
    am.learn = 0;
    am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_FOOT | AM_D_BODY;
    for (i = 0; i < 8u; i++)
        n += (am.learn_k >> i) & 1u;
    for (i = 0; i < 4u; i++)
        n += (am.learn_f >> i) & 1u;
    if (!n)
        return;                                         /* (tapped: nothing) */
    b[0] = am.learn_last < 8u ? 'K' : 'F';
    b[1] = (char)('1' + (am.learn_last < 8u ? am.learn_last : am.learn_last - 8u));
    str_cpy(b + 2, " = CC ", sizeof b - 2);
    fmt_int(v, am.learn_last < 8u ? (int32_t)am_kcc_shown(am.kbank, am.learn_last) : am.fcc[am.fbank][am.learn_last - 8u]);
    str_cpy(b + str_len(b), v, sizeof b - str_len(b));
    if (n > 1u) {
        str_cpy(b + str_len(b), " +", sizeof b - str_len(b));
        fmt_int(v, (int32_t)n - 1);
        str_cpy(b + str_len(b), v, sizeof b - str_len(b));
    }
    am_say(b, 0);
    am_save_later(AM_SAVE_LEARN_MS);
}

/* the record to save: every bank's CC numbers, the banks shown, the program */
static void am_save_now(void)
{
    am_rec_t *r = &am_st_new;                           /* (1 KiB: the store's static buffer, not the stack) */
    *r = am_st.cur;
    am.save_ms = 0;
    memcpy(r->knob_cc, am.kcc, sizeof r->knob_cc);
    memcpy(r->fader_cc, am.fcc, sizeof r->fader_cc);
    r->kbank = am.kbank;
    r->fbank = am.fbank;
    r->prog = am.prog;
    memcpy(r->kmode, am.kmode, sizeof r->kmode);
    memcpy(r->kfmt, am.kfmt, sizeof r->kfmt);
    memcpy(r->kfix, am.kfix, sizeof r->kfix);
    memcpy(r->cw_cc, am.cw_cc, sizeof r->cw_cc);
    memcpy(r->cw_val, am.cw_val, sizeof r->cw_val);
    memcpy(r->ccw_cc, am.ccw_cc, sizeof r->ccw_cc);
    memcpy(r->ccw_val, am.ccw_val, sizeof r->ccw_val);
    memcpy(r->kname, am.kname, sizeof r->kname);
    memcpy(r->fname, am.fname, sizeof r->fname);
    r->mcurve = amm.curve;
    r->mrel10 = amm.rel10;
    r->mscroll = amm.scroll;
    r->minvy = amm.invy;
    r->pmode_def = amm.pmode_def;
    memcpy(r->pad_act, amm.pad_act, sizeof r->pad_act);
    r->pad_on[0] = (uint8_t)amm.pad_on;
    r->pad_on[1] = (uint8_t)(amm.pad_on >> 8);
    memcpy(r->fx_beh, amm.fx_beh, sizeof r->fx_beh);
    memcpy(r->fx_set, amm.fx_set, sizeof r->fx_set);
    memcpy(r->fx_win, amm.fx_win, sizeof r->fx_win);
    r->fx_page = amm.fx_page;
    r->fxmode_def = amm.fmode_def;
    r->kb = am.kb;
    r->fbmode = am.fbmode;
    memcpy(r->sport, am.sport, sizeof r->sport);
    memcpy(r->sch, am.sch, sizeof r->sch);
    memcpy(r->knob_ch, am.kch, sizeof r->knob_ch);
    memcpy(r->kdisp, am.kdisp, sizeof r->kdisp);
    r->dped = am.dped;
    r->dpmode = am.dpmode;
    memcpy(r->fader_ch, am.fch, sizeof r->fader_ch);
    r->padport = am.sport[AM_SRC_PADS] == AM_PT_KEYS;
    r->mkproto = am_mk.proto;
    r->kx = am.kx;
    if (am_store_save(r) && am_st.ok)
        am_say("SAVE FAILED", 0);
}


/* ---- the helper's editor: the MIDI CTRL knobs and faders, the global settings (AM_VH_CTRL / GLOBAL, both ways) ----
 * A control's 16 bytes (am_hid.h AM_VH_CTRL): what the editor shows and sets. What changes here (learn, the config
 * page, the global page, a CTRL from the editor) is found by comparing with what was seen last (am_ctl_seen) and
 * goes up as CTRL_UP / GLOBAL_UP once the helper asked (CTRL_GET). */
#define AM_CTL_N 48u
static uint8_t am_ctl_seen[AM_CTL_N][16], am_glob_seen[8u + AM_SRC_N + 4u + 2u], am_ctl_init;
static uint32_t am_ctl_ms;
static void am_ctl_pack(uint32_t g, uint8_t *o)
{
    uint32_t b, i;
    memset(o, 0, 16);
    if (g < 32u) {
        b = g / 8u;
        i = g % 8u;
        o[0] = am.kcc[b][i];
        o[1] = am.kmode[b][i];
        o[2] = am.kfmt[b][i];
        o[3] = (uint8_t)(am.kfix[b][i] | am.kdisp[b][i] << 1 | am.kch[b][i] << 4);   /* (2q: the channel in bits 4..7;
                                                                                * 2r: the card in bits 1..2) */
        o[4] = am.cw_cc[b][i];
        o[5] = am.cw_val[b][i];
        o[6] = am.ccw_cc[b][i];
        o[7] = am.ccw_val[b][i];
        memcpy(o + 8, am.kname[b][i], AM_NAME_N);
    } else {
        b = (g - 32u) / 4u;
        i = (g - 32u) % 4u;
        o[0] = am.fcc[b][i];
        o[3] = (uint8_t)(am.fch[b][i] << 4);
        memcpy(o + 8, am.fname[b][i], AM_NAME_N);
    }
}
static void am_glob_pack(uint8_t *o)
{
    o[0] = amm.curve;
    o[1] = amm.rel10;
    o[2] = amm.scroll;
    o[3] = amm.invy;
    o[4] = amm.pmode_def;
    o[5] = amm.fmode_def;
    o[6] = am.fbmode;                                   /* (stage 2l) */
    o[7] = 3;                                           /* (stage 2q) the ports and channels follow; 2: (stage 2r) the
                                                         * knobs' SHOW in CTRL bytes [3] bits 1..2; 3: (stage 2s) the
                                                         * DAW pedal at [19], its mode at [20] */
    memcpy(o + 8, am.sport, AM_SRC_N);
    memcpy(o + 8 + AM_SRC_N, am.sch, 4);
    o[19] = am.dped;
    o[20] = am.dpmode;
}
#define AM_GLOB_N (8u + AM_SRC_N + 4u + 2u)             /* (21; 19 before stage 2s) */
static int am_ctl_title_ok(const uint8_t *t)            /* A-Z 0-9 space, 0-padded, and as wide as a card takes */
{
    char s[AM_NAME_N + 1];
    memcpy(s, t, AM_NAME_N);
    s[AM_NAME_N] = 0;
    return am_name_ok(s, AM_NAME_N) && text_w(&AF_S, s) <= AM_CARD_W - 4;
}
static void am_ctl_in(const uint8_t *m)
{
    uint32_t n = m[2] > 3u ? 3u : m[2], j, k, ch = 0;
    for (j = 0; j < n; j++) {
        const uint8_t *e = m + 3 + 17u * j, *v = e + 1;
        uint32_t g = e[0], b, i;
        if (g >= AM_CTL_N)
            continue;
        amm.ctl_up[g / 8u] |= (uint8_t)(1u << (g % 8u));   /* (what the SMK has goes back, set or not) */
        if (!am_ctl_title_ok(v + 8))
            continue;
        if (g < 32u) {
            if (v[0] > 127u || v[1] >= AM_KM_N || v[2] >= AM_RF_N || (v[3] & 8u) || ((v[3] >> 1) & 3u) >= AM_KD_N ||
                !am_cc_ok(v + 4, 4))
                continue;
            b = g / 8u;
            i = g % 8u;
            am.kcc[b][i] = v[0];
            am.kmode[b][i] = v[1];
            am.kfmt[b][i] = v[2];
            am.kfix[b][i] = v[3] & 1u;
            am.kdisp[b][i] = (uint8_t)((v[3] >> 1) & 3u);
            am.kch[b][i] = v[3] >> 4;
            am.cw_cc[b][i] = v[4];
            am.cw_val[b][i] = v[5];
            am.ccw_cc[b][i] = v[6];
            am.ccw_val[b][i] = v[7];
            for (k = 0; k < AM_NAME_N; k++)
                am.kname[b][i][k] = (char)v[8 + k];
        } else {
            if (v[0] > 127u)
                continue;
            b = (g - 32u) / 4u;
            i = (g - 32u) % 4u;
            am.fcc[b][i] = v[0];
            am.fch[b][i] = v[3] >> 4;
            for (k = 0; k < AM_NAME_N; k++)
                am.fname[b][i][k] = (char)v[8 + k];
        }
        ch = 1;
    }
    if (ch) {
        am_save_later(AM_SAVE_LEARN_MS);
        am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_BODY | AM_D_HEAD;
    }
}
static void am_glob_in(const uint8_t *m)
{
    amm.glob_up = 1;
    if (m[2] >= AM_MC_N || m[3] < 10u || m[3] > 50u || m[4] >= AM_MC_N || m[5] > 1u || (m[6] & 0x7Fu) || (m[7] & 0x7Fu) ||
        m[8] >= AM_FBM_N)
        return;
    am.fbmode = m[8];
    amm.curve = m[2];
    amm.rel10 = m[3];
    amm.scroll = m[4];
    amm.invy = m[5];
    amm.pmode_def = m[6];
    amm.fmode_def = m[7];
    if (m[9] >= 3u && m[21] < AM_DP_N && m[22] < AM_DPM_N) {   /* (stage 2s) the DAW pedal */
        am.dped = m[21];
        am.dpmode = m[22];
    }
    if (m[9] >= 1u && am_below(m + 10, AM_SRC_N, AM_PT_N) && am_below(m + 10 + AM_SRC_N, 4u, 16u)) {
        if (memcmp(am.sport, m + 10, AM_SRC_N) || memcmp(am.sch, m + 10 + AM_SRC_N, 4))
            am_notes_off();                             /* (stage 2q: the notes held end where they started) */
        memcpy(am.sport, m + 10, AM_SRC_N);
        memcpy(am.sch, m + 10 + AM_SRC_N, 4);
    }
    am_save_later(AM_SAVE_LEARN_MS);
    am.dirty |= AM_D_ALL;
}
/* the keybed for the editor (AM_VH_KEYBED / KEYBED_UP): part 0 the settings, 1 / 2 the overrides of keys 0..18 /
 * 19..36; returns the length (from the message's byte 2) */
#define AM_KB_BLK 19u
static uint32_t am_kb_pack(uint32_t part, uint8_t *o)
{
    uint32_t f, n;
    o[0] = (uint8_t)part;
    if (part == 3u) {                                   /* (stage 2o) the play buttons: am_kx_t's 15 settings */
        memcpy(o + 1, &am.kx, AM_KX_WIRE);
        return 1 + AM_KX_WIRE;
    }
    if (part == 0u) {
        o[1] = am.kb.root;
        o[2] = am.kb.scale;
        o[3] = am.kb.mode;
        o[4] = am.kb.ch;
        o[5] = (uint8_t)(am.kb.trans + 24);
        memcpy(o + 6, am.kb.vc, 12);
        return 18;
    }
    f = (part - 1u) * AM_KB_BLK;
    n = AM_KB_KEYS - f < AM_KB_BLK ? AM_KB_KEYS - f : AM_KB_BLK;
    o[1] = (uint8_t)f;
    o[2] = (uint8_t)n;
    memcpy(o + 3, am.kb.ov[f], 3u * n);
    return 3 + 3u * n;
}
static void am_kb_in(const uint8_t *m)                 /* (each part goes back as the SMK has it after) */
{
    am_kb_t t = am.kb;
    uint32_t j, ch = 0;
    if (m[2] == 3u) {                                   /* the play buttons: all or nothing */
        am_kx_t x;
        memset(&x, 0, sizeof x);
        memcpy(&x, m + 3, AM_KX_WIRE);
        amm.kb_up |= 8u;
        if (am_kx_ok(&x) && memcmp(&x, &am.kx, sizeof x)) {
            am_kx_set(&x);
            am_save_later(AM_SAVE_LEARN_MS);
        }
        return;
    }
    if (m[2] == 0u) {
        amm.kb_up |= 1u;
        t.root = m[3];
        t.scale = m[4];
        t.mode = m[5];
        t.ch = m[6];
        t.trans = (int8_t)((int32_t)m[7] - 24);
        memcpy(t.vc, m + 8, 12);
        if (m[7] > 48u || !am_kb_ok(&t))
            return;
        ch = 1;
    } else if (m[2] == 1u || m[2] == 2u) {              /* (the first key says where; either block) */
        uint32_t f = m[3], n = m[4];
        for (j = 0; j < n && j < AM_KB_BLK && f + j < AM_KB_KEYS; j++) {
            const uint8_t *o = m + 5 + 3u * j;
            amm.kb_up |= (uint8_t)(f + j < AM_KB_BLK ? 2u : 4u);
            if (o[0] >= AM_KO_N || o[1] > 127u || o[2] > 1u)
                continue;
            memcpy(t.ov[f + j], o, 3);
            ch = 1;
        }
    }
    if (ch && memcmp(&t, &am.kb, sizeof t)) {
        am.kb = t;
        am_save_later(AM_SAVE_LEARN_MS);
        am.dirty |= AM_D_HEAD | AM_D_STRIP | AM_D_CARDS;
    }
}
static am_kb_t am_kb_seen;
static am_kx_t am_kx_seen;
static uint8_t am_vals_seen[48];
static void am_vals_pack(uint8_t *v)                    /* the 32 knobs' values, the 16 faders' (0xFF: none yet) */
{
    memcpy(v, am.cc, 32);
    memcpy(v + 32, am.fv, 16);
}
static uint8_t am_keys_seen[9];
static void am_keys_pack(uint8_t *o)                    /* the keys sounding (bit each), the last velocity in / out */
{
    uint32_t k;
    memset(o, 0, 9);
    for (k = 0; k < AM_KEYS; k++)
        if (am.key_note[k] || am.key_cc[k])
            o[k / 8u] |= (uint8_t)(1u << (k % 8u));
    o[5] = am.vin;
    o[6] = am.vout;
    o[7] = am.vsrc;
    o[8] = am.vhits;
}
/* (am_mouse_poll) what changed since last seen: marked; then one CTRL_UP (3 controls) / GLOBAL_UP per call */
static void am_ctl_upload(void)
{
    uint8_t o[24], msg[3 + 3 * AM_KB_BLK];                 /* (the largest: a keybed override block, 60) */
    uint32_t g, n = 0;
    if (!am_ctl_init || fm1_ms - am_ctl_ms >= 50u) {
        am_ctl_ms = fm1_ms;
        for (g = 0; g < AM_CTL_N; g++) {
            am_ctl_pack(g, o);
            if (memcmp(o, am_ctl_seen[g], 16)) {
                memcpy(am_ctl_seen[g], o, 16);
                if (am_ctl_init)
                    amm.ctl_up[g / 8u] |= (uint8_t)(1u << (g % 8u));
            }
        }
        am_glob_pack(o);
        if (memcmp(o, am_glob_seen, sizeof am_glob_seen)) {
            memcpy(am_glob_seen, o, sizeof am_glob_seen);
            if (am_ctl_init)
                amm.glob_up = 1;
        }
        if (memcmp(&am_kb_seen, &am.kb, 17)) {          /* the keybed: its settings, its 2 override blocks */
            if (am_ctl_init)
                amm.kb_up |= 1u;
        }
        if (memcmp(am_kb_seen.ov[0], am.kb.ov[0], 3u * AM_KB_BLK) && am_ctl_init)
            amm.kb_up |= 2u;
        if (memcmp(am_kb_seen.ov[AM_KB_BLK], am.kb.ov[AM_KB_BLK], 3u * (AM_KB_KEYS - AM_KB_BLK)) && am_ctl_init)
            amm.kb_up |= 4u;
        am_kb_seen = am.kb;
        if (memcmp(&am_kx_seen, &am.kx, sizeof am.kx) && am_ctl_init)
            amm.kb_up |= 8u;
        am_kx_seen = am.kx;
        {                                               /* the knob / fader values (VALUES_UP) */
            uint8_t v[48];
            am_vals_pack(v);
            if (memcmp(v, am_vals_seen, sizeof v)) {
                memcpy(am_vals_seen, v, sizeof v);
                amm.vals_up = 1;
            }
        }
        am_ctl_init = 1;
    }
    if (!amm.linked || !amm.ctl_on || am_vq_w - am_vq_r >= AM_VQ / 2u)
        return;
    {                                                   /* the keys played: at once (the editor lights them) */
        uint8_t kp[9];
        am_keys_pack(kp);
        if (memcmp(kp, am_keys_seen, sizeof kp)) {
            if (!am_vh_send(AM_VH_KEYS_UP, kp, sizeof kp))
                return;
            memcpy(am_keys_seen, kp, sizeof kp);
            amm.keys_ups++;
        }
    }
    for (g = 0; g < AM_CTL_N && n < 3u; g++)
        if ((amm.ctl_up[g / 8u] >> (g % 8u)) & 1u) {
            msg[1 + 17u * n] = (uint8_t)g;
            am_ctl_pack(g, msg + 2 + 17u * n);
            n++;
        }
    if (n) {
        msg[0] = (uint8_t)n;
        if (am_vh_send(AM_VH_CTRL_UP, msg, 1 + 17u * n)) {
            amm.ctl_ups++;
            for (g = 0; g < AM_CTL_N && n; g++)
                if ((amm.ctl_up[g / 8u] >> (g % 8u)) & 1u) {
                    amm.ctl_up[g / 8u] &= (uint8_t)~(1u << (g % 8u));
                    n--;
                }
        }
        return;
    }
    if (amm.glob_up) {
        am_glob_pack(o);
        if (am_vh_send(AM_VH_GLOBAL_UP, o, AM_GLOB_N))
            amm.glob_up = 0;
        return;
    }
    if (amm.vals_up) {
        uint8_t v[48];
        am_vals_pack(v);
        if (am_vh_send(AM_VH_VALUES_UP, v, sizeof v))
            amm.vals_up = 0;
        return;
    }
    for (g = 0; g < 4u; g++)
        if ((amm.kb_up >> g) & 1u) {
            uint32_t len = am_kb_pack(g, msg);
            if (am_vh_send(AM_VH_KEYBED_UP, msg, len))
                amm.kb_up &= (uint8_t)~(1u << g);
            return;
        }
}

static void am_pers_set(uint32_t p)
{
    am_learn_end();
    am_notes_off();
    if (am.page == AM_PG_MOUSE || am.page == AM_PG_PADS) {   /* (Mouse Mode: the button let go) */
        am_mouse_release();
        am.page = am.mret;
    }
    if (am.page == AM_PG_FX) {                          /* (the FX pages: an FX knob ended) */
        am_mouse_release();
        am.page = am.fxret == AM_PG_MOUSE ? am.mret : am.fxret;
    }
    if (am.page == AM_PG_CONFIG)                        /* (a control being configured: cancelled) */
        am.page = am.cf_ret;
    am.nsel = 0xFF;
    am.wstrip_ms = 0;
    if (am.page == AM_PG_KEYS)                          /* (the KEYS page closes) */
        am.page = am.kxret;
    am.kxb_dn = 0;
    am.ct_dn = 0;
    if (am.page >= AM_PG_GLOBAL) {                      /* (the global page / editor closes) */
        am.page = am.gret;
        if (am.gchanged)
            am_save_later(AM_SAVE_NAV_MS);
        am.gchanged = 0;
    }
    am.globe_down = 0;
    if (am.pers == AM_P_REMOTE)
        am_tx(&AM_PROTO_PANEL, AM_M_ACTIVATE, 0, 0, 0, 0);
    if (am.pers == AM_P_MCU) {
        am_mk_pads_release();
        am_mk_send_end();
        memset(am.mksend_pos, 0, sizeof am.mksend_pos);
        if (am.mkplay) {
            am_mk_fn(am.mkplay - 1u, 0);
            am.mkplay = 0;
        }
        am_tx(&AM_PROTO_MCU, AM_M_ACTIVATE, 0, 0, 0, 0);
        memset(fm1_led, 0, sizeof fm1_led);             /* (the DAW's button LEDs off) */
        am.pads_held = 0;
    }
    am.pers = (uint8_t)(p % AM_P_COUNT);
    am.panel_btns = 0;
    am.rpads = 0;                                       /* (the FM-1 keys: let go with ACTIVATE 0) */
    memset(am.rkey, 0, sizeof am.rkey);
    am.fstrip_ms = 0;
    am.prog_ms = 0;
    if (am.pers == AM_P_REMOTE)
        am_tx(&AM_PROTO_PANEL, AM_M_ACTIVATE, 0, 0, 0, 1);
    if (am.pers == AM_P_MCU)
        am_tx(&AM_PROTO_MCU, AM_M_ACTIVATE, 0, 0, 0, 1);
    am.dirty = AM_D_ALL;
    am_say(AM_PERS_NAME[am.pers], 0);
}

static void am_pers_init(void)                          /* (am_store_load before: the flash or the defaults) */
{
    uint32_t b, i;
    for (b = 0; b < AM_KBANKS; b++)
        for (i = 0; i < 8u; i++)
            am.cc[b][i] = 64;
    memcpy(am.kcc, am_st.cur.knob_cc, sizeof am.kcc);
    memcpy(am.fcc, am_st.cur.fader_cc, sizeof am.fcc);
    memset(am.fv, 0xFF, sizeof am.fv);
    memset(am.fphys, 0xFF, sizeof am.fphys);
    am.fpick = 0x0F;
    am.kbank = am_st.cur.kbank < AM_KBANKS ? am_st.cur.kbank : 0;
    am.fbank = am_st.cur.fbank < AM_FBANKS ? am_st.cur.fbank : 0;
    am.prog = am_st.cur.prog & 0x7Fu;
    memcpy(am.kmode, am_st.cur.kmode, sizeof am.kmode);
    memcpy(am.kfmt, am_st.cur.kfmt, sizeof am.kfmt);
    memcpy(am.kfix, am_st.cur.kfix, sizeof am.kfix);
    memcpy(am.cw_cc, am_st.cur.cw_cc, sizeof am.cw_cc);
    memcpy(am.cw_val, am_st.cur.cw_val, sizeof am.cw_val);
    memcpy(am.ccw_cc, am_st.cur.ccw_cc, sizeof am.ccw_cc);
    memcpy(am.ccw_val, am_st.cur.ccw_val, sizeof am.ccw_val);
    memcpy(am.kname, am_st.cur.kname, sizeof am.kname);
    memcpy(am.fname, am_st.cur.fname, sizeof am.fname);
    memset(&amm, 0, sizeof amm);                       /* Mouse Mode: its settings, the button up */
    amm.curve = am_st.cur.mcurve;
    amm.rel10 = am_st.cur.mrel10;
    amm.scroll = am_st.cur.mscroll;
    amm.invy = am_st.cur.minvy;
    amm.pmode_def = am_st.cur.pmode_def;
    memcpy(amm.pad_act, am_st.cur.pad_act, sizeof amm.pad_act);
    amm.pad_on = (uint16_t)(am_st.cur.pad_on[0] | am_st.cur.pad_on[1] << 8);
    memcpy(amm.fx_beh, am_st.cur.fx_beh, sizeof amm.fx_beh);
    memcpy(amm.fx_set, am_st.cur.fx_set, sizeof amm.fx_set);
    memcpy(amm.fx_win, am_st.cur.fx_win, sizeof amm.fx_win);
    amm.fx_page = (uint8_t)(am_st.cur.fx_page & 15u);
    amm.fmode_def = am_st.cur.fxmode_def;
    am.kb = am_st.cur.kb;
    am.fbmode = am_st.cur.fbmode < AM_FBM_N ? am_st.cur.fbmode : AM_FBM_ON;
    memcpy(am.sport, am_st.cur.sport, sizeof am.sport);
    memcpy(am.sch, am_st.cur.sch, sizeof am.sch);
    memcpy(am.kch, am_st.cur.knob_ch, sizeof am.kch);
    memcpy(am.kdisp, am_st.cur.kdisp, sizeof am.kdisp);
    am.dped = am_st.cur.dped < AM_DP_N ? am_st.cur.dped : AM_DP_PLAYSTOP;
    am.dpmode = am_st.cur.dpmode < AM_DPM_N ? am_st.cur.dpmode : AM_DPM_TAP;
    memcpy(am.fch, am_st.cur.fader_ch, sizeof am.fch);
    am_mk.proto = (uint8_t)(am_st.cur.mkproto & 1u);
    am.kx = am_st.cur.kx;
    if (!am_kx_ok(&am.kx))
        am_kx_defaults(&am.kx);
    am.rng = 0x1234567u;
    am_mouse_vol_reset();
    am.nsel = 0xFF;
    for (b = 0; b < AM_KBANKS; b++) {
        for (i = 0; i < 8u; i++)
            am.kpos[b][i] = 64;
    }
    am.page = AM_PG_KNOBS;
    am.gret = AM_PG_KNOBS;
    am.pers = AM_P_DUMB;
    am.dirty = AM_D_ALL;
}

static int am_btn_held(uint32_t b) { return (fm1_in.buttons >> b) & 1u; }

/* ---- the global page ---- */
static void am_page_to(uint32_t pg)
{
    if (am.page != AM_PG_MOUSE && am.page != AM_PG_PADS && (pg == AM_PG_MOUSE || pg == AM_PG_PADS))
        am_mouse_vol_enter();                           /* (entering Mouse Mode: the volume levels asked for) */
    if (amm.vshow && pg != AM_PG_MOUSE && pg != AM_PG_PADS)
        amm.vshow = 0;
    if (am.page == AM_PG_FX && pg != AM_PG_FX)
        am_mouse_release();                             /* (leaving the FX pages: an FX knob ended at once) */
    if (am.page == AM_PG_PATCH && pg != AM_PG_PATCH)
        am_pp_leave();                                  /* (leaving the PATCH pages: nothing left held) */
    if ((am.page == AM_PG_MOUSE || am.page == AM_PG_PADS) && pg != AM_PG_MOUSE && pg != AM_PG_PADS)
        am_mouse_release();                             /* (leaving Mouse Mode: the button up at once) */
    if (am.page == AM_PG_GLOBAL && pg != AM_PG_GLOBAL && am.gchanged) {
        am_save_later(AM_SAVE_NAV_MS);                  /* (closed: saved 3 s later) */
        am.gchanged = 0;
    }
    am.page = (uint8_t)pg;
    if (pg <= AM_PG_FADERS || pg == AM_PG_MOUSE)
        am.kmret = (uint8_t)pg;                         /* (PARA from PATCH / FX comes back here) */
    am.gcurve = 0;
    am.fstrip_ms = 0;
    am.prog_ms = 0;
    am.dirty |= AM_D_HEAD | AM_D_BODY | AM_D_CARDS | AM_D_STRIP | AM_D_FOOT | AM_D_PADS;
}
static void am_globe_tap(void)                          /* GLOBE tapped: the global page opens / closes */
{
    if (am.page == AM_PG_KEYS) {                        /* (the KEYS page: back; its curve view: to its knobs) */
        if (am.gcurve) {
            am.gcurve = 0;
            am.dirty |= AM_D_BODY | AM_D_CARDS | AM_D_STRIP | AM_D_FOOT;
        } else {
            am_page_to(am.kxret);
        }
        return;
    }
    if (am.page == AM_PG_GLOBAL && am.gcurve) {         /* (the curve view: back to the rows) */
        am.gcurve = 0;
        am.dirty |= AM_D_BODY | AM_D_CARDS | AM_D_STRIP | AM_D_FOOT;
        return;
    }
    if (am.page == AM_PG_GLOBAL) {
        am_page_to(am.gret);
    } else {
        am.gret = am.page;
        am_page_to(AM_PG_GLOBAL);
    }
}
static void am_grow_fix(void)                           /* the row picked exists and is on the screen */
{
    uint8_t r[AM_GROWS_MAX];
    uint32_t n = am_grows(r);
    if (am.grow >= n)
        am.grow = (uint8_t)(n - 1u);
    if (am.grow < am.gtop)
        am.gtop = am.grow;
    if (am.grow >= am.gtop + AM_GROWS_SHOWN)
        am.gtop = (uint8_t)(am.grow - AM_GROWS_SHOWN + 1u);
    if (am.gtop + AM_GROWS_SHOWN > n)
        am.gtop = (uint8_t)(n > AM_GROWS_SHOWN ? n - AM_GROWS_SHOWN : 0u);
}
/* a knob turned on the global page: the row's field for all 8 knobs of its bank (MIXED: first K1's value) */
static void am_glob_turn(int32_t d)
{
    uint8_t r[AM_GROWS_MAX], *p;
    uint32_t n = am_grows(r), row, k, b, i, x, lim;
    if (!d || !n)
        return;
    row = r[am.grow < n ? am.grow : n - 1u];
    k = row >> 2;
    b = row & 3u;
    if (k >= AM_GR_KROOT) {                             /* the keybed rows: one step per event */
        uint32_t up = d > 0;
        if (k == AM_GR_KROOT)
            am.kb.root = (uint8_t)((am.kb.root + (up ? 1u : 11u)) % 12u);
        else if (k == AM_GR_KSCALE)
            am.kb.scale = (uint8_t)((am.kb.scale + (up ? 1u : AM_SC_N - 1u)) % AM_SC_N);
        else if (k == AM_GR_KMODE)
            am.kb.mode = (uint8_t)((am.kb.mode + (up ? 1u : AM_KBM_N - 1u)) % AM_KBM_N);
        else if (k == AM_GR_PORTA || k == AM_GR_PORTB) {
            uint8_t *t = &am.sport[(k == AM_GR_PORTA ? b : 4u + b) % AM_SRC_N];
            am_notes_off();                             /* (the notes held end on the port they started on) */
            *t = (uint8_t)((*t + (up ? 1u : AM_PT_N - 1u)) % AM_PT_N);
        } else if (k == AM_GR_KCH || k == AM_GR_CHN) {
            uint8_t *t = k == AM_GR_KCH ? &am.kb.ch : &am.sch[b];
            am_notes_off();                             /* (.. on the channel they started on) */
            *t = (uint8_t)((*t + (up ? 1u : 15u)) & 15u);
        } else if (k == AM_GR_FEEDBACK) {
            am.fbmode = (uint8_t)((am.fbmode + (up ? 1u : AM_FBM_N - 1u)) % AM_FBM_N);
            am.dirty |= AM_D_PADS;
        } else if (k == AM_GR_DPEDAL) {
            am.dped = (uint8_t)((am.dped + (up ? 1u : AM_DP_N - 1u)) % AM_DP_N);
        } else if (k == AM_GR_DPMODE) {
            am.dpmode = (uint8_t)((am.dpmode + 1u) % AM_DPM_N);
        }
        else {
            uint8_t *vc = am.kb.vc[k == AM_GR_PCURVE];
            vc[0] = (uint8_t)((vc[0] + (up ? 1u : AM_VC_N - 1u)) % AM_VC_N);
        }
        am.gchanged = 1;
        am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_HEAD;
        return;
    }
    if (k > AM_GR_STEP) {                               /* the mouse rows: one step per event (RELEASE 50 ms) */
        int32_t v, s = d > 0 ? 1 : -1;
        if (k == AM_GR_MCURVE)
            amm.curve = (uint8_t)((amm.curve + (s > 0 ? 1u : AM_MC_N - 1u)) % AM_MC_N);
        else if (k == AM_GR_MSCROLL)
            amm.scroll = (uint8_t)((amm.scroll + (s > 0 ? 1u : AM_MC_N - 1u)) % AM_MC_N);
        else if (k == AM_GR_FMODE)
            amm.fmode_def = amm.fmode_def ? 0u : AM_PA_WIN;
        else if (k == AM_GR_PMODE)
            am_mouse_pmode_def(!amm.pmode_def);
        else if (k == AM_GR_MINVY)
            amm.invy ^= 1u;
        else {
            v = (int32_t)amm.rel10 + 5 * s;
            amm.rel10 = (uint8_t)(v < 10 ? 10 : v > 50 ? 50 : v);
        }
        am.gchanged = 1;
        am.dirty |= AM_D_CARDS | AM_D_STRIP;
        return;
    }
    p = am_grow_field(k, b);
    lim = k == AM_GR_MODE ? AM_KM_N : k == AM_GR_FMT ? AM_RF_N : 2u;
    x = am_grow_mixed(row) ? p[0] : (p[0] + (d > 0 ? 1u : lim - 1u)) % lim;
    for (i = 0; i < 8u; i++) {
        p[i] = (uint8_t)x;
        if (k == AM_GR_MODE)
            am.kpos[b][i] = 64;
    }
    am.gchanged = 1;
    am.dirty |= AM_D_CARDS | AM_D_STRIP;
}
/* the curve view (the global page, KEY / PAD CURVE + SEQ REC): K1-K4 the points (CUSTOM from the curve shown), K5 the
 * preset, K6 the FIXED value */
static void am_curve_turn(uint32_t i, int32_t d)
{
    uint8_t *vc = am.kb.vc[am.gcurve == 2u], y[4];
    int32_t v;
    uint32_t j;
    if (!d)
        return;
    if (i < 4u) {
        if (vc[0] != AM_VC_CUSTOM) {
            am_vc_points(vc, y);
            for (j = 0; j < 4u; j++)
                vc[2 + j] = y[j];
            vc[0] = AM_VC_CUSTOM;
        }
        v = (int32_t)vc[2 + i] + d;
        vc[2 + i] = (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v);
    } else if (i == 4u) {
        vc[0] = (uint8_t)((vc[0] + (d > 0 ? 1u : AM_VC_N - 1u)) % AM_VC_N);
    } else if (i == 5u) {
        v = (int32_t)vc[1] + d;
        vc[1] = (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v);
        vc[0] = AM_VC_FIXED;
    } else {
        return;
    }
    am.gchanged = 1;
    am.dirty |= AM_D_CARDS | AM_D_STRIP;
}
/* the play buttons' pages (AM_PG_KEYS, am.kxpage): knob i turned d detents
 *   ARP     K1 PATTERN  K2 RATE  K3 GATE  K4 OCTAVES  K5 LATCH  K6 BPM
 *   REPEAT  K1 RATE  K2 GATE  K3 BPM
 *   SCALE   K1 ROOT  K2 SCALE  K3 SNAP / MAP / MUTE  K4 TRANSPOSE  K5 KEY CURVE  K6 PAD CURVE  K7 CHANNEL
 *   CHORD   K1 TYPE  K2 FEEL  K3 INVERSION  K4 VOICING  K5 STRUM TIME */
static int32_t am_kx_step(int32_t v, int32_t d, int32_t lo, int32_t hi)
{
    v += d;
    return v < lo ? lo : v > hi ? hi : v;
}
static void am_vc_preset(uint8_t *vc, int32_t s)        /* a curve's preset stepped (to CUSTOM: from the curve shown) */
{
    uint8_t y[4];
    int32_t v = am_kx_step(vc[0], s, 0, AM_VC_N - 1);
    uint32_t j;
    if (v == AM_VC_CUSTOM && vc[0] != AM_VC_CUSTOM) {
        am_vc_points(vc, y);
        for (j = 0; j < 4u; j++)
            vc[2 + j] = y[j];
    }
    vc[0] = (uint8_t)v;
}
static void am_kx_turn(uint32_t i, int32_t d)
{
    am_kx_t x = am.kx;
    am_kb_t k = am.kb;
    int32_t s = d > 12 ? 12 : d < -12 ? -12 : d;    /* (one step per detent) */
    if (!d)
        return;
    switch (am.kxpage * 8u + i) {
    case AM_KXP_ARP * 8u + 0: x.arp = (uint8_t)am_kx_step(x.arp, s, 0, AM_AR_N - 1); break;
    case AM_KXP_ARP * 8u + 1: x.rate = (uint8_t)am_kx_step(x.rate, s, 0, AM_RT_N - 1); break;
    case AM_KXP_ARP * 8u + 2: x.gate = (uint8_t)am_kx_step(x.gate, 5 * s, 10, 100); break;
    case AM_KXP_ARP * 8u + 3: x.aoct = (uint8_t)am_kx_step(x.aoct, s, 1, 4); break;
    case AM_KXP_ARP * 8u + 4: x.latch = (uint8_t)(s > 0); break;
    case AM_KXP_ARP * 8u + 5:
    case AM_KXP_RPT * 8u + 2: x.bpm = (uint8_t)am_kx_step(x.bpm, am_accel(5, d), AM_KX_BPM_MIN, AM_KX_BPM_MAX); break;
    case AM_KXP_RPT * 8u + 0: x.rrate = (uint8_t)am_kx_step(x.rrate, s, 0, AM_RT_N - 1); break;
    case AM_KXP_RPT * 8u + 1: x.rgate = (uint8_t)am_kx_step(x.rgate, 5 * s, 10, 100); break;
    case AM_KXP_SCALE * 8u + 0: k.root = (uint8_t)(((int32_t)k.root + s + 120) % 12); break;
    case AM_KXP_SCALE * 8u + 1:
        k.scale = (uint8_t)am_kx_step(k.scale, s, 0, AM_SC_N - 1);
        if (k.scale != AM_SC_CHROM)
            x.lscale = k.scale;
        break;
    case AM_KXP_SCALE * 8u + 2: k.mode = (uint8_t)am_kx_step(k.mode, s, 0, AM_KBM_N - 1); break;
    case AM_KXP_SCALE * 8u + 3: k.trans = (int8_t)am_kx_step(k.trans, s, -24, 24); break;
    case AM_KXP_SCALE * 8u + 4: am_vc_preset(k.vc[0], s); break;
    case AM_KXP_SCALE * 8u + 5: am_vc_preset(k.vc[1], s); break;
    case AM_KXP_SCALE * 8u + 6: k.ch = (uint8_t)am_kx_step(k.ch, s, 0, 15); break;
    case AM_KXP_CHORD * 8u + 0: x.ctype = (uint8_t)am_kx_step(x.ctype, s, 0, AM_CT_N - 1); break;
    case AM_KXP_CHORD * 8u + 1: x.feel = (uint8_t)am_kx_step(x.feel, s, 0, AM_FL_N - 1); break;
    case AM_KXP_CHORD * 8u + 2: x.inv = (uint8_t)am_kx_step(x.inv, s, 0, 3); break;
    case AM_KXP_CHORD * 8u + 3: x.voicing = (uint8_t)am_kx_step(x.voicing, s, 0, AM_VO_N - 1); break;
    case AM_KXP_CHORD * 8u + 4: x.strum = (uint8_t)am_kx_step(x.strum, 5 * s, AM_KX_STRUM_MIN, AM_KX_STRUM_MAX); break;
    default: return;
    }
    if (memcmp(&k, &am.kb, sizeof k)) {
        if (k.ch != am.kb.ch)
            am_notes_off();                             /* (the notes held end on the channel they started on) */
        am.kb = k;
        am.dirty |= AM_D_HEAD | AM_D_CARDS | AM_D_STRIP;
    }
    if (memcmp(&x, &am.kx, sizeof x))
        am_kx_set(&x);
    am.khot_ms[i] = fm1_ms | 1u;
    am.dirty |= AM_D_CARDS;
    am_save_later(AM_SAVE_NAV_MS);
}
static void am_kx_toggle(uint32_t b)                    /* a play button tapped: its function on / off */
{
    am_kx_t x = am.kx;
    static const char *const N[4] = {"ARP", "NOTE REPEAT", "SCALE", "CHORD"};
    int on;
    if (b == AM_KXP_SCALE) {                            /* SCALE: CHROMATIC <-> the scale it had */
        if (am.kb.scale != AM_SC_CHROM) {
            x.lscale = am.kb.scale;
            am.kb.scale = AM_SC_CHROM;
        } else {
            am.kb.scale = x.lscale >= 1u && x.lscale < AM_SC_N ? x.lscale : AM_SC_MAJ;
        }
        on = am.kb.scale != AM_SC_CHROM;
    } else {
        x.on ^= (uint8_t)(b == AM_KXP_ARP ? AM_KXO_ARP : b == AM_KXP_RPT ? AM_KXO_RPT : AM_KXO_CHORD);
        on = (x.on & (b == AM_KXP_ARP ? AM_KXO_ARP : b == AM_KXP_RPT ? AM_KXO_RPT : AM_KXO_CHORD)) != 0u;
    }
    am_kx_set(&x);
    am_say(N[b], on ? "ON" : "OFF");
    am.dirty |= AM_D_ALL;
    am_save_later(AM_SAVE_NAV_MS);
}
static void am_kx_open(uint32_t b)                      /* a play button held: its page */
{
    if (am.page != AM_PG_KEYS) {
        if (am.page > AM_PG_FADERS)
            return;
        am.kxret = am.page;
    }
    am.kxpage = (uint8_t)b;
    am.gcurve = 0;
    am.wstrip_ms = 0;
    am.msg_ms = 0;
    if (am.page == AM_PG_KEYS)
        am.dirty |= AM_D_ALL;
    else
        am_page_to(AM_PG_KEYS);
}
static void am_kx_latch(void)                           /* ARP held: LATCH on / off */
{
    am_kx_t x = am.kx;
    x.latch ^= 1u;
    am_kx_set(&x);
    am_say(x.latch ? "ARP LATCH ON" : "ARP LATCH OFF", 0);
    am_save_later(AM_SAVE_NAV_MS);
}
/* the fader page shows no knobs: the footer names what a knob sent ("K1 CC20 = 64", "K2 CC21 +4", "K3 CW CC22 127") */
static void am_knob_say(uint32_t i, const char *what, uint32_t cc, const char *tail)
{
    char b[24], n[8];
    b[0] = 'K';
    b[1] = (char)('1' + i);
    b[2] = ' ';
    str_cpy(b + 3, what, sizeof b - 3);
    str_cpy(b + str_len(b), "CC", sizeof b - str_len(b));
    fmt_int(n, (int32_t)cc);
    str_cpy(b + str_len(b), n, sizeof b - str_len(b));
    am_say(b, tail);
}

static void am_title_of(uint32_t fader, uint32_t b, uint32_t i, char *out, uint32_t n)   /* the title, or "CC20" */
{
    const char *t = fader ? am.fname[b][i] : am.kname[b][i];
    uint32_t k;
    if (t[0]) {
        for (k = 0; k < AM_NAME_N && k + 1u < n && t[k]; k++)
            out[k] = t[k];
        out[k] = 0;
        return;
    }
    str_cpy(out, "CC", n);
    fmt_int(out + 2, fader ? am.fcc[b][i] : (int32_t)am_kcc_shown(b, i));
}
/* the keybed as letters: key 1 (lowest C) .. 26 A..Z, 27..36 0..9, 37 (top C) space */
static char am_key_char(uint32_t k)
{
    return k < 26u ? (char)('A' + k) : k < 36u ? (char)('0' + k - 26u) : ' ';
}

/* ---- the config page of one knob or fader: SEQ REC held + < > picks it, SEQ REC's release opens it ---- */
static uint32_t am_cf_rows(uint8_t *r)                  /* the rows of the mode being set */
{
    uint32_t n = 0;
    if (!am.cf_f) {
        r[n++] = AM_CR_MODE;
        if (am.cf_v[AM_CR_MODE] == AM_KM_CW) {
            r[n++] = AM_CR_CWCC;
            r[n++] = AM_CR_CWVAL;
            r[n++] = AM_CR_CCWCC;
            r[n++] = AM_CR_CCWVAL;
        } else {
            r[n++] = AM_CR_CC;
            if (am.cf_v[AM_CR_MODE] == AM_KM_REL)
                r[n++] = AM_CR_FMT;
            r[n++] = AM_CR_STEP;
        }
    } else {
        r[n++] = AM_CR_CC;                              /* (a fader: no modes) */
    }
    r[n++] = AM_CR_CH;                                  /* (stage 2q) its MIDI channel */
    r[n++] = AM_CR_TITLE;
    if (!am.cf_f)
        r[n++] = AM_CR_SHOW;                            /* (stage 2r) what its card shows */
    return n;                                           /* (8 at most: the 8 cards hold them) */
}
static uint32_t am_cf_kind(void)                        /* the row picked: what it sets */
{
    uint8_t r[8];
    uint32_t n = am_cf_rows(r);
    return r[am.cf_row < n ? am.cf_row : n - 1u];
}
static void am_cf_who(char *m, uint32_t n)              /* "K3", "F2" */
{
    str_cpy(m, am.cf_f ? "F1" : "K1", n);
    m[1] = (char)('1' + am.cf_i);
}
static void am_cf_open(uint32_t i)
{
    uint32_t b, k;
    const char *t;
    am.cf_f = (uint8_t)(am.page == AM_PG_FADERS);
    am.cf_i = (uint8_t)i;
    am.cf_b = (uint8_t)(b = am.cf_f ? am.fbank : am.kbank);
    am.cf_ret = am.page;
    am.cf_row = 0;
    memset(am.cf_v, 0, sizeof am.cf_v);
    if (am.cf_f) {
        am.cf_v[AM_CR_CC] = am.fcc[b][i];
        am.cf_v[AM_CR_CH] = am.fch[b][i];
        t = am.fname[b][i];
    } else {
        am.cf_v[AM_CR_MODE] = am.kmode[b][i];
        am.cf_v[AM_CR_CC] = am.kcc[b][i];
        am.cf_v[AM_CR_FMT] = am.kfmt[b][i];
        am.cf_v[AM_CR_STEP] = am.kfix[b][i];
        am.cf_v[AM_CR_CWCC] = am.cw_cc[b][i];
        am.cf_v[AM_CR_CWVAL] = am.cw_val[b][i];
        am.cf_v[AM_CR_CCWCC] = am.ccw_cc[b][i];
        am.cf_v[AM_CR_CCWVAL] = am.ccw_val[b][i];
        am.cf_v[AM_CR_CH] = am.kch[b][i];
        am.cf_v[AM_CR_SHOW] = am.kdisp[b][i];
        t = am.kname[b][i];
    }
    for (k = 0; k < AM_NAME_N && t[k]; k++)
        am.name_buf[k] = t[k];
    am.name_buf[k] = 0;
    am.name_len = (uint8_t)k;
    am.nsel = 0xFF;
    am_notes_off();                                     /* (the keys type here: nothing may keep sounding) */
    am.wstrip_ms = 0;
    am.msg_ms = 0;
    am_page_to(AM_PG_CONFIG);
}
/* SEQ REC: kept ("K3 SAVED"), saved 1 s later; GLOBE: dropped ("K3 NOT CHANGED"); back to the page it came from */
static void am_cf_close(int keep)
{
    uint32_t b = am.cf_b, i = am.cf_i, n = am.name_len, k;
    char m[24];
    am_cf_who(m, sizeof m);
    if (keep) {
        char *t = am.cf_f ? am.fname[b][i] : am.kname[b][i];
        while (n && am.name_buf[n - 1u] == ' ')
            n--;                                        /* (trailing spaces dropped) */
        for (k = 0; k < AM_NAME_N; k++)
            t[k] = k < n ? am.name_buf[k] : 0;
        if (am.cf_f) {
            am.fcc[b][i] = am.cf_v[AM_CR_CC];
            am.fch[b][i] = (uint8_t)(am.cf_v[AM_CR_CH] & 15u);
        } else {
            if (am.kmode[b][i] != am.cf_v[AM_CR_MODE])
                am.kpos[b][i] = 64;
            am.kmode[b][i] = am.cf_v[AM_CR_MODE];
            am.kcc[b][i] = am.cf_v[AM_CR_CC];
            am.kfmt[b][i] = am.cf_v[AM_CR_FMT];
            am.kfix[b][i] = am.cf_v[AM_CR_STEP];
            am.cw_cc[b][i] = am.cf_v[AM_CR_CWCC];
            am.cw_val[b][i] = am.cf_v[AM_CR_CWVAL];
            am.ccw_cc[b][i] = am.cf_v[AM_CR_CCWCC];
            am.ccw_val[b][i] = am.cf_v[AM_CR_CCWVAL];
            am.kch[b][i] = (uint8_t)(am.cf_v[AM_CR_CH] & 15u);
            am.kdisp[b][i] = (uint8_t)(am.cf_v[AM_CR_SHOW] == AM_KD_KNOB && am.kmode[b][i] != AM_KM_CW ? AM_KD_FULL
                                       : am.cf_v[AM_CR_SHOW] % AM_KD_N);   /* (KNOB: a CW / CCW knob's) */
        }
        am_say(m, "SAVED");
        am_save_later(AM_SAVE_LEARN_MS);
    } else {
        am_say(m, "NOT CHANGED");
    }
    am.globe_down = 0;
    am_page_to(am.cf_ret);
}
/* a character at the end of the title: refused past 8, or when it would not fit the card (small font, 53 px) */
static void am_name_insert(char c)
{
    char t[AM_NAME_N + 2];
    if (am.name_len >= AM_NAME_N)
        return;
    str_cpy(t, am.name_buf, sizeof t);
    t[am.name_len] = c;
    t[am.name_len + 1u] = 0;
    if (text_w(&AF_S, t) > AM_CARD_W - 4) {
        am_say("TITLE FULL", 0);
        return;
    }
    str_cpy(am.name_buf, t, sizeof am.name_buf);
    am.name_len++;
}
/* a knob turned on the config page: the row's value (lists: a step per event; numbers: accelerated, 0..127) */
static void am_cf_turn(uint32_t knob, int32_t det)
{
    uint32_t kind = am_cf_kind(), lim;
    int32_t v;
    if (!det || kind == AM_CR_TITLE)
        return;
    if (kind == AM_CR_MODE || kind == AM_CR_FMT || kind == AM_CR_STEP || kind == AM_CR_CH || kind == AM_CR_SHOW) {
        lim = kind == AM_CR_MODE ? AM_KM_N : kind == AM_CR_FMT ? AM_RF_N : kind == AM_CR_CH ? 16u
            : kind == AM_CR_SHOW ? (am.cf_v[AM_CR_MODE] == AM_KM_CW ? AM_KD_N : 2u) : 2u;   /* (KNOB: CW / CCW only) */
        if (am.cf_v[kind] >= lim)
            am.cf_v[kind] = 0;
        am.cf_v[kind] = (uint8_t)((am.cf_v[kind] + (det > 0 ? 1u : lim - 1u)) % lim);
    } else {
        v = (int32_t)am.cf_v[kind] + am_accel(knob, det);
        am.cf_v[kind] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
    }
    am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_HEAD;
}
/* the config page takes every key, pad, knob and button: no notes, no drums, no octave (faders, wheels go on) */
static int am_cf_event(const am_ev_t *e)
{
    uint32_t kind = am_cf_kind();
    if (e->kind == AM_EV_KEY) {
        if (e->val && e->id < AM_KEYS && kind == AM_CR_TITLE) {
            am_name_insert(am_key_char(e->id));
            am.dirty |= AM_D_CARDS;
        }
        return 1;
    }
    if (e->kind == AM_EV_PAD)
        return 1;
    if (e->kind == AM_EV_ENC) {
        am_cf_turn(e->id & 7u, e->val);
        return 1;
    }
    if (e->kind != AM_EV_BTN)
        return 0;
    if (!e->val)
        return 1;                                       /* (releases: nothing) */
    switch (e->id) {
    case AM_B_LEFT:
    case AM_B_RIGHT: {
        uint8_t r[8];
        uint32_t n = am_cf_rows(r);
        am.cf_row = (uint8_t)((am.cf_row + (e->id == AM_B_RIGHT ? 1u : n - 1u)) % n);
        am.dirty |= AM_D_STRIP | AM_D_FOOT;
        break;
    }
    case AM_B_OCT_DN:                                   /* the title: delete the last character */
        if (kind == AM_CR_TITLE && am.name_len)
            am.name_buf[--am.name_len] = 0;
        break;
    case AM_B_OCT_UP:                                   /* .. clear */
        if (kind == AM_CR_TITLE) {
            am.name_buf[0] = 0;
            am.name_len = 0;
        }
        break;
    case AM_B_SEQ_REC:
        am_cf_close(1);
        return 1;
    case AM_B_GLOBE:
        am_cf_close(0);
        return 1;
    default:
        break;                                          /* (PARA, the bank buttons: nothing here) */
    }
    am.dirty |= AM_D_CARDS;
    return 1;
}
/* the strip under the config page: what the row's value does (TITLE: the keybed's letters, am_ui.c) */
static void am_cf_hint(char *t, uint32_t n)
{
    uint32_t kind = am_cf_kind(), x = am.cf_v[kind];
    switch (kind) {
    case AM_CR_MODE:
        str_cpy(t, x == AM_KM_ABS ? "ABSOLUTE: SENDS THE VALUE 0..127"
                   : x == AM_KM_REL ? "RELATIVE: SENDS STEPS (+/-)" : "CW / CCW: ONE CC + VALUE EACH WAY", n);
        break;
    case AM_CR_FMT:
        str_cpy(t, x == AM_RF_SB ? "SIGNED BIT: CW 1..63  CCW 65..127"
                   : x == AM_RF_BIN ? "BIN OFFSET: CW 65..127  CCW 63..1" : "2'S COMP: CW 1..63  CCW 127..65", n);
        break;
    case AM_CR_STEP:
        str_cpy(t, x ? "FIXED: ONE STEP PER DETENT" : "DYNAMIC: FAST TURN, BIGGER STEPS", n);
        break;
    case AM_CR_CC:
        str_cpy(t, "TURN A KNOB: THE CC NUMBER", n);
        break;
    case AM_CR_CH:
        str_cpy(t, "THE MIDI CHANNEL IT SENDS ON", n);
        break;
    case AM_CR_SHOW:
        str_cpy(t, x == AM_KD_TITLE ? "TITLE: ONLY ITS TITLE ON THE CARD"
                   : x == AM_KD_KNOB ? "KNOB: ONE KNOB, NOT CW / CCW LINES" : "FULL: THE WHOLE CARD", n);
        break;
    default:                                            /* "CW CC40 = 127   CCW CC42 = 0" */
        str_cpy(t, "CW CC", n);
        fmt_int(t + str_len(t), am.cf_v[AM_CR_CWCC]);
        str_cpy(t + str_len(t), " = ", n - str_len(t));
        fmt_int(t + str_len(t), am.cf_v[AM_CR_CWVAL]);
        str_cpy(t + str_len(t), "    CCW CC", n - str_len(t));
        fmt_int(t + str_len(t), am.cf_v[AM_CR_CCWCC]);
        str_cpy(t + str_len(t), " = ", n - str_len(t));
        fmt_int(t + str_len(t), am.cf_v[AM_CR_CCWVAL]);
        break;
    }
}

/* MIDI CTRL's own controls (the pages, banks, program, learn, knobs, faders, pads, pedal); 1 = taken */
static int am_ctrl_event(const am_ev_t *e)
{
    if (am.page == AM_PG_CONFIG && am_cf_event(e))
        return 1;
    if (am_pp_event(e))                                 /* (stage 2p) PATCH, the PATCH pages' pads, knobs, < > */
        return 1;
    if (e->kind == AM_EV_BTN) {
        if (e->id == AM_B_GLOBE) {                      /* tapped (no KNOB BANK while held): the global page (not
                                                         * from the pad page) */
            if (e->val) {
                am.globe_down = 1;
                am.globe_used = 0;
            } else if (am.globe_down) {
                am.globe_down = 0;
                if (!am.globe_used && !am.learn && am.page != AM_PG_PADS)
                    am_globe_tap();
            }
            return 1;
        }
        if (e->id >= AM_B_ARP && e->id <= AM_B_CHORD) {  /* ARP, NOTE REPEAT, SCALE, CHORD: tapped on / off; held
                                                         * 500 ms its page (am_pers_poll); tapped on its page: back */
            uint32_t b = e->id - AM_B_ARP, m = 1u << b;
            if (e->val) {
                am.kxb_dn |= (uint8_t)m;
                am.kxb_used &= (uint8_t)~m;
                am.kxb_ms[b] = fm1_ms;
            } else if (am.kxb_dn & m) {
                am.kxb_dn &= (uint8_t)~m;
                if (!(am.kxb_used & m) && !am.learn && (am.page <= AM_PG_FADERS || am.page == AM_PG_KEYS)) {
                    if (am.page == AM_PG_KEYS && am.kxpage == b)
                        am_page_to(am.kxret);
                    else
                        am_kx_toggle(b);
                }
            }
            return 1;
        }
        if (am.page == AM_PG_KEYS) {                    /* the play pages: SCALE's SEQ REC the curve view (< > keys /
                                                         * pads) */
            if (e->id == AM_B_SEQ_REC && e->val && am.kxpage == AM_KXP_SCALE) {
                am.gcurve = am.gcurve ? 0u : 1u;
                am.dirty |= AM_D_ALL;
                return 1;
            }
            if ((e->id == AM_B_LEFT || e->id == AM_B_RIGHT) && e->val && am.gcurve) {
                am.gcurve = am.gcurve == 1u ? 2u : 1u;
                am.dirty |= AM_D_ALL;
                return 1;
            }
            if ((e->id == AM_B_KNOB_BANK || e->id == AM_B_FADER_BANK) && e->val) {
                am_page_to(e->id == AM_B_KNOB_BANK ? AM_PG_KNOBS : AM_PG_FADERS);
                return 1;
            }
            if (e->id == AM_B_SEQ_REC || e->id == AM_B_LEFT || e->id == AM_B_RIGHT || e->id == AM_B_KNOB_BANK ||
                e->id == AM_B_FADER_BANK || e->id == AM_B_PARA || e->id == AM_B_FX)
                return 1;                               /* (releases; no learn, Mouse Mode or FX from here) */
            return 0;
        }
        if (am.page == AM_PG_FX) {                      /* the FX pages: FX tapped leaves, held: assign */
            if (e->id == AM_B_FX) {
                if (e->val) {
                    am.fx_dn = 1;
                    am.fx_used = 0;
                    am.fx_ms = fm1_ms;
                    amm.fx_saved = 0;
                } else if (am.fx_dn) {
                    am.fx_dn = 0;
                    amm.fx_saved = 0;
                    if (!am.fx_used && fm1_ms - am.fx_ms < AM_PARA_HOLD_MS)
                        am_page_to(am.fxret);
                }
                am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_FOOT;
                return 1;
            }
            if (e->id == AM_B_LEFT || e->id == AM_B_RIGHT) {   /* FX held: the picked slot's behaviour */
                if (e->val && am.fx_dn) {
                    am_fx_beh_step(e->id == AM_B_RIGHT ? 1 : -1);
                    am.fx_used = 1;
                    am.dirty |= AM_D_CARDS | AM_D_STRIP;
                }
                return 1;
            }
            if (e->id == AM_B_KNOB_BANK || e->id == AM_B_FADER_BANK || e->id == AM_B_PARA) {
                if (e->val)
                    am_page_to(e->id == AM_B_KNOB_BANK ? AM_PG_KNOBS : e->id == AM_B_FADER_BANK ? AM_PG_FADERS : am.kmret);
                return 1;                               /* (PARA: the knob side; PATCH: am_pp_event) */
            }
            if (e->id == AM_B_SEQ_REC)
                return 1;                               /* (FX held + SEQ REC held + a knob: clear; no learn here) */
        } else if (e->id == AM_B_FX) {                  /* FX: the FX pages (from the knobs, faders, Mouse, PATCH) */
            if (e->val && (am.page <= AM_PG_FADERS || am.page == AM_PG_MOUSE || am.page == AM_PG_PATCH) && !am.learn) {
                am.fxret = am.page;
                am.fx_dn = 0;                           /* (this press opens; its release does nothing) */
                am.wstrip_ms = 0;
                am.msg_ms = 0;
                am_page_to(AM_PG_FX);
            }
            return 1;
        }
        if (am.page == AM_PG_PADS) {                    /* the pad page (PARA held): < > pick; PARA let go: back */
            if (e->id == AM_B_PARA && !e->val) {
                am.para_dn = 0;
                am_page_to(AM_PG_MOUSE);
            } else if ((e->id == AM_B_LEFT || e->id == AM_B_RIGHT) && e->val) {
                am.psel = (uint8_t)((am.psel + (e->id == AM_B_RIGHT ? 1u : 15u)) % 16u);
                am.pclr_ms = 0;
                am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_PADS;
            }
            return 1;
        }
        if (am.page == AM_PG_MOUSE && e->id == AM_B_PARA) {   /* PARA: a tap leaves Mouse Mode, held: the pad page */
            if (e->val) {
                am.para_dn = 1;
                am.para_ms = fm1_ms;
            } else if (am.para_dn) {
                am.para_dn = 0;
                am_page_to(am.mret);
            }
            return 1;
        }
        if (am.page == AM_PG_MOUSE) {                   /* Mouse Mode: KNOB / FADER BANK to that page */
            if (e->id == AM_B_KNOB_BANK || e->id == AM_B_FADER_BANK) {
                if (e->val)
                    am_page_to(e->id == AM_B_KNOB_BANK ? AM_PG_KNOBS : AM_PG_FADERS);
                return 1;
            }
            if (e->id == AM_B_SEQ_REC)
                return 1;                               /* (no learn here) */
        } else if (e->id == AM_B_PARA) {               /* (PARA: Mouse Mode only, never "LATER STAGE") */
            if (e->val && am.page <= AM_PG_FADERS && !am.learn) {   /* PARA: Mouse Mode (the keys still play) */
                am.mret = am.page;
                am.wstrip_ms = 0;
                am.msg_ms = 0;
                am_page_to(AM_PG_MOUSE);
            } else if (e->val && am.page == AM_PG_PATCH) {   /* the PATCH pages: back to the knob side last shown */
                am_page_to(am.kmret);
            }
            return 1;
        }
        if (am.page == AM_PG_GLOBAL) {                  /* the global page: its own buttons */
            if (e->id == AM_B_SEQ_REC && e->val) {      /* a curve row: its curve view opens / closes */
                uint8_t r[AM_GROWS_MAX];
                uint32_t n = am_grows(r), k = r[am.grow < n ? am.grow : n - 1u] >> 2;
                if (am.gcurve)
                    am.gcurve = 0;
                else if (k == AM_GR_KCURVE || k == AM_GR_PCURVE)
                    am.gcurve = (uint8_t)(k == AM_GR_PCURVE ? 2u : 1u);
                am.dirty |= AM_D_BODY | AM_D_CARDS | AM_D_STRIP | AM_D_FOOT;
                return 1;
            }
            if ((e->id == AM_B_LEFT || e->id == AM_B_RIGHT) && am.gcurve)
                return 1;                               /* (the curve view: the rows stay) */
            if ((e->id == AM_B_LEFT || e->id == AM_B_RIGHT) && e->val) {
                int32_t g = (int32_t)am.grow + (e->id == AM_B_RIGHT ? 1 : -1);
                am.grow = (uint8_t)(g < 0 ? 0 : g);
                am_grow_fix();
                am.dirty |= AM_D_CARDS | AM_D_STRIP;
                return 1;
            }
            if ((e->id == AM_B_KNOB_BANK || e->id == AM_B_FADER_BANK) && e->val) {
                am_page_to(e->id == AM_B_KNOB_BANK ? AM_PG_KNOBS : AM_PG_FADERS);   /* closed (the bank stays) */
                return 1;
            }
            if (e->id == AM_B_SEQ_REC || e->id == AM_B_LEFT || e->id == AM_B_RIGHT || e->id == AM_B_KNOB_BANK ||
                e->id == AM_B_FADER_BANK)
                return 1;                               /* (releases; no learn here) */
            return 0;
        }
        if (e->id == AM_B_SEQ_REC) {
            if (e->val && !am.learn) {
                am.learn = 1;
                am.learn_k = 0;
                am.learn_f = 0;
                am.fstrip_ms = 0;
                am.prog_ms = 0;
                am.msg_ms = 0;                          /* (the footer: the learn line at once) */
                am.nsel = 0xFF;
                am.wstrip_ms = 0;
                am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_FOOT | AM_D_BODY;
            } else if (!e->val) {
                uint8_t sel = am.nsel;
                am_learn_end();
                am.nsel = 0xFF;
                if (sel != 0xFFu)                       /* (an arrow while held: that control's config page) */
                    am_cf_open(sel);
            }
            return 1;
        }
        if (e->id == AM_B_KNOB_BANK || e->id == AM_B_FADER_BANK) {
            if (e->val && !am.learn) {
                if (e->id == AM_B_KNOB_BANK) {
                    if (am.page == AM_PG_KNOBS)
                        am.kbank = (uint8_t)((am.kbank + 1u) % AM_KBANKS);
                    am.page = AM_PG_KNOBS;
                } else {
                    if (am.page == AM_PG_FADERS) {
                        am.fbank = (uint8_t)((am.fbank + 1u) % AM_FBANKS);
                        am_fpick_bank();
                    }
                    am.page = AM_PG_FADERS;
                }
                am.kmret = am.page;                     /* (PARA from PATCH / FX comes back here) */
                am.fstrip_ms = 0;
                am.dirty |= AM_D_HEAD | AM_D_BODY | AM_D_CARDS | AM_D_STRIP | AM_D_FOOT;
                am_save_later(AM_SAVE_NAV_MS);
            }
            return 1;
        }
        if (e->id == AM_B_LEFT || e->id == AM_B_RIGHT) {
            if (e->val && am.learn) {                   /* SEQ REC + < >: the control whose title to edit */
                uint32_t n = am.page == AM_PG_FADERS ? 4u : 8u;
                if (am.nsel == 0xFFu)
                    am.nsel = 0;
                else
                    am.nsel = (uint8_t)((am.nsel + n + (e->id == AM_B_RIGHT ? 1u : n - 1u)) % n);
                am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_FOOT;
            } else if (e->val) {
                int32_t p = (int32_t)am.prog + (e->id == AM_B_RIGHT ? 1 : -1);
                am.prog = (uint8_t)(p < 0 ? 0 : p > 127 ? 127 : p);
                am_tx(am_midi_proto(), AM_M_PC, 0, am.prog, 0, 0);
                am.prog_ms = fm1_ms | 1u;
                am.fstrip_ms = 0;
                am.dirty |= AM_D_STRIP | AM_D_FOOT;
                am_save_later(AM_SAVE_NAV_MS);
            }
            return 1;
        }
        return 0;
    }
    if (e->kind == AM_EV_ENC && e->id < 8u) {
        uint32_t b = am.kbank, i = e->id, m = am.kmode[b][e->id & 7u];
        int32_t d, v;
        if (am.page == AM_PG_GLOBAL) {
            if (am.gcurve)
                am_curve_turn(i, e->val);
            else
                am_glob_turn(e->val);
            return 1;
        }
        if (am.page == AM_PG_KEYS) {                    /* the KEYS page: its row's settings; the curve view: the key
                                                         * curve's points */
            if (am.gcurve) {
                am_curve_turn(i, e->val);
                am.gchanged = 0;
                am_save_later(AM_SAVE_NAV_MS);
            } else {
                am_kx_turn(i, e->val);
            }
            return 1;
        }
        if (am.page == AM_PG_FX) {                      /* the FX pages: play the slot; FX held: save / clear it */
            if (am.fx_dn) {
                am_fx_assign(i, am_btn_held(AM_B_SEQ_REC));
                am.fx_used = 1;
            } else {
                am_fx_play(i, e->val);
            }
            am.khot_ms[i] = fm1_ms | 1u;
            am.dirty |= AM_D_CARDS | AM_D_STRIP;
            return 1;
        }
        if (am.page == AM_PG_PADS) {                    /* the pad page: K1 action, K2 CLEAR (turned twice), K3 MODE */
            if (i == 0u) {
                am_mouse_pad_action(am.psel, e->val);
                am.pclr_ms = 0;
            } else if (i == 1u) {
                if (!am_mouse_pad_set(am.psel))
                    am_mouse_say("NOT SET", am.psel + 1u);
                else if (am.pclr_ms && fm1_ms - am.pclr_ms < 2000u) {
                    am.pclr_ms = 0;
                    am_mouse_pad_clear(am.psel);
                } else
                    am.pclr_ms = fm1_ms | 1u;           /* (the strip asks: turn K2 again) */
            } else if (i == 2u) {
                am_mouse_pad_mode(am.psel);             /* ABSOLUTE <-> WINDOW (one step per event) */
                am.pclr_ms = 0;
            }
            am.dirty |= AM_D_CARDS | AM_D_STRIP;
            return 1;
        }
        if (am.page == AM_PG_MOUSE) {                   /* Mouse Mode: drag, snap, move, scroll (am_mouse.c) */
            if (am_mouse_turn(i, e->val)) {
                am.khot_ms[i] = fm1_ms | 1u;
                am.dirty |= AM_D_CARDS | AM_D_STRIP;
            }
            return 1;
        }
        if (am.page == AM_PG_KNOBS && !am.learn)
            am_mouse_sel_up(3, b * 8u + i);             /* (the helper's editor: this knob) */
        /* the step: CW / CCW one per detent; FIXED one per detent; DYNAMIC accelerated (learn: always) */
        d = m == AM_KM_CW || (am.kfix[b][i] && !am.learn) ? e->val : am_accel(i, e->val);
        if (am.learn) {
            if (am.page != AM_PG_KNOBS)
                return 1;                               /* (learn on the fader page: the faders only) */
            if (m == AM_KM_CW) {                        /* CW / CCW: both CC#s together, the values kept */
                v = (int32_t)am.cw_cc[b][i] + am_accel(i, e->val);
                am.cw_cc[b][i] = am.ccw_cc[b][i] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
            } else {
                v = (int32_t)am.kcc[b][i] + d;
                am.kcc[b][i] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
            }
            am.learn_k |= (uint8_t)(1u << i);
            am.learn_last = (uint8_t)i;
            am.dirty |= AM_D_CARDS;
            return 1;
        }
        if (m == AM_KM_REL) {                           /* RELATIVE: the step itself, in the bank's format */
            char t[8];
            int32_t s = d > 63 ? 63 : d < -63 ? -63 : d;
            if (!s)
                return 1;
            am_txc = am_src_cbl(AM_SRC_KNOBS);
            am_tx(am_midi_proto(), AM_M_CC, am.kch[b][i], am.kcc[b][i], am_rel_val(am.kfmt[b][i], s), 0);
            am.kstep[i] = (int8_t)s;
            am.khot_ms[i] = fm1_ms | 1u;
            am.kpos[b][i] = (uint8_t)((am.kpos[b][i] + (uint32_t)s) & 127u);
            am.dirty |= AM_D_CARDS;
            if (am.page != AM_PG_KNOBS) {
                t[0] = s > 0 ? '+' : '-';
                fmt_int(t + 1, s > 0 ? s : -s);
                am_knob_say(i, "", am.kcc[b][i], t);
            }
            return 1;
        }
        if (m == AM_KM_CW) {                            /* CW / CCW: one message per detent, that side's CC# + value */
            int32_t k, c = d < 0 ? -d : d;
            uint32_t cc = d > 0 ? am.cw_cc[b][i] : am.ccw_cc[b][i], val = d > 0 ? am.cw_val[b][i] : am.ccw_val[b][i];
            if (!c)
                return 1;
            for (k = 0; k < (c > 64 ? 64 : c); k++) {   /* (SMB's flood guard: 64 a read) */
                am_txc = am_src_cbl(AM_SRC_KNOBS);
                am_tx(am_midi_proto(), AM_M_CC, am.kch[b][i], cc, val, 0);
            }
            am.kstep[i] = (int8_t)(d > 0 ? 1 : -1);
            am.khot_ms[i] = fm1_ms | 1u;
            am.kpos[b][i] = (uint8_t)((am.kpos[b][i] + (uint32_t)d) & 127u);
            am.dirty |= AM_D_CARDS;
            if (am.page != AM_PG_KNOBS) {
                char t[8];
                fmt_int(t, (int32_t)val);
                am_knob_say(i, d > 0 ? "CW " : "CCW ", cc, t);
            }
            return 1;
        }
        v = (int32_t)am.cc[am.kbank][e->id] + d;
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        if (v != am.cc[am.kbank][e->id]) {
            am.cc[am.kbank][e->id] = (uint8_t)v;
            am_txc = am_src_cbl(AM_SRC_KNOBS);
            am_tx(am_midi_proto(), AM_M_CC, am.kch[am.kbank][e->id], am.kcc[am.kbank][e->id], (uint32_t)v, 0);
            am.dirty |= AM_D_CARDS;
            if (am.page != AM_PG_KNOBS) {               /* (the fader page shows no knobs: the footer says it) */
                char b[24], n[8];
                b[0] = 'K';
                b[1] = (char)('1' + e->id);
                str_cpy(b + 2, " CC", sizeof b - 2);
                fmt_int(n, am.kcc[am.kbank][e->id]);
                str_cpy(b + str_len(b), n, sizeof b - str_len(b));
                str_cpy(b + str_len(b), " =", sizeof b - str_len(b));
                am_say_num(b, v);
            }
        }
        return 1;
    }
    if (e->kind == AM_EV_FADER && e->id < 4u) {
        uint32_t i = e->id, b = am.fbank, pos = (uint32_t)(e->val < 0 ? 0 : e->val > 127 ? 127 : e->val);
        uint32_t prev = am.fphys[i], t = am.fv[b][i];
        /* the jitter filter (the strip's flicker): a fader at rest wobbles 1 step on the ADC; each wobble re-showed
         * the horizontal strip over the keyboard, moved its highlight to that fader and its pick-up mark, and sent
         * a CC. A 1-step change counts only while the fader moves (a move accepted in the last AM_FJIT_MS) or at
         * an end (0 / 127); a change of 2 or more always. */
        if (prev != 0xFFu) {
            uint32_t d = pos > prev ? pos - prev : prev - pos;
            if (!d || (d == 1u && fm1_ms - am.fmove_ms[i] >= AM_FJIT_MS && pos != 0u && pos != 127u))
                return 1;
        }
        am.fmove_ms[i] = fm1_ms;
        am.fphys[i] = (uint8_t)pos;
        if ((am.page == AM_PG_MOUSE || am.page == AM_PG_PADS) && i >= 2u && !am.learn) {
            /* Mouse Mode: fader 3 the Windows input volume, fader 4 the output (am_mouse.c), no CC; the CC fader
             * takes over again when back */
            am.fpick &= (uint8_t)~(1u << i);
            if (!amm.vshow)
                am.dirty |= AM_D_BODY;                  /* (the volume view: the whole screen) */
            am_mouse_fader(i, pos, prev);
            am.dirty |= AM_D_CARDS;
            return 1;
        }
        if (am.learn) {
            am.fcc[b][i] = (uint8_t)pos;
            am.fv[b][i] = (uint8_t)pos;                 /* (after learn the fader sends at once) */
            am.fpick |= (uint8_t)(1u << i);
            am.learn_f |= (uint8_t)(1u << i);
            am.learn_last = (uint8_t)(8u + i);
            am.dirty |= AM_D_STRIP | AM_D_CARDS;
            return 1;
        }
        if (!((am.fpick >> i) & 1u)) {                  /* soft takeover: the stored value reached or crossed */
            uint32_t d = pos > t ? pos - t : t - pos;
            if (t == 0xFFu || d <= 1u || (prev != 0xFFu && ((prev <= t && pos >= t) || (prev >= t && pos <= t))))
                am.fpick |= (uint8_t)(1u << i);
        }
        if ((am.fpick >> i) & 1u) {
            am.fv[b][i] = (uint8_t)pos;
            am_txc = am_src_cbl(AM_SRC_FADERS);
            am_tx(am_midi_proto(), AM_M_CC, am.fch[b][i], am.fcc[b][i], pos, 0);
        }
        if (am.page <= AM_PG_FADERS)
            am_mouse_sel_up(4, b * 4u + i);             /* (the helper's editor: this fader) */
        if (am.page == AM_PG_KNOBS) {
            am.fstrip_ms = fm1_ms | 1u;
            am.fstrip_last = (uint8_t)i;
            am.prog_ms = 0;
            am.wstrip_ms = 0;
            am.dirty |= AM_D_STRIP;
        } else if (am.page == AM_PG_FADERS) {
            am.dirty |= AM_D_CARDS;
        }
        return 1;
    }
    if ((e->kind == AM_EV_BEND || e->kind == AM_EV_MODW) && (am.page < AM_PG_GLOBAL || am.page == AM_PG_MOUSE || am.page == AM_PG_FX || am.page == AM_PG_KEYS ||
         am.page == AM_PG_PATCH) && !am.learn) {
        /* the wheels: sent as before (pitch bend, CC 1 on channel 1), and shown in the strip (both pages) */
        if (e->kind == AM_EV_BEND) {
            am.bend = (int16_t)e->val;
            am_txc = am_src_cbl(AM_SRC_BEND);
            am_tx(am_midi_proto(), AM_M_BEND, am.sch[AM_SCH_BEND] & 15u, 0, 0, e->val);
        } else {
            am.modw = (uint8_t)e->val;
            am_txc = am_src_cbl(AM_SRC_MODW);
            am_tx(am_midi_proto(), AM_M_CC, am.sch[AM_SCH_MODW] & 15u, 1, (uint32_t)e->val, 0);
        }
        am.wlast = (uint8_t)(e->kind == AM_EV_MODW);
        am.wstrip_ms = fm1_ms | 1u;
        am.fstrip_ms = 0;
        am.prog_ms = 0;
        am.dirty |= AM_D_STRIP;
        return 1;
    }
    if (e->kind == AM_EV_PAD && e->id < 16u && am.page == AM_PG_FX) {
        if (e->val > 0 && e->id != amm.fx_page) {     /* the FX pages: a pad picks the page (no notes) */
            am_fx_end();
            amm.fx_page = (uint8_t)e->id;
            am_mouse_sel_up(2, e->id);
            amm.changed = 1;
            am.dirty |= AM_D_HEAD | AM_D_CARDS | AM_D_STRIP | AM_D_PADS;
        }
        return 1;
    }
    if (e->kind == AM_EV_PAD && e->id < 16u && (am.page == AM_PG_MOUSE || am.page == AM_PG_PADS)) {
        if (e->val > 0) {                               /* Mouse Mode: no notes; the pointer pads */
            if (am.page == AM_PG_PADS) {
                am.psel = (uint8_t)e->id;               /* PARA held + a pad: its position saved */
                am.pclr_ms = 0;
                am_mouse_pad_save(e->id);
                am_mouse_sel_up(1, e->id);
            } else {
                am_mouse_pad_go(e->id);
                am_mouse_sel_up(1, e->id);
            }
            am.dirty |= AM_D_CARDS | AM_D_STRIP | AM_D_PADS;
        }
        return 1;
    }
    if (e->kind == AM_EV_PAD && e->id < 16u && AM_KX_CHORD()) {
        /* CHORD: the pads set the chord, latched: lower 9-16 its type MAJ MIN DIM AUG SUS2 SUS4 7 MAJ7 (the latched one
         * again: DIATONIC; MIN held 400 ms: MIN7), upper 1-8 its feel BLOCK STRUM UP / DOWN UP SLOW UP/DN ALT HARP
         * HUMANIZE LIGHT / HEAVY. No notes */
        am_kx_t x = am.kx;
        uint32_t p = e->id;
        if (e->val > 0) {
            am.pads_held |= (uint16_t)(1u << p);
            if (p < 8u) {
                x.feel = (uint8_t)p;
            } else if (p == 9u) {
                am.ct_dn = 1;                           /* (MIN: on its release, or MIN7 held) */
                am.ct_ms = fm1_ms;
            } else {
                uint32_t t = AM_CT_MAJ + (p - 8u);
                x.ctype = (uint8_t)(x.ctype == t ? AM_CT_DIA : t);
            }
        } else {
            am.pads_held &= (uint16_t)~(1u << p);
            if (p == 9u && am.ct_dn == 1u)
                x.ctype = (uint8_t)(x.ctype == AM_CT_MIN || x.ctype == AM_CT_MIN7 ? AM_CT_DIA : AM_CT_MIN);
            if (p == 9u)
                am.ct_dn = 0;
        }
        if (memcmp(&x, &am.kx, sizeof x)) {
            am_kx_set(&x);
            am_say(p < 8u ? AM_FL_NAME[x.feel] : AM_CT_NAME[x.ctype], 0);
            am_save_later(AM_SAVE_NAV_MS);
        }
        am.dirty |= AM_D_PADS;
        return 1;
    }
    if (e->kind == AM_EV_PAD && e->id < 16u) {
        uint32_t p = e->id, n = p >= 8u ? 36u + (p - 8u) : 44u + p;   /* GM drums: bottom row 36.., top row 44.. */
        if (e->val > 0) {
            uint32_t vel = am_vc_eval(am.kb.vc[1], (uint32_t)e->val);   /* (the pad curve) */
            am_vel_seen((uint32_t)e->val, vel, 1);
            if (am.pad_note[p] && !((am.prpt_off >> p) & 1u)) {
                am_txc = AM_PAD_CBL();
                am_tx(am_midi_proto(), AM_M_NOTE_OFF, AM_PAD_CH(), am.pad_note[p] - 1u, 0, 0);
            }
            am.prpt_off &= (uint16_t)~(1u << p);
            am.pad_vel[p] = (uint8_t)vel;
            am.pad_note[p] = (uint8_t)(n + 1u);
            am_txc = AM_PAD_CBL();
            am_tx(am_midi_proto(), AM_M_NOTE_ON, AM_PAD_CH(), n, vel, 0);
            am.pads_held |= (uint16_t)(1u << p);
        } else {
            if (am.pad_note[p] && !((am.prpt_off >> p) & 1u)) {
                am_txc = AM_PAD_CBL();
                am_tx(am_midi_proto(), AM_M_NOTE_OFF, AM_PAD_CH(), am.pad_note[p] - 1u, 0, 0);
            }
            am.prpt_off &= (uint16_t)~(1u << p);
            am.pad_note[p] = 0;
            am.pads_held &= (uint16_t)~(1u << p);
        }
        am.dirty |= AM_D_PADS;
        return 1;
    }
    return 0;
}

/* one physical event */
/* ---- DAW MODE (stage 2n, Arbi's layout): the controls as a Mackie Control / HUI surface on ARBI MACKIE
 * (am_proto_mcu.c). The DAW is authoritative: what it sends back overwrites what the SMK shows.
 *   KNOB BANK         the next page: 1 FADERS, 2 V-POTS, 3 NAVIGATION
 *   OCTAVE- / +       BANK < >                      < >           the previous / next track selected
 *   SEQ REC           RECORD                        SEQ PLAY      PLAY, or STOP while the DAW's PLAY LED is lit
 *   PATCH             RETURN TO ZERO                PARA / FX     REWIND / FAST FWD
 *   SEQ STOP, SCALE CYCLE, CHORD MARKER, BT UNDO, ARP SAVE, NOTE REPEAT CLICK; GLOBE + FADER BANK: MCU <-> HUI
 *   F1 the selected track's fader, F4 MASTER (MCU fader 9), F2 / F3 the selected track's sends (not yet: proposed);
 *   picked up against the DAW's value (no motors)
 *   page 1 FADERS     K1..K8 track faders 1-8 (relative: touch at the first detent, released 300 ms after the last);
 *                     upper pads MUTE 1-8, lower SOLO 1-8 (held 400 ms: REC ARM)
 *   page 2 V-POTS     K1..K8 V-Pots; upper pads SELECT 1-8 (held: V-POT PUSH), lower V-Pot ASSIGN TRACK SEND PAN EQ
 *                     PLUG-IN INSTRUMENT, FLIP, GLOBAL (HUI: INPUT, SEND A, PAN, SEND B, SEND C, OUTPUT, SEND D, E)
 *   page 3 NAVIGATION K1 JOG (accelerated), K2 ZOOM < >, K3 ZOOM up / down, K4 TRACK, K5 MARKER < >, K6 NUDGE < >,
 *                     K7 BANK, K8 CHANNEL; upper pads ZOOM SCRUB MARKER CYCLE CLICK DROP REPLACE SAVE, lower F1-F8
 * The keybed, the wheels, the pedal play MIDI on ARBI KEYS (am_map.c AM_MAP_MCU). A pad with a long press acts on its
 * release when let go before 400 ms. */
enum { AM_MKP_FADERS, AM_MKP_VPOTS, AM_MKP_NAV, AM_MKP_N };
#define AM_MK_LONG_MS 400u
#define AM_MK_KNOB_TOUCH_MS 300u
#define AM_MK_SEND_IDLE_MS 500u                         /* F2 / F3: the V-Pot assign put back this long after a move */
static const char *const AM_MKP_NAME[AM_MKP_N] = {"PAGE 1: FADERS", "PAGE 2: V-POTS", "PAGE 3: NAVIGATION"};
static const uint8_t AM_MK_BTN_FN[AM_NBTN] = {          /* a button's plain function (0xFF: its own handling) */
    0xFF, 0xFF, 0xFF, 0xFF, AM_MKF_BANK_L, AM_MKF_BANK_R, AM_MKF_SAVE, AM_MKF_CLICK, AM_MKF_CYCLE, AM_MKF_MARKER,
    0xFF, AM_MKF_UNDO, 0xFF, AM_MKF_REW, AM_MKF_FF, AM_MKF_STOP, 0xFF, AM_MKF_REC};
static const uint8_t AM_MK_BTN_LED[AM_NBTN] = {         /* the DAW LED a button's LED shows */
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, AM_MKF_SAVE, AM_MKF_CLICK, AM_MKF_CYCLE, AM_MKF_MARKER,
    0xFF, AM_MKF_UNDO, AM_MKF_RTZ, AM_MKF_REW, AM_MKF_FF, AM_MKF_STOP, AM_MKF_PLAY, AM_MKF_REC};
static const uint8_t AM_MK_NAV_PAD[16] = {
    AM_MKF_ZOOM, AM_MKF_SCRUB, AM_MKF_MARKER, AM_MKF_CYCLE, AM_MKF_CLICK, AM_MKF_DROP, AM_MKF_REPLACE, AM_MKF_SAVE,
    AM_MKF_F1, AM_MKF_F1 + 1, AM_MKF_F1 + 2, AM_MKF_F1 + 3, AM_MKF_F1 + 4, AM_MKF_F1 + 5, AM_MKF_F1 + 6, AM_MKF_F1 + 7};
static const uint8_t AM_MK_ASSIGN_PAD[8] = {AM_MKF_A_TRACK, AM_MKF_A_SEND, AM_MKF_A_PAN, AM_MKF_A_EQ, AM_MKF_A_PLUG,
                                            AM_MKF_A_INST, AM_MKF_FLIP, AM_MKF_GLOBAL};
/* a pad on a page: what its LED shows. kind: 0 a strip button (*k AM_MKS_*), 1 a function (*k AM_MKF_*) */
static uint32_t am_mk_pad_led(uint32_t pg, uint32_t p, uint32_t *k)
{
    if (pg == AM_MKP_FADERS) {
        *k = p < 8u ? AM_MKS_MUTE : AM_MKS_SOLO;
        return 0;
    }
    if (pg == AM_MKP_VPOTS && p < 8u) {
        *k = AM_MKS_SEL;
        return 0;
    }
    *k = pg == AM_MKP_VPOTS ? AM_MK_ASSIGN_PAD[p & 7u] : AM_MK_NAV_PAD[p & 15u];
    return 1;
}
static int am_mk_pad_has_long(uint32_t pg, uint32_t p)
{
    return (pg == AM_MKP_FADERS && p >= 8u) || (pg == AM_MKP_VPOTS && p < 8u);
}
static void am_mk_pad_short(uint32_t pg, uint32_t p, uint32_t on)   /* a pad's plain press (on 1) / release (0) */
{
    uint32_t k;
    if (am_mk_pad_led(pg, p, &k))
        am_mk_fn(k, on);
    else
        am_mk_strip_btn(k, p & 7u, on);
}
static void am_mk_pad_long(uint32_t pg, uint32_t p, uint32_t on)    /* .. its long press: REC ARM, V-POT PUSH */
{
    am_mk_strip_btn(pg == AM_MKP_FADERS ? AM_MKS_REC : AM_MKS_VPUSH, p & 7u, on);
}
/* a fader (or knob) at v (14 bit) for strip s, picked up: the DAW's value set and the control not within 2 of it:
 * nothing sent until it is (no motors) */
static void am_mk_pick(uint32_t s, uint32_t v7)
{
    uint32_t h = am_mk.fader[s] >> 7;
    if (((am_mk.fknown >> s) & 1u) && !((am_mk.touched >> s) & 1u) && (v7 > h ? v7 - h : h - v7) > 2u)
        return;
    am_mk_fader(s, v7 * 16383u / 127u);
}
static void am_mk_knob(uint32_t k, int32_t d)
{
    switch (am.mkpage) {
    case AM_MKP_FADERS: {                               /* a track fader, relative from the DAW's value */
        int32_t v = (int32_t)am_mk.fader[k] + am_accel(k, d) * 129;
        v = v < 0 ? 0 : v > 16383 ? 16383 : v;
        am_mk_fader_t(k, (uint32_t)v, AM_MK_KNOB_TOUCH_MS);
        break;
    }
    case AM_MKP_VPOTS:
        am_mk_vpot(k, d);
        break;
    default:
        switch (k) {
        case 0: {
            int32_t t = am_accel(0, d);
            am_mk_jog(t);
            am.mkjog = (int8_t)(t < -63 ? -63 : t > 63 ? 63 : t);
            am.mkjog_ms = fm1_ms | 1u;
            break;
        }
        case 1:
            am_mk_mode_steps(AM_MKF_ZOOM, AM_MKF_LEFT, AM_MKF_RIGHT, d);
            break;
        case 2:
            am_mk_mode_steps(AM_MKF_ZOOM, AM_MKF_DOWN, AM_MKF_UP, d);
            break;
        case 3: {
            int32_t i;
            for (i = 0; i < (d < 0 ? -d : d) && i < 8; i++)
                am_mk_track_step(d < 0 ? -1 : 1);
            break;
        }
        case 4:
            if (am_mk.proto == AM_MK_MCU)               /* (HUI's MEM LOC opens a window: no marker steps) */
                am_mk_mode_steps(AM_MKF_MARKER, AM_MKF_LEFT, AM_MKF_RIGHT, d);
            else
                am_say("MARKER: NOT IN HUI", 0);
            break;
        case 5:
            if (am_mk_has(AM_MKF_NUDGE))
                am_mk_mode_steps(AM_MKF_NUDGE, AM_MKF_LEFT, AM_MKF_RIGHT, d);
            else
                am_say("NUDGE: NOT IN HUI", 0);
            break;
        default: {
            int32_t i;
            for (i = 0; i < (d < 0 ? -d : d) && i < 8; i++)
                am_mk_tap(k == 6u ? (d < 0 ? AM_MKF_BANK_L : AM_MKF_BANK_R) : (d < 0 ? AM_MKF_CH_L : AM_MKF_CH_R));
            break;
        }
        }
        break;
    }
    am.dirty |= AM_D_BODY;
}
/* F2 / F3 (MCU, all on ARBI MACKIE): the selected strip's V-Pot in SEND assign. The first move: the assign lit is
 * noted, SEND tapped if it is not lit (the V-Pots then drive send slot 1), and for F3 SEND tapped once more (slot 2:
 * Cubase / Logic step the send slot on a second SEND press). The fader's movement goes out as V-Pot ticks on the
 * selected strip (relative: no absolute level comes back; the ring shows it). 500 ms after the last move the assign
 * lit before is tapped again (none lit: SEND stays). HUI: no V-Pot SEND per strip of this kind: not available */
static void am_mk_send_end(void)
{
    if (!am.mksend)
        return;
    if (am.mksend_prev && am.mksend_prev - 1u != AM_MKF_A_SEND)
        am_mk_tap(am.mksend_prev - 1u);
    am.mksend = 0;
    am.mksend_ms = 0;
    am.dirty |= AM_D_BODY;
}
static void am_mk_send(uint32_t f, uint32_t v)
{
    uint32_t slot = f, i = f - 1u, a;
    int s = am_mk_selected();
    int32_t d;
    if (am_mk.proto == AM_MK_HUI) {
        am_say("SENDS: NOT IN HUI", 0);
        return;
    }
    if (!am.mksend_pos[i]) {                            /* (the first reading: the reference only) */
        am.mksend_pos[i] = (uint8_t)(v + 1u);
        return;
    }
    d = (int32_t)v - (int32_t)(am.mksend_pos[i] - 1u);
    am.mksend_pos[i] = (uint8_t)(v + 1u);
    if (!d)
        return;
    if (s < 0) {
        am_say("SEL OFF BANK", 0);
        return;
    }
    if (am.mksend && am.mksend != slot)
        am_mk_send_end();
    if (!am.mksend) {
        am.mksend_prev = 0;
        for (a = AM_MKF_A_TRACK; a <= AM_MKF_A_INST; a++)
            if (am_mk_led_fn(a))
                am.mksend_prev = (uint8_t)(a + 1u);
        if (am.mksend_prev - 1u != AM_MKF_A_SEND || !am.mksend_prev)
            am_mk_tap(AM_MKF_A_SEND);
        if (slot == 2u)
            am_mk_tap(AM_MKF_A_SEND);
        am.mksend = (uint8_t)slot;
        am_say(slot == 1u ? "SEND 1" : "SEND 2", 0);
    }
    am_mk_vpot((uint32_t)s, d);
    am.mksend_ms = fm1_ms | 1u;
}
static void am_mk_fader_ev(uint32_t f, uint32_t v)
{
    int s;
    am.fphys[f] = (uint8_t)v;
    if (f == 0u) {                                      /* F1: the selected track */
        s = am_mk_selected();
        if (s < 0)
            am_say("SEL OFF BANK", 0);
        else
            am_mk_pick((uint32_t)s, v);
    } else if (f == 3u) {                               /* F4: MASTER */
        if (am_mk.proto == AM_MK_HUI)
            am_say("NO MASTER FADER IN HUI", 0);
        else
            am_mk_pick(AM_MK_STRIPS, v);
    } else {                                            /* F2 / F3: the selected track's send 1 / 2 (am_mk_send) */
        am_mk_send(f, v);
    }
    am.dirty |= AM_D_BODY;
}
static void am_mk_pad_ev(uint32_t p, uint32_t vel)
{
    if (p >= 16u)
        return;
    if (vel) {
        if (am.mkpad[p])
            return;
        am.mkpad[p] = (uint8_t)(am.mkpage * 16u + p + 1u);
        am.mkpad_ms[p] = fm1_ms | 1u;
        am.mkpad_long &= (uint16_t)~(1u << p);
        am.pads_held |= (uint16_t)(1u << p);
        if (!am_mk_pad_has_long(am.mkpage, p))
            am_mk_pad_short(am.mkpage, p, 1);
    } else {
        uint32_t pg;
        if (!am.mkpad[p])
            return;
        pg = (am.mkpad[p] - 1u) / 16u;
        if (!am_mk_pad_has_long(pg, p)) {
            am_mk_pad_short(pg, p, 0);
        } else if ((am.mkpad_long >> p) & 1u) {
            am_mk_pad_long(pg, p, 0);
        } else {                                        /* let go before 400 ms: the short press, now */
            am_mk_pad_short(pg, p, 1);
            am_mk_pad_short(pg, p, 0);
        }
        am.mkpad[p] = 0;
        am.pads_held &= (uint16_t)~(1u << p);
    }
    am.dirty |= AM_D_PADS;
}
static void am_mk_poll_pads(void)                       /* a pad held 400 ms: its long press */
{
    uint32_t p;
    for (p = 0; p < 16u; p++)
        if (am.mkpad[p] && !((am.mkpad_long >> p) & 1u) && fm1_ms - (am.mkpad_ms[p] & ~1u) >= AM_MK_LONG_MS) {
            uint32_t pg = (am.mkpad[p] - 1u) / 16u;
            if (am_mk_pad_has_long(pg, p)) {
                am.mkpad_long |= (uint16_t)(1u << p);
                am_mk_pad_long(pg, p, 1);
            }
        }
}
static void am_mk_pads_release(void)                    /* leaving DAW MODE / a page: pads held let go */
{
    uint32_t p;
    for (p = 0; p < 16u; p++)
        if (am.mkpad[p])
            am_mk_pad_ev(p, 0);
}
static int am_mcu_event(const am_ev_t *e)
{
    switch (e->kind) {
    case AM_EV_ENC:
        am_mk_knob(e->id & 7u, e->val);
        return 1;
    case AM_EV_FADER:
        am_mk_fader_ev(e->id & 3u, (uint32_t)e->val & 127u);
        return 1;
    case AM_EV_PAD:
        am_mk_pad_ev(e->id, (uint32_t)e->val);
        return 1;
    case AM_EV_BTN: {
        uint32_t on = e->val != 0;
        if (e->id == AM_B_FADER_BANK) {
            if (on && am_btn_held(AM_B_GLOBE)) {
                am.globe_used = 1;
                am_mk_pads_release();
                am_mk_set_proto(am_mk.proto ^ 1u);
                am_save_later(AM_SAVE_NAV_MS);
                am_say(am_mk.proto == AM_MK_HUI ? "HUI" : "MACKIE CONTROL", 0);
                am.dirty |= AM_D_ALL;
            } else if (on) {
                am_say("GLOBE + FADER BANK: MCU / HUI", 0);
            }
            return 1;
        }
        switch (e->id) {
        case AM_B_KNOB_BANK:
            if (on) {
                am_mk_pads_release();
                am.mkpage = (uint8_t)((am.mkpage + 1u) % AM_MKP_N);
                am_say(AM_MKP_NAME[am.mkpage], 0);
                am.dirty |= AM_D_PADS | AM_D_BODY;
            }
            return 1;
        case AM_B_LEFT:
        case AM_B_RIGHT:
            if (on)
                am_mk_track_step(e->id == AM_B_LEFT ? -1 : 1);
            return 1;
        case AM_B_SEQ_PLAY:                             /* PLAY / STOP: STOP while the DAW plays */
            if (on) {
                am.mkflash = AM_MKF_PLAY + 1u;
                am.mkflash_ms = fm1_ms | 1u;
                am.dirty |= AM_D_STRIP;
                uint32_t f = am_mk_led_fn(AM_MKF_PLAY) ? AM_MKF_STOP : AM_MKF_PLAY;
                am.mkplay = (uint8_t)(f + 1u);
                am_mk_fn(f, 1);
                am_say(AM_MKF_NAME[f], 0);
            } else if (am.mkplay) {
                am_mk_fn(am.mkplay - 1u, 0);
                am.mkplay = 0;
            }
            return 1;
        case AM_B_PATCH:
            am_mk_rtz(on);
            if (on) {
                am_say("RETURN TO ZERO", 0);
                am.mkflash = AM_MKF_RTZ + 1u;
                am.mkflash_ms = fm1_ms | 1u;
                am.dirty |= AM_D_STRIP;
            }
            return 1;
        default:
            break;
        }
        if (e->id < AM_NBTN && AM_MK_BTN_FN[e->id] != 0xFFu) {
            uint32_t f = AM_MK_BTN_FN[e->id];
            am_mk_fn(f, on);
            if (on) {
                am_say(am_mk_has(f) ? am_mk_fn_name(f) : "NOT IN HUI", 0);
                am.mkflash = (uint8_t)(f + 1u);
                am.mkflash_ms = fm1_ms | 1u;
                am.dirty |= AM_D_STRIP;
            }
            return 1;
        }
        return 0;                                       /* (GLOBE: the map) */
    }
    default:
        return 0;
    }
}

/* (stage 2s) DAW MODE's pedal: its function pressed (and let go) as an MCU / HUI button. TAP: each press does it
 * (PLAY / STOP: STOP while the DAW plays). MOMENTARY: down does it, up does it again (on while held; PLAY / STOP: PLAY
 * down, STOP up) */
static void am_mk_pedal(uint32_t on)
{
    static const uint8_t F[AM_DP_N] = {0xFF, 0xFF, AM_MKF_PLAY, AM_MKF_STOP, AM_MKF_REC, AM_MKF_CYCLE, AM_MKF_MARKER,
                                       AM_MKF_CLICK, AM_MKF_UNDO, AM_MKF_SAVE, AM_MKF_DROP};
    uint32_t f, p = am.dped % AM_DP_N;
    if (on == am.dped_dn)
        return;
    am.dped_dn = (uint8_t)on;
    if (!on && am.dpmode != AM_DPM_MOMENT)
        return;
    if (p == AM_DP_PLAYSTOP)
        f = am.dpmode == AM_DPM_MOMENT ? (on ? AM_MKF_PLAY : AM_MKF_STOP)
                                       : (am_mk_led_fn(AM_MKF_PLAY) ? AM_MKF_STOP : AM_MKF_PLAY);
    else
        f = F[p];
    am_mk_fn(f, 1);
    am_mk_fn(f, 0);
    am.mkflash = (uint8_t)(f + 1u);
    am.mkflash_ms = fm1_ms | 1u;
    am.dirty |= AM_D_STRIP;
    am_say("PEDAL", AM_MKF_NAME[f]);
}

/* (stage 3) FM1 REMOTE: the FM-1 keys held (bit n = key n, F3 .. G5): the pads, the keybed (KEYS PANEL) */
#define AM_RK_LO 53                                     /* F3: the FM-1's lowest key (27: F3 .. G5) */
static const uint8_t AM_RK_WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* F G A B C D E F .. */
static uint32_t am_remote_pad_key(uint32_t p)          /* a pad's FM-1 key: the lower row the white keys 1..8 */
{
    return AM_RK_WHITE[p >= 8u ? p - 8u : p + 8u];
}
static void am_remote_keys_tx(void)
{
    uint32_t m = 0, i;
    for (i = 0; i < 16u; i++)
        if ((am.rpads >> i) & 1u)
            m |= 1u << am_remote_pad_key(i);
    for (i = 0; i < AM_KEYS; i++)
        if (am.rkey[i])
            m |= 1u << (am.rkey[i] - 1u);
    am_tx(&AM_PROTO_PANEL, AM_M_PANEL_KEYS, 0, 0, 0, (int32_t)m);
}
/* the SMK button i's LED in FM1 REMOTE: its FM-1 label lit (SEQ PLAY: PLAY or its green) */
static int am_remote_btn_lit(uint32_t i)
{
    const am_act_t *a;
    am_ev_t e;
    e.kind = AM_EV_BTN;
    e.id = (uint8_t)i;
    e.val = 0;
    a = am_map_act(AM_P_REMOTE, &e);
    if (a->type != AM_A_PANEL_BTN || !amp.linked)
        return 0;
    return ((amp.lb >> a->num) & 1u) || (a->num == FB_PLAY && ((amp.lb >> 14) & 1u));
}
static int am_remote_event(const am_ev_t *e)            /* 1: taken */
{
    if (e->kind == AM_EV_PAD && e->id < 16u) {          /* the FM-1's white keys */
        uint16_t b = (uint16_t)(1u << e->id), was = am.rpads;
        am.rpads = e->val > 0 ? (uint16_t)(am.rpads | b) : (uint16_t)(am.rpads & ~b);
        if (am.rpads != was) {
            am_remote_keys_tx();
            am.dirty |= AM_D_PADS;
        }
        return 1;
    }
    if (e->kind == AM_EV_KEY && e->id < AM_KEYS && (am.rkeys || am.rkey[e->id])) {
        int32_t n = AM_KEY_BASE + e->id + 12 * am.oct - AM_RK_LO;
        if (e->val > 0 && am.rkeys) {
            if (n < 0 || n > 26)
                return 1;                               /* (outside the FM-1's 27 keys: nothing) */
            am.rkey[e->id] = (uint8_t)(n + 1);
            am.last_note = (uint8_t)(n + AM_RK_LO);
            am.last_vel = (uint8_t)e->val;
            am.any_note = 1;
            am.dirty |= AM_D_STRIP;
        } else if (e->val == 0) {
            am.rkey[e->id] = 0;
        }
        am_remote_keys_tx();
        return 1;
    }
    return 0;
}

static void am_pers_event(const am_ev_t *e)
{
    const am_act_t *a;
    if (e->kind == AM_EV_BTN && e->id == AM_B_KNOB_BANK && e->val && am_btn_held(AM_B_GLOBE)) {
        am.globe_used = 1;                              /* (GLOBE's release: no global page) */
        am_pers_set(am.pers + 1u);                     /* GLOBE + KNOB BANK: the next personality */
        return;
    }
    if (e->kind == AM_EV_PEDAL) {                       /* the sustain pedal: CC 64 (any personality) */
        if (am.pers == AM_P_MCU && am.dped != AM_DP_OFF && !am.pedal) {   /* (stage 2s) DAW MODE: a DAW function */
            am_mk_pedal(e->val != 0);
            return;
        }
        if ((uint8_t)(e->val != 0) != am.pedal) {
            am.pedal = (uint8_t)(e->val != 0);
            am_txc = am_src_cbl(AM_SRC_PEDAL);
            am_tx(am_midi_proto(), AM_M_CC, am.sch[AM_SCH_PEDAL] & 15u, 64, am.pedal ? 127u : 0u, 0);
        }
        return;
    }
    if (am.pers == AM_P_REMOTE && am_remote_event(e))
        return;
    if (am.pers == AM_P_DUMB && am_ctrl_event(e))
        return;
    if (am.pers == AM_P_MCU && am_mcu_event(e))
        return;
    a = am_map_act(am.pers, e);
    switch (a->type) {
    case AM_A_NOTE:
        if (e->id >= AM_KEYS)
            break;
        if (e->val) {
            uint32_t ch = a->ch, vel = (uint32_t)e->val, kind = AM_KO_SCALE;
            int32_t n;
            am_key_end(e->id);                          /* (a press without its release: end it first) */
            if (am.pers == AM_P_DUMB) {                 /* MIDI CTRL: the keybed's channel, curve, scale, overrides */
                ch = am.kb.ch;
                vel = am_vc_eval(am.kb.vc[0], vel);
                am_vel_seen((uint32_t)e->val, vel, 0);
                n = am_key_out(e->id, &kind);
            } else {
                n = (int32_t)a->num + e->id + 12 * am.oct;
                if (n > 127)
                    n = -1;
            }
            am.dirty |= AM_D_STRIP;
            if (n < 0)
                break;
            am.key_ch[e->id] = (uint8_t)ch;
            if (am.pers == AM_P_DUMB && kind != AM_KO_CC && am_kx_key(e->id, n, vel, ch)) {
                am.kdown |= (uint64_t)1u << e->id;      /* (CHORD / the arp: the KEYS page's) */
                am.fstrip_ms = 0;
                am.wstrip_ms = 0;
                am.prog_ms = 0;
                break;
            }
            if (kind == AM_KO_CC) {                     /* a key as a CC: the velocity or 127; 0 at the release */
                am.key_cc[e->id] = (uint8_t)(n + 1);
                am_txc = AM_KEY_CBL();
                am_tx(am_midi_proto(), AM_M_CC, ch, (uint32_t)n, am.kb.ov[e->id][2] ? 127u : vel, 0);
                break;
            }
            am.key_note[e->id] = (uint8_t)(n + 1);
            am_txc = AM_KEY_CBL();
            am_tx(am_midi_proto(), AM_M_NOTE_ON, ch, (uint32_t)n, vel, 0);
            am.last_note = (uint8_t)n;
            am.last_vel = (uint8_t)vel;
            am.any_note = 1;
            am.fstrip_ms = 0;                           /* (a key played: the keyboard again) */
            am.wstrip_ms = 0;
            am.prog_ms = 0;
        } else {
            am_key_end(e->id);
            am.kdown &= ~((uint64_t)1u << e->id);
            if (am.apool_n && !am.kx.latch)             /* (the arp: a key let go leaves it, unless LATCH) */
                am_arp_drop_key(e->id);
        }
        am.dirty |= AM_D_STRIP;
        break;
    case AM_A_CC_ENC: {                                 /* (other personalities' plain CC knobs) */
        int32_t v = (int32_t)am.cc[0][e->id & 7u] + am_accel(e->id & 7u, e->val);
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        if (v != am.cc[0][e->id & 7u]) {
            am.cc[0][e->id & 7u] = (uint8_t)v;
            am_tx(am_midi_proto(), AM_M_CC, a->ch, a->num, (uint32_t)v, 0);
            am.dirty |= AM_D_CARDS;
        }
        break;
    }
    case AM_A_CC_ABS: {
        char l[8] = {'C', 'C', 0};
        fmt_int(l + 2, (int32_t)a->num);
        if (e->kind == AM_EV_MODW)
            am_txc = am_src_cbl(AM_SRC_MODW);            /* (the mod wheel: its port) */
        am_tx(am_midi_proto(), AM_M_CC, a->ch, a->num, (uint32_t)e->val, 0);
        if (e->kind == AM_EV_MODW)
            am.modw = (uint8_t)e->val;
        am_say_num(l, e->val);
        break;
    }
    case AM_A_BEND:
        am.bend = e->val;
        am_txc = am_src_cbl(AM_SRC_BEND);
        am_tx(am_midi_proto(), AM_M_BEND, a->ch, 0, 0, e->val);
        break;
    case AM_A_OCT:
        if (e->val && !am_btn_held(a->num ? AM_B_OCT_DN : AM_B_OCT_UP)) {   /* (both held: the UBOOT combo) */
            int32_t o = am.oct + (a->num ? 1 : -1);
            if (o >= -3 && o <= 3) {
                am.oct = (int8_t)o;
                am_say_num("OCTAVE", o);
            }
        }
        break;
    case AM_A_PANEL_BTN: {
        uint32_t b = am.panel_btns;
        if (e->val)
            b |= 1u << a->num;
        else
            b &= ~(1u << a->num);
        if (b != am.panel_btns) {
            am.panel_btns = b;
            am_tx(&AM_PROTO_PANEL, AM_M_PANEL_BTNS, 0, 0, 0, (int32_t)b);
        }
        break;
    }
    case AM_A_PANEL_ENC:
        if (e->kind == AM_EV_BTN) {                     /* (stage 3) < >: one step each way */
            if (e->val)
                am_tx(&AM_PROTO_PANEL, AM_M_PANEL_ENC, 0, a->num, 0, a->ch ? 1 : -1);
            break;
        }
        am_tx(&AM_PROTO_PANEL, AM_M_PANEL_ENC, 0, a->num, 0, e->val);
        break;
    case AM_A_PANEL_VOL: {                              /* (stage 3) MASTER / a track's volume: PANEL op 4 */
        char t[16];
        if (a->num == 0u) {
            am.rvol[0] = (uint8_t)(e->val > 0 ? 1u : 2u);   /* (the card: the last turn's way; the FM-1 keeps the level) */
            am_tx(&AM_PROTO_PANEL, AM_M_PANEL_VOL, 0, 0, 0, e->val);
            am_say(e->val > 0 ? "MASTER +" : "MASTER -", 0);
        } else {
            am.rvol[a->num % 5u] = (uint8_t)e->val;
            am_tx(&AM_PROTO_PANEL, AM_M_PANEL_VOL, 0, a->num, 0, e->val);
            str_cpy(t, "T1 VOLUME", sizeof t);
            t[1] = (char)('0' + a->num);
            am_say_num(t, e->val);
        }
        am.dirty |= AM_D_CARDS;
        break;
    }
    case AM_A_PANEL_KEYS:                               /* (stage 3) FADER BANK: the keybed MIDI / the FM-1's keys */
        if (e->val) {
            uint32_t i;
            for (i = 0; i < AM_KEYS; i++)               /* (the keys held end where they started) */
                if (am.key_note[i] || am.rkey[i]) {
                    am_ev_t up;
                    up.kind = AM_EV_KEY;
                    up.id = (uint8_t)i;
                    up.val = 0;
                    am_pers_event(&up);
                }
            am.rkeys ^= 1u;
            am_say(am.rkeys ? "KEYS: FM-1 PANEL" : "KEYS: MIDI", 0);
            am.dirty |= AM_D_FOOT | AM_D_STRIP;
        }
        break;
    case AM_A_TODO:
        if ((e->kind == AM_EV_BTN && e->val) || e->kind == AM_EV_ENC || (e->kind == AM_EV_FADER && !am.msg_ms))
            am_say("LATER STAGE", 0);
        break;
    default:
        break;
    }
}

/* received: a channel message (3 bytes) from USB, or a SysEx frame (7-bit bytes between F0 and F7) */
/* a channel message from the DAW (MIDI CTRL, FEEDBACK not OFF): a pad's note / CC (channel 10, its note) sets its LED;
 * a CC on channel 1 sets the knobs (ABSOLUTE) and faders with that CC in every bank: a knob goes on from there, a fader
 * of the bank shown is picked up again (soft takeover: am_pers_event) unless it stands there; keys' CCs: nothing */
static void am_fb_rx(const uint8_t *p, uint32_t cable)
{
    uint32_t st = p[0] & 0xF0u, ch = p[0] & 15u, d1 = p[1] & 127u, d2 = p[2] & 127u, b, i, hit = 0;
    if (am.pers != AM_P_DUMB || am.fbmode == AM_FBM_OFF || (st != 0x90u && st != 0x80u && st != 0xB0u) ||
        (cable != AM_CBL_MIDI && cable != AM_CBL_KEYS))   /* (stage 2q: from either port) */
        return;
    if (am_echo_is(am_sig(st, ch, d1, d2))) {
        am.fb_echo++;
        return;
    }
    if (st == 0x80u || (st == 0x90u && d2 == 0u))
        d2 = 0;
    if (ch == AM_PAD_CH() && d1 >= 36u && d1 <= 51u && am_cbl_is(AM_PAD_CBL(), cable)) {   /* a pad: 36.. the bottom row, 44..
                                                         * the top (am_ctrl_event), on the pads' port */
        uint32_t pad = d1 < 44u ? 8u + (d1 - 36u) : d1 - 44u;
        am.pad_fb[pad] = (uint8_t)(d2 + 1u);
        am.fb_in++;
        am.dirty |= AM_D_PADS;
        return;
    }
    if (st != 0xB0u)
        return;
    for (b = 0; b < AM_KBANKS; b++)
        for (i = 0; i < 8u; i++)
            if (am.kmode[b][i] == AM_KM_ABS && am.kcc[b][i] == d1 && am.kch[b][i] == ch) {
                am.cc[b][i] = (uint8_t)d2;
                hit = 1;
            }
    for (b = 0; b < AM_FBANKS; b++)
        for (i = 0; i < 4u; i++)
            if (am.fcc[b][i] == d1 && am.fch[b][i] == ch) {
                am.fv[b][i] = (uint8_t)d2;
                if (b == am.fbank) {
                    uint32_t ph = am.fphys[i];
                    if (ph == 0xFFu || (ph > d2 ? ph - d2 : d2 - ph) <= 1u)
                        am.fpick |= (uint8_t)(1u << i);
                    else
                        am.fpick &= (uint8_t)~(1u << i);
                }
                hit = 1;
            }
    if (hit) {
        am.fb_in++;
        am.dirty |= AM_D_CARDS | AM_D_STRIP;
    }
}
/* a channel message from the computer on a cable (port): ARBI MIDI / KEYS the DAW's feedback; ARBI MACKIE MCU / HUI */
static void am_pers_rx_cable(const uint8_t *p, uint32_t cable)
{
    if (p[0] >= 0xF8u) {                                /* MIDI clock (usb.c queues it on cable 0): the arp's */
        am_clk_rx(p[0]);
        return;
    }
    if (cable == AM_CBL_MACKIE) {
        if (am.pers == AM_P_MCU)
            AM_PROTO_MCU.on_rx(p, 3);
        return;
    }
    AM_PROTO_MIDI.on_rx(p, 3);
    am_fb_rx(p, cable);
}
static void am_pers_rx_short(const uint8_t *p) { am_pers_rx_cable(p, AM_CBL_MIDI); }
/* a SysEx frame from the Mackie cable (am_usbmidi.h's ring): MCU / HUI only */
static void am_pers_rx_mackie_sx(const uint8_t *p, uint32_t n)
{
    if (am.pers == AM_P_MCU)
        AM_PROTO_MCU.on_rx(p, n);
}
static void am_pers_rx_sysex(const uint8_t *p, uint32_t n)
{
    uint8_t was = amp.linked;
    uint32_t g = amp.face_gen;
    AM_PROTO_PANEL.on_rx(p, n);                         /* (the link state, whatever the personality; MCU / HUI SysEx
                                                         * comes on ARBI MACKIE: am_pers_rx_mackie_sx) */
    if (am.pers == AM_P_REMOTE && (was != amp.linked || g != amp.face_gen))
        am.dirty |= AM_D_CARDS | AM_D_FOOT | AM_D_PADS;   /* (stage 3: the pads show the FM-1's key LEDs) */
}

static void am_pers_poll(void)
{
    uint8_t was = amp.linked;
    AM_PROTO_PANEL.poll();
    AM_PROTO_MIDI.poll();
    AM_PROTO_MCU.poll();
    if (am.pers == AM_P_MCU) {                          /* DAW MODE: the host's state redrawn (25 / s at most), the
                                                         * meters falling; the button LEDs from the DAW's */
        uint32_t i;
        if (fm1_ms - am.mkdraw_ms >= 40u && (am.mkgen != am_mk.gen || am_mk_vu_any())) {
            if (am.mkgen != am_mk.gen)
                am.dirty |= AM_D_PADS | AM_D_STRIP;
            am.mkgen = am_mk.gen;
            am.dirty |= AM_D_BODY;
        }
        am_mk_poll_pads();
        if (am.mksend && fm1_ms - (am.mksend_ms & ~1u) >= AM_MK_SEND_IDLE_MS)
            am_mk_send_end();
        if (am.mkflash_ms && fm1_ms - (am.mkflash_ms & ~1u) >= 150u) {
            am.mkflash_ms = 0;                          /* (the press flash ends) */
            am.dirty |= AM_D_STRIP;
        }
        if (((fm1_ms / 250u) & 1u) != am.mkblink_ph) {   /* (an LED the DAW blinks: the transport card) */
            uint32_t f;
            am.mkblink_ph = (uint8_t)((fm1_ms / 250u) & 1u);
            for (f = 0; f < AM_MKF_N; f++)
                if (am_mk_blink_fn(f))
                    am.dirty |= AM_D_STRIP | AM_D_PADS;
        }
        if (am.mkjog_ms && fm1_ms - (am.mkjog_ms & ~1u) >= 600u) {
            am.mkjog_ms = 0;                            /* (the jog arrow fades) */
            am.mkjog = 0;
            am.dirty |= AM_D_BODY;
        }
        for (i = 0; i < AM_NBTN && i < SMK_NLED; i++)
            fm1_led[i] = (uint8_t)(AM_MK_BTN_LED[i] != 0xFFu && am_mk_led_fn(AM_MK_BTN_LED[i]));
    }
    if (am.pers == AM_P_DUMB) {                         /* the player; a play button held: its page; MIN held: MIN7 */
        uint32_t i;
        am_kx_poll();
        for (i = 0; i < 4u; i++)
            if (((am.kxb_dn >> i) & 1u) && !((am.kxb_used >> i) & 1u) && fm1_ms - am.kxb_ms[i] >= AM_KXB_HOLD_MS) {
                am.kxb_used |= (uint8_t)(1u << i);
                if (!am.learn)
                    am_kx_open(i);
            }
        if (am.ct_dn == 1u && fm1_ms - am.ct_ms >= AM_KX_HOLD_MS) {
            am_kx_t x = am.kx;
            am.ct_dn = 2;
            x.ctype = AM_CT_MIN7;
            am_kx_set(&x);
            am_say("MIN7", 0);
            am_save_later(AM_SAVE_NAV_MS);
        }
    }
    if (was != amp.linked && am.pers == AM_P_REMOTE)
        am.dirty |= AM_D_CARDS | AM_D_FOOT | AM_D_PADS;
    {
        uint8_t mb = amm.btn, ms = amm.snap;
        uint16_t mon = amm.pad_on;
        if (usb.suspended && (amm.want || amm.snap))
            am_mouse_release();                         /* (USB suspend: the button let go, a snap ended) */
        am_mouse_poll();                                /* the helper link, the snap, the release timer */
        am_pp_poll();                                   /* (stage 2p) the PATCH pages: sequences, saves, the link */
        if (amm.btn != mb || amm.snap != ms)
            am.dirty |= AM_D_CARDS | AM_D_STRIP;
        if (amm.pad_on != mon)
            am.dirty |= AM_D_CARDS | AM_D_PADS;
        if (amm.linked != am.mlinked) {                 /* the helper came / went: the footer, the pads */
            am.mlinked = amm.linked;
            am.dirty |= AM_D_FOOT | AM_D_STRIP | AM_D_CARDS;
        }
        if (amm.hsel_go) {                              /* the helper's editor selected: its FX page / its pad shown */
            if (amm.hsel_go == 1u && am.pers == AM_P_DUMB && am.page != AM_PG_FX && !am.learn &&
                (am.page <= AM_PG_FADERS || am.page == AM_PG_MOUSE)) {
                am.fxret = am.page;
                am.fx_dn = 0;
                am.wstrip_ms = 0;
                am.msg_ms = 0;
                am_page_to(AM_PG_FX);
            } else if (amm.hsel_go == 2u && amm.hsel_pad) {
                am.psel = (uint8_t)(amm.hsel_pad - 1u);
            } else if (amm.hsel_go == 3u && amm.hsel_ctl && am.pers == AM_P_DUMB && !am.learn &&
                       (am.page <= AM_PG_GLOBAL || am.page == AM_PG_MOUSE || am.page == AM_PG_FX)) {
                uint32_t g = amm.hsel_ctl - 1u;         /* a knob / fader: its bank, its page */
                am.wstrip_ms = 0;
                am.fstrip_ms = 0;
                if (g < 32u) {
                    am.kbank = (uint8_t)(g / 8u);
                    am_page_to(AM_PG_KNOBS);
                } else {
                    if (am.fbank != (g - 32u) / 4u) {
                        am.fbank = (uint8_t)((g - 32u) / 4u);
                        am_fpick_bank();
                    }
                    am_page_to(AM_PG_FADERS);
                }
                am_save_later(AM_SAVE_NAV_MS);
            }
            amm.hsel_go = 0;
            am.dirty |= AM_D_HEAD | AM_D_CARDS | AM_D_PADS | AM_D_STRIP;
        }
        if (amm.changed_sel) {                          /* the editor's frame moved */
            amm.changed_sel = 0;
            am.dirty |= AM_D_CARDS;
        }
        if (amm.changed) {                              /* pads changed: kept in the record (the LEDs at power-on) */
            amm.changed = 0;
            am_save_later(1000);
            am.dirty |= AM_D_HEAD | AM_D_CARDS | AM_D_PADS;   /* (a title: the header too) */
        }
        if (amm.note) {                                 /* am_mouse.c's message: "PAD 5 SAVED", "NO HELPER" */
            char t[8] = "PAD ";
            if (amm.note_fx) {                          /* "P1 K3 SAVED" */
                t[0] = 'P';
                fmt_int(t + 1, (amm.note_fx - 1) / 8 + 1);
                str_cpy(t + str_len(t), " K", sizeof t - str_len(t));
                fmt_int(t + str_len(t), (amm.note_fx - 1) % 8 + 1);
                am_say(t, amm.note);
                amm.note_fx = 0;
            } else if (amm.note_pad) {
                fmt_int(t + 4, amm.note_pad);
                am_say(t, amm.note);
            } else {
                am_say(amm.note, 0);
            }
            amm.note = 0;
            am.dirty |= AM_D_CARDS | AM_D_PADS;
        }
        if (am.page == AM_PG_MOUSE && am.para_dn && fm1_ms - am.para_ms >= AM_PARA_HOLD_MS) {
            am.pclr_ms = 0;                             /* PARA held: the pad page, while it is held */
            am_page_to(AM_PG_PADS);
        }
        if (am.pclr_ms && fm1_ms - am.pclr_ms >= 2000u) {
            am.pclr_ms = 0;
            am.dirty |= AM_D_STRIP;
        }
    }
    if (am.save_ms && !am.learn && am.page != AM_PG_GLOBAL && fm1_ms - am.save_ms >= am.save_after)
        am_save_now();                                  /* (the global page: saved once it closes) */
    {
        uint32_t i;
        for (i = 0; i < 8u; i++)
            if (am.khot_ms[i] && fm1_ms - am.khot_ms[i] >= AM_HOT_MS) {
                am.khot_ms[i] = 0;
                am.dirty |= AM_D_CARDS;
            }
    }
    if (am.wstrip_ms && fm1_ms - am.wstrip_ms >= AM_STRIP_MS) {
        am.wstrip_ms = 0;
        am.dirty |= AM_D_STRIP;
    }
    if (am.page == AM_PG_CONFIG && am_cf_kind() == AM_CR_TITLE) {                                /* the cursor blinks */
        static uint32_t was;
        uint32_t on = am_blink();
        if (on != was) {
            was = on;
            am.dirty |= AM_D_CARDS;
        }
    }
    if (amm.vshow && fm1_ms - amm.vshow_ms >= AM_VOL_SHOW_MS) {
        amm.vshow = 0;                                  /* (the volume faders still: the Mouse page again) */
        am.dirty = AM_D_ALL;
    }
    if (am.fstrip_ms && fm1_ms - am.fstrip_ms >= AM_STRIP_MS) {
        am.fstrip_ms = 0;
        am.dirty |= AM_D_STRIP;
    }
    if (am.prog_ms && fm1_ms - am.prog_ms >= AM_STRIP_MS) {
        am.prog_ms = 0;
        am.dirty |= AM_D_STRIP;
    }
    if (am.msg_ms && fm1_ms - am.msg_ms > AM_MSG_MS) {
        am.msg_ms = 0;
        am.dirty |= AM_D_FOOT;
    }
}

/* the chord of the keys held (am_chord.c), "" for none */
static void am_held_chord(char *out)
{
    uint32_t k, pcs = 0, low = 128;
    for (k = 0; k < AM_KEYS; k++) {
        uint32_t i;
        if (am.key_note[k]) {
            uint32_t n = am.key_note[k] - 1u;
            pcs |= 1u << (n % 12u);
            if (n < low)
                low = n;
        }
        for (i = 0; i < am.kn_n[k]; i++)                /* (CHORD: its notes started) */
            if ((am.ksent[k] >> i) & 1u) {
                uint32_t n = am.kn[k][i] - 1u;
                pcs |= 1u << (n % 12u);
                if (n < low)
                    low = n;
            }
    }
    for (k = 0; k < am.apool_n; k++) {                  /* (the arp: its notes) */
        uint32_t n = am.apool[k][0];
        pcs |= 1u << (n % 12u);
        if (n < low)
            low = n;
    }
    am_chord_name(pcs, low % 12u, out);
}

/* the header's left in MIDI CTRL: the play buttons' chips, "D DOR  Am7 STRUM  ARP 1/16  RPT 1/16" (the scale; the
 * last chord played, else the type, and its feel; the arp; NOTE REPEAT, "(RPT)" paused by the arp), shorter with each
 * lvl (0..3) until it fits; nothing on: b as it was (am_kb_label) */
static void am_kx_cat(char *b, uint32_t n, const char *a)
{
    if (b[0] && str_len(b) + 1u < n)
        str_cpy(b + str_len(b), " ", n - str_len(b));
    str_cpy(b + str_len(b), a, n - str_len(b));
}
static void am_kx_label(char *b, uint32_t n, uint32_t lvl)
{
    char c[16];
    uint32_t pcs = 0, i;
    if (!am.kx.on)
        return;
    b[0] = 0;
    if (am.kb.scale != AM_SC_CHROM && am.kb.scale < AM_SC_N && lvl < 2u) {
        str_cpy(c, AM_PC_NAME[am.kb.root % 12u], sizeof c);
        str_cpy(c + str_len(c), " ", sizeof c - str_len(c));
        str_cpy(c + str_len(c), AM_SC_SHORT[am.kb.scale], sizeof c - str_len(c));
        am_kx_cat(b, n, c);
    }
    if (AM_KX_CHORD()) {
        for (i = 0; i < am.lchord_n; i++)
            pcs |= 1u << (am.lchord[i] % 12u);
        am_chord_name(pcs, am.lchord_n ? am.lchord[0] % 12u : 0u, c);
        if (!c[0] || lvl >= 3u)
            str_cpy(c, lvl >= 3u ? "CHD" : am.kx.ctype == AM_CT_DIA ? "DIA" : AM_CT_NAME[am.kx.ctype % AM_CT_N], sizeof c);
        am_kx_cat(b, n, c);
        if (!lvl && !AM_KX_ARP())
            am_kx_cat(b, n, AM_FL_SHORT[am.kx.feel % AM_FL_N]);
    }
    if (AM_KX_ARP()) {
        am_kx_cat(b, n, "ARP");
        if (lvl < 1u) {
            str_cpy(b + str_len(b), " ", n - str_len(b));
            str_cpy(b + str_len(b), AM_RT_NAME[am.kx.rate % AM_RT_N], n - str_len(b));
        }
    }
    if (am.kx.on & AM_KXO_RPT) {
        if (AM_KX_ARP()) {
            am_kx_cat(b, n, "(RPT)");
        } else {
            am_kx_cat(b, n, "RPT");
            if (lvl < 1u) {
                str_cpy(b + str_len(b), " ", n - str_len(b));
                str_cpy(b + str_len(b), AM_RT_NAME[am.kx.rrate % AM_RT_N], n - str_len(b));
            }
        }
    }
}

/* what the 8 cards show now */
static void am_card_set(am_card_t *c, const char *l, const char *v, const char *u, int32_t ratio, int dim)
{
    str_cpy(c->label, l, sizeof c->label);
    str_cpy(c->val, v, sizeof c->val);
    str_cpy(c->unit, u, sizeof c->unit);
    c->ratio = (int16_t)ratio;
    c->dim = (uint8_t)(dim != 0);
    c->learn = 0;
    c->kind = AM_CK_KNOB;
    c->hot = 0;
    c->frame = 0;
    c->aux[0] = 0;
    c->cc[0] = 0;
    c->title[0] = 0;
    c->tcol = 0;
}
/* a flat edit card (the CW/CCW editor's fields, the title editor): label, the value large; hot: bit 0 the yellow
 * frame (being changed), bit 1 the cursor shown at ratio (the title editor) */
static void am_card_field(am_card_t *c, const char *l, const char *v, int32_t cursor, uint32_t hot)
{
    am_card_set(c, l, v, "", cursor, 0);
    c->kind = AM_CK_FIELD;
    c->hot = (uint8_t)hot;
}
static uint32_t am_blink(void) { return (fm1_ms / AM_BLINK_MS) & 1u ? 0u : 2u; }
static void am_pers_cards(am_card_t *out)
{
    uint32_t i, b = am.kbank;
    char l[10], v[10], u[6];
    if (am.pers == AM_P_DUMB && am.page == AM_PG_PATCH) {   /* (stage 2p) the PATCH page's knobs */
        am_pp_cards(out);
        return;
    }
    if (am.pers == AM_P_DUMB && am.page == AM_PG_FX) {  /* the FX pages: a flat card per slot */
        static const char *const V[AM_FB_N] = {"SNAP", "SNAP", "SCRL", "SCRL"};
        static const char *const U[AM_FB_N] = {"UP DN", "L  R", "UP DN", "L  R"};
        for (i = 0; i < 8u; i++) {
            uint32_t s = am_fx_slot(i), on = (uint32_t)am_fx_isset(s), bh = am_fx_beh(s);
            am_card_set(&out[i], "", on ? V[bh] : "-", on ? U[bh] : "", -1, 0);
            out[i].label[0] = 'K';
            out[i].label[1] = (char)('1' + i);
            out[i].label[2] = 0;
            str_cpy(out[i].aux, on && am_fx_iswin(s) ? "W" : "", sizeof out[i].aux);
            out[i].kind = AM_CK_FX;
            out[i].dim = (uint8_t)!on;
            out[i].hot = (uint8_t)(am.khot_ms[i] != 0 || (amm.snap != AM_SN_OFF && amm.snap_kind == 1u &&
                                                           amm.fx_slot == s));
            out[i].frame = (uint8_t)((am.fx_dn && i == amm.fx_sel) || amm.hsel_fx == s + 1u);   /* (or the editor's) */
            if (!on && am.fx_dn && i == amm.fx_sel)     /* (picked, nothing saved: its behaviour to come) */
                str_cpy(out[i].unit, U[bh], sizeof out[i].unit);
            if (am_tt.fx[s][0]) {                       /* a title: it, large, in the page's colour; the behaviour small */
                static const char *const B[AM_FB_N] = {"SNAP UD", "SNAP LR", "SCRL UD", "SCRL LR"};
                str_cpy(out[i].title, am_tt.fx[s], sizeof out[i].title);
                str_cpy(out[i].val, on ? B[bh] : "-", sizeof out[i].val);
                out[i].unit[0] = 0;
                out[i].tcol = am_tt_rgb(amm.fx_page);
            }
        }
        return;
    }
    if (am.pers == AM_P_DUMB && am.page == AM_PG_MOUSE) {   /* Mouse Mode: flat cards, SNAP DRAG MOVE SCROLL */
        static const char *const L[8] = {"SNAP", "SNAP", "DRAG", "DRAG", "MOVE", "MOVE", "SCROLL", "SCROLL"};
        static const char *const V[8] = {"L  R", "UP DN", "L  R", "UP DN", "L  R", "UP DN", "L  R", "UP DN"};
        for (i = 0; i < 8u; i++) {
            uint32_t hot = am.khot_ms[i] != 0 || ((i == 2u || i == 3u) && (amm.btn & 1u)) || (i < 2u && amm.snap);
            am_card_field(&out[i], L[i], V[i], -1, hot ? 1u : 0u);
            out[i].dim = (uint8_t)(i < 2u && !amm.linked);   /* (SNAP: needs the helper) */
        }
        return;
    }
    if (am.pers == AM_P_DUMB && am.page == AM_PG_KEYS) {    /* a play page: a flat card per setting (dim: off) */
        static const char *const L[4][8] = {
            {"PATTERN", "RATE", "GATE", "OCTAVES", "LATCH", "BPM", "", ""},
            {"RATE", "GATE", "BPM", "", "", "", "", ""},
            {"ROOT", "SCALE", "SC MODE", "TRANSP", "KEY CRV", "PAD CRV", "CHANNEL", ""},
            {"TYPE", "FEEL", "INVERT", "VOICING", "STRUM", "", "", ""}};
        const am_kx_t *x = &am.kx;
        uint32_t pg = am.kxpage & 3u;
        int off = pg == AM_KXP_ARP ? !AM_KX_ARP() : pg == AM_KXP_RPT ? !(x->on & AM_KXO_RPT) || AM_KX_ARP() :
                  pg == AM_KXP_SCALE ? am.kb.scale == AM_SC_CHROM : !AM_KX_CHORD();
        for (i = 0; i < 8u; i++) {
            const char *s = v;
            v[0] = 0;
            if (!L[pg][i][0]) {
                am_card_set(&out[i], "", "", "", -1, 1);
                continue;
            }
            switch (pg * 8u + i) {
            case AM_KXP_ARP * 8u + 0: s = AM_AR_NAME[x->arp % AM_AR_N]; break;
            case AM_KXP_ARP * 8u + 1: s = AM_RT_NAME[x->rate % AM_RT_N]; break;
            case AM_KXP_ARP * 8u + 2: fmt_int(v, x->gate); str_cpy(v + str_len(v), "%", sizeof v - str_len(v)); break;
            case AM_KXP_ARP * 8u + 3: fmt_int(v, x->aoct); break;
            case AM_KXP_ARP * 8u + 4: s = x->latch ? "ON" : "OFF"; break;
            case AM_KXP_ARP * 8u + 5:
            case AM_KXP_RPT * 8u + 2:
                if (am_clk_on())
                    s = "SYNC";
                else
                    fmt_int(v, x->bpm);
                break;
            case AM_KXP_RPT * 8u + 0: s = AM_RT_NAME[x->rrate % AM_RT_N]; break;
            case AM_KXP_RPT * 8u + 1: fmt_int(v, x->rgate); str_cpy(v + str_len(v), "%", sizeof v - str_len(v)); break;
            case AM_KXP_SCALE * 8u + 0: s = AM_PC_NAME[am.kb.root % 12u]; break;
            case AM_KXP_SCALE * 8u + 1:
                s = AM_SC_SHORT[(am.kb.scale != AM_SC_CHROM ? am.kb.scale : x->lscale) % AM_SC_N];
                break;
            case AM_KXP_SCALE * 8u + 2: s = AM_KBM_NAME[am.kb.mode % AM_KBM_N]; break;
            case AM_KXP_SCALE * 8u + 3:
                if (am.kb.trans > 0) {
                    v[0] = '+';
                    fmt_int(v + 1, am.kb.trans);
                } else {
                    fmt_int(v, am.kb.trans);
                }
                break;
            case AM_KXP_SCALE * 8u + 4: s = AM_VC_NAME[am.kb.vc[0][0] % AM_VC_N]; break;
            case AM_KXP_SCALE * 8u + 5: s = AM_VC_NAME[am.kb.vc[1][0] % AM_VC_N]; break;
            case AM_KXP_SCALE * 8u + 6: fmt_int(v, am.kb.ch + 1); break;
            case AM_KXP_CHORD * 8u + 0: s = x->ctype == AM_CT_DIA ? "DIA" : AM_CT_NAME[x->ctype % AM_CT_N]; break;
            case AM_KXP_CHORD * 8u + 1: s = AM_FL_SHORT[x->feel % AM_FL_N]; break;
            case AM_KXP_CHORD * 8u + 2: fmt_int(v, x->inv); break;
            case AM_KXP_CHORD * 8u + 3: s = AM_VO_NAME[x->voicing % AM_VO_N]; break;
            default: fmt_int(v, x->strum); str_cpy(v + str_len(v), "MS", sizeof v - str_len(v)); break;
            }
            am_card_field(&out[i], L[pg][i], s, -1, am.khot_ms[i] ? 1u : 0u);
            /* (dim: the function off; the transpose, curves and channel apply without a scale too) */
            out[i].dim = (uint8_t)(off && !(pg == AM_KXP_SCALE && i >= 3u));
        }
        return;
    }
    if (am.pers == AM_P_DUMB && am.page == AM_PG_CONFIG) {  /* the config page: a flat card per row, no knobs drawn */
        static const char *const L[AM_CR_N] = {"MODE", "CC", "FORMAT", "STEP", "CW CC", "CW VAL", "CCW CC", "CCW VAL",
                                               "TITLE", "CHANNEL", "SHOW"};
        static const char *const MS[AM_KM_N] = {"ABS", "REL", "CW/CCW"};
        uint8_t r[8];
        uint32_t n = am_cf_rows(r);
        for (i = 0; i < 8u; i++) {
            uint32_t k, x, sel = i == am.cf_row;
            const char *s = v;
            if (i >= n) {
                am_card_set(&out[i], "", "", "", -1, 1);
                continue;
            }
            k = r[i];
            x = am.cf_v[k];
            if (k == AM_CR_MODE)
                s = text_w(&AF_S, AM_KM_NAME[x]) <= AM_CARD_W - 8 ? AM_KM_NAME[x] : MS[x];
            else if (k == AM_CR_FMT)
                s = AM_RF_SHORT[x];
            else if (k == AM_CR_STEP)
                s = x ? "FIXED" : (text_w(&AF_S, "DYNAMIC") <= AM_CARD_W - 8 ? "DYNAMIC" : "DYN");
            else if (k == AM_CR_TITLE)
                s = am.name_len || sel ? am.name_buf : "--";
            else if (k == AM_CR_SHOW)
                s = AM_KD_NAME[x % AM_KD_N];
            else
                fmt_int(v, (int32_t)x + (k == AM_CR_CH));
            am_card_field(&out[i], L[k], s, k == AM_CR_TITLE && sel ? (int32_t)am.name_len : -1,
                          sel ? (k == AM_CR_TITLE ? 1u | am_blink() : 1u) : 0u);
        }
        return;
    }
    if (am.pers == AM_P_DUMB) {
        for (i = 0; i < 8u; i++) {
            uint32_t m = am.kmode[b][i], hot = am.khot_ms[i] != 0, named = am.kname[b][i][0] != 0;
            uint32_t kd = am.kdisp[b][i];
            am_title_of(0, b, i, l, sizeof l);          /* the title, or "CC20" */
            if (kd == AM_KD_TITLE) {                    /* (stage 2r) TITLE: the title alone, large; lit when turned */
                char k3[4] = {'K', (char)('1' + i), 0, 0};
                am_card_set(&out[i], k3, "", "", -1, am.learn);
                out[i].kind = AM_CK_FX;
                str_cpy(out[i].title, l, sizeof out[i].title);
                out[i].tcol = 0;                        /* (0: the knob's colour, am_ui.c) */
                out[i].hot = (uint8_t)hot;
            } else if (m == AM_KM_CW && kd == AM_KD_KNOB) {   /* KNOB: one endless knob, its needle stepping each way;
                                                         * "CW" / "CCW" a moment after a turn */
                am_card_set(&out[i], l, hot ? (am.kstep[i] > 0 ? "CW" : "CCW") : "", "", (int32_t)am.kpos[b][i] * 1000 / 127,
                            am.learn);
                out[i].kind = AM_CK_ENDLESS;
            } else if (m == AM_KM_REL) {                       /* "CC20", "+4 SB" a moment after a turn, else "REL SB" */
                if (hot) {
                    v[0] = am.kstep[i] < 0 ? '-' : '+';
                    fmt_int(v + 1, am.kstep[i] < 0 ? -am.kstep[i] : am.kstep[i]);
                } else {
                    str_cpy(v, "REL", sizeof v);
                }
                am_card_set(&out[i], l, v, AM_RF_SHORT[am.kfmt[b][i]], (int32_t)am.kpos[b][i] * 1000 / 127, am.learn);
                out[i].kind = AM_CK_ENDLESS;
            } else if (m == AM_KM_CW) {                 /* CW "CC20" 127 over CCW "CC20" 0, the side sent lit */
                str_cpy(l, "CC", sizeof l);
                fmt_int(l + 2, am.cw_cc[b][i]);
                fmt_int(v, am.cw_val[b][i]);
                fmt_int(u, am.ccw_val[b][i]);
                am_card_set(&out[i], l, v, u, -1, am.learn);
                out[i].kind = AM_CK_CW;
                str_cpy(out[i].aux, "CC", sizeof out[i].aux);
                fmt_int(out[i].aux + 2, am.ccw_cc[b][i]);
                out[i].hot = (uint8_t)(hot ? (am.kstep[i] > 0 ? 1u : 2u) : 0u);
            } else {
                fmt_int(v, am.cc[b][i]);
                am_card_set(&out[i], l, v, "", (int32_t)am.cc[b][i] * 1000 / 127, am.learn);   /* (learn: the rest dim) */
            }
            if (named && m != AM_KM_CW && kd != AM_KD_TITLE) {   /* a title: the CC number small after the value */
                out[i].cc[0] = 'C';
                out[i].cc[1] = 'C';
                fmt_int(out[i].cc + 2, am.kcc[b][i]);
            }
            if (am.learn && ((am.learn_k >> i) & 1u)) {
                fmt_int(v, (int32_t)am_kcc_shown(b, i));
                am_card_set(&out[i], "LEARN", v, "CC", -1, 0);
                out[i].learn = 1;
            }
            if (am.page == AM_PG_KNOBS && (am.nsel == i || amm.hsel_ctl == b * 8u + i + 1u))
                out[i].frame = 1;                       /* SEQ REC + < >: picked to configure (or the editor's) */
        }
        return;
    }
    if (am.pers == AM_P_REMOTE) {                       /* K1 MASTER (stage 4); K2..K4 SELECT ALGO PRESETS; K5..K8 the
                                                         * FM-1's KNOB 1..4 as its face shows them */
        if (amp.linked) {
            am_card_set(&out[0], "MASTER", am.rvol[0] == 1u ? "+" : am.rvol[0] == 2u ? "-" : "VOL", "", -1, 0);
            l[0] = 'T'; l[1] = (char)('1' + (amp.sel & 3u)); l[2] = 0;
            am_card_set(&out[1], "SELECT", l, "", -1, 0);
            am_card_set(&out[2], "ALGO", amp.engine, "", -1, 0);
            am_card_set(&out[3], "PRESET", amp.name, "", -1, 0);
            for (i = 0; i < 4u; i++)
                out[4 + i] = amp.face[i];
        } else {
            am_card_set(&out[0], "MASTER", "--", "", -1, 1);
            am_card_set(&out[1], "SELECT", "--", "", -1, 1);
            am_card_set(&out[2], "ALGO", "--", "", -1, 1);
            am_card_set(&out[3], "PRESET", "--", "", -1, 1);
            for (i = 0; i < 4u; i++) {
                str_cpy(l, "KNOB ", sizeof l);
                l[5] = (char)('1' + i);
                l[6] = 0;
                am_card_set(&out[4 + i], l, "--", "", -1, 1);
            }
        }
        return;
    }
    for (i = 0; i < 8u; i++)                            /* (the DAW screen draws no cards) */
        am_card_set(&out[i], "", "", "", -1, 1);
}

/* the header's right side: the page and bank in MIDI CTRL, else the personality's name */
static void am_pers_title(char *b, uint32_t n)
{
    if (am.pers == AM_P_DUMB) {
        if (am.page == AM_PG_GLOBAL) {
            str_cpy(b, "GLOBAL", n);
            return;
        }
        if (am.page == AM_PG_MOUSE) {
            str_cpy(b, "MOUSE", n);
            return;
        }
        if (am.page == AM_PG_KEYS) {
            static const char *const T[4] = {"ARP", "REPEAT", "SCALE", "CHORD"};
            str_cpy(b, am.gcurve == 2u ? "PAD CURVE" : am.gcurve ? "KEY CURVE" : T[am.kxpage & 3u], n);
            return;
        }
        if (am.page == AM_PG_PADS) {
            str_cpy(b, "PAD MOUSE", n);
            return;
        }
        if (am.page == AM_PG_PATCH) {                   /* "PATCH 3" */
            am_pp_head(b, n);
            return;
        }
        if (am.page == AM_PG_FX) {                      /* "FX PAGE 3" */
            str_cpy(b, "FX PAGE ", n);
            fmt_int(b + str_len(b), (int32_t)amm.fx_page + 1);
            return;
        }
        if (am.page == AM_PG_CONFIG) {                  /* "K3 CONFIG KNOBS B", shorter if it would not fit */
            char t[24];
            am_cf_who(t, sizeof t);
            str_cpy(t + 2, " CONFIG ", sizeof t - 2);
            str_cpy(t + str_len(t), am.cf_f ? "FADERS A" : "KNOBS A", sizeof t - str_len(t));
            t[str_len(t) - 1u] = (char)('A' + am.cf_b);
            if (text_w(&AF_M, t) > 110) {               /* (the header's room right of the activity dots) */
                str_cpy(t + 10, "A", sizeof t - 10);
                t[10] = (char)('A' + am.cf_b);
            }
            if (text_w(&AF_M, t) > 110)
                t[9] = 0;
            str_cpy(b, t, n);
            return;
        }
        str_cpy(b, am.page == AM_PG_KNOBS ? "KNOBS " : "FADERS ", n);
        b[str_len(b) + 1u] = 0;
        b[str_len(b)] = (char)('A' + (am.page == AM_PG_KNOBS ? am.kbank : am.fbank));
        return;
    }
    str_cpy(b, AM_PERS_NAME[am.pers], n);
}

/* the footer's line when no message shows */
static void am_pers_foot(char *b, uint32_t n)
{
    if (am.msg_ms) {
        str_cpy(b, am.msg, n);
        return;
    }
    if (am.pers == AM_P_DUMB && am.page == AM_PG_MOUSE) {
        str_cpy(b, amm.linked ? "HELPER OK" : "NO HELPER", n);
        str_cpy(b + str_len(b), "   PARA: TAP EXIT, HOLD PADS", n - str_len(b));
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_PATCH) {
        str_cpy(b, am_pp_foot(), n);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_FX) {
        str_cpy(b, !amm.linked ? "NO HELPER   FX: TAP EXIT" : am.fx_dn ? "KNOB: SAVE  < > BEHAVIOUR" : "PAD: PAGE   HOLD FX: ASSIGN", n);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_PADS) {
        str_cpy(b, amm.linked ? "< > PAD  K1 ACT  K2 CLR  K3 MODE" : "NO HELPER: PADS CAN NOT SAVE", n);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_CONFIG) {
        str_cpy(b, am_cf_kind() == AM_CR_TITLE ? "OCT- DEL  OCT+ CLR  SEQ REC SAVE" : "< > ROW  SEQ REC SAVE  GLOBE CANCEL", n);
    } else if (am.pers == AM_P_DUMB && am.learn && am.nsel != 0xFFu) {
        str_cpy(b, "< > PICK   RELEASE: CONFIG", n);
    } else if (am.pers == AM_P_DUMB && am.learn) {
        str_cpy(b, "LEARN: RELEASE SEQ REC TO KEEP", n);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_KEYS && am.gcurve) {
        str_cpy(b, "< > KEYS / PADS  SEQ REC: BACK", n);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_KEYS) {
        str_cpy(b, am.kxpage == AM_KXP_SCALE ? "SEQ REC: CURVES  SCALE: BACK" :
                   am.kxpage == AM_KXP_ARP ? "ARP / GLOBE: BACK" : am.kxpage == AM_KXP_RPT ? "NOTE REPEAT / GLOBE: BACK" :
                   "CHORD / GLOBE: BACK  PADS: TYPE, FEEL", n);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_GLOBAL && am.gcurve) {
        str_cpy(b, "SEQ REC / GLOBE: BACK TO THE ROWS", n);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_GLOBAL) {
        str_cpy(b, "< > ROW   KNOB: SET   GLOBE: EXIT", n);
    } else if (am.pers == AM_P_DUMB) {
        char o[8];
        str_cpy(b, "MIDI CTRL  OCT ", n);
        if (am.oct > 0) str_cpy(b + str_len(b), "+", n - str_len(b));
        fmt_int(o, am.oct);
        str_cpy(b + str_len(b), o, n - str_len(b));
        str_cpy(b + str_len(b), "  PROG ", n - str_len(b));
        fmt_int(o, am.prog);
        str_cpy(b + str_len(b), o, n - str_len(b));
    } else if (am.pers == AM_P_REMOTE) {
        str_cpy(b, amp.linked ? (am.rkeys ? "FM-1 LINKED  KEYS: PANEL" : "FM-1 LINKED (PANEL)")
                              : (am.rkeys ? "NOT LINKED  KEYS: PANEL" : "FM-1 NOT LINKED (USB)"), n);
    } else {
        str_cpy(b, "GLOBE + KNOB BANK: NEXT MODE", n);
    }
}
