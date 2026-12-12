/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the screen (240 x 240), BANNER style (gfx.c ST_BANNER colours: black, grey cards, white text, the
 * header black and the footer a dark red band, each with a red rule):
 *    0 ..  21  header: ARBI MIDI, MIDI activity, the page and bank (MIDI CTRL: "KNOBS B") or the personality (yellow)
 *   22 .. 190  the body: the 2 x 4 knob cards (am_knob.c: the BANNER metal knob), K1..K4 on top, K5..K8 below; or
 *              a PATCH page (two short knob rows, the 16 pads under them 4 x 4 down to the footer: am_draw_patch;
 *              a knob turned: the whole screen, am_draw_kview, as the volume view); or
 *              the fader page (4 vertical faders); or the DAW personality's message
 *  192 .. 221  the strip: learn; the program number; the 4 horizontal faders (a fader moved on the knob grid); or the
 *              last note and its velocity (3+ notes held: the chord's name) with a 37-key keyboard, the keys held lit
 *  222 .. 239  footer: the personality's line, or a message for 1.5 s
 * Only what changed is drawn (am.dirty; the cards compare what they show). The pads' LEDs: MIDI CTRL lights them dim,
 * a pad held bright; other personalities: dark. */
#include "ui_font_h.h"                                 /* AF_H 19 px / 700: the FX page name in the header */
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

static void am_draw_head(void)
{
    char n[16];
    uint32_t rx = fm1_ms - am_rx_ms < 120u && am_rx_count, tx = fm1_ms - am_tx_ms < 120u && am_tx_count;
    am_pers_title(n, sizeof n);
    if (am.pers == AM_P_DUMB && ((am.page == AM_PG_FX && am_tt.page[amm.fx_page][0]) ||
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
    {                                                   /* MIDI CTRL with a scale: "C MAJ SNAP" for "ARBI MIDI" */
        char sc[40];
        uint32_t lvl;
        am_kb_label(&am.kb, sc, sizeof sc);
        for (lvl = 0; am.pers == AM_P_DUMB && lvl < 4u; lvl++) {   /* (the play buttons' chips, shorter until they fit) */
            am_kx_label(sc, sizeof sc, lvl);
            if (text_w(&AF_S, sc) <= 94)
                break;
        }
        while (str_len(sc) > 1u && text_w(&AF_S, sc) > 94)
            sc[str_len(sc) - 1u] = 0;
        if (am.pers == AM_P_DUMB && sc[0])
            cv_text(6, text_w(&AF_M, sc) <= 94 ? CAP_IN(M, AM_HEAD_H - 1) : CAP_IN(S, AM_HEAD_H - 1),
                    text_w(&AF_M, sc) <= 94 ? &AF_M : &AF_S, sc, UX_NAME);
        else
            cv_text(6, CAP_IN(M, AM_HEAD_H - 1), &AF_M, "ARBI MIDI", RGB(250, 250, 250));
    }
    cv_text(240 - 6 - text_w(&AF_M, n), CAP_IN(M, AM_HEAD_H - 1), &AF_M, n, UX_NAME);
    cv_rect(104, 8, 5, 5, !usb.config ? RGB(70, 70, 70) : tx ? RGB(40, 230, 80) : RGB(20, 90, 30));   /* USB / out */
    cv_rect(112, 8, 5, 5, rx ? RGB(0, 180, 255) : RGB(20, 50, 80));                               /* MIDI in */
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
                cv_text(22, CAP_IN(S, 24), &AF_S, l, RGB(250, 250, 250));
            } else if (kind > AM_GR_STEP) {             /* the Mouse Mode rows */
                cv_text(22, CAP_IN(S, 24), &AF_S, l, RGB(250, 250, 250));
            } else {
                cv_text(34, CAP_IN(S, 24), &AF_S, l, T_MID);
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
 *   the top line: the link, the page, the timecode (page 3: the SCRUB / ZOOM / CYCLE states)
 *   pages 1 and 2: the 8 tracks in 2 rows of 4: the DAW's scribble strip rows 0 and 1 (HUI: its 4 characters), the
 *     fader (page 1) or the V-Pot ring (page 2), MUTE / SOLO / REC, the meter; the selected track framed
 *   page 3: the position large, the timeline (the playhead fixed in the middle, the ruler moving under it), the jog
 *   the line under: what the pads and F1-F4 do (page 3: the knobs' names)
 *   the strip (am_draw_strip): the transport card */
static const uint8_t AM_MK_PADC[AM_MKS_N][3] = {{255, 0, 0}, {255, 220, 0}, {255, 110, 0}, {40, 120, 255},
                                                 {40, 230, 80}};
static void am_mk_ring_draw(int32_t x, int32_t y, uint32_t r)
{
    uint32_t pos = r & 15u, mode = (r >> 4) & 3u, i;
    for (i = 1; i <= 11u; i++) {
        int on = 0;
        if (pos && pos <= 11u) {
            if (mode == 0u)
                on = i == pos;
            else if (mode == 1u)
                on = pos >= 6u ? (i >= 6u && i <= pos) : (i >= pos && i <= 6u);
            else if (mode == 2u)
                on = i <= pos;
            else
                on = (i > 6u ? i - 6u : 6u - i) < pos;
        }
        cv_rect(x + (int32_t)(i - 1u) * 5, y + (i == 6u ? 0 : 2), 4, i == 6u ? 8 : 6, on ? UX_AMBER : T_LINE);
    }
    if (r & 0x40u)
        cv_rect(x + 25, y + 10, 4, 2, UX_AMBER);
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
static void am_mk_chip(int32_t xr, const char *l, int on, uint16_t col)   /* a state chip, right-aligned at xr */
{
    int32_t w = text_w(&AF_S, l) + 8;
    cv_rect(xr - w, 4, w, 16, on ? col : T_LINE);
    cv_text_in(xr - w, CAP_IN(S, 24), w, &AF_S, l, on ? RGB(0, 0, 0) : T_MID, on ? col : T_LINE);
}
static void am_mk_timeline(void)                        /* page 3: the 240 x 124 canvas */
{
    char t[32], n[12];
    int smpte;
    int32_t p16 = am_mk_pos16(&smpte), u, x, y0 = 46, step = 20, k;
    am_mk_pos_text(t, sizeof t);
    cv_text_in(0, 6 - AF_L_CAP_Y, 240, &AF_L, t, UX_NAME, T_BG);
    cv_rect(0, y0, 240, 44, T_SURF);
    if (p16) {
        int32_t first = (p16 - 120 * 16 / step) / 16 - 1, last = (p16 + 120 * 16 / step) / 16 + 1;
        for (u = first < 0 ? 0 : first; u <= last; u++) {   /* beats (or seconds) */
            x = 120 + (u * 16 - p16) * step / 16;
            if (x < 0 || x > 239)
                continue;
            if (smpte ? u % 5 == 0 : u % 4 == 0) {      /* a bar (5 s): a long line, its number */
                cv_rect(x, y0, 1, 44, RGB(200, 200, 200));
                if (smpte) {
                    fmt_int(n, u / 60);
                    str_cpy(n + str_len(n), u % 60 < 10 ? ":0" : ":", sizeof n - str_len(n));
                    fmt_int(n + str_len(n), u % 60);
                } else {
                    fmt_int(n, u / 4 + 1);
                }
                cv_text(x + 3, y0 + 3 - AF_S_CAP_Y, &AF_S, n, RGB(250, 250, 250));
            } else {
                cv_rect(x, y0 + 30, 1, 14, T_MID);
            }
        }
    } else {
        cv_text_in(0, y0 + 16 - AF_S_CAP_Y, 240, &AF_S, "NO POSITION FROM THE DAW YET", T_MID, T_SURF);
    }
    cv_rect(119, y0 - 4, 3, 52, RGB(255, 40, 40));       /* the playhead */
    for (k = 0; k < 4; k++)
        cv_rect(116 + k, y0 - 4 + k, 9 - 2 * k, 1, RGB(255, 40, 40));
    if (am.mkjog_ms && am.mkjog) {                      /* the jog: direction and speed */
        int32_t len = 8 + (am.mkjog < 0 ? -am.mkjog : am.mkjog) * 6, d = am.mkjog < 0 ? -1 : 1;
        len = len > 100 ? 100 : len;
        cv_rect(d > 0 ? 122 : 118 - len, y0 + 54, len, 4, UX_AMBER);
        for (k = 0; k < 6; k++)
            cv_rect(d > 0 ? 122 + len + k : 118 - len - k, y0 + 50 + k, 1, 12 - 2 * k, UX_AMBER);
        str_cpy(t, am_mk_led_fn(AM_MKF_SCRUB) ? "SCRUB" : "JOG", sizeof t);
        cv_text(d > 0 ? 6 : 190, y0 + 50 - AF_S_CAP_Y, &AF_S, t, UX_AMBER);
    }
    cv_text_in(0, 112 - AF_S_CAP_Y, 240, &AF_S, smpte ? "SMPTE (RULER: SECONDS)" : "BARS / BEATS (RULER: 4/4)", T_MID,
               T_BG);
}
static void am_draw_daw(void)
{
    char t[48];
    uint32_t j;
    int on = am_mk_online(), hui = am_mk.proto == AM_MK_HUI, sel = am_mk_selected();
    am.mkdraw_ms = fm1_ms;
    cv_begin(240, 24, T_BG);                            /* the top line */
    str_cpy(t, hui ? "HUI" : "MCU", sizeof t);
    str_cpy(t + 3, on ? " ON" : " OFF", sizeof t - 3u);
    cv_text(4, CAP_IN(S, 24), &AF_S, t, on ? RGB(40, 230, 80) : T_MID);
    str_cpy(t, am.mkpage == 0u ? "P1 FADERS" : am.mkpage == 1u ? "P2 V-POTS" : "P3 NAV", sizeof t);
    cv_text(54, CAP_IN(S, 24), &AF_S, t, RGB(250, 250, 250));
    if (am.mkpage == 2u) {
        am_mk_chip(236, "CYCLE", am_mk_led_fn(AM_MKF_CYCLE), UX_NAME);
        am_mk_chip(186, "ZOOM", am_mk_led_fn(AM_MKF_ZOOM), UX_NAME);
        am_mk_chip(142, "SCRUB", am_mk_led_fn(AM_MKF_SCRUB), UX_NAME);
    } else {
        am_mk_pos_text(t, sizeof t);
        cv_text_r(236, CAP_IN(M, 24), &AF_M, t, UX_NAME, T_BG);
    }
    cv_rect(0, 23, 240, 1, T_LINE);
    cv_blit(0, AM_HEAD_H);
    cv_begin(240, 124, T_BG);
    if (am.mkpage == 2u) {
        am_mk_timeline();
    } else {
        for (j = 0; j < 8u; j++) {                      /* the 8 tracks: 2 rows of 4 */
            int32_t x0 = (int32_t)(j & 3u) * 60, y0 = (int32_t)(j >> 2) * 62, k;
            uint32_t v;
            if ((int)j == sel)
                cv_frame(x0, y0, 60, 62, RGB(40, 120, 255));
            if (hui) {
                memcpy(t, am_mk.hdisp[j], 4);
                t[4] = 0;
            } else {
                memcpy(t, &am_mk.lcd[j * 7u], 7);
                t[7] = 0;
            }
            cv_text_in(x0 + 1, y0 + 3 - AF_S_CAP_Y, 54, &AF_S, t, UX_NAME, T_BG);
            if (!hui) {
                memcpy(t, &am_mk.lcd[56u + j * 7u], 7);
                t[7] = 0;
                cv_text_in(x0 + 1, y0 + 17 - AF_S_CAP_Y, 54, &AF_S, t, RGB(250, 250, 250), T_BG);
            } else {
                fmt_int(t, (int32_t)j + 1);
                cv_text_in(x0 + 1, y0 + 17 - AF_S_CAP_Y, 54, &AF_S, t, T_MID, T_BG);
            }
            if (am.mkpage == 0u) {                      /* the fader: the DAW's position */
                uint32_t w = (uint32_t)am_mk.fader[j] * 48u / 16383u;
                cv_rect(x0 + 4, y0 + 34, 48, 6, T_LINE);
                cv_rect(x0 + 4, y0 + 34, (int32_t)w, 6, (am_mk.touched >> j) & 1u ? UX_AMBER : RGB(220, 220, 220));
            } else {
                am_mk_ring_draw(x0 + 2, y0 + 32, am_mk.ring[j]);
            }
            for (k = 0; k < 3; k++) {                   /* MUTE SOLO REC */
                static const char *const L[3] = {"M", "S", "R"};
                static const uint8_t K[3] = {AM_MKS_MUTE, AM_MKS_SOLO, AM_MKS_REC};
                int lit = am_mk_led_strip(K[k], j);
                const uint8_t *c = AM_MK_PADC[K[k]];
                uint16_t col = lit ? RGB(c[0], c[1], c[2]) : T_LINE;
                cv_rect(x0 + 4 + k * 17, y0 + 45, 15, 13, col);
                cv_text_in(x0 + 4 + k * 17, y0 + 47 - AF_S_CAP_Y, 15, &AF_S, L[k], lit ? RGB(0, 0, 0) : T_MID, col);
            }
            v = am_mk_vu_shown(j);                      /* the meter: a thin bar at the right */
            cv_rect(x0 + 55, y0 + 3, 3, 56, T_LINE);
            if (v)
                cv_rect(x0 + 55, y0 + 59 - (int32_t)(v * 56u / 1000u), 3, (int32_t)(v * 56u / 1000u),
                        v > 900u ? RGB(255, 40, 40) : v > 700u ? UX_NAME : RGB(40, 230, 80));
            if (!hui && ((am_mk.over >> j) & 1u))
                cv_rect(x0 + 55, y0 + 1, 3, 2, RGB(255, 40, 40));
        }
    }
    cv_blit(0, AM_HEAD_H + 24u);
    cv_begin(240, 22, T_BG);                            /* the line under: the pads, F1-F4 / the knobs */
    cv_rect(0, 0, 240, 1, T_LINE);
    if (am.mkpage == 2u) {
        static const char *const KN[8] = {"JOG", "ZM H", "ZM V", "TRK", "MRK", "NDG", "BNK", "CHN"};
        for (j = 0; j < 8u; j++)
            cv_text_in((int32_t)j * 30, CAP_IN(S, 22), 30, &AF_S, KN[j], j == 0u ? UX_NAME : T_MID, T_BG);
    } else {
        str_cpy(t, am.mkpage == 0u ? "MUTE/SOLO (HOLD: REC)" : "SEL (HOLD: PUSH)/ASSIGN", sizeof t);
        cv_text(4, CAP_IN(S, 22), &AF_S, t, T_MID);
        if (am.mksend) {
            str_cpy(t, am.mksend == 1u ? "SEND 1" : "SEND 2", sizeof t);
        } else if (sel >= 0) {
            str_cpy(t, "F1 TRK ", sizeof t);
            fmt_int(t + str_len(t), sel + 1);
        } else {
            str_cpy(t, hui ? "" : "PN", sizeof t);
            t[0] = 0;
            if (!hui) {
                t[0] = am_mk.asgn[1];
                t[1] = am_mk.asgn[0];
                t[2] = 0;
            }
        }
        cv_text_r(236, CAP_IN(S, 22), &AF_S, t, UX_NAME, T_BG);
    }
    cv_blit(0, AM_HEAD_H + 148u);
    am_shown_ok = 0;
}
/* the transport card (the strip in DAW MODE): RTZ, REWIND, FAST FWD, PLAY / STOP, RECORD (CYCLE does not fit with
 * the button names: its state is on page 3 and the SCALE button's LED), each lit by the
 * DAW's LED (PLAY green, REC red, the others yellow; blinking when the DAW blinks it), white for 150 ms on a press,
 * the SMK button's name under it */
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
static void am_mk_transport(void)
{
    static const uint8_t F[5] = {AM_MKF_RTZ, AM_MKF_REW, AM_MKF_FF, AM_MKF_PLAY, AM_MKF_REC};
    static const char *const L[5] = {"PATCH", "PARA", "FX", "SEQ PLAY", "SEQ REC"};
    int32_t x = 0, i, W[5], tw = 0, extra;
    int blink_off = (fm1_ms / 250u) & 1u;
    for (i = 0; i < 5; i++) {                           /* (the cells: the names' widths, the rest shared) */
        W[i] = text_w(&AF_S, L[i]) + 4;
        if (W[i] < 30)
            W[i] = 30;
        tw += W[i];
    }
    extra = tw < 240 ? (240 - tw) / 5 : 0;
    for (i = 0; i < 5; i++)
        W[i] += extra;
    for (i = 0; i < 5; i++) {
        uint32_t f = F[i];
        int lit = f == AM_MKF_RTZ && am_mk.proto == AM_MK_MCU ? 0 : am_mk_led_fn(f);
        int fl = am.mkflash_ms && am.mkflash == f + 1u, cx = x + W[i] / 2;
        uint16_t c;
        if (lit && am_mk_blink_fn(f) && blink_off)
            lit = 0;
        c = fl ? RGB(250, 250, 250) : !lit ? T_MID : f == AM_MKF_PLAY ? RGB(40, 230, 80) : f == AM_MKF_REC ? RGB(255, 40, 40)
                                                                                           : UX_NAME;
        if (lit || fl)
            cv_rect(x + 2, 1, W[i] - 4, 17, fl ? RGB(70, 70, 70) : RGB(30, 30, 30));
        switch (f) {
        case AM_MKF_RTZ:
            cv_rect(cx - 7, 3, 2, 12, c);
            am_mk_tri(cx - 5, 3, 12, 0, c);
            am_mk_tri(cx + 1, 3, 12, 0, c);
            break;
        case AM_MKF_REW:
            am_mk_tri(cx - 7, 3, 12, 0, c);
            am_mk_tri(cx, 3, 12, 0, c);
            break;
        case AM_MKF_FF:
            am_mk_tri(cx - 7, 3, 12, 1, c);
            am_mk_tri(cx, 3, 12, 1, c);
            break;
        case AM_MKF_PLAY:                               /* STOP and PLAY: the one a press sends brighter */
            cv_rect(cx - 12, 4, 10, 10, am_mk_led_fn(AM_MKF_PLAY) ? RGB(250, 250, 250) : T_MID);
            am_mk_tri(cx + 3, 3, 12, 1, c);
            break;
        case AM_MKF_REC:
            cv_rect(cx - 4, 3, 9, 12, c);
            cv_rect(cx - 6, 5, 13, 8, c);
            break;
        default:                                        /* CYCLE: a loop */
            cv_frame(cx - 9, 4, 18, 10, c);
            am_mk_tri(cx + 5, 1, 6, 1, c);
            break;
        }
        cv_text_in(x, 19 - AF_S_CAP_Y, W[i], &AF_S, L[i], lit ? RGB(250, 250, 250) : T_MID, T_BG);
        x += W[i];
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
        str_cpy(b, "PITCH", sizeof b);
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
    if (am.pers == AM_P_DUMB && am.kb.scale != AM_SC_CHROM) {   /* the scale: off-scale keys grey, the root marked */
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
    if (am.pers == AM_P_MCU) {                          /* DAW MODE: the transport card */
        am_mk_transport();
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_MOUSE && !am.wstrip_ms) {   /* Mouse Mode: the button, else the map */
        const char *t = amm.snap ? "SNAP: LEFT DOWN, BACK ON RELEASE"
                        : (amm.btn & 1u) ? "LEFT BUTTON DOWN (DRAG)" : "K1 K2 SNAP  K3 K4 DRAG  K5 K6 MOVE";
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, t, (amm.btn & 1u) || amm.snap ? UX_NAME : T_MID, T_BG);
    } else if (am.pers == AM_P_DUMB && apt.dn) {                   /* (PATCH held elsewhere: the map) */
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, am_pp_strip(), UX_NAME, T_BG);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_FX) {     /* the FX pages: what holding FX does, or a knob on */
        const char *t = am.fx_dn ? (am_btn_held(AM_B_SEQ_REC) ? "FX + SEQ REC + A KNOB: CLEAR IT" : "TURN A KNOB: SAVE THE POINTER")
                        : amm.snap != AM_SN_OFF && amm.snap_kind == 1u ? "RELEASED: SNAPS TO THE SAVED SPOT"
                        : "PADS: PAGES 1-16   K1-K8: THE SLOTS";
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, t, am.fx_dn ? UX_NAME : T_MID, T_BG);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_PADS) {   /* the pad page: CLEAR asked, else how to save */
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S,
                   am.pclr_ms ? "TURN K2 AGAIN TO CLEAR THIS PAD" : "PARA HELD + A PAD: SAVE THE POINTER",
                   am.pclr_ms ? UX_NAME : T_MID, T_BG);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_CONFIG) {    /* TITLE: the keybed's letters; else what the row does */
        if (am_cf_kind() == AM_CR_TITLE) {
            am_strip_letters();
        } else {
            char t[40];
            am_cf_hint(t, sizeof t);
            cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, t, UX_NAME, T_BG);
        }
    } else if (am.pers == AM_P_DUMB && am.learn && am.nsel != 0xFFu) {
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, "< > PICK, RELEASE SEQ REC: CONFIG", UX_NAME, T_BG);
    } else if (am.pers == AM_P_DUMB && (am.page == AM_PG_GLOBAL || am.page == AM_PG_KEYS) && am.gcurve) {   /* the curve view's knobs */
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, "K1-K4 POINTS  K5 PRESET  K6 FIXED", UX_NAME, T_BG);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_GLOBAL) {     /* what the row's value does */
        uint8_t r[AM_GROWS_MAX];
        uint32_t nr = am_grows(r);
        cv_text_in(0, CAP_IN(S, AM_STRIP_H), 240, &AF_S, am_grow_hint(r[am.grow < nr ? am.grow : nr - 1u]), UX_NAME,
                   T_BG);
    } else if (am.pers == AM_P_DUMB && am.learn) {            /* learn: the last fader's CC large, else what to do */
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
    } else if (am.pers == AM_P_DUMB && am.prog_ms) {
        fmt_int(n, am.prog);
        am_strip_big("PROGRAM", "", n);
    } else if (am.pers == AM_P_DUMB && am.wstrip_ms) {
        am_strip_wheels();
    } else if (am.pers == AM_P_DUMB && am.fstrip_ms && am.page == AM_PG_KNOBS) {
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
        if (am.pers == AM_P_REMOTE && p < 16u) {        /* (stage 3) FM1 REMOTE: the FM-1's white keys, lit / dim as it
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
        } else if (am.pers == AM_P_MCU && p < 16u) {           /* DAW MODE: the page's strip buttons / functions, the DAW's
                                                         * LEDs (a blinking one blinks) */
            uint32_t k, fn = am_mk_pad_led(am.mkpage, p, &k);
            int lit = fn ? am_mk_led_fn(k) && !(am_mk_blink_fn(k) && ((fm1_ms / 250u) & 1u)) : am_mk_led_strip(k, p & 7u);
            const uint8_t *c = fn ? (const uint8_t *)AM_PAD_RGB[p] : AM_MK_PADC[k];
            if ((am.pads_held >> p) & 1u)
                padled_set(p, 220, 220, 220);
            else if (lit)
                padled_set(p, c[0], c[1], c[2]);
            else
                padled_set(p, c[0] / 12u, c[1] / 12u, c[2] / 12u);
        } else if (am.pers != AM_P_DUMB)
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
 * title or what it does (the map: the page's name). A knob turned shows big over the pads (its title or what it does,
 * the action, a CC's value, the side turned) until AM_PP_SHOW_MS after the last turn; another knob takes over. Only
 * what changed is drawn. ---- */
#define AM_PPK_Y 23                                     /* knob rows: y 23 and 44, 20 high */
#define AM_PPK_H 20
#define AM_PPP_Y 67                                     /* pad rows: y 67, 105, 143, 181: 38 a row, the card 35 */
#define AM_PPP_H 38
#define AM_PPP_CH 35
typedef struct {
    uint8_t rgb[3], sel, act;
    char n[16];                                         /* the title, or (act) what it does; the map: the page's name */
} am_ppshow_t;
typedef struct {
    uint8_t k, t, enc, res;                             /* (enc: an encoder, else the arrows) */
    uint16_t col;
    char big[16], act[28];
    uint8_t v, dir, pos, res2;                          /* what moves (live): a CC's value, the side, an endless needle */
} am_ppov_t;
static uint32_t am_ppo_full, am_ppo_live;               /* (the tests) whole views drawn, live parts drawn */
static void am_big_text(int32_t x0, int32_t w, int32_t y, int32_t h, const char *s, uint32_t maxmag, uint16_t fg,
                        uint16_t bg);                   /* (below, with the volume view) */
static am_card_t am_ppk_shown[8];
static am_ppshow_t am_ppp_shown[16];
static am_ppov_t am_ppo_shown;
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
static void am_pp_ov(uint32_t i, am_ppov_t *o)          /* what the big view of knob i shows */
{
    static const char *const AX[AM_KA_N] = {"MOUSE X", "MOUSE Y", "WHEEL", "H WHEEL"};
    const am_pknob_t *k = &apt.pg[apt.page].knob[i & 7u];
    char t[AM_PP_TN + 1], a[16], b[16];
    memset(o, 0, sizeof *o);
    o->k = (uint8_t)i;
    o->t = k->t;
    o->dir = (uint8_t)(apt.kdir[i & 7u] > 0 ? 1 : 2);
    o->enc = (uint8_t)((k->cp & AM_KV_ENC) ? 1 : (k->cp & AM_KV_ARROWS) ? 0 : (k->t == AM_KT_CC || k->t == AM_KT_CWMIDI));
    o->pos = apt.kpos[i & 7u];
    o->col = k->col ? am_tt_rgb(k->col - 1u) : BK_COL[i & 3u];
    am_pp_title(apt.page, AM_PP_PADS + i, t);
    a[0] = b[0] = 0;
    switch (k->t) {
    case AM_KT_CC:
        o->v = apt.kv[apt.page][i & 7u];
        str_cpy(a, "CC", sizeof a);
        fmt_int(a + 2, k->a);
        str_cpy(o->act, "CC ", sizeof o->act);
        fmt_int(o->act + 3, k->a);
        break;
    case AM_KT_MOUSE:
        str_cpy(a, AX[k->a % AM_KA_N], sizeof a);
        str_cpy(o->act, a, sizeof o->act);
        str_cpy(o->act + str_len(o->act), "  SPEED ", sizeof o->act - str_len(o->act));
        fmt_int(o->act + str_len(o->act), k->b);
        break;
    case AM_KT_CWMIDI:
        str_cpy(a, "CW CC", sizeof a);
        fmt_int(a + 5, k->a);
        str_cpy(o->act, a, sizeof o->act);
        str_cpy(o->act + str_len(o->act), "  CCW CC", sizeof o->act - str_len(o->act));
        fmt_int(o->act + str_len(o->act), k->c);
        break;
    case AM_KT_CWKEY:
        am_pp_key_name(k->a, k->b, a, sizeof a);
        am_pp_key_name(k->c, k->d, b, sizeof b);
        str_cpy(o->act, a, sizeof o->act);
        str_cpy(o->act + str_len(o->act), "  /  ", sizeof o->act - str_len(o->act));
        str_cpy(o->act + str_len(o->act), b, sizeof o->act - str_len(o->act));
        break;
    case AM_KT_MDRAG:
    case AM_KT_CDRAG:
    case AM_KT_CSNAP:
        str_cpy(a, k->t == AM_KT_MDRAG ? "DRAG" : k->t == AM_KT_CDRAG ? "CLICK DRAG" : "DRAG SNAP", sizeof a);
        str_cpy(o->act, a, sizeof o->act);
        str_cpy(o->act + str_len(o->act), k->a ? "  UP DN" : "  L R", sizeof o->act - str_len(o->act));
        break;
    default:
        str_cpy(a, "NOT SET", sizeof a);
        break;
    }
    str_cpy(o->big, t[0] ? t : a, sizeof o->big);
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
static void am_draw_pp_pads(uint32_t r, const am_ppshow_t *v)
{
    uint32_t c;
    cv_begin(240, AM_PPP_H, T_BG);
    for (c = 0; c < 4u; c++) {
        uint32_t q = r * 4u + c;
        int32_t x = AM_CARD_X(c), w = AM_CARD_W, h = AM_PPP_CH, in = v[q].sel ? 2 : 1;
        int on = v[q].rgb[0] | v[q].rgb[1] | v[q].rgb[2];
        uint16_t col = on ? RGB(v[q].rgb[0], v[q].rgb[1], v[q].rgb[2]) : T_SURF;
        uint16_t tc = on ? RGB(0, 0, 0) : T_MID;
        uint16_t ring = v[q].sel ? RGB(250, 250, 250) : on ? col : RGB(120, 120, 124);
        char n[4], t[16];
        cv_rrect(x, 0, w, h, -7, ring, T_BG);           /* (-r: rounded in every style) */
        if (v[q].sel || !on)
            cv_rrect(x + in, in, w - 2 * in, h - 2 * in, -6, col, ring);
        fmt_int(n, (int32_t)q + 1);
        cv_text(x + 6, 4 - AF_S_CAP_Y, &AF_S, n, tc);
        if (v[q].n[0]) {
            const aafont_t *f = !v[q].act && text_w(&AF_M, v[q].n) <= w - 6 ? &AF_M : &AF_S;
            text_fit(t, sizeof t, v[q].n, f, w - 6);
            cv_text_in(x, (f == &AF_M ? 18 - AF_M_CAP_Y : 21 - AF_S_CAP_Y), w, f, t,
                       on ? RGB(0, 0, 0) : v[q].act ? T_MID : RGB(250, 250, 250), col);
        }
    }
    cv_blit(0, (uint32_t)(AM_PPP_Y + AM_PPP_H * (int32_t)r));
}
/* the BANNER metal knob of the knob cards (am_knob.c draw_knob_banner's knob: the 270 degree arc in the knob's colour,
 * the ridged skirt, the brushed cap, the dark pointer) at any size: centre (cx, cy) and the arc's outer radius r in
 * px, the rest in the card's proportions; ratio 0..1000 (the value; endless: the pointer, the arc lit round it only).
 * Drawn per pixel, anti-aliased, on bg */
static void am_pp_metal(int32_t cx, int32_t cy, int32_t r, int32_t ratio, int endless, uint16_t col, uint16_t bg)
{
    const int32_t ro = r * 16, ri = ro * 304 / 400, rm = ro * 288 / 400, rc = ro * 200 / 400;
    int32_t rr = ratio < 0 ? 0 : ratio > 1000 ? 1000 : ratio;
    int32_t fill = endless ? -1 : rr * 4320 / 1000, pa = 135 + rr * 270 / 1000, pux, puy, x, y, x0, x1, y0, y1;
    if (fill >= 0 && fill < 64)
        fill = 64;                                      /* (above 0: 4 degrees at least, not a hairline) */
    pux = bk_sin(pa + 90);
    puy = bk_sin(pa);
    {                                                   /* (only what lies in the canvas: a small one, a few pixels) */
        int32_t ylo = -cv_oy, yhi = -cv_oy + (int32_t)cv_h - 1;
        y0 = cy - r - 1 > ylo ? cy - r - 1 : ylo;
        y1 = cy + r + 1 < yhi ? cy + r + 1 : yhi;
        x0 = cx - r - 1 > 0 ? cx - r - 1 : 0;
        x1 = cx + r + 1 < (int32_t)cv_w - 1 ? cx + r + 1 : (int32_t)cv_w - 1;
    }
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            int32_t dx = (x - cx) * 16, dy = (y - cy) * 16, d2 = dx * dx + dy * dy, d, a, k, m;
            uint16_t px = bg;
            if (d2 > (ro + 8) * (ro + 8))
                continue;
            d = (int32_t)bk_isqrt((uint32_t)d2);
            a = bk_atan(dx, dy);
            k = bk_cov(ro, d) - bk_cov(ri, d);          /* the arc's ring */
            if (k > 0) {
                int32_t pos = (a - 2160 + 5760) % 5760; /* from its start, 135 degrees (lower left) */
                if (pos <= 4320)
                    px = ux_mix(px, (endless ? (pos >= (pa - 135) * 16 - 320 && pos <= (pa - 135) * 16 + 320)
                                             : pos <= fill) ? col : RGB(0, 0, 0), k * 100 / 16);
            }
            if ((m = bk_cov(rm, d)) > 0) {              /* the knob */
                int32_t g, lit = d ? -dy * 64 / d : 0, pd;
                if (d > rc) {                           /* the skirt: ridges, lit from above */
                    g = 52 + lit * 30 / 64 + (((a * 48 / 5760) & 1) ? (lit > 0 ? 18 : 6) : 0);
                    if (d > rm - 24 * r / 25)
                        g = g * 6 / 10;
                } else {                                /* the cap: brushed, the cross-shaped sheen */
                    int32_t q = d2 ? 2 * dx * dy / (d2 / 64 + 1) : 0;
                    g = 150 + 70 * (q * q / 64) / 64 - 25 * d / rc;
                    if (d > rc - 16 * r / 25)
                        g = g * 3 / 4 + (dy < 0 ? 40 : 0);
                }
                g = g < 0 ? 0 : g > 245 ? 245 : g;
                pd = (dx * puy - dy * pux) / 1024;      /* the pointer: its distance from the line, 1/16 px */
                if (pd < 0)
                    pd = -pd;
                k = (dx * pux + dy * puy) / 1024;
                if (k > rm * 15 / 100 && k < rm * 80 / 100 && pd < 29 * r / 25) {
                    int32_t w0 = 13 * r / 25, w1 = 29 * r / 25;
                    g = pd < w0 ? 10 : g * (pd - w0) / (w1 - w0) + 10 * (w1 - pd) / (w1 - w0);
                }
                px = ux_mix(px, RGB((uint32_t)g, (uint32_t)g, (uint32_t)(g + 6)), m * 100 / 16);
            }
            cv_pset(x, y, px);
        }
}
/* ---- a PATCH knob turned: the knob alone on the whole screen (as the System Volume view: am_draw_vol) until
 * AM_PP_SHOW_MS after the last turn, then the PATCH page again (AM_D_ALL). Its parts in screen coordinates (ox, oy:
 * where a canvas starts, so a part can be drawn alone in its own small canvas). Static (once a knob): the header band
 * (the page, the knob), the title in the knob's colour, what it does at the bottom. Live (each detent): the metal knob
 * and its two sides (a CC: its value left, "CC n" right; the others: CCW left, CW right, the side turned lit); with
 * ARROWS the band of the two arrows. ---- */
#define AM_PPO_KX 120                                   /* the metal knob: its centre, the arc's outer radius */
#define AM_PPO_KY 138
#define AM_PPO_KR 60
#define AM_PPO_SW 54                                    /* a side's box: 54 x 48, centred on the knob's height */
#define AM_PPO_SH 48
static uint8_t am_kv_ok;                                /* the knob view is on the screen (the static parts drawn) */
static void am_pp_ov_knob(const am_ppov_t *o, int32_t ox, int32_t oy)
{
    int endless = o->t != AM_KT_CC;
    am_pp_metal(AM_PPO_KX - ox, AM_PPO_KY - oy, AM_PPO_KR, (int32_t)(endless ? o->pos : o->v) * 1000 / 127, endless,
                o->col, T_BG);
}
static void am_pp_ov_side(const am_ppov_t *o, int right, int32_t ox, int32_t oy)
{
    int32_t x0 = (right ? 240 - 2 - AM_PPO_SW : 2) - ox, yc = AM_PPO_KY - oy;
    char n[8];
    if (o->t == AM_KT_CC) {
        if (!right) {                                   /* the value, large */
            fmt_int(n, o->v);
            am_big_text(x0, AM_PPO_SW, yc - 12, 26, n, 2, RGB(250, 250, 250), T_BG);
        } else {                                        /* its CC */
            cv_text_in(x0, yc - 16 - AF_S_CAP_Y, AM_PPO_SW, &AF_S, "CC", T_MID, T_BG);
            str_cpy(n, o->act + 3, sizeof n);           /* ("CC 30": the number) */
            cv_text_in(x0, yc + 2 - AF_M_CAP_Y, AM_PPO_SW, &AF_M, n, o->col, T_BG);
        }
        return;
    }
    {                                                   /* the side turned, lit */
        int on = right ? o->dir == 1u : o->dir == 2u;
        uint16_t c = on ? o->col : T_DIM;
        am_mk_tri(right ? x0 + AM_PPO_SW - 10 : x0 + 2, yc - 20, 16, right, c);
        cv_text_in(x0, yc + 4 - AF_M_CAP_Y, AM_PPO_SW, &AF_M, right ? "CW" : "CCW", c, T_BG);
    }
}
static void am_pp_ov_arrows(const am_ppov_t *o, int32_t ox, int32_t oy)   /* ARROWS: the band, y 150 .. 189 */
{
    uint16_t lb = o->dir == 2u ? o->col : T_SURF, rb = o->dir == 1u ? o->col : T_SURF;
    uint16_t lt = o->dir == 2u ? RGB(0, 0, 0) : T_MID, rt = o->dir == 1u ? RGB(0, 0, 0) : T_MID;
    cv_rrect(20 - ox, 150 - oy, 96, 40, -8, lb, T_BG);
    cv_rrect(124 - ox, 150 - oy, 96, 40, -8, rb, T_BG);
    am_mk_tri(30 - ox, 162 - oy, 16, 0, lt);
    am_mk_tri(202 - ox, 162 - oy, 16, 1, rt);
    cv_text(46 - ox, 150 - oy + CAP_IN(M, 40), &AF_M, "CCW", lt);
    cv_text_r(196 - ox, 150 - oy + CAP_IN(M, 40), &AF_M, "CW", rt, rb);
}
static const am_ppov_t *am_ppo;
static void am_pp_ov_paint(void)                        /* the whole knob view, 240 x 240 (cv_oy: which half) */
{
    const am_ppov_t *o = am_ppo;
    char h[24];
    str_cpy(h, "PATCH ", sizeof h);                     /* the header band: "PATCH 3  K5" (as the volume view's) */
    fmt_int(h + str_len(h), (int32_t)apt.page + 1);
    str_cpy(h + str_len(h), "   K", sizeof h - str_len(h));
    fmt_int(h + str_len(h), (int32_t)o->k + 1);
    cv_rect(0, 0, 240, AM_HEAD_H - 1, UX_HEAD);
    cv_rect(0, AM_HEAD_H - 1, 240, 1, UX_BANDLN);
    cv_text_in(0, CAP_IN(S, AM_HEAD_H - 1), 240, &AF_S, h, T_MID, UX_HEAD);
    if (o->act[0]) {                                    /* what it does, at the bottom */
        char t[28];
        text_fit(t, sizeof t, o->act, &AF_S, 228);
        cv_text_in(0, 214 + CAP_IN(S, 20), 240, &AF_S, t, T_MID, T_BG);
    }
    if (o->t && o->enc) {                               /* an encoder: the title over the metal knob, the sides */
        am_big_text(8, 224, 34, 26, o->big, 2, o->col, T_BG);
        am_pp_ov_knob(o, 0, 0);
        am_pp_ov_side(o, 0, 0, 0);
        am_pp_ov_side(o, 1, 0, 0);
        return;
    }
    am_big_text(8, 224, 64, 60, o->big, 3, o->t ? o->col : T_DIM, T_BG);
    if (o->t)
        am_pp_ov_arrows(o, 0, 0);
}
/* the part of the knob a turn changes, from was to now: the pointer (both places) and the arc between the two (or
 * an endless knob's lit stretch, both places), as two rectangles in screen coordinates (x0 y0 x1 y1, inclusive) */
typedef struct { int32_t x0, y0, x1, y1; } am_rect_t;
static void am_rect_pt(am_rect_t *q, int32_t x, int32_t y, int32_t pad)
{
    if (x - pad < q->x0) q->x0 = x - pad;
    if (y - pad < q->y0) q->y0 = y - pad;
    if (x + pad > q->x1) q->x1 = x + pad;
    if (y + pad > q->y1) q->y1 = y + pad;
}
static int32_t am_pp_kang(const am_ppov_t *o)           /* the pointer's angle, degrees (135: the lower left) */
{
    int32_t rr = (int32_t)(o->t != AM_KT_CC ? o->pos : o->v) * 1000 / 127;
    return 135 + (rr > 1000 ? 1000 : rr) * 270 / 1000;
}
static void am_pp_kdirty(const am_ppov_t *was, const am_ppov_t *now, am_rect_t *ptr, am_rect_t *arc)
{
    const int32_t r = AM_PPO_KR, rm = r * 288 / 400, ri = r * 304 / 400;
    int32_t a0 = am_pp_kang(was), a1 = am_pp_kang(now), lo, hi, a, k;
    ptr->x0 = ptr->y0 = arc->x0 = arc->y0 = 1 << 20;
    ptr->x1 = ptr->y1 = arc->x1 = arc->y1 = -(1 << 20);
    for (k = 0; k < 2; k++) {                           /* the pointer, from 15 % to 80 % of the knob, where it was and is */
        int32_t pa = k ? a1 : a0, c = bk_sin(pa + 90), sn = bk_sin(pa);
        am_rect_pt(ptr, AM_PPO_KX + c * rm * 15 / 102400, AM_PPO_KY + sn * rm * 15 / 102400, 6);
        am_rect_pt(ptr, AM_PPO_KX + c * rm * 80 / 102400, AM_PPO_KY + sn * rm * 80 / 102400, 6);
    }
    lo = a0 < a1 ? a0 : a1;
    hi = a0 < a1 ? a1 : a0;
    if (now->t != AM_KT_CC) {                           /* endless: the lit stretch, +-20 degrees round the pointer */
        lo -= 22;
        hi += 22;
    }
    for (a = lo; ; a += 5) {                            /* the arc's ring between the two, every 5 degrees */
        int32_t aa = a > hi ? hi : a, c = bk_sin(aa + 90), sn = bk_sin(aa);
        am_rect_pt(arc, AM_PPO_KX + c * (r + 1) / 1024, AM_PPO_KY + sn * (r + 1) / 1024, 3);
        am_rect_pt(arc, AM_PPO_KX + c * (ri - 1) / 1024, AM_PPO_KY + sn * (ri - 1) / 1024, 3);
        if (aa == hi)
            break;
    }
}
static void am_pp_ov_rect(const am_ppov_t *o, am_rect_t q)   /* that rectangle of the knob, drawn again */
{
    const int32_t kx0 = AM_PPO_KX - AM_PPO_KR - 2, ky0 = AM_PPO_KY - AM_PPO_KR - 2, kx1 = kx0 + 2 * AM_PPO_KR + 4,
                  ky1 = ky0 + 2 * AM_PPO_KR + 4;
    if (q.x0 < kx0) q.x0 = kx0;
    if (q.y0 < ky0) q.y0 = ky0;
    if (q.x1 > kx1) q.x1 = kx1;
    if (q.y1 > ky1) q.y1 = ky1;
    if (q.x1 < q.x0 || q.y1 < q.y0)
        return;
    cv_begin((uint32_t)(q.x1 - q.x0 + 1), (uint32_t)(q.y1 - q.y0 + 1), T_BG);
    am_pp_ov_knob(o, q.x0, q.y0);
    cv_blit((uint32_t)q.x0, (uint32_t)q.y0);
}
/* each detent: only what moved, each its own small canvas (the panel is written at 12 MHz with no tearing sync: a big
 * area takes longer than its 60 Hz refresh and shows half old, half new; a few small rectangles do not): the
 * knob's pointer and the arc between was and now; a side only when what it shows changed ("CC n" never) */
static void am_pp_ov_live(const am_ppov_t *o, const am_ppov_t *was)
{
    cv_oy = 0;
    if (o->t && o->enc) {
        int32_t sy = AM_PPO_KY - AM_PPO_SH / 2;
        int cc = o->t == AM_KT_CC;
        am_rect_t ptr, arc;
        am_pp_kdirty(was, o, &ptr, &arc);
        am_pp_ov_rect(o, ptr);
        am_pp_ov_rect(o, arc);
        if (cc ? o->v != was->v : o->dir != was->dir) {
            cv_begin(AM_PPO_SW, AM_PPO_SH, T_BG);
            am_pp_ov_side(o, 0, 2, sy);
            cv_blit(2, (uint32_t)sy);
        }
        if (!cc && o->dir != was->dir) {
            cv_begin(AM_PPO_SW, AM_PPO_SH, T_BG);
            am_pp_ov_side(o, 1, 240 - 2 - AM_PPO_SW, sy);
            cv_blit(240 - 2 - AM_PPO_SW, (uint32_t)sy);
        }
    } else if (o->t && o->dir != was->dir) {
        cv_begin(204, 42, T_BG);
        am_pp_ov_arrows(o, 18, 149);
        cv_blit(18, 149);
    }
}
/* the knob view (am_ui_frame, while apt.kshow): another knob (or the first): the whole screen, as two canvases; the
 * same knob turned: only its live parts; nothing changed: nothing drawn */
static void am_draw_kview(int all)
{
    am_ppov_t o;
    uint32_t sk = (uint32_t)((const uint8_t *)&o.v - (const uint8_t *)&o);   /* (the static part's size) */
    am_pp_ov(apt.kshow - 1u, &o);
    if (all || !am_kv_ok || memcmp(&o, &am_ppo_shown, sk)) {
        am_ppo = &o;
        cv_begin(240, 120, T_BG);
        cv_oy = 0;
        am_pp_ov_paint();
        cv_blit(0, 0);
        cv_begin(240, 120, T_BG);
        cv_oy = -120;
        am_pp_ov_paint();
        cv_blit(0, 120);
        cv_oy = 0;
        am_ppo_full++;
    } else if (memcmp(&o.v, &am_ppo_shown.v, sizeof o - sk)) {
        am_pp_ov_live(&o, &am_ppo_shown);
        am_ppo_live++;
    } else {
        return;
    }
    am_ppo_shown = o;
    am_kv_ok = 1;
}
static void am_draw_patch(int all)
{
    am_card_t now[8];
    uint32_t r, i;
    am_pp_cards(now);
    {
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
typedef struct {
    uint8_t w, lv, cap, pick, linked, none, dir;
} am_vshow_t;
static am_vshow_t am_vshown;
static uint8_t am_vshown_ok;
static void am_vol_view(am_vshow_t *s)
{
    uint32_t w = amm.vshow == 2u ? 1u : 0u, f = w ? 2u : 3u;
    memset(s, 0, sizeof *s);
    s->w = (uint8_t)w;
    s->lv = amm.vol[w];
    s->cap = am.fphys[f];
    s->pick = (uint8_t)((amm.vpick >> w) & 1u);
    s->linked = amm.linked;
    s->none = amm.vnone[w];
    s->dir = (uint8_t)(amm.ccn > 0 || (amm.cckey && amm.ccn >= 0) ? 1u : 2u);
}
static const am_vshow_t *am_vp;
static void am_vol_paint(void)
{
    const am_vshow_t *s = am_vp;
    const int32_t x0 = 20, bw = 200, y = 150, bh = 26;
    char n[12];
    const char *t, *u;
    uint16_t lvc = s->pick ? RGB(250, 250, 250) : RGB(170, 170, 170);
    cv_rect(0, 0, 240, AM_HEAD_H - 1, UX_HEAD);         /* the header band, its rule */
    cv_rect(0, AM_HEAD_H - 1, 240, 1, UX_BANDLN);
    cv_text_in(0, CAP_IN(S, AM_HEAD_H - 1), 240, &AF_S, "MOUSE MODE", T_MID, UX_HEAD);
    am_big_text(8, 224, 34, 24, s->w ? "INPUT VOL" : "SYSTEM VOL", 2, UX_NAME, T_BG);
    if (!s->linked) {
        t = s->w ? "--" : s->dir == 1u ? "VOL +" : "VOL -";
        u = s->w ? "INPUT VOL (NO HELPER)" : "VOL (NO HELPER): VOLUME KEYS";
    } else if (s->none) {
        t = "--";
        u = s->w ? "NO INPUT DEVICE" : "NO OUTPUT DEVICE";
    } else {
        if (s->lv <= 100u) {
            fmt_int(n, s->lv);
            str_cpy(n + str_len(n), "%", sizeof n - str_len(n));
        } else {
            str_cpy(n, "--", sizeof n);
        }
        t = n;
        u = s->pick ? (s->w ? "FADER 3: WINDOWS INPUT" : "FADER 4: WINDOWS OUTPUT") : "MOVE THE FADER TO THE MARK";
    }
    am_big_text(8, 224, 72, 60, t, 3, s->linked && !s->none ? lvc : T_MID, T_BG);
    cv_rrect(x0, y, bw, bh, 6, RGB(40, 40, 40), T_BG);  /* the track, the level */
    if (s->linked && s->lv <= 100u && s->lv * (uint32_t)bw / 100u >= 12u)
        cv_rrect(x0, y, (int32_t)s->lv * bw / 100, bh, 6, s->pick ? BK_COL[s->w ? 2 : 3] : RGB(110, 110, 110),
                 RGB(40, 40, 40));
    if (s->linked && !s->pick && s->lv <= 100u) {       /* soft takeover: the level to reach */
        int32_t mx = x0 + (int32_t)s->lv * (bw - 3) / 100;
        cv_rect(mx, y - 9, 3, 7, UX_NAME);
        cv_rect(mx, y + bh + 2, 3, 7, UX_NAME);
    }
    if (s->cap != 0xFFu) {                              /* the cap: where the fader stands */
        int32_t cx = x0 + (int32_t)s->cap * (bw - 10) / 127;
        cv_rect(cx, y - 4, 10, bh + 8, s->pick || !s->linked ? RGB(235, 235, 235) : RGB(110, 110, 110));
        cv_rect(cx + 4, y - 4, 1, bh + 8, RGB(30, 30, 30));
    }
    cv_text_in(0, 196 + CAP_IN(S, 20), 240, &AF_S, u, s->pick && s->linked ? T_MID : UX_NAME, T_BG);
}
static void am_draw_vol(int all)
{
    am_vshow_t s;
    am_vol_view(&s);
    if (!all && am_vshown_ok && !memcmp(&s, &am_vshown, sizeof s))
        return;
    am_vp = &s;
    cv_begin(240, 120, T_BG);
    cv_oy = 0;
    am_vol_paint();
    cv_blit(0, 0);
    cv_begin(240, 120, T_BG);
    cv_oy = -120;
    am_vol_paint();
    cv_blit(0, 120);
    cv_oy = 0;
    am_vshown = s;
    am_vshown_ok = 1;
}

static void am_ui_frame(void)
{
    uint32_t d = am.dirty, act;
    am.dirty = 0;
    act = (fm1_ms - am_rx_ms < 120u && am_rx_count) << 1 | (fm1_ms - am_tx_ms < 120u && am_tx_count) |
          (usb.config ? 4u : 0u);
    if (am.pers == AM_P_DUMB && (am.page == AM_PG_MOUSE || am.page == AM_PG_PADS) && amm.vshow) {
        am_draw_vol((d & AM_D_BODY) != 0);              /* (the volume view: the whole screen; AM_D_ALL when it goes) */
        if (d & AM_D_PADS)
            am_draw_pads();
        return;
    }
    am_vshown_ok = 0;
    if (am.pers == AM_P_DUMB && am.page == AM_PG_PATCH && apt.kshow) {
        am_draw_kview((d & AM_D_BODY) != 0);            /* (a PATCH knob turned: the whole screen, as the volume) */
        if (d & AM_D_PADS)
            am_draw_pads();
        return;
    }
    if (am_kv_ok) {                                     /* the knob view gone (its time up, another page): all again */
        am_kv_ok = 0;
        d = AM_D_ALL;
    }
    if ((d & AM_D_HEAD) || act != am_head_act)
        am_draw_head();
    if (am.pers == AM_P_MCU) {
        if (d & (AM_D_BODY | AM_D_CARDS))
            am_draw_daw();
    } else if (am.pers == AM_P_DUMB && (am.page == AM_PG_GLOBAL || (am.page == AM_PG_KEYS && am.gcurve))) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, AM_STRIP_Y - AM_HEAD_H, T_BG);
            am_shown_ok = 0;
        }
        if (d & (AM_D_CARDS | AM_D_BODY))
            am_draw_global();
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_PADS) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, AM_STRIP_Y - AM_HEAD_H, T_BG);
            am_shown_ok = 0;
        }
        if (d & (AM_D_CARDS | AM_D_BODY))
            am_draw_padpage();
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_FADERS) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, AM_STRIP_Y - AM_HEAD_H, T_BG);
            am_shown_ok = 0;                            /* (the knob cards: drawn again when back) */
        }
        if (d & (AM_D_CARDS | AM_D_BODY))
            am_draw_faders((d & AM_D_BODY) != 0);
    } else if (am.pers == AM_P_DUMB && am.page == AM_PG_PATCH) {
        if (d & AM_D_BODY) {
            lcd_fill(0, AM_HEAD_H, 240, AM_FOOT_Y - AM_HEAD_H, T_BG);   /* (the pads: the strip's room too) */
            am_shown_ok = 0;                            /* (the knob cards: drawn again when back) */
            am_pp_shown_ok = 0;
        }
        if (d & (AM_D_CARDS | AM_D_BODY | AM_D_PADS))  /* (the pad cards follow the LEDs: AM_D_PADS too) */
            am_draw_patch((d & AM_D_BODY) != 0);
    } else if (d & (AM_D_CARDS | AM_D_BODY)) {
        if (d & AM_D_BODY)
            lcd_fill(0, AM_HEAD_H, 240, AM_STRIP_Y - AM_HEAD_H, T_BG);
        am_draw_cards((d & AM_D_BODY) != 0);
    }
    if ((d & AM_D_STRIP) && !(am.pers == AM_P_DUMB && am.page == AM_PG_PATCH))   /* (PATCH: the pads are there) */
        am_draw_strip();
    if (d & AM_D_FOOT)
        am_draw_foot();
    if (d & AM_D_PADS)
        am_draw_pads();
}

static void am_ui_boot(void)                            /* the power-on screen */
{
    lcd_fill(0, 0, 240, 240, UX_HEAD);
    draw_text_line(0, 84, 240, &AF_L, "ARBI MIDI", RGB(250, 250, 250), UX_HEAD, 1);
    draw_text_line(0, 124, 240, &AF_S, "SMK-37 ELITE CONTROLLER", UX_NAME, UX_HEAD, 1);
    draw_text_line(0, 142, 240, &AF_S, "STAGE 3: FM1 REMOTE", RGB(160, 160, 160), UX_HEAD, 1);
    lcd_fill(0, 236, 240, 4, UX_BAND);
}
