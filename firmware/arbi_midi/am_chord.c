/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the chord name of the notes held (3 or more pitch classes), for the note strip.
 * Each pitch class held is tried as the root; the set of intervals above it must equal one of the shapes below
 * exactly. Of the matches, the one whose root is the lowest note held wins (C E G A: C6, A C E G: Am7), else the
 * first in the table's order. A root that is not the lowest note: an inversion, the bass after a slash (C/E).
 * Names with sharps: C C# D D# E F F# G G# A A# B. Nothing matches: no name. */

typedef struct { uint16_t mask; char name[6]; } am_chord_shape_t;
#define AM_IV(a) (1u << (a))
static const am_chord_shape_t AM_CHORDS[] = {
    {AM_IV(0) | AM_IV(4) | AM_IV(7), ""},
    {AM_IV(0) | AM_IV(3) | AM_IV(7), "m"},
    {AM_IV(0) | AM_IV(3) | AM_IV(6), "dim"},
    {AM_IV(0) | AM_IV(4) | AM_IV(8), "aug"},
    {AM_IV(0) | AM_IV(2) | AM_IV(7), "sus2"},
    {AM_IV(0) | AM_IV(5) | AM_IV(7), "sus4"},
    {AM_IV(0) | AM_IV(4) | AM_IV(7) | AM_IV(10), "7"},
    {AM_IV(0) | AM_IV(4) | AM_IV(7) | AM_IV(11), "maj7"},
    {AM_IV(0) | AM_IV(3) | AM_IV(7) | AM_IV(10), "m7"},
    {AM_IV(0) | AM_IV(3) | AM_IV(6) | AM_IV(10), "m7b5"},
    {AM_IV(0) | AM_IV(3) | AM_IV(6) | AM_IV(9), "dim7"},
    {AM_IV(0) | AM_IV(4) | AM_IV(7) | AM_IV(9), "6"},
    {AM_IV(0) | AM_IV(3) | AM_IV(7) | AM_IV(9), "m6"},
    {AM_IV(0) | AM_IV(2) | AM_IV(4) | AM_IV(7), "add9"},
    {AM_IV(0) | AM_IV(2) | AM_IV(4) | AM_IV(7) | AM_IV(10), "9"},
};
static const char AM_PC_NAME[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

/* pcs: bit per pitch class held (0 = C); bass: the lowest note's pitch class. out: the name, "" when none (>= 12 B) */
static void am_chord_name(uint32_t pcs, uint32_t bass, char *out)
{
    uint32_t r, i, n = 0, best_r = 0, best_i = 0, found = 0;
    out[0] = 0;
    for (i = 0; i < 12u; i++)
        n += (pcs >> i) & 1u;
    if (n < 3u)
        return;
    for (i = 0; i < sizeof AM_CHORDS / sizeof AM_CHORDS[0]; i++)
        for (r = 0; r < 12u; r++) {
            uint32_t m;
            if (!((pcs >> r) & 1u))
                continue;
            m = ((pcs >> r) | (pcs << (12u - r))) & 0xFFFu;     /* the intervals above r */
            if (m != AM_CHORDS[i].mask)
                continue;
            if (!found || (r == bass && best_r != bass)) {
                best_r = r;
                best_i = i;
                found = 1;
            }
        }
    if (!found)
        return;
    str_cpy(out, AM_PC_NAME[best_r], 3);
    str_cpy(out + str_len(out), AM_CHORDS[best_i].name, 6);
    if (best_r != bass) {
        str_cpy(out + str_len(out), "/", 2);
        str_cpy(out + str_len(out), AM_PC_NAME[bass % 12u], 3);
    }
}
