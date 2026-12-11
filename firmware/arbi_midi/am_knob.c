/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (Felucca); ARBI MPE 1 BANNER knob (Arbi) */
/* ARBI MIDI: the BANNER metal knob card. COPIED from firmware/src/ui_draw.c (ARBI MPE 1 SMK37 working tree,
 * 2026-12-10): the bk_* maths of ui_draw.c lines 607-648 and draw_knob_banner() of lines 670-744. ui_draw.c is
 * not included whole: its header, footer and card feeder read the synth's song, track, page and engine state.
 * Changes from the source, nothing else:
 *   - COL_W / LG_CARD_H (ui.c, ui_draw.c) are AM_CARD_W / AM_CARD_H here, the same 57 px width;
 *   - the keycap branch (kid >= 0, "[OCT+]" on the value line) is left out: no card here shows a keycap;
 *   - the card's frame is drawn by the caller (am_ui.c), as draw_column_tall does around it.
 * Needs gfx.c (canvas, fonts, ux_mix, the T_* colours) before it. */
#define AM_CARD_W 57                                    /* a card: 57 wide at x 3 + 59 c (ui.c CARD_X) */
#define AM_CARD_H 84                                    /* (ARBI MPE: 86; the knob and value end at row 81) */
#define AM_CARD_X(c) (3 + 59 * (int32_t)(c))

/* ARBI, BANNER (Dec 5): a metal knob per card in place of the value's band and the gauge: the label (M, S where M is too
 * wide) on top, a 270 degree arc (each knob its own colour, the track black) round a brushed aluminium cap with a
 * ridged skirt and a dark pointer, the value and its unit on one line under it (M, S where M is too wide); label
 * and value always white (ARBI), only the arc coloured. Drawn per pixel, anti-aliased, in integer maths (no table) */
#define BK_CX 456                                       /* the knob's centre, 1/16 px: x 28.5, y 45.5 */
#define BK_CY 728
#define BK_RO 400                                       /* the arc: radius 25 .. 19 px */
#define BK_RI 304
#define BK_RM 288                                       /* the knob: 18 px, its cap 12.5 */
#define BK_RC 200
#define BK_VY 76                                        /* the value line's capitals' middle */
static const uint16_t BK_COL[4] = {RGB(255, 30, 30), RGB(255, 150, 0), RGB(40, 230, 80), RGB(0, 180, 255)};
/* ARBI MIDI (stage 2b): an endless knob (RELATIVE; SMB's relative behaviours draw an endless arc): the arc lit only
 * round the pointer (+-20 degrees), the pointer the needle (ratio). Set by the caller around draw_knob_banner. */
static uint8_t bk_endless;
static const char *bk_cc;                               /* ARBI MIDI: a titled knob's "CC20", after the value (or 0) */
static uint32_t bk_isqrt(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}
/* the angle of (x, y), degrees x 16, clockwise from +x (y down): 0 .. 5759 */
static int32_t bk_atan(int32_t x, int32_t y)
{
    int32_t ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, t, a;
    if (!ax && !ay) return 0;
    t = (ax > ay ? ay : ax) * 1024 / (ax > ay ? ax : ay);          /* Q10, 0 .. 1 */
    a = (t * 720 + t * (1024 - t) / 1024 * 250) / 1024;            /* x 16: 45 t + 15.6 t (1 - t) */
    if (ay > ax) a = 1440 - a;
    if (x < 0) a = 2880 - a;
    return y < 0 ? 5760 - a : a;
}
static int32_t bk_sin(int32_t d)                        /* degrees -> x 1024 (Bhaskara) */
{
    int32_t s = 1, p;
    d %= 360;
    if (d < 0) d += 360;
    if (d >= 180) { d -= 180; s = -1; }
    p = d * (180 - d);
    return s * 4096 * p / (40500 - p);
}
static int32_t bk_cov(int32_t edge, int32_t d)          /* 0 .. 16: how much of a pixel at d is inside edge */
{
    int32_t v = edge - d + 8;
    return v < 0 ? 0 : v > 16 ? 16 : v;
}
/* (ink_w: ui.c line 432, copied) the ink width of s in f */
static int32_t ink_w(const aafont_t *f, const char *s)
{
    int32_t b[4];
    text_ink(f, s, b);
    return b[2] > b[0] ? b[2] - b[0] : 0;
}
/* into the canvas (cv_begin(AM_CARD_W, AM_CARD_H, ..) before): label, knob, value; c picks the arc's colour */
static void draw_knob_banner(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio)
{
    const uint16_t kc = vc == T_DIM ? T_DIM : BK_COL[c & 3u], tc = RGB(255, 255, 255);   /* (ARBI: the texts always white) */
    int32_t fill = ratio <= 0 ? -1 : (ratio > 1000 ? 1000 : ratio) * 4320 / 1000;   /* the arc's lit part, deg x 16 */
    if (fill >= 0 && fill < 64)
        fill = 64;                                      /* (above 0: 4 degrees at least, not a hairline) */
    int32_t pa = 135 + (ratio < 0 ? 0 : (ratio > 1000 ? 1000 : ratio)) * 270 / 1000;   /* the pointer, degrees */
    int32_t pux = bk_sin(pa + 90), puy = bk_sin(pa);      /* its direction, x 1024 */
    int32_t x, y;
    char v[28];
    const aafont_t *f = &AF_M;
    if (label[0]) {
        if (ink_w(f, label) > AM_CARD_W - 6)
            f = &AF_S;
        if (f == &AF_S && ink_w(f, label) > AM_CARD_W - 4)
            cv_text_fit(2, 11 - AF_S_CAP_H / 2 - AF_S_CAP_Y, f, label, tc, T_SURF, AM_CARD_W - 4);
        else
            cv_text_in(0, f == &AF_M ? 6 - AF_M_CAP_Y : 7 - AF_S_CAP_Y, AM_CARD_W, f, label, tc, T_SURF);
    }
    for (y = 19; y < 72; y++)                           /* the knob: arc, skirt, cap, pointer */
        for (x = 2; x < AM_CARD_W - 2; x++) {
            int32_t dx = x * 16 + 8 - BK_CX, dy = y * 16 + 8 - BK_CY, d2 = dx * dx + dy * dy, d, a, k, m;
            uint16_t px = T_SURF;
            if (d2 > (BK_RO + 8) * (BK_RO + 8))
                continue;
            d = (int32_t)bk_isqrt((uint32_t)d2);
            a = bk_atan(dx, dy);
            k = bk_cov(BK_RO, d) - bk_cov(BK_RI, d); /* the arc's ring */
            if (k > 0) {
                int32_t pos = (a - 2160 + 5760) % 5760;    /* from its start, 135 degrees (lower left) */
                if (pos <= 4320)
                    px = ux_mix(px, (bk_endless ? (pos >= (pa - 135) * 16 - 320 && pos <= (pa - 135) * 16 + 320)
                                                : pos <= fill) ? kc : RGB(0, 0, 0), k * 100 / 16);
            }
            if ((m = bk_cov(BK_RM, d)) > 0) {           /* the knob */
                int32_t g, lit = d ? -dy * 64 / d : 0, pd;
                if (d > BK_RC) {                        /* the skirt: ridges, lit from above */
                    g = 52 + lit * 30 / 64 + (((a * 48 / 5760) & 1) ? (lit > 0 ? 18 : 6) : 0);
                    if (d > BK_RM - 24)
                        g = g * 6 / 10;
                } else {                                /* the cap: brushed, the cross-shaped sheen */
                    int32_t q = d2 ? 2 * dx * dy / (d2 / 64 + 1) : 0;   /* sin 2 theta, x 64 */
                    g = 150 + 70 * (q * q / 64) / 64 - 25 * d / BK_RC;
                    if (d > BK_RC - 16)
                        g = g * 3 / 4 + (dy < 0 ? 40 : 0);
                }
                g = g < 0 ? 0 : g > 245 ? 245 : g;
                pd = (dx * puy - dy * pux) / 1024;        /* the pointer: its distance from the line, 1/16 px */
                if (pd < 0) pd = -pd;
                k = (dx * pux + dy * puy) / 1024;         /* .. and along it */
                if (k > BK_RM * 15 / 100 && k < BK_RM * 80 / 100 && pd < 29)
                    g = g * (pd < 13 ? 0 : (pd - 13)) / 16 + (pd < 13 ? 10 : 10 * (29 - pd) / 16);
                px = ux_mix(px, RGB((uint32_t)g, (uint32_t)g, (uint32_t)(g + 6)), m * 100 / 16);
            }
            cv_pset(x, y, px);
        }
    if (val[0] && bk_cc && bk_cc[0]) {                  /* ARBI MIDI: a titled knob: value (+ unit), its CC small, grey */
        int32_t wc = text_w(&AF_S, bk_cc), wv, x0;
        str_cpy(v, val, 16);
        if (unit[0]) {
            str_cpy(v + str_len(v), " ", 2);
            str_cpy(v + str_len(v), unit, 10);
        }
        f = text_w(&AF_M, v) + 3 + wc <= AM_CARD_W - 4 ? &AF_M : &AF_S;
        wv = text_w(f, v);
        x0 = (AM_CARD_W - (wv + 3 + wc)) / 2;
        if (x0 < 2)
            x0 = 2;
        cv_text(x0, f == &AF_M ? BK_VY - 5 - AF_M_CAP_Y : BK_VY - 4 - AF_S_CAP_Y, f, v, tc);
        cv_text(x0 + wv + 3, BK_VY - 4 - AF_S_CAP_Y, &AF_S, bk_cc, T_MID);
    } else if (val[0]) {                                /* the value and its unit on one line */
        str_cpy(v, val, 16);
        if (unit[0]) {
            str_cpy(v + str_len(v), " ", 2);
            str_cpy(v + str_len(v), unit, 10);
        }
        f = ink_w(&AF_M, v) <= AM_CARD_W - 4 ? &AF_M : &AF_S;
        if (f == &AF_S && ink_w(f, v) > AM_CARD_W - 4)
            cv_text_fit(2, BK_VY - AF_S_CAP_H / 2 - AF_S_CAP_Y, f, v, tc, T_SURF, AM_CARD_W - 4);
        else
            cv_text_in(0, f == &AF_M ? BK_VY - 5 - AF_M_CAP_Y : BK_VY - 4 - AF_S_CAP_Y, AM_CARD_W, f, v, tc, T_SURF);
    }
}
