/* SPDX-License-Identifier: GPL-3.0-only
 * Boot order and the TIMER5 tick after Felucca's firmware/src/main.c (Copyright (C) 2026 Leo Kuroshita
 * (@kurogedelic), Hügelton Instruments); ARBI MIDI's own loop. */
/* ARBI MIDI: boot, the 10 kHz tick (input scan, ms, USB at 2 kHz), the main loop.
 * No audio, no sequencer, no synth: the SMK-37 as a controller. Kept from ARBI MPE so the unit can always be
 * updated or taken back to stock: the M-UPGRADE handshake and update (ota.c, tools/fm1_install.py, web installer),
 * the stock soft key SysEx F0 22 24 35 7D F7 and OCTAVE- + OCTAVE+ held 5 s (UBOOT, the manufacturer's updater).
 * The flash: read for the update path only; written only inside the OTA staging area by ota.c (0xBB000..0xBFFFF,
 * fm1_flash_map.h FL_OTA), never 0x0..0x3FFF, the BTIF / USRTRIM records (0xC0000, 0xC1000) or 0xFF000.
 * TODO stage 2: settings in the flash (the personality, banks, learn), pads, TRS MIDI OUT. */
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];

void fm1_timer5_irq(void)
{
    static uint32_t sub;
    uint32_t t0 = fm1_ticks();
    fm1_timer5_ack();
    fm1_input_tick();
    am_enc_irq();                                       /* (a new frame: the knobs, am_enc.c) */
    {   /* milliseconds from the 24 MHz TIMER4 */
        static uint32_t last, acc;
        acc += t0 - last;
        last = t0;
        while (acc >= 1000u * FM1_TICKS_PER_US) {
            acc -= 1000u * FM1_TICKS_PER_US;
            fm1_ms++;
        }
    }
    if (sub % 5u == 0u)
        usb_poll();                                     /* 2 kHz: all USB SIE traffic lives here */
    if (++sub == 10u)
        sub = 0;
}
void fm1_alnk0_irq(void) {}                             /* (hal/fm1_isr.S's audio entry: never attached here) */
extern void isr_timer5(void);

static void am_hex(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}
static void fm1_fault(const fm1_crash_t *c)
{
    char b[12];
    uint32_t t0;
    lcd_fill(0, 0, 240, 240, RGB(120, 0, 0));
    draw_text_line(0, 8, 240, &AF_M, "SMK CTRL DECK CRASH", RGB(250, 250, 250), RGB(120, 0, 0), 1);
    am_hex(b, c->vec);
    draw_text_line(10, 40, 220, &AF_M, b, RGB(250, 250, 250), RGB(120, 0, 0), 0);
    am_hex(b, c->pc);
    draw_text_line(10, 60, 220, &AF_M, b, RGB(250, 250, 250), RGB(120, 0, 0), 0);
    am_hex(b, c->rets);
    draw_text_line(10, 80, 220, &AF_M, b, RGB(250, 250, 250), RGB(120, 0, 0), 0);
    t0 = fm1_ticks();
    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)
        ;
    fm1_reboot();
}

static void am_uboot(const char *why)                   /* the manufacturer's update mode (the ROM's) */
{
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 110, 240, &AF_M, why, T_THEME, 1);
    fm1_delay_ms(20);
    usb_detach();
    fm1_delay_ms(30);
    bootguard.pending = 0;                              /* intentional reset: not a failed boot */
    fm1_enter_uboot();
}

/* ---- inputs -> events ---- */
static uint64_t am_keys_prev;
static uint8_t am_fad_prev[4] = {0xFF, 0xFF, 0xFF, 0xFF}, am_modw_prev = 0xFF;
static int16_t am_bend_prev = 0;                        /* (0: a wheel at rest sends nothing at power-on) */

static void am_ev(uint32_t kind, uint32_t id, int32_t val)
{
    am_ev_t e;
    e.kind = (uint8_t)kind;
    e.id = (uint8_t)id;
    e.val = (int16_t)val;
    am_pers_event(&e);
}

/* the wheels (stock: mux C address 4 = pitch, 5 = mod), self-calibrating. COPIED from firmware/src/main.c
 * smk_wheels() (lines 186-232, ARBI MPE 1 SMK37 working tree 2026-12-10), without its ui_say messages: the
 * pitch wheel's rest is its centre (taken at power-on, followed slowly while it rests), each wheel's range grows
 * to what it has reached. Pitch: -8192..8191 with a dead band; mod: 0..127, up (lower raw) = more.
 * (v13) Calibrated on the GLOBAL page's CALIBRATE tab (am_tt.x.wcal): the bend's low / centre / high and the mod's
 * rest / full as measured, the dead band as set; else the automatic way above.
 * (2.2) No idle traffic: the centre drifts only inside a 2-unit window and no more than 16 units in all; the bend
 * divisor is never below 32 units (a small move stays a small bend); the mod wheel goes from its rest (0) to what it
 * reached (127), its way taken from its first move, and either value holds until the reading moves 3 units */
static void am_wheels(int32_t *bend, int32_t *modw)
{
    enum { SPAN0 = 80, MOD_HYS = 3, BEND_MINSPAN = 32, DRIFT_WIN = 2, DRIFT_MAX = 16, BEND_HYS = 4 };
    static int32_t pc, plo, phi, mlo, mhi, rest, minit, drift;
    static int32_t mrest, mway, mraw = -1, mhold;
    static int32_t bzone;                               /* (calibrated bend) 0 in the dead zone, +1 / -1 out */
    int32_t p = fm1_in.wheel[0], m = fm1_in.wheel[1], d, b, mw, div;
    int32_t DEAD = am_tt.x.wdead ? am_tt.x.wdead : (int32_t)AM_XT_DEAD;
    *bend = 0;
    *modw = 0;
    if (fm1_in.frames < 300u)                           /* (the readings settle) */
        return;
    if (!pc) {
        pc = p;
        plo = p - SPAN0;
        phi = p + SPAN0;
    }
    if (!minit) { mlo = mhi = mrest = m; mway = 0; minit = 1; }
    if (p < plo) plo = p;
    if (p > phi) phi = p;
    if (m < mlo) mlo = m;
    if (m > mhi) mhi = m;
    d = p - pc;
    if (d > -DEAD && d < DEAD) {
        b = 0;                                          /* resting: the centre follows a small drift, so far and no
                                                         * further */
        if (++rest > 200) {
            rest = 0;
            if (d <= DRIFT_WIN && d >= -DRIFT_WIN && drift + d <= DRIFT_MAX && drift + d >= -DRIFT_MAX) {
                pc += d;
                drift += d;
            }
        }
    } else {
        rest = 0;
        if (d > 0) {
            div = phi - pc - DEAD;
            if (div < BEND_MINSPAN) div = BEND_MINSPAN;
            b = (d - DEAD) * 8191 / div;
        } else {
            div = pc - plo - DEAD;
            if (div < BEND_MINSPAN) div = BEND_MINSPAN;
            b = (d + DEAD) * 8192 / div;
        }
        b = b < -8192 ? -8192 : b > 8191 ? 8191 : b;
    }
    if (!mway) {                                        /* the mod wheel's way: its first move from rest */
        if (m - mrest >= MOD_HYS) mway = 1;             /* (higher raw = up) */
        else if (mrest - m >= MOD_HYS) mway = -1;       /* (lower raw = up) */
    }
    mw = 0;
    if (mway) {
        div = mway > 0 ? mhi - mrest : mrest - mlo;     /* (what it reached) */
        if (div < BEND_MINSPAN) div = BEND_MINSPAN;
        mw = mway > 0 ? (m - mrest) * 127 / div : (mrest - m) * 127 / div;
        mw = mw < 0 ? 0 : mw > 127 ? 127 : mw;
    }
    am_wcal_map(p, m, &b, &mw);                         /* (calibrated: as measured) */
    if ((am_tt.x.wcal & AM_WC_BEND) && am_tt.x.bhi > am_tt.x.bmid && am_tt.x.bmid > am_tt.x.blo) {
        int32_t db = p - (int32_t)am_tt.x.bmid;         /* (the dead zone: out at dead + 4, back in at dead) */
        if (!bzone) {
            if (db >= DEAD + BEND_HYS)
                bzone = 1;
            else if (db <= -(DEAD + BEND_HYS))
                bzone = -1;
            else
                b = 0;
        } else if (bzone > 0) {
            if (db < DEAD) {
                bzone = 0;
                b = 0;
            }
        } else if (db > -DEAD) {
            bzone = 0;
            b = 0;
        }
    } else {
        bzone = 0;
    }
    if (m - mraw >= MOD_HYS || mraw - m >= MOD_HYS) {   /* (holds through sensor noise) */
        mraw = m;
        mhold = mw;
    } else
        mw = mhold;
    *bend = b;
    *modw = mw < 0 ? 0 : mw > 127 ? 127 : mw;
}

static void am_inputs(void)
{
    uint32_t pressed, released, i, lk;
    uint64_t keys, ch;
    int32_t bend, modw;
    lk = fm1__lock();
    keys = fm1_in.keys;
    fm1__unlock(lk);
    ch = keys ^ am_keys_prev;
    if (ch) {
        for (i = 0; i < AM_KEYS; i++)
            if ((ch >> i) & 1u)
                am_ev(AM_EV_KEY, i, (keys >> i) & 1u ? (fm1_in.key_vel[i] ? fm1_in.key_vel[i] : 100) : 0);
        am_keys_prev = keys;
    }
    pressed = fm1_input_edges(&released);
    for (i = 0; i < AM_NBTN; i++) {
        if ((pressed >> i) & 1u)
            am_ev(AM_EV_BTN, i, 1);
        if ((released >> i) & 1u)
            am_ev(AM_EV_BTN, i, 0);
    }
    for (i = 0; i < 8u; i++) {
        int32_t s = am_enc_take(i);
        if (s)
            am_ev(AM_EV_ENC, i, s);
    }
    if (fm1_in.frames >= 200u)                          /* (the first readings settle) */
        for (i = 0; i < 4u; i++) {
            uint8_t v = fm1_in.fader[i];
            if (v != am_fad_prev[i]) {
                if (am_fad_prev[i] != 0xFF)
                    am_ev(AM_EV_FADER, i, v);
                am_fad_prev[i] = v;
            }
        }
    am_wheels(&bend, &modw);
    if (fm1_in.frames >= 300u) {
        if (bend != am_bend_prev) {
            am_bend_prev = (int16_t)bend;
            am_ev(AM_EV_BEND, 0, bend);
        }
        if ((uint8_t)modw != am_modw_prev) {
            if (am_modw_prev != 0xFF || modw)
                am_ev(AM_EV_MODW, 0, modw);
            am_modw_prev = (uint8_t)modw;
        }
    }
    {   /* the pads: a hit (the HAL's peak through the factory pad curve: its velocity) or a release */
        static uint16_t was;
        uint16_t on = 0;
        for (i = 0; i < SMK_NPAD; i++)
            if (fm1_in.pad_st[i] & 0x80u)
                on |= (uint16_t)(1u << i);
        for (i = 0; i < SMK_NPAD; i++)
            if (((on ^ was) >> i) & 1u)
                am_ev(AM_EV_PAD, i, (on >> i) & 1u ? smk_vel7(smk_curve(smk_trim_pad[i], fm1_in.pad_peak[i])) : 0);
        was = on;
    }
    {   /* the sustain pedal (mux C address 6, raw 0..1023): its rest is the reading at start; down = far from it.
         * Either polarity; hysteresis 300 / 150. (Not yet tried on a unit with a pedal.) */
        static int32_t rest = -1, down;
        int32_t r = fm1_in.pedal, d;
        if (fm1_in.frames >= 300u) {
            if (rest < 0)
                rest = r;
            d = r > rest ? r - rest : rest - r;
            if (!down && d > 300) {
                down = 1;
                am_ev(AM_EV_PEDAL, 0, 1);
            } else if (down && d < 150) {
                down = 0;
                am_ev(AM_EV_PEDAL, 0, 0);
            }
        }
    }
}

/* received MIDI: channel messages from usb.c's in ring; SysEx frames: PANEL here, the rest to ota.c */
static void am_rx(void)
{
    const uint8_t *p;
    uint32_t n;
    while (mi_r != mi_w) {
        uint32_t pkt = midi_in_q[mi_r % MQ];
        uint8_t b[3];
        RING_PUBLISH();
        mi_r++;
        b[0] = (uint8_t)(pkt >> 8);
        b[1] = (uint8_t)(pkt >> 16);
        b[2] = (uint8_t)(pkt >> 24);
        am_pers_rx_cable(b, (pkt >> 4) & 15u);          /* (the cable: ARBI MIDI / KEYS / MACKIE) */
    }
    if (midi_in_overflow) {
        mi_r = mi_w;
        midi_in_overflow = 0;
    }
    while (am_mksx_r != am_mksx_w) {                    /* MCU / HUI SysEx from the Mackie cable (am_usbmidi.h) */
        uint32_t k = am_mksx_r % AM_MKSX_N;
        am_pers_rx_mackie_sx(am_mksx[k], am_mksx_len[k]);
        RING_PUBLISH();
        am_mksx_r++;
    }
    if (ota_frame_get(&p, &n) && n >= 4u && p[0] == 0x7D && p[1] == 0x46 && p[2] == 0x4C) {
        am_pers_rx_sysex(p, n);                         /* 7D 46 4C ..: the FM-1 editor family (PANEL 0x54) */
        ota_frame_done();
    }
    ota_service();                                      /* M-UPGRADE handshake (any other frame) */
}

static void am_pads_dark(void)
{
    uint32_t i;
    for (i = 0; i < PADLED_N; i++)
        padled_set(i, 0, 0, 0);
    padled_dirty = 1;
    padled_flush();
}

static void am_leds(void)                               /* the button LEDs: the octave, the personality */
{
    uint32_t i;
    if (am.pers == AM_P_REMOTE) {                       /* (stage 3) the FM-1's LEDs on its buttons; FADER BANK: KEYS
                                                         * PANEL */
        for (i = 0; i < AM_NBTN && i < SMK_NLED; i++)
            fm1_led[i] = (uint8_t)am_remote_btn_lit(i);
        fm1_led_key(AM_B_KNOB_BANK, 1);
        fm1_led_key(AM_B_FADER_BANK, am.rkeys);
        if (am_btn_held(AM_B_GLOBE))
            fm1_led_key(AM_B_GLOBE, 1);
        return;
    }
    if (am.pers == AM_P_MCU) {                          /* (the DAW's LEDs: am_pers_poll; the octave, GLOBE held) */
        fm1_led_key(AM_B_OCT_DN, am.oct < 0);
        fm1_led_key(AM_B_OCT_UP, am.oct > 0);
        fm1_led_key(AM_B_GLOBE, am_btn_held(AM_B_GLOBE));
        return;
    }
    fm1_led_key(AM_B_OCT_DN, am.oct < 0);
    fm1_led_key(AM_B_OCT_UP, am.oct > 0);
    fm1_led_key(AM_B_KNOB_BANK, am.pers == AM_P_REMOTE || (am.pers == AM_P_DUMB && am.page == AM_PG_KNOBS));
    fm1_led_key(AM_B_FADER_BANK, am.pers == AM_P_DUMB && am.page == AM_PG_FADERS);
    fm1_led_key(AM_B_GLOBE, am_btn_held(AM_B_GLOBE));
    fm1_led_key(AM_B_SEQ_REC, am.learn);                /* learn */
    fm1_led_key(AM_B_FX, am.pers == AM_P_DUMB && am.page == AM_PG_FX);   /* the FX pages */
    fm1_led_key(AM_B_PATCH, am.pers == AM_P_DUMB && (am.page == AM_PG_PATCH || apt.dn));   /* (2p) the PATCH pages */
    fm1_led_key(AM_B_ARP, am.pers == AM_P_DUMB && (am.kx.on & AM_KXO_ARP));   /* the play buttons: on / off */
    fm1_led_key(AM_B_NOTE_REPEAT, am.pers == AM_P_DUMB && (am.kx.on & AM_KXO_RPT));
    fm1_led_key(AM_B_SCALE, am.pers == AM_P_DUMB && am.kb.scale != AM_SC_CHROM);
    fm1_led_key(AM_B_CHORD, am.pers == AM_P_DUMB && (am.kx.on & AM_KXO_CHORD));
}

static void am_main(void)
{
    uint32_t f, last_draw = 0;
    {
        f = irq_save();
        flash_ok = FL_JEDEC_OK(FL_FAR(fl_jedec_ram)());  /* the expected 1 MiB part, else no update path */
        irq_restore(f);
    }
    if (flash_ok) {
        fl_plain_window_init();                         /* (as ARBI MPE's persist_boot: the data area above 0x9D000
                                                         * reads as plaintext through XIP, USRTRIM below) */
        ota_boot_cleanup();                             /* staging area left by an update */
    }
    ux.style = ST_BANNER;
    palette_set(0);
    lcd_init();
    am_ui_boot();
    fm1_input_init();
    am_battery_init();                                  /* battery percentage and charging detection */
    if (flash_ok)                                       /* the factory key / pad velocity curves (USRTRIM, read only) */
        smk_trim_load(fm1_xip_ptr(SMK_TRIM_FLASH));
    am_store_load(flash_ok);                            /* the learned CC numbers (am_store.c), else the defaults */
    if (flash_ok)
        am_titles_load();                               /* the titles (their own record), else none */
    if (flash_ok)
        am_pp_load();                                   /* the PATCH pages (stage 2p), else nothing set */
    am_pers_init();
    am_enc_init();
    usb_start();

    fm1_timer5_start(isr_timer5, 4);
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    am_pads_dark();
    {
        uint32_t t0 = fm1_ms;
        while (fm1_ms - t0 < 1500u) {                   /* the neon splash: 1500ms; USB enumerates meanwhile */
            fm1_wdt_feed();
            usb_retry(fm1_ms);
        }
    }
    am_keys_prev = fm1_in.keys;                         /* (keys already down at power-on: no notes) */
    lcd_fill(0, 0, 240, 240, T_BG);
    am.dirty = AM_D_ALL;
    for (;;) {
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        if (fm1_ms > 30000u && bootguard.pending) {     /* a crash or hang in the first 30 s counts */
            bootguard.pending = 0;
            bootguard.failed = 0;
        }
        {   /* OCTAVE- + OCTAVE+ held 5 s: UBOOT (the manufacturer's updater), a countdown from 2 s */
            static uint32_t t0, shown;
            uint32_t both = (1u << AM_B_OCT_DN) | (1u << AM_B_OCT_UP);
            if ((fm1_in.buttons & both) != both) {
                if (shown) {
                    shown = 0;
                    am_say("UPDATE CANCELLED", 0);
                }
                t0 = fm1_ms;
            } else if (fm1_ms - t0 > 2000u && fm1_ms - t0 <= 5000u) {
                uint32_t left = (5000u - (fm1_ms - t0) + 999u) / 1000u;
                if (left != shown) {
                    shown = left;
                    am_say_num("UBOOT IN", (int32_t)left);
                }
            } else if (fm1_ms - t0 > 5000u) {
                am_uboot("UBOOT");
            }
        }
        if (usb.uboot_req)                              /* SysEx F0 22 24 35 7D F7 from the host */
            am_uboot("UBOOT (USB)");
        am_rx();
        if (usb.ota_req) {                              /* M-UPGRADE upgrade command */
            usb.ota_req = 0;
            am_notes_off();
            if (flash_ok)
                ota_session();                          /* returns only if nothing was committed */
            lcd_fill(0, 0, 240, 240, T_BG);
            am_shown_ok = 0;
            am.dirty = AM_D_ALL;
        }
        am_inputs();
        am_pers_poll();
        am_leds();
        am_screen_tick();                               /* SMK screen streaming to Helper */
        if (fm1_ms - last_draw >= 15u) {                /* ~60 frames/s at most */
            last_draw = fm1_ms;
            am_ui_frame();
        }
    }
}

void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    if (bootguard.pending)
        bootguard.failed++;
    bootguard.pending = 1;
    if (bootguard.failed >= 2u) {                       /* two failed boots in a row: UBOOT, the way back */
        bootguard.failed = 0;
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s;                                        /* flash driver code that must run from RAM */
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    am_main();
    for (;;)
        ;
}
