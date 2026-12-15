/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI (stage 2o): the play buttons' maths (CHORD, ARP, NOTE REPEAT), pure functions of an am_kx_t (am_store.c, record v10) and an am_kb_t:
 * the chord a key plays, a chord's feel (when each note starts, its velocity change), the arpeggiator's note order.
 * am_personality.c plays them (the strum queue per key, the arp clock).
 *
 * CHORD: the key's note (as the scale has it: am_kb_note) is the root. The type's intervals; DIATONIC: the scale's
 * own triad on that degree (the root, 2 and 4 scale notes up; no scale: MAJ). Then the INVERSION (the lowest note an
 * octave up, 1..3 times), the VOICING (OPEN: the 2nd lowest an octave up; DROP 2: the 2nd highest an octave down).
 * Notes outside 0..127 are left out.
 * FEEL: BLOCK all at once; STRUM UP / DOWN one STRUM time apart, low to high / high to low; UP SLOW 3 times as
 * slow; UP/DOWN ALT up, then down on the next chord; HARP ROLL the chord and its octave up, rolled 1.5 times as slow;
 * HUMANIZE LIGHT / HEAVY every note 0..15 / 0..40 ms late and -8..+8 / -20..+20 in velocity.
 * ARP: UP / DOWN / UP DOWN the notes held sorted (no note twice; UP DOWN does not repeat its ends: EXCL), UP DN IN
 * (INCL: its ends twice), AS PLAYED in the order played, RANDOM any of them each step, REPEAT up with every note twice;
 * over 1..4 octaves. Its step: the RATE in 24ths of a quarter note (MIDI clock ticks: 1/4 24 .. 1/32T 2), as long as
 * GATE % of it; SWING (0..25: 50..75 %) starts the 2nd step of each pair late by 2 x SWING % of a step. */

#define AM_KX_NOTES 8u                                  /* a chord's notes at most (HARP ROLL: 4 and their octave) */
#define AM_ARP_POOL 24u                                 /* the notes the arp holds */
#define AM_ARP_SEQ 192u                                 /* .. its order over the octaves (24 x 4, twice: UP DN IN, REPEAT) */
static const uint8_t AM_CT_IV[AM_CT_N][4] = {          /* (0xFF: none) */
    {0, 0xFF, 0xFF, 0xFF}, {0, 4, 7, 0xFF}, {0, 3, 7, 0xFF}, {0, 3, 6, 0xFF}, {0, 4, 8, 0xFF}, {0, 2, 7, 0xFF},
    {0, 5, 7, 0xFF}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10}};
static const char *const AM_CT_NAME[AM_CT_N] = {"DIATONIC", "MAJ", "MIN", "DIM", "AUG", "SUS2", "SUS4", "7", "MAJ7",
                                                "MIN7"};
static const char *const AM_FL_NAME[AM_FL_N] = {"BLOCK", "STRUM UP", "STRUM DN", "UP SLOW", "UP/DN", "HARP",
                                                "HUMAN L", "HUMAN H"};
static const char *const AM_FL_SHORT[AM_FL_N] = {"BLOCK", "STRUM", "STRUM DN", "SLOW", "ALT", "HARP", "HUM L", "HUM H"};
static const char *const AM_VO_NAME[AM_VO_N] = {"CLOSE", "OPEN", "DROP 2"};
static const char *const AM_AR_NAME[AM_AR_N] = {"UP", "DOWN", "UP DN", "RANDOM", "PLAYED", "UP DN IN", "REPEAT"};
static const char *const AM_RT_NAME[AM_RT_N] = {"1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T", "1/32T"};
static const uint8_t AM_RT_TICKS[AM_RT_N] = {24, 12, 6, 3, 16, 8, 4, 2};

static uint32_t am_kx_rand(uint32_t *s)                 /* xorshift32 (never 0) */
{
    uint32_t x = *s ? *s : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}
static void am_kx_sort(uint8_t *n, uint32_t c)          /* ascending (c <= 8) */
{
    uint32_t i, j;
    for (i = 1; i < c; i++)
        for (j = i; j > 0u && n[j - 1u] > n[j]; j--) {
            uint8_t t = n[j];
            n[j] = n[j - 1u];
            n[j - 1u] = t;
        }
}

/* the chord on root (0..127): its notes, ascending, in out (AM_KX_NOTES); returns how many (0: none) */
static uint32_t am_kx_chord(const am_kb_t *k, const am_kx_t *x, int32_t root, uint8_t *out)
{
    int32_t v[4], c = 0, i, j;
    uint32_t n = 0;
    if (root < 0 || root > 127)
        return 0;
    if (x->ctype == AM_CT_DIA && k->scale != AM_SC_CHROM && k->scale < AM_SC_N) {
        int32_t s = root;                               /* the root, 2 and 4 scale notes up */
        v[c++] = root;
        for (i = 1; i <= 4; i++) {
            do
                s++;
            while (!am_sc_in(k, s) && s < root + 24);
            if (i == 2 || i == 4)
                v[c++] = s;
        }
    } else {
        const uint8_t *iv = AM_CT_IV[x->ctype == AM_CT_DIA || x->ctype >= AM_CT_N ? AM_CT_MAJ : x->ctype];
        for (i = 0; i < 4 && iv[i] != 0xFFu; i++)
            v[c++] = root + iv[i];
    }
    for (i = 0; i < (int32_t)x->inv && i < c - 1; i++) {   /* the inversion: the lowest an octave up */
        int32_t lo = 0;
        for (j = 1; j < c; j++)
            if (v[j] < v[lo])
                lo = j;
        v[lo] += 12;
    }
    if (c >= 3 && x->voicing != AM_VO_CLOSE) {
        int32_t o[4], t;
        for (i = 0; i < c; i++)
            o[i] = v[i];
        for (i = 1; i < c; i++)                         /* (sorted) */
            for (j = i; j > 0 && o[j - 1] > o[j]; j--) {
                t = o[j];
                o[j] = o[j - 1];
                o[j - 1] = t;
            }
        if (x->voicing == AM_VO_OPEN)
            o[1] += 12;
        else
            o[c - 2] -= 12;
        for (i = 0; i < c; i++)
            v[i] = o[i];
    }
    for (i = 0; i < c; i++)
        if (v[i] >= 0 && v[i] <= 127)
            out[n++] = (uint8_t)v[i];
    am_kx_sort(out, n);
    return n;
}

/* a chord's feel: maybe more notes (HARP ROLL), each note's start (ms after the key) and velocity change. alt: this
 * chord's turn for UP/DN ALT (0 up, 1 down); rng: humanize's. Returns the notes now in n[] */
static uint32_t am_kx_feel(const am_kx_t *x, uint8_t *n, uint32_t c, uint32_t alt, uint32_t *rng, uint16_t *dly,
                           int8_t *dv)
{
    uint32_t i, st = x->strum, down = 0;
    if (x->feel == AM_FL_HARP) {                        /* the chord again an octave up, rolled */
        uint32_t m = c;
        for (i = 0; i < m && c < AM_KX_NOTES; i++)
            if (n[i] + 12u <= 127u)
                n[c++] = (uint8_t)(n[i] + 12u);
        am_kx_sort(n, c);
        st = st * 3u / 2u;
    }
    if (x->feel == AM_FL_UPSLOW)
        st *= 3u;
    if (x->feel == AM_FL_DOWN || (x->feel == AM_FL_ALT && alt))
        down = 1;
    for (i = 0; i < c; i++) {
        dv[i] = 0;
        switch (x->feel) {
        case AM_FL_UP: case AM_FL_DOWN: case AM_FL_UPSLOW: case AM_FL_ALT: case AM_FL_HARP:
            dly[i] = (uint16_t)(st * (down ? c - 1u - i : i));
            break;
        case AM_FL_HUML: case AM_FL_HUMH: {
            uint32_t t = x->feel == AM_FL_HUML ? 15u : 40u, v = x->feel == AM_FL_HUML ? 8u : 20u;
            dly[i] = (uint16_t)(am_kx_rand(rng) % (t + 1u));
            dv[i] = (int8_t)((int32_t)(am_kx_rand(rng) % (2u * v + 1u)) - (int32_t)v);
            break;
        }
        default:
            dly[i] = 0;
            break;
        }
    }
    return c;
}

/* the arp's order: pool[] the notes held as played (n), over oct octaves; RANDOM: UP's (a step picks one) */
static uint32_t am_arp_seq(uint32_t mode, const uint8_t *pool, uint32_t n, uint32_t oct, uint8_t *seq)
{
    uint8_t u[AM_ARP_POOL];
    uint32_t c = 0, i, j, o, L = 0;
    if (oct < 1u)
        oct = 1u;
    if (mode == AM_AR_PLAYED) {
        for (o = 0; o < oct; o++)
            for (i = 0; i < n && L < AM_ARP_SEQ; i++)
                if (pool[i] + 12u * o <= 127u)
                    seq[L++] = (uint8_t)(pool[i] + 12u * o);
        return L;
    }
    for (i = 0; i < n && c < AM_ARP_POOL; i++) {        /* sorted, each note once */
        for (j = 0; j < c && u[j] != pool[i]; j++)
            ;
        if (j == c)
            u[c++] = pool[i];
    }
    for (i = 1; i < c; i++)
        for (j = i; j > 0u && u[j - 1u] > u[j]; j--) {
            uint8_t t = u[j];
            u[j] = u[j - 1u];
            u[j - 1u] = t;
        }
    for (o = 0; o < oct; o++)
        for (i = 0; i < c && L < AM_ARP_SEQ; i++)
            if (u[i] + 12u * o <= 127u)
                seq[L++] = (uint8_t)(u[i] + 12u * o);
    if (mode == AM_AR_DOWN) {
        for (i = 0; i < L / 2u; i++) {
            uint8_t t = seq[i];
            seq[i] = seq[L - 1u - i];
            seq[L - 1u - i] = t;
        }
    } else if (mode == AM_AR_UPDOWN && L > 2u) {        /* up, then down without its ends again */
        uint32_t m = L;
        for (i = m - 2u; i >= 1u && L < AM_ARP_SEQ; i--)
            seq[L++] = seq[i];
    } else if (mode == AM_AR_UPDNI && L > 1u) {         /* up, then down from the top again: each end twice */
        uint32_t m = L;
        for (i = m; i-- > 0u && L < AM_ARP_SEQ;)
            seq[L++] = seq[i];
    } else if (mode == AM_AR_REPEAT) {                  /* up, every note twice */
        for (i = L; i-- > 0u;)
            if (2u * i + 1u < AM_ARP_SEQ) {
                seq[2u * i + 1u] = seq[i];
                seq[2u * i] = seq[i];
            }
        L = 2u * L < AM_ARP_SEQ ? 2u * L : AM_ARP_SEQ;
    }
    return L;
}
/* SWING: how late the 2nd step of a pair starts, in us of a step us long (0..25: 0..50 % of the step) */
static uint32_t am_arp_swing_us(uint32_t us, uint32_t swing)
{
    return (uint32_t)((uint64_t)us * 2u * (swing > AM_SWING_MAX ? AM_SWING_MAX : swing) / 100u);
}
/* a step's length in ms at tempo bpm (the internal clock): ticks / 24 of a quarter note, times 1000 */
static uint32_t am_arp_step_us(uint32_t rate, uint32_t bpm)
{
    return 60000000u / 24u * AM_RT_TICKS[rate % AM_RT_N] / (bpm ? bpm : 120u);
}
