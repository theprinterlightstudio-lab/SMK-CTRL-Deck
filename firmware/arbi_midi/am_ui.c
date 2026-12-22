/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the screen (240 x 240), BANNER style (gfx.c ST_BANNER colours: black, grey cards, white text, the
 * header black and the footer a dark red band, each with a red rule):
 *    0 ..  21  header: ARBI MIDI, MIDI activity, the page and bank (MIDI CTRL: "KNOBS B") or the personality (yellow)
 *   22 .. 190  the body: the 2 x 4 knob cards (am_knob.c: the BANNER metal knob), K1..K4 on top, K5..K8 below; or
 *              a PATCH page (two short knob rows, the 16 pads under them 4 x 4 down to the footer: am_draw_patch;
 *              PATCH + OCT+: the 2 x 4 knob cards, the 16 pads small under them in 2 rows of 8 to the bottom, no
              footer: am_draw_kgrid); or
 *              the fader page (4 vertical faders); or the DAW personality's message
 *  192 .. 221  the strip: learn; the program number; the 4 horizontal faders (a fader moved on the knob grid); or the
 *              last note and its velocity (3+ notes held: the chord's name) with a 37-key keyboard, the keys held lit
 *  222 .. 239  footer: the personality's line, or a message for 1.5 s
 * Only what changed is drawn (am.dirty; the cards compare what they show). The pads' LEDs: MIDI CTRL lights them dim,
 * a pad held bright; other personalities: dark. */
#include "ui_font_h.h"                                 /* AF_H 19 px / 700: the FX page name in the header */
#include "am_battery.h"                                 /* Battery percentage and charging status */
#define AM_HEAD_H 22
#define AM_CARD_Y(r) (AM_HEAD_H + 85 * (int32_t)(r))
#define AM_BODY_H (AM_STRIP_Y - AM_HEAD_H - 2)
#define AM_STRIP_Y 192
#define AM_STRIP_H 30
#define AM_FOOT_Y 222
#define AM_FOOT_H 18

static am_card_t am_shown[AM_NCARD];
static uint8_t am_shown_ok;                             /* bit per card: am_shown[i] is on the screen */
static uint8_t am_head_act;                             /* the activity dots as last drawn */
typedef struct {
    uint8_t bank, cc, fv, phys, pick, learn, dim, ok;
    uint8_t sel, edit, cur, blink;                      /* picked for its title; the title editor on it, its cursor */
    char title[AM_NAME_N + 2];                          /* the title ("" none), or the text being edited */
} am_fshow_t;
static am_fshow_t am_fshown[4];                         /* the fader page as drawn */

/* ABLETON PUSH's STRIP: the selected track's level in the header, left over right, as Push's own meters (green to
 * 0 dB = 108, red over it after 2 dark columns, on #0f0f0f); the meter alone redrawn when only it changes */
static int32_t am_sm_x, am_sm_w;                        /* where it is (0 wide: not shown) */
static uint16_t am_sm_level;                            /* the level drawn: left | right << 8 */
static uint32_t am_sm_bars;                             /* (the tests) the meter drawn alone */
static int am_sm_on(void) { return AM_ABLV() && abl.page == AM_ABP_SEL && !abl.pset; }
static uint16_t am_sm_now(void) { return (uint16_t)(abl.v[AM_AC_SMETER] | (uint32_t)abl.smr << 8); }
static void am_sm_bar(int32_t x, int32_t y, int32_t w, uint32_t v)   /* canvas (x, y): w x 7 */
{
    uint32_t k;
    int32_t z = 108 * w / 127;
    cv_rect(x, y, w, 7, RGB(15, 15, 15));
    for (k = 0; k < 2u; k++) {
        int32_t l = (int32_t)(k ? v >> 8 & 127u : v & 127u) * w / 127, by = y + (int32_t)k * 4;
        cv_rect(x, by, l < z ? l : z, 3, RGB(0, 255, 42));
        if (l > z + 2)
            cv_rect(x + z + 2, by, l - z - 2, 3, RGB(255, 0, 0));
    }
}
static void am_draw_sm(void)                            /* the meter alone */
{
    uint16_t v = am_sm_now();
    if (!am_sm_w || v == am_sm_level)
        return;
    cv_begin((uint32_t)am_sm_w, 7, RGB(15, 15, 15));
    am_sm_bar(0, 0, am_sm_w, v);
    cv_blit((uint32_t)am_sm_x, 7);
    am_sm_level = v;
    am_sm_bars++;
}
static void am_draw_head(void)
{
    char n[16];
    int32_t dx = 104;                                   /* the activity dots */
    uint32_t rx = fm1_ms - am_rx_ms < 120u && am_rx_count, tx = fm1_ms - am_tx_ms < 120u && am_tx_count;
    am_pers_title(n, sizeof n);
    if (AM_VP() == AM_P_DUMB && ((am.page == AM_PG_FX && am_tt.page[amm.fx_page][0]) ||
                                 (am.page == AM_PG_PATCH && am_tt.ppage[apt.page][0]))) {
        /* an FX page with a name: "FX 5" and the name one size up (H) in the page's colour, no activity dots;
         * too long: "5", then the name cut. (Stage 2p) a named PATCH page the same: "PATCH 5" */
        int fx = am.page == AM_PG_FX;
        uint32_t pg = fx ? amm.fx_page : apt.page;
        char pre[10], t[AM_TT_N];
        int32_t room;
        uint32_t k;
        str_cpy(pre, fx ? "FX " : "PATCH ", sizeof pre);
        fmt_int(pre + str_len(pre), (int32_t)pg + 1);
        str_cpy(t, fx ? am_tt.page[pg] : am_tt.ppage[pg], sizeof t);
        room = 240 - 6 - 6 - text_w(&AF_M, pre) - 8;
        if (text_w(&AF_H, t) > room) {
            fmt_int(pre, (int32_t)pg + 1);
            room = 240 - 6 - 6 - text_w(&AF_M, pre) - 8;
        }
        for (k = str_len(t); k > 1u && text_w(&AF_H, t) > room; k--)
            t[k - 1u] = 0;
        cv_begin(240, AM_HEAD_H, UX_HEAD);
        cv_text(6, CAP_IN(M, AM_HEAD_H - 1), &AF_M, pre, UX_NAME);
        cv_text(240 - 6 - text_w(&AF_H, t), CAP_IN(H, AM_HEAD_H - 1), &AF_H, t, am_tt_rgb(pg));
        cv_rect(0, AM_HEAD_H - 1, 240, 1, UX_BANDLN);
        cv_blit(0, 0);
        am_head_act = (uint8_t)(rx << 1 | tx | (usb.config ? 4u : 0u));
        return;
    }
    cv_begin(240, AM_HEAD_H, UX_HEAD);
    {                                                   /* MIDI CTRL with a scale: "C MAJ SNAP" for the mode's name */
        char sc[40];
        uint32_t lvl;
        am_kb_label(&am.kb, sc, sizeof sc);
        for (lvl = 0; AM_KB() && lvl < 4u; lvl++) {   /* (the play buttons' chips, shorter until they fit) */
            am_kx_label(sc, sizeof sc, lvl);
            if (text_w(&AF_S, sc) <= 94)
                break;
        }
        while (str_len(sc) > 1u && text_w(&AF_S, sc) > 94)
            sc[str_len(sc) - 1u] = 0;
        if (AM_KB() && sc[0])
            cv_text(6, text_w(&AF_M, sc) <= 94 ? CAP_IN(M, AM_HEAD_H - 1) : CAP_IN(S, AM_HEAD_H - 1),
                    text_w(&AF_M, sc) <= 94 ? &AF_M : &AF_S, sc, UX_NAME);
        else {                                          /* the mode's name, the dots after it; small if the title needs the room */
            int32_t w;
            am_mode_name(sc, sizeof sc);
            w = text_w(&AF_M, sc);
            if (6 + w + 6 + 13 + 6 > 240 - 6 - text_w(&AF_M, n)) {
                while (str_len(sc) > 1u && 6 + text_w(&AF_S, sc) + 6 + 13 + 6 > 240 - 6 - text_w(&AF_M, n))
                    sc[str_len(sc) - 1u] = 0;           /* (a long name, as PARAM's device: cut) */
                w = text_w(&AF_S, sc);
                cv_text(6, CAP_IN(S, AM_HEAD_H - 1), &AF_S, sc, RGB(250, 250, 250));
            } else {
                cv_text(6, CAP_IN(M, AM_HEAD_H - 1), &AF_M, sc, RGB(250, 250, 250));
            }
            if (6 + w + 6 > dx)
                dx = 6 + w + 6;
        }
    }
    if (AM_VP() == AM_P_MCU && !AM_ABL() && AM_MK_GRP(am.mkpage)) {  /* DAW MODE's GROUP A / B: both letters, the one shown
                                                                       * lit (ABLETON PUSH: its page's name) */
        uint32_t k;
        for (k = 0; k < 2u; k++) {
            int lit = am.mkpage == AM_MKP_TRK_A + k;
            uint16_t bg = lit ? UX_NAME : RGB(44, 46, 48);
            cv_rrect(197 + (int32_t)k * 20, 2, 18, AM_HEAD_H - 5, -4, bg, UX_HEAD);
            cv_text_in(197 + (int32_t)k * 20, 2 + CAP_IN(M, AM_HEAD_H - 5), 18, &AF_M, k ? "B" : "A",
                       lit ? RGB(0, 0, 0) : T_MID, bg);
        }
        cv_text(192 - text_w(&AF_S, "GROUP"), CAP_IN(S, AM_HEAD_H - 1), &AF_S, "GROUP", UX_NAME);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_GLOBAL && text_w(&AF_H, n) <= 240 - 12) {
        cv_text(240 - 6 - text_w(&AF_H, n), CAP_IN(H, AM_HEAD_H - 1), &AF_H, n, UX_NAME);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_GLOBAL) {
        cv_text(240 - 6 - text_w(&AF_M, n), CAP_IN(M, AM_HEAD_H - 1), &AF_M, n, UX_NAME);
    } else {
        cv_text(240 - 6 - text_w(&AF_M, n), CAP_IN(M, AM_HEAD_H - 1), &AF_M, n, UX_NAME);
    }
    if (AM_VP() == AM_P_MCU && !AM_ABLV() && am_mk.vu_ms[AM_MK_STRIPS] &&
        dx + 48 < 240 - 6 - text_w(&AF_M, n)) {         /* MASTER's meter L over R, where the DAW sends one */
        uint32_t k;
        for (k = 0; k < 2u; k++) {
            int32_t w = (int32_t)am_mk_vu_shown(AM_MK_STRIPS + k) * 28 / 1000;
            cv_rect(dx + 17, 5 + (int32_t)k * 6, 28, 5, RGB(30, 34, 32));
            cv_rect(dx + 17, 5 + (int32_t)k * 6, w, 5, w > 25 ? RGB(255, 40, 40) : w > 20 ? UX_NAME : RGB(40, 230, 80));
        }
    }
    am_sm_w = 0;
    if (am_sm_on()) {                                   /* STRIP: the dots first, then the selected track's meter */
        int32_t x1 = 240 - 6 - text_w(&AF_M, n) - 8;
        cv_rect(0, 0, x1 + 4, AM_HEAD_H - 1, UX_HEAD);
        dx = 6;
        am_sm_x = dx + 13 + 8;
        am_sm_w = x1 - am_sm_x;
        am_sm_level = am_sm_now();
        am_sm_bar(am_sm_x, 7, am_sm_w, am_sm_level);
    }
    cv_rect(dx, 8, 5, 5, !usb.config ? RGB(70, 70, 70) : tx ? RGB(40, 230, 80) : RGB(20, 90, 30));   /* USB / out */
    cv_rect(dx + 8, 8, 5, 5, rx ? RGB(0, 180, 255) : RGB(20, 50, 80));                               /* MIDI in */

    /* Battery indicator: show percentage and charging status */
    {
        extern am_battery_state_t am_battery;
        char batt_str[8];
        uint32_t batt_color, len;

        fmt_int(batt_str, (int32_t)am_battery.percent);
        len = str_len(batt_str);
        if (len < 7) {
            batt_str[len] = '%';
            batt_str[len + 1] = 0;
        }

        /* Color: red if low, yellow if charging, green if healthy */
        if (am_battery.is_low)
            batt_color = RGB(255, 50, 50);      /* red: low battery */
        else if (am_battery.is_charging)
            batt_color = RGB(255, 200, 50);     /* yellow: charging */
        else
            batt_color = RGB(100, 200, 100);    /* green: healthy */

        cv_text(dx + 16, CAP_IN(S, AM_HEAD_H - 1), &AF_S, batt_str, batt_color);
    }

    cv_rect(0, AM_HEAD_H - 1, 240, 1, UX_BANDLN);
    cv_blit(0, 0);
    am_head_act = (uint8_t)(rx << 1 | tx | (usb.config ? 4u : 0u));
}

/* ---- the knob grid ---- */
static int am_card_same(const am_card_t *a, const am_card_t *b)
{
    return str_eq(a->label, b->label) && str_eq(a->val, b->val) && str_eq(a->unit, b->unit) && a->ratio == b->ratio &&
           a->dim == b->dim && a->learn == b->learn && a->kind == b->kind && a->hot == b->hot && str_eq(a->aux, b->aux) &&
           str_eq(a->cc, b->cc) && a->frame == b->frame && str_eq(a->title, b->title) && a->tcol == b->tcol;
}
static void am_draw_sel_frame(int32_t w, int32_t h)    /* picked / being changed: a thick yellow frame */
{
    cv_frame(0, 0, w, h, UX_NAME);
    cv_frame(1, 1, w - 2, h - 2, UX_NAME);
    cv_frame(2, 2, w - 4, h - 4, UX_NAME);
}
/* a flat edit card (the CW/CCW editor's fields, the title editor; a knob card or a fader card): the label small
 * (yellow), the value large on the header's black; editing: the yellow frame; the title editor: its cursor, a bar
 * under the character it stands before (blinking) */
static void am_draw_edit_box(int32_t w, int32_t h, const char *label, const char *val, int32_t cursor, uint32_t hot)
{
    const aafont_t *f = cursor < 0 ? &AF_L : &AF_M;    /* numbers L, a title M; smaller where it would not fit */
    int32_t x0, y = h / 2 + 4;
    cv_rect(0, 0, w, h, UX_HEAD);
    cv_text_in(0, 8 - AF_S_CAP_Y, w, &AF_S, label, hot & 1u ? UX_NAME : T_MID, UX_HEAD);
    if (f == &AF_L && text_w(f, val) > w - 6)
        f = &AF_M;
    if (f == &AF_M && text_w(f, val) > w - 6)
        f = &AF_S;
    {
        int32_t chh = f == &AF_L ? AF_L_CAP_H : f == &AF_M ? AF_M_CAP_H : AF_S_CAP_H;
        int32_t chy = f == &AF_L ? AF_L_CAP_Y : f == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y;
        x0 = (w - text_w(f, val)) / 2;
        if (x0 < 3)
            x0 = 3;
        cv_text(x0, y - chh / 2 - chy, f, val, hot & 4u ? T_DIM : RGB(250, 250, 250));   /* (4: not in use) */
        if (cursor >= 0 && (hot & 2u)) {                /* the cursor: under the next character's place */
            char t[12];
            str_cpy(t, val, (uint32_t)cursor + 1u < sizeof t ? (uint32_t)cursor + 1u : sizeof t);
            cv_rect(x0 + text_w(f, t), y + chh / 2 + 3, 6, 2, UX_NAME);
        }
    }
    cv_frame(0, 0, w, h, T_LINE);
    if (hot & 1u)
        am_draw_sel_frame(w, h);
}
/* a CW / CCW card's half: an arrow (right: CW, left: CCW), the CC ("CC20") and its value large; lit in the knob's
 * colour when just sent */
static void am_draw_cw_half(int32_t y0, uint32_t i, const char *l, const char *v, int cw, int hot, int dim)
{
    uint16_t bg = hot ? BK_COL[i & 3u] : T_SURF;
    uint16_t tc = dim ? T_DIM : hot ? RGB(0, 0, 0) : RGB(250, 250, 250), lc = dim ? T_DIM : hot ? RGB(0, 0, 0) : T_MID;
    uint16_t ac = dim ? T_DIM : hot ? RGB(0, 0, 0) : BK_COL[i & 3u];
    int32_t r;
    cv_rect(1, y0, AM_CARD_W - 2, 40, bg);
    for (r = 0; r < 7; r++) {                           /* the arrow: 7 px tall, 4 wide */
        int32_t w = 4 - (r < 3 ? 3 - r : r - 3);
        cv_rect(cw ? 5 : 9 - w, y0 + 5 + r, w, 1, ac);
    }
    cv_text_in(6, y0 + 8 - AF_S_CAP_H / 2 - AF_S_CAP_Y, AM_CARD_W - 6, &AF_S, l, lc, bg);
    cv_text_in(0, y0 + 25 - AF_M_CAP_H / 2 - AF_M_CAP_Y, AM_CARD_W, &AF_M, v, tc, bg);
}
/* learn: LEARN, CC and the number large in a red frame on the header's black (a knob card, a fader card) */
static void am_draw_learn_box(int32_t w, int32_t h, const char *label, const char *val)
{
    cv_rect(0, 0, w, h, UX_HEAD);
    cv_text_in(0, h / 2 - 35 - AF_S_CAP_Y, w, &AF_S, label, UX_NAME, UX_HEAD);
    cv_text_in(0, h / 2 - 18 - AF_S_CAP_Y, w, &AF_S, "CC", RGB(250, 250, 250), UX_HEAD);
    cv_text_in(0, h / 2 + 2 - AF_L_CAP_Y, w, &AF_L, val, RGB(250, 250, 250), UX_HEAD);
    cv_frame(0, 0, w, h, UX_BANDLN);
    cv_frame(1, 1, w - 2, h - 2, UX_BANDLN);
}
static void am_draw_card(uint32_t i, const am_card_t *c)
{
    cv_begin(AM_CARD_W, AM_CARD_H, T_BG);
    if (c->learn) {
        am_draw_learn_box(AM_CARD_W, AM_CARD_H, c->label, c->val);
    } else if (c->kind == AM_CK_FIELD) {
        am_draw_edit_box(AM_CARD_W, AM_CARD_H, c->label, c->val, c->ratio, c->hot | (c->dim ? 4u : 0u));
    } else if (c->kind == AM_CK_FX) {                  /* an FX slot: K3 (W), SNAP / SCRL, UP DN / L R; "-": empty */
        uint16_t bg = c->hot && !c->dim ? BK_COL[i & 3u] : T_SURF;
        uint16_t tc = c->dim ? T_DIM : c->hot ? RGB(0, 0, 0) : RGB(250, 250, 250);
        uint16_t lc = c->dim ? T_DIM : c->hot ? RGB(0, 0, 0) : T_MID;
        cv_rect(0, 0, AM_CARD_W, AM_CARD_H, bg);
        cv_text(5, 6 - AF_S_CAP_Y, &AF_S, c->label, lc);
        if (c->aux[0]) {                                /* the W badge: WINDOW */
            cv_rect(AM_CARD_W - 17, 3, 13, 13, c->hot ? RGB(0, 0, 0) : UX_NAME);
            cv_text(AM_CARD_W - 17 + (13 - text_w(&AF_S, "W")) / 2, 3 + CAP_IN(S, 13), &AF_S, "W",
                    c->hot ? UX_NAME : RGB(0, 0, 0));
        }
        if (c->title[0]) {                              /* a title: lines of 5 (am_tt_wrap); 1-2 lines M, 3 lines S;
                                                         * the behaviour small under it */
            char ln[3][6];
            uint32_t n = am_tt_wrap(c->title, ln), k;
            uint32_t sp = 0;
            for (k = 0; c->title[k]; k++)
                sp |= c->title[k] == ' ';
            if (n >= 2u && k <= 8u && !sp &&
                text_w(&AF_S, c->title) <= AM_CARD_W - 4) {   /* (one word, 8 at most: one line, not cut at 5) */
                str_cpy(ln[0], "", sizeof ln[0]);
                n = 1;
            }
            const aafont_t *f = n <= 2u ? &AF_M : &AF_S;
            int32_t top = n == 1u ? 33 : n == 2u ? 24 : 22, gap = n <= 2u ? 18 : 14;
            uint16_t col = c->hot && !c->dim ? RGB(0, 0, 0) : c->dim ? T_MID : c->tcol ? c->tcol : BK_COL[i & 3u];
            for (k = 0; k < n; k++) {
                const char *t = ln[0][0] || n > 1u ? ln[k] : c->title;
                const aafont_t *g = text_w(f, t) <= AM_CARD_W - 4 ? f : &AF_S;   /* (a wide line: S) */
                int32_t cy = g == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y;
                cv_text_in(0, top + gap * (int32_t)k - cy, AM_CARD_W, g, t, col, bg);
            }
            cv_text_in(0, 69 - AF_S_CAP_Y, AM_CARD_W, &AF_S, c->val, tc, bg);
        } else {
            const aafont_t *g = text_w(&AF_M, c->val) <= AM_CARD_W - 4 ? &AF_M : &AF_S;   /* (a wide value: S) */
            cv_text_in(0, 30 - (g == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y), AM_CARD_W, g, c->val,
                       c->dim ? T_DIM : c->hot ? RGB(0, 0, 0) : UX_NAME, bg);
            if (c->unit[0])
                cv_text_in(0, 56 - AF_S_CAP_Y, AM_CARD_W, &AF_S, c->unit, tc, bg);
        }
        cv_frame(0, 0, AM_CARD_W, AM_CARD_H, T_LINE);
    } else if (c->kind == AM_CK_CW) {                  /* SMB's order: Clockwise over Counter-CW */
        cv_rect(0, 0, AM_CARD_W, AM_CARD_H, T_SURF);
        am_draw_cw_half(1, i, c->label, c->val, 1, c->hot == 1u, c->dim);
        cv_rect(1, 41, AM_CARD_W - 2, 1, T_LINE);
        am_draw_cw_half(43, i, c->aux, c->unit, 0, c->hot == 2u, c->dim);
        cv_frame(0, 0, AM_CARD_W, AM_CARD_H, T_LINE);
    } else {
        cv_rect(0, 0, AM_CARD_W, AM_CARD_H, T_SURF);
        bk_endless = (uint8_t)(c->kind == AM_CK_ENDLESS);
        bk_cc = c->cc;
        if (c->label[0] || c->val[0])
            draw_knob_banner(i, c->label, c->val, c->unit, c->dim ? T_DIM : T_TEXT, c->ratio);
        bk_endless = 0;
        bk_cc = 0;
        cv_frame(0, 0, AM_CARD_W, AM_CARD_H, T_LINE);
    }
    if (c->frame)
        am_draw_sel_frame(AM_CARD_W, AM_CARD_H);
    cv_blit((uint32_t)AM_CARD_X(i & 3u), (uint32_t)AM_CARD_Y(i >> 2));
}
static void am_draw_cards(int all)
{
    am_card_t now[AM_NCARD];
    uint32_t i;
    am_pers_cards(now);
    for (i = 0; i < AM_NCARD; i++) {
        if (!all && ((am_shown_ok >> i) & 1u) && am_card_same(&now[i], &am_shown[i]))
            continue;
        am_draw_card(i, &now[i]);
        am_shown[i] = now[i];
        am_shown_ok |= (uint8_t)(1u << i);
    }
}

/* ---- shared UI state (Phase 1): fill a versioned snapshot of the knob grid ---- */
void am_ui_state_get(am_ui_state_t *out)
{
    if (!out)
        return;
    out->version = AM_UI_STATE_VERSION;
    out->ncards = AM_NCARD;
    am_pers_cards(out->cards);
}

/* ---- the fader page: 4 vertical faders, each in its knob colour (K1 red, K2 orange, K3 green, K4 blue). The fill
 * is the value last sent in this bank; the cap is where the fader stands. Not taken over yet (soft takeover): the
 * cap grey and a yellow marker at the value to reach. ---- */
#define AM_FT_Y0 46                                     /* the track: y 46 .. 146 in the card */
#define AM_FT_H 100
static int32_t am_fy(uint32_t v) { return AM_FT_Y0 + AM_FT_H - (int32_t)(v > 127u ? 127u : v) * AM_FT_H / 127; }
static void am_fader_show(uint32_t i, am_fshow_t *s)
{
    uint32_t k;
    memset(s, 0, sizeof *s);
    s->bank = am.fbank;
    s->cc = am.fcc[am.fbank][i];
    s->sel = (uint8_t)(am.nsel == i || amm.hsel_ctl == 33u + am.fbank * 4u + i);   /* (or the editor's) */
    for (k = 0; k < AM_NAME_N && am.fname[am.fbank][i][k]; k++)
        s->title[k] = am.fname[am.fbank][i][k];
    s->fv = am.fv[am.fbank][i];
    s->phys = am.fphys[i];
    s->pick = (uint8_t)((am.fpick >> i) & 1u);
    s->learn = (uint8_t)(am.learn && ((am.learn_f >> i) & 1u));
    s->dim = (uint8_t)(am.learn && !s->learn);
    s->ok = 1;
}
static void am_draw_fader(uint32_t i, const am_fshow_t *s)
{
    const int32_t w = AM_CARD_W, h = AM_BODY_H, cx = w / 2;
    uint16_t col = s->dim ? T_DIM : BK_COL[i & 3u];
    char b[12];
    uint32_t fill = s->fv != 0xFFu ? s->fv : s->phys != 0xFFu ? s->phys : 0u;
    cv_begin((uint32_t)w, (uint32_t)h, T_BG);
    if (s->edit) {                                      /* the title editor */
        str_cpy(b, "TITLE F1", sizeof b);
        b[7] = (char)('1' + i);
        am_draw_edit_box(w, h, b, s->title, s->cur, 1u | s->blink);
        cv_blit((uint32_t)AM_CARD_X(i), AM_HEAD_H);
        return;
    }
    if (s->learn) {
        fmt_int(b, s->cc);
        am_draw_learn_box(w, h, "LEARN", b);
        cv_blit((uint32_t)AM_CARD_X(i), AM_HEAD_H);
        return;
    }
    cv_rect(0, 0, w, h, T_SURF);
    b[0] = (char)('A' + s->bank);
    b[1] = ' ';
    b[2] = 'F';
    b[3] = (char)('1' + i);
    b[4] = 0;
    if (s->title[0]) {                                  /* a title: "A CC52" small on top, the title under it */
        b[2] = 'C';
        b[3] = 'C';
        fmt_int(b + 4, s->cc);
    }
    cv_text_in(0, 4 - AF_S_CAP_Y, w, &AF_S, b, s->dim ? T_DIM : T_MID, T_SURF);
    if (!s->title[0]) {
        b[0] = 'C';
        b[1] = 'C';
        fmt_int(b + 2, s->cc);
    }
    {
        const char *t = s->title[0] ? s->title : b;
        const aafont_t *f = text_w(&AF_M, t) <= w - 4 ? &AF_M : &AF_S;
        cv_text_in(0, (f == &AF_M ? 22 - AF_M_CAP_Y : 23 - AF_S_CAP_Y), w, f, t, s->dim ? T_DIM : RGB(250, 250, 250),
                   T_SURF);
    }
    cv_rect(cx - 5, AM_FT_Y0, 10, AM_FT_H + 1, RGB(0, 0, 0));                   /* the track */
    cv_rect(cx - 5, am_fy(fill), 10, AM_FT_Y0 + AM_FT_H + 1 - am_fy(fill), col);   /* the value sent */
    if (!s->pick && s->fv != 0xFFu) {                   /* soft takeover: the target */
        cv_rect(cx - 16, am_fy(s->fv) - 1, 7, 3, UX_NAME);
        cv_rect(cx + 10, am_fy(s->fv) - 1, 7, 3, UX_NAME);
    }
    if (s->phys != 0xFFu) {                             /* the cap: where the fader stands */
        int32_t y = am_fy(s->phys);
        cv_rect(cx - 13, y - 4, 27, 9, s->pick ? RGB(235, 235, 235) : RGB(110, 110, 110));
        cv_rect(cx - 13, y, 27, 1, RGB(30, 30, 30));
    }
    if (s->fv != 0xFFu)
        fmt_int(b, s->fv);
    else
        str_cpy(b, "--", sizeof b);
    cv_text_in(0, AM_FT_Y0 + AM_FT_H + 10 - AF_M_CAP_Y, w, &AF_M, b, s->dim ? T_DIM : RGB(250, 250, 250), T_SURF);
    cv_frame(0, 0, w, h, T_LINE);
    if (s->sel)
        am_draw_sel_frame(w, h);
    cv_blit((uint32_t)AM_CARD_X(i), AM_HEAD_H);
}
static void am_draw_faders(int all)
{
    uint32_t i;
    am_fshow_t s;
    for (i = 0; i < 4u; i++) {
        am_fader_show(i, &s);
        if (!all && am_fshown[i].ok && !memcmp(&s, &am_fshown[i], sizeof s))
            continue;
        am_draw_fader(i, &s);
        am_fshown[i] = s;
    }
}

/* ---- the global page (MIDI CTRL): 7 rows of 24 px; per knob bank its MODE (the bank's colour), under it FORMAT,
 * STEP or CW/CCW EDIT indented; the row picked on the card grey with a red mark, its value yellow; a scroll bar
 * when the rows are more than 7 ---- */
/* the curve view (KEY / PAD CURVE + SEQ REC): the curve big, its 4 points (CUSTOM: K1-K4), the last velocity as a dot */
static void am_draw_curve(void)
{
    const uint8_t *vc = am.kb.vc[am.gcurve == 2u];
    uint8_t y4[4];
    char l[32], v[12];
    int32_t px, i;
    const int32_t gx = 26, gw = 204, gy = 6, gh = 110;   /* the plot in the 240 x 124 canvas */
    cv_begin(240, 24, T_BG);
    str_cpy(l, am.gcurve == 2u ? "PAD CURVE  " : "KEY CURVE  ", sizeof l);
    str_cpy(l + str_len(l), AM_VC_NAME[vc[0] % AM_VC_N], sizeof l - str_len(l));
    if (vc[0] == AM_VC_FIXED) {
        str_cpy(l + str_len(l), " ", sizeof l - str_len(l));
        fmt_int(v, vc[1]);
        str_cpy(l + str_len(l), v, sizeof l - str_len(l));
    }
    cv_text(8, CAP_IN(M, 24), &AF_M, l, UX_NAME);
    cv_rect(0, 23, 240, 1, T_LINE);
    cv_blit(0, AM_HEAD_H);
    cv_begin(240, 124, T_BG);
    cv_rect(gx, gy, 1, gh, T_LINE);                     /* the axes, the diagonal (LINEAR) dotted */
    cv_rect(gx, gy + gh, gw, 1, T_LINE);
    for (px = 0; px < gw; px += 6)
        cv_rect(gx + px, gy + gh - 1 - px * (gh - 1) / (gw - 1), 2, 1, T_LINE);
    cv_text(4, gy + 2 - AF_S_CAP_Y, &AF_S, "127", T_MID);
    cv_text(10, gy + gh - 8 - AF_S_CAP_Y, &AF_S, "1", T_MID);
    for (px = 0; px < gw; px++) {                       /* the curve */
        uint32_t in = 1u + (uint32_t)px * 126u / (uint32_t)(gw - 1), out = am_vc_eval(vc, in);
        cv_rect(gx + px, gy + gh - 1 - (int32_t)(out - 1u) * (gh - 1) / 126, 2, 3, UX_NAME);
    }
    if (vc[0] != AM_VC_FIXED && vc[0] != AM_VC_LINEAR) {   /* the 4 points */
        am_vc_points(vc, y4);
        for (i = 0; i < 4; i++) {
            int32_t x = gx + i * 42 * (gw - 1) / 126, y = gy + gh - 1 - (int32_t)(y4[i] - 1u) * (gh - 1) / 126;
            cv_rect(x - 3, y - 3, 7, 7, RGB(250, 250, 250));
            cv_rect(x - 2, y - 2, 5, 5, BK_COL[i]);
        }
    }
    if (am.vhits && am.vsrc == (am.gcurve == 2u)) {     /* the last velocity: in -> out */
        int32_t x = gx + (int32_t)(am.vin - 1u) * (gw - 1) / 126, y = gy + gh - 1 - (int32_t)(am.vout - 1u) * (gh - 1) / 126;
        cv_rect(x - 4, y - 4, 9, 9, RGB(40, 230, 80));
    }
    cv_blit(0, AM_HEAD_H + 24);
    cv_begin(240, AM_STRIP_Y - AM_HEAD_H - 24 - 124, T_BG);
    if (am.vhits && am.vsrc == (am.gcurve == 2u)) {
        str_cpy(l, "IN ", sizeof l);
        fmt_int(v, am.vin);
        str_cpy(l + str_len(l), v, sizeof l - str_len(l));
        str_cpy(l + str_len(l), "  OUT ", sizeof l - str_len(l));
        fmt_int(v, am.vout);
        str_cpy(l + str_len(l), v, sizeof l - str_len(l));
        cv_text(8, CAP_IN(S, AM_STRIP_Y - AM_HEAD_H - 24 - 124), &AF_S, l, RGB(250, 250, 250));
    } else {
        cv_text(8, CAP_IN(S, AM_STRIP_Y - AM_HEAD_H - 24 - 124), &AF_S,
                am.gcurve == 2u ? "HIT A PAD: ITS VELOCITY SHOWN" : "PLAY A KEY: ITS VELOCITY SHOWN", T_MID);
    }
    cv_blit(0, AM_HEAD_H + 24 + 124);
}
static void am_draw_global(void)
{
    uint8_t r[AM_GROWS_MAX];
    uint32_t n = am_grows(r), j;
    char l[20], v[20];
    if (am.gcurve) {
        am_draw_curve();
        return;
    }
    for (j = 0; j < AM_GROWS_SHOWN; j++) {
        uint32_t k = am.gtop + j;
        cv_begin(240, 24, T_BG);
        if (k < n) {
            uint32_t kind = r[k] >> 2, b = r[k] & 3u, sel = k == am.grow;
            uint16_t bg = sel ? T_SURF : T_BG;
            cv_rect(0, 0, 240, 24, bg);
            if (sel)
                cv_rect(0, 0, 3, 24, UX_BANDLN);
            am_grow_text(r[k], l, v, sizeof l);
            if (kind == AM_GR_MODE) {
                cv_rect(8, 8, 8, 8, BK_COL[b]);
                cv_text(22, CAP_IN(M, 24), &AF_M, l, RGB(250, 250, 250));
            } else if (kind > AM_GR_STEP) {             /* the Mouse Mode rows */
                cv_text(22, CAP_IN(M, 24), &AF_M, l, RGB(250, 250, 250));
            } else {
                cv_text(34, CAP_IN(M, 24), &AF_M, l, T_MID);
            }
            cv_text(240 - 12 - text_w(&AF_M, v), CAP_IN(M, 24), &AF_M, v, sel ? UX_NAME : RGB(250, 250, 250));
            cv_rect(0, 23, 240, 1, T_LINE);
        }
        if (n > AM_GROWS_SHOWN) {                       /* the scroll bar */
            uint32_t y0 = 168u * am.gtop / n, y1 = 168u * (am.gtop + AM_GROWS_SHOWN) / n, y = 24u * j, t;
            for (t = 0; t < 24u; t++)
                cv_rect(236, (int32_t)t, 2, 1, y + t >= y0 && y + t < y1 ? T_MID : T_LINE);
        }
        cv_blit(0, AM_HEAD_H + 24u * j);
    }
}

/* DAW MODE (stage 2n): the Mackie Control / HUI surface.
 *   the top line: the link, the page, the timecode (page NAV: BEATS / SMPTE, what the ruler counts)
 *   pages 1 and 2: the 8 tracks in 2 rows of 4: the DAW's scribble strip rows 0 and 1 (HUI: its 4 characters), the
 *     V-Pot ring (GROUP A / B: 4 strips with the fader, MUTE / SOLO / REC, the meter); the selected track framed
 *   page NAV: the position in segment digits across the screen, the timeline (the playhead fixed in the middle, the
 *   ruler moving under it, the jog's arrow on it), the SCRUB ZOOM CYCLE lights, the knobs' names in 2 rows of 4
 *   the strip (am_draw_strip): the transport card */
static const uint8_t AM_MK_PADC[AM_MKS_N][3] = {{255, 0, 0}, {255, 220, 0}, {255, 110, 0}, {40, 120, 255},
                                                 {40, 230, 80}};
/* the V-Pot ring r as a bar, in steps 0..10: its bright part a..b, its line *l (-1: none). 0: nothing lit */
static int am_mk_vbar(uint32_t r, int32_t *a, int32_t *b, int32_t *l)
{
    int32_t pos = (int32_t)(r & 15u), m = (int32_t)(r >> 4) & 3;
    *a = *b = *l = -1;
    if (pos > 11 || (!pos && m != 2))
        return 0;
    if (m == 3) {                                       /* spread: both ways from the middle */
        pos = pos > 6 ? 6 : pos;
        *a = 6 - pos;
        *b = 4 + pos;
        return 1;
    }
    *l = pos ? pos - 1 : 0;
    if (m == 0)                                         /* a dot: the line alone */
        *a = *b = *l;
    else if (m == 1) {                                  /* pan, boost / cut: from the middle */
        *a = *l < 5 ? *l : 5;
        *b = *l < 5 ? 5 : *l;
    } else {                                            /* a level: from the left */
        *a = 0;
        *b = *l;
    }
    return 1;
}
static void am_mk_pos_text(char *t, uint32_t n)         /* the position the DAW shows */
{
    if (am_mk.proto == AM_MK_HUI)
        str_cpy(t, am_mk.htime, n);
    else
        am_mk_timecode(t);
    if (!t[0])
        str_cpy(t, "--", n);
}
/* the position as a number for the ruler: the groups of digits in the timecode; BEATS (the MCU BEATS LED, or HUI, or
 * no SMPTE LED): bar.beat.sub(16th) -> beats x 16 (4/4 assumed); SMPTE: h:m:s:f -> seconds x 16 (30 fps assumed).
 * 0: no position */
static int32_t am_mk_pos16(int *smpte)
{
    char t[32];
    int32_t g[4] = {0, 0, 0, 0}, ng = 0, k;
    int dig = 0;
    am_mk_pos_text(t, sizeof t);
    *smpte = am_mk.proto == AM_MK_MCU && am_mk_led_note(0x71) && !am_mk_led_note(0x72);
    for (k = 0; t[k] && ng < 4; k++) {
        if (t[k] >= '0' && t[k] <= '9') {
            g[ng] = g[ng] * 10 + (t[k] - '0');
            dig = 1;
        } else if (dig && (t[k] == ':' || t[k] == '.' || t[k] == '|' || t[k] == ' ')) {
            ng++;
            dig = 0;
        }
    }
    if (dig)
        ng++;
    if (!ng)
        return 0;
    if (*smpte)
        return ng >= 3 ? ((g[0] * 3600 + g[1] * 60 + g[2]) * 16 + (ng >= 4 ? g[3] * 16 / 30 : 0)) : g[0] * 16;
    return ((g[0] > 0 ? g[0] - 1 : 0) * 4 + (ng >= 2 && g[1] > 0 ? g[1] - 1 : 0)) * 16 +
           (ng >= 3 && g[2] > 0 ? (g[2] - 1) * 4 : 0) + 16;
}
static void am_mk_chip(int32_t x, int32_t y, const char *l, int on)   /* a state light, 78 x 22 */
{
    uint16_t bg = on ? UX_NAME : RGB(44, 46, 48);
    cv_rrect(x, y, 78, 22, -5, bg, T_BG);
    cv_text_in(x, y + CAP_IN(M, 22), 78, &AF_M, l, on ? RGB(0, 0, 0) : T_MID, bg);
}
/* the position across the screen, drawn as segment digits 34 high: wider than any font here; the groups' marks between
 * them, a blank keeps its place. Not a number: AF_L */
#define AM_MKD_H 34
static void am_mk_digits(int32_t y, const char *s, uint16_t c)
{
    static const uint8_t G[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   /* bits a b c d e f g */
    int32_t nd = 0, ns = 0, w, x, h2 = AM_MKD_H / 2;
    const char *p;
    while (*s == ' ')
        s++;
    for (p = s; *p; p++) {
        if (*p == ':' || *p == '.')
            ns++;
        else if ((*p >= '0' && *p <= '9') || *p == ' ')
            nd++;
        else
            break;
    }
    if (*p || *s < '0' || *s > '9') {
        cv_text_in(0, y + (AM_MKD_H - AF_L_CAP_H) / 2 - AF_L_CAP_Y, 240, &AF_L, *p ? s : "--", c, T_BG);
        return;
    }
    w = (232 - ns * 8) / nd - 4;                        /* (a digit's width, 4 between them, 8 a mark) */
    w = w > 22 ? 22 : w < 6 ? 6 : w;
    x = (240 - (nd * (w + 4) + ns * 8 - 4)) / 2;
    for (p = s; *p; p++) {
        uint32_t g = *p >= '0' && *p <= '9' ? G[*p - '0'] : 0u;
        if (*p == ':' || *p == '.') {
            if (*p == ':')
                cv_rect(x, y + 9, 4, 4, c);
            cv_rect(x, y + (*p == ':' ? AM_MKD_H - 13 : AM_MKD_H - 4), 4, 4, c);
            x += 8;
            continue;
        }
        if (g & 0x01u)
            cv_rect(x, y, w, 4, c);
        if (g & 0x02u)
            cv_rect(x + w - 4, y, 4, h2 + 2, c);
        if (g & 0x04u)
            cv_rect(x + w - 4, y + h2 - 2, 4, h2 + 2, c);
        if (g & 0x08u)
            cv_rect(x, y + AM_MKD_H - 4, w, 4, c);
        if (g & 0x10u)
            cv_rect(x, y + h2 - 2, 4, h2 + 2, c);
        if (g & 0x20u)
            cv_rect(x, y, 4, h2 + 2, c);
        if (g & 0x40u)
            cv_rect(x, y + h2 - 2, w, 4, c);
        x += w + 4;
    }
}
static void am_mk_timeline(void)                        /* page NAV: the 240 x 112 canvas */
{
    char t[32], n[12];
    int smpte;
    int32_t p16 = am_mk_pos16(&smpte), u, x, y0 = 46, step = 20, k;
    uint16_t jc = RGB(255, 140, 0);
    am_mk_pos_text(t, sizeof t);
    am_mk_digits(4, t, UX_NAME);
    cv_rect(0, y0, 240, 36, T_SURF);
    if (p16) {
        int32_t first = (p16 - 120 * 16 / step) / 16 - 1, last = (p16 + 120 * 16 / step) / 16 + 1;
        for (u = first < 0 ? 0 : first; u <= last; u++) {   /* beats (or seconds) */
            x = 120 + (u * 16 - p16) * step / 16;
            if (x < 0 || x > 239)
                continue;
            if (smpte ? u % 5 == 0 : u % 4 == 0) {      /* a bar (5 s): a long line, its number */
                cv_rect(x, y0, 1, 36, RGB(200, 200, 200));
                if (smpte) {
                    fmt_int(n, u / 60);
                    str_cpy(n + str_len(n), u % 60 < 10 ? ":0" : ":", sizeof n - str_len(n));
                    fmt_int(n + str_len(n), u % 60);
                } else {
                    fmt_int(n, u / 4 + 1);
                }
                cv_text(x + 4, y0 + 3 - AF_M_CAP_Y, &AF_M, n, RGB(250, 250, 250));
            } else {
                cv_rect(x, y0 + 26, 1, 10, T_MID);
            }
        }
    } else {
        cv_text_in(0, y0 + 13 - AF_S_CAP_Y, 240, &AF_S, "NO POSITION FROM THE DAW YET", T_MID, T_SURF);
    }
    cv_rect(119, y0 - 4, 3, 42, RGB(255, 40, 40));       /* the playhead */
    for (k = 0; k < 4; k++)
        cv_rect(116 + k, y0 - 4 + k, 9 - 2 * k, 1, RGB(255, 40, 40));
    if (am.mkjog_ms && am.mkjog) {                      /* the jog: direction and speed */
        int32_t len = 8 + (am.mkjog < 0 ? -am.mkjog : am.mkjog) * 6, d = am.mkjog < 0 ? -1 : 1;
        len = len > 100 ? 100 : len;
        cv_rect(d > 0 ? 122 : 118 - len, y0 + 19, len, 6, jc);
        for (k = 0; k < 8; k++)
            cv_rect(d > 0 ? 122 + len + k : 118 - len - k, y0 + 14 + k, 1, 16 - 2 * k, jc);
    }
    am_mk_chip(1, 88, "SCRUB", am_mk_led_fn(AM_MKF_SCRUB));
    am_mk_chip(81, 88, "ZOOM", am_mk_led_fn(AM_MKF_ZOOM));
    am_mk_chip(161, 88, "CYCLE", am_mk_led_fn(AM_MKF_CYCLE));
}
static void am_mx_pan(int32_t cx, int32_t cy, int32_t v, int ok);
/* GROUP A / B: a channel strip for track i of the group, as ABLETON PUSH's mixer: the scribble rows 0 and 1 (HUI: its 4
 * characters, the track number), the V-Pot's ring as a pan knob, M S R, the fader (the white arrow: the DAW's position)
 * on the meter; the SMK's fader waiting for it: a grey arrow where it stands. MCU tells no dB: the marks are eighths */
#define AM_MKS_H 146
#define AM_MKS_Y0 40                                    /* the meter: its top, its height */
#define AM_MKS_MH 101
static void am_mk_arrow(int32_t x, uint32_t v14, uint16_t c)   /* its tip at x */
{
    int32_t k, y = AM_MKS_Y0 + AM_MKS_MH - 1 - (int32_t)(v14 * (AM_MKS_MH - 1u) / 16383u);
    for (k = 0; k < 8; k++)
        cv_rect(x - k, y - k * 3 / 4, 1, 2 * (k * 3 / 4) + 1, c);
}
/* strip s's scribble rows 0 and 1 (HUI: its 4 characters, the track number) in a dark box h high at the top of a card */
static void am_mk_rows(int32_t x, uint32_t s, int32_t h)
{
    uint16_t box = RGB(4, 6, 5);
    uint32_t k;
    char r[2][8];
    if (am_mk.proto == AM_MK_HUI) {
        memcpy(r[0], am_mk.hdisp[s], 4);
        r[0][4] = 0;
        fmt_int(r[1], (int32_t)s + 1);
    } else {
        memcpy(r[0], &am_mk.lcd[s * 7u], 7);
        memcpy(r[1], &am_mk.lcd[56u + s * 7u], 7);
        r[0][7] = r[1][7] = 0;
    }
    cv_rrect(x + 2, 2, AM_CARD_W - 4, h, -5, box, T_SURF);
    for (k = 0; k < 2u; k++) {                          /* (the blanks around it off: centred, the larger face if it fits) */
        uint16_t c = k ? RGB(250, 250, 250) : UX_NAME;
        int32_t y = 2 + (h - 27) / 2 + (int32_t)k * 16;
        char *p = r[k];
        uint32_t n;
        while (*p == ' ')
            p++;
        for (n = str_len(p); n && p[n - 1u] == ' '; n--)
            p[n - 1u] = 0;
        if (text_w(&AF_M, p) <= AM_CARD_W - 5)
            cv_text_in(x + 2, y - AF_M_CAP_Y, AM_CARD_W - 4, &AF_M, p, c, box);
        else
            cv_text_in(x + 2, y + 1 - AF_S_CAP_Y, AM_CARD_W - 4, &AF_S, p, c, box);
    }
}
/* a strip's meter: green, yellow from 70 %, red from 90 %; the clip mark over it (MCU). At bx, y0 + AM_MKS_Y0 - 2 its top (the clip mark), 8 x AM_MKS_MH + 2; what was drawn in am_mkm_drawn */
static uint32_t am_mkm_drawn[5], am_mkm_bars;           /* (the tests: meters drawn alone) */
static uint32_t am_mk_meter_key(uint32_t s, uint32_t h)  /* what a meter h high shows: lit | clip << 16 */
{
    return am_mk_vu_shown(s) * h / 1000u | (uint32_t)(am_mk.proto == AM_MK_MCU && ((am_mk.over >> s) & 1u)) << 16;
}
static void am_mk_meter(int32_t bx, int32_t y0, uint32_t s, uint32_t slot)
{
    uint32_t key = am_mk_meter_key(s, AM_MKS_MH);
    int32_t lit = (int32_t)(key & 255u);
    int32_t g = AM_MKS_MH * 7 / 10, yl = AM_MKS_MH * 9 / 10, b = y0 + AM_MKS_Y0 + AM_MKS_MH;
    cv_rect(bx, y0 + AM_MKS_Y0, 8, AM_MKS_MH, RGB(20, 22, 21));
    if (lit > 0)
        cv_rect(bx, b - (lit < g ? lit : g), 8, lit < g ? lit : g, RGB(40, 230, 80));
    if (lit > g)
        cv_rect(bx, b - (lit < yl ? lit : yl), 8, (lit < yl ? lit : yl) - g, UX_NAME);
    if (lit > yl)
        cv_rect(bx, b - lit, 8, lit - yl, RGB(255, 40, 40));
    if (key >> 16)
        cv_rect(bx, y0 + AM_MKS_Y0 - 2, 8, 2, RGB(255, 40, 40));
    am_mkm_drawn[slot % 5u] = key;
}
static void am_draw_mk_strip(uint32_t i)
{
    static const uint8_t K[3] = {AM_MKS_MUTE, AM_MKS_SOLO, AM_MKS_REC};
    static const char *const L[3] = {"M", "S", "R"};
    uint32_t s = am.mkpage * 4u + i, k, pos = am_mk.ring[s] & 15u, ph = am.fphys[i];
    int32_t x = AM_CARD_X(i) - (int32_t)i * 60, y, bx = x + 37;
    cv_begin(60, AM_MKS_H, T_BG);
    cv_rect(x, 0, AM_CARD_W, AM_MKS_H, T_SURF);
    am_mk_rows(x, s, 34);
    am_mx_pan(x + 12, 49, pos ? (int32_t)((pos > 11u ? 11u : pos) - 1u) * 127 / 10 : 64, pos != 0);
    for (k = 0; k < 3u; k++) {
        const uint8_t *c = AM_MK_PADC[K[k]];
        int on = am_mk_led_strip(K[k], s);
        uint16_t bg = on ? RGB(c[0], c[1], c[2]) : RGB(44, 46, 48);
        y = 63 + (int32_t)k * 27;
        cv_rrect(x + 3, y, 19, 25, -4, bg, T_SURF);
        cv_text_in(x + 3, y + CAP_IN(S, 25), 19, &AF_S, L[k], on ? RGB(0, 0, 0) : RGB(190, 190, 190), bg);
    }
    am_mk_meter(bx, 0, s, i);
    for (k = 0; k <= 8u; k++)
        cv_rect(bx + 10, AM_MKS_Y0 + (int32_t)k * (AM_MKS_MH - 1) / 8, k & 1u ? 3 : 6, 1, T_MID);
    if (ph <= 127u && !am_mk_taken(i, s, ph, ph))
        am_mk_arrow(bx - 2, ph * 16383u / 127u, RGB(100, 100, 104));
    am_mk_arrow(bx - 2, am_mk.fader[s], (am_mk.touched >> s) & 1u ? UX_AMBER : RGB(250, 250, 250));
    cv_frame(x, 0, AM_CARD_W, AM_MKS_H, am_mk_led_strip(AM_MKS_SEL, s) ? RGB(250, 250, 250) : T_LINE);
    cv_blit(i * 60u, AM_HEAD_H + 24u);
}
/* page V-POTS: a card for each V-Pot (K1-K8): the scribble rows, its ring as a bar that follows the DAW's ring mode (the
 * line where it stands; pan and boost / cut filled from the middle, a level from the left, a spread both ways), a word on
 * it (the value itself: row 1), the selected track framed in white, the bar amber while its pad (1-8, V-POT SELECT) is
 * held; under them the assignment buttons, pads 9-16 in their order and colours, lit by the DAW */
#define AM_MKV_H 61                                     /* a row of cards, the gap under it included */
static const char *am_mk_vbar_word(uint32_t s)
{
    uint32_t r = am_mk.ring[s], pos = r & 15u, m = (r >> 4) & 3u;
    /* PAN: the ring's centre LED (bit 6; SMB: "the reliable pan signal": Studio One mode 0 + centre, Cubase mode 1 +
     * centre), or the PAN assign lit. (Before: PAN unless SEND / EQ / PLUG-IN / INSTRUMENT was lit: a DAW that lights
     * no assign LED, or TRACK / FLIP / GLOBAL, HUI's INPUT / SEND D / E, kept showing <L <C> R>: "stuck in PAN") */
    int pan = (r & 0x40u) || am_mk_led_fn(AM_MKF_A_PAN);
    if (m == 2u)
        return "LEVEL";
    if (!pos || pos > 11u)
        return "";
    if (m == 3u)
        return "WIDTH";
    if (pan)
        return pos < 6u ? "<L" : pos > 6u ? "R>" : "<C>";
    if (m == 1u)
        return pos < 6u ? "-" : pos > 6u ? "+" : "0";
    return "";
}
static void am_draw_mk_vpot(uint32_t s)
{
    int32_t x = AM_CARD_X(s & 3u) - (int32_t)(s & 3u) * 60, bx = x + 5, a, b, l;   /* the bar: 47 x 11, 4 a step */
    uint32_t m = (am_mk.ring[s] >> 4) & 3u;
    uint16_t in = RGB(12, 12, 16);
    cv_begin(60, AM_MKV_H, T_BG);
    cv_rect(x, 0, AM_CARD_W, AM_MKV_H - 2, T_SURF);
    am_mk_rows(x, s, 31);
    cv_rrect(bx - 1, 33, 49, 13, -3, (am.pads_held >> s) & 1u ? UX_AMBER : RGB(70, 72, 76), T_SURF);
    cv_rrect(bx, 34, 47, 11, -2, in, RGB(70, 72, 76));
    if (m != 2u)                                        /* the middle */
        cv_rect(bx + 23, 35, 1, 9, RGB(70, 72, 76));
    if (am_mk_vbar(am_mk.ring[s], &a, &b, &l)) {
        if (b > a)
            cv_rect(bx + 2 + a * 4, 36, (b - a) * 4 + 3, 7, RGB(40, 110, 130));
        if (l >= 0)
            cv_rect(bx + 2 + l * 4, 35, 3, 9, RGB(130, 215, 235));
        else if (a == b)
            cv_rect(bx + 2 + a * 4, 35, 3, 9, RGB(130, 215, 235));
        else {                                          /* a spread: a line at either end */
            cv_rect(bx + 2 + a * 4, 35, 3, 9, RGB(130, 215, 235));
            cv_rect(bx + 2 + b * 4, 35, 3, 9, RGB(130, 215, 235));
        }
    }
    cv_text_in(x, 47 - AF_S_CAP_Y, AM_CARD_W, &AF_S, am_mk_vbar_word(s), RGB(230, 230, 210), T_SURF);
    cv_frame(x, 0, AM_CARD_W, AM_MKV_H - 2, am_mk_led_strip(AM_MKS_SEL, s) ? RGB(250, 250, 250) : T_LINE);
    cv_blit((s & 3u) * 60u, AM_HEAD_H + 24u + (s >> 2) * AM_MKV_H);
}
static void am_draw_mk_assign(void)
{
    static const char *const N[4][8] = {{"TRK", "SND", "PAN", "EQ", "PLG", "INS", "FLP", "GLB"},   /* (AM_MKD_*, HUI) */
                                        {"FST", "SND", "PAN", "EQ", "PLG", "LST", "FLP", "EDT"},
                                        {"I/O", "SND", "PAN", "PG<", "PLG", "PG>", "FLP", "RTN"},
                                        {"IN", "S-A", "PAN", "S-B", "S-C", "OUT", "S-D", "S-E"}};
    uint32_t i;
    cv_begin(240, 146u - 2u * AM_MKV_H, T_BG);
    for (i = 0; i < 8u; i++) {
        const uint8_t *c = (const uint8_t *)AM_PAD_RGB[8u + i];
        uint32_t f = AM_MK_ASSIGN_PAD[i];
        int lit = am_mk_led_fn(f) && !(am_mk_blink_fn(f) && ((fm1_ms / 250u) & 1u)), dn = (am.pads_held >> (8u + i)) & 1u;
        uint16_t edge = dn ? RGB(250, 250, 250) : lit ? RGB(c[0], c[1], c[2]) : RGB(c[0] / 2, c[1] / 2, c[2] / 2);
        uint16_t bg = dn || lit ? edge : RGB(c[0] / 6, c[1] / 6, c[2] / 6);
        int dark = dn || c[0] * 3u + c[1] * 6u + c[2] >= 750u;
        int32_t x = 1 + (int32_t)i * 30;
        cv_rrect(x, 1, 28, 20, -4, edge, T_BG);
        if (!dn && !lit)
            cv_rrect(x + 1, 2, 26, 18, -3, bg, edge);
        cv_text_in(x, 1 + CAP_IN(S, 20), 28, &AF_S, N[am_mk.proto == AM_MK_HUI ? 3u : am_mk.prof % 3u][i],
                   (dn || lit) && dark ? RGB(0, 0, 0) : RGB(250, 250, 250), bg);
    }
    cv_blit(0, AM_HEAD_H + 24u + 2u * AM_MKV_H);
}
static void am_mk_tri(int32_t x, int32_t y, int32_t h, int right, uint16_t c);
/* the pads' colours on SELECTED, SHIFT, F-KEYS, VIEWS: the LED and the button on the screen */
static const uint8_t AM_MK_PGC[4][16][3] = {
    {{255, 110, 0}, {255, 220, 0}, {255, 0, 0}, {60, 150, 255}, {40, 230, 80}, {255, 40, 40}, {255, 220, 0}, {255, 130, 0},
     {200, 200, 210}, {200, 200, 210}, {60, 150, 255}, {60, 150, 255}, {230, 230, 230}, {40, 230, 80}, {255, 40, 40}, {255, 200, 0}},
    {{60, 150, 255}, {60, 150, 255}, {60, 150, 255}, {60, 150, 255}, {255, 160, 0}, {255, 160, 0}, {255, 60, 60}, {40, 230, 80},
     {0, 210, 220}, {0, 210, 220}, {200, 200, 210}, {200, 200, 210}, {190, 90, 255}, {190, 90, 255}, {255, 220, 0}, {255, 220, 0}},
    {{255, 200, 0}, {255, 200, 0}, {255, 200, 0}, {255, 200, 0}, {255, 200, 0}, {255, 200, 0}, {255, 200, 0}, {255, 200, 0},
     {60, 150, 255}, {60, 150, 255}, {60, 150, 255}, {60, 150, 255}, {60, 150, 255}, {60, 150, 255}, {60, 150, 255}, {60, 150, 255}},
    {{40, 230, 80}, {40, 230, 80}, {40, 230, 80}, {40, 230, 80}, {40, 230, 80}, {40, 230, 80}, {40, 230, 80}, {40, 230, 80},
     {255, 160, 0}, {255, 60, 60}, {255, 60, 60}, {230, 230, 230}, {255, 200, 0}, {60, 150, 255}, {190, 90, 255}, {190, 90, 255}}};
/* pad p's button: its box (the DAW's LED lights it, white while held, dark where the DAW has none); returns its text colour */
static uint16_t am_mk_pad_box(uint32_t p, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t *bgp)
{
    const uint8_t *c = AM_MK_PGC[(am.mkpage - AM_MKP_SEL) & 3u][p];
    uint32_t k, kind = am_mk_pad_led(am.mkpage, p, &k);
    int dn = (am.pads_held >> p) & 1u, lit = am_mk_pad_lit(am.mkpage, p);
    uint16_t edge, bg;
    if (kind == 1u && !am_mk_has(k)) {
        cv_rrect(x, y, w, h, -4, RGB(28, 30, 31), T_BG);
        *bgp = RGB(28, 30, 31);
        return RGB(80, 82, 84);
    }
    edge = dn ? RGB(250, 250, 250) : lit ? RGB(c[0], c[1], c[2]) : RGB(c[0] / 2, c[1] / 2, c[2] / 2);
    bg = dn || lit ? edge : RGB(c[0] / 6, c[1] / 6, c[2] / 6);
    cv_rrect(x, y, w, h, -4, edge, T_BG);
    if (!dn && !lit)
        cv_rrect(x + 1, y + 1, w - 2, h - 2, -3, bg, edge);
    *bgp = bg;
    return (dn || lit) && (dn || c[0] * 3u + c[1] * 6u + c[2] >= 750u) ? RGB(0, 0, 0) : RGB(250, 250, 250);
}
/* page SELECTED: the selected track large: its scribble rows, its V-Pot; its fader and meter (the widest thing here);
 * MASTER and the sends small (a send's level is known only while it is moved); the 16 pads' buttons */
#define AM_MKF_Y 9                                      /* the faders: their top, the big one's height, the small ones' */
#define AM_MKF_H 86
#define AM_MKF_HS 68
static void am_mk_rail(int32_t cx, int32_t h, int32_t w, uint32_t v14, uint16_t c, uint16_t cap)   /* a fader, w its cap */
{
    int32_t y = AM_MKF_Y + h - 1 - (int32_t)(v14 * (uint32_t)(h - 1) / 16383u), ch = w > 20 ? 7 : 5;
    cv_rect(cx - 1, y, 3, AM_MKF_Y + h - y, c);
    cv_rrect(cx - w / 2, y - ch, w, 2 * ch + 1, -3, cap, RGB(20, 22, 21));
    cv_rect(cx - w / 2 + 2, y, w - 4, 1, RGB(20, 22, 21));
}
/* page SELECTED's meter: 23 segments of 3, 1 apart; the clip mark over them. At x,
 * y0 + AM_MKF_Y - 3 its top, 16 x AM_MKF_H + 5 */
static void am_mk_sel_meter(int32_t x, int32_t y0, uint32_t s)
{
    uint32_t key = am_mk_meter_key(s, 23u), lit = key & 255u, i;
    for (i = 0; i < 23u; i++) {
        uint16_t c = i >= 21u ? RGB(255, 40, 40) : i >= 16u ? UX_NAME : RGB(40, 230, 80);
        uint16_t d = i >= 21u ? RGB(50, 14, 14) : i >= 16u ? RGB(44, 40, 8) : RGB(12, 40, 20);
        cv_rect(x, y0 + AM_MKF_Y + AM_MKF_H - 1 - (int32_t)i * 4, 16, 3, i < lit ? c : d);
    }
    cv_rect(x, y0 + AM_MKF_Y - 3, 16, 3, key >> 16 ? RGB(255, 40, 40) : RGB(20, 22, 21));
    am_mkm_drawn[4] = key;
}
static void am_draw_mk_sel(void)
{
    static const char *const FN[3] = {"MST", "SND1", "SND2"};
    static const uint8_t FC[3][3] = {{240, 240, 240}, {150, 100, 255}, {0, 200, 220}};
    static const char *const PN[3][16] = {
        {"M", "S", "R", "MON", "RD", "WR", "TCH", "LAT", "UN", "RE", "<TR", "TR>", "", "", "", "CYC"},
        {"M", "S", "R", "MON", "RD", "WR", "TCH", "LAT", "UN", "RE", "<TR", "TR>", "", "", "", "CYC"},
        {"M", "S", "R", "MON", "S/A", "C/D", "BRW", "DTL", "UN", "RE", "<TR", "TR>", "", "", "", "LOP"}};
    int sel = am_mk_selected();
    uint32_t s = sel < 0 ? 0u : (uint32_t)sel, i, ph;
    int32_t a, b, l, k;
    uint16_t in = RGB(12, 12, 16), box = RGB(4, 6, 5), dk = RGB(20, 22, 21), ln = RGB(70, 72, 76), bg, fg;
    char r[2][8];
    cv_begin(240, 104, T_BG);
    cv_rect(1, 1, 82, 102, T_SURF);                     /* the names and the V-Pot */
    cv_rrect(4, 4, 76, 50, -6, box, T_SURF);
    if (am_mk.proto == AM_MK_HUI) {
        memcpy(r[0], am_mk.hdisp[s], 4);
        r[0][4] = 0;
        fmt_int(r[1], (int32_t)s + 1);
    } else {
        memcpy(r[0], &am_mk.lcd[s * 7u], 7);
        memcpy(r[1], &am_mk.lcd[56u + s * 7u], 7);
        r[0][7] = r[1][7] = 0;
    }
    if (sel < 0) {
        cv_text_in(4, 14 - AF_S_CAP_Y, 76, &AF_S, "NO TRACK", T_MID, box);
        cv_text_in(4, 34 - AF_S_CAP_Y, 76, &AF_S, "SELECTED", T_MID, box);
    }
    for (i = 0; i < 2u && sel >= 0; i++) {
        char *p = r[i];
        uint32_t n;
        uint16_t c = i ? RGB(250, 250, 250) : UX_NAME;
        while (*p == ' ')
            p++;
        for (n = str_len(p); n && p[n - 1u] == ' '; n--)
            p[n - 1u] = 0;
        if (text_w(&AF_H, p) <= 74)
            cv_text_in(4, 11 + (int32_t)i * 23 - AF_H_CAP_Y, 76, &AF_H, p, c, box);
        else
            cv_text_in(4, 13 + (int32_t)i * 23 - AF_M_CAP_Y, 76, &AF_M, p, c, box);
    }
    cv_rrect(4, 60, 76, 17, -4, ln, T_SURF);
    cv_rrect(5, 61, 74, 15, -3, in, ln);
    if (sel >= 0 && ((am_mk.ring[s] >> 4) & 3u) != 2u)
        cv_rect(42, 62, 1, 13, ln);
    if (sel >= 0 && am_mk_vbar(am_mk.ring[s], &a, &b, &l)) {
        if (b > a)
            cv_rect(7 + a * 67 / 10, 64, b * 67 / 10 - a * 67 / 10 + 3, 9, RGB(40, 110, 130));
        if (l >= 0) {
            cv_rect(7 + l * 67 / 10, 62, 3, 13, RGB(130, 215, 235));
        } else {
            cv_rect(7 + a * 67 / 10, 62, 3, 13, RGB(130, 215, 235));
            cv_rect(7 + b * 67 / 10, 62, 3, 13, RGB(130, 215, 235));
        }
    }
    if (sel >= 0)
        cv_text_in(4, 85 - AF_M_CAP_Y, 76, &AF_M, am_mk_vbar_word(s), RGB(230, 230, 210), T_SURF);
    cv_frame(1, 1, 82, 102, T_LINE);
    cv_rect(85, 1, 70, 102, T_SURF);                    /* its fader and its meter */
    cv_rrect(101, AM_MKF_Y - 3, 8, AM_MKF_H + 6, -3, dk, T_SURF);
    for (k = 0; k <= 8; k++)
        cv_rect(122, AM_MKF_Y + k * (AM_MKF_H - 1) / 8, k & 1 ? 3 : 6, 1, T_MID);
    cv_rect(131, AM_MKF_Y - 3, 20, AM_MKF_H + 6, dk);
    if (sel >= 0) {
        am_mk_sel_meter(133, 0, s);
        ph = am.fphys[0];
        if (ph <= 127u && !am_mk_taken(0, s, ph, ph))   /* (where the SMK's fader waits) */
            cv_rect(89, AM_MKF_Y + AM_MKF_H - 2 - (int32_t)(ph * (AM_MKF_H - 1u) / 127u), 32, 3, RGB(100, 100, 104));
        am_mk_rail(105, AM_MKF_H, 30, am_mk.fader[s], UX_NAME, (am_mk.touched >> s) & 1u ? UX_AMBER : RGB(240, 240, 240));
    }
    cv_frame(85, 1, 70, 102, RGB(250, 250, 250));
    cv_rect(157, 1, 82, 102, T_SURF);                   /* MASTER, SEND 1, SEND 2 */
    for (i = 0; i < 3u; i++) {
        int32_t cx = 157 + 14 + (int32_t)i * 27;
        uint16_t c = RGB(FC[i][0], FC[i][1], FC[i][2]);
        int32_t v = -1;
        cv_rrect(cx - 3, AM_MKF_Y - 3, 7, AM_MKF_HS + 6, -3, dk, T_SURF);
        if (am_mk.proto == AM_MK_HUI) {                 /* (HUI: no master fader, no per-strip send level: n/a) */
            cv_rrect(cx - 12, AM_MKF_Y + AM_MKF_HS / 2 - 8, 25, 15, -3, RGB(28, 30, 31), T_SURF);
            cv_text_in(cx - 12, AM_MKF_Y + AM_MKF_HS / 2 - 8 + CAP_IN(S, 15), 25, &AF_S, "N/A", RGB(110, 112, 116), RGB(28, 30, 31));
            cv_text_in(cx - 14, 89 - AF_S_CAP_Y, 28, &AF_S, i ? (i == 1u ? "S1" : "S2") : FN[0], RGB(80, 82, 84), T_SURF);
            continue;
        }
        if (i == 0u && am_mk.proto == AM_MK_MCU)
            v = am_mk.fader[AM_MK_STRIPS];
        else if (i && am.mksend == i && sel >= 0 && am_mk_vbar(am_mk.ring[s], &a, &b, &l) && l >= 0)
            v = l * 16383 / 10;
        ph = am.fphys[1];
        if (i == 0u && v >= 0 && ph <= 127u && !am_mk_taken(1, AM_MK_STRIPS, ph, ph))
            cv_rect(cx - 10, AM_MKF_Y + AM_MKF_HS - 2 - (int32_t)(ph * (AM_MKF_HS - 1u) / 127u), 21, 3, RGB(100, 100, 104));
        if (v >= 0)
            am_mk_rail(cx, AM_MKF_HS, 18, (uint32_t)v, c, i == 0u && (am_mk.touched >> AM_MK_STRIPS) & 1u ? UX_AMBER
                                                                                             : RGB(220, 220, 220));
        cv_text_in(cx - 14, 89 - AF_S_CAP_Y, 28, &AF_S, i ? (i == 1u ? "S1" : "S2") : FN[0], c, T_SURF);
    }
    cv_frame(157, 1, 82, 102, T_LINE);
    cv_blit(0, AM_HEAD_H + 24u);
    cv_begin(240, 42, T_BG);                            /* the pads, as they lie: 2 rows of 8 */
    for (i = 0; i < 16u; i++) {
        int32_t x = 1 + (int32_t)(i & 7u) * 30, y = (int32_t)(i >> 3) * 21 + 1, cx = x + 14;
        fg = am_mk_pad_box(i, x, y, 28, 19, &bg);
        if (i == 12u)
            cv_rect(cx - 5, y + 5, 10, 10, fg);
        else if (i == 13u)
            am_mk_tri(cx - 3, y + 4, 12, 1, fg);
        else if (i == 14u)
            cv_rrect(cx - 5, y + 5, 10, 10, -5, fg == RGB(250, 250, 250) ? RGB(255, 60, 60) : fg, bg);
        else
            cv_text_in(x, y + CAP_IN(S, 19), 28, &AF_S, PN[am_mk.proto == AM_MK_HUI ? 0u : am_mk.prof % 3u][i], fg, bg);
    }
    cv_blit(0, AM_HEAD_H + 128u);
}
static void am_mk_knob_names(const char *const *n, int lit0)   /* the knobs' names, 2 rows of 4 as on the SMK (240 x 34) */
{
    uint32_t j;
    cv_begin(240, 34, T_BG);
    for (j = 0; j < 8u; j++) {
        int32_t x = (int32_t)(j & 3u) * 60, y = (int32_t)(j >> 2) * 17;
        int lit = (int)j == lit0;
        uint16_t bg = lit ? RGB(255, 140, 0) : T_SURF;
        cv_rect(x + 1, y + 1, 58, 15, bg);
        cv_text_in(x + 1, y + 1 + CAP_IN(M, 15), 58, &AF_M, n[j], lit ? RGB(0, 0, 0) : RGB(250, 250, 250), bg);
    }
    cv_blit(0, AM_HEAD_H + 136u);
}
/* pages SHIFT, F-KEYS, VIEWS: the 16 pads' buttons, 4 rows of 4 with their numbers; the knobs under them */
static void am_mk_num(int32_t x, int32_t y, uint32_t n, uint16_t c)   /* 1..16 in 3 x 5 digits */
{
    static const uint16_t G[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF};
    uint32_t i, d;
    if (n >= 10u) {
        am_mk_num(x, y, n / 10u, c);
        x += 4;
    }
    d = G[n % 10u];
    for (i = 0; i < 15u; i++)
        if ((d >> (14u - i)) & 1u)
            cv_rect(x + (int32_t)(i % 3u), y + (int32_t)(i / 3u), 1, 1, c);
}
static void am_draw_mk_cells(void)
{
    const char *kn[8] = {"CHAN", "BANK", "JOG", "MSTR", "MARK", "NUDGE", "TRACK", 0};
    uint32_t p, k;
    cv_begin(240, 112, T_BG);
    for (p = 0; p < 16u; p++) {
        int32_t x = 1 + (int32_t)(p & 3u) * 60, y = 1 + (int32_t)(p >> 2) * 28;
        uint16_t bg, fg = am_mk_pad_box(p, x, y, 58, 26, &bg);
        const char *t;
        (void)am_mk_pad_led(am.mkpage, p, &k);
        t = am_mk_fn_name(k);
        am_mk_num(x + 4, y + 3, p + 1u, fg);
        if (am.mkpage == AM_MKP_FKEYS && text_w(&AF_H, t) <= 42)
            cv_text_in(x + 8, y + CAP_IN(H, 26), 48, &AF_H, t, fg, bg);
        else if (text_w(&AF_M, t) <= 54)
            cv_text_in(x, y + 11 - AF_M_CAP_Y, 58, &AF_M, t, fg, bg);
        else
            cv_text_in(x, y + 12 - AF_S_CAP_Y, 58, &AF_S, t, fg, bg);
    }
    cv_blit(0, AM_HEAD_H + 24u);
    kn[7] = am_mk.proto == AM_MK_HUI ? "HUI" : am.dawm == AM_DW_FL ? "FL" : AM_MKD_NAME[am_mk.prof % AM_MKD_N];
    am_mk_knob_names(kn, am.mkjog_ms && am.mkjog ? 2 : -1);
}
/* DAW MODE, the meters alone (each frame while they move): only those whose picture changed, 8 x 103 (a strip's) or
 * 16 x 90 (SELECTED's) each: ~1.1 / 2 ms on the 12 MHz SPI, against ~54 ms for the page */
static void am_draw_mk_meters(void)
{
    uint32_t i;
    if (AM_MK_GRP(am.mkpage)) {
        for (i = 0; i < 4u; i++) {
            uint32_t s = am.mkpage * 4u + i;
            if (am_mk_meter_key(s, AM_MKS_MH) == am_mkm_drawn[i])
                continue;
            cv_begin(8, AM_MKS_MH + 2, T_SURF);
            am_mk_meter(0, -(AM_MKS_Y0 - 2), s, i);
            cv_blit((uint32_t)(AM_CARD_X(i) + 37), AM_HEAD_H + 24u + AM_MKS_Y0 - 2u);
            am_mkm_bars++;
        }
    } else if (am.mkpage == AM_MKP_SEL && am_mk_selected() >= 0) {
        uint32_t s = (uint32_t)am_mk_selected();
        if (am_mk_meter_key(s, 23u) != am_mkm_drawn[4]) {
            cv_begin(16, AM_MKF_H + 5, RGB(20, 22, 21));
            am_mk_sel_meter(0, -(AM_MKF_Y - 3), s);
            cv_blit(133u, AM_HEAD_H + 24u + AM_MKF_Y - 3u);
            am_mkm_bars++;
        }
    }
}
/* ---- DAW MODE's VU METER page (am_personality.c am_vu): analog VU meters on a cream face. The body is 240 x 112 at
 * AM_VU_Y; 1 CH one face across it, 4 CH a 2 x 2 grid. Moving needles redraw only the box the needle swept (the old
 * place and the new, their shadow, the pivot), the face under it drawn again in that box alone. */
#define AM_VU_Y (AM_HEAD_H + 24)
#define AM_VU_CREAM RGB(236, 224, 192)
#define AM_VU_INK RGB(28, 24, 20)
#define AM_VU_RED RGB(200, 30, 24)
#define AM_VU_SHADOW RGB(196, 184, 152)
static const int16_t AM_VU_SIN[181] = {                 /* sin of 0 .. 90 degrees in half degrees, x 16384 */
    0, 143, 286, 429, 572, 715, 857, 1000, 1143, 1285, 1428, 1570,
    1713, 1855, 1997, 2139, 2280, 2422, 2563, 2704, 2845, 2986, 3126, 3266,
    3406, 3546, 3686, 3825, 3964, 4102, 4240, 4378, 4516, 4653, 4790, 4927,
    5063, 5199, 5334, 5469, 5604, 5738, 5872, 6005, 6138, 6270, 6402, 6533,
    6664, 6794, 6924, 7053, 7182, 7311, 7438, 7565, 7692, 7818, 7943, 8068,
    8192, 8316, 8438, 8561, 8682, 8803, 8923, 9043, 9162, 9280, 9397, 9514,
    9630, 9746, 9860, 9974, 10087, 10199, 10311, 10422, 10531, 10641, 10749, 10856,
    10963, 11069, 11174, 11278, 11381, 11484, 11585, 11686, 11786, 11885, 11982, 12080,
    12176, 12271, 12365, 12458, 12551, 12642, 12733, 12822, 12911, 12998, 13085, 13170,
    13255, 13338, 13421, 13502, 13583, 13662, 13741, 13818, 13894, 13970, 14044, 14117,
    14189, 14260, 14330, 14399, 14466, 14533, 14598, 14663, 14726, 14788, 14849, 14909,
    14968, 15025, 15082, 15137, 15191, 15244, 15296, 15346, 15396, 15444, 15491, 15537,
    15582, 15626, 15668, 15709, 15749, 15788, 15826, 15862, 15897, 15931, 15964, 15996,
    16026, 16055, 16083, 16110, 16135, 16159, 16182, 16204, 16225, 16244, 16262, 16279,
    16294, 16309, 16322, 16333, 16344, 16353, 16362, 16368, 16374, 16378, 16382, 16383,
    16384};
static int32_t am_vu_sin10(int32_t a10)                 /* sin of a10 tenths of a degree (-900..900), x 16384 */
{
    int32_t a = a10 < 0 ? -a10 : a10, i, f, v;
    if (a > 900)
        a = 900;
    i = a / 5;
    f = a % 5;
    v = i >= 180 ? AM_VU_SIN[180] : AM_VU_SIN[i] + (AM_VU_SIN[i + 1] - AM_VU_SIN[i]) * f / 5;
    return a10 < 0 ? -v : v;
}
static int32_t am_vu_cos10(int32_t a10) { return am_vu_sin10(900 - (a10 < 0 ? -a10 : a10)); }
typedef struct {
    int16_t fx, fy, fw, fh;                             /* the face (body coordinates) */
    int16_t px, py, r, rs;                              /* the pivot, the needle's length, the scale's radius */
    uint8_t big;                                        /* 1 CH: labels, the large name */
} am_vu_geo_t;
static void am_vu_geo(uint32_t i, am_vu_geo_t *g)       /* meter i of the view's: its geometry */
{
    if (am_vu_one()) {
        g->fx = 4; g->fy = 2; g->fw = 232; g->fh = 108;
        g->px = 120; g->py = 104; g->r = 90; g->rs = 80; g->big = 1;
    } else {
        g->fx = (int16_t)(2 + (int32_t)(i & 1u) * 119); g->fy = (int16_t)(1 + (int32_t)(i >> 1) * 56);
        g->fw = 117; g->fh = 54;
        g->px = (int16_t)(g->fx + 58); g->py = (int16_t)(g->fy + 50); g->r = 42; g->rs = 36; g->big = 0;
    }
}
static int32_t am_vu_ang(uint32_t pos)                  /* a place on the scale (0..1060000): the needle's angle, 1/10 deg */
{
    return -480 + (int32_t)((uint64_t)(pos > 1060000u ? 1060000u : pos) * 960u / 1000000u);
}
static int32_t am_vu_ox, am_vu_oy;                      /* the canvas's place in the body */
static am_vu_geo_t am_vu_clip;                          /* what a mark may touch: the face */
static void am_vu_pset(int32_t x, int32_t y, uint16_t c)   /* body coordinates, inside the face */
{
    if (x < am_vu_clip.fx + 1 || x >= am_vu_clip.fx + am_vu_clip.fw - 1 || y < am_vu_clip.fy + 1 ||
        y >= am_vu_clip.fy + am_vu_clip.fh - 1)
        return;
    cv_pset(x - am_vu_ox, y - am_vu_oy, c);
}
static void am_vu_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy, guard = 600;
    while (guard--) {
        int32_t e2 = 2 * err;
        am_vu_pset(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}
static void am_vu_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t x, y;
    for (y = -r; y <= r; y++)
        for (x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r)
                am_vu_pset(cx + x, cy + y, c);
}
static void am_vu_ray(const am_vu_geo_t *g, int32_t a10, int32_t r0, int32_t r1, int32_t *x0, int32_t *y0,
                      int32_t *x1, int32_t *y1)       /* the points at radius r0, r1 at angle a10 */
{
    int32_t sn = am_vu_sin10(a10), cs = am_vu_cos10(a10);
    *x0 = g->px + (r0 * sn + 8192) / 16384;
    *y0 = g->py - (r0 * cs + 8192) / 16384;
    *x1 = g->px + (r1 * sn + 8192) / 16384;
    *y1 = g->py - (r1 * cs + 8192) / 16384;
}
static void am_vu_name(uint32_t s, char *b)             /* strip s's name (scribble row 0; HUI its 4 characters) */
{
    char *p;
    uint32_t n;
    if (am_mk.proto == AM_MK_HUI) {
        memcpy(b, am_mk.hdisp[s % AM_MK_STRIPS], 4);
        b[4] = 0;
    } else {
        memcpy(b, &am_mk.lcd[(s % AM_MK_STRIPS) * 7u], 7);
        b[7] = 0;
    }
    for (p = b; *p == ' '; p++)
        ;
    for (n = str_len(p); n && p[n - 1u] == ' '; n--)
        p[n - 1u] = 0;
    {                                                   /* (the strip's number first: moved up 2, from its end) */
        uint32_t k = str_len(p) + 1u, o = (uint32_t)(p - b);
        while (k--)
            b[2u + k] = b[o + k];
    }
    b[0] = (char)('1' + s % AM_MK_STRIPS);
    b[1] = ' ';
    if (!b[2])
        str_cpy(b + 2, "TRACK", 6);
}
/* the face of meter i (strip s) as far as the canvas (body box am_vu_ox, am_vu_oy) shows it; its needle at pos */
static void am_vu_face(uint32_t i, uint32_t s, uint32_t pos, int pk)
{
    static const int8_t MARK[11] = {-20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3};
    static const char *const LBL[11] = {"20", "10", "7", "5", "3", "2", "1", "0", "+1", "+2", "+3"};
    static const uint32_t MPOS[11] = {70796, 223872, 316228, 398107, 501187, 562341, 630957, 707946, 794328,
                                      891251, 1000000};   /* (10^(dB/20) / 1.4125: am_personality.c AM_VU_LIN) */
    am_vu_geo_t g;
    int32_t x0, y0, x1, y1, k, a, nx0, ny0, nx1, ny1;
    char nm[12];
    am_vu_geo(i, &g);
    am_vu_clip = g;
    cv_rrect(g.fx - am_vu_ox, g.fy - am_vu_oy, g.fw, g.fh, -6, AM_VU_CREAM, T_BG);
    for (a = 0; a <= 1000000; a += 12500) {             /* the scale's arc: black to 0 VU, then red (thicker) */
        int32_t b = a + 12500, red = a >= 707946 - 6000;
        int32_t ax0, ay0, ax1, ay1;
        am_vu_ray(&g, am_vu_ang((uint32_t)a), g.rs, g.rs, &ax0, &ay0, &x1, &y1);
        am_vu_ray(&g, am_vu_ang((uint32_t)(b > 1000000 ? 1000000 : b)), g.rs, g.rs, &ax1, &ay1, &x1, &y1);
        if (a >= 1000000)
            break;
        am_vu_line(ax0, ay0, ax1, ay1, red ? AM_VU_RED : AM_VU_INK);
    }
    for (a = 707946; a <= 1000000; a += g.big ? 2000 : 4000) {   /* the red zone: a band over 0 VU, filled radially */
        am_vu_ray(&g, am_vu_ang((uint32_t)a), g.rs, g.rs + (g.big ? 4 : 2), &x0, &y0, &x1, &y1);
        am_vu_line(x0, y0, x1, y1, AM_VU_RED);
    }
    for (k = 0; k < 11; k++) {                          /* the marks, their labels (1 CH) */
        int32_t ang = am_vu_ang(MPOS[k]), len = g.big ? (MARK[k] % 5 == 0 || MARK[k] > -4 ? 8 : 5) : 4;
        uint16_t c = MARK[k] > 0 ? AM_VU_RED : AM_VU_INK;
        if (!g.big && MARK[k] != -20 && MARK[k] != -10 && MARK[k] != -5 && MARK[k] != 0 && MARK[k] != 3)
            continue;
        am_vu_ray(&g, ang, g.rs - len, g.rs, &x0, &y0, &x1, &y1);
        am_vu_line(x0, y0, x1, y1, c);
        am_vu_line(x0 + 1, y0, x1 + 1, y1, c);
        if (g.big) {
            am_vu_ray(&g, ang, g.rs + 12, g.rs + 12, &x0, &y0, &x1, &y1);
            cv_text_on(x0 - am_vu_ox - text_w(&AF_S, LBL[k]) / 2, y0 - am_vu_oy - AF_S_CAP_H / 2 - AF_S_CAP_Y, &AF_S,
                       LBL[k], c, AM_VU_CREAM);
        }
    }
    am_vu_name(s, nm);
    if (g.big) {
        cv_text_on(g.px - am_vu_ox - text_w(&AF_L, "VU") / 2, g.py - 44 - am_vu_oy - AF_L_CAP_Y, &AF_L, "VU", AM_VU_INK,
                   AM_VU_CREAM);
        cv_text_on(g.fx + 8 - am_vu_ox, g.fy + g.fh - 18 - am_vu_oy - AF_M_CAP_Y, &AF_M, nm, AM_VU_INK, AM_VU_CREAM);
        cv_text_r(g.fx + g.fw - 8 - am_vu_ox, g.fy + g.fh - 16 - am_vu_oy - AF_S_CAP_Y, &AF_S,
                  am_mkl_on() ? "LIVE METER" : "13 METER STEPS", am_mkl_on() ? RGB(0, 140, 60) : RGB(120, 108, 84),
                  AM_VU_CREAM);
        cv_text_r(g.fx + g.fw - 22 - am_vu_ox, g.fy + 7 - am_vu_oy - AF_S_CAP_Y, &AF_S, "PEAK", RGB(120, 108, 84),
                  AM_VU_CREAM);
        am_vu_disc(g.fx + g.fw - 13, g.fy + 11, 5, pk ? RGB(255, 40, 30) : RGB(110, 40, 34));
    } else {
        cv_text_on(g.fx + 6 - am_vu_ox, g.fy + g.fh - 12 - am_vu_oy - AF_S_CAP_Y, &AF_S, nm, AM_VU_INK, AM_VU_CREAM);
        cv_text_r(g.fx + g.fw - 6 - am_vu_ox, g.fy + g.fh - 12 - am_vu_oy - AF_S_CAP_Y, &AF_S, "VU", AM_VU_INK,
                  AM_VU_CREAM);
        am_vu_disc(g.fx + g.fw - 8, g.fy + 7, 3, pk ? RGB(255, 40, 30) : RGB(110, 40, 34));
    }
    a = am_vu_ang(pos);                                 /* the needle: its shadow, then it, then the pivot */
    am_vu_ray(&g, a, g.big ? 12 : 6, g.r, &nx0, &ny0, &nx1, &ny1);
    am_vu_line(nx0 + 3, ny0 + 2, nx1 + 3, ny1 + 2, AM_VU_SHADOW);
    am_vu_line(nx0 + 4, ny0 + 2, nx1 + 4, ny1 + 2, AM_VU_SHADOW);
    am_vu_line(nx0, ny0, nx1, ny1, AM_VU_INK);
    if (g.big)
        am_vu_line(nx0 + 1, ny0, nx1 + 1, ny1, AM_VU_INK);
    am_vu_disc(g.px, g.py, g.big ? 9 : 5, RGB(40, 34, 28));
    am_vu_disc(g.px, g.py, g.big ? 4 : 2, RGB(120, 108, 84));
}
static uint32_t am_vu_dpos[4], am_vu_dpk[4], am_vu_dstrip[4];   /* what each meter shows now (its needle, its LED) */
static uint32_t am_vu_px;                                   /* (the tests: pixels sent by the needles' redraws) */
static uint32_t am_vu_strip_of(uint32_t i) { return am_vu_one() ? am_vu_strip() : am_vu_grp() * 4u + i; }
static void am_vu_box(const am_vu_geo_t *g, uint32_t pos, int32_t *b)   /* grow box b by a needle at pos */
{
    int32_t x0, y0, x1, y1, a = am_vu_ang(pos);
    am_vu_ray(g, a, 0, g->r, &x0, &y0, &x1, &y1);
    if (x1 - 2 < b[0]) b[0] = x1 - 2;
    if (x1 + 6 > b[2]) b[2] = x1 + 6;
    if (y1 - 2 < b[1]) b[1] = y1 - 2;
    if (x0 - 10 < b[0]) b[0] = x0 - 10;
    if (x0 + 10 > b[2]) b[2] = x0 + 10;
    if (y0 + 4 > b[3]) b[3] = y0 + 4;
}
static void am_vu_cal_draw(void)                        /* CALIBRATE */
{
    static const char *const T[4] = {"REF LEVEL", "BALLISTICS", "NEEDLE TRIM", "PEAK LED"};
    char v[4][24];
    uint32_t k;
    int32_t t = am_vu_trim();
    str_cpy(v[0], "", 24);
    fmt_int(v[0], AM_VU_REF[am_vu_ref_i()]);
    str_cpy(v[0] + str_len(v[0]), " dBFS = 0 VU", 24 - str_len(v[0]));
    str_cpy(v[1], AM_VB_NAME[am_vu_bal()], 24);
    v[2][0] = t < 0 ? '-' : '+';
    fmt_int(v[2] + 1, (t < 0 ? -t : t) / 2);
    str_cpy(v[2] + str_len(v[2]), (t & 1) ? ".5 dB" : ".0 dB", 24 - str_len(v[2]));
    fmt_int(v[3], AM_VU_PK[am_vu_pk_i()]);
    str_cpy(v[3] + str_len(v[3]), " dBFS", 24 - str_len(v[3]));
    cv_begin(240, 112, T_BG);
    cv_text(6, 2 + CAP_IN(M, 16), &AF_M, "VU CALIBRATE", UX_AMBER);
    cv_text_r(234, 2 + CAP_IN(S, 16), &AF_S, "GLOBE: BACK", T_MID, T_BG);
    for (k = 0; k < 4u; k++) {
        int32_t y = 20 + (int32_t)k * 19;
        char kk[4] = {'K', (char)('1' + k), 0, 0};
        cv_rrect(4, y, 232, 17, -4, T_SURF, T_BG);
        cv_text_on(10, y + CAP_IN(S, 17), &AF_S, kk, UX_AMBER, T_SURF);
        cv_text_on(32, y + CAP_IN(S, 17), &AF_S, T[k], RGB(200, 200, 200), T_SURF);
        cv_text_r(230, y + CAP_IN(M, 17), &AF_M, v[k], RGB(250, 250, 250), T_SURF);
    }
    cv_text(6, 98 + CAP_IN(S, 12), &AF_S, "MCU / HUI SEND 13 METER STEPS (0..12)", T_MID);
    cv_blit(0, AM_VU_Y);
}
/* the VU METER page: all of it (full: also the knobs' names), or the needles and LEDs that changed alone */
static void am_draw_vu(int full)
{
    uint32_t i, n = am_vu_one() ? 1u : 4u;
    if (am_vu.cal) {
        if (full) {
            static const char *const KN[8] = {"REF", "BALLIST", "TRIM", "PEAK", "", "", "", ""};
            am_vu_cal_draw();
            am_mk_knob_names(KN, -1);
        }
        return;
    }
    if (full) {
        static const char *const KN[8] = {"FADER", "FADER", "FADER", "FADER", "PAN", "PAN", "PAN", "PAN"};
        static const char *const K1[8] = {"TRK 1", "TRK 2", "TRK 3", "TRK 4", "TRK 5", "TRK 6", "TRK 7", "TRK 8"};
        cv_begin(240, 112, T_BG);
        am_vu_ox = am_vu_oy = 0;
        for (i = 0; i < n; i++) {
            uint32_t s = am_vu_strip_of(i);
            am_vu_dpos[i] = am_vu.pos[s];
            am_vu_dpk[i] = (uint32_t)am_vu_peak(s);
            am_vu_dstrip[i] = s;
            am_vu_face(i, s, am_vu_dpos[i], (int)am_vu_dpk[i]);
        }
        cv_blit(0, AM_VU_Y);
        am_mk_knob_names(am_vu_one() ? K1 : KN, am_vu_one() ? (int)am_vu_strip() : -1);
        return;
    }
    for (i = 0; i < n; i++) {
        uint32_t s = am_vu_strip_of(i), pk = (uint32_t)am_vu_peak(s);
        am_vu_geo_t g;
        int32_t b[4];
        if (s != am_vu_dstrip[i]) {                     /* (another track: all of it) */
            am_draw_vu(1);
            return;
        }
        if (am_vu.pos[s] == am_vu_dpos[i] && pk == am_vu_dpk[i])
            continue;
        am_vu_geo(i, &g);
        b[0] = b[1] = 10000;
        b[2] = b[3] = -10000;
        if (am_vu.pos[s] != am_vu_dpos[i]) {
            am_vu_box(&g, am_vu_dpos[i], b);
            am_vu_box(&g, am_vu.pos[s], b);
        }
        if (pk != am_vu_dpk[i]) {                       /* (the LED) */
            int32_t lx = g.big ? g.fx + g.fw - 13 : g.fx + g.fw - 8, ly = g.big ? g.fy + 11 : g.fy + 7, lr = g.big ? 6 : 4;
            if (lx - lr < b[0]) b[0] = lx - lr;
            if (lx + lr + 1 > b[2]) b[2] = lx + lr + 1;
            if (ly - lr < b[1]) b[1] = ly - lr;
            if (ly + lr + 1 > b[3]) b[3] = ly + lr + 1;
        }
        if (b[0] < g.fx + 1) b[0] = g.fx + 1;            /* (inside the face: its rounded edge stays) */
        if (b[1] < g.fy + 1) b[1] = g.fy + 1;
        if (b[2] > g.fx + g.fw - 1) b[2] = g.fx + g.fw - 1;
        if (b[3] > g.fy + g.fh - 1) b[3] = g.fy + g.fh - 1;
        if (b[2] <= b[0] || b[3] <= b[1])
            continue;
        am_vu_dpos[i] = am_vu.pos[s];
        am_vu_dpk[i] = pk;
        cv_begin((uint32_t)(b[2] - b[0]), (uint32_t)(b[3] - b[1]), AM_VU_CREAM);
        am_vu_ox = b[0];
        am_vu_oy = b[1];
        am_vu_face(i, s, am_vu_dpos[i], (int)pk);
        cv_blit((uint32_t)b[0], (uint32_t)(AM_VU_Y + b[1]));
        am_vu_px += (uint32_t)((b[2] - b[0]) * (b[3] - b[1]));
    }
    am_vu_ox = am_vu_oy = 0;
}
static void am_draw_daw(void)
{
    char t[48];
    uint32_t j;
    int on = am_mk_online(), hui = am_mk.proto == AM_MK_HUI;
    am.mkdraw_ms = fm1_ms;
    cv_begin(240, 24, T_BG);                            /* the top line: the link, the page, the position; a message in
                                                         * the link's place (no footer here), alone if it is long */
    {
        int32_t x1;
        int msg = am.msg_ms && am.msg[0];
        if (msg) {
            x1 = 4 + text_w(&AF_S, am.msg);
            cv_text(4, CAP_IN(S, 24), &AF_S, am.msg, UX_AMBER);
        } else {
            str_cpy(t, hui ? "HUI" : "MCU", sizeof t);
            str_cpy(t + 3, am_mkl_on() ? "" : on ? " ON" : " OFF", sizeof t - 3u);   /* (LIVE: in ON's place) */
            cv_text(4, CAP_IN(S, 24), &AF_S, t, on ? RGB(40, 230, 80) : T_MID);
            x1 = 4 + text_w(&AF_S, t) + 5;
            if (am_mkl_on()) {                          /* (the meters from SMK_AbletonPush: Live's own) */
                x1 -= 2;
                cv_rrect(x1, 5, text_w(&AF_S, "LIVE") + 6, 14, -4, RGB(0, 170, 255), T_BG);
                cv_text_on(x1 + 3, 5 + CAP_IN(S, 14), &AF_S, "LIVE", RGB(0, 0, 0), RGB(0, 170, 255));
                x1 += text_w(&AF_S, "LIVE") + 10;
            }
            if (am.mkmod) {                             /* (the modifiers armed, for the page's name) */
                static const char *const MN[4] = {"SHIFT", "OPT", "CTRL", "ALT"};
                for (j = 0; j < 4u; j++)
                    if ((am.mkmod >> j) & 1u) {
                        cv_text(x1, CAP_IN(S, 24), &AF_S, MN[j], UX_AMBER);
                        x1 += text_w(&AF_S, MN[j]) + 5;
                    }
            } else {
                cv_text(x1, CAP_IN(S, 24), &AF_S, AM_MKP_NAME[am.mkpage % AM_MKP_N], RGB(250, 250, 250));
                x1 = 0;
            }
        }
        if (am.mkpage != AM_MKP_NAV) {
            am_mk_pos_text(t, sizeof t);
            if ((!msg && !am.mkmod) || x1 + 6 <= 236 - text_w(&AF_M, t))
                cv_text_r(236, CAP_IN(M, 24), &AF_M, t, UX_NAME, T_BG);
        } else if (!msg) {
            int smpte;
            (void)am_mk_pos16(&smpte);                  /* (what the ruler counts: bars of 4/4, or seconds) */
            cv_text_r(236, CAP_IN(M, 24), &AF_M, smpte ? "SMPTE" : "BEATS", UX_NAME, T_BG);
        }
    }
    cv_rect(0, 23, 240, 1, T_LINE);
    cv_blit(0, AM_HEAD_H);
    if (am.mkpage != AM_MKP_NAV) {
        for (j = 0; j < 4u && AM_MK_GRP(am.mkpage); j++)
            am_draw_mk_strip(j);
        for (j = 0; j < 8u && am.mkpage == AM_MKP_VPOTS; j++)
            am_draw_mk_vpot(j);
        if (am.mkpage == AM_MKP_VPOTS)
            am_draw_mk_assign();
        if (am.mkpage == AM_MKP_SEL)
            am_draw_mk_sel();
        if (am.mkpage >= AM_MKP_SHIFT && am.mkpage <= AM_MKP_VIEWS)
            am_draw_mk_cells();
        if (am.mkpage == AM_MKP_VU)
            am_draw_vu(1);
        am_shown_ok = 0;
        return;
    }
    cv_begin(240, 112, T_BG);
    am_mk_timeline();
    cv_blit(0, AM_HEAD_H + 24u);
    {                                                   /* (K1 lit while it turns) */
        static const char *const KN[8] = {"JOG", "ZM H", "ZM V", "TRACK", "MARK", "NUDGE", "BANK", "CHAN"};
        am_mk_knob_names(KN, am.mkjog_ms && am.mkjog ? 0 : -1);
    }
    am_shown_ok = 0;
}
/* the transport card (DAW MODE: the strip and the footer's room; its messages are in the top line): CYCLE blue (PATCH;
 * was RETURN TO ZERO), REWIND and
 * FAST FWD yellow, PLAY / STOP green, RECORD red; dark until the DAW's LED lights it (blinking when the DAW blinks it),
 * white for 150 ms on a press, the SMK button's name under it. CYCLE: page NAV and the SCALE button's LED */
static void am_mk_tri(int32_t x, int32_t y, int32_t h, int right, uint16_t c)   /* a triangle h high, w = h / 2 */
{
    int32_t i, w = h / 2;
    for (i = 0; i <= w; i++) {
        int32_t hh = h - 2 * i * h / (2 * w + 1);
        if (hh < 1)
            hh = 1;
        cv_rect(right ? x + i : x + w - i, y + (h - hh) / 2, 1, hh, c);
    }
}
/* the buttons' names under them: 5 x 7 capitals (smaller than AF_S), only the letters they need */
static void am_mk_tiny(int32_t x, int32_t w, int32_t y, const char *s, uint16_t c)
{
    static const char A[] = "PATCHRFXSEQLY";
    static const uint8_t G[13][7] = {
        {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 31, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 4}, {14, 17, 16, 16, 16, 17, 14},
        {17, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 20, 18, 17}, {31, 16, 16, 30, 16, 16, 16}, {17, 17, 10, 4, 10, 17, 17},
        {15, 16, 16, 14, 1, 1, 30}, {31, 16, 16, 30, 16, 16, 31}, {14, 17, 17, 17, 21, 18, 13}, {16, 16, 16, 16, 16, 16, 31},
        {17, 17, 10, 4, 4, 4, 4}};
    const char *p;
    int32_t tw = 0, i, j, k;
    for (p = s; *p; p++)
        tw += *p == ' ' ? 4 : 6;
    x += (w - tw + 1) / 2;
    for (p = s; *p; p++) {
        for (k = 0; k < 13 && A[k] != *p; k++)
            ;
        for (j = 0; k < 13 && j < 7; j++)
            for (i = 0; i < 5; i++)
                if ((G[k][j] >> (4 - i)) & 1)
                    cv_rect(x + i, y + j, 1, 1, c);
        x += *p == ' ' ? 4 : 6;
    }
}
static void am_mk_transport(void)
{
    static const uint8_t F[5] = {AM_MKF_CYCLE, AM_MKF_REW, AM_MKF_FF, AM_MKF_PLAY, AM_MKF_REC};
    static const char *const L[5] = {"PATCH", "PARA", "FX", "SEQ PLAY", "SEQ REC"};
    static const uint8_t C[5][3] = {{60, 150, 255}, {255, 200, 0}, {255, 200, 0}, {40, 230, 80}, {255, 40, 40}};
    int32_t x = 0, i;
    cv_begin(240, 240 - AM_STRIP_Y, T_BG);
    for (i = 0; i < 5; i++) {
        uint32_t f = F[i];
        int lit = am_mk_led_fn(f);
        int fl = am.mkflash_ms && am.mkflash == f + 1u;
        int32_t w = i == 3 ? 64 : 44, cx = x + w / 2;
        uint16_t full = RGB(C[i][0], C[i][1], C[i][2]), edge, bg, c;
        if (lit && am_mk_blink_fn(f) && ((fm1_ms / 250u) & 1u))
            lit = 0;
        edge = fl ? RGB(250, 250, 250) : lit ? full : RGB(C[i][0] / 2, C[i][1] / 2, C[i][2] / 2);
        bg = fl || lit ? edge : RGB(C[i][0] / 6, C[i][1] / 6, C[i][2] / 6);
        c = fl || lit ? RGB(0, 0, 0) : full;
        cv_rrect(x + 2, 2, w - 4, 35, -6, edge, T_BG);
        if (!fl && !lit)
            cv_rrect(x + 3, 3, w - 6, 33, -5, bg, edge);
        switch (f) {
        case AM_MKF_CYCLE:                              /* a loop, its arrow on top going right */
            cv_rrect(cx - 13, 11, 26, 17, -8, c, bg);
            cv_rrect(cx - 10, 14, 20, 11, -5, bg, c);
            cv_rect(cx - 2, 9, 5, 7, bg);
            am_mk_tri(cx - 2, 7, 11, 1, c);
            break;
        case AM_MKF_REW:
            am_mk_tri(cx - 11, 10, 19, 0, c);
            am_mk_tri(cx, 10, 19, 0, c);
            break;
        case AM_MKF_FF:
            am_mk_tri(cx - 10, 10, 19, 1, c);
            am_mk_tri(cx + 1, 10, 19, 1, c);
            break;
        case AM_MKF_PLAY:                               /* STOP and PLAY */
            cv_rect(cx - 21, 11, 17, 17, c);
            am_mk_tri(cx + 7, 9, 21, 1, c);
            break;
        default:                                        /* RECORD */
            cv_rrect(cx - 10, 9, 20, 20, -10, c, bg);
            break;
        }
        am_mk_tiny(x, w, 39, L[i], lit || fl ? RGB(250, 250, 250) : RGB(190, 190, 190));
        x += w;
    }
}

/* ---- the strip ---- */
static void am_note_name(char *b, uint32_t n)
{
    static const char NM[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int32_t o = (int32_t)(n / 12u) - 1;                 /* MIDI 60 = C4 */
    str_cpy(b, NM[n % 12u], 3);
    fmt_int(b + str_len(b), o);
}
/* a big number on the header's black: label (yellow), small text, the number large */
static void am_strip_big(const char *label, const char *small, const char *num)
{
    cv_rect(0, 0, 240, AM_STRIP_H, UX_HEAD);
    cv_frame(0, 0, 240, AM_STRIP_H, UX_BANDLN);
    cv_text(8, CAP_IN(S, AM_STRIP_H), &AF_S, label, UX_NAME);
    if (small[0])
        cv_text(100, CAP_IN(S, AM_STRIP_H), &AF_S, small, RGB(250, 250, 250));
    cv_text(124, CAP_IN(L, AM_STRIP_H), &AF_L, num, RGB(250, 250, 250));
}
/* the 4 faders of the bank shown, horizontal; the one moved last in its colour, the others grey */
static void am_strip_faders(void)
{
    uint32_t i, f = am.fstrip_last & 3u, v;
    char b[16], n[8];
    char t[16];
    b[0] = 'F';
    b[1] = (char)('1' + f);
    b[2] = ' ';
    am_title_of(1, am.fbank, f, b + 3, sizeof b - 3);  /* "F1 FILTER" or "F1 CC52" */
    cv_text_fit(4, 2 - AF_S_CAP_Y + 1, &AF_S, b, UX_NAME, T_BG, 76);
    v = am.fv[am.fbank][f] != 0xFFu ? am.fv[am.fbank][f] : am.fphys[f] != 0xFFu ? am.fphys[f] : 0u;
    fmt_int(t, (int32_t)v);
    if (!((am.fpick >> f) & 1u)) {
        str_cpy(t + str_len(t), " PICK UP", sizeof t - str_len(t));
    } else if (am.fname[am.fbank][f][0]) {              /* (a title: its CC after the value) */
        str_cpy(t + str_len(t), " CC", sizeof t - str_len(t));
        fmt_int(n, am.fcc[am.fbank][f]);
        str_cpy(t + str_len(t), n, sizeof t - str_len(t));
    }
    cv_text_fit(4, 17 - AF_S_CAP_Y, &AF_S, t, RGB(250, 250, 250), T_BG, 76);
    for (i = 0; i < 4u; i++) {
        const int32_t x0 = 82, w = 154, y = 2 + 7 * (int32_t)i;
        uint32_t fv = am.fv[am.fbank][i], ph = am.fphys[i];
        uint32_t fill = fv != 0xFFu ? fv : ph != 0xFFu ? ph : 0u;
        cv_rect(x0, y, w, 5, RGB(40, 40, 40));
        cv_rect(x0, y, (int32_t)fill * w / 127, 5, i == f ? BK_COL[i] : RGB(110, 110, 110));
        if (!((am.fpick >> i) & 1u) && ph != 0xFFu)     /* (not taken over: where the fader stands) */
            cv_rect(x0 + (int32_t)ph * (w - 2) / 127, y - 1, 2, 7, RGB(250, 250, 250));
    }
}
/* the wheels: pitch (a bar from the centre, -64..+63) over mod (CC 1, 0..127); the one moved last in colour */
static void am_strip_wheels(void)
{
    const int32_t x0 = 82, w = 154, mid = x0 + w / 2;
    int32_t pb = am.bend / 128, px = (int32_t)am.bend * (w / 2) / 8192;
    char b[16], n[8];
    uint16_t on = UX_NAME, off = RGB(110, 110, 110);
    if (am.wlast == 0u) {
        uint32_t bs;
        const am_pbend_t *bb = am.page == AM_PG_PATCH ? am_pp_bslot(apt.page, &bs) : 0;
        static const char *const BN[AM_BT_N] = {"PITCH", "BEND DRAG", "BEND WHEEL", "BEND JOG"};
        str_cpy(b, bb ? BN[bb->t % AM_BT_N] : "PITCH", sizeof b);   /* (faders) what the wheel does on this page */
        if (bb && bb->t == AM_BT_DRAG && !bb->b)
            str_cpy(b, "BEND MOVE", sizeof b);

        if (pb > 0)
            str_cpy(n, "+", sizeof n);
        else
            n[0] = 0;
        fmt_int(n + str_len(n), pb);
    } else {
        str_cpy(b, "MOD CC1", sizeof b);
        fmt_int(n, am.modw);
    }
    cv_text(4, 2 - AF_S_CAP_Y + 1, &AF_S, b, UX_NAME);
    cv_text(4, 17 - AF_S_CAP_Y, &AF_S, n, RGB(250, 250, 250));
    cv_rect(x0, 3, w, 10, RGB(40, 40, 40));             /* pitch: from the centre */
    if (px > 0)
        cv_rect(mid, 3, px, 10, am.wlast == 0u ? on : off);
    else if (px < 0)
        cv_rect(mid + px, 3, -px, 10, am.wlast == 0u ? on : off);
    cv_rect(mid, 1, 1, 14, RGB(250, 250, 250));         /* (the centre) */
    cv_rect(x0, 17, w, 10, RGB(40, 40, 40));            /* mod: from the left */
    cv_rect(x0, 17, (int32_t)am.modw * w / 127, 10, am.wlast == 1u ? on : off);
}
/* (faders) a PATCH page's faders: the one moved last named, its value (a level in %, a CC's value, PICK UP); the 4 as
 * bars (a fader set there: its value; else the fader bank's), ALL PAGES' marked */
static void am_strip_ppfaders(void)
{
    uint32_t i, f = apt.fx.last & 3u, set = 0, v;
    const am_pfader_t *q = am_pp_fslot(apt.page, f, &set);
    char b[20], t[20];
    b[0] = 'F';
    b[1] = (char)('1' + f);
    b[2] = ' ';
    b[3] = 0;
    if (q)
        am_pp_fname(set, f, b + 3, sizeof b - 3);
    cv_text_fit(4, 2 - AF_S_CAP_Y + 1, &AF_S, b, UX_NAME, T_BG, 76);
    v = q && apt.fx.v[set][f] != 0xFFu ? apt.fx.v[set][f] : am.fphys[f] != 0xFFu ? am.fphys[f] : 0u;
    t[0] = 0;
    if (q && q->t == AM_FT_VOL) {
        fmt_int(t, (int32_t)((v * 100u + 63u) / 127u));
        str_cpy(t + str_len(t), "%", sizeof t - str_len(t));
    } else if (q) {
        fmt_int(t, (int32_t)(q->t == AM_FT_CC ? am_pp_fcc(q, v) : v));
    }
    if (q && !((apt.fx.pick >> f) & 1u))
        str_cpy(t + str_len(t), " PICK UP", sizeof t - str_len(t));
    else if (q && set == AM_PP_ALL)
        str_cpy(t + str_len(t), " ALL", sizeof t - str_len(t));
    cv_text_fit(4, 17 - AF_S_CAP_Y, &AF_S, t, RGB(250, 250, 250), T_BG, 76);
    for (i = 0; i < 4u; i++) {
        const int32_t x0 = 82, w = 154, y = 2 + 7 * (int32_t)i;
        uint32_t s2, ph = am.fphys[i], fill, fv;
        const am_pfader_t *qi = am_pp_fslot(apt.page, i, &s2);
        fv = qi ? apt.fx.v[s2][i] : am.fv[am.fbank][i];
        fill = fv != 0xFFu ? fv : ph != 0xFFu ? ph : 0u;
        cv_rect(x0, y, w, 5, RGB(40, 40, 40));
        cv_rect(x0, y, (int32_t)fill * w / 127, 5, i == f ? BK_COL[i] : qi ? RGB(150, 150, 150) : RGB(80, 80, 80));
        if (qi && !((apt.fx.pick >> i) & 1u) && ph != 0xFFu)   /* (not taken over: where the fader stands) */
            cv_rect(x0 + (int32_t)ph * (w - 2) / 127, y - 1, 2, 7, RGB(250, 250, 250));
    }
}
/* the title editor: the keybed as letters, each key its character (C3 = A .. C#5 = Z, D5..B5 = 0..9, top C space) */
static void am_strip_letters(void)
{
    static const uint8_t WHITE_OF[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
    static const uint8_t IS_BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    const int32_t ww = 240 / 22, x00 = (240 - 22 * ww) / 2, bw = 9, bh = 11;
    uint32_t k;
    char c[2] = {0, 0};
    for (k = 0; k < AM_KEYS; k++) {                     /* white keys */
        uint32_t s = k % 12u;
        if (!IS_BLACK[s])
            cv_rect(x00 + ww * (int32_t)(WHITE_OF[s] + 7u * (k / 12u)), 0, ww - 1, AM_STRIP_H, RGB(215, 215, 215));
    }
    for (k = 0; k < AM_KEYS; k++) {                     /* their characters, in two rows by turns (no overlap) */
        uint32_t s = k % 12u, wi = WHITE_OF[s] + 7u * (k / 12u);
        int32_t x;
        if (IS_BLACK[s])
            continue;
        x = x00 + ww * (int32_t)wi;
        c[0] = am_key_char(k);
        cv_text(x + (ww - 1 - text_w(&AF_S, c)) / 2, ((wi & 1u) ? 11 : 20) - AF_S_CAP_Y, &AF_S,
                c[0] == ' ' ? "_" : c, RGB(0, 0, 0));
    }
    for (k = 0; k < AM_KEYS; k++) {                     /* black keys over them, short: the character on them */
        uint32_t s = k % 12u;
        int32_t x;
        if (!IS_BLACK[s])
            continue;
        x = x00 + ww * (int32_t)(WHITE_OF[s] + 1u + 7u * (k / 12u)) - (bw + 1) / 2;
        cv_rect(x, 0, bw, bh, RGB(20, 20, 20));
        c[0] = am_key_char(k);
        cv_text(x + (bw - text_w(&AF_S, c)) / 2, 1 - AF_S_CAP_Y, &AF_S, c, RGB(250, 250, 250));
    }
}
static void am_strip_keys(void)
{
    static const uint8_t WHITE_OF[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};   /* semitone -> white key in octave */
    static const uint8_t IS_BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    const int32_t kx = 82, ky = 2, ww = 7, wh = 26, bw = 5, bh = 16;
    uint64_t held = 0, off = 0, root = 0;
    uint32_t k;
    char b[16];
    am_held_chord(b);
    if (b[0]) {                                         /* 3+ notes: the chord */
        cv_text_fit(4, CAP_IN(M, AM_STRIP_H), &AF_M, b, UX_NAME, T_BG, 76);
    } else if (am.any_note) {
        am_note_name(b, am.last_note);
        cv_text(4, CAP_IN(M, AM_STRIP_H), &AF_M, b, RGB(250, 250, 250));
        b[0] = 'V';
        fmt_int(b + 1, am.last_vel);
        cv_text(44, CAP_IN(S, AM_STRIP_H), &AF_S, b, T_MID);
    } else {
        cv_text(4, CAP_IN(S, AM_STRIP_H), &AF_S, "PLAY", T_MID);
    }
    for (k = 0; k < AM_KEYS; k++) {
        uint32_t i;
        if (am.key_note[k] || am.key_cc[k])
            held |= (uint64_t)1u << k;
        if ((am.kdown >> k) & 1u)                       /* (the arp / CHORD: the key held) */
            held |= (uint64_t)1u << k;
        for (i = 0; i < am.kn_n[k]; i++) {              /* CHORD: the chord's notes where they are on the keys */
            int32_t j = (int32_t)am.kn[k][i] - 1 - (AM_KEY_BASE + 12 * am.oct);
            if (((am.ksent[k] >> i) & 1u) && j >= 0 && j < (int32_t)AM_KEYS)
                held |= (uint64_t)1u << j;
        }
    }
    if (am.anote) {                                     /* the arp's note */
        int32_t j = (int32_t)am.anote - 1 - (AM_KEY_BASE + 12 * am.oct);
        if (j >= 0 && j < (int32_t)AM_KEYS)
            held |= (uint64_t)1u << j;
    }
    if (AM_KB() && am.kb.scale != AM_SC_CHROM) {   /* the scale: off-scale keys grey, the root marked */
        for (k = 0; k < AM_KEYS; k++) {
            uint32_t kind;
            int32_t n = am_key_out(k, &kind);
            if (n < 0 || (kind == AM_KO_SCALE && am.kb.mode == AM_KBM_SNAP &&
                          !am_sc_in(&am.kb, AM_KEY_BASE + 12 * am.oct + am.kb.trans + (int32_t)k)))
                off |= (uint64_t)1u << k;
            else if (kind != AM_KO_CC && (uint32_t)n % 12u == am.kb.root)
                root |= (uint64_t)1u << k;
        }
    }
    for (k = 0; k < AM_KEYS; k++) {                     /* white keys */
        uint32_t s = k % 12u;
        int32_t x;
        if (IS_BLACK[s])
            continue;
        x = kx + ww * (int32_t)(WHITE_OF[s] + 7u * (k / 12u));
        cv_rect(x, ky, ww - 1, wh, (held >> k) & 1u ? UX_BANDLN : (off >> k) & 1u ? RGB(80, 80, 80) : RGB(215, 215, 215));
        if ((root >> k) & 1u)
            cv_rect(x + 1, ky + wh - 5, ww - 3, 4, RGB(0, 170, 255));
    }
    for (k = 0; k < AM_KEYS; k++) {                     /* black keys over them */
        uint32_t s = k % 12u;
        int32_t x;
        if (!IS_BLACK[s])
            continue;
        x = kx + ww * (int32_t)(WHITE_OF[s] + 1u + 7u * (k / 12u)) - (bw + 1) / 2 - 1;
        cv_rect(x, ky, bw, bh, (held >> k) & 1u ? UX_BANDLN : (off >> k) & 1u ? RGB(60, 60, 60) : RGB(20, 20, 20));
        if ((root >> k) & 1u)
            cv_rect(x + 1, ky + bh - 5, bw - 2, 4, RGB(0, 170, 255));
    }
}
static void am_draw_strip(void)
{
    char b[16], n[8];
    cv_begin(240, AM_STRIP_H, T_BG);
    if (AM_VP() == AM_P_MCU) {                   /* DAW MODE: the transport card */
        am_mk_transport();
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_MOUSE && !am.wstrip_ms) {   /* Mouse Mode: the button, else the map */
        const char *t = amm.snap ? "SNAP: LEFT DOWN, BACK ON RELEASE"
                        : (amm.btn & 1u) ? "LEFT BUTTON DOWN (DRAG)" : "K1 K2 SNAP  K3 K4 DRAG  K5 K6 MOVE";
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, t, (amm.btn & 1u) || amm.snap ? UX_NAME : T_MID, T_BG);
    } else if (AM_VP() == AM_P_DUMB && apt.dn) {                   /* (PATCH held elsewhere: the map) */
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, am_pp_strip(), UX_NAME, T_BG);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_FX) {     /* the FX pages: what holding FX does, or a knob on */
        const char *t = am.fx_dn ? (am_btn_held(AM_B_SEQ_REC) ? "FX + SEQ REC + A KNOB: CLEAR IT" : "TURN A KNOB: SAVE THE POINTER")
                        : amm.snap != AM_SN_OFF && amm.snap_kind == 1u ? "RELEASED: SNAPS TO THE SAVED SPOT"
                        : "PADS: PAGES 1-16   K1-K8: THE SLOTS";
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, t, am.fx_dn ? UX_NAME : T_MID, T_BG);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_PADS) {   /* the pad page: CLEAR asked, else how to save */
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S,
                   am.pclr_ms ? "TURN K2 AGAIN TO CLEAR THIS PAD" : "PARA HELD + A PAD: SAVE THE POINTER",
                   am.pclr_ms ? UX_NAME : T_MID, T_BG);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_CONFIG) {    /* TITLE: the keybed's letters; else what the row does */
        if (am_cf_kind() == AM_CR_TITLE) {
            am_strip_letters();
        } else {
            char t[40];
            am_cf_hint(t, sizeof t);
            cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, t, UX_NAME, T_BG);
        }
    } else if (AM_VP() == AM_P_DUMB && am.learn && am.nsel != 0xFFu) {
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, "< > PICK, RELEASE SEQ REC: CONFIG", UX_NAME, T_BG);
    } else if (AM_VP() == AM_P_DUMB && (am.page == AM_PG_GLOBAL || am.page == AM_PG_KEYS) && am.gcurve) {   /* the curve view's knobs */
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, "K1-K4 POINTS  K5 PRESET  K6 FIXED", UX_NAME, T_BG);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_GLOBAL) {     /* what the row's value does */
        uint8_t r[AM_GROWS_MAX];
        uint32_t nr = am_grows(r);
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, am_grow_hint(r[am.grow < nr ? am.grow : nr - 1u]), UX_NAME,
                   T_BG);
    } else if (AM_VP() == AM_P_DUMB && am.learn) {            /* learn: the last fader's CC large, else what to do */
        if (am.learn_f && am.learn_last >= 8u) {
            b[0] = 'F';
            b[1] = (char)('1' + am.learn_last - 8u);
            str_cpy(b + 2, " LEARN", sizeof b - 2);
            fmt_int(n, am.fcc[am.fbank][am.learn_last - 8u]);
            am_strip_big(b, "CC", n);
        } else {
            cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S,
                       am.page == AM_PG_KNOBS ? "LEARN: TURN A KNOB OR MOVE A FADER" : "LEARN: MOVE A FADER", UX_NAME,
                       T_BG);
        }
    } else if (AM_VP() == AM_P_DUMB && am.prog_ms) {
        fmt_int(n, am.prog);
        am_strip_big("PROGRAM", "", n);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_PATCH && apt.fx.show_ms) {
        am_strip_ppfaders();                            /* (faders) */
    } else if (AM_VP() == AM_P_DUMB && am.wstrip_ms) {
        am_strip_wheels();
    } else if (AM_VP() == AM_P_DUMB && am.fstrip_ms && am.page == AM_PG_KNOBS) {
        am_strip_faders();
    } else {
        am_strip_keys();
    }
    cv_blit(0, AM_STRIP_Y);
}

static void am_draw_foot(void)
{
    char b[40];
    am_pers_foot(b, sizeof b);
    cv_begin(240, AM_FOOT_H, UX_BAND);
    cv_rect(0, 0, 240, 1, UX_BANDLN);
    cv_text_in(0, CAP_IN(S, AM_FOOT_H) + 1, 240, &AF_S, b, RGB(250, 250, 250), UX_BAND);
    cv_blit(0, AM_FOOT_Y);
}

/* DAW FEEDBACK PALETTE: a value's colour, by eighths (1..7 a faint white, 8.. red .. magenta, 112.. white) */
static const uint8_t AM_FB_PAL[16][3] = {
    {40, 40, 40}, {255, 0, 0}, {255, 70, 0}, {255, 150, 0}, {255, 255, 0}, {130, 255, 0}, {0, 255, 0}, {0, 255, 110},
    {0, 255, 255}, {0, 130, 255}, {0, 0, 255}, {120, 0, 255}, {255, 0, 255}, {255, 0, 110}, {255, 180, 180},
    {255, 255, 255}};
static void am_draw_pads(void)                          /* MIDI CTRL: dim, a pad held bright; Mouse Mode: the pads set */
{
    uint32_t p;
    for (p = 0; p < PADLED_N; p++) {
        if (AM_VP() == AM_P_REMOTE && p < 16u) {        /* (stage 3) FM1 REMOTE: the FM-1's white keys, lit / dim as it
                                                         * lights them; held: orange */
            uint32_t k = am_remote_pad_key(p);
            if ((am.rpads >> p) & 1u)
                padled_set(p, 255, 60, 0);
            else if ((amp.lk >> k) & 1u)
                padled_set(p, 230, 230, 230);
            else if ((amp.dk >> k) & 1u)
                padled_set(p, 24, 24, 24);
            else
                padled_set(p, 0, 0, 0);
        } else if ((AM_ABLV() || (AM_ABL() && abl.peek)) && p < 16u) {   /* ABLETON PUSH: the script's LEDs (PARAM's pad
                                                                          * 3 on, in Mouse Mode: still) */
            uint8_t c[3];
            am_abl_pad_rgb(p, c);
            padled_set(p, c[0], c[1], c[2]);
        } else if (AM_VP() == AM_P_MCU && p < 16u) {           /* DAW MODE: the page's strip buttons / functions, the DAW's
                                                         * LEDs (a blinking one blinks) */
            uint32_t k, fn = am_mk_pad_led(am.mkpage, p, &k);
            int lit = am_mk_pad_lit(am.mkpage, p);
            const uint8_t *c = am.mkpage >= AM_MKP_SEL && am.mkpage <= AM_MKP_VIEWS ? AM_MK_PGC[(am.mkpage - AM_MKP_SEL) & 3u][p]
                               : fn ? (const uint8_t *)AM_PAD_RGB[p] : AM_MK_PADC[k];
            if (fn == 1u && !am_mk_has(k))              /* (not in this DAW: dark) */
                padled_set(p, 0, 0, 0);
            else if ((am.pads_held >> p) & 1u)
                padled_set(p, 220, 220, 220);
            else if (lit)
                padled_set(p, c[0], c[1], c[2]);
            else
                padled_set(p, c[0] / 12u, c[1] / 12u, c[2] / 12u);
        } else if (AM_VP() != AM_P_DUMB)
            padled_set(p, 0, 0, 0);
        else if (p < 16u && (am.page == AM_PG_PATCH || apt.dn)) {   /* (stage 2p) the PATCH pads, or the page map */
            uint8_t c[3];
            am_pp_pad_led(p, c);
            padled_set(p, c[0], c[1], c[2]);
        } else if (am.page == AM_PG_FX) {                 /* the FX pages: the page shown white, pages with a slot in
                                                         * their colour, empty ones dark */
            if (p == amm.fx_page)
                padled_set(p, 220, 220, 220);
            else if (p < 16u && amm.fx_set[p])
                padled_set(p, AM_PAD_RGB[p][0], AM_PAD_RGB[p][1], AM_PAD_RGB[p][2]);
            else
                padled_set(p, 0, 0, 0);
        } else if (am.page == AM_PG_MOUSE || am.page == AM_PG_PADS) {
            if (p < 16u && am_mouse_pad_set(p))         /* a saved position: the pad's colour; none: dark */
                padled_set(p, AM_PAD_RGB[p][0], AM_PAD_RGB[p][1], AM_PAD_RGB[p][2]);
            else if (am.page == AM_PG_PADS && p == am.psel)
                padled_set(p, 30, 30, 30);              /* (the pad picked, not set: a faint white) */
            else
                padled_set(p, 0, 0, 0);
        } else if (p < 16u && am_omni_eff()) {          /* OMNI / SPLIT 4 CH: the group's channels lit (on) / dim (off),
                                                         * others dark */
            if (!am_omni_in(p))
                padled_set(p, 0, 0, 0);
            else if ((am.omask >> p) & 1u)
                padled_set(p, AM_PAD_RGB[p][0], AM_PAD_RGB[p][1], AM_PAD_RGB[p][2]);
            else
                padled_set(p, AM_PAD_RGB[p][0] / 10u, AM_PAD_RGB[p][1] / 10u, AM_PAD_RGB[p][2] / 10u);
        } else if (p < 16u && AM_KX_CHORD()) {   /* CHORD: the type and the feel latched lit */
            int on = p < 8u ? p == am.kx.feel
                            : am.kx.ctype != AM_CT_DIA && (p - 8u == (am.kx.ctype == AM_CT_MIN7 ? 1u : am.kx.ctype - 1u));
            if ((am.pads_held >> p) & 1u)
                padled_set(p, 255, 255, 255);
            else if (on && p == 9u && am.kx.ctype == AM_CT_MIN7)
                padled_set(p, 255, 255, 255);           /* (MIN7: the MIN pad white) */
            else if (on)
                padled_set(p, AM_PAD_RGB[p][0], AM_PAD_RGB[p][1], AM_PAD_RGB[p][2]);
            else
                padled_set(p, AM_PAD_RGB[p][0] / 10u, AM_PAD_RGB[p][1] / 10u, AM_PAD_RGB[p][2] / 10u);
        } else if ((am.pads_held >> p) & 1u)
            padled_set(p, 255, 60, 0);
        else if (p < 16u && am.pad_fb[p] && am.fbmode != AM_FBM_OFF) {   /* the DAW's: off / dim / bright, or a colour */
            uint32_t v = am.pad_fb[p] - 1u;
            if (!v)
                padled_set(p, 0, 0, 0);
            else if (am.fbmode == AM_FBM_PALETTE)
                padled_set(p, AM_FB_PAL[v >> 3][0], AM_FB_PAL[v >> 3][1], AM_FB_PAL[v >> 3][2]);
            else if (v < 64u)
                padled_set(p, AM_PAD_RGB[p][0] / 6u, AM_PAD_RGB[p][1] / 6u, AM_PAD_RGB[p][2] / 6u);
            else
                padled_set(p, AM_PAD_RGB[p][0], AM_PAD_RGB[p][1], AM_PAD_RGB[p][2]);
        } else
            padled_set(p, 14, 3, 0);
    }
    padled_flush();
}

/* the pad page (PARA held in Mouse Mode): the pad picked and its action; the 16 pads as on the keyboard (2 x 8), a
 * pad with a saved position in its colour, the others dark; no coordinates */
static void am_draw_padpage(void)
{
    uint32_t r, c, p = am.psel;
    char t[24], v[20];
    cv_begin(240, 52, T_BG);
    str_cpy(t, "PAD ", sizeof t);
    fmt_int(t + 4, (int32_t)p + 1);
    cv_rect(8, 9, 10, 10, am_mouse_pad_set(p) ? RGB(AM_PAD_RGB[p][0], AM_PAD_RGB[p][1], AM_PAD_RGB[p][2]) : T_LINE);
    cv_text(24, CAP_IN(M, 28), &AF_M, t, RGB(250, 250, 250));
    if (am_tt.pad[p][0]) {                              /* its title after it, in the pad's colour */
        char tt[AM_TT_N];
        uint32_t k;
        int32_t x = 24 + text_w(&AF_M, t) + 8, room = 240 - 10 - x - text_w(&AF_M, AM_PA_NAME[amm.pad_act[p] % AM_PA_N]) - 8;
        str_cpy(tt, am_tt.pad[p], sizeof tt);
        for (k = str_len(tt); k > 1u && text_w(&AF_S, tt) > room; k--)
            tt[k - 1u] = 0;
        cv_text(x, CAP_IN(S, 28), &AF_S, tt, am_tt_rgb(p));
    }
    str_cpy(v, AM_PA_NAME[amm.pad_act[p] % AM_PA_N], sizeof v);
    cv_text(240 - 10 - text_w(&AF_M, v), CAP_IN(M, 28), &AF_M, v, UX_NAME);
    cv_text(24, 28 + CAP_IN(S, 22), &AF_S, am_mouse_pad_set(p) ? "POSITION SAVED" : "NO POSITION", T_MID);
    {
        const char *md = (amm.pad_act[p] & AM_PA_WIN) ? "MODE WINDOW" : "MODE ABSOLUTE";
        cv_text(240 - 10 - text_w(&AF_S, md), 28 + CAP_IN(S, 22), &AF_S, md, UX_NAME);
    }
    cv_rect(0, 51, 240, 1, T_LINE);
    cv_blit(0, AM_HEAD_H);
    for (r = 0; r < 2u; r++) {
        cv_begin(240, 56, T_BG);
        for (c = 0; c < 8u; c++) {
            uint32_t q = r * 8u + c, x = 2u + 30u * c, on = am_mouse_pad_set(q);
            uint16_t col = on ? RGB(AM_PAD_RGB[q][0], AM_PAD_RGB[q][1], AM_PAD_RGB[q][2]) : T_SURF;
            char n[4];
            cv_rect((int32_t)x, 4, 26, 48, col);
            if (q == p) {
                cv_frame((int32_t)x - 2, 2, 30, 52, RGB(250, 250, 250));
                cv_frame((int32_t)x - 1, 3, 28, 50, RGB(250, 250, 250));
            }
            fmt_int(n, (int32_t)q + 1);
            cv_text((int32_t)x + 13 - text_w(&AF_S, n) / 2, 4 + CAP_IN(S, 36), &AF_S, n, on ? RGB(0, 0, 0) : T_MID);
            if (am_tt.pad[q][0]) {                          /* a title: its first characters that fit, the pad's colour */
                char tt[AM_TT_N];
                uint32_t k;
                str_cpy(tt, am_tt.pad[q], sizeof tt);
                for (k = str_len(tt); k > 1u && text_w(&AF_S, tt) > 24; k--)
                    tt[k - 1u] = 0;
                cv_text((int32_t)x + 13 - text_w(&AF_S, tt) / 2, 4 + 30 + CAP_IN(S, 16), &AF_S, tt, on ? RGB(0, 0, 0) : am_tt_rgb(q));
            } else if (amm.pad_act[q] & AM_PA_WIN)          /* the W badge: a WINDOW pad */
                cv_text((int32_t)x + 13 - text_w(&AF_S, "W") / 2, 4 + 30 + CAP_IN(S, 16), &AF_S, "W", on ? RGB(0, 0, 0) : UX_NAME);
        }
        cv_blit(0, AM_HEAD_H + 56 + 56 * (int32_t)r);
    }
}

/* ---- the PATCH pages (MIDI CTRL): the 8 knobs as two short rows (K1..K4, K5..K8: the label and the title, or what
 * it does), the page's 16 pads under them as a 4 x 4 grid of rounded cards down to the footer (the strip's room; its
 * lines go to the footer, am_pp_foot). A pad card is the colour its LED shows (am_pp_pad_led: its colour, white while
 * held or on, the page map while PATCH is held), outlined when empty, framed white when pressed last; its number, its
 * title or what it does (the map: the page's name). A knob turned: its card only (lit while turned), no view over
 * the page. PATCH + OCT+: the knobs big, the pads small (am_draw_kgrid), PATCH + OCT-: the page again. Only what changed is drawn. ---- */
#define AM_PPK_Y 23                                     /* knob rows: y 23 and 44, 20 high */
#define AM_PPK_H 20
#define AM_PPP_Y 67                                     /* pad rows: y 67, 105, 143, 181: 38 a row, the card 35 */
#define AM_PPP_H 38
#define AM_PPP_CH 35
typedef struct {
    uint8_t rgb[3], sel, act;
    char n[16];                                         /* the title, or (act) what it does; the map: the page's name */
} am_ppshow_t;
static am_card_t am_ppk_shown[8];
static am_ppshow_t am_ppp_shown[16];
static uint8_t am_pp_shown_ok;                          /* bit per row: knob rows 0, 1; pad rows 2..5 */
static void am_pp_view(uint32_t p, am_ppshow_t *s)
{
    memset(s, 0, sizeof *s);
    am_pp_pad_led(p, s->rgb);
    if (apt.dn) {                                       /* the map: pad n is page n, its name */
        str_cpy(s->n, am_tt.ppage[p], sizeof s->n);
        return;
    }
    s->sel = (uint8_t)(apt.lastp == p + 1u);
    am_pp_title(apt.page, p, s->n);
    if (!s->n[0] && apt.pg[apt.page].pad[p].t) {
        am_pp_pad_does(&apt.pg[apt.page].pad[p], s->n, sizeof s->n);
        s->act = 1;
    }
}
static void am_draw_pp_knobs(uint32_t r, const am_card_t *c)
{
    uint32_t k;
    cv_begin(240, AM_PPK_H, T_BG);
    for (k = 0; k < 4u; k++) {
        uint32_t i = r * 4u + k;
        const am_card_t *q = &c[i];
        int32_t x = AM_CARD_X(k), w = AM_CARD_W;
        int hot = q->hot && !q->dim;
        uint16_t bg = hot ? BK_COL[i & 3u] : T_SURF;
        uint16_t mc = hot ? RGB(0, 0, 0) : q->title[0] ? (q->tcol ? q->tcol : BK_COL[i & 3u]) : UX_NAME;
        char t[16];
        cv_rect(x, 0, w, AM_PPK_H, bg);
        if (q->dim) {                                   /* empty: "K5" in grey */
            cv_text(x + 4, CAP_IN(S, AM_PPK_H), &AF_S, q->label, T_DIM);
        } else {                                        /* set: its title, or what it does, the whole width (the
                                                         * column says which knob; the big view names it) */
            text_fit(t, sizeof t, q->title[0] ? q->title : q->val, &AF_S, w - 6);
            cv_text_in(x, CAP_IN(S, AM_PPK_H), w, &AF_S, t, mc, bg);
        }
        cv_frame(x, 0, w, AM_PPK_H, T_LINE);
    }
    cv_blit(0, (uint32_t)(AM_PPK_Y + (AM_PPK_H + 1) * (int32_t)r));
}
/* (pads text) bold: each pixel of the rows y0 .. y1 - 1, columns x0 + 1 .. x1, takes its left neighbour's colour when
 * that one is more ink (darker for black text, lighter for white): the strokes 1 px wider, the edges still smooth */
static uint32_t am_lum565(uint16_t p)
{
    uint32_t c = swap16(p);
    return 2u * 299u * (c >> 11) + 587u * ((c >> 5) & 63u) + 2u * 114u * (c & 31u);
}
static void am_embolden(int32_t x0, int32_t x1, int32_t y0, int32_t y1, int dark)
{
    int32_t x, y;
    if (cv_mag != 1u || x0 < 0) return;
    if (y0 < 0) y0 = 0;
    if (y1 > (int32_t)cv_h) y1 = (int32_t)cv_h;
    if (x1 >= (int32_t)cv_w) x1 = (int32_t)cv_w - 1;
    for (y = y0; y < y1; y++) {
        uint16_t *row = cv_px + (uint32_t)y * cv_w;
        for (x = x1; x > x0; x--) {
            uint32_t a = am_lum565(row[x]), b = am_lum565(row[x - 1]);
            if (dark ? b < a : b > a) row[x] = row[x - 1];
        }
    }
}
static void am_draw_pp_pads(uint32_t r, const am_ppshow_t *v)
{

    uint32_t c;
    cv_begin(240, AM_PPP_H, T_BG);
    for (c = 0; c < 4u; c++) {
        uint32_t q = r * 4u + c;
        int32_t x = AM_CARD_X(c), w = AM_CARD_W, h = AM_PPP_CH, in = v[q].sel ? 2 : 1;
        int on = v[q].rgb[0] | v[q].rgb[1] | v[q].rgb[2];
        uint16_t col = on ? RGB(v[q].rgb[0], v[q].rgb[1], v[q].rgb[2]) : T_SURF;
        /* the text: black on a light pad, white on a dark one (its luminance), bold (am_embolden) */
        uint32_t lum = (299u * v[q].rgb[0] + 587u * v[q].rgb[1] + 114u * v[q].rgb[2]) / 1000u;
        uint16_t ink = lum >= 110u ? RGB(0, 0, 0) : RGB(250, 250, 250);
        uint16_t tc = on ? ink : T_MID;
        uint16_t ring = v[q].sel ? RGB(250, 250, 250) : on ? col : RGB(120, 120, 124);
        char n[4], t[16];
        cv_rrect(x, 0, w, h, -7, ring, T_BG);           /* (-r: rounded in every style) */
        if (v[q].sel || !on)
            cv_rrect(x + in, in, w - 2 * in, h - 2 * in, -6, col, ring);
        fmt_int(n, (int32_t)q + 1);
        cv_text(x + 6, 4 - AF_S_CAP_Y, &AF_S, n, tc);
        if (v[q].n[0]) {                                /* the larger font whenever it fits (what it does too) */
            const aafont_t *f = text_w(&AF_M, v[q].n) + 1 <= w - 6 ? &AF_M : &AF_S;
            uint16_t ic = on ? ink : v[q].act ? T_MID : RGB(250, 250, 250);
            int32_t ty = f == &AF_M ? 18 - AF_M_CAP_Y : 21 - AF_S_CAP_Y;
            text_fit(t, sizeof t, v[q].n, f, w - 7);
            cv_text_in(x, ty, w, f, t, ic, col);
            if (on) {                                   /* bold: each stroke 1 px wider (the capitals' band, descenders) */
                int32_t cy = ty + (f == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y);
                am_embolden(x + in + 2, x + w - in - 3, cy - 1, cy + (f == &AF_M ? AF_M_CAP_H : AF_S_CAP_H) + 3, ink == RGB(0, 0, 0));
            }

        }

    }
    cv_blit(0, (uint32_t)(AM_PPP_Y + AM_PPP_H * (int32_t)r));
}
/* (faders) a fader moved, the wheel bent on a PATCH page: over the knob rows (240 x 41), the strip's view (the faders,
 * the wheels); gone: the knob rows again */
static void am_draw_pp_over(void)
{
    cv_begin(240, 2 * AM_PPK_H + 1, T_BG);
    if (apt.fx.show_ms)
        am_strip_ppfaders();
    else
        am_strip_wheels();
    cv_frame(0, 0, 240, 2 * AM_PPK_H + 1, UX_BANDLN);
    cv_blit(0, AM_PPK_Y);
}
static void am_draw_patch(int all)
{
    am_card_t now[8];
    uint32_t r, i;
    am_pp_cards(now);
    if (apt.fx.show_ms || am.wstrip_ms) {
        am_draw_pp_over();
        am_pp_shown_ok &= (uint8_t)~3u;                 /* (the knob rows: drawn again after) */
    } else {
        for (r = 0; r < 2u; r++) {
            int same = !all && ((am_pp_shown_ok >> r) & 1u);
            for (i = r * 4u; same && i < r * 4u + 4u; i++)
                same = am_card_same(&now[i], &am_ppk_shown[i]);
            if (!same) {
                am_draw_pp_knobs(r, now);
                for (i = r * 4u; i < r * 4u + 4u; i++)
                    am_ppk_shown[i] = now[i];
                am_pp_shown_ok |= (uint8_t)(1u << r);
            }
        }
    }
    {
        am_ppshow_t v[16];
        for (i = 0; i < 16u; i++)
            am_pp_view(i, &v[i]);
        for (r = 0; r < 4u; r++)
            if (all || !((am_pp_shown_ok >> (2u + r)) & 1u) ||
                memcmp(&v[r * 4u], &am_ppp_shown[r * 4u], 4u * sizeof v[0])) {
                am_draw_pp_pads(r, v);
                memcpy(&am_ppp_shown[r * 4u], &v[r * 4u], 4u * sizeof v[0]);
                am_pp_shown_ok |= (uint8_t)(4u << r);
            }
    }
}

/* PATCH + OCT+: the 8 knobs big under the header, the knob cards of the main page (am_knob.c, the BANNER metal knob:
 * its title or K1..K8, a CC's value and CC, or what it does with an endless needle), and the page's 16 pads small
 * under them, two rows of 8 (pad 1 top left, 9 below it) down to the bottom of the screen: no strip, no footer. A
 * pad is the colour its LED shows (am_pp_view), outlined when empty, framed white when pressed last. Only what
 * changed is drawn (a turn: that card alone; an LED: its row of pads) */
#define AM_KG_PY 192                                    /* pad rows: y 192 and 216, 24 a row, the pad 22 */
#define AM_KG_PH 24
#define AM_KG_PCH 22
#define AM_KG_PX(c) (3 + (int32_t)(c) * 236 / 8)        /* (columns 0, 2, 4, 6 on the knob cards' edges) */
static am_card_t am_kg_shown[8];
static am_ppshow_t am_kgp_shown[16];
static uint8_t am_kg_ok;                                /* bit per card */
static uint8_t am_kgp_ok;                               /* bit per pad row */
static uint32_t am_kg_drawn, am_kgp_drawn;              /* (the tests) cards, pad rows drawn */
static void am_draw_kg_pads(uint32_t r, const am_ppshow_t *v)
{
    uint32_t c;
    cv_begin(240, AM_KG_PH, T_BG);
    for (c = 0; c < 8u; c++) {
        uint32_t q = r * 8u + c;
        int32_t x = AM_KG_PX(c), w = AM_KG_PX(c + 1u) - x - 2, h = AM_KG_PCH, in = v[q].sel ? 2 : 1;
        int on = v[q].rgb[0] | v[q].rgb[1] | v[q].rgb[2];
        uint16_t col = on ? RGB(v[q].rgb[0], v[q].rgb[1], v[q].rgb[2]) : T_SURF;
        uint16_t ring = v[q].sel ? RGB(250, 250, 250) : on ? col : RGB(120, 120, 124);
        cv_rrect(x, 0, w, h, -4, ring, T_BG);
        if (v[q].sel || !on)
            cv_rrect(x + in, in, w - 2 * in, h - 2 * in, -3, col, ring);
        if (AM_ABL() && v[q].n[0])                      /* (a PATCH page's small pads: no text) */
            cv_text_in(x, CAP_IN(S, h), w, &AF_S, v[q].n,
                       v[q].rgb[0] * 3u + v[q].rgb[1] * 6u + v[q].rgb[2] >= 750u ? RGB(0, 0, 0) : RGB(250, 250, 250), col);
    }
    cv_blit(0, (uint32_t)(AM_KG_PY + AM_KG_PH * (int32_t)r));
    am_kgp_drawn++;
}
/* ABLETON PUSH's tempo: no knob, its name and the number as big as the card takes; a tenth smaller under it */
static void am_draw_tempo(const am_card_t *c)
{
    char n[16], *d;
    int32_t y = 46;
    uint16_t tc = c->dim ? T_DIM : T_TEXT;
    cv_text_in(0, 11 - AF_S_CAP_H / 2 - AF_S_CAP_Y, AM_CARD_W, &AF_S, c->title[0] ? c->title : c->label, tc, T_SURF);
    str_cpy(n, c->val, sizeof n);
    for (d = n; *d && *d != '.'; d++)
        ;
    if (*d && d[1] == '0')
        *d = 0;
    if (*d && text_w(&AF_L, n) > AM_CARD_W - 4) {
        cv_text_in(0, 68 - AF_M_CAP_H / 2 - AF_M_CAP_Y, AM_CARD_W, &AF_M, d, tc, T_SURF);
        *d = 0;
        y = 42;
    }
    cv_text_in(0, y - AF_L_CAP_H / 2 - AF_L_CAP_Y, AM_CARD_W, &AF_L, n, tc, T_SURF);
}
/* ABLETON PUSH's PEDAL SETUP: flat boxes, no knob (not a parameter): the name small on top, the value big (the
 * unit small under it); the action and the mode cyan / amber, Live's states lit (green, red, ..) when on */
static void am_draw_pbox(uint32_t i, const am_card_t *c)
{
    static const uint8_t COL[8][3] = {{0, 200, 255}, {255, 140, 0}, {40, 210, 60}, {240, 40, 40},
                                      {240, 40, 120}, {240, 90, 40}, {255, 200, 0}, {150, 110, 255}};
    int lit = !c->dim, sel = i < 2u;
    uint16_t bg = lit ? RGB(COL[i][0], COL[i][1], COL[i][2]) : T_SURF;
    uint16_t tc = lit ? RGB(0, 0, 0) : T_DIM, lc = lit ? RGB(0, 0, 0) : T_MID;
    const aafont_t *f = text_w(&AF_L, c->val) <= AM_CARD_W - 6 ? &AF_L : text_w(&AF_M, c->val) <= AM_CARD_W - 6 ?
                        &AF_M : &AF_S;
    int32_t ch = f == &AF_L ? AF_L_CAP_H : f == &AF_M ? AF_M_CAP_H : AF_S_CAP_H;
    int32_t cy = f == &AF_L ? AF_L_CAP_Y : f == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y;
    int32_t y = (c->unit[0] ? 44 : 50) - ch / 2;
    cv_rect(0, 0, AM_CARD_W, AM_CARD_H, T_BG);
    cv_rect(1, 1, AM_CARD_W - 2, AM_CARD_H - 2, bg);
    cv_text_in(0, 12 - AF_S_CAP_H / 2 - AF_S_CAP_Y, AM_CARD_W, &AF_S, c->label, lc, bg);
    cv_text_in(0, y - cy, AM_CARD_W, f, c->val, sel && !lit ? RGB(250, 250, 250) : tc, bg);
    if (c->unit[0])
        cv_text_in(0, 72 - AF_S_CAP_H / 2 - AF_S_CAP_Y, AM_CARD_W, &AF_S, c->unit, lc, bg);
    cv_frame(0, 0, AM_CARD_W, AM_CARD_H, lit ? bg : T_LINE);
}
static void am_kg_paint(int all, const am_card_t *now, const am_ppshow_t *v)
{
    uint32_t i, r;
    for (i = 0; now && i < 8u; i++) {                   /* (0: the pads alone) */
        const am_card_t *c = &now[i];
        if (!all && ((am_kg_ok >> i) & 1u) && am_card_same(c, &am_kg_shown[i]))
            continue;
        cv_begin(AM_CARD_W, AM_CARD_H, T_BG);
        cv_rect(0, 0, AM_CARD_W, AM_CARD_H, T_SURF);
        bk_endless = (uint8_t)(c->kind == AM_CK_ENDLESS);
        bk_cc = c->cc;
        if (AM_ABL() && abl.pset)
            am_draw_pbox(i, c);
        else if (AM_ABL() && am_abl_ctl(i)->cc == AM_AC_DTEMPO)
            am_draw_tempo(c);
        else
            draw_knob_banner(i, c->title[0] ? c->title : c->label, c->val, c->unit, c->dim ? T_DIM : T_TEXT, c->ratio);
        bk_endless = 0;
        bk_cc = 0;
        cv_frame(0, 0, AM_CARD_W, AM_CARD_H, T_LINE);
        if (AM_ABL() && !abl.pset && abl.page == AM_ABP_DEVICE && c->hot)   /* (PARAM: a LEARN'd knob: a dot) */
            cv_rrect(AM_CARD_W - 9, 3, 6, 6, -3, RGB(0, 200, 255), T_SURF);
        cv_blit((uint32_t)AM_CARD_X(i & 3u), (uint32_t)AM_CARD_Y(i >> 2));
        am_kg_shown[i] = *c;
        am_kg_ok |= (uint8_t)(1u << i);
        am_kg_drawn++;
    }
    for (r = 0; r < 2u; r++)
        if (all || !((am_kgp_ok >> r) & 1u) || memcmp(&v[r * 8u], &am_kgp_shown[r * 8u], 8u * sizeof v[0])) {
            am_draw_kg_pads(r, v);
            memcpy(&am_kgp_shown[r * 8u], &v[r * 8u], 8u * sizeof v[0]);
            am_kgp_ok |= (uint8_t)(1u << r);
        }
}
static void am_draw_kgrid(int all)
{
    am_card_t now[8];
    am_ppshow_t v[16];
    uint32_t i;
    am_pp_kcards(now);
    for (i = 0; i < 16u; i++)
        am_pp_view(i, &v[i]);
    am_kg_paint(all, now, v);
}

/* ---- ABLETON PUSH: page 1 the knobs' names in two short rows, Live's box (4 scenes x 4 tracks; the two rows the pads
 * play framed white, the others darker), the control pads 5-8 and 13-16 very short under it, to the bottom of the
 * screen; page 3 the mixer, pages 2, 4, 5 the knobs big, over the 16 pads small ---- */
#define AM_ABG_Y 67                                     /* clip rows: y 67, 100, 133, 166: 33 a row, the card 31 */
#define AM_ABG_H 33
#define AM_ABC_Y 200                                    /* control rows: y 200 and 220: 20 a row, the card 18 */
#define AM_ABC_H 20
static am_ppshow_t am_abl_shown[24];                    /* 16 clips, 8 controls */
static void am_draw_abl_row(uint32_t r, const am_ppshow_t *v)
{
    uint32_t c;
    int32_t rh = r < 4u ? AM_ABG_H : AM_ABC_H, h = rh - 2, rad = r < 4u ? 7 : 5;
    cv_begin(240, (uint32_t)rh, T_BG);
    for (c = 0; c < 4u; c++) {
        const am_ppshow_t *q = &v[r * 4u + c];
        int32_t x = AM_CARD_X(c), w = AM_CARD_W, in = q->sel ? 2 : 1;
        int bright = q->rgb[0] * 3u + q->rgb[1] * 6u + q->rgb[2] >= 750u;
        uint16_t col = q->rgb[0] | q->rgb[1] | q->rgb[2] ? RGB(q->rgb[0], q->rgb[1], q->rgb[2]) : T_SURF;
        uint16_t ring = q->sel ? RGB(250, 250, 250) : r < 4u ? RGB(70, 70, 74) : RGB(120, 120, 124);
        const aafont_t *f = r < 4u && text_w(&AF_M, q->n) <= w - 8 ? &AF_M : &AF_S;
        cv_rrect(x, 0, w, h, -rad, ring, T_BG);
        cv_rrect(x + in, in, w - 2 * in, h - 2 * in, -(rad - 1), col, ring);
        cv_text_in(x, f == &AF_M ? CAP_IN(M, h) : CAP_IN(S, h), w, f, q->n,
                   r < 4u && !q->sel ? RGB(190, 190, 190) : bright ? RGB(0, 0, 0) : RGB(250, 250, 250), col);
    }
    cv_blit(0, (uint32_t)(r < 4u ? AM_ABG_Y + AM_ABG_H * (int32_t)r : AM_ABC_Y + AM_ABC_H * (int32_t)(r - 4u)));
}
/* page 1, the pads as notes (PATCH): two rows of 8, as the pads lie, with Live's note names (36 = C1) */
#define AM_ABD_H 86
static void am_draw_abl_drums(uint32_t r, const am_ppshow_t *v)
{
    uint32_t c;
    cv_begin(240, AM_ABD_H, T_BG);
    for (c = 0; c < 8u; c++) {
        const am_ppshow_t *q = &v[r * 8u + c];
        int32_t x = AM_KG_PX(c), w = AM_KG_PX(c + 1u) - x - 2, h = AM_ABD_H - 2;
        uint16_t col = RGB(q->rgb[0], q->rgb[1], q->rgb[2]);
        cv_rrect(x, 0, w, h, -6, RGB(170, 90, 210), T_BG);
        cv_rrect(x + 1, 1, w - 2, h - 2, -5, col, RGB(170, 90, 210));
        cv_text_in(x, CAP_IN(S, h), w, &AF_S, q->n, q->rgb[1] > 100u ? RGB(0, 0, 0) : RGB(250, 250, 250), col);
    }
    cv_blit(0, (uint32_t)(AM_ABG_Y + AM_ABD_H * (int32_t)r));
}
/* page 3, the mixer: a channel strip for each of the box's tracks, as Live's: the volume in dB (the pan for a second
 * after its knob moved), left the pan knob, the track's number (orange: not muted), S, the arm dot; right the fader's
 * arrow, the level, the fader's scale (Live's is 40 dB over its whole travel down to -18, +6 at the top). The selected
 * track's strip is framed white. A level that changed draws its bar alone */
#define AM_MX_H 169
#define AM_MX_Y0 160                                    /* the fader at 0; 130 px up to 127 */
#define AM_MX_Y(v) (AM_MX_Y0 - (int32_t)(v) * 130 / 127)
#define AM_MX_MX 30                                     /* the level bar: x, its width */
#define AM_MX_MW 7
typedef struct {
    char top[10], num[5];
    uint8_t ok, vol, pan, mute, solo, arm, sel;
} am_mx_t;
static am_mx_t am_mx_shown[4];
static uint16_t am_mx_level[4];                         /* the left level drawn | the right's << 8 */
static uint32_t am_mx_drawn, am_mx_bars;                /* (the tests) strips, bars drawn */
/* the levels as Push's own mixer shows them: left and right, two bars 3 wide, 1 apart; green to 0 dB (108, the fader's
 * mark), red over it, 2 dark rows between; Live's values as sent (its meters' own rise and fall) */
static void am_mx_bar(int32_t x, int32_t y, uint32_t v) /* the left level | the right's << 8: y = its top on the canvas */
{
    uint32_t k;
    cv_rect(x, y, AM_MX_MW, 130, RGB(15, 15, 15));
    for (k = 0; k < 2u; k++) {
        int32_t l = (int32_t)(k ? v >> 8 & 127u : v & 127u) * 130 / 127, z = 108 * 130 / 127, bx = x + (int32_t)k * 4;
        cv_rect(bx, y + 130 - (l < z ? l : z), 3, l < z ? l : z, RGB(0, 255, 42));
        if (l > z + 2)
            cv_rect(bx, y + 130 - l, 3, l - z - 2, RGB(255, 0, 0));
    }
}
static void am_mx_pan(int32_t cx, int32_t cy, int32_t v, int ok)      /* the arc from the top, the needle */
{
    static const int16_t SN[17] = {0, 40, 79, 116, 150, 181, 207, 228, 243, 253, 256, 253, 243, 228, 207, 181, 150};
    static const int16_t CS[17] = {256, 253, 243, 228, 207, 181, 150, 116, 79, 40, 0, -40, -79, -116, -150, -181, -207};
    int32_t i, d = v - 64, n = d < 0 ? -d : d, s = 0, c = 256;
    cv_rrect(cx - 10, cy - 10, 21, 21, -10, RGB(70, 72, 74), T_SURF);
    cv_rrect(cx - 7, cy - 7, 15, 15, -7, RGB(24, 26, 26), RGB(70, 72, 74));
    for (i = 0; i <= n; i++) {                          /* 64 steps: 135 degrees, 15 of the table's */
        int32_t q = i * 15, k = q >> 6, f = q & 63;
        s = SN[k] + (SN[k + 1] - SN[k]) * f / 64;
        c = CS[k] + (CS[k + 1] - CS[k]) * f / 64;
        if (d < 0)
            s = -s;
        if (ok && n)
            cv_line(cx + s * 8 / 256, cy - c * 8 / 256, cx + s * 10 / 256, cy - c * 10 / 256, BK_COL[3]);
    }
    cv_line_t(cx, cy, cx + s * 8 / 256, cy - c * 8 / 256, ok ? RGB(250, 250, 250) : T_DIM, 2);
}
static void am_mx_btn(int32_t y, const char *t, int on, uint16_t col)
{
    uint16_t bg = on ? col : RGB(44, 46, 48);
    cv_rrect(3, y, 19, 32, -4, bg, T_SURF);
    if (t)
        cv_text_in(3, y + CAP_IN(S, 32), 19, &AF_S, t, on ? RGB(0, 0, 0) : RGB(190, 190, 190), bg);
    else
        cv_rrect(8, y + 11, 9, 9, -4, on ? RGB(0, 0, 0) : RGB(120, 120, 124), bg);
}
static void am_draw_strip_mx(uint32_t i, const am_mx_t *m, uint32_t level)
{
    static const struct { uint8_t v; char n[3]; } TK[6] = {{127, ""}, {108, "0"}, {89, "6"}, {70, "12"}, {51, "18"}, {0, ""}};
    uint32_t k;
    int32_t y;
    cv_begin(AM_CARD_W, AM_MX_H, T_BG);
    cv_rect(0, 0, AM_CARD_W, AM_MX_H, T_SURF);
    cv_rrect(3, 3, AM_CARD_W - 6, 17, -5, RGB(4, 6, 5), T_SURF);
    cv_text_in(3, 3 + CAP_IN(S, 17), AM_CARD_W - 6, &AF_S, m->top, m->ok ? T_TEXT : T_DIM, RGB(4, 6, 5));
    am_mx_pan(12, 36, m->ok ? m->pan : 64, m->ok);
    if (m->ok) {
        am_mx_btn(54, m->num, !m->mute, RGB(255, 160, 50));
        am_mx_btn(90, "S", m->solo, RGB(40, 150, 255));
        am_mx_btn(126, 0, m->arm, RGB(255, 40, 40));
    }
    am_mx_bar(AM_MX_MX, AM_MX_Y0 - 130, level);
    for (k = 0; k < 6u; k++) {
        y = AM_MX_Y(TK[k].v);
        cv_rect(AM_MX_MX + AM_MX_MW + 1, y, 2, 1, T_MID);
        if (TK[k].n[0])
            cv_text(AM_MX_MX + AM_MX_MW + 4, y - AF_S_CAP_H / 2 - AF_S_CAP_Y, &AF_S, TK[k].n, T_MID);
    }
    if (m->ok) {                                        /* the arrow: its tip on the bar */
        y = AM_MX_Y(m->vol);
        for (k = 0; k < 8u; k++)
            cv_rect(AM_MX_MX - 1 - (int32_t)k, y - (int32_t)k * 3 / 4, 1, 2 * ((int32_t)k * 3 / 4) + 1, RGB(250, 250, 250));
    }
    cv_frame(0, 0, AM_CARD_W, AM_MX_H, m->sel ? RGB(250, 250, 250) : T_LINE);
    cv_blit((uint32_t)AM_CARD_X(i), (uint32_t)AM_CARD_Y(0));
    am_mx_drawn++;
}
static void am_draw_mixer(int all)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        am_mx_t m;
        uint32_t level = 0;
        const am_abl_ctl_t *pan = am_abl_ctl(4u + i);
        memset(&m, 0, sizeof m);
        m.ok = (uint8_t)am_abl_avail(pan);
        if (m.ok) {
            m.vol = abl.v[AM_AC_VOL + i];
            m.pan = abl.v[AM_AC_PAN + i];
            m.mute = abl.v[AM_AC_MUTE + i];
            m.solo = abl.v[AM_AC_SOLO + i];
            m.arm = abl.v[AM_AC_ARM + i];
            m.sel = abl.v[AM_AC_TRACK] == (uint32_t)abl.v[AM_AC_BOX] + i;
            level = abl.v[AM_AC_METER + i] | (uint32_t)(abl.stereo ? abl.mr[i] : abl.v[AM_AC_METER + i]) << 8;
            fmt_int(m.num, (int32_t)abl.v[AM_AC_BOX] + 1 + (int32_t)i);
        }
        am_abl_text(abl.say && abl.say->cc == pan->cc ? pan : am_abl_ctl(i), m.top);
        if (all || !((am_kg_ok >> i) & 1u) || memcmp(&m, &am_mx_shown[i], sizeof m)) {
            am_draw_strip_mx(i, &m, level);
            am_mx_shown[i] = m;
            am_kg_ok |= (uint8_t)(1u << i);
        } else if (level != am_mx_level[i]) {
            cv_begin(AM_MX_MW, 130, T_BG);
            am_mx_bar(0, 0, level);
            cv_blit((uint32_t)(AM_CARD_X(i) + AM_MX_MX), (uint32_t)(AM_CARD_Y(0) + AM_MX_Y0 - 130));
            am_mx_bars++;
        }
        am_mx_level[i] = (uint16_t)level;
    }
}
static void am_draw_abl(int all)
{
    am_card_t now[8];
    am_ppshow_t v[24];
    uint32_t i, k, r;
    am_abl_cards(now);
    memset(v, 0, sizeof v);
    if (abl.page != AM_ABP_CLIPS || abl.pset) {         /* (PEDAL SETUP: the knob grid, its pads) */
        for (i = 0; i < 16u; i++) {
            am_abl_pad_rgb(i, v[i].rgb);
            am_abl_small_text(i, v[i].n, sizeof v[i].n);
        }
        if (abl.page == AM_ABP_TRACKS && !abl.pset)
            am_draw_mixer(all);
        am_kg_paint(all, abl.page == AM_ABP_TRACKS && !abl.pset ? 0 : now, v);
        return;
    }
    for (i = 0; i < 16u && abl.drums; i++) {
        am_abl_pad_rgb(i, v[i].rgb);
        am_note_name(v[i].n, am_abl_note(i) - 12u);     /* (Live's octaves: one below am_note_name's) */
    }
    for (i = 0; i < 16u && !abl.drums; i++) {
        uint32_t row = (i >> 2) - abl.v[AM_AC_ACTIVE];
        v[i].sel = (uint8_t)(abl.linked && row < 2u);
        str_cpy(v[i].n, am_abl_clip_text(am_abl_clip(i)), sizeof v[i].n);
        if (v[i].sel) {
            am_abl_pad_rgb(row * 8u + (i & 3u), v[i].rgb);
        } else {
            am_abl_clip_rgb(am_abl_clip(i), v[i].rgb);
            for (k = 0; k < 3u; k++)
                v[i].rgb[k] = (uint8_t)(v[i].rgb[k] * 2u / 5u);
        }
    }
    for (i = 0; i < 8u && !abl.drums; i++) {
        am_abl_pad_rgb((i >> 2) * 8u + 4u + (i & 3u), v[16u + i].rgb);
        am_abl_ctl_text(i, v[16u + i].n, sizeof v[0].n);
    }
    for (r = 0; r < 2u; r++) {
        int same = !all && ((am_pp_shown_ok >> r) & 1u);
        for (i = r * 4u; same && i < r * 4u + 4u; i++)
            same = am_card_same(&now[i], &am_ppk_shown[i]);
        if (!same) {
            am_draw_pp_knobs(r, now);
            memcpy(&am_ppk_shown[r * 4u], &now[r * 4u], 4u * sizeof now[0]);
            am_pp_shown_ok |= (uint8_t)(1u << r);
        }
    }
    for (r = 0; r < 2u && abl.drums; r++)
        if (all || !((am_pp_shown_ok >> (2u + r)) & 1u) || memcmp(&v[r * 8u], &am_abl_shown[r * 8u], 8u * sizeof v[0])) {
            am_draw_abl_drums(r, v);
            memcpy(&am_abl_shown[r * 8u], &v[r * 8u], 8u * sizeof v[0]);
            am_pp_shown_ok |= (uint8_t)(4u << r);
        }
    for (r = 0; r < 6u && !abl.drums; r++)
        if (all || !((am_pp_shown_ok >> (2u + r)) & 1u) || memcmp(&v[r * 4u], &am_abl_shown[r * 4u], 4u * sizeof v[0])) {
            am_draw_abl_row(r, v);
            memcpy(&am_abl_shown[r * 4u], &v[r * 4u], 4u * sizeof v[0]);
            am_pp_shown_ok |= (uint8_t)(4u << r);
        }
}

/* ---- Mouse Mode, fader 3 / 4 moved: the volume alone on the whole screen (BANNER style) until AM_VOL_SHOW_MS
 * without a move: "SYSTEM VOL" / "INPUT VOL", the level big, a horizontal fader (the fill the level, the cap where
 * the fader stands: grey and the level marked in yellow until it takes over), what is going on under it. Drawn as two
 * 240 x 120 canvases (CV_MAX), only when what it shows changes. The text: the existing faces at 2 .. 3 times their
 * size (gfx.c cv_mag), L when it has every glyph, as ui_xl.c does ---- */
static int am_l_has(const char *s)
{
    for (; *s; s++)
        if (glyph_at(&AF_L, fold(&AF_L, (uint8_t)*s)) < 0)
            return 0;
    return 1;
}
static void am_big_text(int32_t x0, int32_t w, int32_t y, int32_t h, const char *s, uint32_t maxmag, uint16_t fg,
                        uint16_t bg)
{
    const aafont_t *f = am_l_has(s) ? &AF_L : &AF_M;
    int32_t b[4], iw, cy = f == &AF_L ? AF_L_CAP_Y : AF_M_CAP_Y, ch = f == &AF_L ? AF_L_CAP_H : AF_M_CAP_H;
    uint32_t m = maxmag;
    text_ink(f, s, b);
    iw = b[2] > b[0] ? b[2] - b[0] : 0;
    while (m > 1u && (iw * (int32_t)m > w || ch * (int32_t)m > h))
        m--;
    cv_mag = (uint8_t)m;
    cv_text_on(x0 + (w - iw * (int32_t)m) / 2 - b[0] * (int32_t)m, y - cy * (int32_t)m, f, s, fg, bg);
    cv_mag = 1;
}
/* the takeover screen: Mouse Mode's volume faders, a PATCH page's faders, its pitch bend, its pedal. The whole screen: a
 * header, a name, a big value, a bar (a level with the mark to reach and the fader's cap; or from the centre; or the
 * pedal's box), a hint. Drawn again only when what it shows changed (no flicker) */
typedef struct {
    char head[24], name[20], val[14], hint[32];
    uint16_t vcol, fcol, ccol, hcol;
    int16_t fill, mark, cap;                            /* pixels: the fill's width (from the centre: signed), the mark's
                                                         * and the cap's x (-1 none) */
    uint8_t bar, down;                                  /* 0 a level, 1 from the centre, 2 the pedal (down) */
} am_take_t;
static am_take_t am_tshown;
static uint8_t am_tshown_ok;
#define AM_TK_X0 20
#define AM_TK_BW 200
static void am_vol_view(am_take_t *s)
{
    uint32_t w = amm.vshow == 2u ? 1u : 0u, f = w ? 2u : 3u, lv = amm.vol[w], cap = am.fphys[f];
    uint32_t pick = (amm.vpick >> w) & 1u, ok = amm.linked && !amm.vnone[w];
    memset(s, 0, sizeof *s);
    str_cpy(s->head, "MOUSE MODE", sizeof s->head);
    str_cpy(s->name, w ? "INPUT VOL" : "SYSTEM VOL", sizeof s->name);
    if (!amm.linked) {
        str_cpy(s->val, w ? "--" : amm.ccn > 0 || (amm.cckey && amm.ccn >= 0) ? "VOL +" : "VOL -", sizeof s->val);
        str_cpy(s->hint, w ? "INPUT VOL (NO HELPER)" : "VOL (NO HELPER): VOLUME KEYS", sizeof s->hint);
    } else if (amm.vnone[w]) {
        str_cpy(s->val, "--", sizeof s->val);
        str_cpy(s->hint, w ? "NO INPUT DEVICE" : "NO OUTPUT DEVICE", sizeof s->hint);
    } else {
        if (lv <= 100u) {
            fmt_int(s->val, (int32_t)lv);
            str_cpy(s->val + str_len(s->val), "%", sizeof s->val - str_len(s->val));
        } else {
            str_cpy(s->val, "--", sizeof s->val);
        }
        str_cpy(s->hint, pick ? (w ? "FADER 3: WINDOWS INPUT" : "FADER 4: WINDOWS OUTPUT") : "MOVE THE FADER TO THE MARK",
                sizeof s->hint);
    }
    s->vcol = ok ? (pick ? RGB(250, 250, 250) : RGB(170, 170, 170)) : T_MID;
    s->fill = amm.linked && lv <= 100u && lv * AM_TK_BW / 100u >= 12u ? (int16_t)(lv * AM_TK_BW / 100u) : -1;
    s->fcol = pick ? BK_COL[w ? 2 : 3] : RGB(110, 110, 110);
    s->mark = amm.linked && !pick && lv <= 100u ? (int16_t)(AM_TK_X0 + (int32_t)lv * (AM_TK_BW - 3) / 100) : -1;
    s->cap = cap != 0xFFu ? (int16_t)(AM_TK_X0 + (int32_t)cap * (AM_TK_BW - 10) / 127) : -1;
    s->ccol = pick || !amm.linked ? RGB(235, 235, 235) : RGB(110, 110, 110);
    s->hcol = pick && amm.linked ? T_MID : UX_NAME;
}
static void am_take_head(am_take_t *s, const char *what)  /* "PATCH 3  F2" */
{
    str_cpy(s->head, "PATCH ", sizeof s->head);
    fmt_int(s->head + str_len(s->head), (int32_t)apt.page + 1);
    str_cpy(s->head + str_len(s->head), "  ", sizeof s->head - str_len(s->head));
    str_cpy(s->head + str_len(s->head), what, sizeof s->head - str_len(s->head));
}
/* a PATCH page's fader: its name, its value (a level in %, a CC's value, an action's 0..127), soft takeover as Mouse
 * Mode's (the mark to reach, the cap where the fader stands) */
static void am_pp_take_fader(am_take_t *s)
{
    uint32_t f = apt.fx.last & 3u, set = 0, v, ph = am.fphys[f], pick = (apt.fx.pick >> f) & 1u, vol;
    const am_pfader_t *q = am_pp_fslot(apt.page, f, &set);
    char fn[4] = {'F', (char)('1' + f), 0, 0};
    memset(s, 0, sizeof *s);
    am_take_head(s, fn);
    if (!q)
        return;
    am_pp_fname(set, f, s->name, sizeof s->name);
    v = apt.fx.v[set][f];
    vol = q->t == AM_FT_VOL;
    if (vol && (!amm.linked || v == 0xFFu)) {
        str_cpy(s->val, "--", sizeof s->val);
    } else if (vol) {
        fmt_int(s->val, (int32_t)((v * 100u + 63u) / 127u));
        str_cpy(s->val + str_len(s->val), "%", sizeof s->val - str_len(s->val));
    } else {
        uint32_t x = v != 0xFFu ? v : ph != 0xFFu ? ph : 0u;
        fmt_int(s->val, (int32_t)(q->t == AM_FT_CC ? am_pp_fcc(q, x) : x));
    }
    if (vol && !amm.linked)
        str_cpy(s->hint, "NO HELPER: NOTHING SET", sizeof s->hint);
    else if (vol && v == 0xFFu)
        str_cpy(s->hint, "NO LEVEL FROM WINDOWS", sizeof s->hint);
    else if (!pick)
        str_cpy(s->hint, "MOVE THE FADER TO THE MARK", sizeof s->hint);
    else {
        str_cpy(s->hint, "FADER ", sizeof s->hint);
        fmt_int(s->hint + str_len(s->hint), (int32_t)f + 1);
        str_cpy(s->hint + str_len(s->hint), set == AM_PP_ALL ? ": ALL PAGES" : ": THIS PAGE", sizeof s->hint - str_len(s->hint));
    }
    s->vcol = vol && (!amm.linked || v == 0xFFu) ? T_MID : pick ? RGB(250, 250, 250) : RGB(170, 170, 170);
    s->fill = v != 0xFFu && v * AM_TK_BW / 127u >= 12u ? (int16_t)(v * AM_TK_BW / 127u) : -1;
    s->fcol = pick ? BK_COL[f] : RGB(110, 110, 110);
    s->mark = !pick && v != 0xFFu ? (int16_t)(AM_TK_X0 + (int32_t)v * (AM_TK_BW - 3) / 127) : -1;
    s->cap = ph != 0xFFu ? (int16_t)(AM_TK_X0 + (int32_t)ph * (AM_TK_BW - 10) / 127) : -1;
    s->ccol = pick ? RGB(235, 235, 235) : RGB(110, 110, 110);
    s->hcol = pick ? T_MID : UX_NAME;
}
/* the pitch bend: what it does (DRAG SNAP, DRAG, MOVE, WHEEL, JOG), how far it is bent, from the centre */
static void am_pp_take_bend(am_take_t *s)
{
    static const char *const BTN[5] = {"NO BUTTON", "LEFT BUTTON", "RIGHT BUTTON", "", "MIDDLE BUTTON"};
    uint32_t set;
    const am_pbend_t *b = am_pp_bslot(apt.page, &set);
    int32_t e = apt.fx.bon ? apt.fx.b : 0, pc = e * 100 / 8192;
    memset(s, 0, sizeof *s);
    am_take_head(s, set == AM_PP_ALL ? "BEND ALL PAGES" : "BEND");
    s->bar = 1;
    if (!b)
        return;
    str_cpy(s->name, b->t == AM_BT_DRAG ? (!b->b ? "MOVE" : b->d ? "DRAG" : "DRAG SNAP") : b->t == AM_BT_WHEEL ? "WHEEL"
                     : b->t == AM_BT_JOG ? "JOG" : "PITCH", sizeof s->name);
    if (pc > 0)
        str_cpy(s->val, "+", sizeof s->val);
    fmt_int(s->val + str_len(s->val), pc);
    str_cpy(s->val + str_len(s->val), "%", sizeof s->val - str_len(s->val));
    if (b->t == AM_BT_DRAG && !amm.linked)
        str_cpy(s->hint, "NO HELPER", sizeof s->hint);
    else if (!apt.fx.bon && apt.fx.bcen_ms && b->t == AM_BT_DRAG && !b->d)
        str_cpy(s->hint, "SNAPPING BACK", sizeof s->hint);
    else if (b->t == AM_BT_DRAG) {
        str_cpy(s->hint, b->c ? "LEFT / RIGHT  " : "UP / DOWN  ", sizeof s->hint);
        str_cpy(s->hint + str_len(s->hint), BTN[b->b <= 4u ? b->b : 0], sizeof s->hint - str_len(s->hint));
    } else {
        str_cpy(s->hint, b->t == AM_BT_WHEEL ? (b->a ? "SCROLLS LEFT / RIGHT" : "SCROLLS UP / DOWN") : "SHORTCUT UP / DOWN",
                sizeof s->hint);
    }
    s->vcol = e ? RGB(250, 250, 250) : RGB(170, 170, 170);
    s->fill = (int16_t)(e * (AM_TK_BW / 2 - 4) / 8192);
    s->fcol = BK_COL[3];
    s->hcol = s->hint[0] == 'S' && s->hint[1] == 'N' ? UX_NAME : T_MID;
}
/* the sustain pedal: what it does, DOWN while held, UP after */
static void am_pp_take_pedal(am_take_t *s)
{
    memset(s, 0, sizeof *s);
    am_take_head(s, "PEDAL");
    am_pp_pad_does(am_pp_ped(apt.ped_pg), s->name, sizeof s->name);
    str_cpy(s->val, apt.fx.ped_on ? "DOWN" : "UP", sizeof s->val);
    str_cpy(s->hint, "SUSTAIN PEDAL", sizeof s->hint);
    s->vcol = apt.fx.ped_on ? RGB(250, 250, 250) : RGB(170, 170, 170);
    s->bar = 2;
    s->down = apt.fx.ped_on;
    s->fcol = UX_NAME;
    s->hcol = T_MID;
}
static const am_take_t *am_tp;
static void am_take_paint(void)
{
    const am_take_t *s = am_tp;
    const int32_t x0 = AM_TK_X0, bw = AM_TK_BW, y = 150, bh = 26, mid = x0 + bw / 2;
    cv_rect(0, 0, 240, AM_HEAD_H - 1, UX_HEAD);         /* the header band, its rule */
    cv_rect(0, AM_HEAD_H - 1, 240, 1, UX_BANDLN);
    cv_text_in(0, CAP_IN(S, AM_HEAD_H - 1), 240, &AF_S, s->head, T_MID, UX_HEAD);
    am_big_text(8, 224, 34, 24, s->name, 2, UX_NAME, T_BG);
    am_big_text(8, 224, 72, 60, s->val, 3, s->vcol, T_BG);
    if (s->bar == 2u) {                                 /* the pedal: pressed down, its base */
        cv_rrect(70, s->down ? 156 : 142, 100, 30, 8, s->down ? s->fcol : RGB(70, 70, 70), T_BG);
        cv_rect(56, 190, 128, 3, RGB(60, 60, 60));
    } else {
        cv_rrect(x0, y, bw, bh, 6, RGB(40, 40, 40), T_BG);   /* the track */
        if (s->bar == 1u) {                             /* from the centre */
            if (s->fill > 0)
                cv_rect(mid, y + 4, s->fill, bh - 8, s->fcol);
            else if (s->fill < 0)
                cv_rect(mid + s->fill, y + 4, -s->fill, bh - 8, s->fcol);
            cv_rect(mid - 1, y - 6, 3, bh + 12, RGB(250, 250, 250));
        } else {
            if (s->fill >= 0)                           /* the level */
                cv_rrect(x0, y, s->fill, bh, 6, s->fcol, RGB(40, 40, 40));
            if (s->mark >= 0) {                         /* soft takeover: the level to reach */
                cv_rect(s->mark, y - 9, 3, 7, UX_NAME);
                cv_rect(s->mark, y + bh + 2, 3, 7, UX_NAME);
            }
            if (s->cap >= 0) {                          /* the cap: where the fader stands */
                cv_rect(s->cap, y - 4, 10, bh + 8, s->ccol);
                cv_rect(s->cap + 4, y - 4, 1, bh + 8, RGB(30, 30, 30));
            }
        }
    }
    cv_text_in(0, 196 + CAP_IN(S, 20), 240, &AF_S, s->hint, s->hcol, T_BG);
}
static void am_draw_take(const am_take_t *s, int all)
{
    if (!all && am_tshown_ok && !memcmp(s, &am_tshown, sizeof *s))
        return;
    am_tp = s;
    cv_begin(240, 120, T_BG);
    cv_oy = 0;
    am_take_paint();
    cv_blit(0, 0);
    cv_begin(240, 120, T_BG);
    cv_oy = -120;
    am_take_paint();
    cv_blit(0, 120);
    cv_oy = 0;
    am_tshown = *s;
    am_tshown_ok = 1;
}
static void am_draw_vol(int all)
{
    am_take_t s;
    am_vol_view(&s);
    am_draw_take(&s, all);
}

/* the mode takeover (am_show): the whole screen for AM_BANNER_MS, the mode's name over its value in a card */
static void am_banner_paint(void)
{
    uint32_t f = str_len(am.bn_v) > 9u ? 2u : 3u;
    cv_rrect(10, 34, 220, 172, 14, UX_HEAD, T_BG);
    cv_rect(10, 100, 220, 2, UX_BANDLN);
    am_big_text(18, 204, 50, 40, am.bn_t, 2, UX_NAME, UX_HEAD);
    am_big_text(18, 204, 116, 76, am.bn_v[0] ? am.bn_v : am.bn_t, f, RGB(250, 250, 250), UX_HEAD);
}
static void am_draw_banner(void)
{
    cv_begin(240, 120, T_BG);
    cv_oy = 0;
    am_banner_paint();
    cv_blit(0, 0);
    cv_begin(240, 120, T_BG);
    cv_oy = -120;
    am_banner_paint();
    cv_blit(0, 120);
    cv_oy = 0;
}

/* the controller calibration (GLOBAL, CALIBRATE): the whole screen in steps. Each step asks one position and shows
 * the raw reading; the result screen shows the values, SEQ REC saves, the knob left retries. Drawn as two 240 x 120
 * canvases (CV_MAX), only when the reading or the step changes */
static void am_cal_text(int32_t y, const aafont_t *f, const char *s, uint16_t fg)
{
    cv_text_in(0, y - (f == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y), 240, f, s, fg, T_BG);
}
static void am_cal_title(const char *s)
{
    const aafont_t *f = text_w(&AF_M, s) <= 228 ? &AF_M : &AF_S;
    cv_text_in(0, 12 - (f == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y), 240, f, s, UX_NAME, T_BG);
}
static void am_cal_val(int32_t y, const char *label, uint16_t val)
{
    char b[24];
    str_cpy(b, label, sizeof b);
    fmt_int(b + str_len(b), val);
    am_cal_text(y, &AF_M, b, RGB(250, 250, 250));
}
static void am_cal_paint(void)
{
    char b[16];
    const char *title, *l1, *l2;
    int32_t raw;
    cv_rect(0, 0, 240, 240, T_BG);
    if (am.wcomp) {
        am_cal_title("WHEEL CALIBRATION");
        am_cal_text(40, &AF_M, "CALIBRATION COMPLETE", UX_NAME);
        am_cal_val(68, "BEND LOW: ", am.wc[0]);
        am_cal_val(88, "BEND CENTRE: ", am.wc[1]);
        am_cal_val(108, "BEND HIGH: ", am.wc[2]);
        am_cal_val(128, "MOD LOW: ", am.wc[3]);
        am_cal_val(148, "MOD HIGH: ", am.wc[4]);
        am_cal_text(170, &AF_S, "DEADZONE: ENABLED", UX_NAME);
        am_cal_text(194, &AF_S, "SEQ REC: SAVE", UX_NAME);
        am_cal_text(212, &AF_S, "KNOB LEFT: RETRY", RGB(250, 250, 250));
        return;
    }
    if (am.wstep == AM_WC_STEP_BEND_CENTRE) {
        title = "PITCH BEND CALIBRATION"; l1 = "MOVE PITCH BEND"; l2 = "TO CENTRE";
    } else if (am.wstep == AM_WC_STEP_BEND_LOW) {
        title = "PITCH BEND CALIBRATION"; l1 = "MOVE PITCH BEND"; l2 = "TO LOWEST";
    } else if (am.wstep == AM_WC_STEP_BEND_HIGH) {
        title = "PITCH BEND CALIBRATION"; l1 = "MOVE PITCH BEND"; l2 = "TO HIGHEST";
    } else if (am.wstep == AM_WC_STEP_MOD_LOW) {
        title = "MOD WHEEL CALIBRATION"; l1 = "MOVE MOD WHEEL"; l2 = "TO LOWEST";
    } else if (am.wstep == AM_WC_STEP_MOD_HIGH) {
        title = "MOD WHEEL CALIBRATION"; l1 = "MOVE MOD WHEEL"; l2 = "TO HIGHEST";
    } else {
        return;
    }
    am_cal_title(title);
    str_cpy(b, "STEP ", sizeof b);
    fmt_int(b + str_len(b), am.wstep <= AM_WC_STEP_BEND_HIGH ? (int32_t)am.wstep : (int32_t)am.wstep - 3);
    str_cpy(b + str_len(b), am.wstep <= AM_WC_STEP_BEND_HIGH ? " OF 3" : " OF 2", sizeof b - str_len(b));
    am_cal_text(40, &AF_S, b, T_MID);
    am_cal_text(66, &AF_M, l1, RGB(250, 250, 250));
    am_cal_text(90, &AF_M, l2, RGB(250, 250, 250));
    am_cal_text(122, &AF_S, "POSITION", T_MID);
    raw = fm1_in.wheel[am.wstep >= AM_WC_STEP_MOD_LOW ? 1 : 0];
    fmt_int(b, raw);
    am_big_text(40, 160, 148, 46, b, 3, RGB(255, 255, 255), T_BG);
    am_cal_text(196, &AF_S, "PRESS SEQ REC TO CAPTURE", UX_NAME);
    am_cal_text(212, &AF_S, "[ WAITING FOR CAPTURE ]", T_MID);
    am_cal_text(228, &AF_S, "KNOB LEFT: CANCEL", T_DIM);
}
static void am_draw_cal(void)
{
    cv_begin(240, 120, T_BG);
    cv_oy = 0;
    am_cal_paint();
    cv_blit(0, 0);
    cv_begin(240, 120, T_BG);
    cv_oy = -120;
    am_cal_paint();
    cv_blit(0, 120);
    cv_oy = 0;
    am_shown_ok = 0;
    am_pp_shown_ok = 0;
    am_kg_ok = 0;
    am_kgp_ok = 0;
}

static void am_ui_frame(void)
{
    uint32_t d = am.dirty, act;
    am.dirty = 0;
    if (am.bn_ms) {                                     /* the mode takeover: drawn once (again when it changes); the
                                                         * page all again when it goes (am_pers_poll: AM_D_ALL) */
        if (am.bn_new || (d & AM_D_BODY))
            am_draw_banner();
        am.bn_new = 0;
        am_shown_ok = 0;
        am_tshown_ok = 0;
        if (d & AM_D_PADS)
            am_draw_pads();
        return;
    }
    if (AM_VP() == AM_P_DUMB && am.page == AM_PG_GLOBAL && am.gtab == AM_GT_CAL && (am.wcap || am.wcomp)) {
        if (d & (AM_D_BODY | AM_D_CARDS))
            am_draw_cal();
        if (d & AM_D_PADS)
            am_draw_pads();
        return;
    }
    act = (fm1_ms - am_rx_ms < 120u && am_rx_count) << 1 | (fm1_ms - am_tx_ms < 120u && am_tx_count) |
          (usb.config ? 4u : 0u);
    if (AM_VP() == AM_P_DUMB && (am.page == AM_PG_MOUSE || am.page == AM_PG_PADS) && amm.vshow) {
        am_draw_vol((d & AM_D_BODY) != 0);              /* (the volume view: the whole screen; AM_D_ALL when it goes) */
        if (d & AM_D_PADS)
            am_draw_pads();
        return;
    }
    if (am.page == AM_PG_PATCH && apt.fx.tk && !am.learn) {   /* a PATCH fader, the bend, the pedal: the same takeover */
        am_take_t s;
        if (apt.fx.tk == 1u)
            am_pp_take_fader(&s);
        else if (apt.fx.tk == 2u)
            am_pp_take_bend(&s);
        else
            am_pp_take_pedal(&s);
        am_draw_take(&s, (d & AM_D_BODY) != 0);
        if (d & AM_D_PADS)
            am_draw_pads();
        return;
    }

    am_tshown_ok = 0;
    if ((d & AM_D_HEAD) || act != am_head_act)
        am_draw_head();
    if (AM_ABLV()) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, 240 - AM_HEAD_H, T_BG);
            am_shown_ok = 0;
            am_pp_shown_ok = 0;
            am_kg_ok = 0;
            am_kgp_ok = 0;
        }
        if (d & (AM_D_CARDS | AM_D_BODY | AM_D_PADS))
            am_draw_abl((d & AM_D_BODY) != 0);
        else if ((d & AM_D_METER) && abl.page == AM_ABP_TRACKS && !abl.pset)
            am_draw_mixer(0);                           /* (the levels alone: the bars that change) */
        if ((d & AM_D_METER) && !(d & AM_D_HEAD) && am_sm_on())
            am_draw_sm();                               /* (STRIP: its meter alone) */
        if (d & AM_D_PADS)
            am_draw_pads();
        return;
    }
    if (AM_VP() == AM_P_MCU) {
        if (d & (AM_D_BODY | AM_D_CARDS | AM_D_FOOT))    /* (its messages: the top line) */
            am_draw_daw();
        else if ((d & AM_D_METER) && am.mkpage == AM_MKP_VU)
            am_draw_vu(0);                              /* (VU METER: the needles that moved alone) */
        else if (d & AM_D_METER)
            am_draw_mk_meters();                        /* (the meters alone: the bars that change) */
    } else if (AM_VP() == AM_P_DUMB && (am.page == AM_PG_GLOBAL || (am.page == AM_PG_KEYS && am.gcurve))) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, AM_STRIP_Y - AM_HEAD_H, T_BG);
            am_shown_ok = 0;
        }
        if (d & (AM_D_CARDS | AM_D_BODY))
            am_draw_global();
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_PADS) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, AM_STRIP_Y - AM_HEAD_H, T_BG);
            am_shown_ok = 0;
        }
        if (d & (AM_D_CARDS | AM_D_BODY))
            am_draw_padpage();
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_FADERS) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, AM_STRIP_Y - AM_HEAD_H, T_BG);
            am_shown_ok = 0;                            /* (the knob cards: drawn again when back) */
        }
        if (d & (AM_D_CARDS | AM_D_BODY))
            am_draw_faders((d & AM_D_BODY) != 0);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_PATCH && apt.kgrid) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, 240 - AM_HEAD_H, T_BG);   /* (the footer's room too) */
            am_shown_ok = 0;
            am_pp_shown_ok = 0;
            am_kg_ok = 0;
            am_kgp_ok = 0;
        }
        if (d & (AM_D_CARDS | AM_D_BODY | AM_D_PADS))  /* (the pads follow the LEDs) */
            am_draw_kgrid((d & AM_D_BODY) != 0);
    } else if (AM_VP() == AM_P_DUMB && am.page == AM_PG_PATCH) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, AM_FOOT_Y - AM_HEAD_H, T_BG);   /* (the pads: the strip's room too) */
            am_shown_ok = 0;                            /* (the knob cards: drawn again when back) */
            am_pp_shown_ok = 0;
        }
        if (d & (AM_D_CARDS | AM_D_BODY | AM_D_PADS | AM_D_STRIP))   /* (the pad cards follow the LEDs: AM_D_PADS
                                                         * too; (faders) the strip's view over the knob rows) */
            am_draw_patch((d & AM_D_BODY) != 0);

    } else if (d & (AM_D_CARDS | AM_D_BODY)) {
        if (d & AM_D_BODY)
            lcd_fill(0, AM_HEAD_H, 240, AM_STRIP_Y - AM_HEAD_H, T_BG);
        am_draw_cards((d & AM_D_BODY) != 0);
    }
    if ((d & AM_D_STRIP) && !(AM_VP() == AM_P_DUMB && am.page == AM_PG_PATCH))   /* (PATCH: the pads are there) */
        am_draw_strip();
    if ((d & AM_D_FOOT) && AM_VP() != AM_P_MCU &&       /* (DAW MODE, the knobs alone: none) */
        !(AM_VP() == AM_P_DUMB && am.page == AM_PG_PATCH && apt.kgrid))
        am_draw_foot();
    if (d & AM_D_PADS)
        am_draw_pads();
}

static void am_ui_boot(void)                            /* the power-on screen */
{
    lcd_fill(0, 0, 240, 240, UX_HEAD);
    draw_text_line(0, 84, 240, &AF_L, "SMK CTRL DECK", RGB(250, 250, 250), UX_HEAD, 1);
    draw_text_line(0, 124, 240, &AF_S, "SMK-37 ELITE CONTROLLER", UX_NAME, UX_HEAD, 1);
    draw_text_line(0, 142, 240, &AF_S, "STREAM DECK STYLE CONTROL", RGB(160, 160, 160), UX_HEAD, 1);
    lcd_fill(0, 236, 240, 4, UX_BAND);
}
