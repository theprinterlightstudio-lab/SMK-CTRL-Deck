/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: Mouse Mode, the knobs as a USB mouse (the HID mouse, am_hid.h IF 2) and, with the PC helper
 * (tools/arbi-mouse-helper, linked over the vendor HID IF 3), pointer positions: snap back and the pads.
 * PARA in MIDI CTRL opens it (am_personality.c); the keys go on playing MIDI notes, the pads become pointer pads.
 *
 *   K1  SNAP <->       the helper takes the pointer position (and puts "X,Y" on the clipboard), presses LEFT and acks;
 *                      each detent moves X; AM release ms after the last detent the helper lets LEFT go and puts the
 *                      pointer back where it was. All of it through the helper (SendInput), in one ordered stream, so
 *                      the press, the moves, the release and the snap can not pass each other. No helper, or no ack
 *                      in 100 ms: a plain K3 drag ("NO HELPER").
 *   K2  SNAP ^v        the same for Y (CW up; GLOBAL INVERT Y: CW down).
 *   K3  DRAG <->       the first detent presses the LEFT button (a report with no movement), then each detent moves X
 *                      (CW right). The button stays down while either drag knob moves; AM release ms (GLOBAL MOUSE
 *                      RELEASE, 100..500, default 200) after the LAST K3 / K4 detent it is let go (timer reset on each).
 *   K4  DRAG ^v        the same for Y: CW up (INVERT Y: CW down). K3 and K4 together: one press.
 *   K5  MOVE <->       the pointer only, no button.        K6  MOVE ^v   the same for Y (CW up; INVERT Y).
 *   K7  SCROLL <->     the horizontal wheel (AC Pan), CW right; no button.
 *   K8  SCROLL ^v      the wheel, CW up; no button.
 *   F3, F4             the Windows input / output volume (with the helper; F4 without it: the HID volume keys);
 *                      F1, F2 send their CCs as on the other pages.
 *   Pads               with the helper: the pointer to the pad's saved position, then its action (HOVER, CLICK,
 *                      RIGHT CLICK, DOUBLE CLICK). PARA held + a pad: the pointer position saved for that pad (the
 *                      helper writes Documents\SMK37_Mouse\pads.ini). The helper's map says which pads have one (LEDs).
 *                      Each pad's MODE: ABSOLUTE (a screen point) or WINDOW (a point inside the window it was saved
 *                      in, found again by the helper wherever that window has moved; pad page K3, GLOBAL PAD MODE).
 * Speed: the time since that knob's last detent picks one of 5 bands; the band's step comes from the curve
 * (GLOBAL MOUSE CURVE FINE / NORMAL / FAST; SCROLL SPEED SLOW / NORMAL / FAST for K7 / K8). Very slow is 1 px
 * (1 scroll step) in every curve. A new direction starts very slow.
 * Safety: leaving Mouse Mode (PARA, KNOB BANK, FADER BANK, GLOBE, a personality change) or a USB suspend lets the
 * button go at once (am_mouse_release; a snap: ended, the helper lets go and snaps back). */

#define AM_MB_N 5u
static const uint32_t AM_MB_MS[AM_MB_N - 1u] = {120u, 60u, 30u, 15u};   /* interval >= : very slow, slow, medium, fast */
static const uint8_t AM_MCURVE[AM_MC_N][AM_MB_N] = {
    {1, 1, 2, 4, 8},                                    /* FINE: precision editing */
    {1, 2, 4, 8, 16},                                   /* NORMAL */
    {1, 3, 6, 12, 24},                                  /* FAST */
};
static const uint8_t AM_MSCROLL[AM_MC_N][AM_MB_N] = {
    {1, 1, 1, 2, 3},                                    /* SLOW */
    {1, 1, 2, 3, 5},                                    /* NORMAL */
    {1, 2, 3, 5, 8},                                    /* FAST */
};
static const char *const AM_MC_NAME[AM_MC_N] = {"FINE", "NORMAL", "FAST"};
static const char *const AM_MS_NAME[AM_MC_N] = {"SLOW", "NORMAL", "FAST"};
static const char *const AM_PA_NAME[AM_PA_N] = {"HOVER", "CLICK", "RIGHT CLICK", "DOUBLE CLICK"};
/* the pads' colours (screen and LEDs): 16 apart */
static const uint8_t AM_PAD_RGB[16][3] = {
    {255, 40, 40},  {255, 120, 0},  {255, 200, 0},  {200, 255, 0},  {60, 255, 40},  {0, 255, 140}, {0, 230, 230},
    {0, 150, 255},  {40, 60, 255},  {140, 40, 255}, {220, 0, 255},  {255, 0, 160},  {255, 110, 110}, {255, 190, 120},
    {150, 255, 190}, {170, 190, 255},
};

#define AM_LINK_MS 2500u                                /* the helper pings every second: gone after 2.5 s silent */
#define AM_SNAP_ACK_MS 100u                             /* K1 / K2: the helper's ack, else a plain drag */
enum { AM_SN_OFF, AM_SN_WAIT, AM_SN_ON };

static struct {
    uint8_t curve, scroll, invy, rel10;                 /* the settings (the record's mcurve, mscroll, minvy, mrel10) */
    uint8_t btn;                                        /* the buttons the host was told (bit 0 left) */
    uint8_t want;                                       /* .. the buttons wanted */
    uint8_t drag;                                       /* the release timer runs */
    uint32_t drag_ms;                                   /* .. from the last drag detent (K3 / K4) */
    int32_t dx, dy, wh, pan;                            /* movement not queued yet (the ring was full) */
    uint32_t enc_ms[8];
    int8_t enc_dir[8];
    uint8_t band[8];                                    /* the last band each knob used (the cards, the tests) */
    uint32_t presses, releases;
    /* the helper link (IF 3) */
    uint32_t link_ms;                                   /* the last report from the helper */
    uint8_t linked;
    uint8_t snap, snap_end;                             /* AM_SN_*; an end wanted (sent once the moves have gone) */
    uint32_t snap_t0, snap_ms;                          /* SNAP_BEGIN sent; the last snap detent */
    int32_t sdx, sdy;                                   /* snap movement not sent yet */
    uint32_t snaps, snap_falls;                         /* snaps begun, fallen back to a plain drag (tests) */
    uint16_t pad_on;                                    /* the pads with a position (the helper's map; cached) */
    uint8_t pad_act[16];                                /* AM_PA_* | AM_PA_WIN (the position mode) */
    uint8_t pmode_def;                                  /* a pad saved the first time: this mode (GLOBAL PAD MODE) */
    uint8_t changed;                                    /* pad_on / pad_act changed: save */
    const char *note;                                   /* a message for the footer (am_personality.c shows it) */
    uint8_t note_pad;                                   /* .. its pad + 1 ("PAD 5 SAVED"), 0 = none */
    uint8_t note_fx;                                    /* .. or its FX slot + 1 ("P1 K3 SAVED"), 0 = none */
    /* faders 3 / 4: the Windows input / output volume (index 0 output, 1 input; the helper's VOL which) */
    uint8_t vol[2];                                     /* the device level the helper told, 0..100; 0xFF unknown */
    uint8_t vnone[2];                                   /* .. the helper: no such device */
    uint8_t vwant[2];                                   /* a level to set once the ring has room, 0xFF none */
    uint32_t vset_ms[2];                                /* the last VOL_SET (its echoes: not an outside change) */
    uint8_t vpick;                                      /* bit w: the fader has taken over (soft takeover) */
    uint8_t vfpos[2];                                   /* the fader's last level, 0xFF none (a crossing) */
    uint8_t vshow;                                      /* the strip: 0 none, 1 SYSTEM VOL, 2 INPUT VOL */
    uint32_t vshow_ms;                                  /* .. the last move that keeps it open */
    int8_t vdir[2];                                     /* .. the fader's last direction (a wobble: the other way) */
    uint8_t ccidx;                                      /* no helper: fader 4's step (0..AM_VOL_STEPS), 0xFF none */
    int32_t ccn;                                        /* .. Volume Up (+) / Down (-) taps not queued yet */
    uint8_t cckey;                                      /* .. a key down, its release not queued yet */
    uint32_t cctaps;                                    /* .. taps sent (the tests) */
    /* the FX pages (am_fx_*): 16 pages x 8 knob slots (slot = page * 8 + knob) */
    uint8_t fx_set[16], fx_win[16];                     /* per page the slots with a position / WINDOW (cached) */
    uint8_t fx_beh[32];                                 /* the behaviours, AM_FB_*, 2 bits per slot */
    uint8_t fx_page;                                    /* the page shown */
    uint8_t fmode_def;                                  /* a slot saved: this mode (GLOBAL NEW FX MODE; WINDOW) */
    uint8_t fx_sel;                                     /* the slot (knob) picked: FX held + < > changes its behaviour */
    uint8_t fx_saved;                                   /* bit k: knob k saved in this FX hold (once per hold) */
    uint8_t snap_kind;                                  /* the snap open: 0 K1 / K2 (Mouse Mode), 1 an FX knob */
    uint8_t fx_slot;                                    /* .. its slot */
    int32_t swh, span;                                  /* FX scroll not sent yet (notches) */
    uint32_t fx_begins;                                 /* FX knobs begun (the tests) */
    uint16_t tt_up;                                     /* titles to the helper after link-up: the next (0..160; 160 done) */
    uint32_t tt_ms;                                     /* a title changed at (|1): saved 1 s later; 0 none */
    /* the helper's editor: the control selected there (framed here), the one used here (selected there) */
    uint8_t hsel_fx, hsel_pad;                          /* the FX slot + 1 / the pad + 1 framed; 0 none */
    uint8_t hsel_go;                                    /* an FX slot selected there: am_personality.c shows its page */
    uint8_t beh_up;                                     /* after link-up: the FX behaviours to the helper (FX_BEHS_UP) */
    uint8_t editor;                                     /* the editor is open (a SELECT came; kind 254: closed) */
    uint32_t sel_ups;                                   /* SELECT_UP sent (the tests) */
    uint16_t page_up;                                   /* the page told to the open editor (page << 8 | sub) + 1; 0 none */
    uint8_t hsel_ctl;                                   /* a MIDI CTRL control + 1 framed (0..31 knobs, 32..47 faders) */
    uint8_t ctl_on;                                     /* the helper asked (CTRL_GET): controls changed here go up */
    uint8_t ctl_up[6], glob_up;                         /* .. the controls (bit each) / the global settings to send */
    uint8_t kb_up;                                      /* .. the keybed's parts to send (bit 0 settings, 1 2 keys) */
    uint32_t keys_ups;                                  /* KEYS_UP sent (the tests) */
    uint8_t vals_up;                                    /* the knob / fader values changed: VALUES_UP due */
    uint32_t ctl_ups;                                   /* CTRL_UP sent (the tests) */
    uint8_t changed_sel;                                /* the frame moved: the cards redrawn */
} amm;

static void am_mouse_sel_up(uint32_t kind, uint32_t idx);
static void am_ctl_in(const uint8_t *m);               /* (am_personality.c: the MIDI CTRL controls, the globals) */
static void am_glob_in(const uint8_t *m);
static void am_ctl_upload(void);
static void am_page_upload(void);                      /* (am_patch.c: the page shown, to the editor) */
static void am_kb_in(const uint8_t *m);
static uint32_t am_mouse_rel_ms(void) { return 10u * amm.rel10; }
static void am_mouse_say(const char *s, uint32_t pad1)
{
    amm.note = s;
    amm.note_pad = (uint8_t)pad1;
    amm.note_fx = 0;
}
static void am_fx_say(const char *s, uint32_t slot)    /* "P1 K3 SAVED" */
{
    amm.note = s;
    amm.note_pad = 0;
    amm.note_fx = (uint8_t)(slot + 1u);
}

/* the band of a detent: the time since this knob's last one (a new direction / the first: very slow) */
static uint32_t am_mouse_band(uint32_t k, int32_t dir, uint32_t n)
{
    uint32_t dt = fm1_ms - amm.enc_ms[k], b;
    if (amm.enc_dir[k] != dir || !amm.enc_ms[k]) {
        b = 0;
    } else {
        dt /= n ? n : 1u;                               /* (several detents read at once: their mean interval) */
        for (b = 0; b < AM_MB_N - 1u && dt < AM_MB_MS[b]; b++)
            ;
    }
    amm.enc_ms[k] = fm1_ms | 1u;
    amm.enc_dir[k] = (int8_t)dir;
    amm.band[k] = (uint8_t)b;
    return b;
}

/* queue what is pending: movement first (in -127..127 pieces), then a button change; 0 = something still waits */
static int am_mouse_flush(void)
{
    while (amm.dx || amm.dy || amm.wh || amm.pan) {
        int32_t x = amm.dx > 127 ? 127 : amm.dx < -127 ? -127 : amm.dx;
        int32_t y = amm.dy > 127 ? 127 : amm.dy < -127 ? -127 : amm.dy;
        int32_t w = amm.wh > 127 ? 127 : amm.wh < -127 ? -127 : amm.wh;
        int32_t p = amm.pan > 127 ? 127 : amm.pan < -127 ? -127 : amm.pan;
        if (!am_hid_push(amm.btn, x, y, w, p))
            return 0;
        amm.dx -= x;
        amm.dy -= y;
        amm.wh -= w;
        amm.pan -= p;
    }
    if (amm.want != amm.btn) {
        if (!am_hid_push(amm.want, 0, 0, 0, 0))
            return 0;
        if (amm.want & 1u)
            amm.presses++;
        else
            amm.releases++;
        amm.btn = amm.want;
    }
    return 1;
}

/* ---- the helper link ---- */
static int am_mouse_vh(uint32_t cmd, uint32_t a, uint32_t b)   /* a report with 2 argument bytes; 0 = ring full */
{
    uint8_t x[2] = {(uint8_t)a, (uint8_t)b};
    return am_vh_send(cmd, x, 2);
}
/* the snap movement to the helper (int16 pieces); 0 = something still waits */
static int am_mouse_snap_flush(void)
{
    while (amm.sdx || amm.sdy) {
        int32_t x = amm.sdx > 32767 ? 32767 : amm.sdx < -32767 ? -32767 : amm.sdx;
        int32_t y = amm.sdy > 32767 ? 32767 : amm.sdy < -32767 ? -32767 : amm.sdy;
        uint8_t m[4] = {(uint8_t)x, (uint8_t)((uint32_t)x >> 8), (uint8_t)y, (uint8_t)((uint32_t)y >> 8)};
        if (!am_vh_send(AM_VH_MOVE, m, 4))
            return 0;
        amm.sdx -= x;
        amm.sdy -= y;
    }
    while (amm.swh || amm.span) {                       /* (an FX scroll) */
        int32_t v = amm.swh > 32767 ? 32767 : amm.swh < -32767 ? -32767 : amm.swh;
        int32_t h = amm.span > 32767 ? 32767 : amm.span < -32767 ? -32767 : amm.span;
        uint8_t m[4] = {(uint8_t)v, (uint8_t)((uint32_t)v >> 8), (uint8_t)h, (uint8_t)((uint32_t)h >> 8)};
        if (!am_vh_send(AM_VH_WHEEL, m, 4))
            return 0;
        amm.swh -= v;
        amm.span -= h;
    }
    return 1;
}
/* a snap ending: its moves, then SNAP_END (the helper: LEFT up, the pointer back) */
static void am_mouse_snap_try_end(void)
{
    if (!amm.snap_end || !am_mouse_snap_flush())
        return;
    if (am_mouse_vh(AM_VH_SNAP_END, 0, 0)) {
        amm.snap = AM_SN_OFF;
        amm.snap_end = 0;
    }
}
/* no ack in time: the snap becomes a plain drag (the HID button first, then the moves so far) */
static void am_mouse_snap_fall(void)
{
    amm.snap = AM_SN_OFF;
    amm.snap_falls++;
    if (!(amm.want & 1u)) {
        am_mouse_flush();
        amm.want |= 1u;
        am_mouse_flush();
    }
    amm.dx += amm.sdx;
    amm.dy += amm.sdy;
    amm.sdx = amm.sdy = 0;
    am_mouse_flush();
    amm.drag = 1;
    amm.drag_ms = amm.snap_ms;
    am_mouse_say("NO HELPER: PLAIN DRAG", 0);
}

/* the button let go now (leaving Mouse Mode, USB suspend); the movement still pending is sent first; a snap ends */
static void am_mouse_release(void)
{
    amm.want = 0;
    amm.drag = 0;
    am_mouse_flush();
    if (amm.snap != AM_SN_OFF) {
        amm.snap_end = 1;
        am_mouse_snap_try_end();
    }
}

/* a pointer move of knob k: its step (the curve) */
static int32_t am_mouse_step(uint32_t k, int32_t d)
{
    int32_t dir = d < 0 ? -1 : 1, n = d < 0 ? -d : d;
    return AM_MCURVE[amm.curve % AM_MC_N][am_mouse_band(k, dir, (uint32_t)n)] * n * dir;
}

/* knob k turned d detents in Mouse Mode; 1 = a knob Mouse Mode uses. K1 / K2 snap (f 2 / 3), K3 / K4 drag (f 0 / 1):
 * f is what the knob does, k the knob (its acceleration) */
static int am_mouse_turn(uint32_t k, int32_t d)
{
    int32_t dir = d < 0 ? -1 : 1, n = d < 0 ? -d : d, step;
    uint32_t f = k < 4u ? k ^ 2u : k;
    if (!d || k >= 8u)
        return 0;
    if (f == 2u || f == 3u) {                           /* K1 / K2: snap (through the helper) */
        step = am_mouse_step(k, d);
        if (amm.snap == AM_SN_OFF && !amm.snap_end && !(amm.want & 1u)) {
            if (amm.linked && am_mouse_vh(AM_VH_SNAP_BEGIN, f - 2u, 0)) {
                amm.snap = AM_SN_WAIT;                  /* the moves wait for the ack (100 ms at most) */
                amm.snap_kind = 0;
                amm.snap_t0 = fm1_ms;
                amm.snaps++;
            } else if (!amm.linked) {
                am_mouse_say("NO HELPER: PLAIN DRAG", 0);
            }
        }
        if (amm.snap != AM_SN_OFF && !amm.snap_end) {
            if (f == 2u)
                amm.sdx += step;
            else
                amm.sdy += amm.invy ? step : -step;
            amm.snap_ms = fm1_ms;
            if (amm.snap == AM_SN_ON)
                am_mouse_snap_flush();
            return 1;
        }
        f -= 2u;                                        /* (no helper: as K3 / K4, a plain drag) */
    } else if (f == 0u || f == 1u) {                    /* K3 / K4: drag */
        step = am_mouse_step(k, d);
    } else if (k == 4u || k == 5u) {                    /* K5 / K6: the pointer, no button */
        step = am_mouse_step(k, d);
        if (k == 4u)
            amm.dx += step;
        else
            amm.dy += amm.invy ? step : -step;
        am_mouse_flush();
        return 1;
    } else {                                            /* K7 / K8: scroll */
        step = AM_MSCROLL[amm.scroll % AM_MC_N][am_mouse_band(k, dir, (uint32_t)n)] * n * dir;
        if (k == 6u)
            amm.pan += step;                            /* CW: right */
        else
            amm.wh += step;                             /* CW: up */
        am_mouse_flush();
        return 1;
    }
    if (!(amm.want & 1u)) {                             /* a drag's first detent: LEFT down, no movement with it */
        am_mouse_flush();
        amm.want |= 1u;
        am_mouse_flush();
    }
    if (f == 0u)
        amm.dx += step;                                 /* CW: right */
    else
        amm.dy += amm.invy ? step : -step;              /* CW: up (Y grows downwards), INVERT Y: down */
    amm.drag = 1;
    amm.drag_ms = fm1_ms;                               /* the release timer starts again */
    am_mouse_flush();
    return 1;
}

/* ---- the pads ---- */
static int am_mouse_pad_set(uint32_t p) { return (amm.pad_on >> p) & 1u; }
/* a pad pressed in Mouse Mode: the pointer to its position, its action (the helper) */
static void am_mouse_pad_go(uint32_t p)
{
    if (!amm.linked)
        am_mouse_say("NO HELPER", 0);
    else if (!am_mouse_pad_set(p))
        am_mouse_say("NOT SET", p + 1u);
    else if (am_mouse_vh(AM_VH_PAD_GO, p, amm.pad_act[p]))
        am_mouse_say(AM_PA_NAME[amm.pad_act[p] & 3u], p + 1u);
}
/* PARA held + a pad: the pointer position saved for it, in the pad's mode (the helper answers; its map lights it) */
static void am_mouse_pad_save(uint32_t p)
{
    if (!amm.linked)
        am_mouse_say("NO HELPER", 0);
    else if (am_mouse_vh(AM_VH_PAD_SAVE, p, amm.pad_act[p]))
        am_mouse_say("SAVING", p + 1u);
}
/* GLOBAL NEW PAD MODE: the pads without a position take it (K3 on the pad page still sets one pad) */
static void am_mouse_pmode_def(uint32_t m)
{
    uint32_t i;
    amm.pmode_def = (uint8_t)(m ? AM_PA_WIN : 0u);
    for (i = 0; i < 16u; i++)
        if (!am_mouse_pad_set(i))
            amm.pad_act[i] = (uint8_t)((amm.pad_act[i] & 3u) | amm.pmode_def);
    amm.changed = 1;
}
/* the pad's action (bits 0..1), one step per event; to the helper when the pad has a position (else: with its save) */
static void am_mouse_pad_action(uint32_t p, int32_t d)
{
    uint32_t a = amm.pad_act[p] & 3u;
    a = (a + (d > 0 ? 1u : AM_PA_N - 1u)) % AM_PA_N;
    amm.pad_act[p] = (uint8_t)((amm.pad_act[p] & AM_PA_WIN) | a);
    amm.changed = 1;
    if (amm.linked && am_mouse_pad_set(p))
        am_mouse_vh(AM_VH_PAD_ACTION, p, amm.pad_act[p]);
}
/* the pad's position mode: ABSOLUTE <-> WINDOW; a pad with a position: the helper converts it (or asks for a resave) */
static void am_mouse_pad_mode(uint32_t p)
{
    amm.pad_act[p] ^= AM_PA_WIN;
    amm.changed = 1;
    if (amm.linked && am_mouse_pad_set(p))
        am_mouse_vh(AM_VH_PAD_ACTION, p, amm.pad_act[p]);
}
static void am_mouse_pad_clear(uint32_t p)
{
    if (!amm.linked)
        am_mouse_say("NO HELPER", 0);
    else if (am_mouse_vh(AM_VH_PAD_CLEAR, p, 0))
        am_mouse_say("CLEARING", p + 1u);
}

/* ---- faders 3 / 4 in Mouse Mode: the Windows input / output volume ----
 * With the helper: absolute, 0..127 -> 0..100 %, soft takeover (the fader takes over once it reaches or crosses the
 * level the helper told; told on entering Mouse Mode, and again when the level changed outside). Without it: fader 4
 * taps the HID Volume Up / Down keys as it moves (AM_VOL_STEPS over its travel, Windows' 2 % steps; at an end a few
 * more, so the ends reach 0 / 100); fader 3 does nothing (no standard HID usage for an input level). The fader's own
 * MIDI CC is not sent. Moving either takes the whole screen (am_ui.c) until AM_VOL_SHOW_MS without a move. */
#define AM_VOL_STEPS 50u
#define AM_VOL_SHOW_MS 1000u                            /* (350 before: a slow move with pauses flipped the view and
                                                         * the Mouse page, each a whole-screen redraw) */
#define AM_VOL_SET_MS 20u                               /* a level to the helper at most this often (the last always) */
#define AM_VOL_ECHO_MS 400u                             /* after a VOL_SET: the helper's VOL echoes, not outside */
static uint32_t am_mouse_vol_pct(uint32_t pos) { return (pos * 100u + 63u) / 127u; }
static void am_mouse_vol_enter(void)                    /* Mouse Mode entered: the levels asked for, takeover again */
{
    amm.vpick = 0;
    amm.vfpos[0] = amm.vfpos[1] = 0xFF;
    amm.vwant[0] = amm.vwant[1] = 0xFF;
    amm.ccidx = 0xFF;
    if (amm.linked) {
        am_mouse_vh(AM_VH_VOL_GET, 0, 0);
        am_mouse_vh(AM_VH_VOL_GET, 1, 0);
    }
}
static void am_mouse_vol_reset(void)                    /* (power on) nothing known */
{
    amm.vol[0] = amm.vol[1] = 0xFF;
    am_mouse_vol_enter();
}
/* fader f (2: input, 3: output) moved to pos (0..127) from prev (0xFF: unknown) */
static void am_mouse_fader(uint32_t f, uint32_t pos, uint32_t prev)
{
    uint32_t w = f == 3u ? 0u : 1u, pct = am_mouse_vol_pct(pos), bit = 1u << w;
    {   /* the view: open, or kept open by a real move; an ADC wobble (1 step, the other way than the last) does not
         * keep it open (am_personality.c's jitter filter lets 1-step changes through for AM_FJIT_MS after a move) */
        int32_t dd = prev == 0xFFu ? 0 : (int32_t)pos - (int32_t)prev;
        int8_t dir = (int8_t)(dd > 0 ? 1 : dd < 0 ? -1 : 0);
        if (!amm.vshow || amm.vshow != w + 1u || dd >= 2 || dd <= -2 || dd == 0 || dir == amm.vdir[w] || pos == 0u ||
            pos == 127u)
            amm.vshow_ms = fm1_ms;
        amm.vdir[w] = dir;
        amm.vshow = (uint8_t)(w + 1u);
    }
    if (!amm.linked) {
        if (w == 1u) {
            am_mouse_say("INPUT VOL (NO HELPER)", 0);
            return;
        }
        {
            uint32_t idx = pos * AM_VOL_STEPS / 127u;
            if (amm.ccidx != 0xFFu && idx != amm.ccidx)
                amm.ccn += (int32_t)idx - (int32_t)amm.ccidx;
            else if (amm.ccidx == 0xFFu && prev != 0xFFu && pos != prev)
                amm.ccn += pos > prev ? 1 : -1;         /* (the first move: its direction) */
            if (amm.ccidx != 0xFFu && idx != amm.ccidx && (pos == 0u || pos == 127u))
                amm.ccn += pos ? 3 : -3;                /* (an end: make sure Windows gets there) */
            amm.ccidx = (uint8_t)idx;
        }
        am_mouse_say("VOL (NO HELPER)", 0);
        return;
    }
    if (!(amm.vpick & bit)) {
        uint32_t v = amm.vol[w], o = amm.vfpos[w];
        uint32_t d = v == 0xFFu ? 0u : pct > v ? pct - v : v - pct;
        if (amm.vnone[w])
            ;                                           /* (no such device: nothing to take over) */
        else if (v == 0xFFu || d <= 1u || (o != 0xFFu && ((o <= v && pct >= v) || (o >= v && pct <= v))))
            amm.vpick |= (uint8_t)bit;
    }
    amm.vfpos[w] = (uint8_t)pct;
    if (amm.vpick & bit) {
        amm.vol[w] = (uint8_t)pct;
        amm.vwant[w] = (uint8_t)pct;
    }
}
/* a level from the helper */
static void am_mouse_vol_in(uint32_t w, uint32_t lv)
{
    w &= 1u;
    if (lv > 100u) {                                    /* 255: no such device */
        amm.vnone[w] = 1;
        amm.vpick &= (uint8_t)~(1u << w);
        amm.vol[w] = 0xFF;
        return;
    }
    amm.vnone[w] = 0;
    if ((amm.vpick >> w) & 1u) {
        if (amm.vwant[w] != 0xFFu || fm1_ms - amm.vset_ms[w] < AM_VOL_ECHO_MS || lv == amm.vol[w])
            return;                                     /* (our own setting coming back) */
        amm.vpick &= (uint8_t)~(1u << w);               /* changed outside (the Windows mixer): take over again */
    }
    amm.vol[w] = (uint8_t)lv;
}
/* the main loop: the level wanted to the helper; no helper: the volume key taps */
static void am_mouse_vol_poll(void)
{
    uint32_t w;
    for (w = 0; w < 2u; w++)
        if (amm.vwant[w] != 0xFFu && amm.linked && fm1_ms - amm.vset_ms[w] >= AM_VOL_SET_MS &&
            am_mouse_vh(AM_VH_VOL_SET, w, amm.vwant[w])) {
            amm.vwant[w] = 0xFF;
            amm.vset_ms[w] = fm1_ms;
        }
    while (amm.cckey || amm.ccn) {                      /* a tap: the key down, then let go */
        if (amm.cckey) {
            if (!am_hid_push_cc(0))
                return;
            amm.cckey = 0;
            continue;
        }
        if (!am_hid_push_cc(amm.ccn > 0 ? 1u : 2u))
            return;
        amm.cckey = 1;
        amm.ccn += amm.ccn > 0 ? -1 : 1;
        amm.cctaps++;
    }
}
/* ---- the FX pages: 16 pages (a pad picks one) x 8 knob slots, each a saved pointer position (the helper's
 * fxpages.ini; ABSOLUTE or WINDOW as the pads) and a behaviour. A slot's knob turned: the helper takes the
 * pointer to the slot's saved spot, and (DRAG SNAP) presses LEFT and drags with the turn / (SCROLL) turns the
 * wheel; AM release ms after the last detent LEFT up and the pointer snaps to the saved spot again. The same stream as
 * the K1 / K2 snap (FX_BEGIN, its result, MOVE / WHEEL, SNAP_END). FX held + a knob: its slot saved (once per hold);
 * FX held + < >: the slot's behaviour; FX held + SEQ REC held + a knob: its slot cleared. ---- */
enum { AM_FB_SNAPV, AM_FB_SNAPH, AM_FB_SCRV, AM_FB_SCRH, AM_FB_N };
#define AM_FX_ACK_MS 600u                               /* FX_BEGIN's result (a window restored: up to ~200 ms) */
static uint32_t am_fx_beh(uint32_t slot) { return (amm.fx_beh[(slot >> 2) & 31u] >> (2u * (slot & 3u))) & 3u; }
static void am_fx_beh_set(uint32_t slot, uint32_t b)
{
    uint8_t *p = &amm.fx_beh[(slot >> 2) & 31u];
    *p = (uint8_t)((*p & ~(3u << (2u * (slot & 3u)))) | ((b & 3u) << (2u * (slot & 3u))));
}
static int am_fx_isset(uint32_t slot) { return (amm.fx_set[(slot >> 3) & 15u] >> (slot & 7u)) & 1u; }
static int am_fx_iswin(uint32_t slot) { return (amm.fx_win[(slot >> 3) & 15u] >> (slot & 7u)) & 1u; }
static uint32_t am_fx_slot(uint32_t k) { return amm.fx_page * 8u + (k & 7u); }

/* an FX knob ended: its moves, then SNAP_END (am_mouse_snap_try_end) */
static void am_fx_end(void)
{
    if (amm.snap != AM_SN_OFF && amm.snap_kind == 1u) {
        amm.snap_end = 1;
        am_mouse_snap_try_end();
    }
}
/* the result for FX_BEGIN: the moves go, or nothing happens (why) */
static void am_fx_begun(uint32_t slot, uint32_t ok, uint32_t why)
{
    static const char *const WHY[] = {"NOT DONE", "NOT SET", "WINDOW NOT FOUND", "OUTSIDE WINDOW", "RESAVE"};
    if (amm.snap != AM_SN_WAIT || amm.snap_kind != 1u || slot != amm.fx_slot)
        return;                                         /* (an earlier knob's, ended since) */
    if (ok) {
        amm.snap = AM_SN_ON;
        am_mouse_snap_flush();
        return;
    }
    amm.snap = AM_SN_OFF;                               /* (the helper started nothing) */
    amm.snap_end = 0;
    amm.sdx = amm.sdy = amm.swh = amm.span = 0;
    am_fx_say(WHY[why < 5u ? why : 0u], slot);
}
/* knob k turned d detents on the FX page, FX not held */
static void am_fx_play(uint32_t k, int32_t d)
{
    uint32_t slot = am_fx_slot(k), b = am_fx_beh(slot);
    int32_t dir = d < 0 ? -1 : 1, n = d < 0 ? -d : d, step;
    if (!d)
        return;
    if (!am_fx_isset(slot)) {
        am_fx_say("NOT SET", slot);
        return;
    }
    if (!amm.linked) {
        am_mouse_say("NO HELPER", 0);
        return;
    }
    if (amm.snap != AM_SN_OFF && (amm.snap_kind != 1u || amm.fx_slot != slot || amm.snap_end)) {
        amm.snap_end = 1;                               /* another knob (or one ending): that one ends first */
        am_mouse_snap_try_end();
        if (amm.snap != AM_SN_OFF)
            return;                                     /* (the ring is full: this detent is dropped) */
    }
    if (amm.snap == AM_SN_OFF) {
        if (!am_mouse_vh(AM_VH_FX_BEGIN, slot, b))
            return;
        amm.snap = AM_SN_WAIT;
        amm.snap_kind = 1;
        amm.fx_slot = (uint8_t)slot;
        amm.snap_t0 = fm1_ms;
        amm.sdx = amm.sdy = amm.swh = amm.span = 0;
        amm.fx_begins++;
        am_mouse_sel_up(0, slot);                      /* (the helper's editor: this one) */
    }
    if (b == AM_FB_SCRV || b == AM_FB_SCRH)
        step = AM_MSCROLL[amm.scroll % AM_MC_N][am_mouse_band(k, dir, (uint32_t)n)] * n * dir;
    else
        step = AM_MCURVE[amm.curve % AM_MC_N][am_mouse_band(k, dir, (uint32_t)n)] * n * dir;
    if (b == AM_FB_SNAPV)
        amm.sdy += amm.invy ? step : -step;             /* CW up (INVERT Y: down) */
    else if (b == AM_FB_SNAPH)
        amm.sdx += step;                                /* CW right */
    else if (b == AM_FB_SCRV)
        amm.swh += step;                                /* CW up */
    else
        amm.span += step;                               /* CW right */
    amm.snap_ms = fm1_ms;
    if (amm.snap == AM_SN_ON)
        am_mouse_snap_flush();
}
/* knob k turned with FX held: its slot saved (the first detent of this hold) / cleared (SEQ REC held too) */
static void am_fx_assign(uint32_t k, int clear)
{
    uint32_t slot = am_fx_slot(k);
    amm.fx_sel = (uint8_t)(k & 7u);
    if (amm.fx_saved & (1u << (k & 7u)))
        return;
    amm.fx_saved |= (uint8_t)(1u << (k & 7u));
    if (!amm.linked) {
        am_mouse_say("NO HELPER", 0);
        return;
    }
    if (clear)
        am_mouse_vh(AM_VH_FX_CLEAR, slot, 0);
    else
        am_mouse_vh(AM_VH_FX_SAVE, slot, am_fx_beh(slot) | amm.fmode_def);
    am_mouse_sel_up(0, slot);
}
/* FX held + < >: the picked slot's behaviour, the next / the one before */
static void am_fx_beh_step(int32_t dir)
{
    uint32_t slot = am_fx_slot(amm.fx_sel), b = (am_fx_beh(slot) + (dir > 0 ? 1u : AM_FB_N - 1u)) % AM_FB_N;
    am_fx_beh_set(slot, b);
    amm.changed = 1;
    if (amm.linked)                                     /* (a slot without a spot too: the editor shows it) */
        am_mouse_vh(AM_VH_FX_BEH, slot, b);
    am_mouse_sel_up(0, slot);
}
/* the helper's FX map: the slots with a position, WINDOW ones */
static void am_fx_map_in(const uint8_t *m)
{
    uint32_t p;
    for (p = 0; p < 16u; p++) {
        if (amm.fx_set[p] != m[2 + p] || amm.fx_win[p] != m[18 + p])
            amm.changed = 1;
        amm.fx_set[p] = m[2 + p];
        amm.fx_win[p] = (uint8_t)(m[18 + p] & m[2 + p]);
    }
}
/* the helper's "Reset all saved coordinates": bit 0 the pads, bit 1 the FX pages (kept: am.c saves the record) */
static void am_mouse_reset_in(uint32_t what)
{
    uint32_t i;
    if (what & 1u) {
        amm.pad_on = 0;
        for (i = 0; i < 16u; i++)
            amm.pad_act[i] = amm.pmode_def;             /* (HOVER, NEW PAD MODE) */
    }
    if (what & 2u) {
        am_fx_end();                                    /* (an FX knob on: ended) */
        memset(amm.fx_set, 0, sizeof amm.fx_set);
        memset(amm.fx_win, 0, sizeof amm.fx_win);
        memset(amm.fx_beh, 0, sizeof amm.fx_beh);
        amm.fx_sel = 0;
    }
    if (what & 3u) {
        amm.changed = 1;
        am_mouse_say((what & 3u) == 3u ? "ALL SPOTS RESET" : what & 1u ? "PAD SPOTS RESET" : "FX SPOTS RESET", 0);
    }
}
static void am_fx_result_in(const uint8_t *m)
{
    uint32_t slot = m[2] & 127u;
    if (m[3] == AM_VH_FX_BEGIN)
        am_fx_begun(slot, m[4], m[5]);
    else if (m[3] == AM_VH_FX_SAVE)
        am_fx_say(m[4] ? "SAVED" : m[5] == 2u ? "NO WINDOW" : "NOT SAVED", slot);
    else if (m[3] == AM_VH_FX_CLEAR)
        am_fx_say(m[4] ? "CLEARED" : "NOT SET", slot);
}

/* ---- the helper's editor (a Stream Deck like window): what is used here is selected there, and the other way ---- */
/* a control used on the SMK: kind 0 an FX slot, 1 a pad, 2 an FX page; framed here too */
static void am_mouse_sel_up(uint32_t kind, uint32_t idx)
{
    if (kind == 3u || kind == 4u) {                     /* a MIDI CTRL knob / fader: only for the open editor, once */
        uint8_t g1 = (uint8_t)(kind == 3u ? idx + 1u : 33u + idx);
        if (!amm.linked || !amm.editor || amm.hsel_ctl == g1)
            return;
        amm.hsel_ctl = g1;
        amm.changed_sel = 1;
        if (am_mouse_vh(AM_VH_SELECT_UP, kind, idx))
            amm.sel_ups++;
        return;
    }
    if (kind == 0u)
        amm.hsel_fx = (uint8_t)(idx + 1u);
    else if (kind == 1u)
        amm.hsel_pad = (uint8_t)(idx + 1u);
    if (amm.linked && amm.editor && am_mouse_vh(AM_VH_SELECT_UP, kind, idx))
        amm.sel_ups++;
}
/* SELECT: the control selected in the editor (kind 255: none) */
static void am_mouse_select_in(const uint8_t *m)
{
    amm.editor = (uint8_t)(m[2] != 254u);
    if (m[2] == 0u && m[3] < 128u) {
        amm.hsel_fx = (uint8_t)(m[3] + 1u);
        if (amm.fx_page != m[3] / 8u)
            am_fx_end();
        amm.fx_page = (uint8_t)(m[3] / 8u);
        amm.fx_sel = (uint8_t)(m[3] % 8u);
        amm.hsel_go = 1;
    } else if (m[2] == 1u && m[3] < 16u) {
        amm.hsel_pad = (uint8_t)(m[3] + 1u);
        amm.hsel_go = 2;
    } else if (m[2] == 2u && m[3] < 16u) {
        if (amm.fx_page != m[3])
            am_fx_end();
        amm.fx_page = m[3];
        amm.hsel_go = 1;
    } else if ((m[2] == 3u && m[3] < 32u) || (m[2] == 4u && m[3] < 16u)) {
        amm.hsel_ctl = (uint8_t)(m[2] == 3u ? m[3] + 1u : 33u + m[3]);
        amm.hsel_go = 3;
    } else {
        amm.hsel_fx = amm.hsel_pad = 0;
    }
    if (m[2] != 3u && m[2] != 4u)
        amm.hsel_ctl = 0;                               /* (one control framed at a time) */
    amm.changed = 1;
}
/* FX_BEHS / PAD_ACTS: the editor's behaviours and pad actions, every one (kept as ours) */
static void am_mouse_behs_in(const uint8_t *m)
{
    uint32_t i;
    for (i = 0; i < 32u; i++)
        if (amm.fx_beh[i] != m[2 + i]) {
            amm.fx_beh[i] = m[2 + i];
            amm.changed = 1;
        }
}
static void am_mouse_acts_in(const uint8_t *m)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        uint8_t a = (uint8_t)(m[2 + i] & (3u | AM_PA_WIN));
        if (amm.pad_act[i] != a) {
            amm.pad_act[i] = a;
            amm.changed = 1;
        }
    }
}

/* ---- titles (am_store.c am_tt): the helper sends them (AM_VH_TITLES); after link-up the SMK sends the ones it keeps
 * (AM_VH_TITLES_UP), a few per poll, so a helper that lost its ini gets them back ---- */
#define AM_TT_ALL (AM_TT_FX + AM_TT_PADS + AM_TT_PAGES + AM_TT_PPAGES)
static void am_tt_index(uint32_t g, uint32_t *k, uint32_t *i)   /* 0..175 -> kind, index */
{
    uint32_t a = AM_TT_FX, b = a + AM_TT_PADS, c = b + AM_TT_PAGES;
    *k = g < a ? AM_TK_FX : g < b ? AM_TK_PAD : g < c ? AM_TK_PAGE : AM_TK_PPAGE;
    *i = g < a ? g : g < b ? g - a : g < c ? g - b : g - c;
}
static void am_tt_in(const uint8_t *m)
{
    uint32_t k = m[2] & 0x7Fu, exact = m[2] & 0x80u, first = m[3], n = m[4] > 3u ? 3u : m[4], j, ch = 0;
    for (j = 0; j < n; j++) {
        const uint8_t *t = m + 5 + 16u * j;
        uint8_t s[AM_TT_N];
        memcpy(s, t, AM_TT_N);
        s[AM_TT_N - 1u] = 0;
        if (!exact && !s[0])
            continue;                                   /* (a merge: an empty one is not a clear) */
        ch |= (uint32_t)am_tt_put(k, first + j, s);
    }
    if (ch) {
        amm.tt_ms = fm1_ms | 1u;
        amm.changed = 1;                                /* (the cards, the pads and the header again) */
    }
}
static void am_tt_upload(void)                          /* one AM_VH_TITLES_UP per poll, the ring not crowded */
{
    uint32_t k, i, k2, i2, n;
    uint8_t m[3 + 3u * AM_TT_N];
    while (amm.tt_up < AM_TT_ALL) {
        am_tt_index(amm.tt_up, &k, &i);
        if (am_tt_at(k, i)[0])
            break;
        amm.tt_up++;                                    /* (no title: nothing to send) */
    }
    if (amm.tt_up >= AM_TT_ALL || am_vq_w - am_vq_r >= AM_VQ / 2u)
        return;
    memset(m, 0, sizeof m);
    m[0] = (uint8_t)k;
    m[1] = (uint8_t)i;
    for (n = 0; n < 3u && amm.tt_up + n < AM_TT_ALL; n++) {
        am_tt_index(amm.tt_up + n, &k2, &i2);
        if (k2 != k)
            break;
        memcpy(m + 3 + AM_TT_N * n, am_tt_at(k2, i2), AM_TT_N);
    }
    m[2] = (uint8_t)n;
    if (am_vh_send(AM_VH_TITLES_UP, m, 3u + AM_TT_N * n))
        amm.tt_up = (uint16_t)(amm.tt_up + n);
}
/* the colour a pad's (or an FX page's) title is drawn in: its LED colour, a dark one lightened for text */
static uint16_t am_tt_rgb(uint32_t p)
{
    uint32_t r = AM_PAD_RGB[p & 15u][0], g = AM_PAD_RGB[p & 15u][1], b = AM_PAD_RGB[p & 15u][2];
    if ((r * 30u + g * 59u + b * 11u) / 100u < 100u) {
        r = (r + 255u) / 2u;
        g = (g + 255u) / 2u;
        b = (b + 255u) / 2u;
    }
    return RGB(r, g, b);
}

/* one report from the helper */
static void am_mouse_vh_in(const uint8_t *m)
{
    uint32_t i;
    if (!amm.linked) {                                  /* (the link came up: the map and the levels, please) */
        am_mouse_vh(AM_VH_HELLO, 0, 0);
        amm.tt_up = 0;                                  /* (and the titles kept here go up) */
        amm.beh_up = 1;                                 /* (and the FX behaviours) */
        amm.vpick = 0;
        am_pp_link_up();                                /* (and the PATCH pages' info) */
    }
    amm.link_ms = fm1_ms;
    amm.linked = 1;
    switch (m[0]) {
    case AM_VH_MAP: {                                   /* the pads with a position: the helper's; the actions: ours */
        uint16_t on = (uint16_t)(m[2] | m[3] << 8);
        for (i = 0; i < 16u; i++)                      /* (a pad that lost its position: the default mode) */
            if (((amm.pad_on & ~on) >> i) & 1u)
                amm.pad_act[i] = (uint8_t)((amm.pad_act[i] & 3u) | amm.pmode_def);
        if (on != amm.pad_on)
            amm.changed = 1;
        amm.pad_on = on;
        for (i = 0; i < 16u; i++)
            if (((on >> i) & 1u) && m[4 + i] != amm.pad_act[i])
                am_mouse_vh(AM_VH_PAD_ACTION, i, amm.pad_act[i]);
        break;
    }
    case AM_VH_SNAP_ACK:
        if (amm.snap == AM_SN_WAIT && amm.snap_kind == 0u) {
            amm.snap = AM_SN_ON;                        /* LEFT is down at the helper: the moves go */
            am_mouse_snap_flush();
        } else if (amm.snap == AM_SN_OFF) {
            am_mouse_vh(AM_VH_SNAP_END, 0, 0);          /* (too late, a plain drag ran: the helper lets go) */
        }
        break;
    case AM_VH_RESET:
        am_mouse_reset_in(m[2]);
        break;
    case AM_VH_SELECT:
        am_mouse_select_in(m);
        break;
    case AM_VH_FX_BEHS:
        am_mouse_behs_in(m);
        break;
    case AM_VH_PAD_ACTS:
        am_mouse_acts_in(m);
        break;
    case AM_VH_CTRL_GET:                                /* the editor: every control / the globals, then changes */
        amm.ctl_on = 1;
        if (m[2] & 1u)
            memset(amm.ctl_up, 0xFF, sizeof amm.ctl_up);
        if (m[2] & 2u)
            amm.glob_up = 1;
        if (m[2] & 4u)
            amm.kb_up = 15;                         /* (stage 2o: + the KEYS page) */
        if (m[2] & 1u)
            amm.vals_up = 1;
        break;
    case AM_VH_KEYBED:
        am_kb_in(m);
        break;
    case AM_VH_ACTION_REGISTER: { /* V2: Helper registers plugin action with firmware */
        /* m[1] = seq, m[2] = payload_len, m[3] = reserved */
        /* Payload starts at m[4]: plugin_id (up to 32 bytes), action_id (up to 32 bytes) */
        const uint8_t *p = &m[4];
        uint32_t i;
        uint8_t reg = 0;
        /* Find empty slot or existing entry */
        for (i = 0; i < SMKPROFILE_ACTION_REGISTRY_MAX; i++) {
            if (smkprofile_action_registry[i].handle == 0xFF) {
                /* Empty slot */
                smkprofile_action_registry[i].handle = (uint8_t)i;
                break;
            }
            if (smkprofile_action_registry[i].handle != 0xFF &&
                !strcmp(smkprofile_action_registry[i].plugin_id, (const char *)p) &&
                !strcmp(smkprofile_action_registry[i].action_id, (const char *)(p + 32))) {
                /* Already registered - update */
                reg = 1;
                break;
            }
        }
        if (i >= SMKPROFILE_ACTION_REGISTRY_MAX) {
            /* No room - reject */
            am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1); /* result = UNSUPPORTED? */
            break;
        }
        /* Copy plugin_id and action_id */
        memset(smkprofile_action_registry[i].plugin_id, 0, 32);
        memcpy(smkprofile_action_registry[i].plugin_id, p,          /* plugin_id */
               p[32] ? 32 : (uint32_t)strlen((const char *)p)); /* truncated if needed */
        memset(smkprofile_action_registry[i].action_id, 0, 32);
        memcpy(smkprofile_action_registry[i].action_id, p + 32,   /* action_id */
               p[64] ? 32 : (uint32_t)strlen((const char *)(p + 32)));
        smkprofile_action_registry[i].state = SMKPROFILE_ACTION_AVAILABLE;
        smkprofile_action_registry[i].trigger_count = 0;
        smkprofile_action_registry[i].last_trigger_ms = 0;
        memset(smkprofile_action_registry[i].parameters, 0, 16);
        smkprofile_action_registry[i].parameter_count = 0;
        /* Respond with ACTION_RESULT SUCCESS */
        am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1);
        break;
    }
    case AM_VH_CAPABILITY_SYNC: { /* V2: Helper syncs capabilities */
        /* m[2] = capability bitmap, m[3] = reserved */
        /* m[4..] = optional data */
        /* Update firmware capability state */
        /* Respond with ACTION_RESULT */
        am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1);
        break;
    }
    case AM_VH_ACTION_TRIGGER: { /* V2: Trigger a registered plugin action */
        /* m[4..35]: plugin_id (32 bytes), m[36..67]: action_id (32 bytes) */
        /* m[68..69]: param_count (u16 LE), m[70..]: param data */
        const uint8_t *p = &m[4];
        uint32_t i;
        char plugin_id[33] = {0};
        char action_id[33] = {0};
        uint8_t result = 0x04; /* default: INVALID_PARAMETERS */
        /* Extract plugin_id */
        memcpy(plugin_id, p, 32);
        /* Extract action_id */
        memcpy(action_id, p + 32, 32);
        /* Find registry entry */
        for (i = 0; i < SMKPROFILE_ACTION_REGISTRY_MAX; i++) {
            if (smkprofile_action_registry[i].handle != 0xFF &&
                strcmp(smkprofile_action_registry[i].plugin_id, plugin_id) == 0 &&
                strcmp(smkprofile_action_registry[i].action_id, action_id) == 0) {
                /* Found - trigger the action */
                smkprofile_action_registry[i].trigger_count++;
                smkprofile_action_registry[i].last_trigger_ms = fm1_ms;
                result = 0x00; /* SUCCESS */
                /* TODO: Actually execute the plugin action via Helper */
                break;
            }
        }
        if (i >= SMKPROFILE_ACTION_REGISTRY_MAX) {
            result = 0x03; /* UNAVAILABLE */
        }
        /* Send ACTION_RESULT back to Helper */
        am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1 + /* result byte */
                    (result == 0 ? 1 : 0)); /* payload length varies */
        /* Build result payload: result byte + optional info */
        /* For now, just send result byte */
        break;
    }
    case AM_VH_ACTION_FEEDBACK: { /* V2: Request action feedback */
        /* m[4..35]: plugin_id, m[36..67]: action_id */
        const uint8_t *p = &m[4];
        char plugin_id[33] = {0};
        char action_id[33] = {0};
        uint8_t i;
        /* Extract IDs */
        memcpy(plugin_id, p, 32);
        memcpy(action_id, p + 32, 32);
        /* Find registry entry */
        for (i = 0; i < SMKPROFILE_ACTION_REGISTRY_MAX; i++) {
            if (smkprofile_action_registry[i].handle != 0xFF &&
                strcmp(smkprofile_action_registry[i].plugin_id, plugin_id) == 0 &&
                strcmp(smkprofile_action_registry[i].action_id, action_id) == 0) {
                /* Send feedback */
                /* m[0]=cmd, m[1]=seq, m[2]=len, m[3]=reserved, m[4..]=feedback data */
                am_mouse_vh(AM_VH_ACTION_FEEDBACK, m[1], 1 + smkprofile_action_registry[i].parameter_count);
                /* Send parameter values */
                /* TODO: Send actual feedback data */
                break;
            }
        }
        /* If not found, send UNAVAILABLE */
        if (i >= SMKPROFILE_ACTION_REGISTRY_MAX) {
            am_mouse_vh(AM_VH_ACTION_FEEDBACK, m[1], 1);
        }
        break;
    }
    case AM_VH_ACTION_UPDATE: { /* V2: Synchronize action parameters */
        /* m[4..35]: plugin_id, m[36..67]: action_id, m[68]: param_count, m[69..]: param data */
        const uint8_t *p = &m[4];
        char plugin_id[33] = {0};
        char action_id[33] = {0};
        uint8_t i, param_count = p[68];
        /* Extract IDs */
        memcpy(plugin_id, p, 32);
        memcpy(action_id, p + 32, 32);
        /* Find registry entry */
        for (i = 0; i < SMKPROFILE_ACTION_REGISTRY_MAX; i++) {
            if (smkprofile_action_registry[i].handle != 0xFF &&
                strcmp(smkprofile_action_registry[i].plugin_id, plugin_id) == 0 &&
                strcmp(smkprofile_action_registry[i].action_id, action_id) == 0) {
                /* Update parameters */
                memcpy(smkprofile_action_registry[i].parameters, p + 69, param_count);
                smkprofile_action_registry[i].parameter_count = param_count;
                /* Send ACTION_RESULT SUCCESS */
                am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1);
                break;
            }
        }
        if (i >= SMKPROFILE_ACTION_REGISTRY_MAX) {
            am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1); /* UNAVAILABLE */
        }
        break;
    }
    case AM_VH_ACTION_DISCOVER: { /* V2: Discover available actions from Helper */
        /* Helper responds with list of registered actions */
        /* For now, just send ACTION_RESULT */
        am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1);
        break;
    }
    case AM_VH_ACTION_UNAVAILABLE: { /* V2: Mark action UNAVAIL */
        /* m[4..35]: plugin_id, m[36..67]: action_id */
        const uint8_t *p = &m[4];
        char plugin_id[33] = {0};
        char action_id[33] = {0};
        uint8_t i;
        /* Extract IDs */
        memcpy(plugin_id, p, 32);
        memcpy(action_id, p + 32, 32);
        /* Find and mark UNAVAIL */
        for (i = 0; i < SMKPROFILE_ACTION_REGISTRY_MAX; i++) {
            if (smkprofile_action_registry[i].handle != 0xFF &&
                strcmp(smkprofile_action_registry[i].plugin_id, plugin_id) == 0 &&
                strcmp(smkprofile_action_registry[i].action_id, action_id) == 0) {
                smkprofile_action_registry[i].state = SMKPROFILE_ACTION_UNAVAIL;
                smkprofile_action_registry[i].handle = 0xFF;
                /* Send ACTION_RESULT */
                am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1);
                break;
            }
        }
        if (i >= SMKPROFILE_ACTION_REGISTRY_MAX) {
            am_mouse_vh(AM_VH_ACTION_RESULT, 0x43, 1);
        }
        break;
    }
    case AM_VH_GLOBAL:
        am_glob_in(m);
        break;
    case AM_VH_TITLES:
        am_tt_in(m);
        break;
    case AM_VH_FX_MAP:
        am_fx_map_in(m);
        break;
    case AM_VH_FX_RESULT:
        am_fx_result_in(m);
        break;
    case AM_VH_PAD_RESULT:                              /* pad, the request, ok, why not (AM_VH_WHY_*) */
        if (m[2] < 16u) {
            static const char *const WHY[] = {"NOT DONE", "NOT SET", "WINDOW NOT FOUND", "OUTSIDE WINDOW", "RESAVE"};
            const char *why = WHY[m[5] < 5u ? m[5] : 0u];
            if (m[3] == AM_VH_PAD_SAVE)
                am_mouse_say(m[4] ? "SAVED" : "NOT SAVED", m[2] + 1u);
            else if (m[3] == AM_VH_PAD_CLEAR)
                am_mouse_say(m[4] ? "CLEARED" : "NOT SET", m[2] + 1u);
            else if (!m[4])
                am_mouse_say(m[5] ? why : m[3] == AM_VH_PAD_GO ? "NOT SET" : "NOT DONE", m[2] + 1u);
        }
        break;
    case AM_VH_VOL:                                     /* which, percent (255: none) */
        am_mouse_vol_in(m[2], m[3]);
        break;
    default:                                            /* AM_VH_PING; (stage 2p) the PATCH pages' */
        am_pp_vh_in(m);
        break;
    }
}

/* the main loop: the helper's reports, the snap, the release timer; what the full rings held back */
static void am_mouse_poll(void)
{
    uint8_t m[AM_VH_N];
    while (am_vh_recv(m))
        am_mouse_vh_in(m);
    if (amm.linked)
        am_tt_upload();
    if (amm.linked && amm.beh_up && am_vq_w - am_vq_r < AM_VQ / 2u && am_vh_send(AM_VH_FX_BEHS_UP, amm.fx_beh, 32))
        amm.beh_up = 0;
    am_ctl_upload();                                    /* the MIDI CTRL controls changed here / asked for */
    am_page_upload();                                   /* the page shown here: the editor shows the same */
    if (amm.tt_ms && (int32_t)(fm1_ms - amm.tt_ms) >= 1000) {   /* a title changed: kept (its own record) */
        amm.tt_ms = 0;
        am_titles_save();
    }
    if (amm.linked && fm1_ms - amm.link_ms >= AM_LINK_MS) {
        amm.linked = 0;                                 /* the helper went away */
        amm.hsel_fx = amm.hsel_pad = amm.editor = 0;    /* (its selection, its editor: gone too) */
        amm.hsel_ctl = amm.ctl_on = amm.glob_up = amm.kb_up = 0;
        memset(amm.ctl_up, 0, sizeof amm.ctl_up);
        if (amm.snap == AM_SN_WAIT && amm.snap_kind == 0u) {
            am_mouse_snap_fall();
        } else if (amm.snap != AM_SN_OFF && amm.snap_kind == 1u) {
            amm.snap = AM_SN_OFF;                       /* (an FX knob: nothing to do without it) */
            amm.snap_end = 0;
            amm.sdx = amm.sdy = amm.swh = amm.span = 0;
            am_mouse_say("NO HELPER", 0);
        }
    }
    if (amm.snap == AM_SN_WAIT && amm.snap_kind == 0u && fm1_ms - amm.snap_t0 >= AM_SNAP_ACK_MS)
        am_mouse_snap_fall();                           /* no ack in time */
    if (amm.snap == AM_SN_WAIT && amm.snap_kind == 1u && !amm.snap_end && fm1_ms - amm.snap_t0 >= AM_FX_ACK_MS) {
        amm.sdx = amm.sdy = amm.swh = amm.span = 0;     /* an FX knob, no result in time: ended, nothing moved */
        amm.snap_end = 1;
        am_fx_say("NOT DONE", amm.fx_slot);
    }
    if (amm.snap == AM_SN_ON) {
        am_mouse_snap_flush();
        if (!amm.snap_end && fm1_ms - amm.snap_ms >= am_mouse_rel_ms())
            amm.snap_end = 1;                           /* AM release ms after the last snap detent */
    }
    am_mouse_snap_try_end();
    if (amm.drag && fm1_ms - amm.drag_ms >= am_mouse_rel_ms()) {
        amm.want &= (uint8_t)~1u;                       /* AM release ms after the last drag detent: LEFT up */
        amm.drag = 0;
    }
    am_mouse_flush();
    am_mouse_vol_poll();
}
