/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI stage 2p: the PATCH pages (MIDI CTRL). 16 pages, each 16 pads and 8 knobs that do what the helper's
 * editor set: a MIDI CC or note, a mouse point, a click (left / right / middle), a keyboard shortcut, a key string,
 * an app (the helper opens it), or a multi-action (a list of steps with delays). The keys and faders play on.
 *
 *   PATCH tapped        the PATCH page shown last (from the knobs, faders, Mouse Mode, the play pages);
 *                       on a PATCH page: the next page that has something on it
 *   PATCH held          the page map on the pads (the page shown white, pages with something in their colour);
 *     + a pad           that page
 *     + < >             the page before / after
 *   < > (on a page)     the page before / after;  KNOB / FADER BANK: back to the knobs / faders
 *
 * Where it is kept (the SMK map's free windows; arbi_midi.c asserts both):
 *   AM_PP_LO..AM_PP_HI = 0xED000..0xEFFFF  three sectors taking turns: the PAGES record (16 pages: 16 pads x 12 B,
 *                       8 knobs x 7 B) and the POOL record (64 sequences x 16 steps x 3 B), each one sector with a
 *                       header (magic, kind, sequence number) and a CRC-32. A save writes the sector that holds
 *                       neither live record (so one spare), reads it back, and only then is it the live one: a power
 *                       cut during a save leaves the old record.
 *   AM_PS_LO..AM_PS_HI = 0xFE000..0xFEFFF  the slots' titles, 8 characters (16 pages x 24 slots), one sector, no
 *                       spare: a cut during that write loses them; the helper keeps the master copy, sees the CRC
 *                       (AM_VH_PP_INFO_UP) and sends them again.
 *   The pages' names: the titles record (am_store.c AM_TK_PPAGE). Nothing written until 1 s after a change.
 *
 * The keyboard and the absolute pointer: am_hid.h report IDs 3 and 4 (US layout for key strings). */

#define AM_PP_LO 0x000ED000u
#define AM_PP_HI 0x000F0000u
#define AM_PS_LO 0x000FE000u
#define AM_PS_HI 0x000FF000u
#define AM_PP_PAGES 16u
#define AM_PP_PADS 16u
#define AM_PP_KNOBS 8u
#define AM_PP_SLOTS (AM_PP_PADS + AM_PP_KNOBS)          /* a page's titled slots: the pads 0..15, the knobs 16..23 */
#define AM_PP_SEQS 64u
#define AM_PP_STEPS 16u
#define AM_PP_TN 8u                                     /* a slot title: 8 characters (0-padded, no terminator kept) */
#define AM_PP_ACTS 16u                                  /* plugin action slots: the identities ACTION pads / knobs name */
#define AM_PP_MAGIC 0x5050414Du                         /* "MAPP" */
#define AM_PS_MAGIC 0x5450414Du                         /* "MAPT" */
#define AM_PP_VER 1u
#define AM_PP_SAVE_MS 1000u
#define AM_PP_RUNS 4u                                   /* multi-actions running at once */
#define AM_PP_HOLD_MS 400u                              /* PATCH held this long: the map stays, the release does not
                                                         * step */
#define AM_PP_TYPE_MS 20u                               /* a sequence's typed character / shortcut tap: the next step not
                                                         * sooner (typed as a hand would: no letter lost) */
enum { AM_PPR_PAGES = 1, AM_PPR_POOL = 2 };

/* a pad: t (AM_PK_*), cp (channel 0..3, port 4..5 AM_PT_*, 6 TOGGLE, 7 AT ITS POINT), a b c, col (0 the pad's
 * colour, 1..16 pad n's), x y (0..32767, little-endian), 2 spare */
enum { AM_PK_NONE, AM_PK_CC, AM_PK_NOTE, AM_PK_MOVE, AM_PK_CLICK, AM_PK_RIGHT, AM_PK_MIDDLE, AM_PK_KEY, AM_PK_TEXT,
       AM_PK_APP, AM_PK_MULTI, AM_PK_DRAG, AM_PK_SYSEX, AM_PK_ACTION, AM_PK_COMP, AM_PK_N };   /* COMP: a COMPANION pad (the
                                                         * helper's Companion Satellite: CONTROL up, LOOK down, am_v2.c;
                                                         * no plugin action slot) */   /* DRAG: a click and drag from a point to
                                                         * another, its sequence (a) as the helper writes it (BTNDN ..
                                                         * BTNUP); SYSEX: a SysEx message, its sequence of SX steps;
                                                         * ACTION: a helper plugin's action, slot a (am_v2.c) */
#define AM_PC_TOGGLE 0x40u
#define AM_PC_POINT 0x80u
#define AM_PC_WIN 0x40u                                 /* MOVE / CLICK: its point in a window: sequence a (SPOT ..) */
typedef struct { uint8_t t, cp, a, b, c, col, x[2], y[2], res[2]; } am_ppad_t;
/* a knob: t (AM_KT_*), cp (channel, port; its big view while turned: AM_KV_ENC an encoder, AM_KV_ARROWS the sides,
 * neither: by its kind, MIDI an encoder), a b c d, col */
#define AM_KV_ENC 0x40u
#define AM_KV_ARROWS 0x80u
enum { AM_KT_NONE, AM_KT_CC, AM_KT_MOUSE, AM_KT_CWMIDI, AM_KT_CWKEY, AM_KT_MDRAG, AM_KT_CDRAG, AM_KT_CSNAP, AM_KT_ACTION,
       AM_KT_COMP, AM_KT_N };                          /* COMP: a COMPANION knob (its detents up as CONTROL TURN) */                                      /* ACTION: a helper plugin's action, slot a: each detent a TURN */
/* the drags: a the axis (0 L R, 1 UP DN), b the speed 1..16, c (CDRAG, CSNAP) the spot (the helper's list; 0xFF not
 * set), d the button (1 LEFT, 2 RIGHT, 4 MIDDLE). MDRAG: the button down where the pointer is, each detent moves it
 * (the relative mouse); CDRAG: the pointer to the spot first (the helper says where), then the same (absolute);
 * CSNAP: CDRAG, and after the button goes up the pointer back on the spot. The button goes up MOUSE RELEASE ms
 * after the last detent. SEQ REC held + a drag knob turned: the helper saves the pointer as its spot */
enum { AM_KA_X, AM_KA_Y, AM_KA_WHEEL, AM_KA_HWHEEL, AM_KA_N };   /* AM_KT_MOUSE's a; b the speed 1..16 */
typedef struct { uint8_t t, cp, a, b, c, d, col; } am_pknob_t;
typedef struct { am_ppad_t pad[AM_PP_PADS]; am_pknob_t knob[AM_PP_KNOBS]; } am_ppage_t;
/* (faders) a PATCH page's 4 faders and its pitch bend wheel: sets 0..15 the pages', set 16 ALL PAGES (used on a page
 * whose own slot is empty: a page's own assignment wins). Nothing set (t 0): the fader / the wheel does what it does
 * on the other pages (the fader bank's CC, pitch bend). Kept in the POOL record after the sequences (they were 0s in
 * every older record: nothing assigned).
 * a fader: t (AM_FT_*), cp (channel, port), a b c d, col.  CC: a the CC, b c the range (b at the bottom, c the top);
 *   VOL: a what (AM_FV_*): the helper sets that Windows level (APP: the app the helper's editor named);
 *   ACTION: a helper plugin's action, slot a: TRIGGER type SET, the value 0..127 */
#define AM_PP_FADERS 4u
#define AM_PP_FSETS (AM_PP_PAGES + 1u)
#define AM_PP_ALL AM_PP_PAGES                           /* the ALL PAGES set */
#define AM_PP_FTN 6u                                    /* a fader's title: 6 characters (0-padded) */
enum { AM_FT_NONE, AM_FT_CC, AM_FT_VOL, AM_FT_ACTION, AM_FT_N };
enum { AM_FV_MASTER, AM_FV_MIC, AM_FV_APP, AM_FV_FOCUS, AM_FV_N };
typedef struct { uint8_t t, cp, a, b, c, d, col; } am_pfader_t;
/* the pitch bend wheel: t (AM_BT_*), then
 *   DRAG: a the speed 1..16, b the button (1 LEFT, 2 RIGHT, 4 MIDDLE): the helper does it (AM_VH_PP_BEND_UP): off the
 *         centre the button down where the pointer is, the pointer moved up / down faster the further the wheel is
 *         bent; back at the centre for AM_PP_BSNAP_MS: the button up, the pointer back where it started;
 *   WHEEL: a the axis (0 vertical, 1 horizontal), b the speed 1..16: the wheel scrolls, faster the further it is bent;
 *   JOG: a b the shortcut bent up (mods, key), c d bent down, e the speed 1..16: tapped faster the further it is bent */
enum { AM_BT_PITCH, AM_BT_DRAG, AM_BT_WHEEL, AM_BT_JOG, AM_BT_N };
typedef struct { uint8_t t, a, b, c, d, e, res; } am_pbend_t;
/* (DRAG: a speed 1..16, b the button 1 / 2 / 4 or 0 none (the pointer moved only), c 0 up / down, 1 left / right,
 *  d 0 snapped back (300 ms at the centre: the button up, the pointer where it started), 1 not (up at the centre)) */

#define AM_PP_BSNAP_MS 300u
/* (of 8192) the centre's dead zone, with hysteresis: off the centre past AM_PP_BON, back at it inside AM_PP_BOFF.
 * The wheel's rest is learnt (AM_PP_BLEARN_MS still within AM_PP_BLEARN of the centre: that is the centre on the
 * PATCH pages), so a wheel that rests a little off the calibrated centre does not keep a drag / wheel / jog going.
 * (Only here: the calibration (GLOBAL, CALIBRATE) and the pitch bend sent are left as they are.) */
#define AM_PP_BON 490                                   /* (6 %) */
#define AM_PP_BOFF 328                                  /* (4 %) */
#define AM_PP_BDEAD AM_PP_BOFF
#define AM_PP_BLEARN 820                                /* (10 %) */
#define AM_PP_BLEARN_MS 250u                            /* (was 1 s: the mouse crept that long after a release) */
#define AM_PP_BSTILL 48                                 /* a change past this: the wheel moved (not still) */
#define AM_PP_TAKE_MS AM_VOL_SHOW_MS                    /* the takeover screen: gone this long after the last move */
/* a step of a sequence (a key string, a multi-action) */
enum { AM_SO_END, AM_SO_KEY, AM_SO_DOWN, AM_SO_UP, AM_SO_CHAR, AM_SO_DELAY, AM_SO_CC, AM_SO_NOTE, AM_SO_CLICK,
       AM_SO_MOVEX, AM_SO_MOVEY, AM_SO_WHEEL, AM_SO_APP, AM_SO_NEXT, AM_SO_BTNDN, AM_SO_BTNUP, AM_SO_SX, AM_SO_SPOT,
       AM_SO_N };
/* (BTNDN / BTNUP: a the buttons, down / up on the absolute pointer where it is: the MOVEs after a BTNDN drag.
 *  SX: a, then b (0xFF: none), into the run's SysEx; at its F7 sent on the run's port(s).
 *  SPOT: a window's spot a (the helper's list): the helper asked where it is now (AM_VH_PP_SPOT_UP), the run waits
 *  for its answer (AM_VH_PP_SPOT_AT, AM_PP_SPOT_MS at most); the pointer there (b 1: glided there in 4 steps, a drag),
 *  the buttons held as they are) */
#define AM_PP_SPOT_MS 400u
#define AM_PP_SXN 48u                                   /* a SysEx message: at most so many bytes (F0 .. F7) */
typedef struct { uint8_t op, a, b; } am_pstep_t;
_Static_assert(sizeof(am_ppad_t) == 12u && sizeof(am_pknob_t) == 7u && sizeof(am_pstep_t) == 3u, "the compact slots");
_Static_assert(sizeof(am_ppage_t) * AM_PP_PAGES == 3968u, "16 pages: 3968 B");

typedef struct {
    uint32_t magic;
    uint8_t kind, ver;
    uint16_t size;
    uint32_t seq;
    uint32_t res;
    union {
        am_ppage_t pg[AM_PP_PAGES];
        struct {                                        /* the POOL record: the sequences, (faders) the faders, bends */
            am_pstep_t pool[AM_PP_SEQS][AM_PP_STEPS];
            am_pfader_t fd[AM_PP_FSETS][AM_PP_FADERS];
            char ft[AM_PP_FSETS][AM_PP_FADERS][AM_PP_FTN];
            am_pbend_t bend[AM_PP_FSETS];
        };
    } u;
    uint8_t reserved[4096u - 16u - 4075u - 4u];
    uint32_t crc;
} am_pprec_t;
_Static_assert(sizeof(am_pfader_t) == 7u && sizeof(am_pbend_t) == 7u, "the fader / bend slots");
_Static_assert(AM_PP_SEQS * AM_PP_STEPS * 3u + AM_PP_FSETS * AM_PP_FADERS * (7u + AM_PP_FTN) + AM_PP_FSETS * 7u == 4075u,
               "the POOL record's room");
typedef struct {
    uint32_t magic;
    uint16_t ver, size;
    uint32_t seq;
    uint32_t res;
    char t[AM_PP_PAGES * AM_PP_SLOTS][AM_PP_TN];
    char act[AM_PP_ACTS][2][AM_V2_ID];                  /* (V2) plugin id, action id; was reserved: 0s, none */
    uint8_t reserved[4096u - 16u - AM_PP_PAGES * AM_PP_SLOTS * AM_PP_TN - AM_PP_ACTS * 2u * AM_V2_ID - 4u];
    uint32_t crc;
} am_psrec_t;
_Static_assert(sizeof(am_pprec_t) == 4096u && sizeof(am_psrec_t) == 4096u, "one sector each");
_Static_assert(AM_PP_LO + 3u * 4096u == AM_PP_HI && AM_PS_LO + 4096u == AM_PS_HI, "3 + 1 sectors");

typedef struct {
    uint8_t seq, step, hops, cp, on;
    uint32_t wait_ms;                                   /* (fm1_ms) the next step not before */
    uint16_t x;                                         /* AM_SO_MOVEX's, for AM_SO_MOVEY */
    uint8_t sxn, sx[AM_PP_SXN];                         /* the SysEx being put together (AM_SO_SX) */
    uint8_t spot, gk;                                   /* AM_SO_SPOT asked (1, |2 glide); glide steps left */
    uint16_t gx0, gy0, gx, gy;                          /* the glide: from, to */
} am_prun_t;
static struct {
    am_ppage_t pg[AM_PP_PAGES];
    am_pstep_t pool[AM_PP_SEQS][AM_PP_STEPS];
    am_pfader_t fd[AM_PP_FSETS][AM_PP_FADERS];          /* (faders) kept with the sequences */
    char ft[AM_PP_FSETS][AM_PP_FADERS][AM_PP_FTN];
    am_pbend_t bend[AM_PP_FSETS];
    struct {                                            /* (faders) what moves now */
        uint8_t v[AM_PP_FSETS][AM_PP_FADERS];           /* a slot's value (0..127; 0xFF not known) */
        uint8_t pick;                                   /* bit per fader: taken over on this page */
        uint8_t want[AM_PP_FADERS];                     /* a VOL / ACTION value to send (0xFF none) */
        uint8_t wset[AM_PP_FADERS];                     /* .. its set */
        uint32_t set_ms[AM_PP_FADERS];                  /* the last sent (AM_VOL_SET_MS apart, the last always) */
        uint8_t last;                                   /* the fader moved last */
        uint32_t show_ms;                               /* the strip shows the faders (fm1_ms | 1) */
        uint16_t get_sig, get_up;                       /* the page whose helper levels were asked (page + 1, 0 none) */
        uint32_t up;                                    /* sets to send up (bit per set) */
        int16_t b;                                      /* the wheel's bend now (-8192..8191) */
        uint8_t bset, bon, bsent_on;                    /* the bend's set; off the centre; DRAG: sent off the centre */
        int16_t bsent;                                  /* DRAG: the bend sent last */
        uint32_t bsent_ms, bcen_ms;                     /* .. when; back at the centre since (fm1_ms | 1) */
        uint32_t bacc, b_ms;                            /* WHEEL / JOG: the rate's sum (1/65536 of a step); last poll */
        int16_t braw, brest, bofs;                      /* the wheel as read; where it was still since brest_ms; its rest */
        uint32_t brest_ms;
        uint8_t tk, ped_on;                             /* the takeover screen (am_ui.c am_draw_take): 1 a fader, 2 the
                                                         * bend, 3 the pedal (0 none); the pedal held */
        int8_t fdir;                                    /* .. the fader's last direction (a 1-step wobble back: not kept) */
        uint32_t tk_ms;                                 /* .. kept since (fm1_ms | 1; 0: the pedal held) */
    } fx;
    char st[AM_PP_PAGES * AM_PP_SLOTS][AM_PP_TN];
    char act[AM_PP_ACTS][2][AM_V2_ID];                  /* the plugin action slots (kept with the titles) */
    int8_t sec[3];                                      /* the live sector of PAGES (sec[1]) / POOL (sec[2]); -1 none */
    uint32_t seq;                                       /* the newest record's sequence number */
    uint32_t pg_ms, pl_ms, st_ms;                       /* a change waiting to be saved (fm1_ms | 1) */
    uint8_t st_ok;                                      /* the titles' record was there and whole */
    uint32_t saves, fails;
    uint8_t page, dn, used;                             /* the page shown; PATCH held, something done while held */
    uint8_t lastp;                                      /* the pad last pressed on this page + 1 (0 none): framed */
    uint8_t kgrid;                                      /* the knobs big, the pads small (PATCH + OCT+; PATCH + OCT-: off) */
    uint8_t kpos[AM_PP_KNOBS];                          /* an endless knob's needle on its card there (0..127, wraps) */
    struct {                                            /* a drag knob (AM_KT_*DRAG, CSNAP) being turned */
        uint8_t on, k, btn, wait;                       /* on; the knob; its button; waiting for its spot (CDRAG) */
        int32_t pend;                                   /* detents turned while waiting */
        uint16_t x0, y0, x, y;                          /* the spot, where the pointer is (absolute) */
        uint32_t ms;                                    /* the last detent (fm1_ms | 1) */
    } kd;
    uint8_t rec_dn, ksaved;                             /* SEQ REC held; drag knobs saved during this hold (bits) */
    uint32_t dn_ms;
    uint8_t kv[AM_PP_PAGES][AM_PP_KNOBS];               /* AM_KT_CC knobs' values */
    uint16_t latch[AM_PP_PAGES];                        /* TOGGLE pads on */
    uint16_t held;                                      /* pads held (their release: note off, CC off, key up ..) */
    uint8_t held_pg[AM_PP_PADS];                        /* .. on the page they started on */
    uint8_t kmods, kkeys[6];                            /* the keys the keyboard report holds (AM_SO_DOWN, a pad) */
    uint8_t abtn;                                       /* the absolute pointer's buttons held */
    uint8_t rbtn;                                       /* the relative one's, held by a sequence's CLICK DOWN */
    uint16_t ax, ay;
    am_prun_t run[AM_PP_RUNS];
    char last[24];                                      /* the strip: the last pad fired */
    uint32_t last_ms;
    /* the helper link: what goes up (a bit per pad block page * 4 + block, knob page, sequence; the titles from) */
    uint64_t up_pads, up_seqs;
    uint16_t up_knobs;
    uint16_t up_st;                                     /* the next slot title to send; 0xFFFF none */
    uint8_t up_info;
    uint32_t sets, refused, runs_app;
    uint8_t ped_dn, ped_pg;                             /* (v13) the pedal held as a PATCH slot, on that page */
    uint16_t ped_latch, up_ped;                         /* .. TOGGLE pedals on (bit per page); pedals to send up */
} apt;
static void am_pp_kd_end(void);
static void am_pp_bend_end(void);
static union {
    am_pprec_t r;
    am_psrec_t s;
} am_pp_buf;

static const uint8_t AM_US_KEYS[95] = {                 /* ' '..'~': the US layout's key, | 0x80 shifted */
    0x2C, 0x9E, 0xB4, 0xA0, 0xA1, 0xA2, 0xA4, 0x34, 0xA6, 0xA7, 0xA5, 0xAE,
    0x36, 0x2D, 0x37, 0x38, 0x27, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24,
    0x25, 0x26, 0xB3, 0x33, 0xB6, 0x2E, 0xB7, 0xB8, 0x9F, 0x84, 0x85, 0x86,
    0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F, 0x90, 0x91, 0x92,
    0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x2F,
    0x31, 0x30, 0xA3, 0xAD, 0x35, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
    0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16,
    0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0xAF, 0xB1, 0xB0, 0xB5,
};
static uint32_t am_pp_char_key(uint32_t c)              /* a character: its key | 0x200 shift (0 none) */
{
    if (c == '\n' || c == '\r')
        return 0x28u;                                   /* ENTER */
    if (c == '\t')
        return 0x2Bu;
    if (c < 32u || c > 126u)
        return 0;
    return (AM_US_KEYS[c - 32u] & 0x7Fu) | ((AM_US_KEYS[c - 32u] & 0x80u) ? 0x200u : 0u);
}

/* ---- the slots as kept: valid or not ---- */
static uint32_t am_pp_u16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }
static int am_pp_pad_ok(const am_ppad_t *p)
{
    if (p->t >= AM_PK_N || ((p->cp >> 4) & 3u) >= AM_PT_N || p->col > 16u || am_pp_u16(p->x) > 32767u ||
        am_pp_u16(p->y) > 32767u)
        return 0;
    if ((p->t == AM_PK_CC || p->t == AM_PK_NOTE) && (p->a > 127u || p->b > 127u || p->c > 127u))
        return 0;
    if ((p->t == AM_PK_TEXT || p->t == AM_PK_MULTI || p->t == AM_PK_DRAG || p->t == AM_PK_SYSEX ||
         ((p->t == AM_PK_MOVE || p->t == AM_PK_CLICK || p->t == AM_PK_RIGHT || p->t == AM_PK_MIDDLE) &&
          (p->cp & AM_PC_WIN))) && p->a >= AM_PP_SEQS)
        return 0;
    if (p->t == AM_PK_ACTION && p->a >= AM_PP_ACTS)
        return 0;
    return 1;
}
static int am_pp_knob_ok(const am_pknob_t *k)
{
    if (k->t >= AM_KT_N || ((k->cp >> 4) & 3u) >= AM_PT_N || k->col > 16u)
        return 0;
    if (k->t == AM_KT_CC && k->a > 127u)
        return 0;
    if (k->t == AM_KT_MOUSE && (k->a >= AM_KA_N || k->b < 1u || k->b > 16u))
        return 0;
    if (k->t == AM_KT_CWMIDI && (k->a > 127u || k->b > 127u || k->c > 127u || k->d > 127u))
        return 0;
    if ((k->t == AM_KT_MDRAG || k->t == AM_KT_CDRAG || k->t == AM_KT_CSNAP) &&
        (k->a > 1u || k->b < 1u || k->b > 16u || (k->d != 1u && k->d != 2u && k->d != 4u)))
        return 0;
    if (k->t == AM_KT_ACTION && k->a >= AM_PP_ACTS)
        return 0;
    return 1;
}
static int am_pp_step_ok(const am_pstep_t *s)
{
    if (s->op >= AM_SO_N)
        return 0;
    if (s->op == AM_SO_NEXT && s->a >= AM_PP_SEQS)
        return 0;
    if ((s->op == AM_SO_CC || s->op == AM_SO_NOTE) && (s->a > 127u || s->b > 127u))
        return 0;
    if ((s->op == AM_SO_MOVEX || s->op == AM_SO_MOVEY) && (s->a | s->b << 8) > 32767u)
        return 0;
    if (s->op == AM_SO_SPOT && s->b > 1u)
        return 0;
    if (s->op == AM_SO_SX && ((s->a > 0x7Fu && s->a != 0xF0u && s->a != 0xF7u) ||
                              (s->b > 0x7Fu && s->b != 0xF0u && s->b != 0xF7u && s->b != 0xFFu)))
        return 0;
    return s->op != AM_SO_CHAR || am_pp_char_key(s->a) != 0u;
}
static int am_pp_page_used(uint32_t pg)                 /* anything on the page, or a name */
{
    uint32_t i;
    if (am_tt.ppage[pg % AM_PP_PAGES][0])
        return 1;
    for (i = 0; i < AM_PP_PADS; i++)
        if (apt.pg[pg % AM_PP_PAGES].pad[i].t)
            return 1;
    for (i = 0; i < AM_PP_KNOBS; i++)
        if (apt.pg[pg % AM_PP_PAGES].knob[i].t)
            return 1;
    for (i = 0; i < AM_PP_FADERS; i++)
        if (apt.fd[pg % AM_PP_PAGES][i].t)
            return 1;
    return apt.bend[pg % AM_PP_PAGES].t != AM_BT_PITCH;
}
/* (faders) a fader slot, a bend slot, a title as the helper may set them */
static int am_pp_fader_ok(const am_pfader_t *f)
{
    if (f->t >= AM_FT_N || f->col > 16u || ((f->cp >> 4) & 3u) > 2u)
        return 0;
    if (f->t == AM_FT_CC)
        return f->a <= 127u && f->b <= 127u && f->c <= 127u;
    if (f->t == AM_FT_VOL)
        return f->a < AM_FV_N;
    if (f->t == AM_FT_ACTION)
        return f->a < AM_PP_ACTS;
    return 1;
}
static int am_pp_bend_ok(const am_pbend_t *b)
{
    if (b->t >= AM_BT_N)
        return 0;
    if (b->t == AM_BT_DRAG)                             /* (b 0: no button, the pointer moved only; c 1 across; d 1 no snap) */
        return b->a >= 1u && b->a <= 16u && (b->b <= 2u || b->b == 4u) && b->c <= 1u && b->d <= 1u;
    if (b->t == AM_BT_WHEEL)
        return b->a <= 1u && b->b >= 1u && b->b <= 16u;
    if (b->t == AM_BT_JOG)
        return b->e >= 1u && b->e <= 16u && (b->b || b->d);
    return 1;
}
static int am_pp_ftitle_ok(const char *t)
{
    uint32_t i;
    for (i = 0; i < AM_PP_FTN; i++)
        if (t[i] && !((t[i] >= 'A' && t[i] <= 'Z') || (t[i] >= '0' && t[i] <= '9') || t[i] == ' '))
            return 0;
    return 1;
}
/* the fader slot that plays on page pg: the page's own, else ALL PAGES' (0: neither set); *set: which */
static const am_pfader_t *am_pp_fslot(uint32_t pg, uint32_t i, uint32_t *set)
{
    pg %= AM_PP_PAGES;
    i &= 3u;
    *set = apt.fd[pg][i].t ? pg : AM_PP_ALL;
    return apt.fd[*set][i].t ? &apt.fd[*set][i] : 0;
}
static const am_pbend_t *am_pp_bslot(uint32_t pg, uint32_t *set)
{
    pg %= AM_PP_PAGES;
    *set = apt.bend[pg].t ? pg : AM_PP_ALL;
    return apt.bend[*set].t ? &apt.bend[*set] : 0;
}

/* ---- the flash ---- */
static int am_pprec_valid(const am_pprec_t *r, uint32_t kind)
{
    uint32_t i, j;
    if (r->magic != AM_PP_MAGIC || r->kind != kind || r->ver != AM_PP_VER || r->size != 4096u ||
        r->crc != am_crc32(r, 4096u - 4u))
        return 0;
    if (kind == AM_PPR_PAGES) {
        for (i = 0; i < AM_PP_PAGES; i++) {
            for (j = 0; j < AM_PP_PADS; j++)
                if (!am_pp_pad_ok(&r->u.pg[i].pad[j]))
                    return 0;
            for (j = 0; j < AM_PP_KNOBS; j++)
                if (!am_pp_knob_ok(&r->u.pg[i].knob[j]))
                    return 0;
        }
    } else {
        for (i = 0; i < AM_PP_SEQS; i++)
            for (j = 0; j < AM_PP_STEPS; j++)
                if (!am_pp_step_ok(&r->u.pool[i][j]))
                    return 0;
    }
    return 1;
}
static int am_psrec_valid(const am_psrec_t *r)
{
    return r->magic == AM_PS_MAGIC && r->ver == AM_PP_VER && r->size == 4096u && r->crc == am_crc32(r, 4096u - 4u);
}
static uint32_t am_pp_st_crc(void) { return am_crc32(apt.st, sizeof apt.st); }
static uint32_t am_pp_act_crc(void) { return am_crc32(apt.act, sizeof apt.act); }
/* a POOL record's sequences, (faders) its faders and bends: a slot not valid left empty (an older record: 0s, empty) */
static void am_pp_load_pool(const am_pprec_t *r)
{
    uint32_t i, j;
    memcpy(apt.pool, r->u.pool, sizeof apt.pool);
    memcpy(apt.fd, r->u.fd, sizeof apt.fd);
    memcpy(apt.ft, r->u.ft, sizeof apt.ft);
    memcpy(apt.bend, r->u.bend, sizeof apt.bend);
    for (i = 0; i < AM_PP_FSETS; i++) {
        for (j = 0; j < AM_PP_FADERS; j++) {
            if (!am_pp_fader_ok(&apt.fd[i][j]))
                memset(&apt.fd[i][j], 0, sizeof apt.fd[i][j]);
            if (!am_pp_ftitle_ok(apt.ft[i][j]))
                memset(apt.ft[i][j], 0, AM_PP_FTN);
        }
        if (!am_pp_bend_ok(&apt.bend[i]))
            memset(&apt.bend[i], 0, sizeof apt.bend[i]);
    }
}
/* the newest valid PAGES and POOL records (or nothing set), the slots' titles (or none) */
static void am_pp_load(void)
{
    uint32_t s, k, best[3] = {0, 0, 0};
    memset(apt.pg, 0, sizeof apt.pg);
    memset(apt.pool, 0, sizeof apt.pool);
    memset(apt.fd, 0, sizeof apt.fd);
    memset(apt.ft, 0, sizeof apt.ft);
    memset(apt.bend, 0, sizeof apt.bend);
    memset(apt.fx.v, 0xFF, sizeof apt.fx.v);
    memset(apt.fx.want, 0xFF, sizeof apt.fx.want);
    apt.sec[0] = apt.sec[1] = apt.sec[2] = -1;
    apt.seq = 0;
    for (s = 0; s < 3u; s++) {
        if (am_fl_read(AM_PP_LO + s * 4096u, &am_pp_buf.r, 4096u))
            continue;
        for (k = AM_PPR_PAGES; k <= AM_PPR_POOL; k++) {
            if (!am_pprec_valid(&am_pp_buf.r, k))
                continue;
            if (apt.sec[k] < 0 || (int32_t)(am_pp_buf.r.seq - best[k]) > 0) {
                apt.sec[k] = (int8_t)s;
                best[k] = am_pp_buf.r.seq;
                if (k == AM_PPR_PAGES)
                    memcpy(apt.pg, am_pp_buf.r.u.pg, sizeof apt.pg);
                else
                    am_pp_load_pool(&am_pp_buf.r);
            }
            if ((int32_t)(am_pp_buf.r.seq - apt.seq) > 0)
                apt.seq = am_pp_buf.r.seq;
        }
    }
    memset(apt.st, 0, sizeof apt.st);
    memset(apt.act, 0, sizeof apt.act);
    apt.st_ok = 0;
    if (!am_fl_read(AM_PS_LO, &am_pp_buf.s, 4096u) && am_psrec_valid(&am_pp_buf.s)) {
        memcpy(apt.st, am_pp_buf.s.t, sizeof apt.st);
        memcpy(apt.act, am_pp_buf.s.act, sizeof apt.act);
        for (k = 0; k < AM_PP_ACTS; k++)                /* (a slot not two valid identities: empty) */
            if (!am_v2_id((const uint8_t *)apt.act[k][0], AM_V2_ID) || !am_v2_id((const uint8_t *)apt.act[k][1], AM_V2_ID))
                memset(apt.act[k], 0, sizeof apt.act[k]);
        apt.st_ok = 1;
    }
    apt.up_st = 0xFFFFu;
}
static int am_pp_readback(uint32_t off, const void *src)
{
    static uint8_t chk[256];
    uint32_t k;
    for (k = 0; k < 4096u; k += sizeof chk)
        if (am_fl_read(off + k, chk, sizeof chk) || memcmp(chk, (const uint8_t *)src + k, sizeof chk))
            return -1;
    return 0;
}
/* a PAGES or POOL record: into the sector that holds neither live one; 0 done */
static int am_pp_save(uint32_t kind)
{
    uint32_t s, off, other = kind == AM_PPR_PAGES ? AM_PPR_POOL : AM_PPR_PAGES;
    for (s = 0; s < 3u; s++)
        if ((int32_t)s != apt.sec[kind] && (int32_t)s != apt.sec[other])
            break;
    memset(&am_pp_buf.r, 0, sizeof am_pp_buf.r);
    am_pp_buf.r.magic = AM_PP_MAGIC;
    am_pp_buf.r.kind = (uint8_t)kind;
    am_pp_buf.r.ver = AM_PP_VER;
    am_pp_buf.r.size = 4096u;
    am_pp_buf.r.seq = apt.seq + 1u;
    if (kind == AM_PPR_PAGES)
        memcpy(am_pp_buf.r.u.pg, apt.pg, sizeof apt.pg);
    else {
        memcpy(am_pp_buf.r.u.pool, apt.pool, sizeof apt.pool);
        memcpy(am_pp_buf.r.u.fd, apt.fd, sizeof apt.fd);
        memcpy(am_pp_buf.r.u.ft, apt.ft, sizeof apt.ft);
        memcpy(am_pp_buf.r.u.bend, apt.bend, sizeof apt.bend);
    }
    am_pp_buf.r.crc = am_crc32(&am_pp_buf.r, 4096u - 4u);
    off = AM_PP_LO + s * 4096u;
    if (am_fl_erase(off) || am_fl_prog(off, &am_pp_buf.r, 4096u) || am_pp_readback(off, &am_pp_buf.r)) {
        apt.fails++;
        return -1;
    }
    apt.sec[kind] = (int8_t)s;
    apt.seq = am_pp_buf.r.seq;
    apt.saves++;
    return 0;
}
static int am_pp_save_titles(void)
{
    memset(&am_pp_buf.s, 0, sizeof am_pp_buf.s);
    am_pp_buf.s.magic = AM_PS_MAGIC;
    am_pp_buf.s.ver = AM_PP_VER;
    am_pp_buf.s.size = 4096u;
    am_pp_buf.s.seq = apt.seq;
    memcpy(am_pp_buf.s.t, apt.st, sizeof apt.st);
    memcpy(am_pp_buf.s.act, apt.act, sizeof apt.act);
    am_pp_buf.s.crc = am_crc32(&am_pp_buf.s, 4096u - 4u);
    apt.st_ok = 0;                                      /* (until it is read back whole) */
    if (am_fl_erase(AM_PS_LO) || am_fl_prog(AM_PS_LO, &am_pp_buf.s, 4096u) || am_pp_readback(AM_PS_LO, &am_pp_buf.s)) {
        apt.fails++;
        apt.up_info = 1;
        return -1;
    }
    apt.st_ok = 1;
    apt.saves++;
    apt.up_info = 1;
    return 0;
}

/* ---- the keyboard, the pointer ---- */
static void am_pp_kb_send(uint32_t mods, uint32_t key)  /* the keys held + (mods, key) for one report */
{
    uint8_t k[6];
    uint32_t i, n = 0;
    for (i = 0; i < 6u; i++)
        if (apt.kkeys[i])
            k[n++] = apt.kkeys[i];
    if (key && n < 6u)
        k[n++] = (uint8_t)key;
    while (n < 6u)
        k[n++] = 0;
    am_hid_push_kb(apt.kmods | mods, k);
}
static void am_pp_tap(uint32_t mods, uint32_t key)      /* pressed and let go: two reports */
{
    am_pp_kb_send(mods, key);
    am_pp_kb_send(0, 0);
}
static void am_pp_key_down(uint32_t mods, uint32_t key)
{
    uint32_t i;
    apt.kmods |= (uint8_t)mods;
    for (i = 0; i < 6u && key; i++)
        if (!apt.kkeys[i] || apt.kkeys[i] == key) {
            apt.kkeys[i] = (uint8_t)key;
            break;
        }
    am_pp_kb_send(0, 0);
}
static void am_pp_key_up(uint32_t mods, uint32_t key)   /* (mods 0xFF, key 0: everything up) */
{
    uint32_t i;
    apt.kmods &= (uint8_t)~mods;
    for (i = 0; i < 6u; i++)
        if (!key || apt.kkeys[i] == key)
            apt.kkeys[i] = 0;
    am_pp_kb_send(0, 0);
}
static void am_pp_abs(uint32_t btn, uint32_t x, uint32_t y)
{
    apt.abtn = (uint8_t)btn;
    apt.ax = (uint16_t)x;
    apt.ay = (uint16_t)y;
    am_hid_push_abs(btn, x, y);
}
static void am_pp_midi(uint32_t cp, uint32_t type, uint32_t d1, uint32_t d2)
{
    uint32_t t = (cp >> 4) & 3u;
    am_txc = (uint8_t)(t == AM_PT_KEYS ? AM_CBL_KEYS : t == AM_PT_BOTH ? AM_CBL_BOTH : AM_CBL_MIDI);
    am_tx(am_midi_proto(), type, cp & 15u, d1, d2, 0);
}

/* a SysEx message (F0 .. F7) on cable c as USB-MIDI packets: CIN 4 per 3 bytes, the end 5 / 6 / 7 */
static void am_pp_sysex_on(uint32_t c, const uint8_t *b, uint32_t n)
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
        am_usb_put(cin | c << 4 | (uint32_t)b[i] << 8 | (k > 1u ? (uint32_t)b[i + 1u] << 16 : 0u) |
                   (k > 2u ? (uint32_t)b[i + 2u] << 24 : 0u));
        i += k;
    }
}
/* a byte of a run's SysEx: F0 starts it, F7 ends it and sends it on the run's port (both: ARBI MIDI, then ARBI KEYS);
 * past AM_PP_SXN, or a byte with no F0 before it: dropped */
static void am_pp_sx_byte(am_prun_t *r, uint32_t v)
{
    uint32_t t = (r->cp >> 4) & 3u;
    if (v == 0xF0u)
        r->sxn = 0;
    else if (!r->sxn)
        return;
    if (r->sxn >= AM_PP_SXN) {
        r->sxn = 0;
        am_say("SYSEX TOO LONG", 0);
        return;
    }
    r->sx[r->sxn++] = (uint8_t)v;
    if (v != 0xF7u)
        return;
    if (t != AM_PT_KEYS)
        am_pp_sysex_on(AM_CBL_MIDI, r->sx, r->sxn);
    if (t != AM_PT_MIDI)
        am_pp_sysex_on(AM_CBL_KEYS, r->sx, r->sxn);
    r->sxn = 0;
}

/* ---- sequences ---- */
static void am_pp_run(uint32_t seq, uint32_t cp)
{
    uint32_t i;
    for (i = 0; i < AM_PP_RUNS; i++)
        if (!apt.run[i].on) {
            memset(&apt.run[i], 0, sizeof apt.run[i]);
            apt.run[i].on = 1;
            apt.run[i].seq = (uint8_t)(seq % AM_PP_SEQS);
            apt.run[i].cp = (uint8_t)cp;
            apt.run[i].wait_ms = fm1_ms;
            return;
        }
    am_say("PATCH BUSY", 0);
}
static void am_pp_app(uint32_t page, uint32_t pad, uint32_t idx)
{
    uint8_t a[3];
    a[0] = (uint8_t)page;
    a[1] = (uint8_t)pad;
    a[2] = (uint8_t)idx;
    if (!amm.linked) {
        am_say("NO HELPER", 0);
        return;
    }
    if (am_vh_send(AM_VH_PP_RUN, a, 3))
        apt.runs_app++;
}
/* one step; 0: wait (the HID ring is full), else 1 */
static int am_pp_step(am_prun_t *r)
{
    const am_pstep_t *s;
    uint32_t v;
    if (r->step >= AM_PP_STEPS) {
        r->on = 0;
        return 1;
    }
    s = &apt.pool[r->seq][r->step];
    if (s->op != AM_SO_END && s->op != AM_SO_DELAY && s->op != AM_SO_NEXT && am_hq_w - am_hq_r > AM_HQ - 4u)
        return 0;
    r->step++;
    v = (uint32_t)s->a | (uint32_t)s->b << 8;
    switch (s->op) {
    case AM_SO_END:
        r->on = 0;
        break;
    case AM_SO_KEY:
        am_pp_tap(s->a, s->b);
        r->wait_ms = fm1_ms + AM_PP_TYPE_MS;
        break;
    case AM_SO_DOWN:
        am_pp_key_down(s->a, s->b);
        break;
    case AM_SO_UP:
        am_pp_key_up(0xFFu, 0);
        break;
    case AM_SO_CHAR: {
        uint32_t k = am_pp_char_key(s->a);
        am_pp_tap(k & 0x200u ? 0x02u : 0u, k & 0xFFu);
        r->wait_ms = fm1_ms + AM_PP_TYPE_MS;
        break;
    }
    case AM_SO_DELAY:
        r->wait_ms = fm1_ms + v;
        break;
    case AM_SO_CC:
        am_pp_midi(r->cp, AM_M_CC, s->a, s->b);
        break;
    case AM_SO_NOTE:
        am_pp_midi(r->cp, s->b ? AM_M_NOTE_ON : AM_M_NOTE_OFF, s->a, s->b);
        break;
    case AM_SO_CLICK: {                                 /* a: the buttons; b 0 click, 1 down, 2 up: where the pointer
                                                         * is (after a MOVE: there), the relative report's buttons */
        uint32_t btn = s->a & 7u;
        if (s->b == 1u)
            apt.rbtn |= (uint8_t)btn;
        else
            apt.rbtn &= (uint8_t)~btn;
        if (s->b == 0u)
            am_hid_push(apt.rbtn | btn, 0, 0, 0, 0);
        am_hid_push(apt.rbtn, 0, 0, 0, 0);
        break;
    }
    case AM_SO_MOVEX:
        r->x = (uint16_t)v;
        break;
    case AM_SO_MOVEY:
        am_pp_abs(apt.abtn, r->x, v);
        break;
    case AM_SO_WHEEL:
        am_hid_push(0, 0, 0, (int8_t)s->a, (int8_t)s->b);
        break;
    case AM_SO_SX:                                      /* a SysEx byte or two; its F7: sent */
        am_pp_sx_byte(r, s->a);
        if (s->b != 0xFFu)
            am_pp_sx_byte(r, s->b);
        break;
    case AM_SO_SPOT: {                                  /* a window's spot: where the helper says it is now */
        uint8_t a[2];
        a[0] = s->a;
        a[1] = (uint8_t)(r - apt.run);
        if (!amm.linked || !am_vh_send(AM_VH_PP_SPOT_UP, a, 2)) {
            am_say("NO HELPER", 0);
            break;
        }
        r->spot = (uint8_t)(1u | (s->b & 1u) << 1);
        r->wait_ms = fm1_ms + AM_PP_SPOT_MS;           /* (its answer: at once, am_pp_spot_at) */
        break;
    }
    case AM_SO_BTNDN:
        am_pp_abs(apt.abtn | (s->a & 7u), apt.ax, apt.ay);
        break;
    case AM_SO_BTNUP:
        am_pp_abs(apt.abtn & ~(s->a & 7u), apt.ax, apt.ay);
        break;
    case AM_SO_APP:
        am_pp_app(0xFFu, 0xFFu, s->a);
        break;
    case AM_SO_NEXT:                                    /* (a string longer than 16: the sequence it goes on in) */
        if (++r->hops > 16u) {
            r->on = 0;
            break;
        }
        r->seq = s->a;
        r->step = 0;
        break;
    default:
        break;
    }
    return 1;
}
static void am_pp_run_poll(void)
{
    uint32_t i, k;
    for (i = 0; i < AM_PP_RUNS; i++) {
        am_prun_t *r = &apt.run[i];
        for (k = 0; k < 8u && r->on && (int32_t)(fm1_ms - r->wait_ms) >= 0; k++) {
            if (r->spot) {                              /* no answer in time: on without it */
                r->spot = 0;
                am_say("NO WINDOW ANSWER", 0);
            }
            if (r->gk) {                                /* a glide to a spot: 4 moves, 25 ms apart */
                int32_t n = 5 - (int32_t)r->gk--;
                am_pp_abs(apt.abtn, (uint32_t)(r->gx0 + ((int32_t)r->gx - (int32_t)r->gx0) * n / 4),
                          (uint32_t)(r->gy0 + ((int32_t)r->gy - (int32_t)r->gy0) * n / 4));
                r->wait_ms = fm1_ms + 25u;
                continue;
            }
            if (!am_pp_step(r))
                break;
        }
    }
}

/* ---- what a slot does, in words (the cards, the strip, the helper's checks) ---- */
static void am_pp_key_name(uint32_t mods, uint32_t key, char *b, uint32_t n)   /* "CTRL+SHIFT+C" */
{
    static const char *const MN[4] = {"CTRL+", "SHIFT+", "ALT+", "WIN+"};
    uint32_t i;
    char k[8];
    b[0] = 0;
    for (i = 0; i < 4u; i++)
        if (((mods | mods >> 4) >> i) & 1u)
            str_cpy(b + str_len(b), MN[i], n - str_len(b));
    if (key >= 0x04u && key <= 0x1Du) {
        k[0] = (char)('A' + key - 0x04u);
        k[1] = 0;
    } else if (key >= 0x1Eu && key <= 0x27u) {
        k[0] = (char)(key == 0x27u ? '0' : '1' + key - 0x1Eu);
        k[1] = 0;
    } else if (key >= 0x3Au && key <= 0x45u) {
        k[0] = 'F';
        fmt_int(k + 1, (int32_t)(key - 0x3Au + 1u));
    } else {
        static const uint8_t KC[] = {0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x4F, 0x50, 0x51, 0x52, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E};
        static const char *const KN[] = {"ENTER", "ESC", "BKSP", "TAB", "SPACE", "RIGHT", "LEFT", "DOWN", "UP", "INS",
                                         "HOME", "PGUP", "DEL", "END", "PGDN"};
        str_cpy(k, key ? "KEY" : "", sizeof k);
        for (i = 0; i < sizeof KC; i++)
            if (KC[i] == key)
                str_cpy(k, KN[i], sizeof k);
    }
    str_cpy(b + str_len(b), k, n - str_len(b));
    if (str_len(b) && b[str_len(b) - 1u] == '+')
        b[str_len(b) - 1u] = 0;
}
/* a plugin action slot: what its card says (the plugin's FEEDBACK text, else the action id; "NO ACTION") */
static void am_pp_act_name(uint32_t s, char *b, uint32_t n)
{
    uint32_t h;
    s %= AM_PP_ACTS;
    if (!apt.act[s][0][0]) {
        str_cpy(b, "NO ACTION", n);
        return;
    }
    h = am_v2_find(apt.act[s][0], apt.act[s][1]);
    str_cpy(b, h < AM_V2_N && am_v2.a[h].text[0] ? am_v2.a[h].text : apt.act[s][1], n);
}
static int am_pp_act_led(uint32_t s)                   /* the plugin's FEEDBACK LED for slot s */
{
    uint32_t h;
    s %= AM_PP_ACTS;
    h = apt.act[s][0][0] ? am_v2_find(apt.act[s][0], apt.act[s][1]) : AM_V2_N;
    return h < AM_V2_N && am_v2.a[h].led && am_v2.a[h].state != AM_V2S_UNAVAIL;
}
/* COMPANION pads / knobs (AM_PK_COMP, AM_KT_COMP): the helper's Companion Satellite page. Used: CONTROL with the
 * control (am_v2_control); how each looks (its text, its colour) from the helper's LOOK, am_v2.look[0..23] */
static int am_pp_comp_page(uint32_t pg)                 /* a page with a COMPANION pad or knob: < > its pages */
{
    uint32_t i;
    pg %= AM_PP_PAGES;
    for (i = 0; i < AM_PP_PADS; i++)
        if (apt.pg[pg].pad[i].t == AM_PK_COMP)
            return 1;
    for (i = 0; i < AM_PP_KNOBS; i++)
        if (apt.pg[pg].knob[i].t == AM_KT_COMP)
            return 1;
    return 0;
}
static void am_pp_comp(uint32_t type, int32_t v, uint32_t kind, uint32_t pg, uint32_t idx)
{
    if (am_v2_control(type, v, kind, pg, idx) || type == AM_V2T_RELEASE)
        return;
    am_say(!amm.linked ? "NO HELPER" : !am_v2.on ? "HELPER NOT V2" : "NO COMPANION LINK", 0);
}
static void am_pp_comp_name(const am_ppad_t *p, char *b, uint32_t n)   /* (p: a pad of the page shown) */
{
    uintptr_t o = (uintptr_t)(const void *)p - (uintptr_t)(const void *)apt.pg[apt.page].pad;
    uint32_t i = o % sizeof *p == 0u && o / sizeof *p < AM_PP_PADS ? (uint32_t)(o / sizeof *p) : AM_PP_PADS;   /* (the pedal: none) */
    const char *t = i < AM_PP_PADS ? am_v2.look[i].text : "";
    str_cpy(b, t[0] ? t : "COMPANION", n);
}
/* an ACTION pad / knob used: its slot's plugin action triggered (am_v2.c); why not, in the footer */
static void am_pp_act(uint32_t s, uint32_t type, int32_t v, uint32_t kind, uint32_t pg, uint32_t idx)
{
    uint32_t h;
    const char *why = 0;
    s %= AM_PP_ACTS;
    h = apt.act[s][0][0] ? am_v2_find(apt.act[s][0], apt.act[s][1]) : AM_V2_N;
    if (!apt.act[s][0][0])
        why = "NO ACTION SET";
    else if (!amm.linked)
        why = "NO HELPER";
    else if (!am_v2.on)
        why = "HELPER NOT V2";
    else if (h >= AM_V2_N || am_v2.a[h].state == AM_V2S_UNAVAIL)
        why = "PLUGIN NOT THERE";
    if (why) {
        if (type != AM_V2T_RELEASE)
            am_say(why, 0);
        return;
    }
    am_v2_trigger(h, type, v, kind, pg, idx);          /* (the ring full: this one lost, as a MIDI message would be) */
}
static void am_pp_pad_does(const am_ppad_t *p, char *b, uint32_t n)
{
    static const char *const K[AM_PK_N] = {"-", "CC", "NOTE", "MOVE", "CLICK", "RIGHT", "MIDDLE", "", "TEXT", "APP",
                                          "MULTI", "DRAG", "SYSEX", "", "COMPANION"};
    str_cpy(b, K[p->t % AM_PK_N], n);
    if (p->t == AM_PK_ACTION)
        am_pp_act_name(p->a, b, n);
    if (p->t == AM_PK_COMP)
        am_pp_comp_name(p, b, n);
    if (p->t == AM_PK_CC || p->t == AM_PK_NOTE) {
        str_cpy(b + str_len(b), " ", n - str_len(b));
        fmt_int(b + str_len(b), p->a);
    } else if (p->t == AM_PK_KEY) {
        am_pp_key_name(p->a, p->b, b, n);
    }
}
static void am_pp_title(uint32_t pg, uint32_t slot, char *b)   /* a slot's title (9: 8 + 0) */
{
    memcpy(b, apt.st[(pg % AM_PP_PAGES) * AM_PP_SLOTS + slot % AM_PP_SLOTS], AM_PP_TN);
    b[AM_PP_TN] = 0;
}

/* ---- the controls ---- */
static void am_pp_goto(uint32_t pg)
{
    am_pp_key_up(0xFFu, 0);                             /* (nothing left held across pages: keys, buttons) */
    if (apt.abtn)
        am_pp_abs(0, apt.ax, apt.ay);
    am_pp_kd_end();                                     /* (a drag knob: let go on the page it started on) */
    am_pp_bend_end();                                   /* (faders) the bend's drag let go, the faders taken over again */
    apt.fx.pick = 0;
    apt.page = (uint8_t)(pg % AM_PP_PAGES);
    apt.last_ms = 0;
    apt.lastp = 0;
    am_mouse_sel_up(7, apt.page);                       /* (the helper's editor: this page) */
    am.dirty |= AM_D_HEAD | AM_D_CARDS | AM_D_STRIP | AM_D_PADS | AM_D_FOOT;
}
static void am_pp_step_page(int32_t d, int used_only)   /* the page before / after (used_only: one with something) */
{
    uint32_t i, p = apt.page;
    for (i = 0; i < AM_PP_PAGES; i++) {
        p = (p + (d > 0 ? 1u : AM_PP_PAGES - 1u)) % AM_PP_PAGES;
        if (!used_only || am_pp_page_used(p))
            break;
    }
    if (i == AM_PP_PAGES)                               /* (nothing anywhere: the next one) */
        p = (apt.page + (d > 0 ? 1u : AM_PP_PAGES - 1u)) % AM_PP_PAGES;
    am_pp_goto(p);
}
static void am_pp_leave(void)                           /* (am_page_to: off the PATCH pages) */
{
    uint32_t p;
    for (p = 0; p < AM_PP_PADS; p++)
        if ((apt.held >> p) & 1u) {
            const am_ppad_t *q = &apt.pg[apt.held_pg[p]].pad[p];
            if (q->t == AM_PK_NOTE && !(q->cp & AM_PC_TOGGLE))
                am_pp_midi(q->cp, AM_M_NOTE_OFF, q->a, 0);
        }
    apt.held = 0;
    am_pp_key_up(0xFFu, 0);
    if (apt.abtn)
        am_pp_abs(0, apt.ax, apt.ay);
    apt.rbtn = 0;
    am_hid_push(0, 0, 0, 0, 0);                         /* (a relative click held: up) */
    apt.dn = 0;
    am_pp_kd_end();
    apt.rec_dn = 0;
}
static void am_pp_fired(uint32_t p, const am_ppad_t *q)   /* the footer: "P5 COPY  CTRL+C" */
{
    char t[AM_PP_TN + 1], d[16];
    str_cpy(apt.last, "P", sizeof apt.last);
    fmt_int(apt.last + 1, (int32_t)p + 1);
    if (p == AM_PP_PADS)                                /* (v13: the pedal; no title) */
        str_cpy(apt.last, "PEDAL", sizeof apt.last);
    t[0] = 0;
    if (p < AM_PP_PADS)
        am_pp_title(apt.page, p, t);
    if (t[0]) {
        str_cpy(apt.last + str_len(apt.last), " ", sizeof apt.last - str_len(apt.last));
        str_cpy(apt.last + str_len(apt.last), t, sizeof apt.last - str_len(apt.last));
    }
    am_pp_pad_does(q, d, sizeof d);
    str_cpy(apt.last + str_len(apt.last), "  ", sizeof apt.last - str_len(apt.last));
    str_cpy(apt.last + str_len(apt.last), d, sizeof apt.last - str_len(apt.last));
    apt.last_ms = fm1_ms | 1u;
    am.dirty |= AM_D_STRIP | AM_D_FOOT;
}
/* (v13) the sustain pedal on the PATCH pages: each page's own slot (am_tt.x.ped, kept with the titles), as a pad: the
 * slot AM_PP_PED on the helper link (AM_VH_PP_PADS first 16, n 1) */
#define AM_PP_PED AM_PP_PADS
static am_ppad_t *am_pp_ped(uint32_t pg) { return (am_ppad_t *)(void *)am_tt.x.ped[pg % AM_PP_PAGES]; }
_Static_assert(sizeof(am_ppad_t) == AM_XT_PPAD, "a PATCH pedal is a pad slot");
static void am_pp_do(const am_ppad_t *q, uint32_t pg, uint32_t p, uint32_t vel);
static void am_pp_pad(uint32_t p, uint32_t vel)
{
    uint32_t pg = vel ? apt.page : apt.held_pg[p];
    if (vel) {
        if ((apt.held >> p) & 1u)
            return;
        apt.held |= (uint16_t)(1u << p);
        apt.held_pg[p] = (uint8_t)pg;
        apt.lastp = (uint8_t)(p + 1u);
        am_mouse_sel_up(5, pg * AM_PP_PADS + p);
    } else {
        if (!((apt.held >> p) & 1u))
            return;
        apt.held &= (uint16_t)~(1u << p);
    }
    am_pp_do(&apt.pg[pg].pad[p], pg, p, vel);
}
/* the pedal down (1) / up (0) on a PATCH page: 1 = taken (the page's slot has an action; else CC 64 as anywhere) */
static int am_pp_pedal(uint32_t on)
{
    uint32_t pg = on ? apt.page : apt.ped_pg;
    if (on) {
        if (am.page != AM_PG_PATCH || apt.ped_dn || !am_pp_ped(pg)->t)
            return 0;
        apt.ped_dn = 1;
        apt.ped_pg = (uint8_t)pg;
    } else {
        if (!apt.ped_dn)
            return 0;
        apt.ped_dn = 0;
    }
    am_pp_do(am_pp_ped(pg), pg, AM_PP_PED, on ? 127u : 0u);
    apt.fx.tk = 3;                                      /* the takeover screen: DOWN while held, UP for AM_PP_TAKE_MS */
    apt.fx.ped_on = (uint8_t)on;
    apt.fx.tk_ms = on ? 0u : fm1_ms | 1u;
    am.dirty |= AM_D_STRIP;
    return 1;
}
/* a pad slot pressed (vel) / let go (0): page pg's pad p, or (p AM_PP_PED) its pedal */
static void am_pp_do(const am_ppad_t *q, uint32_t pg, uint32_t p, uint32_t vel)
{
    uint32_t on, bit = p == AM_PP_PED ? 1u << pg : 1u << p;
    uint16_t *latch = p == AM_PP_PED ? &apt.ped_latch : &apt.latch[pg];
    uint32_t btn = q->t == AM_PK_CLICK ? 1u : q->t == AM_PK_RIGHT ? 2u : q->t == AM_PK_MIDDLE ? 4u : 0u;
    switch (q->t) {
    case AM_PK_CC:
    case AM_PK_NOTE:
        if (q->cp & AM_PC_TOGGLE) {                     /* TOGGLE: a press flips it, the release nothing */
            if (!vel)
                break;
            *latch ^= (uint16_t)bit;
            on = (*latch & bit) != 0u;
        } else {
            on = vel != 0u;
        }
        if (q->t == AM_PK_CC)
            am_pp_midi(q->cp, AM_M_CC, q->a, on ? q->b : q->c);
        else
            am_pp_midi(q->cp, on ? AM_M_NOTE_ON : AM_M_NOTE_OFF, q->a, on ? (q->b ? q->b : vel) : 0u);
        break;
    case AM_PK_ACTION:
        am_pp_act(q->a, vel ? AM_V2T_PRESS : AM_V2T_RELEASE, (int32_t)vel, 5, pg, p);
        break;
    case AM_PK_COMP:
        am_pp_comp(vel ? AM_V2T_PRESS : AM_V2T_RELEASE, (int32_t)vel, 5, pg, p);
        break;
    case AM_PK_MOVE:
        if (vel && (q->cp & AM_PC_WIN))
            am_pp_run(q->a, q->cp);                     /* (its point in a window: SPOT) */
        else if (vel)
            am_pp_abs(apt.abtn, am_pp_u16(q->x), am_pp_u16(q->y));
        break;
    case AM_PK_CLICK:
    case AM_PK_RIGHT:
    case AM_PK_MIDDLE:                                  /* down while held (a drag works), at its point or where it is */
        if (q->cp & AM_PC_WIN) {                        /* its point in a window: SPOT, BTNDN; let go: up */
            if (vel) {
                am_pp_run(q->a, q->cp);
            } else {
                uint32_t k;
                for (k = 0; k < AM_PP_RUNS; k++)
                    if (apt.run[k].on && apt.run[k].seq == q->a)
                        apt.run[k].on = 0;              /* (let go before it got there: not pressed late) */
                am_pp_abs(apt.abtn & ~btn, apt.ax, apt.ay);
            }
        } else if (q->cp & AM_PC_POINT)
            am_pp_abs(vel ? apt.abtn | btn : apt.abtn & ~btn, vel ? am_pp_u16(q->x) : apt.ax, vel ? am_pp_u16(q->y) : apt.ay);
        else
            am_hid_push(vel ? btn : 0u, 0, 0, 0, 0);
        break;
    case AM_PK_KEY:                                     /* held while the pad is */
        if (vel)
            am_pp_key_down(q->a, q->b);
        else
            am_pp_key_up(q->a, q->b);
        break;
    case AM_PK_TEXT:
    case AM_PK_MULTI:
    case AM_PK_DRAG:
    case AM_PK_SYSEX:
        if (vel)
            am_pp_run(q->a, q->cp);
        break;
    case AM_PK_APP:
        if (vel)
            am_pp_app(pg, p, 0);
        break;
    default:
        break;
    }
    if (vel && q->t)
        am_pp_fired(p, q);
    am.dirty |= AM_D_PADS | AM_D_CARDS;                 /* (the screen's pad cards too, am_ui.c am_draw_patch) */
}
/* ---- the drag knobs ---- */
static void am_pp_ksay(uint32_t i, const char *what)   /* "K3 SAVED" */
{
    char b[16];
    b[0] = 'K';
    b[1] = (char)('1' + (i & 7u));
    b[2] = 0;
    str_cpy(b + 2, what, sizeof b - 2);
    am_say(b, 0);
}
static void am_pp_kd_end(void)                          /* the button up (CSNAP: the pointer back on the spot) */
{
    const am_pknob_t *k;
    if (!apt.kd.on)
        return;
    k = &apt.pg[apt.page].knob[apt.kd.k];
    if (k->t == AM_KT_MDRAG) {
        am_hid_push(0, 0, 0, 0, 0);
    } else if (!apt.kd.wait) {
        am_pp_abs(apt.abtn & ~apt.kd.btn, apt.kd.x, apt.kd.y);
        if (k->t == AM_KT_CSNAP)
            am_pp_abs(apt.abtn, apt.kd.x0, apt.kd.y0);
    }
    apt.kd.on = 0;
}
static int32_t am_pp_kstep(uint32_t i, int32_t d, uint32_t sp, int scroll);
static void am_pp_kd_move(int32_t d)                   /* d detents on the drag knob being turned */
{
    const am_pknob_t *k = &apt.pg[apt.page].knob[apt.kd.k];
    int32_t px = am_pp_kstep(apt.kd.k, d, k->b, 0) * (k->a ? -1 : 1);   /* (UP DN: CW up; accelerated as Mouse Mode) */

    if (k->t == AM_KT_MDRAG) {
        int32_t m = px > 127 ? 127 : px < -127 ? -127 : px;
        am_hid_push(apt.kd.btn, k->a ? 0 : m, k->a ? m : 0, 0, 0);
    } else {
        int32_t x = (int32_t)apt.kd.x + (k->a ? 0 : px * 17), y = (int32_t)apt.kd.y + (k->a ? px * 17 : 0);
        apt.kd.x = (uint16_t)(x < 0 ? 0 : x > 32767 ? 32767 : x);   /* (17: about a pixel on a 1920 wide screen) */
        apt.kd.y = (uint16_t)(y < 0 ? 0 : y > 32767 ? 32767 : y);
        am_pp_abs(apt.abtn | apt.kd.btn, apt.kd.x, apt.kd.y);
    }
}
static void am_pp_kdrag(uint32_t i, const am_pknob_t *k, int32_t d)
{
    if (apt.kd.on && apt.kd.k != i)
        am_pp_kd_end();                                 /* (another knob: that one ends first) */
    apt.kd.ms = fm1_ms | 1u;
    if (apt.kd.on) {
        if (apt.kd.wait)
            apt.kd.pend += d;
        else
            am_pp_kd_move(d);
        return;
    }
    apt.kd.k = (uint8_t)i;
    apt.kd.btn = k->d;
    apt.kd.pend = 0;
    apt.kd.wait = 0;
    if (k->t == AM_KT_MDRAG) {                          /* the button down where the pointer is, then the move */
        apt.kd.on = 1;
        am_hid_push(apt.kd.btn, 0, 0, 0, 0);
        am_pp_kd_move(d);
        return;
    }
    if (k->c == 0xFFu) {
        am_pp_ksay(i, " NOT SET");
        return;
    }
    {
        uint8_t a[2];
        a[0] = k->c;
        a[1] = (uint8_t)(0x80u | i);                    /* (0x80: a knob's, not a run's) */
        if (!amm.linked || !am_vh_send(AM_VH_PP_SPOT_UP, a, 2)) {
            am_say("NO HELPER", 0);
            return;
        }
    }
    apt.kd.on = 1;
    apt.kd.wait = 1;
    apt.kd.pend = d;
}
static void am_pp_kd_at(uint32_t ok, uint32_t x, uint32_t y)   /* its spot's answer: there, the button down, the moves */
{
    if (!apt.kd.on || !apt.kd.wait)
        return;
    apt.kd.wait = 0;
    if (!ok || x > 32767u || y > 32767u) {
        apt.kd.on = 0;
        am_say("WINDOW NOT FOUND", 0);
        return;
    }
    apt.kd.x0 = apt.kd.x = (uint16_t)x;
    apt.kd.y0 = apt.kd.y = (uint16_t)y;
    am_pp_abs(apt.abtn, x, y);
    am_pp_abs(apt.abtn | apt.kd.btn, x, y);
    am_pp_kd_move(apt.kd.pend);
    apt.kd.pend = 0;
}
/* a PATCH mouse knob's move for d detents: Mouse Mode's acceleration (am_mouse_band: the time between detents; the
 * GLOBAL MOUSE CURVE, or SCROLL SPEED for a wheel), a slow turn exactly 1 (px / notch) a detent whatever the speed;
 * faster, the curve's step x the knob's speed / 8 (8: as Mouse Mode). The other way: slow again */
static int32_t am_pp_kstep(uint32_t i, int32_t d, uint32_t sp, int scroll)
{
    int32_t dir = d < 0 ? -1 : 1, n = d < 0 ? -d : d, s;
    uint32_t b = am_mouse_band(i & 7u, dir, (uint32_t)n);
    s = scroll ? AM_MSCROLL[amm.scroll % AM_MC_N][b] : AM_MCURVE[amm.curve % AM_MC_N][b];
    s = b ? s * (int32_t)(sp ? sp : 8u) / 8 : 1;
    return dir * n * (s < 1 ? 1 : s);
}
static void am_pp_knob(uint32_t i, int32_t d)
{

    am_pknob_t *k = &apt.pg[apt.page].knob[i & 7u];
    int32_t c = d < 0 ? -d : d, j;
    if (!d)
        return;
    am_mouse_sel_up(6, apt.page * AM_PP_KNOBS + (i & 7u));
    switch (k->t) {
    case AM_KT_CC: {
        int32_t v = (int32_t)apt.kv[apt.page][i & 7u] + d;
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        if ((uint32_t)v != apt.kv[apt.page][i & 7u]) {
            apt.kv[apt.page][i & 7u] = (uint8_t)v;
            am_pp_midi(k->cp, AM_M_CC, k->a, (uint32_t)v);
        }
        break;
    }
    case AM_KT_ACTION:
        am_pp_act(k->a, AM_V2T_TURN, d, 6, apt.page, i & 7u);
        break;
    case AM_KT_COMP:
        am_pp_comp(AM_V2T_TURN, d, 6, apt.page, i & 7u);
        break;
    case AM_KT_MOUSE: {
        int32_t m = am_pp_kstep(i & 7u, d, k->b, k->a >= AM_KA_WHEEL);
        m = m > 127 ? 127 : m < -127 ? -127 : m;
        am_hid_push(0, k->a == AM_KA_X ? m : 0, k->a == AM_KA_Y ? m : 0, k->a == AM_KA_WHEEL ? m : 0,
                    k->a == AM_KA_HWHEEL ? m : 0);
        break;
    }
    case AM_KT_CWMIDI:
        for (j = 0; j < (c > 16 ? 16 : c); j++)
            am_pp_midi(k->cp, AM_M_CC, d > 0 ? k->a : k->c, d > 0 ? k->b : k->d);
        break;
    case AM_KT_CWKEY:
        for (j = 0; j < (c > 8 ? 8 : c) && am_hq_w - am_hq_r <= AM_HQ - 4u; j++)
            am_pp_tap(d > 0 ? k->a : k->c, d > 0 ? k->b : k->d);
        break;
    case AM_KT_MDRAG:
    case AM_KT_CDRAG:
    case AM_KT_CSNAP:
        if (apt.rec_dn) {                               /* SEQ REC held: its spot saved (once a hold) */
            if (!((apt.ksaved >> (i & 7u)) & 1u)) {
                uint8_t a[2];
                a[0] = apt.page;
                a[1] = (uint8_t)(i & 7u);
                apt.ksaved |= (uint8_t)(1u << (i & 7u));
                if (amm.linked && am_vh_send(AM_VH_PP_KSAVE_UP, a, 2))
                    am_pp_ksay(i, " SAVED");
                else
                    am_say("NO HELPER", 0);
            }
            break;
        }
        am_pp_kdrag(i & 7u, k, d);
        break;
    default:
        break;
    }
    am.khot_ms[i & 7u] = fm1_ms | 1u;
    apt.kpos[i & 7u] = (uint8_t)((apt.kpos[i & 7u] + 4 * d) & 127);
    am.dirty |= AM_D_CARDS;
}

/* ---- (faders) the 4 faders and the pitch bend wheel on a PATCH page ---- */
/* a fader slot's name: its title, else what it does ("CC 74", "MASTER", the plugin action's) */
static void am_pp_fname(uint32_t set, uint32_t i, char *b, uint32_t n)
{
    static const char *const VN[AM_FV_N] = {"MASTER", "MIC", "APP", "FOCUS"};
    const am_pfader_t *f = &apt.fd[set % AM_PP_FSETS][i & 3u];
    uint32_t k;
    char c[8];
    for (k = 0; k < AM_PP_FTN && k + 1u < n && apt.ft[set % AM_PP_FSETS][i & 3u][k]; k++)
        b[k] = apt.ft[set % AM_PP_FSETS][i & 3u][k];
    b[k] = 0;
    if (k)
        return;
    if (f->t == AM_FT_CC) {
        str_cpy(b, "CC ", n);
        fmt_int(c, f->a);
        str_cpy(b + str_len(b), c, n - str_len(b));
    } else if (f->t == AM_FT_VOL) {
        str_cpy(b, VN[f->a % AM_FV_N], n);
    } else if (f->t == AM_FT_ACTION) {
        am_pp_act_name(f->a, b, n);
    }
}
/* a CC fader's value sent for the fader at pos (its range: b at the bottom, c at the top) */
static uint32_t am_pp_fcc(const am_pfader_t *f, uint32_t pos)
{
    return f->b <= f->c ? f->b + (f->c - f->b) * pos / 127u : f->b - (f->b - f->c) * pos / 127u;
}
/* fader i moved to val on the PATCH page shown; 0: nothing set there (the fader does what it does elsewhere) */
static int am_pp_fader(uint32_t i, int32_t val)
{
    uint32_t set, pos = (uint32_t)(val < 0 ? 0 : val > 127 ? 127 : val), prev, t, bit;
    const am_pfader_t *f;
    i &= 3u;
    bit = 1u << i;
    f = am_pp_fslot(apt.page, i, &set);
    if (!f || am.learn)
        return 0;
    prev = am.fphys[i];
    if (prev != 0xFFu) {                                /* (the jitter filter, as the fader banks') */
        uint32_t d = pos > prev ? pos - prev : prev - pos;
        if (!d || (d == 1u && fm1_ms - am.fmove_ms[i] >= AM_FJIT_MS && pos != 0u && pos != 127u))
            return 1;
    }
    am.fmove_ms[i] = fm1_ms;
    am.fphys[i] = (uint8_t)pos;
    {                                                   /* the takeover screen kept: not by a 1-step wobble back (Mouse
                                                         * Mode's rule) */
        int32_t dd = prev == 0xFFu ? 0 : (int32_t)pos - (int32_t)prev;
        int wob = (dd == 1 || dd == -1) && apt.fx.tk == 1u && apt.fx.last == i && dd != apt.fx.fdir && pos != 0u && pos != 127u;
        if (!wob) {
            apt.fx.tk = 1;
            apt.fx.tk_ms = fm1_ms | 1u;
            apt.fx.fdir = (int8_t)(dd > 0 ? 1 : dd < 0 ? -1 : apt.fx.fdir);
        }
    }
    t = apt.fx.v[set][i];
    if (!(apt.fx.pick & bit)) {                         /* soft takeover: its value reached or crossed */
        uint32_t d = t == 0xFFu ? 0u : pos > t ? pos - t : t - pos;
        if (t == 0xFFu || d <= 1u || (prev != 0xFFu && ((prev <= t && pos >= t) || (prev >= t && pos <= t))))
            apt.fx.pick |= (uint8_t)bit;
    }
    if (apt.fx.pick & bit) {
        apt.fx.v[set][i] = (uint8_t)pos;
        if (f->t == AM_FT_CC) {
            am_pp_midi(f->cp, AM_M_CC, f->a, am_pp_fcc(f, pos));
        } else {                                        /* (VOL, ACTION: am_pp_fpoll, AM_VOL_SET_MS apart) */
            apt.fx.want[i] = (uint8_t)pos;
            apt.fx.wset[i] = (uint8_t)set;
        }
        if (f->t == AM_FT_VOL && !amm.linked)
            am_say("NO HELPER", 0);
    }
    if (apt.fx.last != i || !apt.fx.show_ms)
        am_mouse_sel_up(9, apt.page * AM_PP_FADERS + i);   /* (the helper's editor: this fader) */
    apt.fx.last = (uint8_t)i;
    apt.fx.show_ms = fm1_ms | 1u;
    am.wstrip_ms = 0;
    am.prog_ms = 0;
    am.dirty |= AM_D_STRIP;
    return 1;
}
/* a helper fader's level (AM_VH_PP_FVAL set fader value, 0xFF none): taken over again when it changed outside */
static void am_pp_fval(uint32_t s, uint32_t i, uint32_t lv)
{
    uint32_t cur;
    i &= 3u;
    if (s >= AM_PP_FSETS)
        return;
    if (lv > 127u) {
        apt.fx.v[s][i] = 0xFF;
        return;
    }
    if (am_pp_fslot(apt.page, i, &cur) && cur == s && ((apt.fx.pick >> i) & 1u)) {
        uint32_t v = apt.fx.v[s][i], d = v == 0xFFu ? 255u : lv > v ? lv - v : v - lv;
        if (apt.fx.want[i] != 0xFFu || fm1_ms - apt.fx.set_ms[i] < AM_VOL_ECHO_MS || d <= 2u)
            return;                                     /* (our own setting coming back) */
        apt.fx.pick &= (uint8_t)~(1u << i);             /* changed outside (the Windows mixer): take over again */
    }
    apt.fx.v[s][i] = (uint8_t)lv;
    if (apt.fx.show_ms)
        am.dirty |= AM_D_STRIP;
}
/* the pitch bend wheel moved on the PATCH page shown; 0: PITCH BEND there (sent as before) */
static int am_pp_bend(int32_t v)
{
    uint32_t set;
    const am_pbend_t *b = am_pp_bslot(apt.page, &set);
    int32_t e, ae, dv = v - apt.fx.brest;
    int on;
    apt.fx.braw = (int16_t)v;                           /* (the rest learnt: am_pp_fpoll) */
    if (dv > AM_PP_BSTILL || dv < -AM_PP_BSTILL) {
        apt.fx.brest = (int16_t)v;
        apt.fx.brest_ms = fm1_ms;
    }
    e = v - apt.fx.bofs;                                /* the bend from the wheel's rest */
    e = e < -8192 ? -8192 : e > 8191 ? 8191 : e;
    ae = e < 0 ? -e : e;
    on = apt.fx.bon ? ae > AM_PP_BOFF : ae > AM_PP_BON;
    if (!b || am.learn)
        return 0;
    if (on && !apt.fx.bon) {
        if (b->t == AM_BT_DRAG && !amm.linked)
            am_say(b->b ? "BEND DRAG: NO HELPER" : "BEND MOVE: NO HELPER", 0);
        apt.fx.bacc = 1000000u;                         /* (WHEEL, JOG: one step at once, a flick is one) */
        apt.fx.b_ms = fm1_ms;
    }
    if (on)
        apt.fx.bcen_ms = 0;
    else if (apt.fx.bon)
        apt.fx.bcen_ms = fm1_ms | 1u;
    apt.fx.bon = (uint8_t)on;
    apt.fx.b = (int16_t)e;
    apt.fx.bset = (uint8_t)set;
    am.bend = (int16_t)v;                               /* (the strip's wheel bar) */
    apt.fx.tk = 2;                                      /* (the takeover screen: am_pp_fpoll keeps it while bent) */
    apt.fx.tk_ms = fm1_ms | 1u;

    am.wlast = 0;
    am.wstrip_ms = fm1_ms | 1u;
    am.fstrip_ms = 0;
    apt.fx.show_ms = 0;
    am.dirty |= AM_D_STRIP;
    return 1;
}
static void am_pp_bend_end(void)                        /* (a page left) the wheel let go: DRAG snaps back at once */
{
    apt.fx.b = 0;
    apt.fx.bon = 0;
    apt.fx.bcen_ms = 0;
    if (apt.fx.bsent_on && amm.linked) {
        uint8_t a[4];
        a[0] = apt.fx.bset;
        a[1] = a[2] = 0;
        a[3] = 1;                                       /* (now: no wait at the centre) */
        if (am_vh_send(AM_VH_PP_BEND_UP, a, 4))
            apt.fx.bsent_on = 0;
    }
    apt.fx.bsent = 0;
}
static void am_pp_fpoll(void)
{
    uint32_t i;
    uint16_t sig;
    const am_pbend_t *b;
    for (i = 0; i < AM_PP_FADERS; i++) {                /* VOL, ACTION: the value wanted, AM_VOL_SET_MS apart */
        const am_pfader_t *f = &apt.fd[apt.fx.wset[i] % AM_PP_FSETS][i];
        if (apt.fx.want[i] == 0xFFu || fm1_ms - apt.fx.set_ms[i] < AM_VOL_SET_MS)
            continue;
        if (f->t == AM_FT_VOL && amm.linked) {
            uint8_t a[3];
            a[0] = apt.fx.wset[i];
            a[1] = (uint8_t)i;
            a[2] = apt.fx.want[i];
            if (!am_vh_send(AM_VH_PP_FMOVE_UP, a, 3))
                continue;                               /* (the ring full: next time) */
        } else if (f->t == AM_FT_ACTION) {
            am_pp_act(f->a, AM_V2T_SET, apt.fx.want[i], 8, apt.page, i);
        }
        apt.fx.want[i] = 0xFF;
        apt.fx.set_ms[i] = fm1_ms;
    }
    if (apt.fx.tk) {                                    /* the takeover screen: kept while bent / snapping back; gone after
                                                         * AM_PP_TAKE_MS (the page all again), or with the page */
        if (apt.fx.tk == 2u && (apt.fx.bon || apt.fx.bcen_ms))
            apt.fx.tk_ms = fm1_ms | 1u;
        if (am.page != AM_PG_PATCH) {
            apt.fx.tk = 0;
        } else if (apt.fx.tk_ms && (int32_t)(fm1_ms - apt.fx.tk_ms) >= (int32_t)AM_PP_TAKE_MS) {   /* (signed: tk_ms | 1 can be 1 ahead) */
            apt.fx.tk = 0;
            apt.fx.show_ms = 0;
            am.wstrip_ms = 0;
            am.dirty |= AM_D_ALL;
        }
    }
    if (apt.fx.show_ms && fm1_ms - apt.fx.show_ms >= 1500u) {

        apt.fx.show_ms = 0;
        am.dirty |= AM_D_STRIP;
    }
    sig = 0;                                            /* the helper watches the levels of the page shown (VOL) */
    for (i = 0; i < AM_PP_FADERS && am.page == AM_PG_PATCH; i++) {
        uint32_t s;
        const am_pfader_t *f = am_pp_fslot(apt.page, i, &s);
        if (f && f->t == AM_FT_VOL)
            sig = (uint16_t)(apt.page + 1u);
    }

    if (!amm.linked)
        apt.fx.get_up = 0;                              /* (a new link: the helper watches no page) */
    else if (sig != apt.fx.get_up && am_vq_w - am_vq_r < AM_VQ / 2u) {
        uint8_t a[1];
        a[0] = (uint8_t)(sig ? sig - 1u : 0xFFu);
        if (am_vh_send(AM_VH_PP_FGET_UP, a, 1))
            apt.fx.get_up = sig;
    }
    if (am.page != AM_PG_PATCH && (apt.fx.bon || apt.fx.bsent_on || apt.fx.bcen_ms))
        am_pp_bend_end();
    /* the wheel still for AM_PP_BLEARN_MS near the centre: that is its rest (the centre from now on); off the centre
     * because of a rest that moved: back at it */
    if (apt.fx.brest_ms && fm1_ms - apt.fx.brest_ms >= AM_PP_BLEARN_MS && apt.fx.braw != apt.fx.bofs &&
        apt.fx.braw > -AM_PP_BLEARN && apt.fx.braw < AM_PP_BLEARN) {
        apt.fx.bofs = apt.fx.braw;
        apt.fx.brest_ms = 0;
        if (apt.fx.bon) {
            apt.fx.bon = 0;
            apt.fx.b = 0;
            apt.fx.bcen_ms = fm1_ms | 1u;
        }
    }
    b = apt.bend[apt.fx.bset % AM_PP_FSETS].t ? &apt.bend[apt.fx.bset % AM_PP_FSETS] : 0;

    if (apt.fx.bcen_ms && fm1_ms - apt.fx.bcen_ms >= AM_PP_BSNAP_MS)
        apt.fx.bcen_ms = 0;
    if (b && b->t == AM_BT_DRAG && amm.linked) {        /* DRAG: the bend to the helper (it drags, it snaps back) */
        int32_t s = apt.fx.bon ? apt.fx.b : 0, d = s - apt.fx.bsent;
        if ((s != apt.fx.bsent || (s && !apt.fx.bsent_on)) && (!s || d >= 64 || d <= -64 || (s > 0) != (apt.fx.bsent > 0)) &&
            fm1_ms - apt.fx.bsent_ms >= 15u) {
            uint8_t a[4];
            a[0] = apt.fx.bset;
            a[1] = (uint8_t)s;
            a[2] = (uint8_t)((uint32_t)s >> 8);
            a[3] = 0;
            if (am_vh_send(AM_VH_PP_BEND_UP, a, 4)) {
                apt.fx.bsent = (int16_t)s;
                apt.fx.bsent_ms = fm1_ms;
                apt.fx.bsent_on = (uint8_t)(s != 0);
            }
        }
    } else if (b && apt.fx.bon && (b->t == AM_BT_WHEEL || b->t == AM_BT_JOG)) {
        /* the acceleration: steps a second = speed x (1/4 + 15/4 x^2), x how far it is bent past the dead zone (0..1) */
        int32_t v = apt.fx.b, av = v < 0 ? -v : v;
        uint32_t dt = fm1_ms - apt.fx.b_ms, x, x2, sp = b->t == AM_BT_WHEEL ? b->b : b->e, n = 0;
        apt.fx.b_ms = fm1_ms;
        dt = dt > 50u ? 50u : dt;
        x = (uint32_t)(av - AM_PP_BDEAD) * 256u / (8192u - AM_PP_BDEAD);
        x = x > 256u ? 256u : x;
        x2 = x * x;                                     /* (0..65536) */
        apt.fx.bacc += sp * (250u + 3750u * x2 / 65536u) * dt;
        while (apt.fx.bacc >= 1000000u && n < 4u) {     /* (1 000 000: one step) */
            apt.fx.bacc -= 1000000u;
            n++;
            if (b->t == AM_BT_WHEEL) {
                am_hid_push(0, 0, 0, b->a ? 0 : (v > 0 ? 1 : -1), b->a ? (v > 0 ? 1 : -1) : 0);
            } else if (am_hq_w - am_hq_r <= AM_HQ - 4u) {
                if (v > 0)
                    am_pp_tap(b->a, b->b);
                else
                    am_pp_tap(b->c, b->d);
            }
        }
        if (apt.fx.bacc >= 1000000u)
            apt.fx.bacc = 999999u;                      /* (no backlog) */
    }
}

/* the PATCH button, the PATCH pages' own controls (am_ctrl_event, MIDI CTRL); 1 = taken */
static int am_pp_event(const am_ev_t *e)
{
    int here = am.page == AM_PG_PATCH;
    if (e->kind == AM_EV_BTN && e->id == AM_B_PATCH) {
        if (e->val) {
            if (am.learn ||
                !(am.page <= AM_PG_FADERS || am.page == AM_PG_MOUSE || am.page == AM_PG_KEYS || am.page == AM_PG_FX || here))
                return 1;
            apt.dn = 1;
            apt.used = 0;
            apt.dn_ms = fm1_ms;
            am.dirty |= AM_D_PADS | AM_D_STRIP | AM_D_FOOT;
        } else if (apt.dn) {
            apt.dn = 0;
            if (!apt.used) {
                if (!here) {
                    am.pret = am.page;
                    am_page_to(AM_PG_PATCH);
                    am_pp_goto(apt.page);
                } else if (fm1_ms - apt.dn_ms < AM_PP_HOLD_MS) {
                    am_pp_step_page(1, 1);              /* a tap: the next page with something */
                }
            }
            am.dirty |= AM_D_PADS | AM_D_STRIP | AM_D_FOOT;
        }
        return 1;
    }
    if (apt.dn) {                                       /* PATCH held: + a pad, + < > */
        if (e->kind == AM_EV_PAD && e->id < 16u) {
            if (e->val) {
                apt.used = 1;
                if (!here) {
                    am.pret = am.page;
                    am_page_to(AM_PG_PATCH);
                }
                am_pp_goto(e->id);
            }
            return 1;
        }
        if (e->kind == AM_EV_BTN && (e->id == AM_B_LEFT || e->id == AM_B_RIGHT)) {
            if (e->val) {
                apt.used = 1;
                if (!here) {
                    am.pret = am.page;
                    am_page_to(AM_PG_PATCH);
                }
                am_pp_step_page(e->id == AM_B_RIGHT ? 1 : -1, 0);
            }
            return 1;
        }
        if (e->kind == AM_EV_BTN && (e->id == AM_B_OCT_UP || e->id == AM_B_OCT_DN)) {   /* the knobs alone, or the page */
            if (e->val) {
                apt.used = 1;
                if (!here) {
                    am.pret = am.page;
                    am_page_to(AM_PG_PATCH);
                }
                apt.kgrid = (uint8_t)(e->id == AM_B_OCT_UP);
                am.dirty = AM_D_ALL;
            }
            return 1;
        }
    }
    if (!here)
        return 0;
    if (e->kind == AM_EV_PAD && e->id < 16u) {
        am_pp_pad(e->id, e->val > 0 ? (uint32_t)e->val : 0u);
        return 1;
    }
    if (e->kind == AM_EV_ENC && e->id < 8u) {
        am_pp_knob(e->id, e->val);
        return 1;
    }
    if (e->kind == AM_EV_FADER && e->id < 4u)          /* (faders) set there: its action; else the fader bank's */
        return am_pp_fader(e->id, e->val);
    if (e->kind == AM_EV_BEND)                          /* (faders) set there: DRAG, WHEEL, JOG; else pitch bend */
        return am_pp_bend(e->val);
    if (e->kind == AM_EV_BTN) {
        switch (e->id) {
        case AM_B_LEFT:
        case AM_B_RIGHT:                                /* (a COMPANION page: Companion's pages; PATCH + < >: ours) */
            if (e->val && am_pp_comp_page(apt.page))
                am_pp_comp(AM_V2T_PRESS, e->id == AM_B_RIGHT ? 1 : -1, 7, apt.page, 0);
            else if (e->val)
                am_pp_step_page(e->id == AM_B_RIGHT ? 1 : -1, 0);
            return 1;
        case AM_B_KNOB_BANK:
        case AM_B_FADER_BANK:
            if (e->val)
                am_page_to(e->id == AM_B_KNOB_BANK ? AM_PG_KNOBS : AM_PG_FADERS);
            return 1;
        case AM_B_PARA:                                 /* PARA: the knob side last shown; FX: the FX pages (FX tapped
        case AM_B_FX:                                    * there: back here); am_personality.c */
            return 0;
        case AM_B_SEQ_REC:                              /* held + a drag knob turned: its spot saved */
            apt.rec_dn = e->val != 0;
            apt.ksaved = 0;
            return 1;
        case AM_B_SEQ:
        case AM_B_SEQ_PLAY:
        case AM_B_BT:
            return 1;                                   /* (nothing here yet) */
        default:
            return 0;
        }
    }
    return 0;
}

/* ---- the helper link (am_hid.h AM_VH_PP_*) ---- */
/* the page shown here, to the helper's open editor (AM_VH_SELECT_UP 8 page sub): its tab follows. When it changes, and
 * once when the editor opens (or the link comes back); MIDI CTRL only (the DAW personality has no tab there) */
static void am_page_upload(void)
{
    uint32_t sub = 0, sig;
    uint8_t a[3];
    if (!amm.linked || !amm.editor) {
        amm.page_up = 0;
        return;
    }
    if (am.pers != AM_P_DUMB)
        return;
    if (am.page == AM_PG_KNOBS)
        sub = am.kbank;
    else if (am.page == AM_PG_FADERS)
        sub = am.fbank;
    else if (am.page == AM_PG_FX)
        sub = amm.fx_page;
    else if (am.page == AM_PG_PATCH)
        sub = apt.page;
    sig = ((uint32_t)am.page << 8 | sub) + 1u;
    if (sig == amm.page_up)
        return;
    a[0] = 8;
    a[1] = am.page;
    a[2] = (uint8_t)sub;
    if (am_vh_send(AM_VH_SELECT_UP, a, 3))             /* (the ring full: again next time) */
        amm.page_up = (uint16_t)sig;
}
static void am_pp_link_up(void)                         /* the link came up: what the SMK keeps, its titles' CRC */
{
    apt.up_info = 1;
}
/* AM_VH_PP_SPOT_AT run ok x y (16-bit, 0..32767): the run waiting on AM_SO_SPOT goes on, the pointer there */
static void am_pp_spot_at(const uint8_t *m)
{
    uint32_t i = m[2], x = (uint32_t)m[4] | (uint32_t)m[5] << 8, y = (uint32_t)m[6] | (uint32_t)m[7] << 8;
    am_prun_t *r;
    if (i & 0x80u) {                                    /* a drag knob's spot */
        if ((i & 7u) == apt.kd.k)
            am_pp_kd_at(m[3], x, y);
        return;
    }
    if (i >= AM_PP_RUNS || !apt.run[i].on || !apt.run[i].spot)
        return;
    r = &apt.run[i];
    if (!m[3] || x > 32767u || y > 32767u) {
        am_say("WINDOW NOT FOUND", 0);
    } else if (r->spot & 2u) {
        r->gx0 = apt.ax;
        r->gy0 = apt.ay;
        r->gx = (uint16_t)x;
        r->gy = (uint16_t)y;
        r->gk = 4;
    } else {
        am_pp_abs(apt.abtn, x, y);
    }
    r->spot = 0;
    r->wait_ms = fm1_ms;
}
static void am_pp_vh_in(const uint8_t *m)
{
    uint32_t pg = m[2] % AM_PP_PAGES, i, n, ok;
    switch (m[0]) {
    case AM_VH_PP_SPOT_AT:
        am_pp_spot_at(m);
        return;
    case AM_VH_PP_GET:
        if (m[2] & 1u) {
            apt.up_pads = ~(uint64_t)0;
            apt.up_knobs = 0xFFFFu;
            apt.up_seqs = ~(uint64_t)0;
            apt.up_ped = 0xFFFFu;
            apt.fx.up = (1u << AM_PP_FSETS) - 1u;      /* (faders) */
        }
        if (m[2] & 2u)
            apt.up_st = 0;
        apt.up_info = 1;
        break;
    case AM_VH_PP_PADS: {                               /* page, first, n (1..4), n x 12 */
        uint32_t first = m[3];
        n = m[4] > 4u ? 4u : m[4];
        if (first == AM_PP_PED) {                       /* (v13) the page's pedal: first 16, n 1 */
            if (m[2] < AM_PP_PAGES && n == 1u && am_pp_pad_ok((const am_ppad_t *)(m + 5))) {
                if (memcmp(am_pp_ped(pg), m + 5, AM_XT_PPAD)) {
                    memcpy(am_pp_ped(pg), m + 5, AM_XT_PPAD);
                    amm.tt_ms = fm1_ms | 1u;            /* (kept with the titles) */
                }
                apt.sets++;
            } else {
                apt.refused++;
            }
            if (m[2] < AM_PP_PAGES)
                apt.up_ped |= (uint16_t)(1u << pg);
            break;
        }
        ok = m[2] < AM_PP_PAGES && first + n <= AM_PP_PADS && n;
        for (i = 0; i < n && ok; i++)
            ok = am_pp_pad_ok((const am_ppad_t *)(m + 5 + 12u * i));
        if (ok) {
            memcpy(&apt.pg[pg].pad[first], m + 5, 12u * n);
            apt.pg_ms = fm1_ms | 1u;
            apt.sets++;
        } else {
            apt.refused++;
        }
        for (i = first / 4u; i <= (first + (n ? n - 1u : 0u)) / 4u && i < 4u; i++)
            apt.up_pads |= (uint64_t)1u << (pg * 4u + i);   /* (back as kept: what was refused too) */
        am.dirty |= AM_D_CARDS | AM_D_PADS | AM_D_STRIP;
        break;
    }
    case AM_VH_PP_FADERS:                               /* (faders) set, 4 x 7, 4 x 6 titles, the bend 7 */
        ok = m[2] < AM_PP_FSETS;
        for (i = 0; i < AM_PP_FADERS && ok; i++)
            ok = am_pp_fader_ok((const am_pfader_t *)(m + 3 + 7u * i)) && am_pp_ftitle_ok((const char *)(m + 31 + 6u * i));
        ok = ok && am_pp_bend_ok((const am_pbend_t *)(m + 55));
        if (ok) {
            memcpy(apt.fd[m[2]], m + 3, 7u * AM_PP_FADERS);
            memcpy(apt.ft[m[2]], m + 31, AM_PP_FTN * AM_PP_FADERS);
            memcpy(&apt.bend[m[2]], m + 55, 7u);
            apt.pl_ms = fm1_ms | 1u;
            apt.sets++;
            apt.fx.pick = 0;
            if (am.page == AM_PG_PATCH)
                apt.fx.get_up = 0xFFFFu;                /* (the helper asked for this page's levels again) */

        } else {
            apt.refused++;
        }
        if (m[2] < AM_PP_FSETS)
            apt.fx.up |= 1u << m[2];
        am.dirty |= AM_D_STRIP;
        break;
    case AM_VH_PP_FVAL:                                 /* (faders) set, fader, a helper level (0xFF none) */
        am_pp_fval(m[2], m[3], m[4]);
        return;
    case AM_VH_PP_KNOBS:                                /* page, 8 x 7 */
        ok = m[2] < AM_PP_PAGES;
        for (i = 0; i < AM_PP_KNOBS && ok; i++)
            ok = am_pp_knob_ok((const am_pknob_t *)(m + 3 + 7u * i));
        if (ok) {
            memcpy(apt.pg[pg].knob, m + 3, 7u * AM_PP_KNOBS);
            apt.pg_ms = fm1_ms | 1u;
            apt.sets++;
        } else {
            apt.refused++;
        }
        apt.up_knobs |= (uint16_t)(1u << pg);
        am.dirty |= AM_D_CARDS | AM_D_PADS;
        break;
    case AM_VH_PP_SEQ: {                                /* sequence, 16 x 3 */
        uint32_t s = m[2] % AM_PP_SEQS;
        ok = m[2] < AM_PP_SEQS;
        for (i = 0; i < AM_PP_STEPS && ok; i++)
            ok = am_pp_step_ok((const am_pstep_t *)(m + 3 + 3u * i));
        if (ok) {
            memcpy(apt.pool[s], m + 3, 3u * AM_PP_STEPS);
            apt.pl_ms = fm1_ms | 1u;
            apt.sets++;
        } else {
            apt.refused++;
        }
        apt.up_seqs |= (uint64_t)1u << s;
        break;
    }
    case AM_VH_PP_ACT: {                                /* slot, plugin_id NUL action_id NUL (empty: cleared) */
        char t[2][AM_V2_ID];
        uint32_t lp = 0, la = 0;
        if (m[2] >= AM_PP_ACTS)
            break;
        memset(t, 0, sizeof t);
        if (m[3]) {
            lp = am_v2_id(m + 3, AM_VH_N - 3u);
            la = lp ? am_v2_id(m + 3 + lp, AM_VH_N - 3u - lp) : 0u;
            if (!la)
                break;
            memcpy(t[0], m + 3, lp);
            memcpy(t[1], m + 3 + lp, la);
        }
        if (memcmp(apt.act[m[2]], t, sizeof t)) {
            memcpy(apt.act[m[2]], t, sizeof t);
            apt.st_ms = fm1_ms | 1u;                    /* (saved with the titles) */
            apt.up_info = 1;
            am.dirty |= AM_D_CARDS | AM_D_PADS;
        }
        break;
    }
    case AM_VH_PP_STITLES: {                            /* first (16-bit), n (1..7), n x 8: A-Z 0-9 space, 0-padded */
        uint32_t first = am_pp_u16(m + 2), k;
        n = m[4] > 7u ? 7u : m[4];
        if (first + n > AM_PP_PAGES * AM_PP_SLOTS)
            break;
        for (i = 0; i < n; i++) {
            char t[AM_PP_TN];
            const uint8_t *s = m + 5 + AM_PP_TN * i;
            for (k = 0; k < AM_PP_TN; k++) {
                uint8_t c = s[k];
                if (c >= 'a' && c <= 'z')
                    c = (uint8_t)(c - 32);
                t[k] = (char)((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || !c ? c : ' ');
            }
            for (k = 0; k < AM_PP_TN; k++)              /* (after a 0: 0s) */
                if (!t[k])
                    memset(t + k, 0, AM_PP_TN - k);
            for (k = AM_PP_TN; k > 0u && (t[k - 1u] == ' ' || !t[k - 1u]); k--)
                t[k - 1u] = 0;                          /* (trailing spaces: off) */
            if (memcmp(apt.st[first + i], t, AM_PP_TN)) {
                memcpy(apt.st[first + i], t, AM_PP_TN);
                apt.st_ms = fm1_ms | 1u;
            }
        }
        apt.up_info = 1;
        am.dirty |= AM_D_CARDS | AM_D_STRIP;
        break;
    }
    default:
        break;
    }
}
/* one report up per poll while the ring has room: the info, the pad blocks, the knobs, the sequences, the titles */
static void am_pp_upload(void)
{
    uint8_t a[60];
    uint32_t i;
    if (!amm.linked || am_vq_w - am_vq_r >= AM_VQ / 2u)
        return;
    if (apt.up_info) {
        uint32_t c = am_pp_st_crc();
        a[0] = apt.page;
        a[1] = apt.st_ok;
        a[2] = (uint8_t)c;
        a[3] = (uint8_t)(c >> 8);
        a[4] = (uint8_t)(c >> 16);
        a[5] = (uint8_t)(c >> 24);
        a[6] = am.page == AM_PG_PATCH;
        a[7] = AM_PP_VER;
        c = am_pp_act_crc();                            /* (V2: the plugin action slots; an older helper reads 8) */
        a[8] = (uint8_t)c;
        a[9] = (uint8_t)(c >> 8);
        a[10] = (uint8_t)(c >> 16);
        a[11] = (uint8_t)(c >> 24);
        if (am_vh_send(AM_VH_PP_INFO_UP, a, 12))
            apt.up_info = 0;
        return;
    }
    if (apt.up_pads) {
        for (i = 0; i < 64u && !((apt.up_pads >> i) & 1u); i++)
            ;
        a[0] = (uint8_t)(i / 4u);
        a[1] = (uint8_t)((i % 4u) * 4u);
        a[2] = 4;
        memcpy(a + 3, &apt.pg[i / 4u].pad[(i % 4u) * 4u], 48);
        if (am_vh_send(AM_VH_PP_PADS_UP, a, 51))
            apt.up_pads &= ~((uint64_t)1u << i);
        return;
    }
    if (apt.up_ped) {                                   /* (v13) a page's pedal: first 16, n 1 */
        for (i = 0; i < 16u && !((apt.up_ped >> i) & 1u); i++)
            ;
        a[0] = (uint8_t)i;
        a[1] = AM_PP_PED;
        a[2] = 1;
        memcpy(a + 3, am_pp_ped(i), AM_XT_PPAD);
        if (am_vh_send(AM_VH_PP_PADS_UP, a, 3u + AM_XT_PPAD))
            apt.up_ped &= (uint16_t)~(1u << i);
        return;
    }
    if (apt.up_knobs) {
        for (i = 0; i < 16u && !((apt.up_knobs >> i) & 1u); i++)
            ;
        a[0] = (uint8_t)i;
        memcpy(a + 1, apt.pg[i].knob, 56);
        if (am_vh_send(AM_VH_PP_KNOBS_UP, a, 57))
            apt.up_knobs &= (uint16_t)~(1u << i);
        return;
    }
    if (apt.fx.up) {                                    /* (faders) a set: set, 4 x 7, 4 x 6, the bend 7 */
        for (i = 0; i < AM_PP_FSETS && !((apt.fx.up >> i) & 1u); i++)
            ;
        a[0] = (uint8_t)i;
        memcpy(a + 1, apt.fd[i], 7u * AM_PP_FADERS);
        memcpy(a + 29, apt.ft[i], AM_PP_FTN * AM_PP_FADERS);
        memcpy(a + 53, &apt.bend[i], 7u);
        if (am_vh_send(AM_VH_PP_FADERS_UP, a, 60))
            apt.fx.up &= ~(1u << i);
        return;
    }
    if (apt.up_seqs) {
        for (i = 0; i < 64u && !((apt.up_seqs >> i) & 1u); i++)
            ;
        a[0] = (uint8_t)i;
        memcpy(a + 1, apt.pool[i], 48);
        if (am_vh_send(AM_VH_PP_SEQ_UP, a, 49))
            apt.up_seqs &= ~((uint64_t)1u << i);
        return;
    }
    if (apt.up_st < AM_PP_PAGES * AM_PP_SLOTS) {
        uint32_t n = AM_PP_PAGES * AM_PP_SLOTS - apt.up_st;
        n = n > 7u ? 7u : n;
        a[0] = (uint8_t)apt.up_st;
        a[1] = (uint8_t)(apt.up_st >> 8);
        a[2] = (uint8_t)n;
        memcpy(a + 3, apt.st[apt.up_st], AM_PP_TN * n);
        if (am_vh_send(AM_VH_PP_STITLES_UP, a, 3u + AM_PP_TN * n))
            apt.up_st = (uint16_t)(apt.up_st + n >= AM_PP_PAGES * AM_PP_SLOTS ? 0xFFFFu : apt.up_st + n);
    }
}
static void am_pp_poll(void)
{
    am_pp_run_poll();
    am_pp_fpoll();                                      /* (faders) */

    if (apt.pg_ms && (int32_t)(fm1_ms - apt.pg_ms) >= (int32_t)AM_PP_SAVE_MS) {
        apt.pg_ms = 0;
        am_pp_save(AM_PPR_PAGES);
    }
    if (apt.pl_ms && (int32_t)(fm1_ms - apt.pl_ms) >= (int32_t)AM_PP_SAVE_MS) {
        apt.pl_ms = 0;
        am_pp_save(AM_PPR_POOL);
    }
    if (apt.st_ms && (int32_t)(fm1_ms - apt.st_ms) >= (int32_t)AM_PP_SAVE_MS) {
        apt.st_ms = 0;
        am_pp_save_titles();
    }
    if (apt.last_ms && fm1_ms - apt.last_ms >= 3000u) {
        apt.last_ms = 0;
        am.dirty |= AM_D_STRIP | AM_D_FOOT;
    }
    if (am_v2.said) {                                   /* (V2) a trigger's result not SUCCESS: said */
        static const char *const R[] = {"PLUGIN OK", "PLUGIN FAILED", "PLUGIN BUSY", "PLUGIN UNAVAILABLE",
                                        "PLUGIN BAD PARAMS", "PLUGIN TIMEOUT", "PLUGIN UNSUPPORTED"};
        am_v2.said = 0;
        am_say(R[am_v2.said_code <= AM_V2R_UNSUPPORTED ? am_v2.said_code : AM_V2R_FAILED], 0);
    }
    if (am_v2.fb_new) {                                 /* (V2) FEEDBACK: the cards and the LEDs */
        am_v2.fb_new = 0;
        am.dirty |= AM_D_CARDS | AM_D_PADS;
    }
    if (apt.kd.on && fm1_ms - apt.kd.ms >= (apt.kd.wait ? AM_PP_SPOT_MS : am_mouse_rel_ms())) {
        if (apt.kd.wait)
            am_say("NO WINDOW ANSWER", 0);
        am_pp_kd_end();                                 /* (the release time after the last detent) */
    }
    am_pp_upload();
}

/* ---- the screen: the knob cards, the header, the strip, the footer, the pads ---- */
static void am_pp_cards(am_card_t *out)
{
    uint32_t i;
    for (i = 0; i < 8u; i++) {
        const am_pknob_t *k = &apt.pg[apt.page].knob[i];
        char t[AM_PP_TN + 1], v[16], u[8];
        static const char *const AX[AM_KA_N] = {"MOUSE X", "MOUSE Y", "WHEEL", "H WHEEL"};
        v[0] = u[0] = 0;
        switch (k->t) {
        case AM_KT_CC:
            str_cpy(v, "CC", sizeof v);
            fmt_int(v + 2, k->a);
            fmt_int(u, apt.kv[apt.page][i]);
            break;
        case AM_KT_MOUSE:
            str_cpy(v, AX[k->a % AM_KA_N], sizeof v);
            break;
        case AM_KT_CWMIDI:
            str_cpy(v, "CW CC", sizeof v);
            fmt_int(v + 5, k->a);
            break;
        case AM_KT_CWKEY:
            am_pp_key_name(k->a, k->b, v, sizeof v);
            str_cpy(u, "CW", sizeof u);
            break;
        case AM_KT_MDRAG:
        case AM_KT_CDRAG:
        case AM_KT_CSNAP:
            str_cpy(v, k->t == AM_KT_MDRAG ? "DRAG" : k->t == AM_KT_CDRAG ? "CLK DRAG" : "SNAP", sizeof v);
            str_cpy(u, k->a ? "UP DN" : "L R", sizeof u);
            break;
        case AM_KT_ACTION:
            am_pp_act_name(k->a, v, sizeof v);
            break;
        case AM_KT_COMP:
            str_cpy(v, am_v2.look[AM_PP_PADS + i].text[0] ? am_v2.look[AM_PP_PADS + i].text : "COMPANION", sizeof v);
            break;
        default:
            str_cpy(v, "-", sizeof v);
            break;
        }
        am_card_set(&out[i], "", v, u, -1, k->t == AM_KT_NONE);
        out[i].label[0] = 'K';
        out[i].label[1] = (char)('1' + i);
        out[i].label[2] = 0;
        out[i].kind = AM_CK_FX;
        out[i].hot = (uint8_t)(am.khot_ms[i] != 0);
        am_pp_title(apt.page, AM_PP_PADS + i, t);
        if (t[0]) {
            str_cpy(out[i].title, t, sizeof out[i].title);
            out[i].tcol = am_tt_rgb(k->col ? k->col - 1u : apt.page);
        }
    }
}
/* the knobs big (apt.kgrid): the BANNER metal knob per card (am_ui.c am_draw_kgrid); its title, or K1..K8 on top.
 * A CC: the arc its value, the value and its CC under the knob; anything else endless: the needle turns, what it does
 * under it */
static void am_pp_kcards(am_card_t *out)
{
    uint32_t i;
    am_pp_cards(out);
    for (i = 0; i < 8u; i++) {
        const am_pknob_t *k = &apt.pg[apt.page].knob[i];
        am_card_t *c = &out[i];
        char v[8];
        c->hot = 0;
        c->tcol = 0;
        if (k->t == AM_KT_CC) {
            str_cpy(c->cc, c->val, sizeof c->cc);       /* "CC20" */
            fmt_int(v, apt.kv[apt.page][i]);
            str_cpy(c->val, v, sizeof c->val);
            c->unit[0] = 0;
            c->ratio = (int16_t)(apt.kv[apt.page][i] * 1000 / 127);
            c->kind = AM_CK_KNOB;
        } else {
            c->ratio = (int16_t)(k->t ? apt.kpos[i] * 1000 / 127 : -1);
            c->kind = AM_CK_ENDLESS;
        }
    }
}
static void am_pp_head(char *b, uint32_t n)             /* "PATCH 3" (a named page: am_ui.c draws the name) */
{
    str_cpy(b, "PATCH ", n);
    fmt_int(b + str_len(b), (int32_t)apt.page + 1);
}
static const char *am_pp_strip(void)
{
    if (apt.dn)
        return "PATCH + PAD: PAGE   + < >: PREV NEXT";
    if (apt.last_ms)
        return apt.last;
    return am_pp_comp_page(apt.page) ? "COMPANION   < > ITS PAGES" : "PADS: ACTIONS   K1-K8   < > PAGES";
}
static const char *am_pp_foot(void)                     /* (the pads fill the strip's room: its lines are here) */
{
    if (apt.dn)
        return am_pp_strip();                           /* PATCH held: the map's help */
    if (apt.last_ms)
        return apt.last;                                /* the last pad fired, 3 s */
    if (am_pp_comp_page(apt.page))
        return !amm.linked ? "NO HELPER (APPS)  PATCH: NEXT" : am_v2.on && (am_v2.hcaps & AM_V2C_COMP) ?
               "< > COMPANION PAGES  PATCH: NEXT" : "NO COMPANION LINK  PATCH: NEXT";
    return amm.linked ? "PATCH: NEXT  KNOB/FADER BANK: BACK" : "NO HELPER (APPS)  PATCH: NEXT";
}
static void am_pp_pad_led(uint32_t p, uint8_t *rgb)     /* a pad's LED on the PATCH pages (or the map, PATCH held) */
{
    uint32_t c;
    const uint8_t *k;
    rgb[0] = rgb[1] = rgb[2] = 0;
    if (apt.dn) {                                       /* the map: this page white, pages with something coloured */
        if (p == apt.page) {
            rgb[0] = rgb[1] = rgb[2] = 220;
        } else if (am_pp_page_used(p)) {
            rgb[0] = AM_PAD_RGB[p][0];
            rgb[1] = AM_PAD_RGB[p][1];
            rgb[2] = AM_PAD_RGB[p][2];
        }
        return;
    }
    if (!apt.pg[apt.page].pad[p].t)
        return;
    if (apt.pg[apt.page].pad[p].t == AM_PK_COMP) {     /* COMPANION: its button's colour (pressed: white) */
        const am_v2_look_t *l = &am_v2.look[p];
        int pr = ((apt.held >> p) & 1u) || l->on;
        rgb[0] = pr ? 240u : l->rgb[0];
        rgb[1] = pr ? 240u : l->rgb[1];
        rgb[2] = pr ? 240u : l->rgb[2];
        return;
    }
    if ((apt.held >> p) & 1u || ((apt.latch[apt.page] >> p) & 1u) ||
        (apt.pg[apt.page].pad[p].t == AM_PK_ACTION && am_pp_act_led(apt.pg[apt.page].pad[p].a))) {
        rgb[0] = rgb[1] = rgb[2] = 240;
        return;
    }
    c = apt.pg[apt.page].pad[p].col;
    k = AM_PAD_RGB[c ? c - 1u : p];
    rgb[0] = k[0];
    rgb[1] = k[1];
    rgb[2] = k[2];
}
