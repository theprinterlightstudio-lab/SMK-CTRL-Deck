/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the FM-1 PANEL adapter (ARBI MPE 1 editor command 84 = 0x54, m1-oscillator firmware/src/editor_panel.c).
 * Stage 1: the link and the frames; stage 3: the keys (op 3 k0..k3), the LEDs from the face, op 4 (the volumes).
 *
 *   F0 7D 46 4C 54 01 02 F7   stream on + the face (op 7) wanted: the keepalive, every AM_PANEL_KEEP_MS
 *                             (the FM-1 drops the stream PANEL_KEEP_MS = 3000 ms after the last one)
 *   F0 7D 46 4C 54 00 F7      stream off (when the personality stops)
 *   F0 7D 46 4C 54 03 b0 b1 k0 k1 k2 k3 e0..e6 F7     our buttons held (bit per FM-1 label, 7 bits a byte) and
 *                             detents turned (e: per role SELECT ALGORITHM PRESETS KNOB 1..4, + 64): the FM-1 presses
 *                             them as if by hand. k0..k3: the FM-1 keys held (bit n = key n, F3 .. G5): the pads (its
 *                             16 white keys) and, KEYS PANEL (FADER BANK), the keybed
 *   F0 7D 46 4C 54 04 c v F7  (stage 3, the FM-1 side: stage 4) c 0: MASTER, v detents + 64; c 1..4: track c's
 *                             volume, v 0..127 (absolute: a fader)
 *   from the FM-1:
 *   F0 7D 46 4C 54 07 lb0 lb1 lb2 lk0..lk3 db0 db1 dk0..dk3 sel eng cat user playing name[16] engine[8]
 *                     4 x (label[10] val[10] unit[6] ratio+1 (2 x 7 bit, 0: none) dim) F7      the face: 4 cards
 *                     lb: the FM-1's button LEDs lit by label (bit 14 PLAY's green), lk its key LEDs, db / dk dim:
 *                     the SMK's buttons and pads show them (am_personality.c am_remote_btn_lit, am_ui.c)
 *   op 1 / 2 (the panel state) are taken as "linked" too.
 * Transport: SysEx on the USB MIDI device (usb.c ota_wire_send / ota_frame_get). The FM-1 answers PANEL only on its
 * USB device port (its USB host drops SysEx: usb_host_desc.h uh_midi_ok; TRS MIDI IN drops SysEx: midi_uart.c), so
 * the link works through a computer / bridge until the FM-1 side passes SysEx on its host port (stage 4). */
#define AM_PANEL_KEEP_MS 1000u
#define AM_PANEL_LINK_MS 3000u                          /* no frame for this long: not linked */
#define AM_PANEL_ENC_MS 20u                             /* detents gathered at most this long before op 3 goes */

static const uint8_t AM_PANEL_HDR[4] = {0x7D, 0x46, 0x4C, 0x54};
static struct {
    uint8_t on, linked, sent_btns;
    uint32_t keep_ms, rx_ms, enc_ms, btns, face_gen, frames;
    uint32_t keys, lb, lk, db, dk;                      /* (stage 3) the keys held; the face's LEDs (lit / dim) */
    int32_t enc[7];
    am_card_t face[4];
    char name[17], engine[9];
    uint8_t sel, playing;
} amp;

static void am_panel_tx(const uint8_t *body, uint32_t n)   /* F0 7D 46 4C 54 body F7 */
{
    uint8_t m[40];
    uint32_t i, k = 0;
    if (!usb.config || n > sizeof m - 7u)
        return;
    m[k++] = 0xF0;
    for (i = 0; i < 4u; i++)
        m[k++] = AM_PANEL_HDR[i];
    for (i = 0; i < n; i++)
        m[k++] = body[i] & 0x7Fu;
    m[k++] = 0xF7;
    (void)ota_wire_send(m, k);
}
static void am_panel_op3(void)
{
    uint8_t b[14];
    uint32_t i;
    b[0] = 3;
    b[1] = (uint8_t)(amp.btns & 0x7Fu);
    b[2] = (uint8_t)((amp.btns >> 7) & 0x7Fu);
    b[3] = (uint8_t)(amp.keys & 0x7Fu);                 /* (stage 3) the FM-1 keys held */
    b[4] = (uint8_t)((amp.keys >> 7) & 0x7Fu);
    b[5] = (uint8_t)((amp.keys >> 14) & 0x7Fu);
    b[6] = (uint8_t)((amp.keys >> 21) & 0x7Fu);
    for (i = 0; i < 7u; i++) {
        int32_t s = amp.enc[i];
        s = s < -63 ? -63 : s > 63 ? 63 : s;
        amp.enc[i] -= s;
        b[7 + i] = (uint8_t)(s + 64);
    }
    am_panel_tx(b, sizeof b);
    amp.sent_btns = 1;
}

static void am_panel_send(const am_msg_t *m)
{
    switch (m->type) {
    case AM_M_ACTIVATE:
        amp.on = (uint8_t)(m->val != 0);
        if (!amp.on) {
            static const uint8_t OFF[1] = {0};
            amp.btns = 0;
            amp.keys = 0;
            if (amp.sent_btns)
                am_panel_op3();                         /* let go of what we held */
            am_panel_tx(OFF, 1);
            amp.linked = 0;
            amp.lb = amp.lk = amp.db = amp.dk = 0;
        }
        amp.keep_ms = fm1_ms - AM_PANEL_KEEP_MS;        /* (on: the keepalive at once) */
        break;
    case AM_M_PANEL_BTNS:
        if ((uint32_t)m->val != amp.btns) {
            amp.btns = (uint32_t)m->val;
            am_panel_op3();
        }
        break;
    case AM_M_PANEL_KEYS:
        if ((uint32_t)m->val != amp.keys) {
            amp.keys = (uint32_t)m->val & 0x7FFFFFFu;
            am_panel_op3();
        }
        break;
    case AM_M_PANEL_VOL: {                              /* op 4 */
        uint8_t b[3];
        int32_t v = m->val;
        b[0] = 4;
        b[1] = m->d1;
        if (m->d1 == 0u)
            v = (v < -63 ? -63 : v > 63 ? 63 : v) + 64;
        b[2] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
        am_panel_tx(b, sizeof b);
        break;
    }
    case AM_M_PANEL_ENC:
        if (m->d1 < 7u) {
            amp.enc[m->d1] += m->val;
            if (!amp.enc_ms)
                amp.enc_ms = fm1_ms | 1u;
        }
        break;
    default:                                            /* notes, CC, bend: the MIDI adapter's (the personality) */
        break;
    }
}

static void am_panel_txt(char *d, const uint8_t *s, uint32_t n, uint32_t max)
{
    uint32_t i;
    for (i = 0; i < n && i + 1u < max; i++)
        d[i] = (char)(s[i] & 0x7Fu);
    d[i] = 0;
}
static void am_panel_on_rx(const uint8_t *p, uint32_t n)   /* a SysEx frame: 7D 46 4C 54 op .. */
{
    uint32_t i;
    if (n < 5u || p[0] != AM_PANEL_HDR[0] || p[1] != AM_PANEL_HDR[1] || p[2] != AM_PANEL_HDR[2] ||
        p[3] != AM_PANEL_HDR[3])
        return;
    amp.rx_ms = fm1_ms;
    amp.linked = 1;
    amp.frames++;
    if (p[4] == 7u && n >= 5u + 42u + 4u * 29u) {     /* the face */
        const uint8_t *q = p + 5;
        amp.lb = (uint32_t)q[0] | (uint32_t)q[1] << 7 | (uint32_t)q[2] << 14;
        amp.lk = (uint32_t)q[3] | (uint32_t)q[4] << 7 | (uint32_t)q[5] << 14 | (uint32_t)q[6] << 21;
        amp.db = (uint32_t)q[7] | (uint32_t)q[8] << 7;
        amp.dk = (uint32_t)q[9] | (uint32_t)q[10] << 7 | (uint32_t)q[11] << 14 | (uint32_t)q[12] << 21;
        amp.sel = q[13];
        amp.playing = q[17];
        am_panel_txt(amp.name, q + 18, 16, sizeof amp.name);
        am_panel_txt(amp.engine, q + 34, 8, sizeof amp.engine);
        q += 42;
        for (i = 0; i < 4u; i++, q += 29) {
            am_card_t *c = &amp.face[i];
            uint32_t r = (uint32_t)q[26] | (uint32_t)q[27] << 7;
            am_panel_txt(c->label, q, 10, sizeof c->label);
            am_panel_txt(c->val, q + 10, 10, sizeof c->val);
            am_panel_txt(c->unit, q + 20, 6, sizeof c->unit);
            c->ratio = (int16_t)(r ? (int32_t)r - 1 : -1);
            c->dim = q[28];
        }
        amp.face_gen++;
    }
}

static void am_panel_poll(void)
{
    if (!amp.on)
        return;
    if (fm1_ms - amp.keep_ms >= AM_PANEL_KEEP_MS) {
        static const uint8_t KEEP[2] = {1, 2};          /* stream on, the face wanted */
        amp.keep_ms = fm1_ms;
        am_panel_tx(KEEP, sizeof KEEP);
    }
    if (amp.enc_ms && fm1_ms - amp.enc_ms >= AM_PANEL_ENC_MS) {
        amp.enc_ms = 0;
        am_panel_op3();
    }
    if (amp.linked && fm1_ms - amp.rx_ms > AM_PANEL_LINK_MS) {
        amp.linked = 0;
        amp.lb = amp.lk = amp.db = amp.dk = 0;          /* (no LEDs from an FM-1 gone) */
    }
}

static const am_proto_t AM_PROTO_PANEL = {"PANEL", am_panel_send, am_panel_on_rx, am_panel_poll};
