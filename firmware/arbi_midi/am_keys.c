/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI (stage 2k): the scale-aware keybed of MIDI CTRL and the velocity curves. Pure functions of an am_kb_t
 * (am_store.c, record v9): what note a key plays, a velocity through its curve. am_personality.c plays them.
 *
 * A key's note: the key's place (base: the lowest key's note with the octave) + TRANSPOSE, then the SCALE (ROOT +
 * one of AM_SC_*, CHROMATIC = off) by MODE:
 *   SNAP  an off-scale note plays the nearest scale note (the lower on a tie)
 *   MAP   the keys play the scale's degrees one after the other: the lowest key the first scale note at or above
 *         its own, every key up the next degree (all 37 in the scale)
 *   MUTE  an off-scale key plays nothing
 * A note outside 0..127 plays nothing. A key's override (AM_KO_NOTE / CC / OFF) comes first (am_personality.c).
 * The note a key started is kept until its release (am.key_note): a scale changed meanwhile ends the same note.
 *
 * The velocity curves: the maths of the FM-1 MPE fork's keybed curve (firmware/src/core.h vcurve_eval, copied, not
 * shared): a smooth cubic (Catmull-Rom slopes) through 4 outputs at the inputs 1, 43, 85, 127. LINEAR exact, SOFT /
 * HARD fixed points, FIXED one value, CUSTOM the 4 points set (the editor's curve, the SMK's curve view K1-K4). */

static const uint16_t AM_SC_MASK[AM_SC_N] = {           /* (bit n: n semitones above the root) seq.c SCALE_MASK's */
    0xFFF,                                                                          /* CHROMATIC */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),    /* MAJOR */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),    /* NATURAL MINOR */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),    /* HARMONIC MINOR */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),    /* MELODIC MINOR (ascending) */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),    /* DORIAN */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),    /* PHRYGIAN */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11),    /* LYDIAN */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),    /* MIXOLYDIAN */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 10),    /* LOCRIAN */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),                           /* MAJOR PENTATONIC */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),                          /* MINOR PENTATONIC */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),               /* BLUES (minor) */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 8) | (1 << 10),               /* WHOLE TONE */
};
static const char *const AM_SC_NAME[AM_SC_N] = {"CHROMATIC", "MAJOR", "NAT MINOR", "HARM MINOR", "MEL MINOR", "DORIAN",
                                                "PHRYGIAN", "LYDIAN", "MIXOLYDIAN", "LOCRIAN", "MAJ PENTA", "MIN PENTA",
                                                "BLUES", "WHOLE TONE"};
static const char *const AM_SC_SHORT[AM_SC_N] = {"CHR", "MAJ", "MIN", "HMIN", "MMIN", "DOR", "PHR", "LYD", "MIX", "LOC",
                                                 "PENT", "MPEN", "BLUES", "WHOLE"};
static const char *const AM_KBM_NAME[AM_KBM_N] = {"SNAP", "MAP", "MUTE"};
static const char *const AM_VC_NAME[AM_VC_N] = {"LINEAR", "SOFT", "HARD", "FIXED", "CUSTOM"};
/* (the note names: am_chord.c AM_PC_NAME) */
static const uint8_t AM_VC_PTS[AM_VC_FIXED][4] = {{1, 43, 85, 127}, {1, 58, 100, 127}, {1, 20, 60, 127}};

static int am_sc_in(const am_kb_t *k, int32_t n)        /* the note is in the scale */
{
    int32_t pc = (n - (int32_t)k->root) % 12;
    if (pc < 0)
        pc += 12;
    return (int)((AM_SC_MASK[k->scale % AM_SC_N] >> pc) & 1u);
}

/* the note key i (0..36) plays as the scale has it; base: key 0's note (the octave in); -1: none */
static int32_t am_kb_note(const am_kb_t *k, uint32_t i, int32_t base)
{
    int32_t n = base + k->trans + (int32_t)i, d, j;
    if (k->scale != AM_SC_CHROM && k->scale < AM_SC_N) {
        if (k->mode == AM_KBM_MAP) {
            n = base + k->trans;
            while (!am_sc_in(k, n))
                n++;
            for (j = 0; j < (int32_t)i; j++)
                do
                    n++;
                while (!am_sc_in(k, n));
        } else if (!am_sc_in(k, n)) {
            if (k->mode == AM_KBM_MUTE)
                return -1;
            for (d = 1; d < 12; d++) {                  /* SNAP: the nearest, the lower first */
                if (am_sc_in(k, n - d)) {
                    n -= d;
                    break;
                }
                if (am_sc_in(k, n + d)) {
                    n += d;
                    break;
                }
            }
        }
    }
    return n < 0 || n > 127 ? -1 : n;
}

/* a curve's 4 points (CUSTOM: its own; LINEAR / SOFT / HARD: the preset's; FIXED: LINEAR's) */
static void am_vc_points(const uint8_t *vc, uint8_t *y)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        y[i] = vc[0] == AM_VC_CUSTOM ? vc[2 + i] : AM_VC_PTS[vc[0] < AM_VC_FIXED ? vc[0] : 0][i];
}
/* a velocity (1..127) through the curve: 1..127 (core.h vcurve_eval's maths) */
static uint32_t am_vc_eval(const uint8_t *vc, uint32_t in)
{
    int32_t x = (int32_t)(in < 1u ? 1u : in > 127u ? 127u : in);
    int32_t p[4], m[4], t, i, u, u2, u3, y;
    uint8_t q[4];
    if (vc[0] == AM_VC_FIXED)
        return vc[1] >= 1u && vc[1] <= 127u ? vc[1] : 100u;
    if (vc[0] == AM_VC_LINEAR)
        return (uint32_t)x;
    am_vc_points(vc, q);
    for (i = 0; i < 4; i++)
        p[i] = q[i];
    m[0] = p[1] - p[0];
    m[1] = (p[2] - p[0]) / 2;
    m[2] = (p[3] - p[1]) / 2;
    m[3] = p[3] - p[2];
    t = (x - 1) * 3 * 32768 / 126;
    i = t >> 15;
    if (i > 2) {
        i = 2;
        u = 32768;
    } else {
        u = t & 32767;
    }
    u2 = (int32_t)((int64_t)u * u >> 15);
    u3 = (int32_t)((int64_t)u2 * u >> 15);
    y = (int32_t)(((int64_t)(2 * u3 - 3 * u2 + 32768) * p[i] + (int64_t)(u3 - 2 * u2 + u) * m[i] +
                   (int64_t)(-2 * u3 + 3 * u2) * p[i + 1] + (int64_t)(u3 - u2) * m[i + 1]) >> 15);
    if (y < 1)
        y = 1;
    if (y > 127)
        y = 127;
    return (uint32_t)y;
}

/* "C MAJ SNAP" (CHROMATIC: "") */
static void am_kb_label(const am_kb_t *k, char *b, uint32_t n)
{
    b[0] = 0;
    if (k->scale == AM_SC_CHROM || k->scale >= AM_SC_N)
        return;
    str_cpy(b, AM_PC_NAME[k->root % 12u], n);
    str_cpy(b + str_len(b), " ", n - str_len(b));
    str_cpy(b + str_len(b), AM_SC_SHORT[k->scale], n - str_len(b));
    str_cpy(b + str_len(b), " ", n - str_len(b));
    str_cpy(b + str_len(b), AM_KBM_NAME[k->mode % AM_KBM_N], n - str_len(b));
}
