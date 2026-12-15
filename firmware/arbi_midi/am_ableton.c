/* SPDX-License-Identifier: GPL-3.0-only */
/* DAW MODE's ABLETON PUSH (GLOBE + FADER BANK): the SMK as the controller of the "Ableton Live Pro SD Plus" remote script
 * (css_sideshowfx.py, Control Surface Studio; its mode 1). Live: Preferences > Link, Tempo & MIDI, Control Surface
 * css_sideshowfx, input and output ARBI MACKIE. Every control below is the script's own (its "attached_to"): a CC on a
 * channel, the channel as the script counts it (0-based: its 9 is MIDI channel 10), absolute 0..127; a button 127 when
 * pressed, 0 let go. What the script sends back (its LED feedback, the values) lights the pads and sets the knobs.
 *
 *   K1-K8      KNOB BANK: TRACKS (VOL 1-4, PAN 1-4), DEVICE (PARAM 1-8), SELECTED (VOL, PAN, SEND A, SEND B, MASTER,
 *              MASTER PAN)
 *   F1-F4      VOL 1-4
 *   pads, top  PLAY STOP REC METRO TAP LOOP PUNCH IN PUNCH OUT       (SEQ REC held: DEVICE 1-8)
 *   pads, low  MUTE 1-4 SOLO 1-4                                    (SEQ REC held: ARM 1-4, SCENE UP / DN, TRACK < >)
 *   < >        the track before / after; FADER BANK the parameter bank after (SEQ REC held: before); PATCH the device
 *              on / off; SEQ PLAY play, SEQ stop
 * The keys, wheels and pedal play as in DAW MODE (ARBI KEYS). */

typedef struct { uint8_t ch, cc; char name[10]; } am_abl_ctl_t;
#define AM_ABL_NONE 0xFFu
enum { AM_ABP_TRACKS, AM_ABP_DEVICE, AM_ABP_SEL, AM_ABP_N };
static const char *const AM_ABP_NAME[AM_ABP_N] = {"TRACKS", "DEVICE", "SELECTED"};
static const am_abl_ctl_t AM_ABL_KNOB[AM_ABP_N][8] = {
    {{10, 0, "VOL 1"}, {10, 1, "VOL 2"}, {10, 2, "VOL 3"}, {10, 3, "VOL 4"},
     {10, 4, "PAN 1"}, {10, 5, "PAN 2"}, {10, 6, "PAN 3"}, {10, 7, "PAN 4"}},
    {{11, 0, "PARAM 1"}, {11, 1, "PARAM 2"}, {11, 2, "PARAM 3"}, {11, 3, "PARAM 4"},
     {11, 4, "PARAM 5"}, {11, 5, "PARAM 6"}, {11, 6, "PARAM 7"}, {11, 7, "PARAM 8"}},
    {{9, 7, "VOLUME"}, {9, 10, "PAN"}, {9, 12, "SEND A"}, {9, 13, "SEND B"},
     {9, 14, "MASTER"}, {9, 16, "MST PAN"}, {AM_ABL_NONE, 0, ""}, {AM_ABL_NONE, 0, ""}}};
static const am_abl_ctl_t AM_ABL_PAD[2][16] = {                 /* [SEQ REC held][pad: 0..7 top row, 8..15 the lower] */
    {{9, 66, "PLAY"}, {9, 65, "STOP"}, {9, 67, "REC"}, {10, 40, "METRO"}, {10, 42, "TAP"}, {10, 43, "LOOP"},
     {10, 44, "PUNCH IN"}, {10, 45, "PUNCH OUT"}, {10, 8, "MUTE 1"}, {10, 9, "MUTE 2"}, {10, 10, "MUTE 3"},
     {10, 11, "MUTE 4"}, {10, 12, "SOLO 1"}, {10, 13, "SOLO 2"}, {10, 14, "SOLO 3"}, {10, 15, "SOLO 4"}},
    {{8, 1, "DEVICE 1"}, {8, 2, "DEVICE 2"}, {8, 3, "DEVICE 3"}, {8, 4, "DEVICE 4"}, {8, 5, "DEVICE 5"},
     {8, 6, "DEVICE 6"}, {8, 7, "DEVICE 7"}, {8, 8, "DEVICE 8"}, {15, 114, "ARM 1"}, {15, 115, "ARM 2"},
     {15, 116, "ARM 3"}, {15, 117, "ARM 4"}, {9, 80, "SCENE UP"}, {9, 81, "SCENE DN"}, {9, 82, "TRACK <"},
     {9, 83, "TRACK >"}}};
static const am_abl_ctl_t AM_ABL_PREV = {9, 69, "PREV TRK"}, AM_ABL_NEXT = {9, 70, "NEXT TRK"},
                          AM_ABL_BANKN = {11, 9, "BANK >"}, AM_ABL_BANKP = {11, 8, "BANK <"},
                          AM_ABL_ONOFF = {11, 10, "DEV ON/OFF"};
static struct {
    uint8_t page;                                       /* the knobs' page (AM_ABP_*) */
    uint8_t v[AM_ABP_N][8];                             /* the knobs' values (as sent, or as the script set them) */
    uint32_t led;                                       /* bit per pad control [layer * 16 + pad]: the script's LED on */
    uint16_t held;                                      /* pads held .. */
    uint8_t held_l[16];                                 /* .. in which layer they were pressed */
    uint32_t sent;                                      /* (the tests) CCs sent */
} abl;

static void am_abl_cc(const am_abl_ctl_t *c, uint32_t v)
{
    if (c->ch == AM_ABL_NONE)
        return;
    am_txc = AM_CBL_MACKIE;
    am_tx(am_midi_proto(), AM_M_CC, c->ch, c->cc, v, 0);
    abl.sent++;
}
static void am_abl_start(void)
{
    uint32_t i;
    abl.led = 0;
    abl.held = 0;
    memset(abl.v, 0, sizeof abl.v);                     /* (until the script says: 0, the pans centred) */
    for (i = 4; i < 8u; i++)
        abl.v[AM_ABP_TRACKS][i] = 64;
    abl.v[AM_ABP_SEL][1] = abl.v[AM_ABP_SEL][5] = 64;
    am.dirty |= AM_D_ALL;
}
static void am_abl_stop(void)                           /* the pads held let go */
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if ((abl.held >> i) & 1u)
            am_abl_cc(&AM_ABL_PAD[abl.held_l[i] & 1u][i], 0);
    abl.held = 0;
}
static void am_abl_knob(uint32_t k, int32_t d)
{
    const am_abl_ctl_t *c = &AM_ABL_KNOB[abl.page % AM_ABP_N][k & 7u];
    int32_t v = (int32_t)abl.v[abl.page % AM_ABP_N][k & 7u] + am_accel(k & 7u, d);
    char b[16];
    if (c->ch == AM_ABL_NONE)
        return;
    v = v < 0 ? 0 : v > 127 ? 127 : v;
    abl.v[abl.page % AM_ABP_N][k & 7u] = (uint8_t)v;
    am_abl_cc(c, (uint32_t)v);
    str_cpy(b, c->name, sizeof b);
    am_say_num(b, v);
    am.dirty |= AM_D_CARDS;
}
static void am_abl_button(const am_abl_ctl_t *c, uint32_t on)
{
    am_abl_cc(c, on ? 127u : 0u);
    if (on)
        am_say(c->name, 0);
}
/* an event in ABLETON PUSH: 1 = taken (the keys, wheels, pedal: not) */
static int am_abl_event(const am_ev_t *e)
{
    uint32_t on = e->val != 0, shift = am_btn_held(AM_B_SEQ_REC) ? 1u : 0u;
    switch (e->kind) {
    case AM_EV_ENC:
        if (e->id < 8u)
            am_abl_knob(e->id, e->val);
        return 1;
    case AM_EV_FADER:
        if (e->id < 4u) {
            uint32_t v = (uint32_t)(e->val < 0 ? 0 : e->val > 127 ? 127 : e->val);
            abl.v[AM_ABP_TRACKS][e->id] = (uint8_t)v;
            am_abl_cc(&AM_ABL_KNOB[AM_ABP_TRACKS][e->id], v);
            am_say_num(AM_ABL_KNOB[AM_ABP_TRACKS][e->id].name, (int32_t)v);
            am.dirty |= AM_D_CARDS;
        }
        return 1;
    case AM_EV_PAD:
        if (e->id < 16u) {
            uint32_t p = e->id, m = 1u << p;
            if (on && !(abl.held & m)) {
                abl.held |= (uint16_t)m;
                abl.held_l[p] = (uint8_t)shift;
                am_abl_button(&AM_ABL_PAD[shift][p], 1);
            } else if (!on && (abl.held & m)) {
                abl.held &= (uint16_t)~m;
                am_abl_button(&AM_ABL_PAD[abl.held_l[p] & 1u][p], 0);
            }
            am.dirty |= AM_D_PADS;
        }
        return 1;
    case AM_EV_BTN:
        switch (e->id) {
        case AM_B_KNOB_BANK:
            if (on) {
                abl.page = (uint8_t)((abl.page + 1u) % AM_ABP_N);
                am_say("KNOBS", AM_ABP_NAME[abl.page]);
                am.dirty |= AM_D_HEAD | AM_D_CARDS;
            }
            return 1;
        case AM_B_LEFT:
        case AM_B_RIGHT:
            am_abl_button(e->id == AM_B_LEFT ? &AM_ABL_PREV : &AM_ABL_NEXT, on);
            return 1;
        case AM_B_FADER_BANK:
            am_abl_button(shift ? &AM_ABL_BANKP : &AM_ABL_BANKN, on);
            return 1;
        case AM_B_PATCH:
            am_abl_button(&AM_ABL_ONOFF, on);
            return 1;
        case AM_B_SEQ_PLAY:
            am_abl_button(&AM_ABL_PAD[0][0], on);
            return 1;
        case AM_B_SEQ:
            am_abl_button(&AM_ABL_PAD[0][1], on);
            return 1;
        case AM_B_SEQ_REC:                              /* (the shift: the other layer of the pads) */
            am.dirty |= AM_D_PADS;
            return 1;
        default:
            return e->id != AM_B_OCT_DN && e->id != AM_B_OCT_UP && e->id != AM_B_GLOBE;   /* (the octave, GLOBE: as
                                                                                          * DAW MODE has them) */
        }
    default:
        return 0;
    }
}
/* a message the script sent (on ARBI MACKIE): a CC sets the knob that has it, lights the pad that has it */
static void am_abl_rx(const uint8_t *p)
{
    uint32_t ch = p[0] & 15u, cc = p[1] & 127u, v = p[2] & 127u, k, i;
    if ((p[0] & 0xF0u) != 0xB0u)
        return;
    for (k = 0; k < AM_ABP_N; k++)
        for (i = 0; i < 8u; i++)
            if (AM_ABL_KNOB[k][i].ch == ch && AM_ABL_KNOB[k][i].cc == cc && abl.v[k][i] != v) {
                abl.v[k][i] = (uint8_t)v;
                am.dirty |= AM_D_CARDS;
            }
    for (k = 0; k < 32u; k++)
        if (AM_ABL_PAD[k / 16u][k % 16u].ch == ch && AM_ABL_PAD[k / 16u][k % 16u].cc == cc) {
            uint32_t was = abl.led;
            abl.led = v ? abl.led | 1u << k : abl.led & ~(1u << k);
            if (abl.led != was)
                am.dirty |= AM_D_PADS;
        }
}
static void am_abl_title(char *b, uint32_t n)           /* "PUSH TRACKS", "PUSH DEVICE", "PUSH SEL" (the header's room) */
{
    str_cpy(b, "PUSH ", n);
    str_cpy(b + str_len(b), abl.page == AM_ABP_SEL ? "SEL" : AM_ABP_NAME[abl.page % AM_ABP_N], n - str_len(b));
}
static void am_abl_cards(am_card_t *out)
{
    uint32_t i;
    char v[10];
    for (i = 0; i < 8u; i++) {
        const am_abl_ctl_t *c = &AM_ABL_KNOB[abl.page % AM_ABP_N][i];
        uint32_t x = abl.v[abl.page % AM_ABP_N][i];
        memset(&out[i], 0, sizeof out[i]);
        if (c->ch == AM_ABL_NONE) {
            am_card_set(&out[i], "", "", "", -1, 1);
            continue;
        }
        fmt_int(v, (int32_t)x);
        am_card_set(&out[i], c->name, v, "", (int32_t)(x * 1000u / 127u), 0);
    }
}
/* a pad's LED: held white; the script's LED on: its colour; off: dim (the SEQ REC layer when it is held) */
static void am_abl_pad_rgb(uint32_t p, uint8_t *rgb)
{
    uint32_t l = am_btn_held(AM_B_SEQ_REC) ? 1u : 0u, k = l * 16u + p;
    static const uint8_t COL[2][3] = {{0, 200, 255}, {255, 120, 0}};   /* (the two layers: cyan, orange) */
    if ((abl.held >> p) & 1u) {
        rgb[0] = rgb[1] = rgb[2] = 230;
    } else if ((abl.led >> k) & 1u) {
        rgb[0] = COL[l][0], rgb[1] = COL[l][1], rgb[2] = COL[l][2];
    } else {
        rgb[0] = (uint8_t)(COL[l][0] / 12u), rgb[1] = (uint8_t)(COL[l][1] / 12u), rgb[2] = (uint8_t)(COL[l][2] / 12u);
    }
}
