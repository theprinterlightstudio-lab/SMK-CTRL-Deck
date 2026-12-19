/* ARBI MIDI: the knobs' quadrature decoder, every input frame (1.6 ms).
 *
 * Why: the HAL's decoder (hal/smk_input.h smk__encoders) takes a contact state only once it has held for two frames
 * (3.2 ms) and counts a detent only after 4 good transitions in a row. A detent is a whole quadrature cycle (4
 * states), so a turn faster than about 13 ms a detent (75 detents a second) loses states: a fast spin read as
 * fewer detents, or almost none, which also makes the knobs' acceleration see slow detents. Fast turns went slow
 * (mouse moves, CCs, every knob).
 *
 * Here: every frame's state, a Gray-code step +1 / -1 (+ = clockwise, the HAL's "B leads": 0 2 3 1), a skipped
 * state (2 apart) counted in the direction travelled since the rest, and a detent counted on coming back to the
 * rest state (learnt: the state held while still). Contact bounce goes +1 -1 and counts nothing.
 * The HAL's decoder still runs; its count is cleared each frame so it adds nothing (fm1_enc_add, the PANEL's
 * remote knobs, still reaches fm1_enc_take). Host-tested (test/am_test.c: the knob decoder). */

#define AM_ENC_IDLE 30u                                 /* frames still (~50 ms): that state is the rest */
static struct {
    uint8_t last[FM1_NENC], rest[FM1_NENC], idle[FM1_NENC];   /* last 0xFF: no frame yet; rest 0xFF: not learnt */
    int8_t acc[FM1_NENC], dir[FM1_NENC];
    int16_t steps[FM1_NENC];
    uint32_t fr;
} am_enc;
static const uint8_t AM_ENC_POS[4] = {0, 3, 1, 2};    /* state (A | B << 1) -> its place in the clockwise cycle */

static void am_enc_init(void)
{
    memset(&am_enc, 0, sizeof am_enc);
    memset(am_enc.last, 0xFF, sizeof am_enc.last);
    memset(am_enc.rest, 0xFF, sizeof am_enc.rest);
}
/* knob e's contacts this frame (A | B << 1) */
static void am_enc_feed(uint32_t e, uint32_t cur)
{
    uint32_t d;
    int32_t a;
    cur &= 3u;
    if (e >= FM1_NENC)
        return;
    if (am_enc.last[e] == 0xFFu) {
        am_enc.last[e] = (uint8_t)cur;
        am_enc.rest[e] = (uint8_t)cur;                  /* (power-on: the knob rests on a detent) */
        return;
    }
    d = (AM_ENC_POS[cur] - AM_ENC_POS[am_enc.last[e]]) & 3u;
    a = am_enc.acc[e];
    if (d == 1u) {
        a++;
        am_enc.dir[e] = 1;
    } else if (d == 3u) {
        a--;
        am_enc.dir[e] = -1;
    } else if (d == 2u) {                               /* a state skipped: the way it was going */
        a += a > 0 ? 2 : a < 0 ? -2 : 2 * am_enc.dir[e];
    }
    if (d) {
        am_enc.idle[e] = 0;
    } else if (am_enc.idle[e] < AM_ENC_IDLE) {
        if (++am_enc.idle[e] == AM_ENC_IDLE && !a)
            am_enc.rest[e] = (uint8_t)cur;              /* (still on a detent: its state is the rest) */
    }
    am_enc.last[e] = (uint8_t)cur;
    if (cur == am_enc.rest[e] && a) {                   /* back at the rest: a detent (or more, states skipped) */
        int32_t n = a < 0 ? -a : a;
        if (n >= 2)
            am_enc.steps[e] = (int16_t)(am_enc.steps[e] + (a < 0 ? -1 : 1) * ((n + 1) / 4 ? (n + 1) / 4 : 1));
        a = 0;
    }
    a = a > 12 ? 12 : a < -12 ? -12 : a;
    am_enc.acc[e] = (int8_t)a;
}
#ifndef AM_HOST_TEST
/* (TIMER5, after fm1_input_tick) a new input frame: every knob's contacts; the HAL's own count cleared */
static void am_enc_irq(void)
{
    uint32_t e;
    if (fm1_in.frames == am_enc.fr)
        return;
    am_enc.fr = fm1_in.frames;
    for (e = 0; e < FM1_NENC; e++) {
        am_enc_feed(e, smk__closed(SMK_ENCC[e][0]) | smk__closed(SMK_ENCC[e][1]) << 1);
        fm1_in.enc_cnt[e] = 0;
    }
}
#endif
/* (main loop) knob e's detents since the last call: this decoder's + the PANEL's (fm1_enc_add) */
static int32_t am_enc_take(uint32_t e)
{
    uint32_t k = fm1__lock();
    int32_t s = e < FM1_NENC ? am_enc.steps[e] : 0;
    if (e < FM1_NENC)
        am_enc.steps[e] = 0;
    fm1__unlock(k);
#ifndef AM_HOST_TEST
    s += fm1_enc_take(e);
#endif
    return s;
}
