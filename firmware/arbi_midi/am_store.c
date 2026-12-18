/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the settings record in the flash.
 *   Version 13 (1024 B, 1012 used): the knob and fader bank shown, the last program number; per knob (4 banks x 8)
 *   its CC, mode (ABSOLUTE / RELATIVE / CW-CCW), relative format, step (DYNAMIC / FIXED), CW and CCW CC number and
 *   value, title (8 characters) and card (v12); per fader (4 banks x 4) its CC and title; the Mouse Mode settings
 *   (curve, release time, scroll speed, Y inverted), pads (action, mode, assigned) and FX pages (per knob slot its
 *   behaviour, whether it has a position and in which mode; the page shown); the keybed, DAW FEEDBACK, PAD PORT and
 *   MCU / HUI (v9), the play buttons (v10), the ports and channels (v11), DAW PEDAL (v12), KEYS CH FROM, the arp's
 *   swing, OMNI and SPLIT (v13).
 *   Older records are read and taken over as version 13 (am_rec_migrate_*: the new fields at their defaults; AM_ST_VER
 *   lists what each lacks); the next save writes v13: versions 12..4, 3 (256 B, stage 2b: modes per bank, given to
 *   each knob), 1 and 2 (128 B).
 *
 * Where: AM_ST_LO..AM_ST_HI = 0xF2000..0xF3FFF, two 4 KiB sectors at the top of the SMK-37 map's free window
 * (hal/fm1_flash_map.h: "0xEB000-0xF3FFF free (unlisted), unused"). ARBI MPE uses 0xEB000..0xECFFF of that window
 * for its sound store (FL_SNDOV) and nothing else in it; the stock firmware does not list it. So ARBI MPE's
 * settings, presets and sounds (0x9D000..0xBAFFF, 0xC2000..0xEAFFF, 0xEB000..0xECFFF) are never touched, and
 * switching between ARBI MPE and ARBI MIDI keeps both. Not the head, BTIF, USRTRIM, key_mac, the stock resources
 * (0xF4000..) or the update staging (0xBB000..0xBFFFF): arbi_midi.c asserts it at compile time.
 *
 * How: a log of 1024-byte records, 4 per sector, in two sectors taking turns. A save appends the record after the
 * newest one; a full sector (or the newest record an older, smaller one): the other sector is erased and the record
 * goes to its first slot. At boot the valid record (magic, version, size, CRC-32) with the highest sequence number
 * wins; none: the defaults. A power cut during a save leaves the previous record valid. A save happens only when
 * the content differs from the last one (wear: an erase every 4 changes; saves come seconds apart, after an edit).
 * The records are kept in static buffers (1 KiB each), not on the stack. */

#define AM_ST_LO 0x000F2000u
#define AM_ST_HI 0x000F4000u
#define AM_ST_SEC 0x1000u
#define AM_ST_REC 1024u
#define AM_ST_SLOTS (AM_ST_SEC / AM_ST_REC)
#define AM_ST_V3 256u                                   /* version 3: 256-byte records, 16 per sector */
#define AM_ST_OLD 128u                                  /* versions 1, 2: 128-byte records, 32 per sector */
#define AM_ST_MAGIC 0x3153414Du                         /* "MAS1" little-endian: ARBI MIDI settings */
#define AM_ST_VER 13u                                   /* (12: keys channel from the SMK, no swing; 11: every knob's card full; 10: one port per source, ch 1; 9: no play buttons; 8: no keybed; 7: no FX pages; 6: no pad modes; 5: no pads;
                                                         * 4: no mouse settings) */
#define AM_KBANKS 4u
#define AM_FBANKS 4u
#define AM_NAME_N 8u                                    /* a title: up to 8 characters, 0-padded (no 0 at 8) */
/* a knob bank's mode, named and ordered as SMB's MIDI Dial "Behaviour" (absolute, relative, CW / CCW) */
enum { AM_KM_ABS, AM_KM_REL, AM_KM_CW, AM_KM_N };
/* stage 2r: what a knob's card shows: the full card, its title only, or (CW / CCW) one knob instead of the two lines */
enum { AM_KD_FULL, AM_KD_TITLE, AM_KD_KNOB, AM_KD_N };
/* stage 2s: the sustain pedal in DAW MODE: OFF (CC 64, as in the other modes) or a DAW function; TAP (the press does
 * it) or MOMENTARY (held: on; let go: off again, PLAY / STOP: plays while held) */
enum { AM_DP_OFF, AM_DP_PLAYSTOP, AM_DP_PLAY, AM_DP_STOP, AM_DP_REC, AM_DP_CYCLE, AM_DP_MARKER, AM_DP_CLICK, AM_DP_UNDO,
       AM_DP_SAVE, AM_DP_DROP, AM_DP_N };
enum { AM_DPM_TAP, AM_DPM_MOMENT, AM_DPM_N };
#define AM_DP_MKF 75u                                  /* (v13) DAW PEDAL past AM_DP_DROP: any Mackie button, AM_DP_N + its
                                                         * function (am_proto_mcu.c AM_MKF_*: AM_MKF_N of them) */
#define AM_DP_ALL (AM_DP_N + AM_DP_MKF)
/* v13: KEYS CH FROM, who picks the keybed's MIDI channel: the SMK (GLOBE + keys 48-63 on the fly, the SCALE page, the
 * GLOBAL page, the Deck) or the HOST (the SMK CTRL Deck alone; the SMK's own ways are refused) */
enum { AM_KCHM_SMK, AM_KCHM_HOST, AM_KCHM_N };
#define AM_SWING_MAX 25u                                /* the arp's swing: 0..25 = 50..75 % (the 2nd step of a pair late) */
/* v13: OMNI (MIDI CTRL): off, or the channel group the keys play on all at once (faders 1-4: CC 7 VOLUME of 4 of them) */
enum { AM_OM_OFF, AM_OM_1_4, AM_OM_5_8, AM_OM_9_12, AM_OM_13_16, AM_OM_1_8, AM_OM_9_16, AM_OM_N };
/* v13: SPLIT (MIDI CTRL): off, or the keybed in two zones from a split key up: SINGLE lower ch 1 / upper ch 2, 4 CH
 * lower ch 1-4 / upper ch 5-8 (each zone layered, as OMNI); OMNI and SPLIT exclude each other */
enum { AM_SPL_OFF, AM_SPL_SINGLE, AM_SPL_4CH, AM_SPL_N };
/* relative formats: signed bit (SMB "Relative (Scrub / Jog)", its default relative), binary offset (SMB "Relative
 * CC 63/64/65"), 2's complement (not in SMB: Cubase's other relative CC format) */
enum { AM_RF_SB, AM_RF_BIN, AM_RF_2C, AM_RF_N };
enum { AM_MC_FINE, AM_MC_NORMAL, AM_MC_FAST, AM_MC_N };   /* a Mouse Mode curve (pointer; scroll: SLOW NORMAL FAST) */
enum { AM_PA_HOVER, AM_PA_CLICK, AM_PA_RIGHT, AM_PA_DOUBLE, AM_PA_N };   /* a Mouse Mode pad's action (bits 0..1) */
#define AM_PA_WIN 0x80u                                 /* .. its position mode: set WINDOW (relative to the window it
                                                         * was saved in), clear ABSOLUTE (the screen) */

/* v9, the keybed (MIDI CTRL, am_keys.c): a scale, how off-scale keys play, channel, transpose, velocity curves, per-key
 * overrides. Scales as the FM-1's SCL (seq.c SCALE_MASK), in the editor's order */
enum { AM_SC_CHROM, AM_SC_MAJ, AM_SC_NMIN, AM_SC_HMIN, AM_SC_MMIN, AM_SC_DOR, AM_SC_PHR, AM_SC_LYD, AM_SC_MIX, AM_SC_LOC,
       AM_SC_MAJP, AM_SC_MINP, AM_SC_BLUES, AM_SC_WHOLE, AM_SC_N };
enum { AM_KBM_SNAP, AM_KBM_MAP, AM_KBM_MUTE, AM_KBM_N };   /* off-scale key: the nearest (lower on a tie), every key a
                                                           * degree, silent */
enum { AM_VC_LINEAR, AM_VC_SOFT, AM_VC_HARD, AM_VC_FIXED, AM_VC_CUSTOM, AM_VC_N };   /* a velocity curve's preset */
enum { AM_KO_SCALE, AM_KO_NOTE, AM_KO_CC, AM_KO_OFF, AM_KO_N };
enum { AM_FBM_ON, AM_FBM_PALETTE, AM_FBM_OFF, AM_FBM_N };   /* DAW feedback: pad LEDs by level / by palette, none */   /* a key: as the scale plays it, its own note, a CC,
                                                                 * nothing (later: KEY, MULTI) */
#define AM_KB_KEYS 37u
/* v10 (stage 2o), MIDI CTRL's four play buttons (am_play.c): CHORD (a chord per key: its type, DIATONIC the scale's own;
 * its feel: strum / humanize; inversion, voicing, strum time), ARP (pattern, rate, gate, octaves, latch), NOTE REPEAT
 * (rate, gate), SCALE (its on / off: the scale it had); all on USB MIDI clock or their own tempo */
enum { AM_KXO_CHORD = 1, AM_KXO_ARP = 2, AM_KXO_RPT = 4 };   /* am_kx_t.on: which are on */
enum { AM_CT_DIA, AM_CT_MAJ, AM_CT_MIN, AM_CT_DIM, AM_CT_AUG, AM_CT_SUS2, AM_CT_SUS4, AM_CT_7, AM_CT_MAJ7, AM_CT_MIN7,
       AM_CT_N };
enum { AM_FL_BLOCK, AM_FL_UP, AM_FL_DOWN, AM_FL_UPSLOW, AM_FL_ALT, AM_FL_HARP, AM_FL_HUML, AM_FL_HUMH, AM_FL_N };
enum { AM_VO_CLOSE, AM_VO_OPEN, AM_VO_DROP2, AM_VO_N };
enum { AM_AR_UP, AM_AR_DOWN, AM_AR_UPDOWN, AM_AR_RANDOM, AM_AR_PLAYED, AM_AR_UPDNI, AM_AR_REPEAT, AM_AR_N };
                                                        /* (UPDOWN: its ends once (EXCL); UPDNI: twice (INCL)) */
enum { AM_RT_4, AM_RT_8, AM_RT_16, AM_RT_32, AM_RT_4T, AM_RT_8T, AM_RT_16T, AM_RT_32T, AM_RT_N };
#define AM_KX_STRUM_MIN 5u                              /* ms between a strum's notes */
#define AM_KX_STRUM_MAX 100u
#define AM_KX_BPM_MIN 40u
#define AM_KX_BPM_MAX 240u
typedef struct {
    uint8_t on;                                         /* AM_KXO_* */
    uint8_t ctype, feel, inv, voicing, strum;           /* CHORD: AM_CT_*, AM_FL_*, 0..3, AM_VO_*, ms */
    uint8_t arp, rate, gate, aoct, latch;               /* ARP: AM_AR_*, AM_RT_*, 10..100 %, 1..4, 0 / 1 */
    uint8_t bpm;                                        /* the tempo without MIDI clock, 40..240 */
    uint8_t rrate, rgate;                               /* NOTE REPEAT: AM_RT_*, 10..100 % */
    uint8_t lscale;                                     /* SCALE tapped off: the scale it had (AM_SC_*, not CHROMATIC) */
    uint8_t res;                                        /* 0 */
} am_kx_t;
#define AM_KX_WIRE 15u                                  /* (the helper link's KEYBED part 3: all but res) */
_Static_assert(sizeof(am_kx_t) == 16u, "am_kx_t is 16 bytes");
typedef struct {
    uint8_t root, scale, mode, ch;                      /* 0..11 (C..B), AM_SC_*, AM_KBM_*, 0..15 */
    int8_t trans;                                       /* -24..+24 semitones */
    uint8_t vc[2][6];                                   /* velocity curves, [0] keys, [1] pads: preset, FIXED value,
                                                         * CUSTOM's outputs at the inputs 1 43 85 127 (1..127 each) */
    uint8_t ov[AM_KB_KEYS][3];                          /* per key: AM_KO_*, the note / CC, (CC) 0 the velocity, 1 127;
                                                         * both 0 at the release */
} am_kb_t;
_Static_assert(sizeof(am_kb_t) == 128u, "am_kb_t is 128 bytes");

/* stage 2q: where each source goes (ARBI MIDI, ARBI KEYS or both; ARBI MACKIE stays DAW MODE's) */
enum { AM_SRC_KEYS, AM_SRC_BEND, AM_SRC_MODW, AM_SRC_PEDAL, AM_SRC_KNOBS, AM_SRC_FADERS, AM_SRC_PADS, AM_SRC_N };
enum { AM_PT_MIDI, AM_PT_KEYS, AM_PT_BOTH, AM_PT_N };
enum { AM_SCH_BEND, AM_SCH_MODW, AM_SCH_PEDAL, AM_SCH_PADS };
/* version 4: every knob its own mode, format, step, CW / CCW and title; every fader its CC and title (per bank) */
typedef struct {
    uint32_t magic;
    uint16_t ver, size;
    uint32_t seq;
    uint8_t kbank, fbank, pers, flags;                  /* the banks shown (0..3); pers, flags 0 (reserved) */
    uint8_t knob_cc[AM_KBANKS][8];                      /* ABSOLUTE / RELATIVE: the knob's CC */
    uint8_t fader_cc[AM_FBANKS][4];
    uint8_t knob_ch[AM_KBANKS][8];                      /* reserved: channels (0 = ch 1) */
    uint8_t fader_ch[AM_FBANKS][4];
    uint8_t prog;                                       /* the last program change sent, 0..127 */
    uint8_t kmode[AM_KBANKS][8];                        /* AM_KM_* */
    uint8_t kfmt[AM_KBANKS][8];                         /* AM_RF_* (RELATIVE) */
    uint8_t kfix[AM_KBANKS][8];                         /* STEP: 1 FIXED (SMB Step Mode), 0 DYNAMIC (acceleration) */
    uint8_t ccw_cc[AM_KBANKS][8], ccw_val[AM_KBANKS][8];   /* CW-CCW: a detent left sends ccw_cc = ccw_val */
    uint8_t cw_cc[AM_KBANKS][8], cw_val[AM_KBANKS][8];     /*         a detent right sends cw_cc = cw_val */
    char kname[AM_KBANKS][8][AM_NAME_N];                /* the knobs' titles ("" = the default, "CC20") */
    char fname[AM_FBANKS][4][AM_NAME_N];                /* the faders' */
    uint8_t mcurve, mrel10, mscroll, minvy;              /* v5, Mouse Mode: AM_MC_*, the button release (10 ms
                                                         * units, 10..50), AM_MC_* scroll speed, Y inverted */
    uint8_t pad_act[16];                                /* v6, Mouse Mode pads: AM_PA_* | AM_PA_WIN */
    uint8_t pad_on[2];                                  /* v6: the pads with a saved pointer position (the PC
                                                         * helper's pads.ini holds the X Y; this: the LEDs) */
    uint8_t pmode_def;                                  /* v7: a new pad save's mode (0 ABSOLUTE, AM_PA_WIN WINDOW) */
    uint8_t fx_beh[32];                                 /* v8, FX pages: the 128 knob slots's behaviours (AM_FB_*), 2 bits
                                                         * each, slot = page * 8 + knob, slot 0 in bits 0..1 */
    uint8_t fx_set[16], fx_win[16];                     /* v8: per page the slots with a position / in WINDOW mode */
    uint8_t fx_page;                                    /* v8: the FX page shown (0..15) */
    uint8_t fxmode_def;                                 /* v8: a new FX slot save's mode (AM_PA_WIN default, or 0) */
    am_kb_t kb;                                         /* v9: the keybed */
    uint8_t fbmode;                                     /* v9 (stage 2l): DAW FEEDBACK, AM_FB_ON / PALETTE / OFF */
    uint8_t padport;                                    /* v9 (stage 2m): the pads' USB port, 0 ARBI MIDI / 1 KEYS */
    uint8_t mkproto;                                    /* v9 (stage 2m): DAW MODE's protocol, 0 MCU / 1 HUI; v13: 2
                                                         * ABLETON PUSH, 3 FL STUDIO */
    am_kx_t kx;                                         /* v10 (stage 2o): CHORD, ARP, NOTE REPEAT, SCALE */
    uint8_t sport[8];                                   /* v11 (stage 2q): each source's USB port (AM_SRC_*: AM_PT_*); [7] 0.
                                                         * (padport: kept as sport[AM_SRC_PADS] == KEYS for v9 readers) */
    uint8_t sch[4];                                     /* v11: the channels (0 = ch 1) of the bend, the mod wheel, the pedal,
                                                         * the pads (knob_ch, fader_ch, kb.ch: the others') */
    uint8_t kdisp[AM_KBANKS][8];                        /* v12 (stage 2r): each knob's card, AM_KD_* */
    uint8_t dped, dpmode;                               /* v12 (stage 2s): DAW MODE's pedal, AM_DP_*, AM_DPM_* */
    uint8_t kchm, swing, omni;                          /* v13: KEYS CH FROM (AM_KCHM_*), the arp's swing (0..AM_SWING_MAX),
                                                         * OMNI (AM_OM_*) */
    uint8_t split, spoint;                              /* v13: SPLIT (AM_SPL_*), its key (0..36: the upper zone's lowest) */
    uint8_t mkdaw;                                      /* whose button codes DAW MODE's MCU uses (AM_MKD_*); a v13 record
                                                         * from before has 0 here: the Mackie names */
    uint8_t aped;                                       /* ABLETON PUSH's pedal: AM_AP_* | 0x80 MOMENTARY; a record from
                                                         * before has 0 here: PLAY / STOP, TAP */
    uint8_t reserved[AM_ST_REC - 113u - 96u - 128u - 384u - 4u - 19u - 66u - 128u - 2u - 4u - 1u - 16u - 12u - 32u - 2u - 5u - 1u - 1u];
    uint32_t crc;                                       /* CRC-32 (IEEE) of every byte before it */
} am_rec_t;
_Static_assert(sizeof(am_rec_t) == AM_ST_REC, "am_rec_t is one 1024-byte slot");
_Static_assert(AM_ST_SEC % AM_ST_REC == 0u && 2u * AM_ST_SEC == AM_ST_HI - AM_ST_LO, "records tile the 2 sectors");

typedef struct {                                        /* version 3 (256 B, stage 2b): the layout read for migration */
    uint32_t magic;
    uint16_t ver, size;
    uint32_t seq;
    uint8_t kbank, fbank, pers, flags;                  /* flags: bit b, knob bank b's steps FIXED */
    uint8_t knob_cc[AM_KBANKS][8];
    uint8_t fader_cc[AM_FBANKS][4];
    uint8_t knob_ch[AM_KBANKS][8];
    uint8_t fader_ch[AM_FBANKS][4];
    uint8_t prog;
    uint8_t kmode[AM_KBANKS];                           /* (per bank) */
    uint8_t kfmt[AM_KBANKS];
    uint8_t ccw_cc[AM_KBANKS][8], ccw_val[AM_KBANKS][8];
    uint8_t cw_cc[AM_KBANKS][8], cw_val[AM_KBANKS][8];
    uint8_t reserved[AM_ST_V3 - 249u - 4u];
    uint32_t crc;
} am_rec_v3_t;
_Static_assert(sizeof(am_rec_v3_t) == AM_ST_V3, "am_rec_v3_t is 256 bytes");

typedef struct {                                        /* versions 1, 2 (128 B): the layout read for migration */
    uint32_t magic;
    uint16_t ver, size;
    uint32_t seq;
    uint8_t kbank, fbank, pers, flags;
    uint8_t knob_cc[AM_KBANKS][8];
    uint8_t fader_cc[AM_FBANKS][4];
    uint8_t knob_ch[AM_KBANKS][8];
    uint8_t fader_ch[AM_FBANKS][4];
    uint8_t prog;                                       /* (v2; v1: 0) */
    uint8_t reserved[AM_ST_OLD - 16u - 32u - 16u - 32u - 16u - 1u - 4u];
    uint32_t crc;
} am_rec_old_t;
_Static_assert(sizeof(am_rec_old_t) == AM_ST_OLD, "am_rec_old_t is 128 bytes");

/* the flash, from the caller (arbi_midi.c: the HAL's guarded erase / program / read; the host test: a NOR model) */
static int am_fl_read(uint32_t off, void *dst, uint32_t n);
static int am_fl_erase(uint32_t off);
static int am_fl_prog(uint32_t off, const void *src, uint32_t n);

static struct {
    am_rec_t cur;                                       /* what the flash holds (or the defaults) */
    int32_t slot;                                       /* its v4 slot 0..7 across both sectors; -1: none / older */
    int32_t sec;                                        /* the sector of the newest record (any version); -1: none */
    uint8_t ok;                                         /* the flash may be used */
    uint32_t saves, erases, fails;
} am_st;
static union { am_rec_t n; am_rec_v3_t v3; am_rec_old_t o; } am_st_buf;   /* load: a record read; save: read back */
static am_rec_t am_st_new;                              /* save: the record written */

static uint32_t am_crc32(const void *p, uint32_t n)
{
    const uint8_t *b = p;
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) {
        c ^= *b++;
        for (k = 0; k < 8u; k++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

static void am_kb_defaults(am_kb_t *k)                  /* CHROMATIC (off), SNAP, ch 1, no transpose, LINEAR curves */
{
    uint32_t c;
    memset(k, 0, sizeof *k);
    for (c = 0; c < 2u; c++) {
        k->vc[c][1] = 100;
        k->vc[c][2] = 1;
        k->vc[c][3] = 43;
        k->vc[c][4] = 85;
        k->vc[c][5] = 127;
    }
}
static int am_kb_ok(const am_kb_t *k)
{
    uint32_t c, i;
    if (k->root > 11u || k->scale >= AM_SC_N || k->mode >= AM_KBM_N || k->ch > 15u || k->trans < -24 || k->trans > 24)
        return 0;
    for (c = 0; c < 2u; c++) {
        if (k->vc[c][0] >= AM_VC_N)
            return 0;
        for (i = 1; i < 6u; i++)
            if (k->vc[c][i] < 1u || k->vc[c][i] > 127u)
                return 0;
    }
    for (i = 0; i < AM_KB_KEYS; i++)
        if (k->ov[i][0] >= AM_KO_N || k->ov[i][1] > 127u || k->ov[i][2] > 1u)
            return 0;
    return 1;
}
static void am_kx_defaults(am_kx_t *x)                  /* all off; DIATONIC, BLOCK, root position, CLOSE, 25 ms; arp UP
                                                         * 1/16 50 % 1 octave no latch; 120 BPM; repeat 1/16 50 %; MAJOR */
{
    memset(x, 0, sizeof *x);
    x->strum = 25;
    x->rate = AM_RT_16;
    x->gate = 50;
    x->aoct = 1;
    x->bpm = 120;
    x->rrate = AM_RT_16;
    x->rgate = 50;
    x->lscale = AM_SC_MAJ;
}
static int am_kx_ok(const am_kx_t *x)
{
    return x->on < 8u && x->ctype < AM_CT_N && x->feel < AM_FL_N && x->inv <= 3u && x->voicing < AM_VO_N &&
           x->strum >= AM_KX_STRUM_MIN && x->strum <= AM_KX_STRUM_MAX && x->arp < AM_AR_N && x->rate < AM_RT_N &&
           x->gate >= 10u && x->gate <= 100u && x->aoct >= 1u && x->aoct <= 4u && x->latch <= 1u &&
           x->bpm >= AM_KX_BPM_MIN && x->bpm <= AM_KX_BPM_MAX && x->rrate < AM_RT_N && x->rgate >= 10u &&
           x->rgate <= 100u && x->lscale >= 1u && x->lscale < AM_SC_N && !x->res;
}
static void am_rec_defaults(am_rec_t *r)
{
    uint32_t b, i;
    uint8_t *p = (uint8_t *)r;
    for (i = 0; i < sizeof *r; i++)
        p[i] = 0;
    for (b = 0; b < AM_KBANKS; b++)
        for (i = 0; i < 8u; i++) {
            r->knob_cc[b][i] = (uint8_t)(20u + 8u * b + i);     /* A 20..27, B 28.., C 36.., D 44.. */
            r->ccw_cc[b][i] = r->knob_cc[b][i];                 /* CW-CCW: the knob's CC, CW 127, CCW 0 */
            r->cw_cc[b][i] = r->knob_cc[b][i];
            r->cw_val[b][i] = 127;
        }
    for (b = 0; b < AM_FBANKS; b++)
        for (i = 0; i < 4u; i++)
            r->fader_cc[b][i] = (uint8_t)(52u + 4u * b + i);    /* A 52..55, B 56.., C 60.., D 64.. */
    /* (kmode ABSOLUTE, kfmt SIGNED BIT, steps DYNAMIC, no titles: 0) */
    r->mcurve = AM_MC_NORMAL;                                   /* Mouse Mode: NORMAL, 200 ms, NORMAL, Y not inverted */
    r->mrel10 = 20;
    r->mscroll = AM_MC_NORMAL;
    r->fxmode_def = AM_PA_WIN;                                  /* FX pages: slots saved in their window */
    am_kb_defaults(&r->kb);
    am_kx_defaults(&r->kx);
    for (i = 0; i < AM_SRC_N; i++)                              /* stage 2q: every source on both ports */
        r->sport[i] = AM_PT_BOTH;
    r->sch[AM_SCH_PADS] = 9;                                    /* (the pads: channel 10) */
    r->dped = AM_DP_PLAYSTOP;                                   /* stage 2s: DAW MODE's pedal PLAY / STOP, TAP */
}

static int am_cc_ok(const uint8_t *p, uint32_t n)
{
    while (n--)
        if (*p++ > 127u)
            return 0;
    return 1;
}
static int am_name_ok(const char *p, uint32_t n)        /* titles: A-Z 0-9 space, then 0s */
{
    uint32_t i, end = 0;
    for (i = 0; i < n; i++) {
        char c = p[i];
        if (i % AM_NAME_N == 0u)
            end = 0;
        if (!c) {
            end = 1;
        } else if (end || !((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ')) {
            return 0;
        }
    }
    return 1;
}
static int am_below(const uint8_t *p, uint32_t n, uint32_t lim)
{
    while (n--)
        if (*p++ >= lim)
            return 0;
    return 1;
}
static int am_pad_act_ok(const uint8_t *p, int modes)   /* each: an action, (v7) the mode bit, nothing else */
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if ((p[i] & ~((modes ? AM_PA_WIN : 0u) | 3u)) || (p[i] & 3u) >= AM_PA_N)
            return 0;
    return 1;
}
/* a 1024-byte record of version 8, 7, 6, 5 or 4 (v7: no FX pages, v6: no pad modes, v5: no pads, v4: no mouse
 * settings; am_rec_migrate_v45) */
static int am_rec_v45_valid(const am_rec_t *r, uint32_t ver)
{
    if (r->magic != AM_ST_MAGIC || r->ver != ver || r->size != AM_ST_REC || r->crc != am_crc32(r, AM_ST_REC - 4u))
        return 0;
    if (r->kbank >= AM_KBANKS || r->fbank >= AM_FBANKS || r->prog > 127u)
        return 0;
    if (ver >= 5u && (r->mcurve >= AM_MC_N || r->mscroll >= AM_MC_N || r->minvy > 1u || r->mrel10 < 10u ||
                      r->mrel10 > 50u))
        return 0;
    if (ver >= 6u && !am_pad_act_ok(r->pad_act, ver >= 7u))
        return 0;
    if (ver >= 8u && (r->fx_page > 15u || (r->fxmode_def != 0u && r->fxmode_def != AM_PA_WIN)))
        return 0;
    if (ver >= 7u && r->pmode_def != 0u && r->pmode_def != AM_PA_WIN)
        return 0;
    if (ver >= 9u && (!am_kb_ok(&r->kb) || r->fbmode >= AM_FBM_N || r->padport > 1u ||
                      r->mkproto > (ver >= 13u ? 7u : 1u)))   /* (v13: + ABLETON PUSH, FL STUDIO; bit 2 HUI) */
        return 0;
    if (ver >= 10u && !am_kx_ok(&r->kx))
        return 0;
    if (ver >= 11u && (!am_below(r->sport, AM_SRC_N, AM_PT_N) || r->sport[7] || !am_below(r->sch, 4u, 16u) ||
                       !am_below(&r->knob_ch[0][0], sizeof r->knob_ch, 16u) ||
                       !am_below(&r->fader_ch[0][0], sizeof r->fader_ch, 16u)))
        return 0;
    if (ver >= 12u && (!am_below(&r->kdisp[0][0], sizeof r->kdisp, AM_KD_N) || r->dped >= (ver >= 13u ? AM_DP_ALL : AM_DP_N) ||
                       r->dpmode >= AM_DPM_N))
        return 0;
    if (ver >= 13u && (r->kchm >= AM_KCHM_N || r->swing > AM_SWING_MAX || r->omni >= AM_OM_N ||
                       r->split >= AM_SPL_N || r->spoint >= AM_KB_KEYS || (r->split && r->omni) || r->mkdaw > 2u))
        return 0;
    return am_below(&r->kmode[0][0], sizeof r->kmode, AM_KM_N) && am_below(&r->kfmt[0][0], sizeof r->kfmt, AM_RF_N) &&
           am_below(&r->kfix[0][0], sizeof r->kfix, 2u) && am_cc_ok(&r->knob_cc[0][0], sizeof r->knob_cc) &&
           am_cc_ok(&r->fader_cc[0][0], sizeof r->fader_cc) &&
           am_cc_ok(&r->ccw_cc[0][0], 4u * sizeof r->ccw_cc) &&   /* (ccw_cc, ccw_val, cw_cc, cw_val) */
           am_name_ok(&r->kname[0][0][0], sizeof r->kname) && am_name_ok(&r->fname[0][0][0], sizeof r->fname);
}
static int am_rec_valid(const am_rec_t *r) { return am_rec_v45_valid(r, AM_ST_VER); }
static int am_rec_v3_valid(const am_rec_v3_t *r)
{
    if (r->magic != AM_ST_MAGIC || r->ver != 3u || r->size != AM_ST_V3 || r->crc != am_crc32(r, AM_ST_V3 - 4u))
        return 0;
    if (r->kbank >= AM_KBANKS || r->fbank >= AM_FBANKS || r->prog > 127u || (r->flags & 0xF0u))
        return 0;
    return am_below(r->kmode, sizeof r->kmode, AM_KM_N) && am_below(r->kfmt, sizeof r->kfmt, AM_RF_N) &&
           am_cc_ok(&r->knob_cc[0][0], sizeof r->knob_cc) && am_cc_ok(&r->fader_cc[0][0], sizeof r->fader_cc) &&
           am_cc_ok(&r->ccw_cc[0][0], 4u * sizeof r->ccw_cc);
}
static int am_rec_old_valid(const am_rec_old_t *r)
{
    if (r->magic != AM_ST_MAGIC || (r->ver != 1u && r->ver != 2u) || r->size != AM_ST_OLD ||
        r->crc != am_crc32(r, AM_ST_OLD - 4u))
        return 0;
    if (r->ver == 2u && (r->kbank >= AM_KBANKS || r->fbank >= AM_FBANKS || r->prog > 127u))
        return 0;
    return am_cc_ok(&r->knob_cc[0][0], sizeof r->knob_cc) && am_cc_ok(&r->fader_cc[0][0], sizeof r->fader_cc);
}

static void am_rec_as_new(am_rec_t *r, uint32_t seq)
{
    r->magic = AM_ST_MAGIC;
    r->ver = AM_ST_VER;
    r->size = AM_ST_REC;
    r->seq = seq;
}
/* a version 9, 8, 7, 6, 5 or 4 record as version 10: everything kept; the KEYS page at its defaults; (v8..4) the keybed,
 * FEEDBACK, PAD PORT, MCU / HUI at their defaults; (v7..4) no FX page slots; (v6..4) new pads' mode ABSOLUTE;
 * (v5, v4) no pads; (v4) the mouse settings at their defaults */
static void am_rec_migrate_v45(am_rec_t *r, const am_rec_t *o)
{
    *r = *o;
    memset(r->reserved, 0, sizeof r->reserved);
    if (o->ver < 13u) {                                 /* (the keys' channel from the SMK, as before; no swing, OMNI off) */
        r->kchm = AM_KCHM_SMK;
        r->swing = 0;
        r->omni = AM_OM_OFF;
        r->split = AM_SPL_OFF;
        r->spoint = 0;
        r->mkdaw = 0;
    }
    if (o->ver < 12u) {
        memset(r->kdisp, 0, sizeof r->kdisp);           /* (every knob's card full; DAW MODE's pedal PLAY / STOP, TAP) */
        r->dped = AM_DP_PLAYSTOP;
        r->dpmode = AM_DPM_TAP;
    }
    if (o->ver < 11u) {                                 /* (every source on both ports, channel 1; the pads 10, or
                                                         * ARBI KEYS where that was chosen) */
        uint32_t i;
        for (i = 0; i < AM_SRC_N; i++)
            r->sport[i] = AM_PT_BOTH;
        r->sport[7] = 0;
        if (o->ver >= 9u && o->padport == 1u)
            r->sport[AM_SRC_PADS] = AM_PT_KEYS;
        memset(r->sch, 0, sizeof r->sch);
        r->sch[AM_SCH_PADS] = 9;
        memset(r->knob_ch, 0, sizeof r->knob_ch);
        memset(r->fader_ch, 0, sizeof r->fader_ch);
    }
    if (o->ver < 10u)
        am_kx_defaults(&r->kx);
    if (o->ver < 9u) {
        am_kb_defaults(&r->kb);
        r->fbmode = AM_FBM_ON;
        r->padport = 0;
        r->mkproto = 0;
    }
    if (o->ver < 8u) {
        memset(r->fx_beh, 0, sizeof r->fx_beh);
        memset(r->fx_set, 0, sizeof r->fx_set);
        memset(r->fx_win, 0, sizeof r->fx_win);
        r->fx_page = 0;
        r->fxmode_def = AM_PA_WIN;
    }
    if (o->ver < 7u)
        r->pmode_def = 0;
    if (o->ver < 6u) {
        memset(r->pad_act, 0, sizeof r->pad_act);
        memset(r->pad_on, 0, sizeof r->pad_on);
    }
    if (o->ver == 4u) {
        r->mcurve = AM_MC_NORMAL;
        r->mrel10 = 20;
        r->mscroll = AM_MC_NORMAL;
        r->minvy = 0;
    }
    am_rec_as_new(r, o->seq);
}
/* a version 3 record as version 4: everything kept; each bank's mode, format and step given to its 8 knobs; no titles */
static void am_rec_migrate_v3(am_rec_t *r, const am_rec_v3_t *o)
{
    uint32_t b, i;
    am_rec_defaults(r);
    am_rec_as_new(r, o->seq);
    r->kbank = o->kbank;
    r->fbank = o->fbank;
    r->prog = o->prog;
    memcpy(r->knob_cc, o->knob_cc, sizeof r->knob_cc);
    memcpy(r->fader_cc, o->fader_cc, sizeof r->fader_cc);
    memcpy(r->ccw_cc, o->ccw_cc, sizeof r->ccw_cc);
    memcpy(r->ccw_val, o->ccw_val, sizeof r->ccw_val);
    memcpy(r->cw_cc, o->cw_cc, sizeof r->cw_cc);
    memcpy(r->cw_val, o->cw_val, sizeof r->cw_val);
    for (b = 0; b < AM_KBANKS; b++)
        for (i = 0; i < 8u; i++) {
            r->kmode[b][i] = o->kmode[b];
            r->kfmt[b][i] = o->kfmt[b];
            r->kfix[b][i] = (uint8_t)((o->flags >> b) & 1u);
        }
}
/* a version 1 / 2 record as version 4: its CC numbers, banks, program kept (v1: bank A, program 0); the knob modes
 * ABSOLUTE, CW-CCW at their defaults (each knob's own CC number, 0 / 127), no titles */
static void am_rec_migrate(am_rec_t *r, const am_rec_old_t *o)
{
    uint32_t b, i;
    am_rec_defaults(r);
    am_rec_as_new(r, o->seq);
    memcpy(r->knob_cc, o->knob_cc, sizeof r->knob_cc);
    memcpy(r->fader_cc, o->fader_cc, sizeof r->fader_cc);
    if (o->ver == 2u) {
        r->kbank = o->kbank;
        r->fbank = o->fbank;
        r->prog = o->prog;
    }
    /* (flags 0: every bank's steps DYNAMIC, the acceleration v1 / v2 had) */
    for (b = 0; b < AM_KBANKS; b++)
        for (i = 0; i < 8u; i++) {
            r->ccw_cc[b][i] = r->knob_cc[b][i];
            r->cw_cc[b][i] = r->knob_cc[b][i];
        }
}

static uint32_t am_slot_off(uint32_t s) { return AM_ST_LO + s * AM_ST_REC; }

static int am_slot_blank(uint32_t s)                    /* (read in 128-byte pieces: no 1 KiB on the stack) */
{
    uint32_t w[AM_ST_OLD / 4u], i, k;
    for (k = 0; k < AM_ST_REC; k += AM_ST_OLD) {
        if (am_fl_read(am_slot_off(s) + k, w, AM_ST_OLD))
            return 0;
        for (i = 0; i < AM_ST_OLD / 4u; i++)
            if (w[i] != 0xFFFFFFFFu)
                return 0;
    }
    return 1;
}

/* at boot: the newest valid record (v4, or an older one migrated), else the defaults */
static void am_store_load(int flash_usable)
{
    uint32_t s, found = 0, newest = 0;
    am_rec_defaults(&am_st.cur);
    am_st.slot = -1;
    am_st.sec = -1;
    am_st.ok = (uint8_t)(flash_usable != 0);
    if (!am_st.ok)
        return;
    for (s = 0; s < 2u * AM_ST_SEC / AM_ST_OLD; s++) {  /* every 128-byte position: a record of any version */
        uint32_t off = AM_ST_LO + s * AM_ST_OLD, rel = off - AM_ST_LO, seq;
        if (am_fl_read(off, &am_st_buf, AM_ST_OLD) || am_st_buf.o.magic != AM_ST_MAGIC)
            continue;
        seq = am_st_buf.o.seq;
        if (found && (int32_t)(seq - newest) <= 0)
            continue;                                   /* (not newer: not read further) */
        if (am_st_buf.o.size == AM_ST_REC && rel % AM_ST_REC == 0u) {
            if (am_fl_read(off, &am_st_buf, AM_ST_REC))
                continue;
            if (am_rec_valid(&am_st_buf.n)) {
                am_st.cur = am_st_buf.n;
                am_st.slot = (int32_t)(rel / AM_ST_REC);
            } else if (am_rec_v45_valid(&am_st_buf.n, 12u) || am_rec_v45_valid(&am_st_buf.n, 11u) ||
                       am_rec_v45_valid(&am_st_buf.n, 10u) || am_rec_v45_valid(&am_st_buf.n, 9u) || am_rec_v45_valid(&am_st_buf.n, 8u) || am_rec_v45_valid(&am_st_buf.n, 7u) ||
                       am_rec_v45_valid(&am_st_buf.n, 6u) ||
                       am_rec_v45_valid(&am_st_buf.n, 5u) ||
                       am_rec_v45_valid(&am_st_buf.n, 4u)) {
                am_rec_migrate_v45(&am_st.cur, &am_st_buf.n);
                am_st.slot = -1;                        /* (the next save: a fresh sector) */
            } else {
                continue;
            }
        } else if (am_st_buf.o.size == AM_ST_V3 && rel % AM_ST_V3 == 0u) {
            if (am_fl_read(off, &am_st_buf, AM_ST_V3) || !am_rec_v3_valid(&am_st_buf.v3))
                continue;
            am_rec_migrate_v3(&am_st.cur, &am_st_buf.v3);
            am_st.slot = -1;                            /* (the next save: a fresh sector) */
        } else if (am_st_buf.o.size == AM_ST_OLD && am_rec_old_valid(&am_st_buf.o)) {
            am_rec_migrate(&am_st.cur, &am_st_buf.o);
            am_st.slot = -1;
        } else {
            continue;
        }
        am_st.sec = (int32_t)(rel / AM_ST_SEC);
        newest = seq;
        found = 1;
    }
}

/* write *want as the newest record; 0 = saved (or nothing changed) */
static int am_store_save(const am_rec_t *want)
{
    am_rec_t *r = &am_st_new;
    uint32_t s, i;
    int fresh = 0;
    if (!am_st.ok)
        return -1;
    if (r != want)
        *r = *want;
    am_rec_as_new(r, am_st.cur.seq);
    r->crc = am_st.cur.crc;
    if (am_st.slot >= 0 && !memcmp(&am_st.cur, r, sizeof *r))
        return 0;                                       /* (the same content as the flash holds: no write) */
    r->seq = am_st.sec >= 0 ? am_st.cur.seq + 1u : 1u;
    r->crc = am_crc32(r, AM_ST_REC - 4u);
    s = am_st.slot < 0 ? 0u : (uint32_t)am_st.slot + 1u;
    if (am_st.slot < 0 || s % AM_ST_SLOTS == 0u || !am_slot_blank(s % (2u * AM_ST_SLOTS))) {
        /* first save, after an older record, the sector full, or the next slot not blank: the other sector's start */
        uint32_t sec = am_st.sec < 0 ? 0u : ((uint32_t)am_st.sec + 1u) % 2u;
        s = sec * AM_ST_SLOTS;
        fresh = 1;
    }
    s %= 2u * AM_ST_SLOTS;
    for (i = 0; i < 2u; i++) {                          /* (one retry: a failed program -> erase and again) */
        if (fresh && !am_slot_blank(s)) {
            if (am_fl_erase(AM_ST_LO + (s / AM_ST_SLOTS) * AM_ST_SEC)) {
                am_st.fails++;
                return -2;
            }
            am_st.erases++;
        }
        if (!am_fl_prog(am_slot_off(s), r, sizeof *r) && !am_fl_read(am_slot_off(s), &am_st_buf, sizeof *r) &&
            !memcmp(&am_st_buf.n, r, sizeof *r)) {
            am_st.cur = *r;
            am_st.slot = (int32_t)s;
            am_st.sec = (int32_t)(s / AM_ST_SLOTS);
            am_st.saves++;
            return 0;
        }
        am_st.fails++;
        /* retry from the start of a sector after its erase: never the sector holding the newest record */
        s = am_st.sec >= 0 ? (((uint32_t)am_st.sec + 1u) % 2u) * AM_ST_SLOTS : ((s / AM_ST_SLOTS + 1u) % 2u) * AM_ST_SLOTS;
        fresh = 1;
    }
    return -3;
}

/* ---- the titles (stage 2h): its own record, apart from the settings ----
 * Each FX page slot (16 x 8), Mouse Mode pad (16) and FX page (16) can have a title, up to 15 characters (16 bytes,
 * 0-padded), typed in the PC helper and sent over the helper link. 160 x 16 = 2560 B do not fit the 1 KiB settings
 * record, so the titles have their own: one 4 KiB record per sector in AM_TT_LO..AM_TT_HI = 0xF0000..0xF1FFF (two
 * sectors taking turns: a save erases the other one and writes there; the newest valid record wins at boot). That
 * window is the SMK map's free one too ("0xEB000-0xF3FFF free (unlisted), unused"), below the settings and above
 * ARBI MPE's sound store (0xEB000..0xECFFF); arbi_midi.c asserts it. Written only when a title changed, 1 s after.
 * A title stays until it is typed again: saving a spot, a behaviour or mode, clearing a spot or "Reset all saved
 * coordinates" (unless its "clear titles" is ticked) do not touch it. No record (a unit before 2h): no titles. */
#define AM_TT_LO 0x000F0000u
#define AM_TT_HI 0x000F2000u
#define AM_TT_REC 4096u
#define AM_TT_MAGIC 0x3154414Du                         /* "MAT1": ARBI MIDI titles */
#define AM_TT_VER 1u
#define AM_TT_N 16u                                     /* a title: 15 characters + 0 */
#define AM_TT_FX 128u
#define AM_TT_PADS 16u
#define AM_TT_PAGES 16u
#define AM_TT_PPAGES 16u                                /* (stage 2p) the PATCH pages' names: in the record's spare room
                                                         * (a record written before: 0 there, no names) */
enum { AM_TK_FX, AM_TK_PAD, AM_TK_PAGE, AM_TK_PPAGE, AM_TK_N };      /* which titles (the helper link's AM_VH_TITLES kind) */
/* (v13) the extras, in the titles record's spare room too (a record written before: 0s there, the defaults); saved
 * with the titles, 1 s after a change: OMNI's velocity zones, the wheels' calibration, the PATCH pages' pedal */
#define AM_XT_PPAD 12u                                  /* a PATCH pad slot (am_patch.c am_ppad_t) */
#define AM_XT_DEAD 8u                                   /* the pitch wheel's dead band (raw) when not set */
enum { AM_WC_BEND = 1, AM_WC_MOD = 2 };
typedef struct {
    uint8_t zlo[16], ztop[16];                          /* a channel's velocity window: 1 + zlo .. 127 - ztop (0, 0: all) */
    uint16_t zsc;                                       /* .. bit per channel: the window stretched to 1..127 */
    uint8_t wcal, wdead;                                /* AM_WC_*: calibrated (else automatic); the bend's dead band (0:
                                                         * AM_XT_DEAD) */
    uint16_t blo, bmid, bhi, mrest, mmax;               /* the raw readings (0..1023): bend low, centre, high; mod at rest,
                                                         * at full */
    uint8_t ped[16][AM_XT_PPAD];                        /* each PATCH page's sustain pedal (an am_ppad_t) */
    uint8_t vuref, vubal, vupk, vuview, vugrp;          /* DAW MODE's VU METER page (0: the defaults; am_ui.c am_vu_*): 0 VU's
                                                         * dBFS (1 + AM_VU_REF index), BALLISTICS (AM_VB_*), the PEAK LED's
                                                         * dBFS (1 + index), 1 CH / 4 CH, 4 CH's group (A / B) */
    int8_t vutrim;                                      /* .. NEEDLE TRIM, half dB (-6..6) */
} am_xt_t;
typedef struct {
    char fx[AM_TT_FX][AM_TT_N];                         /* slot = page * 8 + knob */
    char pad[AM_TT_PADS][AM_TT_N];
    char page[AM_TT_PAGES][AM_TT_N];
    char ppage[AM_TT_PPAGES][AM_TT_N];
    am_xt_t x;                                          /* (v13) */
} am_titles_t;
typedef struct {
    uint32_t magic;
    uint16_t ver, size;
    uint32_t seq;
    am_titles_t t;
    uint8_t reserved[AM_TT_REC - 12u - sizeof(am_titles_t) - 4u];
    uint32_t crc;                                       /* CRC-32 of everything before it */
} am_trec_t;
_Static_assert(sizeof(am_trec_t) == AM_TT_REC, "am_trec_t is one 4 KiB sector");
_Static_assert(AM_TT_REC == AM_ST_SEC && 2u * AM_ST_SEC == AM_TT_HI - AM_TT_LO && AM_TT_HI <= AM_ST_LO,
               "titles: two sectors below the settings");
static am_titles_t am_tt;                               /* the titles now */
static am_trec_t am_tt_rec;                             /* the record read / written */
static struct {
    int32_t sec;                                        /* the sector of the newest valid record; -1 none */
    uint32_t seq;
    uint32_t saves, fails;
} am_tts = {-1, 0, 0, 0};

static int am_trec_valid(const am_trec_t *r)
{
    return r->magic == AM_TT_MAGIC && r->ver == AM_TT_VER && r->size == AM_TT_REC &&
           r->crc == am_crc32(r, AM_TT_REC - 4u);
}
static uint32_t am_tt_kind_n(uint32_t k) { return k == AM_TK_FX ? AM_TT_FX : AM_TT_PADS; }
static char *am_tt_at(uint32_t k, uint32_t i)          /* a title's 16 bytes; 0 out of range */
{
    if (k >= AM_TK_N || i >= am_tt_kind_n(k))
        return 0;
    return k == AM_TK_FX ? am_tt.fx[i] : k == AM_TK_PAD ? am_tt.pad[i] : k == AM_TK_PAGE ? am_tt.page[i] : am_tt.ppage[i];
}
/* a title as kept: upper case, printable, 15 at most, 0-padded; 1 = it changed */
static int am_tt_put(uint32_t k, uint32_t i, const uint8_t *s)
{
    char *d = am_tt_at(k, i), t[AM_TT_N];
    uint32_t j, e = 0;
    if (!d)
        return 0;
    memset(t, 0, sizeof t);
    for (j = 0; j < AM_TT_N - 1u && s[j]; j++) {
        uint8_t c = s[j];
        if (c >= 'a' && c <= 'z')
            c = (uint8_t)(c - 32);
        t[j] = (char)(c >= 32 && c < 127 ? c : ' ');
    }
    for (j = 0; j < AM_TT_N - 1u; j++)                  /* (trailing spaces: off) */
        if (t[j] && t[j] != ' ')
            e = j + 1u;
    memset(t + e, 0, AM_TT_N - e);
    if (!memcmp(d, t, AM_TT_N))
        return 0;
    memcpy(d, t, AM_TT_N);
    return 1;
}
/* the newest valid titles record, or none (all empty) */
static void am_titles_load(void)
{
    uint32_t s, best = 0;
    int32_t got = -1;
    memset(&am_tt, 0, sizeof am_tt);
    am_tts.sec = -1;
    am_tts.seq = 0;
    for (s = 0; s < 2u; s++) {
        if (am_fl_read(AM_TT_LO + s * AM_ST_SEC, &am_tt_rec, AM_TT_REC) || !am_trec_valid(&am_tt_rec))
            continue;
        if (got < 0 || am_tt_rec.seq > best) {
            best = am_tt_rec.seq;
            got = (int32_t)s;
        }
    }
    if (got < 0 || am_fl_read(AM_TT_LO + (uint32_t)got * AM_ST_SEC, &am_tt_rec, AM_TT_REC))
        return;
    am_tt = am_tt_rec.t;
    for (s = 0; s < AM_TT_FX + AM_TT_PADS + AM_TT_PAGES + AM_TT_PPAGES; s++)
        ((char *)&am_tt)[s * AM_TT_N + AM_TT_N - 1u] = 0;   /* (each ends in 0) */
    am_tts.sec = got;
    am_tts.seq = best;
}
/* the titles written, when they differ from the newest record: the other sector erased, the record there, read
 * back; 0 = done or nothing to do */
static int am_titles_save(void)
{
    uint32_t sec, k;
    static uint8_t chk[256];
    if (am_tts.sec >= 0 && !am_fl_read(AM_TT_LO + (uint32_t)am_tts.sec * AM_ST_SEC, &am_tt_rec, AM_TT_REC) &&
        am_trec_valid(&am_tt_rec) && !memcmp(&am_tt_rec.t, &am_tt, sizeof am_tt))
        return 0;                                       /* (the same as the flash holds) */
    memset(&am_tt_rec, 0, sizeof am_tt_rec);
    am_tt_rec.magic = AM_TT_MAGIC;
    am_tt_rec.ver = AM_TT_VER;
    am_tt_rec.size = AM_TT_REC;
    am_tt_rec.seq = am_tts.seq + 1u;
    am_tt_rec.t = am_tt;
    am_tt_rec.crc = am_crc32(&am_tt_rec, AM_TT_REC - 4u);
    sec = am_tts.sec < 0 ? 0u : ((uint32_t)am_tts.sec + 1u) % 2u;   /* never the sector with the newest record */
    if (am_fl_erase(AM_TT_LO + sec * AM_ST_SEC) || am_fl_prog(AM_TT_LO + sec * AM_ST_SEC, &am_tt_rec, AM_TT_REC)) {
        am_tts.fails++;
        return -1;
    }
    for (k = 0; k < AM_TT_REC; k += sizeof chk)         /* read back */
        if (am_fl_read(AM_TT_LO + sec * AM_ST_SEC + k, chk, sizeof chk) ||
            memcmp(chk, (const uint8_t *)&am_tt_rec + k, sizeof chk)) {
            am_tts.fails++;
            return -2;
        }
    am_tts.sec = (int32_t)sec;
    am_tts.seq = am_tt_rec.seq;
    am_tts.saves++;
    return 0;
}
/* a title in lines of up to 5 characters (the cards): a break at a space when the next word fits, a word longer
 * than 5 cut every 5; leading spaces of a line dropped; 3 lines at most. The lines' count back (0: no title). */
static uint32_t am_tt_wrap(const char *t, char out[3][6])
{
    uint32_t n = 0, len, w;
    const char *p = t;
    memset(out, 0, 3u * 6u);
    while (*p && n < 3u) {
        while (*p == ' ')
            p++;
        if (!*p)
            break;
        for (w = 0; p[w] && p[w] != ' '; w++)
            ;
        if (w > 5u) {                                   /* a long word: 5 of it */
            memcpy(out[n], p, 5);
            p += 5;
        } else {
            memcpy(out[n], p, w);
            len = w;
            p += w;
            for (;;) {                                  /* more words while they fit, a space between */
                const char *q = p;
                uint32_t w2;
                while (*q == ' ')
                    q++;
                for (w2 = 0; q[w2] && q[w2] != ' '; w2++)
                    ;
                if (!w2 || len + 1u + w2 > 5u)
                    break;
                out[n][len] = ' ';
                memcpy(out[n] + len + 1u, q, w2);
                len += 1u + w2;
                p = q + w2;
            }
        }
        n++;
    }
    return n;
}
