/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI host test (stage 2): learn, banks and pages, soft takeover, the horizontal fader strip, program change,
 * knob acceleration, chord names, pads, the pedal, the settings record (v2, v1 migration, CRC reject, sector
 * change-over, a failed program) on a NOR flash model; the screens as PPM files (argv[1]: their folder).
 * Run: firmware/arbi_midi/test/run.sh */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

/* ---- the screen: a 240 x 240 RGB565 frame; what is drawn also goes to bigscreen.c (the Deck's SMK SCREEN) ---- */
static uint16_t fb[240 * 240];
static uint32_t lcd_px, lcd_fills;                      /* (what reaches the screen: pixels sent, areas filled) */
static void lcd_sync(void) {}
#define FELUCCA_BIGSCREEN 1
#define FELUCCA_BT 0
#include "bigscreen.c"
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    bs_capture(x, y, w, h, px, 0);
    lcd_px += w * h;
    for (uint32_t j = 0; j < h; j++)
        for (uint32_t i = 0; i < w; i++)
            if (x + i < 240 && y + j < 240) {
                uint16_t c = px[j * w + i];
                fb[(y + j) * 240 + x + i] = (uint16_t)((c >> 8) | (c << 8));
            }
}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    if (x < 240u && y < 240u)
        bs_capture(x, y, x + w > 240u ? 240u - x : w, y + h > 240u ? 240u - y : h, 0, c);   /* (as lcd.c clips) */
    lcd_fills++;
    lcd_px += w * h;
    for (uint32_t j = 0; j < h; j++)
        for (uint32_t i = 0; i < w; i++)
            if (x + i < 240 && y + j < 240)
                fb[(y + j) * 240 + x + i] = c;
}
static int str_eq(const char *a, const char *b) { return strcmp(a, b) == 0; }
static unsigned str_len(const char *s) { return (unsigned)strlen(s); }
static void str_cpy(char *d, const char *s, unsigned max)
{
    unsigned i = 0;
    if (!max) return;
    while (s[i] && i + 1 < max) { d[i] = s[i]; i++; }
    d[i] = 0;
}
static void fmt_int(char *b, int32_t v) { sprintf(b, "%d", (int)v); }
#include "gfx.c"
#include "am_core.h"

/* ---- the firmware's surroundings ---- */
static volatile uint32_t fm1_ms = 5000;
static struct { uint8_t config, suspended; } usb = {1, 0};
#include "am_hid.h"
#define MQ 64u
static uint32_t mo_w, mo_r;
static uint32_t sent[4096], nsent;                      /* the USB MIDI packets sent */
static uint32_t mkl_asks, mkl_ask_off;                 /* (LIVE meters) am_mkl_ask's SysEx on ARBI KEYS: counted here,
                                                         * left out of sent[] (the tests of what goes out stay as they were) */
static void midi_out_event(uint32_t p)
{
    uint32_t c = (p >> 4) & 15u, cin = p & 15u, b0 = (p >> 8) & 255u, b1 = (p >> 16) & 255u, b2 = p >> 24;
    if (c == 1u && ((cin == 4u && b0 == 0xF0u && b1 == 0x7Du) || (cin == 4u && b0 == 'M' && b1 == 'K' && b2 == 1u)))
        return;
    if (c == 1u && cin == 6u && b1 == 0xF7u) {
        mkl_asks++;
        mkl_ask_off = b0;
        return;
    }
    if (nsent < 4096) sent[nsent++] = p;
}
static void fm1_wdt_feed(void) {}
static uint8_t wire[64];                                /* (stage 3) the last SysEx sent (PANEL) */
static uint32_t wire_n, nwire;
static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    if (n <= sizeof wire) { memcpy(wire, p, n); wire_n = n; }
    nwire++;
    return 0;
}
#define SMK_NPAD 16u
static struct { uint32_t buttons; uint8_t pad_press[SMK_NPAD]; uint16_t wheel[2]; } fm1_in;   /* (wheel: v13 CALIBRATE) */
#define SMK_NLED 19u
static uint8_t fm1_led[SMK_NLED];                      /* (the button LEDs: DAW MODE) */
#define PADLED_N 16u
static uint32_t padled_rgb[PADLED_N];
static void padled_set(uint32_t p, uint8_t r, uint8_t g, uint8_t b) { padled_rgb[p] = (uint32_t)r << 16 | g << 8 | b; }
static void padled_flush(void) {}

/* ---- a NOR flash model of the settings window: erase sets 0xFF, program only clears bits ---- */
/* the titles' two sectors (am_store.c AM_TT_LO..): their own model, so the settings' counts stay as they were */
#define TT_BASE 0xF0000u
static uint8_t tnor[0x2000];
static int tnor_erases, tnor_progs;
static int tt_in(uint32_t off, uint32_t n) { return off >= TT_BASE && off + n <= TT_BASE + sizeof tnor; }
/* (stage 2p) the PATCH pages' three sectors 0xED000.. and their titles' 0xFE000: a model each */
#define PP_BASE 0xED000u
#define PS_BASE 0xFE000u
static uint8_t pnor[0x3000], snor[0x1000];
static int pnor_erases, pnor_progs, snor_erases, snor_progs, snor_cut_next;
static uint8_t *pp_at(uint32_t off, uint32_t n)
{
    if (off >= PP_BASE && off + n <= PP_BASE + sizeof pnor) return pnor + off - PP_BASE;
    if (off >= PS_BASE && off + n <= PS_BASE + sizeof snor) return snor + off - PS_BASE;
    return 0;
}
#define FL_BASE 0xF2000u
static uint8_t nor[0x2000];
static int nor_erases, nor_progs, nor_fail_next_prog;
static int am_fl_read(uint32_t off, void *dst, uint32_t n)
{
    if (tt_in(off, n)) { memcpy(dst, tnor + off - TT_BASE, n); return 0; }
    if (pp_at(off, n)) { memcpy(dst, pp_at(off, n), n); return 0; }
    if (off < FL_BASE || off + n > FL_BASE + sizeof nor) return -1;
    memcpy(dst, nor + off - FL_BASE, n);
    return 0;
}
static int am_fl_erase(uint32_t off)
{
    if (tt_in(off, 0x1000u) && !(off & 0xFFFu)) { memset(tnor + off - TT_BASE, 0xFF, 0x1000u); tnor_erases++; return 0; }
    if (pp_at(off, 0x1000u) && !(off & 0xFFFu)) { memset(pp_at(off, 0x1000u), 0xFF, 0x1000u); if (off >= PS_BASE) snor_erases++; else pnor_erases++; return 0; }
    if (off < FL_BASE || off + 0x1000u > FL_BASE + sizeof nor || (off & 0xFFFu)) return -1;
    memset(nor + off - FL_BASE, 0xFF, 0x1000u);
    nor_erases++;
    return 0;
}
static int am_fl_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    if (tt_in(off, n)) { tnor_progs++; for (uint32_t i = 0; i < n; i++) tnor[off - TT_BASE + i] &= s[i]; return 0; }
    if (pp_at(off, n)) {
        uint8_t *d = pp_at(off, n);
        if (off >= PS_BASE) { snor_progs++; if (snor_cut_next) { snor_cut_next = 0; n /= 3; } } else pnor_progs++;
        for (uint32_t i = 0; i < n; i++) d[i] &= s[i];
        return 0;
    }
    if (off < FL_BASE || off + n > FL_BASE + sizeof nor) return -1;
    nor_progs++;
    if (nor_fail_next_prog) { nor_fail_next_prog = 0; n /= 2; }   /* a cut half-way */
    for (uint32_t i = 0; i < n; i++) nor[off - FL_BASE + i] &= s[i];
    return 0;
}
#include "am_store.c"
#include "am_chord.c"
#include "am_knob.c"
#include "am_proto_midi.c"
#include "am_proto_panel.c"
#include "am_proto_mcu.c"
#include "am_map.c"
#include "am_keys.c"
#include "am_play.c"
#include "am_mouse.c"
#include "am_v2.c"
#include "am_personality.c"
#include "am_patch.c"
#include "am_ableton.c"
#include "am_ui.c"
#define AM_HOST_TEST
#ifndef FM1_NENC
#define FM1_NENC 8
#endif
static uint32_t fm1__lock(void) { return 0; }
static void fm1__unlock(uint32_t v) { (void)v; }
#include "am_enc.c"
/* the knob decoder: a knob turned n detents (dir +1 clockwise), detent_us apart, each quarter uneven (+-30 %),
 * read every 1.6 ms frame from a random phase; hal 1: the HAL's decoder (hal/smk_input.h smk__encoders, copied
 * here as the reference: 2 frames to hold, 4 good transitions) instead of am_enc.c's. Returns the detents read. */
static uint32_t enc_rng = 12345u;
static uint32_t enc_rand(void) { enc_rng = enc_rng * 1103515245u + 12345u; return enc_rng >> 8; }
static int32_t enc_sim(int hal, int32_t dir, uint32_t n, uint32_t detent_us, int bounce)
{
    static const uint8_t CW[4] = {0, 2, 3, 1};          /* clockwise: B leads (the HAL's +) */
    uint32_t t[4 * 64 + 1], i, k = 0, f, tend, last = 0xFF, hist = 0;
    int32_t cnt = 0, steps = 0, s0;
    uint64_t acc = 30000;
    for (i = 0; i < 4u * n; i++) {
        acc += detent_us / 4u * (70u + enc_rand() % 61u) / 100u;
        t[i] = (uint32_t)acc;
    }
    tend = (uint32_t)acc + 60000u;
    am_enc_init();
    s0 = am_enc_take(2);
    for (f = enc_rand() % 1600u; f < tend; f += 1600u) {
        uint32_t q, cur;
        while (k < 4u * n && t[k] <= f)
            k++;
        q = dir > 0 ? k & 3u : (4u - (k & 3u)) & 3u;
        if (bounce && (k & 3u) && enc_rand() % 100u < 5u)
            q = (q + (dir > 0 ? 3u : 1u)) & 3u;         /* (contact bounce: back a state for a frame) */
        cur = CW[q];
        if (!hal) {
            am_enc_feed(2, cur);
            continue;
        }
        if (last == 0xFFu) {                            /* (smk__encoders, as it is) */
            last = cur;
            hist = cur * 0x15u;
            continue;
        }
        if (cur != last) {
            last = cur;
            continue;
        }
        if (cur == (hist & 3u))
            continue;
        hist = ((hist << 2) | cur) & 0x3Fu;
        if (hist == 0x07u || hist == 0x1Eu || hist == 0x21u || hist == 0x38u)
            cnt--;
        else if (hist == 0x0Bu || hist == 0x12u || hist == 0x2Du || hist == 0x34u)
            cnt++;
        if (cnt >= 4 || cnt <= -4) {
            steps += cnt / 4;
            cnt -= cnt / 4 * 4;
        }
    }
    return hal ? steps : am_enc_take(2) + s0;
}

/* the Deck's side of SMK SCREEN, as TIMER5 + the PC would: the report ring's SCREEN_UP pieces taken, put back
 * together, the RECTs decoded (FM Buddy's Big Screen v2) into scr_fb; the other reports dropped */
static uint16_t scr_fb[240 * 240];
static uint8_t scr_m[256];
static uint32_t scr_n, scr_infos, scr_syncs, scr_rects, scr_bad;
static void scr_msg(const uint8_t *b, uint32_t n)
{
    uint16_t cache[64] = {0}, prev = 0;
    uint32_t x, y, w, rows, k = 13, p = 0, i, run;
    if (n < 6 || b[0] != 0xF0 || b[1] != 0x7D || b[2] != 'B' || b[3] != 'S' || b[n - 1] != 0xF7) {
        scr_bad++;
        return;
    }
    if (b[4] == 1) { scr_infos++; return; }
    if (b[4] == 3) { scr_syncs++; return; }
    if (b[4] != 2 || n < 14) { scr_bad++; return; }
    x = b[5] | b[6] << 7; y = b[7] | b[8] << 7; w = b[9] | b[10] << 7; rows = b[11] | b[12] << 7;
    scr_rects++;
#define SCR_PUT(c) do { if (p < w * rows && x + p % w < 240 && y + p / w < 240) scr_fb[(y + p / w) * 240 + x + p % w] = (c); p++; } while (0)
    while (k < n - 1) {
        uint8_t c = b[k++];
        if (c < 0x40) { prev = cache[c]; SCR_PUT(prev); }
        else if (c < 0x60) { for (i = 0; i <= (c & 31u); i++) SCR_PUT(prev); }
        else if (c < 0x70) { run = 33u + ((c & 15u) << 7 | b[k++]); for (i = 0; i < run; i++) SCR_PUT(prev); }
        else { prev = (uint16_t)((c & 3u) << 14 | b[k] << 7 | b[k + 1]); k += 2; cache[bs_hash(prev)] = prev; SCR_PUT(prev); }
    }
#undef SCR_PUT
    if (p != w * rows) scr_bad++;
}
static void scr_take(void)
{
    while (am_vq_r != am_vq_w) {
        const uint8_t *q = am_vq[am_vq_r++ % AM_VQ];
        if (q[0] != AM_VH_SCREEN_UP) continue;
        if (q[2] & 1u) scr_n = 0;
        if (scr_n + q[3] <= sizeof scr_m) { memcpy(scr_m + scr_n, q + 4, q[3]); scr_n += q[3]; }
        if (q[2] & 2u) { scr_msg(scr_m, scr_n); scr_n = 0; }
    }
}
#define AM_SCR_YIELD() scr_take()
#include "am_screen.c"

static const char *dir = ".";
static void dump(const char *name)
{
    char p[512];
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    if (!f) return;
    fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2),
                                (unsigned char)((c & 31) << 3)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static void frame(void) { am_ui_frame(); }
static void redraw(void) { lcd_fill(0, 0, 240, 240, T_BG); am.dirty = AM_D_ALL; am_shown_ok = 0; am_ui_frame(); }
static void ev(uint32_t kind, uint32_t id, int32_t val)
{
    am_ev_t e = {(uint8_t)kind, (uint8_t)id, (int16_t)val};
    if (kind == AM_EV_BTN) {
        if (val) fm1_in.buttons |= 1u << id;
        else fm1_in.buttons &= ~(1u << id);
    }
    am_pers_event(&e);
}
static void press(uint32_t b) { ev(AM_EV_BTN, b, 1); ev(AM_EV_BTN, b, 0); }
/* the last message of a kind sent (status high nibble st): its channel, d1, d2; 0 = none */
static int last_msg(uint32_t st, int *ch, int *d1, int *d2)
{
    for (int i = (int)nsent - 1; i >= 0; i--)
        if (((sent[i] >> 8) & 0xF0u) == st) {
            if (ch) *ch = (int)((sent[i] >> 8) & 15u);
            if (d1) *d1 = (int)((sent[i] >> 16) & 127u);
            if (d2) *d2 = (int)((sent[i] >> 24) & 127u);
            return 1;
        }
    return 0;
}
static int count_msg(uint32_t st)
{
    int n = 0;
    for (uint32_t i = 0; i < nsent; i++) n += ((sent[i] >> 8) & 0xF0u) == st;
    return n;
}
/* the bytes sent on the Mackie cable (ARBI MACKIE) from packet i0 on, as a MIDI byte stream (CIN -> length) */
static uint32_t mk_bytes(uint32_t i0, uint8_t *o, uint32_t max)
{
    static const uint8_t LEN[16] = {0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1};
    uint32_t n = 0;
    for (uint32_t i = i0; i < nsent; i++) {
        if (((sent[i] >> 4) & 15u) != AM_CBL_MACKIE) continue;
        for (uint32_t k = 0; k < LEN[sent[i] & 15u] && n < max; k++) o[n++] = (uint8_t)(sent[i] >> (8 + 8 * k));
    }
    return n;
}
static int mk_is(uint32_t i0, const uint8_t *want, uint32_t n)
{
    uint8_t b[512];
    uint32_t m = mk_bytes(i0, b, sizeof b);
    if (m != n || memcmp(b, want, n)) {
        printf("  mackie bytes (%u):", m);
        for (uint32_t i = 0; i < m && i < 48; i++) printf(" %02X", b[i]);
        printf("\n");
        return 0;
    }
    return 1;
}
static void mk_in(uint8_t a, uint8_t b, uint8_t c)
{
    uint8_t p[3] = {a, b, c};
    am_pers_rx_cable(p, AM_CBL_MACKIE);
}
static void mk_sx(const uint8_t *p, uint32_t n) { am_pers_rx_mackie_sx(p, n); }
/* the notes sent from packet `from` on: every note-on ended by exactly one note-off of its note, channel and cable; no
 * note-on to a note still sounding, no note-off to one not sounding, none left sounding */
static int bal_ok(uint32_t from)
{
    static uint8_t on[16][16][128];
    memset(on, 0, sizeof on);
    for (uint32_t i = from; i < nsent; i++) {
        uint32_t c = (sent[i] >> 4) & 15u, st = (sent[i] >> 8) & 0xFFu, n = (sent[i] >> 16) & 0x7Fu, v = (sent[i] >> 24) & 0x7Fu;
        if ((st & 0xF0u) == 0x90u && v) {
            if (on[c][st & 15u][n]) return 0;
            on[c][st & 15u][n] = 1;
        } else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u) {
            if (!on[c][st & 15u][n]) return 0;
            on[c][st & 15u][n] = 0;
        }
    }
    for (uint32_t c = 0; c < 16u; c++)
        for (uint32_t h = 0; h < 16u; h++)
            for (uint32_t n = 0; n < 128u; n++)
                if (on[c][h][n]) return 0;
    return 1;
}
static void run_ms(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 5) { fm1_ms += 5; am_pers_poll(); } }
/* a knob turned by single detents dt ms apart */
static void turn(uint32_t k, int n, uint32_t dt)
{
    for (int i = 0; i < (n < 0 ? -n : n); i++) { fm1_ms += dt; ev(AM_EV_ENC, k, n < 0 ? -1 : 1); }
}
/* the stage 2m routing (keys, wheels, pedal on ARBI KEYS; knobs, faders, pads on ARBI MIDI), one port each, for the
 * tests written before stage 2q (its own section sets legacy_ports 0); only in RAM, the record keeps BOTH */
static int legacy_ports = 1;
static void boot(void)                                  /* as am_main: load, init */
{
    memset(&am, 0, sizeof am);
    memset(am_fshown, 0, sizeof am_fshown);
    fm1_in.buttons = 0;
    am_store_load(1);
    am_titles_load();
    am_pp_load();
    am_pers_init();
    if (legacy_ports && am.sport[AM_SRC_KEYS] == AM_PT_BOTH && am.sport[AM_SRC_KNOBS] == AM_PT_BOTH) {
        am.sport[AM_SRC_KEYS] = am.sport[AM_SRC_BEND] = am.sport[AM_SRC_MODW] = am.sport[AM_SRC_PEDAL] = AM_PT_KEYS;
        am.sport[AM_SRC_KNOBS] = am.sport[AM_SRC_FADERS] = AM_PT_MIDI;
        if (am.sport[AM_SRC_PADS] == AM_PT_BOTH)
            am.sport[AM_SRC_PADS] = AM_PT_MIDI;
    }
}
static void chord(const char *want, int n, const int *notes)
{
    uint32_t pcs = 0, low = 128;
    char out[16];
    for (int i = 0; i < n; i++) { pcs |= 1u << (notes[i] % 12); if ((uint32_t)notes[i] < low) low = (uint32_t)notes[i]; }
    am_chord_name(pcs, low % 12u, out);
    checks++;
    if (strcmp(out, want)) { fails++; printf("FAIL chord: want \"%s\" got \"%s\"\n", want, out); }
}

int main(int argc, char **argv)
{
    am_splash_on = 0;                                   /* (a mode's splash: only where the test looks at it) */
    int ch, d1, d2;
    if (argc > 1) dir = argv[1];
    memset(nor, 0xFF, sizeof nor);
    memset(tnor, 0xFF, sizeof tnor);
    memset(pnor, 0xFF, sizeof pnor);
    memset(snor, 0xFF, sizeof snor);
    ux.style = ST_BANNER;
    palette_set(0);

    /* ===== 0. the knob decoder (am_enc.c): every detent read, slow to very fast (the HAL's lost them past ~75 a
     * second: a fast turn read as few detents, so fast mouse moves went slow) ===== */
    {
        static const uint32_t US[] = {100000, 40000, 20000, 15000, 12000, 10000, 8000, 6000, 5000};
        int32_t lost_hal = 0;
        uint32_t i;
        for (i = 0; i < sizeof US / sizeof US[0]; i++) {
            int32_t cw = enc_sim(0, 1, 40, US[i], 0), ccw = enc_sim(0, -1, 40, US[i], 0), b = enc_sim(0, 1, 40, US[i], 1);
            int32_t hal = enc_sim(1, 1, 40, US[i], 0);
            printf("knob decoder: %3u ms a detent: %d / %d / bounce %d of 40 (HAL: %d)\n", US[i] / 1000u, cw, ccw, b,
                   hal < 0 ? -hal : hal);
            CHECK(cw >= (US[i] < 6000u ? 39 : 40) && cw <= 40 && ccw <= -39 && ccw >= -40 && b >= 36 && b <= 40);   /* (5 ms, quarters +-30 %: one may go) */
            if (US[i] <= 10000u)
                lost_hal += 40 - (hal < 0 ? -hal : hal);
        }
        CHECK(lost_hal > 100);                          /* (the HAL's: most lost at 10 ms and faster) */
        am_enc_init();                                  /* bounce at rest, a state skipped */
        am_enc_feed(2, 0);
        am_enc_feed(2, 2); am_enc_feed(2, 0); am_enc_feed(2, 2); am_enc_feed(2, 0);
        CHECK(am_enc_take(2) == 0);
        am_enc_feed(2, 2); am_enc_feed(2, 1); am_enc_feed(2, 0);   /* (0 2 [3] 1 0: 3 skipped) */
        CHECK(am_enc_take(2) == 1);
        am_enc_feed(2, 1); am_enc_feed(2, 2); am_enc_feed(2, 0);   /* (anticlockwise, 3 skipped) */
        CHECK(am_enc_take(2) == -1);
    }

    /* ===== 1. blank flash: the defaults ===== */

    boot();
    CHECK(am_st.slot == -1 && am.kbank == 0 && am.fbank == 0 && am.prog == 0 && am.page == AM_PG_KNOBS);
    CHECK(am.kcc[0][0] == 20 && am.kcc[0][7] == 27 && am.kcc[1][0] == 28 && am.kcc[2][0] == 36 && am.kcc[3][7] == 51);
    CHECK(am.fcc[0][0] == 52 && am.fcc[0][3] == 55 && am.fcc[1][0] == 56 && am.fcc[2][0] == 60 && am.fcc[3][3] == 67);
    {
        char t[16];
        am_pers_title(t, sizeof t);
        CHECK(strcmp(t, "KNOBS A") == 0);
        CHECK(strcmp(AM_PERS_NAME[AM_P_DUMB], "MIDI CTRL") == 0);
    }
    redraw();
    dump("knobs_a");

    /* ===== 2. knob acceleration ===== */
    nsent = 0;
    turn(2, 10, 100);                                   /* slow: exactly 1 per detent */
    CHECK(am.cc[0][2] == 74);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && ch == 0 && d1 == 22 && d2 == 74);
    turn(2, -1, 300);
    CHECK(am.cc[0][2] == 73);
    turn(3, 1, 500);                                    /* (the first detent: 1) */
    turn(3, 5, 50);                                     /* 40..60 ms: 2 */
    CHECK(am.cc[3][0] == 64 && am.cc[0][3] == 65 + 10);
    turn(4, 1, 500);
    turn(4, 3, 30);                                     /* 25..40: 4 */
    CHECK(am.cc[0][4] == 65 + 12);
    am.cc[0][5] = 0;
    turn(5, 1, 500);
    turn(5, 3, 20);                                     /* 15..25: 8 */
    CHECK(am.cc[0][5] == 1 + 24);
    am.cc[0][6] = 0;
    turn(6, 1, 500);
    turn(6, 11, 8);                                     /* < 15: 12 -> a fast spin of 12 detents covers 0..127 */
    CHECK(am.cc[0][6] == 127);
    turn(6, -1, 8);                                     /* the other way, fast: starts again at 1 */
    CHECK(am.cc[0][6] == 126);
    turn(6, -2, 8);
    CHECK(am.cc[0][6] == 126 - 24);
    turn(6, -20, 8);                                    /* clamps at 0 */
    CHECK(am.cc[0][6] == 0);
    fm1_ms += 10;                                       /* several detents read at once: their mean interval */
    { am_ev_t e = {AM_EV_ENC, 7, 3}; am.enc_ms[7] = (fm1_ms - 300) | 1u; am.enc_dir[7] = 1; am_pers_event(&e); }
    CHECK(am.cc[0][7] == 64 + 3);                       /* (100 ms per detent: 1 each) */
    CHECK(am_accel_step(1000) == 1 && am_accel_step(60) == 1 && am_accel_step(59) == 2 && am_accel_step(40) == 2 &&
          am_accel_step(39) == 4 && am_accel_step(25) == 4 && am_accel_step(24) == 8 && am_accel_step(15) == 8 &&
          am_accel_step(14) == 12 && am_accel_step(0) == 12);

    /* ===== 3. knob banks: KNOB BANK on the grid -> the next bank; each bank its own values and CCs ===== */
    press(AM_B_KNOB_BANK);
    CHECK(am.kbank == 1 && am.page == AM_PG_KNOBS);
    nsent = 0;
    turn(0, 3, 100);
    CHECK(am.cc[1][0] == 67 && am.cc[0][0] == 64);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 28 && d2 == 67);
    redraw();
    dump("knobs_b");
    press(AM_B_KNOB_BANK);
    press(AM_B_KNOB_BANK);
    CHECK(am.kbank == 3);
    press(AM_B_KNOB_BANK);
    CHECK(am.kbank == 0);                               /* D > A */
    CHECK(am.cc[0][2] == 73);                           /* (bank A's values kept) */

    /* ===== 4. the fader page: FADER BANK opens it, again: the next bank; KNOB BANK: back to the grid ===== */
    press(AM_B_FADER_BANK);
    CHECK(am.page == AM_PG_FADERS && am.fbank == 0);
    {
        char t[16];
        am_pers_title(t, sizeof t);
        CHECK(strcmp(t, "FADERS A") == 0);
    }
    nsent = 0;
    ev(AM_EV_FADER, 0, 100);
    ev(AM_EV_FADER, 1, 30);
    ev(AM_EV_FADER, 2, 64);
    ev(AM_EV_FADER, 3, 5);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 55 && d2 == 5 && count_msg(0xB0) == 4);
    redraw();
    dump("faders_a");
    press(AM_B_FADER_BANK);
    CHECK(am.page == AM_PG_FADERS && am.fbank == 1);
    nsent = 0;
    ev(AM_EV_FADER, 0, 90);                             /* bank B: nothing sent yet in it: sends at once */
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 56 && d2 == 90);
    redraw();
    dump("faders_b");
    press(AM_B_FADER_BANK);
    CHECK(am.fbank == 2);
    redraw();
    dump("faders_c");
    press(AM_B_FADER_BANK);
    CHECK(am.fbank == 3);
    redraw();
    dump("faders_d");
    press(AM_B_FADER_BANK);
    CHECK(am.fbank == 0);                               /* D > A */

    /* ===== 5. soft takeover: back in bank A, fader 1 stands at 90, bank A's value is 100 ===== */
    CHECK(!((am.fpick >> 0) & 1u));                     /* 90 vs 100: not taken over */
    CHECK(((am.fpick >> 2) & 1u));                      /* fader 3 stands at 64 = bank A's 64 */
    nsent = 0;
    ev(AM_EV_FADER, 0, 94);
    ev(AM_EV_FADER, 0, 97);
    CHECK(count_msg(0xB0) == 0);                        /* below the target: nothing */
    redraw();
    dump("faders_takeover");
    ev(AM_EV_FADER, 0, 102);                            /* crossed 100: taken over, sends */
    CHECK(count_msg(0xB0) == 1 && last_msg(0xB0, &ch, &d1, &d2) && d1 == 52 && d2 == 102);
    ev(AM_EV_FADER, 0, 80);
    CHECK(count_msg(0xB0) == 2);
    nsent = 0;                                          /* fader 2 stands at 30 in A; B's fader 2: nothing sent */
    ev(AM_EV_FADER, 1, 29);                             /* within 1 of A's 30... */
    CHECK(count_msg(0xB0) == 1);

    /* ===== 6. KNOB BANK from the fader page: back to the grid, the same knob bank ===== */
    press(AM_B_KNOB_BANK);
    CHECK(am.page == AM_PG_KNOBS && am.kbank == 0);

    /* ===== 7. the horizontal fader strip on the knob grid; 1.5 s, or a key ===== */
    redraw();
    ev(AM_EV_FADER, 1, 60);
    CHECK(am.fstrip_ms != 0 && am.fstrip_last == 1);
    frame();
    dump("knobs_fader_strip");
    run_ms(1400);
    CHECK(am.fstrip_ms != 0);
    run_ms(200);
    CHECK(am.fstrip_ms == 0);
    ev(AM_EV_FADER, 1, 63);                             /* (a real move: 2 steps after a rest) */
    CHECK(am.fstrip_ms != 0);
    ev(AM_EV_KEY, 12, 90);                              /* a key: the keyboard again */
    CHECK(am.fstrip_ms == 0);
    ev(AM_EV_KEY, 12, 0);
    press(AM_B_FADER_BANK);
    ev(AM_EV_FADER, 1, 66);
    CHECK(am.fstrip_ms == 0);                           /* (on the fader page: no strip) */
    press(AM_B_KNOB_BANK);

    /* ===== 8. program change: < > -1 / +1, 0..127, "PROGRAM n" ===== */
    nsent = 0;
    press(AM_B_LEFT);
    CHECK(am.prog == 0 && last_msg(0xC0, &ch, &d1, &d2) && ch == 0 && d1 == 0);   /* clamped at 0 */
    for (int i = 0; i < 12; i++) press(AM_B_RIGHT);
    CHECK(am.prog == 12 && last_msg(0xC0, &ch, &d1, &d2) && d1 == 12 && count_msg(0xC0) == 13);
    CHECK(sent[nsent - 1] == (0x0Cu | 0xC0u << 8 | 12u << 16));   /* (USB-MIDI: CIN C, 2 bytes) */
    frame();
    dump("program");
    am.prog = 126;
    press(AM_B_RIGHT);
    press(AM_B_RIGHT);
    CHECK(am.prog == 127);                              /* clamped at 127 */
    run_ms(1600);
    CHECK(am.prog_ms == 0);
    am.prog = 12;

    /* ===== 9. learn per bank: knob bank C, fader bank B ===== */
    press(AM_B_KNOB_BANK); press(AM_B_KNOB_BANK);
    CHECK(am.kbank == 2);
    nsent = 0;
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    redraw();
    dump("learn_hold");
    turn(2, 38, 100);                                   /* C's K3: 38 -> 76 */
    turn(2, 1, 100);                                    /* 77 */
    CHECK(am.kcc[2][2] == 77 && am.kcc[0][2] == 22);
    frame();
    dump("learn_knob");
    ev(AM_EV_FADER, 1, 11);                             /* the fader bank shown (A) from the grid */
    CHECK(am.fcc[0][1] == 11);
    frame();
    dump("learn_fader");
    press(AM_B_KNOB_BANK);                              /* (banks don't move during learn) */
    CHECK(am.kbank == 2);
    CHECK(count_msg(0xB0) == 0);                        /* no MIDI during learn */
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    CHECK(strcmp(am.msg, "F2 = CC 11 +1") == 0);
    frame();
    dump("learn_done");
    run_ms(1100);
    CHECK(nor_progs == 1 && am_st.cur.knob_cc[2][2] == 77 && am_st.cur.fader_cc[0][1] == 11 &&
          am_st.cur.kbank == 2 && am_st.cur.prog == 12 && am_st.cur.ver == AM_ST_VER);
    nsent = 0;
    turn(2, 1, 100);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 77);
    press(AM_B_FADER_BANK);
    press(AM_B_FADER_BANK);                             /* fader bank B */
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    turn(0, 5, 100);                                    /* (knobs on the fader page during learn: ignored) */
    CHECK(am.kcc[2][0] == 36 && am.learn_k == 0);
    ev(AM_EV_FADER, 3, 99);
    frame();
    dump("learn_fader_page");
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    CHECK(am.fcc[1][3] == 99 && am.fcc[0][3] == 55);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);                     /* a tap: nothing */
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    run_ms(3100);
    CHECK(am_st.cur.fader_cc[1][3] == 99 && am_st.cur.fbank == 1);

    /* ===== 10. power cycle: banks, CCs and program come back, the knob grid shows ===== */
    boot();
    CHECK(am.kbank == 2 && am.fbank == 1 && am.prog == 12 && am.page == AM_PG_KNOBS);
    CHECK(am.kcc[2][2] == 77 && am.fcc[0][1] == 11 && am.fcc[1][3] == 99 && am.kcc[0][0] == 20);
    {   /* nothing changed: no write */
        int p = nor_progs;
        am_save_now();
        CHECK(nor_progs == p);
    }

    /* ===== 11. the record: v1 / v2 (128 B) -> v3 (256 B) migration ===== */
    {
        am_rec_old_t o;
        am_rec_t r;
        memset(nor, 0xFF, sizeof nor);
        memset(&o, 0, sizeof o);
        o.magic = AM_ST_MAGIC; o.ver = 1; o.size = AM_ST_OLD; o.seq = 7;
        for (int b = 0; b < 4; b++) {
            for (int i = 0; i < 8; i++) o.knob_cc[b][i] = (uint8_t)(20 + 8 * b + i);
            for (int i = 0; i < 4; i++) o.fader_cc[b][i] = (uint8_t)(52 + 4 * b + i);
        }
        o.knob_cc[0][2] = 74; o.fader_cc[0][1] = 11;   /* (stage 2a's learn) */
        o.crc = am_crc32(&o, AM_ST_OLD - 4u);
        memcpy(nor, &o, sizeof o);
        boot();
        CHECK(am_st.slot == -1 && am_st.sec == 0 && am_st.cur.ver == AM_ST_VER && am.kcc[0][2] == 74 && am.fcc[0][1] == 11);
        CHECK(am.kcc[1][0] == 28 && am.fcc[3][3] == 67 && am.kbank == 0 && am.prog == 0);
        CHECK(am.kmode[0][0] == AM_KM_ABS && am.kmode[3][7] == AM_KM_ABS && am.kfmt[2][1] == AM_RF_SB && am.kfix[1][1] == 0);
        CHECK(am.cw_cc[1][3] == 31 && am.ccw_cc[1][3] == 31 && am.cw_val[1][3] == 127 && am.ccw_val[1][3] == 0);
        /* a v2 record after it (the next 128-byte slot): newer; its banks and program */
        o.ver = 2; o.seq = 8; o.kbank = 2; o.fbank = 1; o.prog = 12; o.knob_cc[2][5] = 90;
        o.crc = am_crc32(&o, AM_ST_OLD - 4u);
        memcpy(nor + 128, &o, sizeof o);
        boot();
        CHECK(am_st.sec == 0 && am.kbank == 2 && am.fbank == 1 && am.prog == 12 && am.kcc[0][2] == 74);
        CHECK(am.kcc[2][5] == 90 && am.cw_cc[2][5] == 90 && am.ccw_cc[2][5] == 90);   /* (CW / CCW: the knob's CC) */
        /* the next save: v4 in the other sector (slot 4), sequence 9; the old records kept */
        press(AM_B_RIGHT);
        run_ms(3100);
        CHECK(am_st.slot == (int32_t)AM_ST_SLOTS && am_st.cur.ver == AM_ST_VER && am_st.cur.seq == 9 && am_st.cur.prog == 13);
        memcpy(&r, nor + 0x1000, sizeof r);
        CHECK(r.ver == AM_ST_VER && r.size == 1024 && am_rec_valid(&r) && nor[0] == 0x4D && nor[128] == 0x4D);
        boot();
        CHECK(am.kcc[0][2] == 74 && am.prog == 13 && am.kcc[2][5] == 90 && am_st.slot == (int32_t)AM_ST_SLOTS);
        /* refused: a bank out of range, a knob mode out of range, a step out of range, a CRC error */
        r.kbank = 4; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));
        r.kbank = 2; r.kmode[1][4] = 3; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));
        r.kmode[1][4] = 0; r.kfix[3][7] = 2; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));
        r.kfix[3][7] = 0; r.crc = am_crc32(&r, AM_ST_REC - 4u) ^ 1u;
        CHECK(!am_rec_valid(&r));
        nor[0x1000 + 16] &= 0xFB;                       /* the v4 one damaged: the v2 one before it wins (migrated) */
        boot();
        CHECK(am_st.slot == -1 && am.prog == 12 && am.kcc[2][5] == 90);
    }

    /* ===== 12. a failed (half) program, many saves ===== */
    nor_fail_next_prog = 1;
    am.kcc[0][5] = 99;
    am_save_now();
    CHECK(am_st.slot == AM_ST_SLOTS && am_st.cur.knob_cc[0][5] == 99);
    boot();
    CHECK(am.kcc[0][5] == 99);
    {
        int e0 = nor_erases;
        for (int i = 0; i < 100; i++) { am.kcc[0][6] = (uint8_t)(i & 127); am_save_now(); }
        CHECK(nor_erases - e0 >= 24 && nor_erases - e0 <= 26);   /* (4 records a sector) */
        boot();
        CHECK(am.kcc[0][6] == 99 && am.kcc[0][5] == 99);
    }
    memset(&am, 0, sizeof am);                          /* no flash: the defaults, saving refused */
    am_store_load(0);
    am_pers_init();
    CHECK(am.kcc[0][2] == 22 && am_store_save(&am_st.cur) != 0);

    /* ===== 13. chord names ===== */
    { int n[] = {60, 64, 67}; chord("C", 3, n); }
    { int n[] = {64, 67, 72}; chord("C/E", 3, n); }
    { int n[] = {55, 60, 64}; chord("C/G", 3, n); }
    { int n[] = {57, 60, 64}; chord("Am", 3, n); }
    { int n[] = {60, 63, 66}; chord("Cdim", 3, n); }
    { int n[] = {60, 64, 68}; chord("Caug", 3, n); }
    { int n[] = {60, 62, 67}; chord("Csus2", 3, n); }
    { int n[] = {60, 65, 67}; chord("Csus4", 3, n); }
    { int n[] = {60, 64, 67, 69}; chord("C6", 4, n); }
    { int n[] = {57, 60, 64, 67}; chord("Am7", 4, n); }
    { int n[] = {60, 63, 67, 69}; chord("Cm6", 4, n); }
    { int n[] = {67, 71, 74, 77}; chord("G7", 4, n); }
    { int n[] = {71, 74, 77, 79}; chord("G7/B", 4, n); }
    { int n[] = {60, 64, 67, 71}; chord("Cmaj7", 4, n); }
    { int n[] = {62, 65, 69, 72}; chord("Dm7", 4, n); }
    { int n[] = {59, 62, 65, 69}; chord("Bm7b5", 4, n); }
    { int n[] = {59, 62, 65, 68}; chord("Bdim7", 4, n); }
    { int n[] = {60, 62, 64, 67}; chord("Cadd9", 4, n); }
    { int n[] = {60, 62, 64, 67, 70}; chord("C9", 5, n); }
    { int n[] = {61, 65, 68}; chord("C#", 3, n); }
    { int n[] = {66, 70, 73, 76}; chord("F#7", 4, n); }
    { int n[] = {60, 61, 62}; chord("", 3, n); }        /* a cluster: no name */
    { int n[] = {60, 64}; chord("", 2, n); }            /* two notes: none */
    { int n[] = {48, 60, 64, 67, 72}; chord("C", 5, n); }   /* doublings */

    /* the strip with a chord held */
    boot();
    press(AM_B_KNOB_BANK);                              /* (bank D) */
    ev(AM_EV_KEY, 16, 100); ev(AM_EV_KEY, 19, 100); ev(AM_EV_KEY, 24, 100);   /* E3 G3 C4 at octave 0 (key 0 = C3) */
    {
        char b[16];
        am_held_chord(b);
        CHECK(strcmp(b, "C/E") == 0);
    }
    redraw();
    dump("chord");
    ev(AM_EV_KEY, 16, 0); ev(AM_EV_KEY, 19, 0); ev(AM_EV_KEY, 24, 0);

    /* ===== 14. pads: GM drums on channel 10, LEDs; the pedal ===== */
    nsent = 0;
    ev(AM_EV_PAD, 8, 100);                              /* bottom-left: 36 */
    CHECK(last_msg(0x90, &ch, &d1, &d2) && ch == 9 && d1 == 36 && d2 == 100);
    ev(AM_EV_PAD, 15, 70);                              /* bottom-right: 43 */
    CHECK(last_msg(0x90, &ch, &d1, &d2) && d1 == 43);
    ev(AM_EV_PAD, 0, 50);                               /* top-left: 44 */
    CHECK(last_msg(0x90, &ch, &d1, &d2) && d1 == 44);
    ev(AM_EV_PAD, 7, 50);                               /* top-right: 51 */
    CHECK(last_msg(0x90, &ch, &d1, &d2) && d1 == 51);
    frame();
    CHECK(padled_rgb[8] == 0xFF3C00u && padled_rgb[1] == 0x0E0300u);   /* held bright, idle dim */
    ev(AM_EV_PAD, 8, 0);
    CHECK(last_msg(0x80, &ch, &d1, &d2) && ch == 9 && d1 == 36);
    frame();
    CHECK(padled_rgb[8] == 0x0E0300u);
    ev(AM_EV_PEDAL, 0, 1);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 64 && d2 == 127);
    ev(AM_EV_PEDAL, 0, 0);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 64 && d2 == 0);
    am_pers_set(AM_P_REMOTE);                           /* other personalities: pads dark, notes ended */
    frame();
    CHECK(padled_rgb[1] == 0 && am.pad_note[15] == 0);
    {
        char t[16];
        am_mode_name(t, sizeof t);
        CHECK(strcmp(t, "FM1 REMOTE") == 0);
    }
    am_pers_set(AM_P_MCU);
    am_pers_set(AM_P_DUMB);
    CHECK(strcmp(am.msg, "MIDI CTRL") == 0);

    /* ===== 15. knob modes per knob: the global page (set all 8), RELATIVE, CW / CCW, knob config, v4 saved ===== */
    memset(nor, 0xFF, sizeof nor);
    nor_progs = 0;
    boot();
    am.msg_ms = 0;
    press(AM_B_GLOBE);
    CHECK(am.page == AM_PG_GLOBAL);
    {
        char t[16];
        uint8_t r[AM_GROWS_MAX];
        am_pers_title(t, sizeof t);
        CHECK(strcmp(t, "GLOBAL") == 0);
        CHECK(am_grows(r) == 39 && r[24] == (AM_GR_PORTA << 2) && r[23] == (AM_GR_FEEDBACK << 2) && r[22] == (AM_GR_PCURVE << 2) && r[18] == (AM_GR_KROOT << 2) && r[17] == (AM_GR_FMODE << 2) && r[12] == (AM_GR_MCURVE << 2) && r[15] == (AM_GR_MINVY << 2) && r[16] == (AM_GR_PMODE << 2) && r[0] == (AM_GR_MODE << 2 | 0) && r[1] == (AM_GR_FMT << 2 | 0) &&
              r[2] == (AM_GR_STEP << 2 | 0) && r[3] == (AM_GR_MODE << 2 | 1));
    }
    press(AM_B_GLOBE);
    CHECK(am.page == AM_PG_KNOBS);
    ev(AM_EV_BTN, AM_B_GLOBE, 1);                       /* GLOBE + KNOB BANK: the next personality, no global page */
    ev(AM_EV_BTN, AM_B_KNOB_BANK, 1);
    ev(AM_EV_BTN, AM_B_KNOB_BANK, 0);
    ev(AM_EV_BTN, AM_B_GLOBE, 0);
    CHECK(am.pers == AM_P_REMOTE && am.page == AM_PG_KNOBS);
    am_pers_set(AM_P_MCU);
    am_pers_set(AM_P_DUMB);
    press(AM_B_FADER_BANK);                             /* from the fader page: GLOBE back to it */
    press(AM_B_GLOBE);
    CHECK(am.page == AM_PG_GLOBAL && am.gret == AM_PG_FADERS);
    press(AM_B_GLOBE);
    CHECK(am.page == AM_PG_FADERS);
    press(AM_B_GLOBE);
    press(AM_B_KNOB_BANK);                              /* KNOB BANK closes it: the knob grid, the bank kept */
    CHECK(am.page == AM_PG_KNOBS && am.kbank == 0);
    nsent = 0;
    press(AM_B_GLOBE);
    press(AM_B_RIGHT); press(AM_B_RIGHT); press(AM_B_RIGHT);   /* < >: rows, not program change */
    CHECK(am.grow == 3 && count_msg(0xC0) == 0);
    turn(0, 1, 100);                                    /* KNOBS B MODE: all 8 RELATIVE; A untouched */
    for (int i = 0; i < 8; i++) CHECK(am.kmode[1][i] == AM_KM_REL && am.kmode[0][i] == AM_KM_ABS);
    press(AM_B_RIGHT);
    CHECK(am.kfmt[1][0] == AM_RF_SB);                   /* B FORMAT: SIGNED BIT the default */
    redraw();
    dump("global");
    press(AM_B_RIGHT);
    press(AM_B_RIGHT);                                  /* row 6: KNOBS C MODE */
    turn(4, -1, 100);                                   /* (any knob) left: ABSOLUTE -> CW / CCW */
    CHECK(am.kmode[2][7] == AM_KM_CW && am.kmode[3][0] == AM_KM_ABS && am.kmode[1][0] == AM_KM_REL);
    for (int i = 0; i < 32; i++) press(AM_B_RIGHT);     /* the last row (38, KEYS CH FROM): scrolled */
    CHECK(am.grow == 38 && am.gtop == 32);
    press(AM_B_RIGHT);
    CHECK(am.grow == 38);
    for (int i = 0; i < 36; i++) press(AM_B_LEFT);       /* row 2: KNOBS A STEP */
    CHECK(am.grow == 2 && am.gtop == 2);
    turn(0, 1, 100);
    CHECK(am.kfix[0][0] == 1 && am.kfix[0][7] == 1 && am.kfix[1][0] == 0);
    turn(0, 1, 100);
    CHECK(am.kfix[0][0] == 0);
    CHECK(count_msg(0xB0) == 0);                        /* (no MIDI from the knobs here) */
    redraw();
    dump("global_scrolled");
    press(AM_B_GLOBE);
    CHECK(am.page == AM_PG_KNOBS && nor_progs == 0);
    run_ms(3100);
    CHECK(nor_progs == 1 && am_st.cur.ver == AM_ST_VER && am_st.cur.kmode[1][5] == AM_KM_REL && am_st.cur.kmode[2][7] == AM_KM_CW);

    /* RELATIVE, bank B (K4 = CC 31): three formats, steps 1 / 4 / 12 each way */
    {
        static const int WANT[3][6] = {{1, 4, 12, 65, 68, 76}, {65, 68, 76, 63, 60, 52}, {1, 4, 12, 127, 124, 116}};
        press(AM_B_KNOB_BANK);
        CHECK(am.kbank == 1);
        for (int f = 0; f < 3; f++) {
            am.kfmt[1][3] = (uint8_t)f;
            for (int dir = 0; dir < 2; dir++) {
                int s = dir ? -1 : 1;
                nsent = 0;
                fm1_ms += 200; ev(AM_EV_ENC, 3, s);
                CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 31 && d2 == WANT[f][dir * 3]);
                fm1_ms += 30; ev(AM_EV_ENC, 3, s);
                CHECK(last_msg(0xB0, &ch, &d1, &d2) && d2 == WANT[f][dir * 3 + 1]);
                fm1_ms += 10; ev(AM_EV_ENC, 3, s);
                CHECK(last_msg(0xB0, &ch, &d1, &d2) && d2 == WANT[f][dir * 3 + 2]);
                CHECK(nsent == 3);
            }
        }
        am.kfmt[1][3] = AM_RF_SB;
        am.kfix[1][3] = 1;                              /* STEP FIXED: fast turns send 1 */
        nsent = 0;
        fm1_ms += 10; ev(AM_EV_ENC, 3, 1);
        fm1_ms += 10; ev(AM_EV_ENC, 3, 1);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d2 == 1 && nsent == 2);
        am.kfix[1][3] = 0;
        fm1_ms += 200; ev(AM_EV_ENC, 3, 1);
        fm1_ms += 30; ev(AM_EV_ENC, 3, 1);              /* +4 */
        {
            am_card_t c[8];
            am_pers_cards(c);
            CHECK(c[3].kind == AM_CK_ENDLESS && strcmp(c[3].val, "+4") == 0 && strcmp(c[3].unit, "SB") == 0);
            frame();
            dump("relative");
            run_ms(700);
            am_pers_cards(c);
            CHECK(strcmp(c[3].val, "REL") == 0 && strcmp(c[3].label, "CC31") == 0);
        }
        am.kbank = 0;                                   /* bank A still ABSOLUTE */
        nsent = 0;
        turn(0, 1, 100);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 20 && d2 == 65);
    }

    /* CW / CCW, bank C (K2 = CC 37): one message per detent, no acceleration */
    am.kbank = 2;
    am.dirty = AM_D_ALL;
    nsent = 0;
    fm1_ms += 5; ev(AM_EV_ENC, 1, 1);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 37 && d2 == 127 && nsent == 1);
    fm1_ms += 5; ev(AM_EV_ENC, 1, 1);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d2 == 127 && nsent == 2);
    fm1_ms += 5; ev(AM_EV_ENC, 1, -1);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 37 && d2 == 0 && nsent == 3);
    ev(AM_EV_ENC, 1, 3);                                /* three detents read at once: three messages */
    CHECK(nsent == 6);
    {
        am_card_t c[8];
        am_pers_cards(c);
        CHECK(c[1].kind == AM_CK_CW && c[1].hot == 1 && strcmp(c[1].label, "CC37") == 0 &&
              strcmp(c[1].aux, "CC37") == 0 && strcmp(c[1].val, "127") == 0 && strcmp(c[1].unit, "0") == 0);
    }
    frame();
    dump("cwccw");
    run_ms(700);

    /* K2's config (SEQ REC + > >, released): MODE, CW CC, CW VAL, CCW CC, CCW VAL, TITLE as flat cards */
    am.msg_ms = 0;
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    press(AM_B_RIGHT); press(AM_B_RIGHT);
    CHECK(am.nsel == 1);
    redraw();
    dump("learn_select");
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    CHECK(am.page == AM_PG_CONFIG && !am.cf_f && am.cf_i == 1 && am.cf_b == 2 && am.cf_row == 0 && !am.learn);
    {
        char t[24];
        uint8_t r[8];
        am_pers_title(t, sizeof t);
        CHECK(strncmp(t, "K2 CONFIG", 9) == 0);
        CHECK(am_cf_rows(r) == 8 && r[1] == AM_CR_CWCC && r[4] == AM_CR_CCWVAL && r[5] == AM_CR_CH && r[6] == AM_CR_TITLE &&
              r[7] == AM_CR_SHOW);                    /* (stage 2r: SHOW last) */
    }
    nor_progs = 0;
    nsent = 0;
    press(AM_B_RIGHT); turn(0, 3, 100);                 /* CW CC# 37 -> 40 */
    press(AM_B_RIGHT); turn(5, -27, 100);               /* CW VALUE 127 -> 100 (any knob) */
    press(AM_B_RIGHT); turn(2, 5, 100);                 /* CCW CC# 37 -> 42 */
    press(AM_B_RIGHT); turn(7, 10, 100);                /* CCW VALUE 0 -> 10 */
    CHECK(am.cf_v[AM_CR_CWCC] == 40 && am.cf_v[AM_CR_CWVAL] == 100 && am.cf_v[AM_CR_CCWCC] == 42 &&
          am.cf_v[AM_CR_CCWVAL] == 10);
    CHECK(am.cw_cc[2][1] == 37 && count_msg(0xB0) == 0);   /* (kept only on SEQ REC; no MIDI from the knobs) */
    {
        am_card_t c[8];
        am_pers_cards(c);
        CHECK(strcmp(c[1].label, "CW CC") == 0 && strcmp(c[1].val, "40") == 0 && strcmp(c[4].label, "CCW VAL") == 0);
        CHECK(c[0].kind == AM_CK_FIELD && c[4].kind == AM_CK_FIELD && c[4].hot == 1 && c[1].hot == 0 &&
              c[1].ratio == -1 && !c[7].dim && strcmp(c[7].label, "SHOW") == 0 && strcmp(c[7].val, "FULL") == 0 && strcmp(c[5].label, "CHANNEL") == 0 && strcmp(c[5].val, "1") == 0);       /* flat cards, no dial; the row picked framed */
    }
    redraw();
    dump("knob_config_cwccw");
    press(AM_B_SEQ_REC);                                /* SEQ REC: kept, back to the grid */
    CHECK(am.page == AM_PG_KNOBS && strcmp(am.msg, "K2 SAVED") == 0 && !am.learn);
    CHECK(am.cw_cc[2][1] == 40 && am.cw_val[2][1] == 100 && am.ccw_cc[2][1] == 42 && am.ccw_val[2][1] == 10);
    run_ms(1100);                                       /* saved 1 s later */
    CHECK(nor_progs == 1 && am_st.cur.cw_cc[2][1] == 40 && am_st.cur.cw_val[2][1] == 100 &&
          am_st.cur.ccw_cc[2][1] == 42 && am_st.cur.ccw_val[2][1] == 10);
    nsent = 0;
    turn(1, 1, 100);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 40 && d2 == 100);
    turn(1, -1, 100);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 42 && d2 == 10);
    /* learn in a CW / CCW knob: both CC#s together, the values kept */
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    turn(1, 2, 100);
    CHECK(am.cw_cc[2][1] == 42 && am.ccw_cc[2][1] == 42 && am.cw_val[2][1] == 100 && am.ccw_val[2][1] == 10);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    CHECK(strcmp(am.msg, "K2 = CC 42") == 0 && am.page == AM_PG_KNOBS);   /* (no arrow: learn only) */
    run_ms(1100);
    boot();                                             /* power cycle: the modes and CW / CCW fields come back */
    CHECK(am.kmode[1][0] == AM_KM_REL && am.kmode[2][1] == AM_KM_CW && am.kmode[0][0] == AM_KM_ABS && am.kfix[0][0] == 0);
    CHECK(am.cw_cc[2][1] == 42 && am.ccw_cc[2][1] == 42 && am.cw_val[2][1] == 100 && am.ccw_val[2][1] == 10);

    /* ===== 16. the strip's flicker: a fader at rest wobbling 1 step on the ADC ===== */
    memset(nor, 0xFF, sizeof nor);
    nor_progs = 0;
    boot();
    am.msg_ms = 0;
    ev(AM_EV_FADER, 2, 70);                             /* (the first reading) */
    run_ms(2000);
    nsent = 0;
    for (int i = 0; i < 40; i++) { fm1_ms += 200; ev(AM_EV_FADER, 2, (i & 1) ? 71 : 70); am_pers_poll(); }
    CHECK(nsent == 0 && am.fstrip_ms == 0 && am.fphys[2] == 70);   /* nothing sent, the strip not re-shown */
    for (int i = 0; i < 6; i++) { fm1_ms += 20; ev(AM_EV_FADER, 2, 71 + i); }   /* a real slow move: every step */
    CHECK(count_msg(0xB0) == 5 && am.fphys[2] == 76 && am.fstrip_ms != 0);   /* (from rest: the first step waits for the 2nd) */
    ev(AM_EV_FADER, 2, 1);                              /* (the ends always count) */
    fm1_ms += 500; ev(AM_EV_FADER, 2, 0);
    CHECK(am.fphys[2] == 0);
    /* takeover with the fader jittering round its target: taken over once, it stays, nothing more is sent */
    am.fv[0][3] = 40;
    am.fpick &= (uint8_t)~8u;
    am.fphys[3] = 30;
    am.fmove_ms[3] = 0;
    fm1_ms += 300; ev(AM_EV_FADER, 3, 36);
    CHECK(!(am.fpick & 8u));
    fm1_ms += 20; ev(AM_EV_FADER, 3, 37);
    fm1_ms += 20; ev(AM_EV_FADER, 3, 38);
    fm1_ms += 20; ev(AM_EV_FADER, 3, 39);
    CHECK(am.fpick & 8u);
    run_ms(1600);
    CHECK(am.fstrip_ms == 0);
    nsent = 0;
    for (int i = 0; i < 40; i++) {
        fm1_ms += 200; ev(AM_EV_FADER, 3, (i & 1) ? 39 : 40); am_pers_poll();
        CHECK(am.fpick & 8u);
    }
    CHECK(nsent == 0 && am.fstrip_ms == 0);

    /* ===== 17. the wheels in the strip: pitch bend, mod wheel (CC 1); 1.5 s, or a key ===== */
    nsent = 0;
    ev(AM_EV_BEND, 0, 4096);
    CHECK(last_msg(0xE0, &ch, &d1, &d2) && ch == 0 && d1 == 0 && d2 == 96);   /* 4096 + 8192 = 96 << 7 */
    CHECK(am.wstrip_ms != 0 && am.wlast == 0);
    ev(AM_EV_MODW, 0, 90);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 1 && d2 == 90 && am.wlast == 1);
    frame();
    dump("wheel_strip");
    run_ms(1400);
    CHECK(am.wstrip_ms != 0);
    run_ms(200);
    CHECK(am.wstrip_ms == 0);
    ev(AM_EV_MODW, 0, 50);
    ev(AM_EV_KEY, 5, 90);                               /* a key: the keyboard again */
    CHECK(am.wstrip_ms == 0);
    ev(AM_EV_KEY, 5, 0);
    press(AM_B_FADER_BANK);                             /* on the fader page too */
    ev(AM_EV_BEND, 0, -8192);
    CHECK(am.wstrip_ms != 0 && last_msg(0xE0, &ch, &d1, &d2) && d2 == 0);
    ev(AM_EV_BEND, 0, 0);
    press(AM_B_KNOB_BANK);

    /* ===== 18. knob config: SEQ REC + < > picks, release opens it; rows per mode; title; SEQ REC saves, GLOBE cancels ===== */
    CHECK(am_key_char(0) == 'A' && am_key_char(25) == 'Z' && am_key_char(26) == '0' && am_key_char(35) == '9' &&
          am_key_char(36) == ' ');
    am.msg_ms = 0;
    nsent = 0;
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    press(AM_B_RIGHT);
    CHECK(am.nsel == 0);
    press(AM_B_RIGHT); press(AM_B_RIGHT);
    CHECK(am.nsel == 2);
    press(AM_B_LEFT); press(AM_B_LEFT); press(AM_B_LEFT);
    CHECK(am.nsel == 7);
    press(AM_B_RIGHT); press(AM_B_RIGHT); press(AM_B_RIGHT);
    CHECK(am.nsel == 2 && count_msg(0xC0) == 0);        /* (no program change) */
    {
        am_card_t c[8];
        am_pers_cards(c);
        CHECK(c[2].frame == 1 && c[1].frame == 0);
    }
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);                     /* released: K3's config */
    CHECK(am.page == AM_PG_CONFIG && !am.cf_f && am.cf_i == 2 && am.cf_b == 0 && !am.learn);
    {
        uint8_t r[8];
        am_card_t c[8];
        CHECK(am_cf_rows(r) == 6 && r[0] == AM_CR_MODE && r[1] == AM_CR_CC && r[2] == AM_CR_STEP && r[3] == AM_CR_CH && r[4] == AM_CR_TITLE &&
              r[5] == AM_CR_SHOW);
        am_pers_cards(c);
        CHECK(strcmp(c[1].val, "22") == 0 && c[0].hot == 1 && c[6].dim && c[0].kind == AM_CK_FIELD);
    }
    redraw();
    dump("knob_config_abs");
    turn(0, 1, 100);                                    /* MODE: RELATIVE; FORMAT shown */
    {
        uint8_t r[8];
        CHECK(am_cf_rows(r) == 7 && r[2] == AM_CR_FMT && r[3] == AM_CR_STEP);
    }
    press(AM_B_RIGHT); press(AM_B_RIGHT);
    CHECK(am_cf_kind() == AM_CR_FMT);
    turn(3, 1, 100);                                    /* BIN OFFSET */
    redraw();
    dump("knob_config_rel");
    ev(AM_EV_KEY, 5, 100); ev(AM_EV_KEY, 5, 0);         /* (not the TITLE row: the keys do nothing) */
    CHECK(nsent == 0 && am.name_len == 0);
    press(AM_B_LEFT); press(AM_B_LEFT); press(AM_B_LEFT); press(AM_B_LEFT);   /* (wraps, past SHOW) to TITLE */
    CHECK(am_cf_kind() == AM_CR_TITLE);
    {
        static const int K[] = {5, 8, 11, 19, 4, 17};   /* F I L T E R */
        for (int i = 0; i < 6; i++) { ev(AM_EV_KEY, K[i], 100); ev(AM_EV_KEY, K[i], 0); }
    }
    CHECK(strcmp(am.name_buf, "FILTER") == 0);
    ev(AM_EV_PAD, 8, 100); ev(AM_EV_PAD, 8, 0);         /* (the pads: silent) */
    CHECK(nsent == 0);                                  /* no notes, no drums */
    press(AM_B_OCT_DN);                                 /* delete the R */
    CHECK(strcmp(am.name_buf, "FILTE") == 0 && am.oct == 0);
    press(AM_B_OCT_UP);                                 /* clear (not the octave) */
    CHECK(am.name_len == 0 && am.oct == 0);
    {
        static const int K[] = {2, 20, 19, 14, 5, 5};   /* C U T O F F */
        for (int i = 0; i < 6; i++) { ev(AM_EV_KEY, K[i], 100); ev(AM_EV_KEY, K[i], 0); }
    }
    for (int i = 0; i < 6; i++) { ev(AM_EV_KEY, 22, 100); ev(AM_EV_KEY, 22, 0); }   /* W W W ...: refused when full */
    CHECK(am.name_len <= 8 && text_w(&AF_S, am.name_buf) <= AM_CARD_W - 4);
    while (am.name_len > 6) press(AM_B_OCT_DN);
    CHECK(strcmp(am.name_buf, "CUTOFF") == 0 && nsent == 0);
    redraw();
    dump("knob_config_title");
    press(AM_B_GLOBE);                                  /* GLOBE: cancelled, nothing kept, not the global page */
    CHECK(am.page == AM_PG_KNOBS && strcmp(am.msg, "K3 NOT CHANGED") == 0);
    CHECK(am.kmode[0][2] == AM_KM_ABS && am.kfmt[0][2] == AM_RF_SB && am.kname[0][2][0] == 0);
    /* again, saved this time */
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    press(AM_B_RIGHT); press(AM_B_RIGHT); press(AM_B_RIGHT);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    turn(0, 1, 100);
    press(AM_B_RIGHT); press(AM_B_RIGHT);
    turn(0, 1, 100);
    press(AM_B_RIGHT); press(AM_B_RIGHT); press(AM_B_RIGHT);   /* (past STEP, CHANNEL) */
    {
        static const int K[] = {2, 20, 19, 14, 5, 5};
        for (int i = 0; i < 6; i++) { ev(AM_EV_KEY, K[i], 100); ev(AM_EV_KEY, K[i], 0); }
    }
    nor_progs = 0;
    press(AM_B_SEQ_REC);
    CHECK(am.page == AM_PG_KNOBS && strcmp(am.msg, "K3 SAVED") == 0 && !am.learn);
    CHECK(am.kmode[0][2] == AM_KM_REL && am.kfmt[0][2] == AM_RF_BIN && strncmp(am.kname[0][2], "CUTOFF", 8) == 0);
    CHECK(am.kmode[0][1] == AM_KM_ABS && am.kmode[0][3] == AM_KM_ABS);   /* the other knobs of the bank as they were */
    run_ms(1100);
    CHECK(nor_progs == 1 && strncmp(am_st.cur.kname[0][2], "CUTOFF", 8) == 0 && am_st.cur.kmode[0][2] == AM_KM_REL);
    {
        am_card_t c[8];
        am_pers_cards(c);
        CHECK(strcmp(c[2].label, "CUTOFF") == 0 && c[2].kind == AM_CK_ENDLESS && strcmp(c[2].cc, "CC22") == 0 &&
              strcmp(c[1].label, "CC21") == 0 && c[1].kind == AM_CK_KNOB);
    }
    am.msg_ms = 0;
    nsent = 0;
    turn(2, 1, 100);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 22 && d2 == 65);   /* K3 RELATIVE BIN: +1 = 65 */
    turn(1, 1, 100);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 21 && d2 == 65);   /* K2 ABSOLUTE: 64 + 1 */
    run_ms(700);
    redraw();
    dump("card_with_title");
    /* a fader's config, on the fader page: CC and TITLE */
    press(AM_B_FADER_BANK);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    press(AM_B_RIGHT); press(AM_B_RIGHT);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    CHECK(am.page == AM_PG_CONFIG && am.cf_f && am.cf_i == 1);
    {
        uint8_t r[8];
        char t[24];
        CHECK(am_cf_rows(r) == 3 && r[0] == AM_CR_CC && r[1] == AM_CR_CH && r[2] == AM_CR_TITLE);
        am_pers_title(t, sizeof t);
        CHECK(strncmp(t, "F2 CONFIG", 9) == 0);
    }
    turn(0, 2, 100);                                    /* CC 53 -> 55 */
    press(AM_B_RIGHT);                                  /* (stage 2q) CHANNEL 1 -> 3; 16 wraps to 1 */
    turn(0, 2, 100);
    CHECK(am.cf_v[AM_CR_CH] == 2);
    turn(0, -3, 100);
    CHECK(am.cf_v[AM_CR_CH] == 15);
    turn(0, 3, 100);
    press(AM_B_RIGHT);
    {
        static const int K[] = {11, 4, 21, 4, 11};      /* L E V E L */
        for (int i = 0; i < 5; i++) { ev(AM_EV_KEY, K[i], 100); ev(AM_EV_KEY, K[i], 0); }
    }
    redraw();
    dump("fader_config");
    press(AM_B_SEQ_REC);
    CHECK(am.page == AM_PG_FADERS && am.fcc[0][1] == 55 && strncmp(am.fname[0][1], "LEVEL", 8) == 0 &&
          strcmp(am.msg, "F2 SAVED") == 0 && am.fch[0][1] == 2);
    am.msg_ms = 0;
    redraw();
    dump("fader_page_titles");
    press(AM_B_KNOB_BANK);
    run_ms(3100);
    boot();                                             /* power cycle: each knob's own settings and titles back */
    CHECK(am.kmode[0][2] == AM_KM_REL && am.kfmt[0][2] == AM_RF_BIN && am.kmode[0][1] == AM_KM_ABS);
    CHECK(strncmp(am.kname[0][2], "CUTOFF", 8) == 0 && strncmp(am.fname[0][1], "LEVEL", 8) == 0 && am.fcc[0][1] == 55);
    {   /* a title with a character outside A-Z 0-9 space: the record refused */
        am_rec_t r = am_st.cur;
        r.kname[1][0][0] = 'a';
        r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));
    }
    /* the global page: KNOBS A differ -> MIXED; a turn sets all 8 (to K1's) */
    am.msg_ms = 0;
    press(AM_B_GLOBE);
    {
        char l[20], v[20];
        am_grow_text(AM_GR_MODE << 2 | 0, l, v, sizeof v);
        CHECK(strcmp(v, "MIXED") == 0);
        am_grow_text(AM_GR_MODE << 2 | 1, l, v, sizeof v);
        CHECK(strcmp(v, "ABSOLUTE") == 0);
    }
    redraw();
    dump("global_mixed");
    turn(0, 1, 100);
    for (int i = 0; i < 8; i++) CHECK(am.kmode[0][i] == AM_KM_ABS);
    press(AM_B_GLOBE);
    CHECK(am.page == AM_PG_KNOBS);

    /* ===== 19. a version 3 record (stage 2b) taken over as version 4 ===== */
    {
        am_rec_v3_t o;
        memset(nor, 0xFF, sizeof nor);
        memset(&o, 0, sizeof o);
        o.magic = AM_ST_MAGIC; o.ver = 3; o.size = AM_ST_V3; o.seq = 20; o.prog = 5; o.kbank = 1; o.flags = 4;
        for (int b = 0; b < 4; b++) {
            for (int i = 0; i < 8; i++) {
                o.knob_cc[b][i] = o.cw_cc[b][i] = o.ccw_cc[b][i] = (uint8_t)(20 + 8 * b + i);
                o.cw_val[b][i] = 127;
            }
            for (int i = 0; i < 4; i++) o.fader_cc[b][i] = (uint8_t)(52 + 4 * b + i);
        }
        o.kmode[1] = AM_KM_REL; o.kfmt[1] = AM_RF_BIN; o.kmode[2] = AM_KM_CW; o.ccw_val[2][3] = 9;
        o.crc = am_crc32(&o, AM_ST_V3 - 4u);
        memcpy(nor + 256, &o, sizeof o);                /* (its second slot) */
        boot();
        CHECK(am_st.slot == -1 && am_st.sec == 0 && am_st.cur.ver == AM_ST_VER && am.prog == 5 && am.kbank == 1);
        CHECK(am.kmode[1][7] == AM_KM_REL && am.kfmt[1][0] == AM_RF_BIN && am.kmode[2][3] == AM_KM_CW && am.kfix[2][5] == 1 && am.kfix[1][5] == 0);
        CHECK(am.ccw_val[2][3] == 9 && am.cw_val[0][0] == 127 && am.kname[0][0][0] == 0 && am.fname[3][3][0] == 0);
        press(AM_B_RIGHT);                              /* (a program change: saved as v4) */
        run_ms(3100);
        CHECK(am_st.slot == (int32_t)AM_ST_SLOTS && am_st.cur.seq == 21 && am_st.cur.prog == 6);
        boot();
        CHECK(am_st.slot == (int32_t)AM_ST_SLOTS && am.kfmt[1][6] == AM_RF_BIN && am.prog == 6);
    }

    /* ===== 20. Mouse Mode: PARA; K1 / K2 drag (LEFT down, the release 200 ms after the last detent), K7 / K8
     * scroll, the curves; leaving lets the button go; the HID descriptors; the settings saved (v5), v4 migrated ===== */
    memset(nor, 0xFF, sizeof nor);
    nor_progs = 0;
    boot();
    am.msg_ms = 0;
    CHECK(amm.curve == AM_MC_NORMAL && am_mouse_rel_ms() == 200 && amm.scroll == AM_MC_NORMAL && !amm.invy);
    am_hq_r = am_hq_w;
    press(AM_B_PARA);
    CHECK(am.page == AM_PG_MOUSE && am.mret == AM_PG_KNOBS);
    {
        char t[16];
        am_pers_title(t, sizeof t);
        CHECK(strcmp(t, "MOUSE") == 0);
    }
#define HQN() (am_hq_w - am_hq_r)
#define HQ(i) (am_hq[(am_hq_r + (i)) % AM_HQ])
#define HQIS(i, b, x, y, w, p)                                                                                         \
    (HQ(i)[0] == 1 && HQ(i)[1] == (b) && (int8_t)HQ(i)[2] == (x) && (int8_t)HQ(i)[3] == (y) &&                       \
     (int8_t)HQ(i)[4] == (w) && (int8_t)HQ(i)[5] == (p))
    nsent = 0;
    fm1_ms += 500; ev(AM_EV_ENC, 2, 1);                 /* K1 CW, the first detent */
    CHECK(HQN() == 2 && HQIS(0, 1, 0, 0, 0, 0) && HQIS(1, 1, 1, 0, 0, 0));   /* LEFT down alone, then 1 px right */
    CHECK(nsent == 0 && amm.presses == 1);              /* (no MIDI from the knobs) */
    am_hq_r = am_hq_w;
    fm1_ms += 150; ev(AM_EV_ENC, 2, 1);                 /* a detent 150 ms later: the timer starts again */
    {
        uint32_t t0 = fm1_ms;
        for (int t = 0; t < 199; t++) { fm1_ms++; am_pers_poll(); }
        CHECK(amm.btn == 1 && fm1_ms - t0 == 199);      /* 199 ms after the last detent: still down */
        fm1_ms++; am_pers_poll();
        CHECK(amm.btn == 0 && amm.releases == 1);       /* exactly 200 ms: LEFT up */
        CHECK(HQN() == 2 && HQIS(0, 1, 1, 0, 0, 0) && HQIS(1, 0, 0, 0, 0, 0));
    }
    redraw();
    /* the bands (NORMAL 1 2 4 8 16): the time between detents */
    am_hq_r = am_hq_w;
    {
        static const uint32_t DT[5] = {200, 100, 40, 20, 10};
        static const int PX[5] = {1, 2, 4, 8, 16};
        for (int i = 0; i < 5; i++) {
            uint32_t h = HQN();
            fm1_ms += DT[i]; ev(AM_EV_ENC, 2, 1);
            CHECK(amm.band[2] == i && (int8_t)HQ(HQN() - 1u)[2] == PX[i] && HQN() == h + 1u + (i == 0));
        }
        fm1_ms &= ~1u; ev(AM_EV_ENC, 2, 1);             /* two reads in one (even) ms: the fastest, not very slow */
        ev(AM_EV_ENC, 2, 1);
        CHECK(amm.band[2] == 4 && (int8_t)HQ(HQN() - 1u)[2] == 16);
        frame();
        dump("mouse_page");                             /* (LEFT down: K1 K2 framed) */

        fm1_ms += 10; ev(AM_EV_ENC, 2, -1);             /* the other way: very slow again */
        CHECK(amm.band[2] == 0 && (int8_t)HQ(HQN() - 1u)[2] == -1);
        amm.curve = AM_MC_FINE;
        fm1_ms += 10; ev(AM_EV_ENC, 2, -1);
        CHECK((int8_t)HQ(HQN() - 1u)[2] == -8);         /* FINE: 1 1 2 4 8 */
        amm.curve = AM_MC_FAST;
        fm1_ms += 10; ev(AM_EV_ENC, 2, -1);
        CHECK((int8_t)HQ(HQN() - 1u)[2] == -24);        /* FAST: 1 3 6 12 24 */
        am_hq_r = am_hq_w;
        fm1_ms += 13 * 5; ev(AM_EV_ENC, 2, -13);        /* 13 detents read at once, fast: 312 px in 127 pieces */
        CHECK(HQN() == 3 && HQIS(0, 1, -127, 0, 0, 0) && HQIS(1, 1, -127, 0, 0, 0) && HQIS(2, 1, -58, 0, 0, 0));
        amm.curve = AM_MC_NORMAL;
    }
    /* K2: CW up (Y -), INVERT Y: down; K1 and K2 moving together: one press until both stop for 200 ms */
    am_hq_r = am_hq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 3, 1);
    CHECK((int8_t)HQ(HQN() - 1u)[3] == -1 && amm.btn == 1);
    amm.invy = 1;
    fm1_ms += 300; ev(AM_EV_ENC, 3, 1);
    CHECK((int8_t)HQ(HQN() - 1u)[3] == 1);
    amm.invy = 0;
    {
        uint32_t p0 = amm.presses;
        for (int i = 0; i < 10; i++) { fm1_ms += 150; ev(AM_EV_ENC, (uint32_t)(i & 1), 1); am_pers_poll(); }
        CHECK(amm.presses == p0 && amm.btn == 1);       /* never let go between them */
        run_ms(195);
        CHECK(amm.btn == 1);
        run_ms(10);
        CHECK(amm.btn == 0);
    }
    /* K7 / K8: scroll, no button; faster turns scroll more (NORMAL 1 1 2 3 5) */
    am_hq_r = am_hq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 7, 1);
    CHECK(HQN() == 1 && HQIS(0, 0, 0, 0, 1, 0) && amm.btn == 0);
    fm1_ms += 10; ev(AM_EV_ENC, 7, 1);
    CHECK(HQIS(1, 0, 0, 0, 5, 0));
    fm1_ms += 300; ev(AM_EV_ENC, 6, -1);
    CHECK(HQIS(2, 0, 0, 0, 0, -1));
    amm.scroll = AM_MC_FAST;
    fm1_ms += 10; ev(AM_EV_ENC, 6, -1);
    CHECK(HQIS(3, 0, 0, 0, 0, -8));
    amm.scroll = AM_MC_NORMAL;
    am_hq_r = am_hq_w;
    turn(4, 2, 300);                                    /* K5: the pointer only, no button */
    CHECK(HQN() == 2 && HQIS(0, 0, 1, 0, 0, 0) && HQIS(1, 0, 1, 0, 0, 0) && amm.btn == 0 && nsent == 0);
    turn(5, 1, 300);                                    /* K6: CW up */
    CHECK(HQN() == 3 && HQIS(2, 0, 0, -1, 0, 0) && amm.btn == 0);
    am_hq_r = am_hq_w;
    /* the keys still play, the pads do not (Mouse Mode: pointer pads); the wheels still send */
    ev(AM_EV_KEY, 12, 100);
    CHECK(last_msg(0x90, &ch, &d1, &d2) && d2 == 100);
    ev(AM_EV_KEY, 12, 0);
    {
        uint32_t ns = nsent;
        ev(AM_EV_PAD, 8, 90); ev(AM_EV_PAD, 8, 0);
        am_pers_poll();
        CHECK(nsent == ns && strcmp(am.msg, "NO HELPER") == 0);
    }
    ev(AM_EV_MODW, 0, 40);
    CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 1 && d2 == 40);
    /* leaving lets the button go at once: KNOB BANK, PARA, FADER BANK, GLOBE, a personality change, USB suspend */
    fm1_ms += 300; ev(AM_EV_ENC, 2, 1);
    CHECK(amm.btn == 1);
    press(AM_B_KNOB_BANK);
    CHECK(amm.btn == 0 && am.page == AM_PG_KNOBS && am.kbank == 0 && HQIS(HQN() - 1u, 0, 0, 0, 0, 0));
    press(AM_B_FADER_BANK);
    press(AM_B_PARA);
    CHECK(am.page == AM_PG_MOUSE && am.mret == AM_PG_FADERS);
    fm1_ms += 300; ev(AM_EV_ENC, 2, 1);
    press(AM_B_PARA);
    CHECK(amm.btn == 0 && am.page == AM_PG_FADERS);
    press(AM_B_PARA);
    fm1_ms += 300; ev(AM_EV_ENC, 3, 1);
    press(AM_B_GLOBE);
    CHECK(amm.btn == 0 && am.page == AM_PG_GLOBAL && am.gret == AM_PG_MOUSE);
    press(AM_B_GLOBE);
    CHECK(am.page == AM_PG_MOUSE);
    fm1_ms += 300; ev(AM_EV_ENC, 3, 1);
    usb.suspended = 1;
    am_pers_poll();
    CHECK(amm.btn == 0);
    usb.suspended = 0;
    fm1_ms += 300; ev(AM_EV_ENC, 2, 1);
    am_pers_set(AM_P_REMOTE);
    CHECK(amm.btn == 0 && am.page == AM_PG_FADERS);
    am_pers_set(AM_P_MCU);
    am_pers_set(AM_P_DUMB);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);                     /* (learn held: PARA is not Mouse Mode) */
    press(AM_B_PARA);
    CHECK(am.page == AM_PG_FADERS);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    /* the GLOBAL mouse rows: curve, release, scroll, invert Y; saved, back after a power cycle */
    press(AM_B_KNOB_BANK);
    press(AM_B_GLOBE);
    am.grow = 12;
    am_grow_fix();
    turn(0, 1, 100);                                    /* MOUSE CURVE: FAST */
    press(AM_B_RIGHT);
    turn(0, 2, 100);                                    /* MOUSE RELEASE: 300 */
    turn(0, -40, 100);                                  /* (not below 100) */
    CHECK(am_mouse_rel_ms() == 100);
    turn(0, 3, 100);                                    /* 250 (50 ms a step) */
    press(AM_B_RIGHT);
    turn(0, -1, 100);                                   /* SCROLL SPEED: SLOW */
    press(AM_B_RIGHT);
    turn(0, 1, 100);                                    /* INVERT Y: ON */
    CHECK(amm.curve == AM_MC_FAST && am_mouse_rel_ms() == 250 && amm.scroll == AM_MC_FINE && amm.invy == 1);
    {
        char l[20], v[20];
        am_grow_text(AM_GR_MREL << 2, l, v, sizeof v);
        CHECK(strcmp(l, "MOUSE RELEASE") == 0 && strcmp(v, "250 MS") == 0);
        am_grow_text(AM_GR_MSCROLL << 2, l, v, sizeof v);
        CHECK(strcmp(v, "SLOW") == 0);
    }
    redraw();
    dump("global_mouse");
    press(AM_B_GLOBE);
    run_ms(3100);
    CHECK(am_st.cur.ver == AM_ST_VER && am_st.cur.mcurve == AM_MC_FAST && am_st.cur.mrel10 == 25 && am_st.cur.minvy == 1);
    boot();
    CHECK(amm.curve == AM_MC_FAST && am_mouse_rel_ms() == 250 && amm.scroll == AM_MC_FINE && amm.invy == 1);
    {   /* a version 4 record (the per-knob build): taken over, the mouse settings at their defaults */
        am_rec_t r = am_st.cur;
        memset(nor, 0xFF, sizeof nor);
        r.ver = 4; r.mcurve = 0; r.mrel10 = 0; r.mscroll = 0; r.minvy = 0; r.seq = 30; r.kmode[1][2] = AM_KM_REL;
        r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));                       /* (not a v5) */
        memcpy(nor + 0x1000, &r, sizeof r);
        boot();
        CHECK(am_st.slot == -1 && am_st.sec == 1 && am_st.cur.ver == AM_ST_VER && am.kmode[1][2] == AM_KM_REL);
        CHECK(amm.curve == AM_MC_NORMAL && am_mouse_rel_ms() == 200 && amm.scroll == AM_MC_NORMAL && !amm.invy);
        r.mrel10 = 60; r.ver = 5; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));                       /* (a v5 release out of 100..500 refused) */
    }
    /* the HID descriptors as a host parses them: the interface, its HID descriptor, EP2 IN; the report descriptor */
    {
        static const uint8_t d[] = {AM_HID_IF(2)};
        uint32_t i = 0, depth = 0, maxdepth = 0, size = 0, count = 0, bits = 0, page = 0, ok = 1, items = 0, ids = 0;
        CHECK(sizeof d == AM_HID_LEN && d[0] == 9 && d[1] == 4 && d[2] == 2 && d[4] == 1 && d[5] == 3 && d[6] == 1 &&
              d[7] == 2);
        CHECK(d[9] == 9 && d[10] == 0x21 && d[15] == 0x22 && (d[16] | d[17] << 8) == sizeof AM_HID_REPORT);
        CHECK(d[18] == 7 && d[19] == 5 && d[20] == 0x82 && d[21] == 3 && (d[22] | d[23] << 8) == 8 && d[24] == 1);
        CHECK(memcmp(AM_HID_CLASS_DESC, d + 9, 9) == 0);
        while (i < sizeof AM_HID_REPORT) {              /* short items: tag, type, size 0 / 1 / 2 / 4 */
            uint32_t pre = AM_HID_REPORT[i], n = pre & 3u, v = 0;
            n = n == 3u ? 4u : n;
            if (i + 1u + n > sizeof AM_HID_REPORT) { ok = 0; break; }
            for (uint32_t k = 0; k < n; k++) v |= (uint32_t)AM_HID_REPORT[i + 1u + k] << (8u * k);
            switch (pre & 0xFCu) {
            case 0x04: page = v; break;                 /* usage page */
            case 0x74: size = v; break;                 /* report size */
            case 0x94: count = v; break;                /* report count */
            case 0x80: bits += size * count; break;     /* input */
            case 0xA0: depth++; if (depth > maxdepth) maxdepth = depth; break;
            case 0xC0: if (!depth) ok = 0; else depth--; break;
            default: break;
            }
            if (items == 0) ok &= pre == 0x05 && v == 1;   /* generic desktop .. */
            if (items == 1) ok &= pre == 0x09 && v == 2;   /* .. mouse */
            if (pre == 0x85) ids |= 1u << v;            /* report IDs */
            i += 1u + n;
            items++;
        }
        /* mouse 5 bytes (ID 1) + consumer keys 1 byte (ID 2) + (2p) keyboard 7 (ID 3) + absolute pointer 5 (ID 4) */
        CHECK(ok && i == sizeof AM_HID_REPORT && depth == 0 && maxdepth == 2 && bits == 8u * 18u && page == 0x01 && ids == 0x1Eu);
        CHECK(am_hid_len(1) == 6 && am_hid_len(2) == 2 && am_hid_len(3) == 8 && am_hid_len(4) == 6);   /* (EP2: 8 at most) */
    }
    /* the report ring full: the movement waits, then goes */
    {
        am_hq_r = am_hq_w;
        boot();
        press(AM_B_PARA);
        am_hq_r = am_hq_w - AM_HQ + 1u;                 /* (as if the host took nothing: 1 slot left) */
        fm1_ms += 300; ev(AM_EV_ENC, 2, 1);             /* press queued, the 1 px waits */
        CHECK(!am_hid_room() && amm.dx == 1);
        am_hq_r += 4;
        am_pers_poll();
        CHECK(amm.dx == 0 && HQIS(HQN() - 1u, 1, 1, 0, 0, 0));
        press(AM_B_PARA);
        am_hq_r = am_hq_w;
    }

    /* ===== 21. Mouse Mode v2: the PC helper link (vendor HID IF 3); K3 / K4 snap (capture -> down -> moves -> up ->
     * back, all through the helper), its 100 ms ack and the fallback; PARA tap / hold; the pad page; the pads; the
     * LEDs; v6 (the pads cached), v5 migrated; the vendor descriptors ===== */
#define VQN() (am_vq_w - am_vq_r)
#define VQ(i) (am_vq[(am_vq_r + (i)) % AM_VQ])
#define VQL() VQ(VQN() - 1u)
    memset(nor, 0xFF, sizeof nor);
    nor_progs = 0;
    am_vq_r = am_vq_w;
    am_vr_r = am_vr_w;
    boot();
    am.msg_ms = 0;
    CHECK(!amm.linked && amm.pad_on == 0);
    press(AM_B_PARA);
    CHECK(am.page == AM_PG_MOUSE);
    am_hq_r = am_hq_w;
    /* no helper: K3 is a plain drag (the HID button), "NO HELPER" */
    fm1_ms += 300; ev(AM_EV_ENC, 0, 1);
    CHECK(amm.snaps == 0 && amm.btn == 1 && VQN() == 0 && HQIS(0, 1, 0, 0, 0, 0) && HQIS(1, 1, 1, 0, 0, 0));
    am_pers_poll();
    CHECK(strcmp(am.msg, "NO HELPER: PLAIN DRAG") == 0);
    redraw();
    dump("mouse_page_v2_nohelper");
    run_ms(210);
    CHECK(amm.btn == 0);
    /* the helper comes: a ping; the SMK asks for the map; the map: pads 1 and 6, our actions kept */
    amm.pad_act[5] = AM_PA_CLICK;
    {
        uint8_t *q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_PING; q[2] = 1;
        am_vr_w++;
        am_vq_r = am_vq_w;
        am_pers_poll();
        CHECK(amm.linked && VQN() == 3 && VQ(0)[0] == AM_VH_HELLO && VQ(1)[0] == AM_VH_FX_BEHS_UP && VQ(2)[0] == AM_VH_PP_INFO_UP);
        am_vq_r = am_vq_w;
        q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_MAP; q[2] = 0x21; q[3] = 0x00; q[4 + 5] = AM_PA_HOVER;
        am_vr_w++;
        am_pers_poll();
        CHECK(amm.pad_on == 0x21u && VQN() == 1 && VQ(0)[0] == AM_VH_PAD_ACTION && VQ(0)[2] == 5 && VQ(0)[3] == AM_PA_CLICK);
        frame();
        CHECK(padled_rgb[0] == 0xFF2828u && padled_rgb[5] == 0x00FF8Cu && padled_rgb[1] == 0 && padled_rgb[8] == 0);
    }
#define HELPER(cmd, a, b, c)                                                                                           \
    do {                                                                                                               \
        uint8_t *q_ = am_vr[am_vr_w % AM_VR];                                                                          \
        memset(q_, 0, AM_VH_N);                                                                                        \
        q_[0] = (cmd); q_[2] = (a); q_[3] = (b); q_[4] = (c);                                                          \
        am_vr_w++;                                                                                                     \
        am_pers_poll();                                                                                                \
    } while (0)
    /* K3 with the helper: SNAP_BEGIN first, no HID button; the moves wait for the ack */
    am_vq_r = am_vq_w;
    am_hq_r = am_hq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 0, 1);
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_SNAP_BEGIN && VQ(0)[2] == 0 && amm.snap == AM_SN_WAIT && amm.want == 0);
    fm1_ms += 70; ev(AM_EV_ENC, 0, 1);
    CHECK(VQN() == 1 && amm.sdx == 3);                  /* (1 + 2 px, waiting: 70 ms apart, the 2nd band) */
    fm1_ms += 5; HELPER(AM_VH_SNAP_ACK, 1, 0, 0);
    CHECK(amm.snap == AM_SN_ON && VQN() == 2 && VQL()[0] == AM_VH_MOVE && (int16_t)(VQL()[2] | VQL()[3] << 8) == 3 &&
          (int16_t)(VQL()[4] | VQL()[5] << 8) == 0);
    fm1_ms += 10; ev(AM_EV_ENC, 0, -1);                 /* the other way: -1 */
    CHECK(VQN() == 3 && (int16_t)(VQL()[2] | VQL()[3] << 8) == -1 && VQL()[2] == 0xFF && VQL()[3] == 0xFF);
    redraw();
    am.msg_ms = 0;
    redraw();
    dump("mouse_page_v2");                              /* (helper linked, a snap on) */
    {
        uint32_t t0 = fm1_ms;
        for (int t = 0; t < 199; t++) { fm1_ms++; am_pers_poll(); }
        CHECK(fm1_ms - t0 == 199 && VQN() == 3 && amm.snap == AM_SN_ON);
        fm1_ms++; am_pers_poll();                       /* 200 ms after the last snap detent: SNAP_END */
        CHECK(VQN() == 4 && VQL()[0] == AM_VH_SNAP_END && amm.snap == AM_SN_OFF);
    }
    CHECK(HQN() == 0 && amm.btn == 0);                  /* (nothing through the HID mouse) */
    /* K4: Y, CW up (negative) */
    am_vq_r = am_vq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 1, 1);
    HELPER(AM_VH_SNAP_ACK, 1, 0, 0);
    CHECK(VQ(0)[0] == AM_VH_SNAP_BEGIN && VQ(0)[2] == 1 && VQL()[0] == AM_VH_MOVE &&
          (int16_t)(VQL()[4] | VQL()[5] << 8) == -1);
    /* leaving during a snap: SNAP_END at once (KNOB BANK) */
    press(AM_B_KNOB_BANK);
    CHECK(VQL()[0] == AM_VH_SNAP_END && amm.snap == AM_SN_OFF && am.page == AM_PG_KNOBS);
    press(AM_B_PARA);
    /* no ack in 100 ms: a plain drag with the moves so far; the late ack: SNAP_END */
    am_vq_r = am_vq_w;
    am_hq_r = am_hq_w;
    HELPER(AM_VH_PING, 1, 0, 0);
    fm1_ms += 300; ev(AM_EV_ENC, 0, 1);
    run_ms(95);
    CHECK(amm.snap == AM_SN_WAIT && amm.btn == 0);
    run_ms(10);
    CHECK(amm.snap == AM_SN_OFF && amm.snap_falls == 1 && amm.btn == 1 && HQIS(0, 1, 0, 0, 0, 0) &&
          HQIS(1, 1, 1, 0, 0, 0));
    CHECK(strcmp(am.msg, "NO HELPER: PLAIN DRAG") == 0);
    HELPER(AM_VH_SNAP_ACK, 1, 0, 0);
    CHECK(VQL()[0] == AM_VH_SNAP_END);
    run_ms(200);
    CHECK(amm.btn == 0);
    /* PARA: a tap (< 400 ms) leaves; held 400 ms: the pad page, let go: back to the mouse page */
    ev(AM_EV_BTN, AM_B_PARA, 1);
    run_ms(100);
    ev(AM_EV_BTN, AM_B_PARA, 0);
    CHECK(am.page == AM_PG_KNOBS);
    press(AM_B_PARA);
    CHECK(am.page == AM_PG_MOUSE);
    HELPER(AM_VH_PING, 1, 0, 0);
    ev(AM_EV_BTN, AM_B_PARA, 1);
    run_ms(390);
    CHECK(am.page == AM_PG_MOUSE);
    run_ms(15);
    CHECK(am.page == AM_PG_PADS);
    {
        char t[16];
        am_pers_title(t, sizeof t);
        CHECK(strcmp(t, "PAD MOUSE") == 0);
    }
    /* the pad page: < > pick, K1 the action (pad 3 not set: kept here, nothing sent), a pad pressed: SAVE */
    am_vq_r = am_vq_w;
    press(AM_B_RIGHT); press(AM_B_RIGHT);
    CHECK(am.psel == 2);
    press(AM_B_LEFT); press(AM_B_LEFT); press(AM_B_LEFT);
    CHECK(am.psel == 15);
    press(AM_B_RIGHT); press(AM_B_RIGHT); press(AM_B_RIGHT);
    turn(0, 3, 100);                                    /* HOVER -> CLICK -> RIGHT -> DOUBLE */
    CHECK(amm.pad_act[2] == AM_PA_DOUBLE && VQN() == 0);
    turn(0, -2, 100);
    CHECK(amm.pad_act[2] == AM_PA_CLICK);
    {
        uint32_t ns = nsent;
        ev(AM_EV_PAD, 2, 100);
        ev(AM_EV_PAD, 2, 0);
        CHECK(nsent == ns && VQN() == 1 && VQ(0)[0] == AM_VH_PAD_SAVE && VQ(0)[2] == 2 && VQ(0)[3] == AM_PA_CLICK);
    }
    HELPER(AM_VH_PAD_RESULT, 2, AM_VH_PAD_SAVE, 1);
    HELPER(AM_VH_MAP, 0x25, 0x00, 0);
    frame();
    CHECK(amm.pad_on == 0x25u && strcmp(am.msg, "PAD 3 SAVED") == 0 && padled_rgb[2] == 0xFFC800u);
    /* (the map's actions: 0 for pads 3 and 6; ours differ: sent back) */
    CHECK(VQ(VQN() - 2u)[0] == AM_VH_PAD_ACTION && VQL()[0] == AM_VH_PAD_ACTION && VQL()[2] == 5);
    am_vq_r = am_vq_w;
    turn(0, 1, 100);                                    /* pad 3 has a position: the action goes to the helper */
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_PAD_ACTION && VQ(0)[2] == 2 && VQ(0)[3] == AM_PA_RIGHT);
    redraw();
    dump("pad_mouse_page");
    /* K2: CLEAR, asked once, done on the second turn (within 2 s) */
    am_vq_r = am_vq_w;
    turn(1, 1, 100);
    CHECK(am.pclr_ms && VQN() == 0);
    turn(1, 1, 100);
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_PAD_CLEAR && VQ(0)[2] == 2 && !am.pclr_ms);
    HELPER(AM_VH_MAP, 0x21, 0x00, 0);
    frame();
    CHECK(amm.pad_on == 0x21u && padled_rgb[2] == 0x1E1E1Eu);   /* (picked, not set: faint) */
    ev(AM_EV_BTN, AM_B_PARA, 0);
    frame();
    CHECK(am.page == AM_PG_MOUSE && padled_rgb[2] == 0);
    /* a pad pressed in Mouse Mode: PAD_GO with its action; one with no position: nothing sent */
    am_vq_r = am_vq_w;
    ev(AM_EV_PAD, 5, 100); ev(AM_EV_PAD, 5, 0);
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_PAD_GO && VQ(0)[2] == 5 && VQ(0)[3] == AM_PA_CLICK);
    ev(AM_EV_PAD, 7, 100); ev(AM_EV_PAD, 7, 0);
    am_pers_poll();
    CHECK(VQN() == 1 && strcmp(am.msg, "PAD 8 NOT SET") == 0);
    /* the helper gone (2.5 s silent): NO HELPER, the pads stay lit (cached) */
    run_ms(2600);
    CHECK(!amm.linked && amm.pad_on == 0x21u && padled_rgb[0] == 0xFF2828u);
    {
        char b[48];
        am_pers_foot(b, sizeof b);
        CHECK(strncmp(b, "NO HELPER", 9) == 0);
    }
    /* saved: back after a power cycle (the LEDs before the helper comes) */
    CHECK(am_st.cur.ver == AM_ST_VER && am_st.cur.pad_on[0] == 0x21 && am_st.cur.pad_act[5] == AM_PA_CLICK &&
          am_st.cur.pad_act[2] == AM_PA_RIGHT);
    boot();
    CHECK(amm.pad_on == 0x21u && amm.pad_act[2] == AM_PA_RIGHT && !amm.linked);
    press(AM_B_PARA);
    CHECK(padled_rgb[5] == 0x00FF8Cu || (am_ui_frame(), padled_rgb[5] == 0x00FF8Cu));
    press(AM_B_PARA);
    {   /* a version 5 record (the first mouse build): taken over, no pads */
        am_rec_t r = am_st.cur;
        memset(nor, 0xFF, sizeof nor);
        r.ver = 5; r.pad_on[0] = 0; r.pad_on[1] = 0; memset(r.pad_act, 0, sizeof r.pad_act); r.seq = 40;
        r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r) && am_rec_v45_valid(&r, 5u));
        memcpy(nor, &r, sizeof r);
        boot();
        CHECK(am_st.slot == -1 && am_st.cur.ver == AM_ST_VER && amm.pad_on == 0 && amm.curve == r.mcurve);
        r.ver = 7; r.pad_act[4] = AM_PA_N; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));                       /* (a v7 action out of range refused) */
    }
    /* the vendor interface as a host parses it: IF 3, HID, EP3 IN + OUT interrupt 64 bytes 1 ms; 64-byte reports */
    {
        static const uint8_t d[] = {AM_HID_IFS(2)};
        const uint8_t *v = d + AM_HID_LEN;
        uint32_t i = 0, size = 0, count = 0, in = 0, out = 0, page = 0, depth = 0, ok = 1;
        CHECK(sizeof d == AM_HID_IFS_LEN && AM_HID_IFS_LEN == 57u && v[0] == 9 && v[1] == 4 && v[2] == 3 && v[4] == 2 &&
              v[5] == 3 && v[6] == 0 && v[7] == 0);
        CHECK(v[9] == 9 && v[10] == 0x21 && v[15] == 0x22 && (v[16] | v[17] << 8) == sizeof AM_VH_REPORT);
        CHECK(v[18] == 7 && v[19] == 5 && v[20] == 0x83 && v[21] == 3 && v[22] == 64 && v[23] == 0 && v[24] == 1);
        CHECK(v[25] == 7 && v[26] == 5 && v[27] == 0x03 && v[28] == 3 && v[29] == 64 && v[31] == 1);
        while (i < sizeof AM_VH_REPORT) {
            uint32_t pre = AM_VH_REPORT[i], n = pre & 3u, x = 0;
            n = n == 3u ? 4u : n;
            for (uint32_t k = 0; k < n; k++) x |= (uint32_t)AM_VH_REPORT[i + 1u + k] << (8u * k);
            switch (pre & 0xFCu) {
            case 0x04: page = x; break;
            case 0x74: size = x; break;
            case 0x94: count = x; break;
            case 0x80: in += size * count; break;
            case 0x90: out += size * count; break;
            case 0xA0: depth++; break;
            case 0xC0: if (!depth) ok = 0; else depth--; break;
            default: break;
            }
            i += 1u + n;
        }
        CHECK(ok && i == sizeof AM_VH_REPORT && depth == 0 && page == 0xFF00u && in == 8u * AM_VH_N && out == 8u * AM_VH_N);
    }
    /* the rings: an OUT report while the main-loop ring is full waits (am_vh_recv order kept); IN reports in order */
    {
        uint8_t m[AM_VH_N];
        am_vq_r = am_vq_w;
        for (uint32_t k = 0; k < AM_VQ; k++)
            CHECK(am_vh_send(AM_VH_PAD_GO, (const uint8_t[]){(uint8_t)k, 1}, 2));
        CHECK(!am_vh_send(AM_VH_PAD_GO, (const uint8_t[]){0, 1}, 2) && VQ(0)[2] == 0 && VQ(15)[2] == 15 &&
              (uint8_t)(VQ(15)[1] - VQ(0)[1]) == 15);
        am_vq_r = am_vq_w;
        am_vr_r = am_vr_w;
        CHECK(!am_vh_recv(m));
    }

    /* ===== 22. pad position modes: ABSOLUTE / WINDOW (pad page K3, the W badge, GLOBAL NEW PAD MODE), the mode bit
     * in the action byte, the helper's reasons (window not found, outside the window, resave); v7, v6 migrated ===== */
    memset(nor, 0xFF, sizeof nor);
    nor_progs = 0;
    am_vq_r = am_vq_w;
    am_vr_r = am_vr_w;
    boot();
    am.msg_ms = 0;
    CHECK(amm.pmode_def == 0 && amm.pad_act[0] == 0);
    press(AM_B_PARA);
    HELPER(AM_VH_PING, 1, 0, 0);
    am_vq_r = am_vq_w;
    ev(AM_EV_BTN, AM_B_PARA, 1);
    run_ms(405);
    CHECK(am.page == AM_PG_PADS && am.psel == 0);
    turn(2, 1, 100);                                    /* K3: pad 1 (no position) WINDOW: kept here, nothing sent */
    CHECK(amm.pad_act[0] == (AM_PA_WIN | AM_PA_HOVER) && VQN() == 0);
    turn(0, 1, 100);                                    /* K1: the action changes, the mode stays */
    CHECK(amm.pad_act[0] == (AM_PA_WIN | AM_PA_CLICK));
    ev(AM_EV_PAD, 0, 100); ev(AM_EV_PAD, 0, 0);         /* saved: the mode goes with it */
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_PAD_SAVE && VQ(0)[3] == (AM_PA_WIN | AM_PA_CLICK));
    HELPER(AM_VH_PAD_RESULT, 0, AM_VH_PAD_SAVE, 1);
    {
        uint8_t *q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_MAP; q[2] = 0x01; q[4] = AM_PA_WIN | AM_PA_CLICK;
        am_vr_w++;
        am_vq_r = am_vq_w;
        am_pers_poll();
        CHECK(amm.pad_on == 1 && VQN() == 0);           /* (the map agrees: nothing sent back) */
    }
    redraw();
    dump("pad_mouse_page_window");                      /* (pad 1: WINDOW, the W badge) */
    /* K3 on a pad with a position: the helper converts; it can not: "RESAVE" */
    turn(2, 1, 100);
    CHECK(amm.pad_act[0] == AM_PA_CLICK && VQN() == 1 && VQ(0)[0] == AM_VH_PAD_ACTION && VQ(0)[3] == AM_PA_CLICK);
    {
        uint8_t *q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_PAD_RESULT; q[2] = 0; q[3] = AM_VH_PAD_ACTION; q[4] = 0; q[5] = 4;
        am_vr_w++;
        am_pers_poll();
        CHECK(strcmp(am.msg, "PAD 1 RESAVE") == 0);
    }
    ev(AM_EV_BTN, AM_B_PARA, 0);
    /* a WINDOW pad pressed: the helper could not find the window / the point is outside it now */
    {
        static const struct { uint8_t why; const char *say; } W[] = {{2, "PAD 1 WINDOW NOT FOUND"}, {3, "PAD 1 OUTSIDE WINDOW"},
                                                                    {1, "PAD 1 NOT SET"}, {9, "PAD 1 NOT DONE"}};
        for (unsigned k = 0; k < 4; k++) {
            uint8_t *q = am_vr[am_vr_w % AM_VR];
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_PAD_RESULT; q[2] = 0; q[3] = AM_VH_PAD_GO; q[4] = 0; q[5] = W[k].why;
            am_vr_w++;
            am_pers_poll();
            CHECK(strcmp(am.msg, W[k].say) == 0);
        }
    }
    /* GLOBAL NEW PAD MODE: WINDOW; a pad saved the first time takes it, one saved again keeps its own */
    press(AM_B_GLOBE);
    am.grow = 16;
    am_grow_fix();
    turn(0, 1, 100);
    CHECK(amm.pmode_def == AM_PA_WIN);
    {
        char l[20], v[20];
        am_grow_text(AM_GR_PMODE << 2, l, v, sizeof v);
        CHECK(strcmp(l, "NEW PAD MODE") == 0 && strcmp(v, "WINDOW") == 0);
    }
    redraw();
    dump("global_pad_mode");
    press(AM_B_GLOBE);
    HELPER(AM_VH_PING, 1, 0, 0);
    am_vq_r = am_vq_w;
    ev(AM_EV_BTN, AM_B_PARA, 1);
    run_ms(405);
    ev(AM_EV_PAD, 9, 100); ev(AM_EV_PAD, 9, 0);         /* pad 10, new: WINDOW */
    ev(AM_EV_PAD, 0, 100); ev(AM_EV_PAD, 0, 0);         /* pad 1, saved before (ABSOLUTE now): kept */
    CHECK(VQN() == 2 && VQ(0)[2] == 9 && VQ(0)[3] == AM_PA_WIN && VQ(1)[2] == 0 && VQ(1)[3] == AM_PA_CLICK);
    ev(AM_EV_BTN, AM_B_PARA, 0);
    /* saved (v7): back after a power cycle */
    run_ms(3200);
    CHECK(am_st.cur.ver == AM_ST_VER && am_st.cur.pmode_def == AM_PA_WIN && am_st.cur.pad_act[9] == AM_PA_WIN &&
          am_st.cur.pad_act[0] == AM_PA_CLICK);
    boot();
    CHECK(amm.pmode_def == AM_PA_WIN && amm.pad_act[9] == AM_PA_WIN && amm.pad_on == 1);
    {   /* v7: the mode bit taken, anything else refused; pmode_def 0 / 0x80 only */
        am_rec_t r = am_st.cur;
        r.pad_act[3] = AM_PA_WIN | AM_PA_DOUBLE; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(am_rec_valid(&r));
        r.pad_act[3] = AM_PA_WIN | 4u; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));
        r.pad_act[3] = 0; r.pmode_def = 2; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));
        /* a version 6 record (the first pads build): its pads kept, ABSOLUTE, NEW PAD MODE ABSOLUTE */
        r = am_st.cur;
        memset(nor, 0xFF, sizeof nor);
        r.ver = 6; r.pmode_def = 0; r.pad_on[0] = 0x05; r.pad_on[1] = 0x80; memset(r.pad_act, 0, sizeof r.pad_act);
        r.pad_act[2] = AM_PA_RIGHT; r.seq = 50;
        r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r) && am_rec_v45_valid(&r, 6u));
        r.pad_act[2] = AM_PA_WIN | AM_PA_RIGHT; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_v45_valid(&r, 6u));               /* (v6 had no mode bit) */
        r.pad_act[2] = AM_PA_RIGHT; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        memcpy(nor, &r, sizeof r);
        boot();
        CHECK(am_st.slot == -1 && am_st.cur.ver == AM_ST_VER && amm.pad_on == 0x8005u && amm.pad_act[2] == AM_PA_RIGHT &&
              amm.pmode_def == 0);
    }
    am_vq_r = am_vq_w;
    am_vr_r = am_vr_w;

    /* 23: Mouse Mode faders 3 / 4: the Windows input / output volume; the whole-screen view; no CC */
    boot();
    am_pers_set(AM_P_DUMB);
    press(AM_B_PARA);
    CHECK(am.page == AM_PG_MOUSE && !amm.linked && amm.vol[0] == 0xFF && amm.vol[1] == 0xFF);
    am_vq_r = am_vq_w;
    am_hq_r = am_hq_w;
    nsent = 0;
    fm1_ms += 1000;
    ev(AM_EV_FADER, 2, 64);                             /* F3, no helper: nothing it can do */
    am_pers_poll();
    CHECK(nsent == 0 && amm.vshow == 2 && strcmp(am.msg, "INPUT VOL (NO HELPER)") == 0 && HQN() == 0);
    fm1_ms += 400; am_pers_poll();
    fm1_ms += 1000;
    ev(AM_EV_FADER, 3, 60);                             /* F4, no helper: the first reading, no tap yet */
    am_pers_poll();
    CHECK(amm.vshow == 1 && HQN() == 0 && strcmp(am.msg, "VOL (NO HELPER)") == 0);
    fm1_ms += 20;
    ev(AM_EV_FADER, 3, 70);                             /* 60 -> 70: steps 23 -> 27: 4 Volume Up taps */
    am_pers_poll();
    CHECK(amm.cctaps == 4 && HQN() == 8 && HQ(0)[0] == 2 && HQ(0)[1] == 1 && HQ(1)[0] == 2 && HQ(1)[1] == 0 &&
          HQ(7)[1] == 0 && nsent == 0);                 /* (report ID 2: key down, then up) */
    am_hq_r = am_hq_w;
    fm1_ms += 20;
    ev(AM_EV_FADER, 3, 0);                              /* to the bottom: 27 steps + 3 to be sure, Volume Down */
    for (int k = 0; k < 4; k++) { am_hq_r = am_hq_w; am_pers_poll(); }
    CHECK(amm.cctaps == 34 && amm.ccn == 0 && !amm.cckey && HQ(HQN() - 2u)[1] == 2 && HQ(HQN() - 1u)[1] == 0);
    frame();
    dump("mouse_volume_nohelper");
    /* the view: open while moving, closed exactly AM_VOL_SHOW_MS (1000) after the last move; a wobble does not hold it */
    {
        uint32_t t0;
        for (int k = 0; k < 10; k++) {                  /* moving every 100 ms for a second: open throughout */
            fm1_ms += 100;
            am_pers_poll();
            ev(AM_EV_FADER, 3, 10 + 4 * k);
            CHECK(amm.vshow == 1);
        }
        t0 = fm1_ms;
        fm1_ms += 100; ev(AM_EV_FADER, 3, 45);          /* a wobble (1 step back, 1 on) inside the jitter window: let */
        fm1_ms += 40; ev(AM_EV_FADER, 3, 46);           /* through (the level), but not holding the view */
        CHECK(amm.vshow_ms == t0);
        while (amm.vshow && fm1_ms - t0 < 3000u) {
            fm1_ms += 1;
            am_pers_poll();
            if (fm1_ms - t0 == AM_VOL_SHOW_MS - 1u)
                CHECK(amm.vshow == 1);
        }
        CHECK(!amm.vshow && fm1_ms - t0 == AM_VOL_SHOW_MS && am.dirty == AM_D_ALL);
    }
    /* the helper: the levels told; F4 picks up at 42 % (crossing it), then sets; its echoes are not outside changes */
    am_hq_r = am_hq_w;
    HELPER(AM_VH_PING, 1, 0, 0);
    CHECK(amm.linked && VQN() == 3 && VQ(0)[0] == AM_VH_HELLO && VQ(1)[0] == AM_VH_FX_BEHS_UP && VQ(2)[0] == AM_VH_PP_INFO_UP);
    am_vq_r = am_vq_w;                                  /* (the FX behaviours after link-up: not this test's) */
    HELPER(AM_VH_VOL, 0, 42, 0);
    HELPER(AM_VH_VOL, 1, 63, 0);
    CHECK(amm.vol[0] == 42 && amm.vol[1] == 63 && !amm.vpick);
    am_vq_r = am_vq_w;
    fm1_ms += 500;
    ev(AM_EV_FADER, 3, 20);                             /* 16 %: not there yet */
    am_pers_poll();
    CHECK(!(amm.vpick & 1u) && amm.vol[0] == 42 && VQN() == 0 && amm.vshow == 1 && HQN() == 0);
    frame();
    dump("mouse_volume_pickup");
    fm1_ms += 20;
    ev(AM_EV_FADER, 3, 60);                             /* 47 %: crossed 42: taken over, set */
    am_pers_poll();
    CHECK((amm.vpick & 1u) && amm.vol[0] == 47 && VQN() == 1 && VQ(0)[0] == AM_VH_VOL_SET && VQ(0)[2] == 0 &&
          VQ(0)[3] == 47);
    frame();
    dump("mouse_volume");
    HELPER(AM_VH_VOL, 0, 45, 0);                        /* (an echo of an earlier setting) */
    CHECK((amm.vpick & 1u) && amm.vol[0] == 47);
    am_vq_r = am_vq_w;                                  /* a level to the helper at most every AM_VOL_SET_MS, the last */
    ev(AM_EV_FADER, 3, 70);                             /* always: two moves at once, nothing yet; then 63 % */
    am_pers_poll();
    ev(AM_EV_FADER, 3, 80);
    am_pers_poll();
    CHECK(VQN() == 0 && amm.vwant[0] == 63);
    fm1_ms += AM_VOL_SET_MS;
    am_pers_poll();
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_VOL_SET && VQ(0)[3] == 63 && amm.vwant[0] == 0xFF);
    run_ms(AM_VOL_SHOW_MS + 50u);
    CHECK(!amm.vshow);
    HELPER(AM_VH_VOL, 0, 30, 0);                        /* changed in the Windows mixer: pick up again */
    CHECK(!(amm.vpick & 1u) && amm.vol[0] == 30);
    am_vq_r = am_vq_w;
    fm1_ms += 20;
    ev(AM_EV_FADER, 2, 80);                             /* F3: 63 %, at the input's level: taken over at once */
    am_pers_poll();
    CHECK((amm.vpick & 2u) && amm.vshow == 2 && VQN() == 1 && VQ(0)[0] == AM_VH_VOL_SET && VQ(0)[2] == 1 &&
          VQ(0)[3] == 63);
    frame();
    dump("mouse_volume_input");
    HELPER(AM_VH_VOL, 1, 255, 0);                       /* no input device */
    am_vq_r = am_vq_w;
    run_ms(500);
    fm1_ms += 20;
    ev(AM_EV_FADER, 2, 100);
    am_pers_poll();
    CHECK(amm.vnone[1] && VQN() == 0);
    CHECK(nsent == 0);                                  /* (faders 3 / 4 sent no CC in Mouse Mode) */
    ev(AM_EV_FADER, 0, 90);                             /* F1: its CC as before */
    CHECK(nsent >= 1);
    run_ms(500);
    /* leaving Mouse Mode: the faders' CCs again (taken over anew); back: the levels asked for, takeover again */
    press(AM_B_PARA);
    CHECK(am.page != AM_PG_MOUSE && !amm.vshow);
    nsent = 0;
    ev(AM_EV_FADER, 3, 0); ev(AM_EV_FADER, 3, 127);
    CHECK(nsent >= 1 && !amm.vshow);
    am_vq_r = am_vq_w;
    press(AM_B_PARA);
    CHECK(am.page == AM_PG_MOUSE && amm.vpick == 0 && VQN() == 2 && VQ(0)[0] == AM_VH_VOL_GET && VQ(0)[2] == 0 &&
          VQ(1)[0] == AM_VH_VOL_GET && VQ(1)[2] == 1);
    /* boot protocol: the volume keys are not sent (a boot mouse has 3 bytes, no IDs) */
    CHECK(AM_HID_RLEN == 183u && sizeof AM_HID_REPORT == 183u);
    am_vq_r = am_vq_w;
    am_vr_r = am_vr_w;
    am_hq_r = am_hq_w;

    /* 24: the FX pages: 16 pages (pads) x 8 knob slots; FX held saves a slot, < > its behaviour; a slot played goes
     * through the helper: remember, go, press, drag / scroll, release, back */
#define VHIN(cmd, b2, b3, b4, b5)                                                                                      \
    do {                                                                                                               \
        uint8_t *q_ = am_vr[am_vr_w % AM_VR];                                                                          \
        memset(q_, 0, AM_VH_N);                                                                                        \
        q_[0] = (cmd); q_[2] = (b2); q_[3] = (b3); q_[4] = (b4); q_[5] = (b5);                                         \
        am_vr_w++;                                                                                                     \
        am_pers_poll();                                                                                                \
    } while (0)
    boot();
    am_pers_set(AM_P_DUMB);
    am_page_to(AM_PG_KNOBS);
    amm.fx_page = 0;
    am_vq_r = am_vq_w;
    am_vr_r = am_vr_w;
    am_hq_r = am_hq_w;
    CHECK(amm.fmode_def == AM_PA_WIN);                  /* (NEW FX MODE: WINDOW by default) */
    press(AM_B_FX);
    {
        char t[24];
        am_pers_title(t, sizeof t);
        CHECK(am.page == AM_PG_FX && am.fxret == AM_PG_KNOBS && strcmp(t, "FX PAGE 1") == 0);
        nsent = 0;
        ev(AM_EV_PAD, 4, 100); ev(AM_EV_PAD, 4, 0);     /* pad 5: page 5, no note */
        am_pers_title(t, sizeof t);
        CHECK(amm.fx_page == 4 && strcmp(t, "FX PAGE 5") == 0 && nsent == 0);
    }
    frame();
    CHECK(padled_rgb[4] == 0xDCDCDCu && padled_rgb[0] == 0 && padled_rgb[15] == 0);
    fm1_ms += 300; ev(AM_EV_ENC, 2, 1);                 /* an empty slot */
    am_pers_poll();
    CHECK(strcmp(am.msg, "P5 K3 NOT SET") == 0 && VQN() == 0);
    HELPER(AM_VH_PING, 1, 0, 0);
    am_vq_r = am_vq_w;
    /* FX held + K3: its slot saved once per hold (34 = page 5 x 8 + K3), WINDOW (NEW FX MODE) */
    ev(AM_EV_BTN, AM_B_FX, 1);
    fm1_ms += 50; ev(AM_EV_ENC, 2, 1);
    fm1_ms += 50; ev(AM_EV_ENC, 2, -1);
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_FX_SAVE && VQ(0)[2] == 34 && VQ(0)[3] == (AM_FB_SNAPV | AM_PA_WIN) &&
          amm.fx_sel == 2 && am.page == AM_PG_FX);
    VHIN(AM_VH_FX_RESULT, 34, AM_VH_FX_SAVE, 1, 0);
    CHECK(strcmp(am.msg, "P5 K3 SAVED") == 0);
    {
        uint8_t *q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_FX_MAP; q[2 + 4] = 0x04; q[18 + 4] = 0x04;
        am_vr_w++;
        am_pers_poll();
        CHECK(am_fx_isset(34) && am_fx_iswin(34) && !am_fx_isset(35) && amm.fx_set[4] == 0x04);
    }
    /* FX held + < >: K3's behaviour: SNAP UP DN > SNAP L R > SCROLL UP DN > SCROLL L R, the helper told */
    am_vq_r = am_vq_w;
    press(AM_B_RIGHT);
    CHECK(am_fx_beh(34) == AM_FB_SNAPH && VQN() == 1 && VQ(0)[0] == AM_VH_FX_BEH && VQ(0)[2] == 34 && VQ(0)[3] == 1);
    press(AM_B_RIGHT);
    CHECK(am_fx_beh(34) == AM_FB_SCRV);
    redraw();
    dump("fx_behaviour");                               /* (FX held: K3 picked, SCRL UP DN) */
    press(AM_B_RIGHT); press(AM_B_RIGHT);
    CHECK(am_fx_beh(34) == AM_FB_SNAPV);                /* (round) */
    press(AM_B_LEFT);
    CHECK(am_fx_beh(34) == AM_FB_SCRH);
    press(AM_B_RIGHT);
    CHECK(am_fx_beh(34) == AM_FB_SNAPV && am.fx_used);
    /* FX held + K4 (empty): saved; < > without a new knob: the last picked */
    fm1_ms += 50; ev(AM_EV_ENC, 3, 1);
    VHIN(AM_VH_FX_RESULT, 35, AM_VH_FX_SAVE, 1, 0);
    {
        uint8_t *q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_FX_MAP; q[2 + 4] = 0x0C; q[18 + 4] = 0x0C;
        am_vr_w++;
        am_pers_poll();
    }
    redraw();
    dump("fx_assign");                                  /* (FX held: K4 picked and saved) */
    ev(AM_EV_BTN, AM_B_FX, 0);                          /* used: FX let go stays on the page */
    CHECK(am.page == AM_PG_FX && amm.fx_set[4] == 0x0C && amm.fx_sel == 3);
    am.msg_ms = 0;
    redraw();
    dump("fx_page");
    /* play K3 (DRAG SNAP UP DN): FX_BEGIN, the moves wait for its result, then MOVE (CW up), SNAP_END after release */
    am_vq_r = am_vq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 2, 1);
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_FX_BEGIN && VQ(0)[2] == 34 && VQ(0)[3] == AM_FB_SNAPV && amm.snap == AM_SN_WAIT);
    fm1_ms += 20; ev(AM_EV_ENC, 2, 1);
    CHECK(VQN() == 1 && amm.sdy < 0 && amm.fx_begins >= 1);
    VHIN(AM_VH_FX_RESULT, 34, AM_VH_FX_BEGIN, 1, 0);
    CHECK(amm.snap == AM_SN_ON && VQN() == 2 && VQ(1)[0] == AM_VH_MOVE && (int16_t)(VQ(1)[2] | VQ(1)[3] << 8) == 0 &&
          (int16_t)(VQ(1)[4] | VQ(1)[5] << 8) < 0 && HQN() == 0);   /* (nothing through the HID mouse) */
    {
        uint32_t t0 = fm1_ms;
        while (amm.snap != AM_SN_OFF && fm1_ms - t0 < 1000u) { fm1_ms += 5; am_pers_poll(); }
        CHECK(VQN() == 3 && VQ(2)[0] == AM_VH_SNAP_END && fm1_ms - t0 >= am_mouse_rel_ms());
    }
    /* SCROLL L R (FX held, < three times from SNAP UP DN): WHEEL, no button */
    ev(AM_EV_BTN, AM_B_FX, 1);
    fm1_ms += 30; ev(AM_EV_ENC, 2, 1);                  /* (saved again: picked) */
    press(AM_B_LEFT);
    ev(AM_EV_BTN, AM_B_FX, 0);
    CHECK(am_fx_beh(34) == AM_FB_SCRH);
    am_vq_r = am_vq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 2, -2);
    VHIN(AM_VH_FX_RESULT, 34, AM_VH_FX_BEGIN, 1, 0);
    CHECK(VQN() == 2 && VQ(0)[0] == AM_VH_FX_BEGIN && VQ(0)[3] == AM_FB_SCRH && VQ(1)[0] == AM_VH_WHEEL &&
          (int16_t)(VQ(1)[2] | VQ(1)[3] << 8) == 0 && (int16_t)(VQ(1)[4] | VQ(1)[5] << 8) < 0);
    /* another knob while K3 is on: K3 ends first (SNAP_END), then K4 begins */
    fm1_ms += 20; ev(AM_EV_ENC, 3, 1);
    CHECK(VQN() == 4 && VQ(2)[0] == AM_VH_SNAP_END && VQ(3)[0] == AM_VH_FX_BEGIN && VQ(3)[2] == 35 &&
          amm.snap == AM_SN_WAIT && amm.fx_slot == 35);
    VHIN(AM_VH_FX_RESULT, 34, AM_VH_FX_BEGIN, 1, 0);    /* (a late result for K3: not K4's) */
    CHECK(amm.snap == AM_SN_WAIT);
    VHIN(AM_VH_FX_RESULT, 35, AM_VH_FX_BEGIN, 0, 2);    /* K4's window is gone: nothing done */
    CHECK(amm.snap == AM_SN_OFF && strcmp(am.msg, "P5 K4 WINDOW NOT FOUND") == 0 && VQN() == 4);
    /* no result in time (600 ms): ended, "NOT DONE" */
    am_vq_r = am_vq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 3, 1);
    for (int k = 0; k < 130 && amm.snap != AM_SN_OFF; k++) { fm1_ms += 5; HELPER(AM_VH_PING, 1, 0, 0); }
    CHECK(amm.snap == AM_SN_OFF && VQL()[0] == AM_VH_SNAP_END && strcmp(am.msg, "P5 K4 NOT DONE") == 0);
    /* leaving mid-drag: KNOB BANK ends it at once */
    am_vq_r = am_vq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 2, 1);
    VHIN(AM_VH_FX_RESULT, 34, AM_VH_FX_BEGIN, 1, 0);
    CHECK(amm.snap == AM_SN_ON);
    press(AM_B_KNOB_BANK);
    CHECK(am.page == AM_PG_KNOBS && amm.snap == AM_SN_OFF && VQL()[0] == AM_VH_SNAP_END);
    /* FX tapped: in and out; held without use: stays */
    press(AM_B_FX);
    CHECK(am.page == AM_PG_FX);
    ev(AM_EV_BTN, AM_B_FX, 1); fm1_ms += 500; ev(AM_EV_BTN, AM_B_FX, 0);
    CHECK(am.page == AM_PG_FX);
    ev(AM_EV_BTN, AM_B_FX, 1); fm1_ms += 100; ev(AM_EV_BTN, AM_B_FX, 0);
    CHECK(am.page == AM_PG_KNOBS);
    /* clear: FX held + SEQ REC held + K4 */
    press(AM_B_FX);
    am_vq_r = am_vq_w;
    ev(AM_EV_BTN, AM_B_FX, 1);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    fm1_ms += 30; ev(AM_EV_ENC, 3, 1);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    ev(AM_EV_BTN, AM_B_FX, 0);
    CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_FX_CLEAR && VQ(0)[2] == 35 && !am.learn && am.page == AM_PG_FX);
    VHIN(AM_VH_FX_RESULT, 35, AM_VH_FX_CLEAR, 1, 0);
    CHECK(strcmp(am.msg, "P5 K4 CLEARED") == 0);
    {
        uint8_t *q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_FX_MAP; q[2 + 4] = 0x04; q[18 + 4] = 0x04;
        am_vr_w++;
        am_pers_poll();
    }
    frame();
    CHECK(amm.fx_set[4] == 0x04 && padled_rgb[4] == 0xDCDCDCu);
    ev(AM_EV_PAD, 0, 100); ev(AM_EV_PAD, 0, 0);         /* page 1: page 5 has a slot: its colour */
    frame();
    CHECK(amm.fx_page == 0 && padled_rgb[0] == 0xDCDCDCu &&
          padled_rgb[4] == ((uint32_t)AM_PAD_RGB[4][0] << 16 | AM_PAD_RGB[4][1] << 8 | AM_PAD_RGB[4][2]));
    /* NEW FX MODE ABSOLUTE: a slot saved as a screen point */
    amm.fmode_def = 0;
    am_vq_r = am_vq_w;
    ev(AM_EV_BTN, AM_B_FX, 1);
    fm1_ms += 30; ev(AM_EV_ENC, 0, 1);
    ev(AM_EV_BTN, AM_B_FX, 0);
    CHECK(VQN() == 1 && VQ(0)[2] == 0 && VQ(0)[3] == AM_FB_SNAPV);
    amm.fmode_def = AM_PA_WIN;
    {
        char l[20], v[20];
        am_grow_text(AM_GR_FMODE << 2, l, v, sizeof v);
        CHECK(strcmp(l, "NEW FX MODE") == 0 && strcmp(v, "WINDOW") == 0);
        am.page = AM_PG_GLOBAL;
        am.grow = 17;
        am_grow_fix();
        am.msg_ms = 0;
        redraw();
        dump("global_fx_mode");
        am.page = AM_PG_FX;
    }
    /* the helper gone: "NO HELPER", nothing sent (K3 of page 1 set, as the helper's map would) */
    amm.fx_set[0] |= 0x04u;
    run_ms(3000);
    am_vq_r = am_vq_w;
    fm1_ms += 300; ev(AM_EV_ENC, 2, 1);
    am_pers_poll();
    CHECK(!amm.linked && VQN() == 0 && strcmp(am.msg, "NO HELPER") == 0);
    /* kept in the record (v8): the slots, behaviours, page; back after a power cycle */
    ev(AM_EV_PAD, 4, 100); ev(AM_EV_PAD, 4, 0);
    run_ms(3200);
    CHECK(am_st.cur.ver == AM_ST_VER && am_st.cur.fx_set[4] == 0x04 && am_st.cur.fx_win[4] == 0x04 && am_st.cur.fx_page == 4 &&
          ((am_st.cur.fx_beh[34 / 4] >> (2 * (34 % 4))) & 3u) == AM_FB_SCRH && am_st.cur.fxmode_def == AM_PA_WIN);
    boot();
    CHECK(amm.fx_page == 4 && am_fx_isset(34) && am_fx_iswin(34) && am_fx_beh(34) == AM_FB_SCRH);
    {   /* a version 7 record: migrated, no FX slots, NEW FX MODE WINDOW */
        am_rec_t r = am_st.cur;
        memset(nor, 0xFF, sizeof nor);
        r.ver = 7;
        memset(r.fx_beh, 0, sizeof r.fx_beh); memset(r.fx_set, 0, sizeof r.fx_set); memset(r.fx_win, 0, sizeof r.fx_win);
        r.fx_page = 0; r.fxmode_def = 0;
        r.seq = 60;
        r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r) && am_rec_v45_valid(&r, 7u));
        memcpy(nor, &r, sizeof r);
        boot();
        CHECK(am_st.slot == -1 && am_st.cur.ver == AM_ST_VER && amm.fmode_def == AM_PA_WIN && !am_fx_isset(34) &&
              amm.fx_page == 0 && amm.pad_on == (uint16_t)(r.pad_on[0] | r.pad_on[1] << 8));
        r.ver = 8; r.fx_page = 16; r.crc = am_crc32(&r, AM_ST_REC - 4u);
        CHECK(!am_rec_valid(&r));                       /* (v8: the page 0..15) */
    }
    am_vq_r = am_vq_w;
    am_vr_r = am_vr_w;
    am_hq_r = am_hq_w;
    /* 25: the helper's "Reset all saved coordinates": pads only, FX only, everything; kept in the record */
    boot();
    am_pers_set(AM_P_DUMB);
    am_page_to(AM_PG_KNOBS);
    amm.pad_on = 0x0005u; amm.pad_act[0] = AM_PA_CLICK | AM_PA_WIN; amm.pad_act[2] = AM_PA_RIGHT;
    amm.fx_set[4] = 0x0C; amm.fx_win[4] = 0x04; amm.fx_beh[8] = 0x30;
    HELPER(AM_VH_PING, 1, 0, 0);
    HELPER(AM_VH_RESET, 2, 0, 0);                       /* FX only */
    CHECK(amm.fx_set[4] == 0 && amm.fx_win[4] == 0 && amm.fx_beh[8] == 0 && amm.pad_on == 0x0005u &&
          amm.pad_act[0] == (AM_PA_CLICK | AM_PA_WIN));
    HELPER(AM_VH_RESET, 1, 0, 0);                       /* pads only: none set, HOVER in NEW PAD MODE */
    CHECK(amm.pad_on == 0 && amm.pad_act[0] == amm.pmode_def && amm.pad_act[2] == amm.pmode_def);
    amm.fx_set[1] = 0x01; amm.pad_on = 0x8000u;
    HELPER(AM_VH_RESET, 3, 0, 0);                       /* everything */
    am_pers_poll();
    CHECK(amm.fx_set[1] == 0 && amm.pad_on == 0 && strcmp(am.msg, "ALL SPOTS RESET") == 0);
    press(AM_B_FX);
    frame();
    CHECK(padled_rgb[1] == 0 && padled_rgb[15] == 0);   /* (FX pages: nothing set, dark) */
    {
        am_card_t c[8];
        am_pers_cards(c);
        CHECK(strcmp(c[0].val, "-") == 0 && c[0].dim);
    }
    run_ms(3200);
    CHECK(am_st.cur.pad_on[0] == 0 && am_st.cur.pad_on[1] == 0 && am_st.cur.fx_set[1] == 0);
    press(AM_B_FX);
    am_vq_r = am_vq_w;
    am_vr_r = am_vr_w;
    am_hq_r = am_hq_w;
    /* 26: titles (helper-typed, up to 15): their own flash record; lines of 5 on the cards; kept until typed again */
    {
        char ln[3][6];
        CHECK(am_tt_wrap("", ln) == 0 && am_tt_wrap("   ", ln) == 0);
        CHECK(am_tt_wrap("KICK", ln) == 1 && strcmp(ln[0], "KICK") == 0);
        CHECK(am_tt_wrap("SERUM", ln) == 1 && strcmp(ln[0], "SERUM") == 0);                   /* exactly 5 */
        CHECK(am_tt_wrap("FILTER", ln) == 2 && strcmp(ln[0], "FILTE") == 0 && strcmp(ln[1], "R") == 0);   /* 6 */
        CHECK(am_tt_wrap("LO CUT", ln) == 2 && strcmp(ln[0], "LO") == 0 && strcmp(ln[1], "CUT") == 0);  /* word wrap */
        CHECK(am_tt_wrap("AB CD EF", ln) == 2 && strcmp(ln[0], "AB CD") == 0 && strcmp(ln[1], "EF") == 0);
        CHECK(am_tt_wrap("REVERB SEND", ln) == 3 && strcmp(ln[0], "REVER") == 0 && strcmp(ln[1], "B") == 0 &&
              strcmp(ln[2], "SEND") == 0);                                                     /* long word cut */
        CHECK(am_tt_wrap("ABCDEFGHIJKLMNO", ln) == 3 && strcmp(ln[2], "KLMNO") == 0);         /* 15 */
        CHECK(am_tt_wrap("  DRY   WET ", ln) == 2 && strcmp(ln[0], "DRY") == 0 && strcmp(ln[1], "WET") == 0);
        CHECK(sizeof(am_trec_t) == 4096u && sizeof(am_titles_t) == 176u * 16u + sizeof(am_xt_t) &&
              __builtin_offsetof(am_titles_t, x) == 176u * 16u);  /* (v13: the extras after the titles, where 0s were) */
    }
#define TTIN(kind, first, n, a, b, c)                                                                                  \
    do {                                                                                                               \
        uint8_t *q_ = am_vr[am_vr_w % AM_VR];                                                                          \
        const char *s_[3] = {(a), (b), (c)};                                                                           \
        memset(q_, 0, AM_VH_N);                                                                                        \
        q_[0] = AM_VH_TITLES; q_[2] = (kind); q_[3] = (first); q_[4] = (n);                                            \
        for (int j_ = 0; j_ < 3; j_++) if (s_[j_]) strncpy((char *)q_ + 5 + 16 * j_, s_[j_], 15);                    \
        am_vr_w++;                                                                                                     \
        am_pers_poll();                                                                                                \
    } while (0)
    memset(tnor, 0xFF, sizeof tnor);
    boot();
    CHECK(am_tts.sec == -1 && am.fx_dn == 0 && !am_tt.fx[34][0] && !am_tt.page[4][0]);   /* no record: no titles */
    am_pers_set(AM_P_DUMB);
    am_page_to(AM_PG_KNOBS);
    am_vq_r = am_vq_w;
    HELPER(AM_VH_PING, 1, 0, 0);
    amm.fx_set[4] = 0x0C; amm.fx_win[4] = 0x04;
    amm.fx_page = 4;
    press(AM_B_FX);
    tnor_progs = tnor_erases = 0;
    TTIN(0x80 | AM_TK_FX, 34, 3, "cutoff", "Reverb send", "x");   /* exactly: K3 K4 K5 of page 5 */
    TTIN(0x80 | AM_TK_PAGE, 4, 1, "SERUM", 0, 0);
    TTIN(0x80 | AM_TK_PAD, 2, 1, "KICK", 0, 0);
    CHECK(strcmp(am_tt.fx[34], "CUTOFF") == 0 && strcmp(am_tt.fx[35], "REVERB SEND") == 0 &&
          strcmp(am_tt.page[4], "SERUM") == 0 && strcmp(am_tt.pad[2], "KICK") == 0);
    {
        am_card_t c[8];
        am_pers_cards(c);
        CHECK(strcmp(c[2].title, "CUTOFF") == 0 && strcmp(c[2].val, "SNAP UD") == 0 && c[2].tcol == am_tt_rgb(4) &&
              strcmp(c[3].title, "REVERB SEND") == 0 && strcmp(c[4].title, "X") == 0 && strcmp(c[4].val, "-") == 0 &&
              c[0].title[0] == 0 && strcmp(c[0].val, "-") == 0);   /* (K5: a title, no spot; K1: neither) */
        CHECK(am_tt_rgb(8) != RGB(40, 60, 255) && am_tt_rgb(0) == RGB(255, 40, 40));   /* dark blue lightened */
    }
    TTIN(AM_TK_FX, 34, 2, "", "OTHER", 0);              /* a merge: the empty one does not clear, the other is set */
    CHECK(strcmp(am_tt.fx[34], "CUTOFF") == 0 && strcmp(am_tt.fx[35], "OTHER") == 0);
    TTIN(0x80 | AM_TK_FX, 35, 1, "Reverb send", 0, 0);
    CHECK(tnor_progs == 0);                             /* (not yet: 1 s after the last change) */
    run_ms(1200);
    CHECK(tnor_progs == 1 && tnor_erases == 1 && am_tts.sec == 0 && am_tts.seq == 1);
    run_ms(1200);
    CHECK(tnor_progs == 1);                             /* (nothing changed: no write) */
    redraw();
    dump("fx_page_titles");                             /* page 5 "SERUM": titles in its colour */
    /* a title is kept when its spot is saved again, its behaviour changes, its spot is cleared, all spots reset */
    ev(AM_EV_BTN, AM_B_FX, 1);
    fm1_ms += 30; ev(AM_EV_ENC, 2, 1);
    press(AM_B_RIGHT);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
    fm1_ms += 30; ev(AM_EV_ENC, 3, 1);
    ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
    ev(AM_EV_BTN, AM_B_FX, 0);
    HELPER(AM_VH_RESET, 3, 0, 0);
    run_ms(1200);
    CHECK(strcmp(am_tt.fx[34], "CUTOFF") == 0 && strcmp(am_tt.fx[35], "REVERB SEND") == 0 &&
          strcmp(am_tt.pad[2], "KICK") == 0 && tnor_progs == 1);
    /* other pages, other colours */
    TTIN(0x80 | AM_TK_FX, 0, 2, "VOLUME", "PAN", 0);
    TTIN(0x80 | AM_TK_PAGE, 0, 1, "MIXER", 0, 0);
    TTIN(0x80 | AM_TK_FX, 72, 3, "ATTACK", "DECAY", "SUS LEVEL");
    TTIN(0x80 | AM_TK_PAGE, 9, 1, "VERY LONG NAME", 0, 0);
    amm.fx_set[0] = 0x03; amm.fx_set[9] = 0x07;
    ev(AM_EV_PAD, 0, 100); ev(AM_EV_PAD, 0, 0);
    redraw();
    dump("fx_page_titles_2");
    ev(AM_EV_PAD, 9, 100); ev(AM_EV_PAD, 9, 0);
    redraw();
    dump("fx_page_titles_3");                           /* (a long page name: "10" and the name cut) */
    /* the power cycle: the newest record back; then a clear (exactly, empty) */
    run_ms(1200);
    CHECK(tnor_progs == 2 && am_tts.sec == 1);
    boot();
    CHECK(strcmp(am_tt.fx[34], "CUTOFF") == 0 && strcmp(am_tt.page[9], "VERY LONG NAME") == 0 && am_tts.seq == 2);
    HELPER(AM_VH_PING, 1, 0, 0);
    TTIN(0x80 | AM_TK_FX, 1, 1, "", 0, 0);
    CHECK(!am_tt.fx[1][0] && strcmp(am_tt.fx[0], "VOLUME") == 0);
    run_ms(1200);
    CHECK(tnor_progs == 3 && am_tts.sec == 0);          /* (the sectors take turns) */
    /* link up: the titles kept here go to the helper (TITLES_UP), the empty ones skipped */
    run_ms(3000);
    am_vq_r = am_vq_w;
    HELPER(AM_VH_PING, 1, 0, 0);
    {
        int ups = 0, seen34 = 0, seenpad = 0;
        for (int k = 0; k < 80; k++) {
            while (am_vq_r != am_vq_w) {
                const uint8_t *q = am_vq[am_vq_r % AM_VQ];
                if (q[0] == AM_VH_TITLES_UP) {
                    ups++;
                    for (int j = 0; j < q[4]; j++) {
                        if (q[2] == AM_TK_FX && q[3] + j == 34 && !strcmp((const char *)q + 5 + 16 * j, "CUTOFF")) seen34 = 1;
                        if (q[2] == AM_TK_PAD && q[3] + j == 2 && !strcmp((const char *)q + 5 + 16 * j, "KICK")) seen34 |= 0, seenpad = 1;
                    }
                }
                am_vq_r++;
            }
            fm1_ms += 2; am_pers_poll();
        }
        CHECK(seen34 && seenpad && ups >= 4 && ups <= 8 && amm.tt_up == 176);
    }
    /* the pad page: pad 3 "KICK" */
    press(AM_B_FX);
    am_page_to(AM_PG_MOUSE);
    amm.pad_on |= 0x0004u;
    am.psel = 2;
    am_page_to(AM_PG_PADS);
    redraw();
    dump("pad_page_titles");
    am_page_to(AM_PG_MOUSE);
    am_page_to(AM_PG_KNOBS);
    memset(tnor, 0xFF, sizeof tnor);
    memset(&am_tt, 0, sizeof am_tt);
    am_tts.sec = -1; am_tts.seq = 0;
    am_vq_r = am_vq_w;
    am_vr_r = am_vr_w;
    am_hq_r = am_hq_w;
    /* 27: the helper's editor: SELECT (the SMK frames it, an FX slot's page shown), SELECT_UP only while it is open,
     * FX_BEHS / PAD_ACTS (the editor's behaviours and actions kept as ours), FX_BEHS_UP after link-up */
    {
        uint8_t *q;
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        am_vq_r = am_vq_w;
        HELPER(AM_VH_PING, 1, 0, 0);
        am_vq_r = am_vq_w;
        memset(amm.fx_set, 0, sizeof amm.fx_set);
        amm.fx_set[2] = 0x24; amm.fx_win[2] = 0x04;
        HELPER(AM_VH_SELECT, 0, 21, 0);                 /* page 3 K6 selected in the editor */
        CHECK(am.page == AM_PG_FX && amm.fx_page == 2 && amm.hsel_fx == 22 && amm.editor && am.fxret == AM_PG_KNOBS);
        {
            am_card_t c[8];
            am_pers_cards(c);
            CHECK(c[5].frame && !c[2].frame && !c[0].frame);
        }
        redraw();
        dump("fx_select_from_helper");
        /* used here: selected there (the page by a pad, a slot by its knob) */
        am_vq_r = am_vq_w;
        ev(AM_EV_PAD, 6, 100); ev(AM_EV_PAD, 6, 0);
        CHECK(amm.fx_page == 6 && VQN() == 1 && VQ(0)[0] == AM_VH_SELECT_UP && VQ(0)[2] == 2 && VQ(0)[3] == 6);
        ev(AM_EV_PAD, 2, 100); ev(AM_EV_PAD, 2, 0);
        am_vq_r = am_vq_w;
        fm1_ms += 30; ev(AM_EV_ENC, 2, 1);                 /* K3 of page 3 (set): FX_BEGIN, then SELECT_UP */
        CHECK(VQN() == 2 && VQ(0)[0] == AM_VH_FX_BEGIN && VQ(1)[0] == AM_VH_SELECT_UP && VQ(1)[2] == 0 && VQ(1)[3] == 18 &&
              amm.hsel_fx == 19);
        run_ms(2000);
        /* the behaviours from the editor: every one; the pad actions too */
        q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_FX_BEHS;
        for (int i = 0; i < 32; i++) q[2 + i] = (uint8_t)(i * 7);
        am_vr_w++;
        am_pers_poll();
        CHECK(amm.fx_beh[5] == 35 && amm.fx_beh[31] == (uint8_t)(31 * 7));
        q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_PAD_ACTS;
        for (int i = 0; i < 16; i++) q[2 + i] = (uint8_t)((i & 3) | (i & 1 ? AM_PA_WIN : 0) | 0x1C);
        am_vr_w++;
        am_pers_poll();
        CHECK(amm.pad_act[3] == (3 | AM_PA_WIN) && amm.pad_act[2] == 2);   /* (other bits dropped) */
        run_ms(1500);
        {
            CHECK(am_st.cur.fx_beh[5] == 35 && am_st.cur.pad_act[3] == (3 | AM_PA_WIN));   /* (kept: the record) */
        }
        /* the editor closed: no SELECT_UP; a link-up: the behaviours go up (FX_BEHS_UP) */
        HELPER(AM_VH_SELECT, 254, 0, 0);
        am_vq_r = am_vq_w;
        ev(AM_EV_PAD, 9, 100); ev(AM_EV_PAD, 9, 0);
        CHECK(VQN() == 0 && !amm.editor && amm.hsel_fx == 0 && amm.fx_page == 9);
        run_ms(3000);
        CHECK(!amm.linked);
        am_vq_r = am_vq_w;
        HELPER(AM_VH_PING, 1, 0, 0);
        CHECK(VQN() == 3 && VQ(0)[0] == AM_VH_HELLO && VQ(1)[0] == AM_VH_FX_BEHS_UP && VQ(1)[2 + 5] == 35);
        press(AM_B_FX);
        am_page_to(AM_PG_KNOBS);
        memset(amm.fx_beh, 0, sizeof amm.fx_beh);
        memset(amm.pad_act, 0, sizeof amm.pad_act);
        memset(amm.fx_set, 0, sizeof amm.fx_set);
        memset(amm.fx_win, 0, sizeof amm.fx_win);
        amm.fx_page = 0;
        am_vq_r = am_vq_w;
        am_vr_r = am_vr_w;
        am_hq_r = am_hq_w;
        run_ms(1500);
    }

    /* 28: the helper's editor, MIDI CTRL: CTRL_GET (every knob, fader and the globals go up), CTRL / GLOBAL from the
     * editor (kept; one not valid left as it was; each echoed), a change made here goes up, SELECT kind 3 / 4 (the
     * bank and page shown, framed), SELECT_UP from a knob turned / a fader moved (once), the link gone: no more */
    {
        uint8_t got[48] = {0}, *q;
        int globs = 0, ups = 0;
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        am.kbank = 0;
        am_vq_r = am_vq_w;
        HELPER(AM_VH_PING, 1, 0, 0);
        am_vq_r = am_vq_w;
        HELPER(AM_VH_CTRL_GET, 3, 0, 0);
        for (int p = 0; p < 40; p++) {
            for (uint32_t k = 0; k < VQN(); k++) {
                const uint8_t *r = VQ(k);
                if (r[0] == AM_VH_CTRL_UP) {
                    ups++;
                    for (int j = 0; j < r[2] && j < 3; j++) {
                        const uint8_t *e = r + 3 + 17 * j;
                        if (e[0] < 48) got[e[0]]++;
                        if (e[0] == 10)
                            CHECK(e[1] == am.kcc[1][2] && e[2] == am.kmode[1][2] && e[5] == am.cw_cc[1][2]);
                    }
                } else if (r[0] == AM_VH_GLOBAL_UP) {
                    globs++;
                    CHECK(r[2] == amm.curve && r[3] == amm.rel10 && r[6] == amm.pmode_def);
                }
            }
            am_vq_r = am_vq_w;
            fm1_ms += 5;
            am_pers_poll();
        }
        {
            int all = 1;
            for (int g = 0; g < 48; g++) all &= got[g] == 1;
            CHECK(all && ups == 16 && globs == 1);
        }
        /* the editor sets bank 2 K3 (RELATIVE, BIN, FIXED, "CUTOFF") and bank 2 fader 2 ("EXPR") */
        q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_CTRL; q[2] = 3;
        {
            uint8_t a[17] = {10, 74, AM_KM_REL, AM_RF_BIN, 1 | 5 << 4, 20, 127, 21, 0, 'C', 'U', 'T', 'O', 'F', 'F', 0, 0};
            uint8_t f[17] = {37, 11, 0, 0, 3 << 4, 0, 0, 0, 0, 'E', 'X', 'P', 'R', 0, 0, 0, 0};   /* (2q: ch 6, ch 4) */
            uint8_t x[17] = {11, 30, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};   /* mode 5: not valid */
            memcpy(q + 3, a, 17); memcpy(q + 20, f, 17); memcpy(q + 37, x, 17);
        }
        am_vr_w++;
        {
            uint8_t k11 = am.kcc[1][3];
            am_pers_poll();
            CHECK(am.kcc[1][2] == 74 && am.kmode[1][2] == AM_KM_REL && am.kfmt[1][2] == AM_RF_BIN && am.kfix[1][2] == 1 &&
                  am.cw_cc[1][2] == 20 && am.ccw_cc[1][2] == 21 && !memcmp(am.kname[1][2], "CUTOFF\0\0", 8) &&
                  am.fcc[1][1] == 11 && !memcmp(am.fname[1][1], "EXPR", 5) && am.kcc[1][3] == k11 &&
                  am.kch[1][2] == 5 && am.fch[1][1] == 3);
            CHECK(VQN() >= 1 && VQ(0)[0] == AM_VH_CTRL_UP && VQ(0)[2] == 3 && VQ(0)[3] == 10 && VQ(0)[4] == 74 &&
                  VQ(0)[3 + 17] == 11 && VQ(0)[3 + 18] == k11 && VQ(0)[3 + 34] == 37 &&   /* (each echoed: the refused one as it is) */
                  VQ(0)[3 + 4] == (1 | 5 << 4) && VQ(0)[3 + 34 + 4] == 3 << 4);
        }
        /* a title too wide for the card: refused */
        q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_CTRL; q[2] = 1; q[3] = 10; q[4] = 75; memset(q + 12, 'W', 8);
        am_vr_w++;
        am_pers_poll();
        CHECK(am.kcc[1][2] == 74);
        run_ms(1500);
        CHECK(am_st.cur.knob_cc[1][2] == 74 && am_st.cur.kmode[1][2] == AM_KM_REL && am_st.cur.fader_cc[1][1] == 11 &&
              !memcmp(am_st.cur.kname[1][2], "CUTOFF", 6));
        /* changed here: goes up */
        am_vq_r = am_vq_w;
        am.kcc[0][4] = 99;
        run_ms(100);
        CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_CTRL_UP && VQ(0)[2] == 1 && VQ(0)[3] == 4 && VQ(0)[4] == 99);
        /* the globals */
        am_vq_r = am_vq_w;
        q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_GLOBAL; q[2] = 2; q[3] = 30; q[4] = 0; q[5] = 1; q[6] = AM_PA_WIN; q[7] = 0;
        am_vr_w++;
        am_pers_poll();
        CHECK(amm.curve == 2 && amm.rel10 == 30 && amm.scroll == 0 && amm.invy == 1 && amm.pmode_def == AM_PA_WIN &&
              amm.fmode_def == 0 && VQN() == 1 && VQ(0)[0] == AM_VH_GLOBAL_UP && VQ(0)[3] == 30);
        am_vq_r = am_vq_w;
        HELPER(AM_VH_GLOBAL, 1, 5, 0);                  /* release 50 ms: not valid */
        CHECK(amm.curve == 2 && amm.rel10 == 30 && VQN() == 1 && VQ(0)[0] == AM_VH_GLOBAL_UP);
        run_ms(1500);
        CHECK(am_st.cur.mrel10 == 30 && am_st.cur.minvy == 1 && am_st.cur.knob_ch[1][2] == 5 && am_st.cur.fader_ch[1][1] == 3);
        /* (stage 2q) the ports and channels: GLOBAL_UP carries them; an older helper's GLOBAL ([7] 0) leaves them */
        {
            uint8_t sp0[AM_SRC_N];
            memcpy(sp0, am.sport, sizeof sp0);
            am_vq_r = am_vq_w;
            q = am_vr[am_vr_w % AM_VR];
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_GLOBAL; q[2] = 2; q[3] = 30; q[4] = 0; q[5] = 1; q[6] = AM_PA_WIN; q[7] = 0;
            q[9] = 1;
            for (int i = 0; i < AM_SRC_N; i++) q[10 + i] = AM_PT_KEYS;
            q[10 + AM_SRC_N + AM_SCH_PEDAL] = 7; q[10 + AM_SRC_N + AM_SCH_PADS] = 9;
            am_vr_w++;
            am_pers_poll();
            CHECK(am.sport[AM_SRC_KNOBS] == AM_PT_KEYS && am.sport[AM_SRC_PADS] == AM_PT_KEYS && am.sch[AM_SCH_PEDAL] == 7 &&
                  VQN() == 1 && VQ(0)[0] == AM_VH_GLOBAL_UP && VQ(0)[9] == 3 && VQ(0)[20] == 9 &&
                  VQ(0)[10 + AM_SRC_FADERS] == AM_PT_KEYS && VQ(0)[10 + AM_SRC_N + AM_SCH_PEDAL] == 7);
            am_vq_r = am_vq_w;
            q = am_vr[am_vr_w % AM_VR];
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_GLOBAL; q[2] = 2; q[3] = 30; q[4] = 0; q[5] = 1; q[6] = AM_PA_WIN;
            q[9] = 1; q[10] = 3;                        /* (a port not valid: the ports left as they were) */
            am_vr_w++;
            am_pers_poll();
            CHECK(am.sport[AM_SRC_KEYS] == AM_PT_KEYS && am.sch[AM_SCH_PEDAL] == 7);
            HELPER(AM_VH_GLOBAL, 2, 30, 0);             /* (an older helper: [7] 0) */
            CHECK(am.sport[AM_SRC_KEYS] == AM_PT_KEYS && am.sch[AM_SCH_PEDAL] == 7);
            memcpy(am.sport, sp0, sizeof sp0);
            am.sch[AM_SCH_PEDAL] = 0;
        }
        /* SELECT a knob: its bank and page, framed */
        am_page_to(AM_PG_MOUSE);
        HELPER(AM_VH_SELECT, 3, 13, 0);                 /* bank 2 K6 */
        CHECK(am.page == AM_PG_KNOBS && am.kbank == 1 && amm.hsel_ctl == 14);
        {
            am_card_t c[8];
            am_pers_cards(c);
            CHECK(c[5].frame && !c[2].frame);
        }
        redraw();
        dump("knob_select_from_helper");
        HELPER(AM_VH_SELECT, 4, 5, 0);                  /* bank 2 fader 2 */
        CHECK(am.page == AM_PG_FADERS && am.fbank == 1 && amm.hsel_ctl == 38);
        redraw();
        dump("fader_select_from_helper");
        /* the page shown here: the open editor follows (SELECT_UP 8 page sub), once a change; the editor closed:
         * nothing; opened again: the page at once */
        {
#define PGUPS(pg, sb, n)                                                                                                \
    do {                                                                                                               \
        uint32_t k_, c_ = 0, ok_ = 1;                                                                                  \
        for (k_ = 0; k_ < VQN(); k_++)                                                                                 \
            if (VQ(k_)[0] == AM_VH_SELECT_UP && VQ(k_)[2] == 8) {                                                      \
                c_++;                                                                                                  \
                ok_ &= VQ(k_)[3] == (pg) && VQ(k_)[4] == (sb);                                                         \
            }                                                                                                          \
        CHECK(c_ == (n) && ok_);                                                                                       \
        am_vq_r = am_vq_w;                                                                                             \
    } while (0)
            uint8_t kb0 = am.kbank, pp0 = apt.page;
            am_vq_r = am_vq_w;
            amm.page_up = 0;                            /* (as if the editor had just opened) */
            am_pers_poll();
            PGUPS(AM_PG_FADERS, 1, 1u);
            am_pers_poll();
            PGUPS(0, 0, 0u);
            am_page_to(AM_PG_PATCH);
            apt.page = 3;
            am_pers_poll();
            PGUPS(AM_PG_PATCH, 3, 1u);
            HELPER(AM_VH_SELECT, 254, 0, 0);            /* the editor closed */
            am_page_to(AM_PG_GLOBAL);
            am_pers_poll();
            CHECK(!amm.editor);
            PGUPS(0, 0, 0u);
            HELPER(AM_VH_SELECT, 255, 0, 0);            /* opened again: the page now */
            CHECK(amm.editor);
            PGUPS(AM_PG_GLOBAL, 0, 1u);
            am_page_to(AM_PG_KNOBS);
            am.kbank = 2;
            am_pers_poll();
            PGUPS(AM_PG_KNOBS, 2, 1u);
            am.kbank = kb0;
            apt.page = pp0;
#undef PGUPS
        }
        /* used here: selected there, once */
        am_page_to(AM_PG_KNOBS);
        am_vq_r = am_vq_w;
        fm1_ms += 30; ev(AM_EV_ENC, 1, 1);
        fm1_ms += 30; ev(AM_EV_ENC, 1, 1);
        {
            int sel = 0, idx = -1;
            for (uint32_t k = 0; k < VQN(); k++)
                if (VQ(k)[0] == AM_VH_SELECT_UP) { sel++; idx = VQ(k)[2] * 100 + VQ(k)[3]; }
            CHECK(sel == 1 && idx == 309 && amm.hsel_ctl == 10);
        }
        am_vq_r = am_vq_w;
        fm1_ms += 300; ev(AM_EV_FADER, 2, 20);
        fm1_ms += 300; ev(AM_EV_FADER, 2, 60);
        {
            int sel = 0, idx = -1;
            for (uint32_t k = 0; k < VQN(); k++)
                if (VQ(k)[0] == AM_VH_SELECT_UP) { sel++; idx = VQ(k)[2] * 100 + VQ(k)[3]; }
            CHECK(sel == 1 && idx == 406);
        }
        /* the link gone: nothing goes up any more */
        run_ms(3000);
        CHECK(!amm.linked && !amm.ctl_on && !amm.hsel_ctl);
        am_vq_r = am_vq_w;
        am.kcc[0][4] = 98;
        run_ms(100);
        CHECK(VQN() == 0);
        am.kcc[0][4] = 20 + 4;
        am.kbank = 0; am.fbank = 0;
        am_page_to(AM_PG_KNOBS);
        am_vq_r = am_vq_w;
        am_vr_r = am_vr_w;
        am_hq_r = am_hq_w;
        run_ms(1500);
    }

    /* 29: the scale-aware keybed (MIDI CTRL, stage 2k): CHROMATIC as before; SNAP (the nearest, the lower on a tie),
     * MAP (every key a degree), MUTE; the range's ends (0..127, nothing outside); a note held across a scale / channel
     * change ends as it started; per-key overrides (NOTE, CC velocity / 127 then 0, OFF); the velocity curves (keys,
     * pads); the GLOBAL rows and the curve view; the editor's KEYBED / KEYBED_UP / KEYS_UP; kept in the record (v9),
     * a v8 record migrated */
    {
        uint32_t n0;
        am_kb_t kb0;
#define KEY(k, v) ev(AM_EV_KEY, (k), (v))
#define NOTE_IS(n, v) (last_msg(0x90, &ch, &d1, &d2) && d1 == (n) && d2 == (v))
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        am.oct = 0;
        kb0 = am.kb;
        CHECK(kb0.scale == AM_SC_CHROM && kb0.mode == AM_KBM_SNAP && kb0.ch == 0 && kb0.trans == 0 &&
              kb0.vc[0][0] == AM_VC_LINEAR && kb0.vc[1][1] == 100 && kb0.vc[0][5] == 127 && am_kb_ok(&kb0));
        nsent = 0;
        KEY(1, 100);
        CHECK(NOTE_IS(49, 100) && ch == 0);
        KEY(1, 0);
        CHECK(last_msg(0x80, &ch, &d1, &d2) && d1 == 49);
        /* C MAJOR, SNAP */
        am.kb.scale = AM_SC_MAJ;
        for (int k = 0; k < 13; k++) {
            static const int WANT[13] = {48, 48, 50, 50, 52, 53, 53, 55, 55, 57, 57, 59, 60};   /* C# D# F# G# A#: down */
            nsent = 0;
            KEY(k, 90);
            CHECK(NOTE_IS(WANT[k], 90));
            KEY(k, 0);
        }
        am.kb.root = 2;                                 /* D MAJOR: C (between B and C#) -> B */
        KEY(0, 80);
        CHECK(NOTE_IS(47, 80));
        KEY(0, 0);
        am.kb.root = 0;
        am.kb.scale = AM_SC_MAJP;                       /* C MAJ PENTA: F -> E (1 down), F# -> G (1 up) */
        KEY(5, 80); CHECK(NOTE_IS(52, 80)); KEY(5, 0);
        KEY(6, 80); CHECK(NOTE_IS(55, 80)); KEY(6, 0);
        /* MAP */
        am.kb.scale = AM_SC_MAJ;
        am.kb.mode = AM_KBM_MAP;
        KEY(0, 70); CHECK(NOTE_IS(48, 70)); KEY(0, 0);
        KEY(1, 70); CHECK(NOTE_IS(50, 70)); KEY(1, 0);
        KEY(7, 70); CHECK(NOTE_IS(60, 70)); KEY(7, 0);
        KEY(36, 70); CHECK(NOTE_IS(110, 70)); KEY(36, 0);   /* (5 octaves + 1 degree) */
        am.kb.root = 2;                                 /* D MAJOR MAP: the lowest key C# (the first at or above C) */
        KEY(0, 70); CHECK(NOTE_IS(49, 70)); KEY(0, 0);
        am.kb.root = 0;
        /* MUTE */
        am.kb.mode = AM_KBM_MUTE;
        n0 = nsent;
        KEY(1, 70); KEY(1, 0);
        CHECK(nsent == n0 && !am.key_note[1]);
        KEY(2, 70); CHECK(NOTE_IS(50, 70)); KEY(2, 0);
        /* the ends of the range: nothing outside 0..127 */
        am.kb.mode = AM_KBM_MAP;
        am.oct = 3; am.kb.trans = 24;                   /* key 0 = 108 */
        KEY(0, 60); CHECK(NOTE_IS(108, 60)); KEY(0, 0);
        KEY(11, 60); CHECK(NOTE_IS(127, 60)); KEY(11, 0);
        n0 = nsent;
        KEY(12, 60); KEY(12, 0); KEY(36, 60); KEY(36, 0);
        CHECK(nsent == n0);
        am.kb.scale = AM_SC_CHROM;
        KEY(19, 60); CHECK(NOTE_IS(127, 60)); KEY(19, 0);
        n0 = nsent;
        KEY(20, 60); KEY(20, 0);
        CHECK(nsent == n0);
        am.oct = -3; am.kb.trans = -24;                 /* key 0 = -12 */
        am.kb.scale = AM_SC_MAJ;
        am.kb.mode = AM_KBM_SNAP;
        n0 = nsent;
        KEY(0, 60); KEY(0, 0); KEY(11, 60); KEY(11, 0);  /* -12, -1: nothing */
        CHECK(nsent == n0);
        KEY(12, 60); CHECK(NOTE_IS(0, 60)); KEY(12, 0);
        KEY(13, 60); CHECK(NOTE_IS(0, 60)); KEY(13, 0);   /* C# 1 -> 0 */
        am.oct = 0; am.kb.trans = 0;
        /* a note held across a scale change and a channel change: its note off as it started */
        KEY(1, 100);
        CHECK(NOTE_IS(48, 100) && ch == 0 && am.key_note[1] == 49);
        am.kb.scale = AM_SC_CHROM;
        am.kb.ch = 5;
        KEY(1, 0);
        CHECK(last_msg(0x80, &ch, &d1, &d2) && d1 == 48 && ch == 0 && !am.key_note[1]);
        KEY(1, 100);
        CHECK(NOTE_IS(49, 100) && ch == 5);
        KEY(1, 0);
        /* the transpose */
        am.kb.trans = -5;
        KEY(5, 64); CHECK(NOTE_IS(48, 64)); KEY(5, 0);
        am.kb.trans = 0;
        /* overrides: NOTE (the octave does not move it), CC (velocity; 127), OFF */
        am.kb.ov[5][0] = AM_KO_NOTE; am.kb.ov[5][1] = 60;
        am.kb.ov[6][0] = AM_KO_CC; am.kb.ov[6][1] = 20;
        am.kb.ov[7][0] = AM_KO_CC; am.kb.ov[7][1] = 21; am.kb.ov[7][2] = 1;
        am.kb.ov[8][0] = AM_KO_OFF;
        am.oct = 1;
        KEY(5, 77); CHECK(NOTE_IS(60, 77) && ch == 5); KEY(5, 0);
        nsent = 0;
        KEY(6, 77);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 20 && d2 == 77 && ch == 5 && am.key_cc[6] == 21 && count_msg(0x90) == 0);
        KEY(6, 0);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 20 && d2 == 0 && !am.key_cc[6]);
        KEY(7, 30);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 21 && d2 == 127);
        KEY(7, 0);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 21 && d2 == 0);
        n0 = nsent;
        KEY(8, 77); KEY(8, 0);
        CHECK(nsent == n0);
        am.oct = 0;
        /* the velocity curves */
        {
            uint8_t lin[6] = {AM_VC_LINEAR, 100, 1, 43, 85, 127}, soft[6] = {AM_VC_SOFT, 100, 1, 43, 85, 127},
                    hard[6] = {AM_VC_HARD, 100, 1, 43, 85, 127}, cus[6] = {AM_VC_CUSTOM, 100, 1, 127, 127, 127};
            int mono = 1;
            for (uint32_t v = 2; v <= 127; v++) mono &= am_vc_eval(soft, v) >= am_vc_eval(soft, v - 1);
            CHECK(am_vc_eval(lin, 64) == 64 && am_vc_eval(lin, 1) == 1 && am_vc_eval(soft, 64) > 64 &&
                  am_vc_eval(hard, 64) < 64 && am_vc_eval(soft, 127) == 127 && am_vc_eval(hard, 1) == 1 &&
                  am_vc_eval(cus, 43) == 127 && am_vc_eval(cus, 1) == 1 && mono);
        }
        am.kb.vc[0][0] = AM_VC_FIXED; am.kb.vc[0][1] = 90;
        KEY(0, 20); CHECK(NOTE_IS(48, 90) && am.vin == 20 && am.vout == 90 && am.vsrc == 0); KEY(0, 0);
        am.kb.vc[1][0] = AM_VC_FIXED; am.kb.vc[1][1] = 77;
        ev(AM_EV_PAD, 8, 30);
        CHECK(NOTE_IS(36, 77) && ch == AM_DRUM_CH && am.vin == 30 && am.vsrc == 1);
        ev(AM_EV_PAD, 8, 0);
        am.kb = kb0;
        /* the GLOBAL rows: KEY ROOT / SCALE / MODE / CURVE, the curve view (SEQ REC), kept when the page closes */
        nor_progs = 0;
        am_globe_tap();
        CHECK(am.page == AM_PG_GLOBAL);
        am.grow = 18; am_grow_fix();
        turn(0, 2, 100);                                /* ROOT C -> D */
        am.grow = 19; am_grow_fix();
        turn(3, 5, 100);                                /* SCALE CHROMATIC -> DORIAN */
        am.grow = 20; am_grow_fix();
        turn(7, -1, 100);                               /* MODE SNAP -> MUTE */
        CHECK(am.kb.root == 2 && am.kb.scale == AM_SC_DOR && am.kb.mode == AM_KBM_MUTE);
        {
            char l[20], v[20];
            am_grow_text(AM_GR_KSCALE << 2, l, v, sizeof v);
            CHECK(!strcmp(l, "KEY SCALE") && !strcmp(v, "DORIAN"));
            am_kb_label(&am.kb, l, sizeof l);
            CHECK(!strcmp(l, "D DOR MUTE"));
        }
        redraw();
        dump("global_keybed_rows");
        am.grow = 21; am_grow_fix();
        press(AM_B_SEQ_REC);
        CHECK(am.gcurve == 1);
        turn(1, 30, 100);                               /* K2: the 2nd point up: LINEAR -> CUSTOM */
        CHECK(am.kb.vc[0][0] == AM_VC_CUSTOM && am.kb.vc[0][3] == 73 && am.kb.vc[0][4] == 85);
        KEY(0, 43);
        CHECK(am.vout == 73);
        KEY(0, 0);
        redraw();
        dump("key_curve");
        turn(5, -10, 100);                              /* K6: FIXED 90 */
        CHECK(am.kb.vc[0][0] == AM_VC_FIXED && am.kb.vc[0][1] == 90);
        turn(4, 1, 100);                                /* K5: FIXED -> CUSTOM (its points kept) */
        CHECK(am.kb.vc[0][0] == AM_VC_CUSTOM && am.kb.vc[0][3] == 73);
        am_globe_tap();                                 /* GLOBE: the rows again */
        CHECK(am.gcurve == 0 && am.page == AM_PG_GLOBAL);
        am_globe_tap();
        CHECK(am.page == AM_PG_KNOBS);
        run_ms(3100);
        CHECK(nor_progs == 1 && am_st.cur.ver == AM_ST_VER && am_st.cur.kb.root == 2 && am_st.cur.kb.scale == AM_SC_DOR &&
              am_st.cur.kb.vc[0][3] == 73 && am_rec_valid(&am_st.cur));
        /* the screen: D DORIAN SNAP, the off-scale keys grey, D marked; a held key lit */
        am.kb.mode = AM_KBM_SNAP;
        KEY(2, 90); KEY(9, 90);
        redraw();
        dump("keybed_scale_strip");
        KEY(2, 0); KEY(9, 0);
        /* the editor: CTRL_GET bit 2 -> the keybed's 3 parts; KEYBED sets (all or nothing), echoed; overrides; KEYS_UP */
        am_vq_r = am_vq_w;
        HELPER(AM_VH_PING, 1, 0, 0);
        am_vq_r = am_vq_w;
        HELPER(AM_VH_CTRL_GET, 4, 0, 0);
        {
            int parts = 0, other = 0;
            for (int p = 0; p < 10; p++) {
                for (uint32_t k = 0; k < VQN(); k++) {
                    const uint8_t *r = VQ(k);
                    if (r[0] == AM_VH_KEYBED_UP) {
                        parts |= 1 << r[2];
                        if (r[2] == 0) CHECK(r[3] == 2 && r[4] == AM_SC_DOR && r[7] == 24 && r[11] == 73);
                        if (r[2] == 2) CHECK(r[3] == 19 && r[4] == 18);
                    } else if (r[0] != AM_VH_KEYS_UP && r[0] != AM_VH_CTRL_UP && r[0] != AM_VH_GLOBAL_UP && r[0] != AM_VH_VALUES_UP) other++;
                }
                am_vq_r = am_vq_w;
                fm1_ms += 5;
                am_pers_poll();
            }
            CHECK(parts == 15 && other == 0);
        }
        {
            uint8_t *q = am_vr[am_vr_w % AM_VR];
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_KEYBED; q[2] = 0;
            q[3] = 7; q[4] = AM_SC_MINP; q[5] = AM_KBM_MAP; q[6] = 2; q[7] = 24 + 5;
            {
                uint8_t vc[12] = {AM_VC_SOFT, 100, 1, 43, 85, 127, AM_VC_HARD, 100, 1, 43, 85, 127};
                memcpy(q + 8, vc, 12);
            }
            am_vr_w++;
            am_pers_poll();
            CHECK(am.kb.root == 7 && am.kb.scale == AM_SC_MINP && am.kb.mode == AM_KBM_MAP && am.kb.ch == 2 &&
                  am.kb.trans == 5 && am.kb.vc[0][0] == AM_VC_SOFT && am.kb.vc[1][0] == AM_VC_HARD);
            CHECK(VQN() >= 1 && VQ(0)[0] == AM_VH_KEYBED_UP && VQ(0)[2] == 0 && VQ(0)[3] == 7 && VQ(0)[7] == 29);
            am_vq_r = am_vq_w;
            q = am_vr[am_vr_w % AM_VR];                 /* a scale out of range: all refused, echoed as it is */
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_KEYBED; q[2] = 0; q[3] = 1; q[4] = 30; q[7] = 24;
            am_vr_w++;
            am_pers_poll();
            CHECK(am.kb.root == 7 && am.kb.scale == AM_SC_MINP && VQN() == 1 && VQ(0)[0] == AM_VH_KEYBED_UP && VQ(0)[3] == 7);
            am_vq_r = am_vq_w;
            q = am_vr[am_vr_w % AM_VR];                 /* overrides: key 20 CC 64 (127), key 21 type 9 (refused) */
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_KEYBED; q[2] = 2; q[3] = 20; q[4] = 2;
            q[5] = AM_KO_CC; q[6] = 64; q[7] = 1; q[8] = 9; q[9] = 1;
            am_vr_w++;
            am_pers_poll();
            CHECK(am.kb.ov[20][0] == AM_KO_CC && am.kb.ov[20][1] == 64 && am.kb.ov[21][0] == AM_KO_SCALE &&
                  VQN() == 1 && VQ(0)[0] == AM_VH_KEYBED_UP && VQ(0)[2] == 2 && VQ(0)[3] == 19 &&
                  VQ(0)[5 + 3] == AM_KO_CC && VQ(0)[5 + 6] == 0);
        }
        am_vq_r = am_vq_w;
        KEY(3, 64);                                     /* KEYS_UP: the key lit, the velocity in / out (SOFT) */
        run_ms(10);
        {
            int ku = 0;
            for (uint32_t k = 0; k < VQN(); k++)
                if (VQ(k)[0] == AM_VH_KEYS_UP) {
                    ku++;
                    CHECK(VQ(k)[2] == 0x08 && VQ(k)[7] == 64 && VQ(k)[8] == am_vc_eval(am.kb.vc[0], 64) && VQ(k)[8] > 64 &&
                          VQ(k)[9] == 0);
                }
            CHECK(ku == 1);
        }
        am_vq_r = am_vq_w;
        KEY(3, 0);
        run_ms(10);
        CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_KEYS_UP && VQ(0)[2] == 0);
        run_ms(1500);
        CHECK(am_st.cur.kb.root == 7 && am_st.cur.kb.ov[20][0] == AM_KO_CC && am_st.cur.kb.vc[1][0] == AM_VC_HARD);
        boot();                                         /* kept */
        CHECK(am.kb.root == 7 && am.kb.scale == AM_SC_MINP && am.kb.trans == 5 && am.kb.ov[20][1] == 64);
        {   /* a version 8 record: migrated, the keybed at its defaults (the rest kept) */
            am_rec_t r = am_st.cur;
            memset(nor, 0xFF, sizeof nor);
            r.ver = 8;
            memset(&r.kb, 0, sizeof r.kb);
            r.seq = 70;
            r.knob_cc[0][0] = 33;
            r.crc = am_crc32(&r, AM_ST_REC - 4u);
            CHECK(!am_rec_valid(&r) && am_rec_v45_valid(&r, 8u));
            memcpy(nor, &r, sizeof r);
            boot();
            CHECK(am_st.slot == -1 && am_st.cur.ver == AM_ST_VER && am.kcc[0][0] == 33 && am.kb.scale == AM_SC_CHROM &&
                  am.kb.vc[0][5] == 127 && am.kb.vc[1][1] == 100 && am_kb_ok(&am.kb));
            r.ver = 9; r.crc = am_crc32(&r, AM_ST_REC - 4u);
            CHECK(!am_rec_valid(&r));                   /* (v9: a zeroed keybed's curve points are not valid) */
        }
        run_ms(3000);                                   /* (the link gone) */
        am.kb = kb0;
        am_vq_r = am_vq_w;
        am_vr_r = am_vr_w;
        am_hq_r = am_hq_w;
#undef KEY
#undef NOTE_IS
    }

    /* 30. DAW feedback (stage 2l): pad LEDs from the DAW, knob / fader values, our own echo ignored, the FEEDBACK row,
     * GLOBAL [8], VALUES_UP, saved */
    {
        int ch, d1, d2;
        uint8_t in[3];
#define RX(a, b, c) do { in[0] = (uint8_t)(a); in[1] = (uint8_t)(b); in[2] = (uint8_t)(c); am_pers_rx_short(in); } while (0)
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        CHECK(am.fbmode == AM_FBM_ON && am_st.cur.fbmode == AM_FBM_ON);
        fm1_ms += 1000;                                 /* (no echo window left) */
        /* pads: note on ch 10, 36.. the bottom row (pads 8..), 44.. the top */
        uint32_t fb0 = am.fb_in;
        RX(0x99, 44, 127);                              /* pad 1 (top left): bright, its colour */
        RX(0x99, 49, 20);                               /* pad 6: dim (a sixth) */
        RX(0x99, 36, 100);                              /* pad 9 (bottom left): bright */
        RX(0x89, 36, 0);                                /* ... then off: note off */
        RX(0xB9, 45, 64);                               /* pad 2 by a CC on ch 10, 64: bright */
        RX(0x99, 46, 0);                                /* pad 3: note on velocity 0 = off */
        redraw();
        CHECK(am.fb_in == fb0 + 6);
        CHECK(padled_rgb[0] == 0xFF2828u);
        CHECK(padled_rgb[5] == ((0x00u / 6u) << 16 | (0xFFu / 6u) << 8 | (0x8Cu / 6u)));
        CHECK(padled_rgb[8] == 0 && padled_rgb[2] == 0 && padled_rgb[1] != 0x0E0300u && padled_rgb[1] != 0);
        CHECK(padled_rgb[3] == 0x0E0300u);             /* (not set by the DAW: idle dim as before) */
        RX(0x99, 52, 127); RX(0x99, 35, 127); RX(0x98, 44, 0);   /* out of the pads / another channel: nothing */
        CHECK(am.fb_in == fb0 + 6 && padled_rgb[0] == 0xFF2828u);
        /* a pad held: bright orange over the DAW's; released: the DAW's again */
        ev(AM_EV_PAD, 0, 90);
        redraw();
        CHECK(padled_rgb[0] == 0xFF3C00u);
        ev(AM_EV_PAD, 0, 0);
        uint32_t ec = am.fb_echo;
        RX(0x99, 44, 90);                               /* our note coming back (thru): not feedback */
        RX(0x89, 44, 0);
        RX(0x99, 44, 0);
        CHECK(am.fb_echo == ec + 3 && am.pad_fb[0] == 128);
        fm1_ms += 300;                                  /* the window gone: the same bytes are the DAW's */
        RX(0x99, 44, 0);
        redraw();
        CHECK(am.pad_fb[0] == 1 && padled_rgb[0] == 0);
        /* PALETTE: the value's colour by eighths */
        am.fbmode = AM_FBM_PALETTE;
        RX(0x99, 44, 8); RX(0x99, 45, 127); RX(0x99, 46, 5);
        redraw();
        CHECK(padled_rgb[0] == 0xFF0000u && padled_rgb[1] == 0xFFFFFFu && padled_rgb[2] == 0x282828u);
        /* OFF: ignored, the pads as before */
        am.fbmode = AM_FBM_OFF;
        fb0 = am.fb_in;
        RX(0x99, 47, 127);
        redraw();
        CHECK(am.fb_in == fb0 && am.pad_fb[3] == 0 && padled_rgb[0] == 0x0E0300u);
        am.fbmode = AM_FBM_ON;
        /* knobs: an ABSOLUTE knob's CC on ch 1 sets its value in every bank; the next turn goes on from there */
        am.kbank = 0;
        am.kmode[0][2] = AM_KM_ABS; am.kcc[0][2] = 74; am.kfix[0][2] = 1;
        am.kmode[2][5] = AM_KM_ABS; am.kcc[2][5] = 74;
        am.kmode[1][0] = AM_KM_REL; am.kcc[1][0] = 74; am.cc[1][0] = 9;
        RX(0xB0, 74, 100);
        CHECK(am.cc[0][2] == 100 && am.cc[2][5] == 100 && am.cc[1][0] == 9);   /* (RELATIVE: none) */
        nsent = 0;
        fm1_ms += 300;
        ev(AM_EV_ENC, 2, 1);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 74 && d2 == 101);
        fm1_ms += 300;
        RX(0xB0, 74, 101);                              /* our own CC back (in the window): no change */
        CHECK(am.cc[0][2] == 101);
        fm1_ms += 300;
        RX(0xB1, 74, 5);                                /* channel 2: not the knobs' */
        CHECK(am.cc[0][2] == 101);
        /* faders: the DAW's value, soft takeover from there (the shown bank); other banks keep it */
        am.fbank = 0;
        am.fcc[0][1] = 11; am.fcc[3][1] = 11;
        ev(AM_EV_FADER, 1, 30);
        fm1_ms += 300;
        RX(0xB0, 11, 100);
        CHECK(am.fv[0][1] == 100 && am.fv[3][1] == 100 && !((am.fpick >> 1) & 1u));
        nsent = 0;
        fm1_ms += 300; ev(AM_EV_FADER, 1, 60);
        fm1_ms += 300; ev(AM_EV_FADER, 1, 90);
        CHECK(nsent == 0 && am.fv[0][1] == 100);       /* (not reached: nothing sent) */
        fm1_ms += 300; ev(AM_EV_FADER, 1, 104);         /* crossed: picked up */
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 11 && d2 == 104 && ((am.fpick >> 1) & 1u));
        fm1_ms += 300;
        RX(0xB0, 11, 103);                              /* the DAW where the fader stands (±1): still picked up */
        CHECK(((am.fpick >> 1) & 1u) && am.fv[0][1] == 103);
        /* the GLOBAL row: DAW FEEDBACK, ON / PALETTE / OFF */
        {
            uint8_t r[AM_GROWS_MAX];
            char l[24], v[24];
            CHECK(am_grows(r) == 39 && r[23] == (AM_GR_FEEDBACK << 2));
            am_grow_text(r[23], l, v, sizeof l);
            CHECK(strcmp(l, "DAW FEEDBACK") == 0 && strcmp(v, "ON") == 0);
            am_page_to(AM_PG_GLOBAL);
            for (int i = 0; i < 23; i++) press(AM_B_RIGHT);
            CHECK(am.grow == 23);
            ev(AM_EV_ENC, 0, 1);
            CHECK(am.fbmode == AM_FBM_PALETTE);
            redraw();
            dump("global_feedback_row");
            ev(AM_EV_ENC, 0, 1);
            CHECK(am.fbmode == AM_FBM_OFF);
            ev(AM_EV_ENC, 0, 1);
            CHECK(am.fbmode == AM_FBM_ON);
            ev(AM_EV_ENC, 0, -1);
            CHECK(am.fbmode == AM_FBM_OFF);
            ev(AM_EV_ENC, 0, 1);
            am_page_to(AM_PG_KNOBS);
        }
        /* the editor: GLOBAL [8], GLOBAL_UP [8], VALUES_UP (CTRL_GET bit 0, then on a change) */
        am_vq_r = am_vq_w;
        HELPER(AM_VH_PING, 1, 0, 0);
        am_vq_r = am_vq_w;
        HELPER(AM_VH_CTRL_GET, 3, 0, 0);
        {
            int vals = 0, glob = 0;
            for (int p = 0; p < 30; p++) {
                for (uint32_t k = 0; k < VQN(); k++) {
                    const uint8_t *r = VQ(k);
                    if (r[0] == AM_VH_VALUES_UP) {
                        vals++;
                        CHECK(r[2 + 2] == 101 && r[2 + 32 + 1] == 103 && r[2 + 32 + 13] == 103);   /* (bank 4 F2: the same CC, set too) */
                    } else if (r[0] == AM_VH_GLOBAL_UP) {
                        glob++;
                        CHECK(r[8] == AM_FBM_ON);
                    }
                }
                am_vq_r = am_vq_w;
                fm1_ms += 5;
                am_pers_poll();
            }
            CHECK(vals >= 1 && glob >= 1);
            fm1_ms += 300;
            RX(0xB0, 74, 33);                           /* the DAW moves a knob: VALUES_UP again */
            vals = 0;
            for (int p = 0; p < 10; p++) {
                for (uint32_t k = 0; k < VQN(); k++)
                    if (VQ(k)[0] == AM_VH_VALUES_UP && VQ(k)[2 + 2] == 33) vals++;
                am_vq_r = am_vq_w;
                fm1_ms += 5;
                am_pers_poll();
            }
            CHECK(vals == 1);
        }
        {
            uint8_t *q = am_vr[am_vr_w % AM_VR];
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_GLOBAL; q[2] = amm.curve; q[3] = amm.rel10; q[4] = amm.scroll; q[5] = amm.invy;
            q[6] = amm.pmode_def; q[7] = amm.fmode_def; q[8] = AM_FBM_PALETTE;
            am_vr_w++;
            am_pers_poll();
            CHECK(am.fbmode == AM_FBM_PALETTE);
            q = am_vr[am_vr_w % AM_VR];
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_GLOBAL; q[2] = amm.curve; q[3] = amm.rel10; q[4] = amm.scroll; q[5] = amm.invy;
            q[8] = 3;                                   /* not a mode: all refused */
            am_vr_w++;
            am_pers_poll();
            CHECK(am.fbmode == AM_FBM_PALETTE);
        }
        /* saved, kept at boot; FEEDBACK only in MIDI CTRL */
        run_ms(3000);
        CHECK(am_st.cur.fbmode == AM_FBM_PALETTE);
        boot();
        CHECK(am.fbmode == AM_FBM_PALETTE);
        am.fbmode = AM_FBM_ON;
        am_pers_set(AM_P_REMOTE);
        fb0 = am.fb_in;
        RX(0x99, 44, 127);
        CHECK(am.fb_in == fb0);
        am_pers_set(AM_P_DUMB);
        run_ms(3000);
        am_vq_r = am_vq_w;
        am_vr_r = am_vr_w;
        am_hq_r = am_hq_w;
#undef RX
    }

    /* 31. the 3 USB ports (stage 2m): what goes out on which cable, the feedback taken per cable, PAD PORT, the Mackie
     * cable's SysEx ring, the port names */
    {
        uint8_t in[3];
#define CBL(i) ((sent[i] >> 4) & 15u)
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        am.oct = 0;
        fm1_ms += 1000;
        legacy_ports = 0;
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        {                                               /* (the defaults: every source on both ports, the pads ch 10) */
            am_rec_t d;
            am_rec_defaults(&d);
            CHECK(d.sport[AM_SRC_KEYS] == AM_PT_BOTH && d.sport[AM_SRC_PADS] == AM_PT_BOTH &&
                  d.sport[AM_SRC_KNOBS] == AM_PT_BOTH && d.sport[7] == 0 && d.sch[AM_SCH_PADS] == 9 && d.sch[0] == 0);
        }
        for (int i = 0; i < AM_SRC_N; i++) am.sport[i] = AM_PT_BOTH;
        /* (stage 2q) out: every source on both ports by default, ARBI MIDI first; never on the Mackie cable */
        nsent = 0;
        ev(AM_EV_KEY, 12, 100);
        CHECK(nsent == 2 && CBL(0) == AM_CBL_MIDI && CBL(1) == AM_CBL_KEYS && ((sent[0] >> 8) & 0xF0u) == 0x90u &&
              sent[0] >> 8 == sent[1] >> 8);
        ev(AM_EV_KEY, 12, 0);
        CHECK(nsent == 4 && CBL(2) == AM_CBL_MIDI && CBL(3) == AM_CBL_KEYS && ((sent[2] >> 8) & 0xF0u) == 0x80u);
        nsent = 0;
        ev(AM_EV_BEND, 0, 1000);
        ev(AM_EV_MODW, 0, 40);
        ev(AM_EV_PEDAL, 0, 1);
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(nsent == 8 && CBL(0) == AM_CBL_MIDI && CBL(1) == AM_CBL_KEYS && CBL(6) == AM_CBL_MIDI && CBL(7) == AM_CBL_KEYS);
        nsent = 0;
        fm1_ms += 300;
        ev(AM_EV_ENC, 1, 1);
        ev(AM_EV_FADER, 2, 40);
        fm1_ms += 300;
        ev(AM_EV_FADER, 2, 90);
        ev(AM_EV_PAD, 3, 100);
        ev(AM_EV_PAD, 3, 0);
        {
            int m = 0, k = 0, x = 0;
            for (uint32_t i = 0; i < nsent; i++) { m += CBL(i) == AM_CBL_MIDI; k += CBL(i) == AM_CBL_KEYS; x += CBL(i) > 1u; }
            CHECK(nsent >= 6 && m == k && x == 0);
        }
        /* one port per source: keys on ARBI KEYS only, knobs on ARBI MIDI only; channels per source */
        am.sport[AM_SRC_KEYS] = AM_PT_KEYS;
        am.sport[AM_SRC_KNOBS] = AM_PT_MIDI;
        am.kch[am.kbank][1] = 4;
        am.sch[AM_SCH_BEND] = 2;
        nsent = 0;
        ev(AM_EV_KEY, 12, 100);
        ev(AM_EV_KEY, 12, 0);
        fm1_ms += 300;
        ev(AM_EV_ENC, 1, 1);
        ev(AM_EV_BEND, 0, 500);
        CHECK(nsent == 5 && CBL(0) == AM_CBL_KEYS && CBL(1) == AM_CBL_KEYS && CBL(2) == AM_CBL_MIDI &&
              ((sent[2] >> 8) & 0xFFu) == 0xB4u && ((sent[3] >> 8) & 0xFFu) == 0xE2u && CBL(4) == AM_CBL_KEYS);
        /* a per-key CC (override) on the keys' port */
        am.kb.ov[5][0] = AM_KO_CC; am.kb.ov[5][1] = 20; am.kb.ov[5][2] = 1;
        nsent = 0;
        ev(AM_EV_KEY, 5, 90);
        ev(AM_EV_KEY, 5, 0);
        CHECK(nsent == 2 && CBL(0) == AM_CBL_KEYS && CBL(1) == AM_CBL_KEYS && ((sent[0] >> 8) & 0xF0u) == 0xB0u);
        am.kb.ov[5][0] = AM_KO_SCALE; am.kb.ov[5][1] = 0; am.kb.ov[5][2] = 0;
        /* the GLOBAL rows: a port per source, a channel per source; a pad held ends on the port it started on */
        {
            uint8_t r[AM_GROWS_MAX];
            char l[24], v[24];
            CHECK(am_grows(r) == 39 && r[24] == (AM_GR_PORTA << 2) && r[27] == (AM_GR_PORTA << 2 | 3) &&
                  r[30] == (AM_GR_PORTB << 2 | 2) && r[31] == (AM_GR_KCH << 2) && r[35] == (AM_GR_CHN << 2 | 3));
            am_grow_text(r[30], l, v, sizeof l);
            CHECK(strcmp(l, "PADS PORT") == 0 && strcmp(v, "BOTH") == 0);
            am_grow_text(r[35], l, v, sizeof l);
            CHECK(strcmp(l, "PADS CH") == 0 && strcmp(v, "10") == 0);
            ev(AM_EV_PAD, 0, 80);
            am_page_to(AM_PG_GLOBAL);
            for (int i = 0; i < 30; i++) press(AM_B_RIGHT);
            CHECK(am.grow == 30);
            nsent = 0;
            ev(AM_EV_ENC, 0, -1);                       /* BOTH -> ARBI KEYS */
            CHECK(am.sport[AM_SRC_PADS] == AM_PT_KEYS && nsent == 2 && CBL(0) == AM_CBL_MIDI && CBL(1) == AM_CBL_KEYS &&
                  ((sent[0] >> 8) & 0xF0u) == 0x80u);
            am_grow_text(r[30], l, v, sizeof l);
            CHECK(strcmp(v, "ARBI KEYS") == 0);
            redraw();
            dump("global_padport_row");
            for (int i = 0; i < 5; i++) press(AM_B_RIGHT);
            CHECK(am.grow == 35);
            ev(AM_EV_ENC, 0, 1);                        /* PADS CH 10 -> 11 */
            CHECK(am.sch[AM_SCH_PADS] == 10);
            redraw();
            dump("global_channel_rows");
            ev(AM_EV_ENC, 0, -1);
            am_page_to(AM_PG_KNOBS);
            nsent = 0;
            ev(AM_EV_PAD, 1, 80);
            ev(AM_EV_PAD, 1, 0);
            CHECK(nsent == 2 && CBL(0) == AM_CBL_KEYS && CBL(1) == AM_CBL_KEYS && ((sent[0] >> 8) & 0xFFu) == 0x99u);
        }
        /* in: from either port (the pads: on their channel); knobs / faders: their CC on their channel; the Mackie
         * cable not in MIDI CTRL */
        fm1_ms += 1000;
        uint32_t fb0 = am.fb_in;
        in[0] = 0x99; in[1] = 44; in[2] = 127;
        am_pers_rx_cable(in, AM_CBL_MIDI);
        CHECK(am.fb_in == fb0 && am.pad_fb[0] == 0);    /* (the pads on ARBI KEYS now) */
        am_pers_rx_cable(in, AM_CBL_KEYS);
        CHECK(am.fb_in == fb0 + 1 && am.pad_fb[0] == 128);
        am.kmode[0][3] = AM_KM_ABS; am.kcc[0][3] = 77; am.cc[0][3] = 5; am.kch[0][3] = 0;
        in[0] = 0xB0; in[1] = 77; in[2] = 60;
        am_pers_rx_cable(in, AM_CBL_MACKIE);
        CHECK(am.cc[0][3] == 5);
        in[0] = 0xB1;
        am_pers_rx_cable(in, AM_CBL_MIDI);              /* (another channel: not this knob's) */
        CHECK(am.cc[0][3] == 5);
        in[0] = 0xB0;
        am_pers_rx_cable(in, AM_CBL_KEYS);
        CHECK(am.cc[0][3] == 60);
        in[2] = 61;
        am_pers_rx_cable(in, AM_CBL_MIDI);
        CHECK(am.cc[0][3] == 61);
        /* saved */
        run_ms(3000);
        CHECK(am_st.cur.sport[AM_SRC_PADS] == AM_PT_KEYS && am_st.cur.padport == 1 && am_st.cur.knob_ch[am.kbank][1] == 4 &&
              am_st.cur.sch[AM_SCH_BEND] == 2 && am_rec_valid(&am_st.cur));
        boot();
        CHECK(am.sport[AM_SRC_PADS] == AM_PT_KEYS && am.sport[AM_SRC_KEYS] == AM_PT_KEYS && am.kch[am.kbank][1] == 4 &&
              am.sch[AM_SCH_BEND] == 2);
        /* a v10 record: every source BOTH, channel 1, the pads 10 (ARBI KEYS kept where PAD PORT had it) */
        {
            am_rec_t r = am_st.cur;
            memset(nor, 0xFF, sizeof nor);
            r.ver = 10;
            memset(r.sport, 0, sizeof r.sport);
            memset(r.sch, 0, sizeof r.sch);
            memset(r.knob_ch, 0, sizeof r.knob_ch);
            r.padport = 1;
            r.seq = 90;
            r.crc = am_crc32(&r, AM_ST_REC - 4u);
            CHECK(am_rec_v45_valid(&r, 10u) && !am_rec_valid(&r));
            memcpy(nor, &r, sizeof r);
            boot();
            CHECK(am_st.cur.ver == AM_ST_VER && am.sport[AM_SRC_KEYS] == AM_PT_BOTH && am.sport[AM_SRC_PADS] == AM_PT_KEYS &&
                  am.sch[AM_SCH_PADS] == 9 && am.kch[0][0] == 0 && am_st.slot == -1);   /* (the crc: at the next save) */
            r.ver = 11; r.sport[2] = 3; r.crc = am_crc32(&r, AM_ST_REC - 4u);
            CHECK(!am_rec_valid(&r));
        }
        memset(am.kch, 0, sizeof am.kch);
        memset(am.sch, 0, sizeof am.sch);
        am.sch[AM_SCH_PADS] = 9;
        am.sport[AM_SRC_KEYS] = am.sport[AM_SRC_BEND] = am.sport[AM_SRC_MODW] = am.sport[AM_SRC_PEDAL] = AM_PT_KEYS;
        am.sport[AM_SRC_KNOBS] = am.sport[AM_SRC_FADERS] = am.sport[AM_SRC_PADS] = AM_PT_MIDI;
        legacy_ports = 1;
        /* the Mackie cable's SysEx ring (am_usbmidi.h): frames between F0 and F7, realtime ignored, broken / too long /
         * full dropped */
        {
            static const uint8_t LCD[] = {0xF0, 0x00, 0x00, 0x66, 0x14, 0x12, 0x00, 'T', 0xF8, 'R', 'K', 0xF7};
            am_mksx_r = am_mksx_w;
            for (unsigned i = 0; i < sizeof LCD; i++) am_mk_sx_byte(LCD[i]);
            CHECK(am_mksx_w - am_mksx_r == 1);
            uint32_t k = am_mksx_r % AM_MKSX_N;
            CHECK(am_mksx_len[k] == 9 && am_mksx[k][3] == 0x14 && am_mksx[k][4] == 0x12 && am_mksx[k][6] == 'T' &&
                  am_mksx[k][7] == 'R');
            am_mksx_r++;
            am_mk_sx_byte(0xF0); am_mk_sx_byte(0x00); am_mk_sx_byte(0x90); am_mk_sx_byte(0xF7);   /* broken */
            CHECK(am_mksx_w == am_mksx_r);
            am_mk_sx_byte(0xF0);
            for (int i = 0; i < 200; i++) am_mk_sx_byte(0x20);
            am_mk_sx_byte(0xF7);
            CHECK(am_mksx_w == am_mksx_r);                 /* (too long) */
            uint32_t d0 = am_mksx_drop;
            for (unsigned f = 0; f < AM_MKSX_N + 2u; f++) {
                am_mk_sx_byte(0xF0); am_mk_sx_byte(0x01); am_mk_sx_byte(0xF7);
            }
            CHECK(am_mksx_w - am_mksx_r == AM_MKSX_N && am_mksx_drop == d0 + 2u);
            am_mksx_r = am_mksx_w;
        }
        /* the port names */
        CHECK(AM_STR4[0] == sizeof AM_STR4 && AM_STR4[1] == 3 && AM_STR4[2 + 2 * 5] == 'M' && AM_STR4[2 + 2 * 8] == 'I');
        CHECK(AM_STR5[0] == sizeof AM_STR5 && AM_STR5[2 + 2 * 5] == 'K' && AM_STR5[2 + 2 * 8] == 'S');
        CHECK(AM_STR6[0] == sizeof AM_STR6 && AM_STR6[2 + 2 * 5] == 'M' && AM_STR6[2 + 2 * 10] == 'E');
        am_vq_r = am_vq_w;
        am_vr_r = am_vr_w;
        am_hq_r = am_hq_w;
#undef CBL
    }

    /* 32. DAW MODE (stages 2m / 2n): Mackie Control / HUI on ARBI MACKIE, byte for byte as SFX MIDI Bridge
     * (docs/arbi-midi/smb-handshake-feedback.md): the handshake, Arbi's layout (3 pages, transport, F1-F4), the
     * feedback in, HUI, the screens */
    {
#define CBL(i) ((sent[i] >> 4) & 15u)
#define S(...) do { static const uint8_t W_[] = {__VA_ARGS__}; CHECK(mk_is(i0, W_, sizeof W_)); } while (0)
#define T(n) 0x90, (n), 0x7F, 0x90, (n), 0x00
#define HSW(z, pt) 0xB0, 0x0F, (z), 0xB0, 0x2F, 0x40 | (pt), 0xB0, 0x0F, (z), 0xB0, 0x2F, (pt)
        uint32_t i0;
        boot();
        am_mk.proto = AM_MK_MCU;
        fm1_ms += 1000;
        nsent = 0;
        am_pers_set(AM_P_MCU);
        CHECK(am_mk.active && !am_mk_online() && nsent == 0 && am.mkpage == 0);
        /* the proactive Host Connection Query on ids 10 11 14 15, 100 ms on (Logic re-handshakes) */
        i0 = nsent;
        run_ms(100);
        S(0xF0, 0x00, 0x00, 0x66, 0x10, 0x01, 'A', 'R', 'B', 'I', 'S', 'M', 'K', 0, 0, 0, 0, 0xF7,
          0xF0, 0x00, 0x00, 0x66, 0x11, 0x01, 'A', 'R', 'B', 'I', 'S', 'M', 'K', 0, 0, 0, 0, 0xF7,
          0xF0, 0x00, 0x00, 0x66, 0x14, 0x01, 'A', 'R', 'B', 'I', 'S', 'M', 'K', 0, 0, 0, 0, 0xF7,
          0xF0, 0x00, 0x00, 0x66, 0x15, 0x01, 'A', 'R', 'B', 'I', 'S', 'M', 'K', 0, 0, 0, 0, 0xF7);
        {
            int bad = 0;
            for (uint32_t i = 0; i < nsent; i++) bad += CBL(i) != AM_CBL_MACKIE;
            CHECK(bad == 0 && (sent[0] & 15u) == 4u && (sent[5] & 15u) == 7u);   /* (CIN 4 .. 4, 7 at F7 + 2) */
        }
        /* Device Query -> Query (once per id per 500 ms); id 05 (HUI) not answered */
        {
            static const uint8_t DQ[] = {0x00, 0x00, 0x66, 0x14, 0x00}, DQ5[] = {0x00, 0x00, 0x66, 0x05, 0x00};
            i0 = nsent;
            mk_sx(DQ, sizeof DQ);
            S(0xF0, 0x00, 0x00, 0x66, 0x14, 0x01, 'A', 'R', 'B', 'I', 'S', 'M', 'K', 0, 0, 0, 0, 0xF7);
            i0 = nsent;
            fm1_ms += 200;
            mk_sx(DQ, sizeof DQ);
            mk_sx(DQ5, sizeof DQ5);
            CHECK(nsent == i0);
            fm1_ms += 300;
            mk_sx(DQ, sizeof DQ);
            S(0xF0, 0x00, 0x00, 0x66, 0x14, 0x01, 'A', 'R', 'B', 'I', 'S', 'M', 'K', 0, 0, 0, 0, 0xF7);
        }
        /* the host's response to the zero challenge, Host Connection Reply -> Confirm + Go Online */
        {
            uint8_t c[4] = {0, 0, 0, 0}, r[4];
            am_mk_response(c, r);
            CHECK(r[0] == 0x0A && r[1] == 0x00 && r[2] == 0x00 && r[3] == 0x70);
            static const uint8_t HR[] = {0x00, 0x00, 0x66, 0x14, 0x02, 'A', 'R', 'B', 'I', 'S', 'M', 'K', 0x0A, 0x00, 0x00, 0x70};
            i0 = nsent;
            mk_sx(HR, sizeof HR);
            S(0xF0, 0x00, 0x00, 0x66, 0x14, 0x03, 'A', 'R', 'B', 'I', 'S', 'M', 'K', 0xF7,
              0xF0, 0x00, 0x00, 0x66, 0x14, 0x0F, 0xF7);
            CHECK(am.mkpage == 0 && am_mk.confirmed && am_mk.id == 0x14 && am_mk_online());
        }
        /* the buttons (every page): OCT- / + BANK, SEQ REC RECORD, PARA REWIND, FX FAST FWD, PATCH RETURN TO ZERO
         * (MCU: OPTION held + REWIND), the extras: SEQ STOP, SCALE CYCLE, CHORD MARKER, BT UNDO, ARP SAVE, NOTE
         * REPEAT CLICK; FADER BANK / KNOB BANK: the pages, nothing sent */
        i0 = nsent;
        press(AM_B_OCT_DN);
        press(AM_B_OCT_UP);
        press(AM_B_SEQ_REC);
        press(AM_B_PARA);
        press(AM_B_FX);
        press(AM_B_PATCH);
        press(AM_B_SEQ);
        press(AM_B_SCALE);
        press(AM_B_CHORD);
        press(AM_B_BT);
        press(AM_B_ARP);
        press(AM_B_NOTE_REPEAT);
        press(AM_B_FADER_BANK);
        CHECK(am.mkpage == AM_MKP_TRK_B);
        press(AM_B_KNOB_BANK);
        CHECK(am.mkpage == AM_MKP_TRK_A);
        press(AM_B_KNOB_BANK);                          /* (round to the last) */
        CHECK(am.mkpage == AM_MKP_VU);
        press(AM_B_FADER_BANK);
        CHECK(am.mkpage == AM_MKP_TRK_A);
        S(T(46), T(47), T(95), T(91), T(92), T(86),     /* (PATCH: CYCLE, was RTZ = OPTION + REWIND) */
          T(93), T(86), T(84), T(81), T(80), T(89));
        /* SEQ PLAY: PLAY, or STOP while the DAW's PLAY LED is lit */
        i0 = nsent;
        press(AM_B_SEQ_PLAY);
        mk_in(0x90, 94, 0x7F);
        press(AM_B_SEQ_PLAY);
        S(T(94), T(93));
        mk_in(0x90, 94, 0x00);
        /* < >: the previous / next track selected (SMB sendSelectPrevious / NextTrack): none lit -> strip 1; the
         * neighbour's SELECT; at the edge CHANNEL < / > then the edge strip */
        i0 = nsent;
        press(AM_B_LEFT);
        S(T(0x18));
        mk_in(0x90, 0x1B, 0x7F);                        /* strip 4 selected */
        CHECK(am_mk_selected() == 3);
        i0 = nsent;
        press(AM_B_RIGHT);
        S(T(0x1C));
        mk_in(0x90, 0x1B, 0x00);
        mk_in(0x90, 0x1F, 0x7F);                        /* strip 8 */
        i0 = nsent;
        press(AM_B_RIGHT);
        S(T(49), T(0x1F));
        mk_in(0x90, 0x1F, 0x00);
        mk_in(0x90, 0x18, 0x7F);                        /* strip 1 */
        i0 = nsent;
        press(AM_B_LEFT);
        S(T(48), T(0x18));
        /* GROUP A / B: K1-K4 are track faders (relative from the DAW's value; touch at the first detent,
         * released 300 ms after the last) */
        i0 = nsent;
        ev(AM_EV_ENC, 2, 1);
        S(0x90, 0x6A, 0x7F, 0xE2, 0x01, 0x01);
        i0 = nsent;
        run_ms(290);
        CHECK(nsent == i0);
        run_ms(15);
        S(0x80, 0x6A, 0x00);
        mk_in(0xE5, 0x00, 0x40);                        /* the DAW: strip 6 at 8192 */
        fm1_ms += 200;
        i0 = nsent;
        {
            char t[16];
            am_pers_title(t, sizeof t);
            CHECK(!strcmp(t, "GROUP A"));
            press(AM_B_FADER_BANK);                     /* GROUP B: K2 = strip 6 */
            am_pers_title(t, sizeof t);
            CHECK(!strcmp(t, "GROUP B"));
        }
        ev(AM_EV_ENC, 1, -1);
        S(0x90, 0x6D, 0x7F, 0xE5, 0x7F, 0x3E);
        run_ms(320);
        i0 = nsent;                                     /* K5-K8: the group's V-Pots (pan) */
        ev(AM_EV_ENC, 4, 2);
        ev(AM_EV_ENC, 7, -1);
        S(0xB0, 0x14, 0x02, 0xB0, 0x17, 0x41);
        /* the pads, at once: 1-4 MUTE, 5-8 REC ARM, 9-12 SOLO, 13-16 SELECT */
        i0 = nsent;
        for (int p = 1; p < 16; p += 4) { ev(AM_EV_PAD, p, 100); ev(AM_EV_PAD, p, 0); }
        S(T(0x15), T(0x05), T(0x0D), T(0x1D));
        press(AM_B_KNOB_BANK);                          /* GROUP A */
        i0 = nsent;
        ev(AM_EV_ENC, 4, 1);
        for (int p = 1; p < 16; p += 4) { ev(AM_EV_PAD, p, 100); ev(AM_EV_PAD, p, 0); }
        S(0xB0, 0x10, 0x01, T(0x11), T(0x01), T(0x09), T(0x19));
        /* a pad held over a page change: let go on the strip it pressed */
        i0 = nsent;
        ev(AM_EV_PAD, 0, 100);
        press(AM_B_FADER_BANK);
        ev(AM_EV_PAD, 0, 0);
        S(T(0x10));
        press(AM_B_KNOB_BANK);
        /* F1-F4: the group's faders, soft takeover: nothing until the DAW's value is reached or passed */
        mk_in(0xE2, 0x00, 0x40);                        /* strip 3 at 64 (of 127) */
        memset(am.fphys, 0xFF, sizeof am.fphys);
        i0 = nsent;
        ev(AM_EV_FADER, 2, 10);
        ev(AM_EV_FADER, 2, 50);
        CHECK(nsent == i0 && am.fphys[2] == 50);
        ev(AM_EV_FADER, 2, 90);                         /* (a fast move past it: taken) */
        S(0x90, 0x6A, 0x7F, 0xE2, (90u * 16383u / 127u) & 0x7Fu, (90u * 16383u / 127u) >> 7);
        mk_in(0xE2, 0x00, 0x46);                        /* (the DAW's late echo while moving: still taken) */
        i0 = nsent;
        ev(AM_EV_FADER, 2, 100);
        S(0xE2, (100u * 16383u / 127u) & 0x7Fu, (100u * 16383u / 127u) >> 7);
        run_ms(260);
        i0 = nsent;
        ev(AM_EV_FADER, 2, 120);                        /* (let go and moved on from where it stands: taken) */
        CHECK(nsent > i0);
        run_ms(260);
        mk_in(0xE6, 0x00, 0x10);                        /* GROUP B, strip 7 at 16: the fader at 120 waits */
        press(AM_B_FADER_BANK);
        i0 = nsent;
        ev(AM_EV_FADER, 2, 110);
        CHECK(nsent == i0);
        ev(AM_EV_FADER, 2, 17);
        CHECK(nsent > i0 && am_mk.fader[6] == 17u * 16383u / 127u);
        run_ms(260);
        press(AM_B_KNOB_BANK);
        mk_in(0xE2, 0x00, 0x40);                        /* a knob's touch on the same strip: the fader still waits */
        ev(AM_EV_ENC, 2, 1);
        i0 = nsent;
        ev(AM_EV_FADER, 2, 20);
        CHECK(nsent == i0);
        run_ms(320);
        /* the pad LEDs: MUTE orange, SOLO yellow, from the DAW */
        mk_in(0x90, 0x10 + 3, 0x7F);
        mk_in(0x90, 0x08 + 5, 0x7F);
        run_ms(50);
        frame();
        CHECK(padled_rgb[3] == (255u << 16 | 110u << 8 | 0u) && padled_rgb[9] == ((255u / 12u) << 16 | (220u / 12u) << 8 | 0u));
        press(AM_B_FADER_BANK);                         /* (GROUP B: strip 6's SOLO on pad 10, strip 4's MUTE gone) */
        run_ms(50);
        frame();
        CHECK(padled_rgb[9] == (255u << 16 | 220u << 8 | 0u) && padled_rgb[3] == ((255u / 12u) << 16 | (110u / 12u) << 8 | 0u));
        press(AM_B_KNOB_BANK);
        run_ms(50);
        frame();
        CHECK(padled_rgb[1] == ((255u / 12u) << 16 | (110u / 12u) << 8 | 0u));
        /* page 3 V-POTS (FADER BANK): V-Pots, pads 1-8 V-POT SELECT (at once), ASSIGN TRACK SEND PAN EQ PLUG-IN INST FLIP
         * GLOBAL */
        press(AM_B_FADER_BANK);
        press(AM_B_FADER_BANK);
        CHECK(am.mkpage == AM_MKP_VPOTS);
        i0 = nsent;
        ev(AM_EV_ENC, 0, 3);
        ev(AM_EV_ENC, 7, -5);
        S(0xB0, 0x10, 0x03, 0xB0, 0x17, 0x45);
        i0 = nsent;
        ev(AM_EV_PAD, 2, 100);
        fm1_ms += 50;
        ev(AM_EV_PAD, 2, 0);
        ev(AM_EV_PAD, 3, 100);
        S(T(0x22), 0x90, 0x23, 0x7F);
        run_ms(410);
        ev(AM_EV_PAD, 3, 0);
        for (int p = 8; p < 16; p++) { ev(AM_EV_PAD, p, 90); ev(AM_EV_PAD, p, 0); }
        S(T(0x22), T(0x23), T(40), T(41), T(42), T(44), T(43), T(45), T(50), T(51));
        mk_in(0x90, 42, 0x7F);                          /* PAN lit: its pad (10) in its colour */
        run_ms(50);
        frame();
        CHECK(padled_rgb[10] == ((uint32_t)AM_PAD_RGB[10][0] << 16 | AM_PAD_RGB[10][1] << 8 | AM_PAD_RGB[10][2]));
        CHECK(padled_rgb[0] == (3u << 16 | 19u << 8 | 6u));
        /* page 4 NAVIGATION: K1 JOG (CC 3C), K2 ZOOM + < >, K3 ZOOM + up / down (ZOOM tapped on and back off when
         * it was off), K4 TRACK, K5 MARKER + < >, K6 NUDGE + < >, K7 BANK, K8 CHANNEL; pads ZOOM SCRUB MARKER CYCLE
         * CLICK DROP REPLACE SAVE, F1-F8 */
        press(AM_B_FADER_BANK);
        CHECK(am.mkpage == AM_MKP_NAV);
        fm1_ms += 300;
        i0 = nsent;
        ev(AM_EV_ENC, 0, 2);
        fm1_ms += 100;
        ev(AM_EV_ENC, 0, -1);
        S(0xB0, 0x3C, 0x02, 0xB0, 0x3C, 0x41);
        CHECK(am.mkjog == -1 && am.mkjog_ms);
        i0 = nsent;
        ev(AM_EV_ENC, 1, 2);
        S(T(100), T(99), T(99), T(100));
        mk_in(0x90, 100, 0x7F);                         /* ZOOM on: no tap */
        i0 = nsent;
        ev(AM_EV_ENC, 1, -1);
        ev(AM_EV_ENC, 2, -1);
        S(T(98), T(97));
        mk_in(0x90, 100, 0x00);
        i0 = nsent;
        ev(AM_EV_ENC, 3, 1);                            /* (strip 1 selected: strip 2) */
        ev(AM_EV_ENC, 4, 1);
        ev(AM_EV_ENC, 5, -1);
        ev(AM_EV_ENC, 6, -1);
        ev(AM_EV_ENC, 7, 1);
        S(T(0x19), T(84), T(99), T(84), T(85), T(98), T(85), T(46), T(49));
        i0 = nsent;
        for (int p = 0; p < 16; p++) { ev(AM_EV_PAD, p, 90); ev(AM_EV_PAD, p, 0); }
        S(T(100), T(101), T(84), T(86), T(89), T(87), T(88), T(80), T(54), T(55), T(56), T(57), T(58), T(59), T(60), T(61));
        press(AM_B_KNOB_BANK);
        CHECK(am.mkpage == AM_MKP_VPOTS);
        /* V-POTS, NAVIGATION: F1: the selected track's fader, picked up; none selected: nothing */
        mk_in(0x90, 0x18, 0x00);
        mk_in(0x90, 0x19, 0x7F);                        /* strip 2 selected */
        mk_in(0xE1, 0x00, 0x00);                        /* .. at 0 */
        i0 = nsent;
        ev(AM_EV_FADER, 0, 100);
        CHECK(nsent == i0);
        ev(AM_EV_FADER, 0, 2);
        S(0x90, 0x69, 0x7F, 0xE1, 0x02, 0x02);
        run_ms(300);
        mk_in(0x90, 0x19, 0x00);
        i0 = nsent;
        ev(AM_EV_FADER, 0, 40);
        CHECK(nsent == i0);
        /* F2: MASTER (fader 9: E8, touch 70) */
        i0 = nsent;
        ev(AM_EV_FADER, 1, 127);
        S(0x90, 0x70, 0x7F, 0xE8, 0x7F, 0x7F);
        run_ms(260);
        S(0x90, 0x70, 0x7F, 0xE8, 0x7F, 0x7F, 0x80, 0x70, 0x00);
        /* F3 / F4: the selected strip's V-Pot in SEND (slot 1 / 2: SEND tapped once / twice), the assign lit before
         * tapped back 500 ms on; the first reading only a reference */
        mk_in(0x90, 0x19, 0x7F);                        /* strip 2 selected, PAN lit */
        i0 = nsent;
        ev(AM_EV_FADER, 2, 60);
        CHECK(nsent == i0);
        ev(AM_EV_FADER, 2, 63);
        S(T(41), 0xB0, 0x11, 0x03);
        CHECK(am.mksend == 1);
        run_ms(510);
        S(T(41), 0xB0, 0x11, 0x03, T(42));
        CHECK(am.mksend == 0);
        i0 = nsent;
        ev(AM_EV_FADER, 3, 70);
        ev(AM_EV_FADER, 3, 68);
        S(T(41), T(41), 0xB0, 0x11, 0x42);
        run_ms(510);
        am.mkpage = AM_MKP_TRK_A;
        /* the keybed, wheels, pedal: MIDI on ARBI KEYS, nothing on ARBI MACKIE */
        nsent = 0;
        ev(AM_EV_KEY, 12, 100);
        ev(AM_EV_KEY, 12, 0);
        ev(AM_EV_BEND, 0, 500);
        ev(AM_EV_MODW, 0, 30);
        am.dped = AM_DP_OFF;                            /* (stage 2s: the DAW pedal OFF: CC 64) */
        ev(AM_EV_PEDAL, 0, 1);
        ev(AM_EV_PEDAL, 0, 0);
        am.dped = AM_DP_PLAYSTOP;
        {
            int bad = 0;
            for (uint32_t i = 0; i < nsent; i++) bad += CBL(i) != AM_CBL_KEYS;
            CHECK(nsent == 6 && bad == 0 && ((sent[0] >> 8) & 0xFFu) == 0x90u && ((sent[0] >> 16) & 127u) == 60u);
        }
        /* feedback: the button LEDs (PLAY, REC, blink: velocity 01), rings, meters (SMB's fall), overload */
        mk_in(0x90, 94, 0x7F);
        mk_in(0x90, 95, 0x01);
        run_ms(50);
        CHECK(fm1_led[AM_B_SEQ_PLAY] == 1 && fm1_led[AM_B_SEQ_REC] == 1 && fm1_led[AM_B_SEQ] == 0);
        CHECK(am_mk_blink_fn(AM_MKF_REC) && !am_mk_blink_fn(AM_MKF_PLAY));
        mk_in(0x80, 94, 0x40);
        mk_in(0x90, 95, 0x00);
        run_ms(50);
        CHECK(fm1_led[AM_B_SEQ_PLAY] == 0 && fm1_led[AM_B_SEQ_REC] == 0 && !am_mk_blink_fn(AM_MKF_REC));
        mk_in(0xB0, 0x30, 0x16);
        mk_in(0xB0, 0x31, 0x2B);
        mk_in(0xB0, 0x33, 0x44);
        CHECK(am_mk.ring[0] == 0x16 && am_mk.ring[1] == 0x2B && am_mk.ring[3] == 0x44);
        mk_in(0xD0, 0x2C, 0x00);
        CHECK(am_mk.vu[2] == 12 && am_mk_vu_shown(2) == 1000);
        run_ms(2000);                                   /* as sent until the next (Live: changes alone) */
        CHECK(am_mk_vu_shown(2) == 1000);
        run_ms(100);                                    /* none for 2 s: falling (cannot stick) */
        CHECK(am_mk_vu_shown(2) == 940);
        mk_in(0xD0, 0x24, 0x00);                        /* a lower level: at once, no fall */
        CHECK(am_mk_vu_shown(2) == 333);
        mk_in(0xD0, 0x0E, 0x00);
        CHECK(am_mk.over == 1);
        mk_in(0xD0, 0x0F, 0x00);
        CHECK(am_mk.over == 0);
        /* the LCD, the timecode, the assignment */
        {
            static const uint8_t L0[] = {0x00, 0x00, 0x66, 0x14, 0x12, 0x00, 'K', 'i', 'c', 'k', ' ', ' ', ' ', 'S', 'n',
                                         'a', 'r', 'e', ' ', ' ', 'B', 'a', 's', 's', ' ', ' ', ' ', 'V', 'o', 'x', 0x01,
                                         ' ', ' ', ' ', 'G', 't', 'r', ' ', ' ', ' ', ' ', 'K', 'e', 'y', 's', ' ', ' ',
                                         ' ', 'P', 'a', 'd', ' ', ' ', ' ', ' ', 'F', 'X', ' ', 'B', 'u', 's', ' '};
            static const uint8_t L1[] = {0x00, 0x00, 0x66, 0x14, 0x12, 56, ' ', '-', '6', '.', '0', ' ', ' ', ' ', 'P',
                                         '<', '2', '0', ' ', ' ', ' ', ' ', '0', '.', '0', ' ', ' ', '+', '3', '.', '5'};
            mk_sx(L0, sizeof L0);
            mk_sx(L1, sizeof L1);
            CHECK(memcmp(am_mk.lcd, "Kick   Snare  Bass   Vox ", 25) == 0 && memcmp(am_mk.lcd + 56, " -6.0  ", 7) == 0);
        }
        for (int i = 9; i >= 0; i--)
            mk_in(0xB0, (uint8_t)(0x40 + i), (uint8_t)((10 - i) % 10));
        {
            char t[24];
            am_mk_timecode(t);
            CHECK(strcmp(t, "1234:56:78:90") == 0);
            mk_in(0xB0, 0x47, 0x40 | 3);
            mk_in(0xB0, 0x44, 0x40 | 6);
            am_mk_timecode(t);
            CHECK(strcmp(t, "123:456:7890") == 0);
            mk_in(0xB0, 0x49, 0x3F);
            mk_in(0xB0, 0x48, 0x7F);
            am_mk_timecode(t);
            CHECK(strcmp(t, "3:456:7890") == 0);
            mk_in(0xB0, 0x4B, 0x10);
            mk_in(0xB0, 0x4A, 0x0E);
            CHECK(am_mk.asgn[1] == 'P' && am_mk.asgn[0] == 'N');
            /* bars / beats: "  5. 2. 3.000" (dots on 7, 5, 3): the ruler's position 4 bars + 1 beat + 2 16ths */
            static const uint8_t TC[10] = {0x00, 0x00, 0x00, 0x40 | 3, 0x00, 0x40 | 2, 0x00, 0x40 | 5, 0x20, 0x20};
            for (int i = 0; i < 10; i++) mk_in(0xB0, (uint8_t)(0x40 + i), TC[i]);
            mk_in(0x90, 0x72, 0x7F);                    /* BEATS */
            am_mk_timecode(t);
            int sm;
            CHECK(strcmp(t, "5:02:03:000") == 0 && am_mk_pos16(&sm) == (4 * 4 + 1) * 16 + 2 * 4 + 16 && !sm);
        }
        mk_in(0xD0, 0x2C, 0x00);
        mk_in(0xD0, 0x09, 0x00);
        mk_in(0xD0, 0x57, 0x00);
        mk_in(0xE1, 0x00, 0x60);
        mk_in(0xE4, 0x00, 0x30);
        mk_in(0x90, 0x10 + 3, 0x7F);
        mk_in(0x90, 0x08 + 5, 0x7F);
        mk_in(0x90, 0x00 + 6, 0x7F);
        mk_in(0x90, 94, 0x7F);                          /* playing, cycle on */
        mk_in(0x90, 86, 0x7F);
        mk_in(0xB0, 0x30, 0x16);
        mk_in(0xB0, 0x31, 0x13);
        mk_in(0xB0, 0x32, 0x19);
        mk_in(0xB0, 0x33, 0x16);
        mk_in(0xE0, 0x00, 0x58);
        mk_in(0xE3, 0x00, 0x60);
        mk_in(0xD0, 0x1A, 0x00);
        memset(am.fphys, 0xFF, sizeof am.fphys);
        am.fphys[1] = 30;                               /* (F2 waits: its own mark) */
        am.msg_ms = 0;
        am.mkpage = AM_MKP_TRK_A;
        redraw();
        dump("daw_p1_group_a");
        {                                               /* the meters alone, on the next frame: only the bars that
                                                         * change; exactly as sent (up and down); the clip mark */
            static uint16_t was[240 * 240];
            uint32_t b0, g0 = am_mk.gen;
            mk_in(0xD0, 0x0C, 0x00);                    /* strip 1: full */
            CHECK(am_mk.gen == g0);                     /* (a level: no page redraw) */
            am.dirty = 0;
            am_pers_poll();
            CHECK((am.dirty & AM_D_METER) && !(am.dirty & AM_D_BODY));
            b0 = am_mkm_bars;
            frame();
            CHECK(am_mkm_bars == b0 + 1u && (am_mkm_drawn[0] & 255u) == 101u);   /* (strip 2's unchanged: not drawn) */
            am.dirty = 0;
            am_pers_poll();
            CHECK(!(am.dirty & AM_D_METER));            /* (nothing new, nothing falling: no frame) */
            run_ms(15);
            mk_in(0xD0, 0x03, 0x00);                    /* down: at once, no hold, no fall */
            am_pers_poll();
            frame();
            CHECK(am_mkm_bars == b0 + 2u && (am_mkm_drawn[0] & 255u) == 25u);
            run_ms(1900);
            am.dirty = 0;
            am_pers_poll();
            frame();
            CHECK(am_mkm_bars == b0 + 2u && (am_mkm_drawn[0] & 255u) == 25u);   /* (held as sent: Live sends changes) */
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            mk_in(0xD0, 0x0B, 0x00);
            frame();
            am_pers_poll();
            frame();
            dump("daw_meters_peak");
            mk_in(0xD0, 0x0E, 0x00);                    /* the clip mark: drawn with the meters alone */
            am.dirty = 0;
            am_pers_poll();
            frame();
            CHECK((am_mkm_drawn[0] >> 16) == 1u && am_mk.gen == g0);
            mk_in(0xD0, 0x0F, 0x00);
            am_pers_poll();
            frame();
            CHECK((am_mkm_drawn[0] >> 16) == 0u);
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            run_ms(5000);                               /* none sent: fallen, no more meter frames */
            am.dirty = 0;
            am_pers_poll();
            CHECK(!am_mk_vu_any() && !(am.dirty & AM_D_METER) && am_mk_vu_shown(0) == 0);
            mk_in(0xD0, 0x1A, 0x00);                    /* (as before, for the pictures after) */
            am.mkpage = AM_MKP_SEL;                     /* SELECTED's meter alone too */
            mk_in(0x90, 0x18, 0x7F);
            redraw();
            b0 = am_mkm_bars;
            mk_in(0xD0, 0x0A, 0x00);
            am_pers_poll();
            frame();
            CHECK(am_mk_selected() == 0 && am_mkm_bars == b0 + 1u && (am_mkm_drawn[4] & 255u) == 19u);
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            mk_in(0x90, 0x18, 0x00);
            am.mkpage = AM_MKP_TRK_A;
            redraw();
            {   /* ===== the VU METER page: the page cycle, the needles (ballistics), the needle-only redraw, OCT- + OCT+,
                 * the knobs picking 1 CH's track, CALIBRATE (GLOBE) kept with the titles ===== */
                uint32_t j0, pmax1 = 0, pmax4 = 0, pf, k;
                am.mkpage = AM_MKP_VIEWS;
                press(AM_B_FADER_BANK);
                CHECK(am.mkpage == AM_MKP_VU);
                press(AM_B_FADER_BANK);
                CHECK(am.mkpage == AM_MKP_TRK_A);
                press(AM_B_KNOB_BANK);
                CHECK(am.mkpage == AM_MKP_VU && !am_vu.cal);
                memset(&am_tt.x.vuref, 0, 5);
                am_tt.x.vutrim = 0;
                CHECK(am_vu_one() && AM_VU_REF[am_vu_ref_i()] == -18 && am_vu_bal() == AM_VB_VU && AM_VU_PK[am_vu_pk_i()] == -2);
                CHECK(am_vu_place(0) == 707965u && am_vu_place(6) == 1000000u + 27u && am_vu_place(-100) == 0u &&
                      am_vu_place(40) == 1060000u);   /* (0 VU at 0.708, +3 VU the scale's end) */
                for (k = 0; k < 8u; k++) {                      /* (silent, none selected) */
                    mk_in(0xD0, (uint8_t)(k << 4), 0x00);
                    mk_in(0x90, (uint8_t)(0x18 + k), 0x00);
                }
                run_ms(500);
                redraw();
                CHECK(am_vu_strip() == 0u && am_vu.pos[0] == 0u);
                /* step 5 (-20 dBFS) = -2 VU at REF -18: VU ballistics, 63 % in 65 ms, 99 % by 300 ms */
                mk_in(0xD0, 0x05, 0x00);
                CHECK(am_vu_target(0) == am_vu_place(-4));
                for (k = 0; k < 13u; k++) {                     /* (the loop: each few ms) */
                    fm1_ms += 5;
                    am_pers_poll();
                }
                CHECK(am_vu.pos[0] > am_vu_target(0) * 55u / 100u && am_vu.pos[0] < am_vu_target(0) * 75u / 100u);
                frame();
                for (k = 0; k < 15u; k++) {                     /* 300 ms at 60 frames / s: the needle alone redrawn */
                    am.dirty = 0;
                    pf = am_vu_px;
                    for (uint32_t q = 0; q < 4u; q++) {
                        fm1_ms += 4;
                        am_pers_poll();
                    }
                    CHECK(!(am.dirty & AM_D_BODY));
                    frame();
                    if (am_vu_px - pf > pmax1)
                        pmax1 = am_vu_px - pf;
                }
                CHECK(am_vu.pos[0] >= am_vu_target(0) * 99u / 100u);
                CHECK(pmax1 > 0u && pmax1 < 240u * 112u / 3u);
                memcpy(was, fb, sizeof was);                    /* the needle redrawn alone = the page drawn whole */
                redraw();
                CHECK(!memcmp(was, fb, sizeof was));
                run_ms(100);
                am.dirty = 0;                                   /* (at rest: no frames) */
                am_pers_poll();
                CHECK(!(am.dirty & AM_D_METER));
                mk_in(0xD0, 0x0B, 0x00);                        /* -2 dBFS: the PEAK LED (at -2) */
                fm1_ms += 16;
                am_pers_poll();
                CHECK(am_vu_peak(0) && (am_vu.pkon & 1u));
                for (k = 0; k < 30u; k++) {
                    fm1_ms += 16;
                    am_pers_poll();
                    frame();
                }
                dump("daw_vu_1ch");
                memcpy(was, fb, sizeof was);
                redraw();
                CHECK(!memcmp(was, fb, sizeof was));
                mk_in(0xD0, 0x05, 0x00);                        /* under it: off 300 ms later */
                run_ms(400);
                CHECK(!am_vu_peak(0) && !(am_vu.pkon & 1u));
                /* OCT- tapped alone: BANK < on its release (not its press); OCT+: BANK > */
                j0 = nsent;
                ev(AM_EV_BTN, AM_B_OCT_DN, 1);
                CHECK(mk_bytes(j0, (uint8_t[8]){0}, 8) == 0u);
                ev(AM_EV_BTN, AM_B_OCT_DN, 0);
                { static const uint8_t W[] = {0x90, 46, 0x7F, 0x90, 46, 0x00}; CHECK(mk_is(j0, W, sizeof W)); }
                j0 = nsent;
                press(AM_B_OCT_UP);
                { static const uint8_t W[] = {0x90, 47, 0x7F, 0x90, 47, 0x00}; CHECK(mk_is(j0, W, sizeof W)); }
                CHECK(am_vu_one());
                /* both together, let go within 1 s: 1 CH -> 4 CH A -> 4 CH B -> 1 CH; no BANK sent */
                j0 = nsent;
                ev(AM_EV_BTN, AM_B_OCT_DN, 1);
                ev(AM_EV_BTN, AM_B_OCT_UP, 1);
                fm1_ms += 200;
                ev(AM_EV_BTN, AM_B_OCT_DN, 0);
                CHECK(am_vu_one());                             /* (the other still held: nothing yet) */
                ev(AM_EV_BTN, AM_B_OCT_UP, 0);
                CHECK(!am_vu_one() && am_vu_grp() == 0u && mk_bytes(j0, (uint8_t[8]){0}, 8) == 0u);
                CHECK(amm.tt_ms != 0u);
                redraw();
                dump("daw_vu_4ch");
                ev(AM_EV_BTN, AM_B_OCT_UP, 1);                  /* (the other order) */
                ev(AM_EV_BTN, AM_B_OCT_DN, 1);
                ev(AM_EV_BTN, AM_B_OCT_UP, 0);
                ev(AM_EV_BTN, AM_B_OCT_DN, 0);
                CHECK(!am_vu_one() && am_vu_grp() == 1u && am_vu_strip_of(0) == 4u && am_vu_pgrp() == 1u);
                {   /* 4 CH: the knobs as on TRACKS (K1 strip 5's fader), the grid stays */
                    uint32_t f4 = am_mk.fader[4];
                    turn(0, 3, 30);
                    CHECK(am_mk.fader[4] != f4 && !am_vu_one() && am_vu_strip_of(0) == 4u);
                    run_ms(400);
                }
                mk_in(0xD0, 0x40 | 0x09, 0x00);                 /* 4 CH's needles: their boxes alone */
                redraw();
                for (k = 0; k < 20u; k++) {
                    fm1_ms += 16;
                    am.dirty = 0;
                    pf = am_vu_px;
                    am_pers_poll();
                    frame();
                    if (am_vu_px - pf > pmax4)
                        pmax4 = am_vu_px - pf;
                }
                CHECK(pmax4 > 0u && pmax4 < 117u * 54u);
                memcpy(was, fb, sizeof was);
                redraw();
                CHECK(!memcmp(was, fb, sizeof was));
                j0 = nsent;                                     /* held 1.5 s: not a tap (UBOOT's 5 s: am_main's), nothing */
                ev(AM_EV_BTN, AM_B_OCT_DN, 1);
                ev(AM_EV_BTN, AM_B_OCT_UP, 1);
                fm1_ms += 1500;
                ev(AM_EV_BTN, AM_B_OCT_UP, 0);
                ev(AM_EV_BTN, AM_B_OCT_DN, 0);
                CHECK(!am_vu_one() && am_vu_grp() == 1u && mk_bytes(j0, (uint8_t[8]){0}, 8) == 0u);
                ev(AM_EV_BTN, AM_B_OCT_DN, 1);
                ev(AM_EV_BTN, AM_B_OCT_UP, 1);
                ev(AM_EV_BTN, AM_B_OCT_DN, 0);
                ev(AM_EV_BTN, AM_B_OCT_UP, 0);
                CHECK(am_vu_one());
                /* 1 CH: K3 turned: strip 3 shown (its V-Pot sent); a track selected after: that one */
                j0 = nsent;
                turn(2, 1, 30);
                CHECK(am_vu_strip() == 2u && mk_bytes(j0, (uint8_t[8]){0}, 8) == 3u);
                { uint8_t b3[3]; mk_bytes(j0, b3, 3); CHECK(b3[0] == 0xB0 && b3[1] == 0x12); }
                redraw();
                dump("daw_vu_1ch_k3");
                mk_in(0x90, 0x18 + 5, 0x7F);                    /* (strip 6's SELECT LED) */
                CHECK(am_vu_strip() == 5u && am_vu_pgrp() == 1u);
                mk_in(0x90, 0x18 + 5, 0x00);
                CHECK(am_vu_strip() == 0u);
                /* LEFT / RIGHT: the track selected (the meter follows it) */
                j0 = nsent;
                press(AM_B_RIGHT);
                CHECK(mk_bytes(j0, (uint8_t[8]){0}, 8) >= 6u);
                /* GLOBE tapped: CALIBRATE; K1-K4; GLOBE again: back. Kept with the titles */
                press(AM_B_GLOBE);
                CHECK(am_vu.cal == 1u);
                redraw();
                turn(0, -1, 30);
                turn(1, 1, 30);
                turn(2, 1, 30);
                turn(3, -1, 30);
                CHECK(AM_VU_REF[am_vu_ref_i()] == -20 && am_vu_bal() == AM_VB_FAST && am_vu_trim() == 1 &&
                      AM_VU_PK[am_vu_pk_i()] == -4);
                redraw();
                dump("daw_vu_cal");
                press(AM_B_GLOBE);
                CHECK(am_vu.cal == 0u);
                ev(AM_EV_BTN, AM_B_GLOBE, 1);                   /* (held, then let go: a tap too) */
                CHECK(am_btn_held(AM_B_GLOBE));
                ev(AM_EV_BTN, AM_B_GLOBE, 0);
                CHECK(am_vu.cal == 1u);
                press(AM_B_GLOBE);
                CHECK(am_vu.cal == 0u);
                run_ms(1200);                                   /* (saved with the titles) */
                CHECK(amm.tt_ms == 0u);
                memset(&am_tt.x.vuref, 0, 5);
                am_tt.x.vutrim = 0;
                am_titles_load();
                CHECK(AM_VU_REF[am_vu_ref_i()] == -20 && am_vu_bal() == AM_VB_FAST && am_vu_trim() == 1 &&
                      AM_VU_PK[am_vu_pk_i()] == -4 && am_vu_one());
                mk_in(0xD0, 0x00, 0x00);                        /* FAST: 15 ms */
                fm1_ms += 16;
                am_pers_poll();
                CHECK(am_vu.pos[0] == 0u);
                am_tt.x.vubal = AM_VB_PEAK;                     /* PEAK: at once */
                mk_in(0xD0, 0x07, 0x00);
                fm1_ms += 1;
                am_pers_poll();
                CHECK(am_vu.pos[0] == am_vu_target(0) && am_vu.pos[0] > 0u);
                printf("VU COST: 1 CH max %u px/frame, 4 CH max %u px/frame\n", pmax1, pmax4);
                {   /* LIVE meters: SMK_AbletonPush's levels for the MCU bank (ch 11 / 12 CC 0-7 on ARBI KEYS), asked for each
                     * second (SysEx), the bank's first track from a selected strip; none for 1 s: the DAW's 13 steps */
                    uint8_t q[3];
                    uint32_t a0 = mkl_asks;
#define KEYS_IN(a_, b_, c_) do { q[0] = (a_); q[1] = (b_); q[2] = (c_); am_pers_rx_cable(q, AM_CBL_KEYS); } while (0)
                    am_tt.x.vubal = AM_VB_PEAK;
                    run_ms(2100);
                    CHECK(mkl_asks - a0 >= 2u && mkl_ask_off == (uint32_t)am_mkl.off && !am_mkl_on());
                    mk_in(0xD0, 0x05, 0x00);                    /* (the DAW's: -20 dBFS) */
                    KEYS_IN(0xBA, 0, 108);                      /* Live: 0 dB left, -6 dB right */
                    KEYS_IN(0xBB, 0, 89);
                    CHECK(am_mkl_on() && am_mk_vu_shown(0) == 1000u && am_mkl_db10(0) == 0);
                    KEYS_IN(0xBA, 0, 89);
                    CHECK(am_mkl_db10(0) == -60 && am_mk_vu_shown(0) == 750u);   /* (-6 dB: step 9 of 12) */
                    am.dirty = 0;
                    fm1_ms += 5;
                    am_pers_poll();
                    CHECK(am.dirty & AM_D_BODY);                /* (LIVE shown) */
                    CHECK(am_vu_target(0) == am_vu_place((-60 - AM_VU_REF[am_vu_ref_i()] * 10 - 2) / 5 + am_vu_trim()));
                    CHECK(am_vu.pos[0] == am_vu_target(0));     /* (PEAK: at once) */
                    KEYS_IN(0xBA, 0, 90);                       /* (finer than the 13 steps: -5.7 dB) */
                    KEYS_IN(0xBB, 0, 0);
                    fm1_ms += 5;
                    am_pers_poll();
                    CHECK(am_mkl_db10(0) == -56 && am_vu.pos[0] == am_vu_target(0));
                    KEYS_IN(0xBA, 0, 43);                       /* (-20.5 dB and -19.6 dB: two places, one MCU step) */
                    fm1_ms += 5;
                    am_pers_poll();
                    pf = am_vu.pos[0];
                    KEYS_IN(0xBA, 0, 46);
                    fm1_ms += 5;
                    am_pers_poll();
                    CHECK(pf > 0u && am_vu.pos[0] > pf && am_vu.pos[0] < 1000000u);
                    KEYS_IN(0xBA, 0, 90);
                    fm1_ms += 5;
                    am_pers_poll();
                    redraw();
                    dump("daw_vu_live");
                    am.mkpage = AM_MKP_TRK_A;                   /* the bars too */
                    redraw();
                    dump("daw_live_bars");
                    am.mkpage = AM_MKP_VU;
                    /* the bank's first track: a strip selected (strip 3) and the script's selected track (10): 7, 150 ms on */
                    mk_in(0x90, 0x18 + 3, 0x7F);
                    KEYS_IN(0xB8, 102, 10);
                    fm1_ms += 50;
                    am_pers_poll();
                    CHECK(am_mkl.off != 7);
                    run_ms(200);
                    CHECK(am_mkl.off == 7 && mkl_ask_off == 7u);
                    mk_in(0x90, 0x18 + 3, 0x00);
                    press(AM_B_OCT_UP);                         /* BANK >: 8 on */
                    run_ms(20);
                    CHECK(am_mkl.off == 15 && mkl_ask_off == 15u);
                    press(AM_B_OCT_DN);
                    press(AM_B_OCT_DN);                         /* (not under 0) */
                    run_ms(20);
                    CHECK(am_mkl.off == 0);
                    run_ms(1100);                               /* none for 1 s: the DAW's 13 steps again */
                    CHECK(!am_mkl_on() && am_mk_vu_shown(0) == 5u * 1000u / 12u);
#undef KEYS_IN
                    am_mkl.sel = -1;
                }
                memset(&am_tt.x.vuref, 0, 6);                   /* (the defaults again for what follows) */
                am_vu.kstrip = 0;
                am.mkpage = AM_MKP_TRK_A;
                redraw();
            }
        }
        am.mkpage = AM_MKP_TRK_B;
        redraw();
        dump("daw_p2_group_b");
        press(AM_B_PATCH);
        redraw();
        dump("daw_rtz_message");
        mk_in(0xE0, 0x00, 0x00);
        am.msg_ms = am.mkflash_ms = 0;
        am.mkpage = AM_MKP_VPOTS;
        redraw();
        dump("daw_p3_vpots");
        {
            static const struct { uint8_t r; int8_t ok, a, b, l; } V[] = {
                {0x16, 1, 5, 5, 5}, {0x13, 1, 2, 5, 2}, {0x19, 1, 5, 8, 8},    /* pan, boost / cut */
                {0x04, 1, 3, 3, 3}, {0x24, 1, 0, 3, 3}, {0x20, 1, 0, 0, 0},    /* a dot; a level, none */
                {0x31, 1, 5, 5, -1}, {0x36, 1, 0, 10, -1}, {0x3B, 1, 0, 10, -1},   /* a spread */
                {0x00, 0, -1, -1, -1}, {0x10, 0, -1, -1, -1}, {0x1F, 0, -1, -1, -1}};
            for (unsigned i = 0; i < sizeof V / sizeof *V; i++) {
                int32_t a, b, l;
                CHECK(am_mk_vbar(V[i].r, &a, &b, &l) == V[i].ok && a == V[i].a && b == V[i].b && l == V[i].l);
            }
        }
        CHECK(!strcmp(am_mk_vbar_word(0), "<C>") && !strcmp(am_mk_vbar_word(1), "<L") && !strcmp(am_mk_vbar_word(2), "R>"));
        mk_in(0xB0, 0x34, 0x24);                        /* sends: from the left; SEND lit, PAN not */
        mk_in(0xB0, 0x35, 0x2B);
        mk_in(0xB0, 0x36, 0x08);
        mk_in(0xB0, 0x37, 0x34);
        mk_in(0x90, 42, 0x00);
        mk_in(0x90, 41, 0x7F);
        am.dirty = 0;
        ev(AM_EV_PAD, 10, 100);                         /* (an assignment pad held: its button on the screen too) */
        CHECK(am.dirty & AM_D_BODY);
        CHECK(!strcmp(am_mk_vbar_word(4), "LEVEL") && !strcmp(am_mk_vbar_word(7), "WIDTH") && !am_mk_vbar_word(6)[0] &&
              !strcmp(am_mk_vbar_word(1), "-"));        /* (not PAN: no <L) */
        redraw();
        dump("daw_p3_vpots_send");
        ev(AM_EV_PAD, 10, 0);
        mk_in(0x90, 41, 0x00);
        mk_in(0x90, 42, 0x7F);
        for (int i = 0x34; i < 0x38; i++)
            mk_in(0xB0, (uint8_t)i, 0x00);
        /* (Arbi: "PAN mode stuck") the V-Pot word is PAN only by the ring's centre LED (bit 6) or the PAN assign lit,
         * not "no other assign lit": a DAW that lights no assign (or TRACK / FLIP / GLOBAL) no longer shows <L <C> R>.
         * And F3 / F4's send goes back to the assign pressed here when the DAW lit none (it stayed in SEND) */
        {
            uint8_t b[256];
            uint32_t m;
            for (int n = 40; n <= 51; n++)
                mk_in(0x90, (uint8_t)n, 0x00);          /* no assign LED at all */
            mk_in(0xB0, 0x30, 0x16);
            CHECK(!strcmp(am_mk_vbar_word(0), "0"));    /* boost / cut, no centre: not PAN */
            mk_in(0xB0, 0x30, 0x04);
            CHECK(!am_mk_vbar_word(0)[0]);              /* a dot, no centre: no word */
            mk_in(0xB0, 0x30, 0x56);
            CHECK(!strcmp(am_mk_vbar_word(0), "<C>"));  /* Cubase's pan: mode 1 + centre */
            mk_in(0xB0, 0x30, 0x44);
            CHECK(!strcmp(am_mk_vbar_word(0), "<L"));   /* Studio One's pan: mode 0 + centre */
            mk_in(0x90, 40, 0x7F);                      /* TRACK lit: was PAN words before */
            mk_in(0xB0, 0x30, 0x16);
            CHECK(!strcmp(am_mk_vbar_word(0), "0"));
            mk_in(0x90, 40, 0x00);
            am.mkpage = AM_MKP_VPOTS;
            ev(AM_EV_PAD, 10, 100);                     /* PAN pressed here; the DAW lights nothing */
            ev(AM_EV_PAD, 10, 0);
            CHECK(am.mkassign == AM_MKF_A_PAN + 1u);
            mk_in(0x90, 0x19, 0x7F);
            run_ms(600);
            i0 = nsent;
            ev(AM_EV_FADER, 2, 20);
            ev(AM_EV_FADER, 2, 24);
            CHECK(am.mksend == 1);
            run_ms(510);
            m = mk_bytes(i0, b, sizeof b);
            CHECK(am.mksend == 0 && m >= 12 && b[0] == 0x90 && b[1] == 41 && b[m - 6] == 0x90 && b[m - 5] == 42 &&
                  b[m - 3] == 0x90 && b[m - 2] == 42 && b[m - 1] == 0);   /* SEND .. PAN tapped back */
            mk_in(0x90, 0x19, 0x00);
            mk_in(0xB0, 0x30, 0x00);
            mk_in(0x90, 42, 0x7F);
        }
        am.mkpage = AM_MKP_NAV;
        mk_in(0x90, 101, 0x7F);                         /* SCRUB on */
        fm1_ms += 600;
        ev(AM_EV_ENC, 0, 3);
        am.mkflash = AM_MKF_PLAY + 1; am.mkflash_ms = fm1_ms | 1u;
        redraw();
        dump("daw_p4_nav");
        am.mkjog_ms = am.mkflash_ms = 0;
        redraw();
        dump("daw_p4_nav_idle");
        am.mkpage = AM_MKP_VPOTS;                       /* (F2: MASTER) */
        run_ms(700);
        mk_in(0x90, 94, 0x00);
        mk_in(0x90, 86, 0x00);
        mk_in(0x90, 101, 0x00);
        /* DAW PROTOCOL HUI (the GLOBAL page; v13: GLOBE + FADER BANK is ABLETON PUSH / FL STUDIO's): one protocol at
         * a time, kept; a touch held released first */
        ev(AM_EV_FADER, 1, 10);
        am.mkpage = AM_MKP_TRK_A;
        i0 = nsent;
        am.dawp = AM_DW_HUI;
        am_daw_set(AM_DW_HUI);
        S(0x80, 0x70, 0x00);
        CHECK(am_mk.proto == AM_MK_HUI && !am_mk_online() && am_mk.lcd[0] == ' ');
        run_ms(3100);
        CHECK(am_st.cur.mkproto == (AM_DW_HUI | 4u));
        CHECK(nsent == i0 + 1);                         /* (no MCU queries in HUI) */
        /* HUI ping: 90 00 00 (Cubase) / 80 00 xx (Pro Tools) -> 90 00 7F */
        i0 = nsent;
        mk_in(0x90, 0x00, 0x00);
        mk_in(0x80, 0x00, 0x05);
        S(0x90, 0x00, 0x7F, 0x90, 0x00, 0x7F);
        CHECK(am_mk_online() && am_mk.n_ping == 2);
        /* HUI out: switches (CC 0F zone, 2F 40|port / port): PLAY, RETURN TO ZERO (its own), BANK <, < (strip 1's
         * SELECT); FX FLIP not in HUI */
        i0 = nsent;
        press(AM_B_SEQ_PLAY);
        press(AM_B_PATCH);
        press(AM_B_OCT_DN);
        press(AM_B_LEFT);
        press(AM_B_NOTE_REPEAT);                        /* (CLICK: none in HUI) */
        S(HSW(0x0E, 4), HSW(0x0F, 3), HSW(0x0A, 1), HSW(0x00, 1));   /* (PATCH: CYCLE zone 0F port 3) */
        /* GROUP A: a knob fader (touch zone s port 0, CC s MSB + 20+s LSB, released 300 ms on); pads MUTE / SOLO;
         * V-POTS: F4 / F2: none in HUI */
        i0 = nsent;
        ev(AM_EV_ENC, 0, 1);
        S(0xB0, 0x0F, 0x00, 0xB0, 0x2F, 0x40, 0xB0, 0x00, 0x01, 0xB0, 0x20, 0x01);
        i0 = nsent;
        run_ms(305);
        S(0xB0, 0x0F, 0x00, 0xB0, 0x2F, 0x00);
        i0 = nsent;
        am.mkpage = AM_MKP_VPOTS;
        ev(AM_EV_FADER, 3, 100);
        ev(AM_EV_FADER, 1, 10);
        ev(AM_EV_FADER, 1, 20);
        am.mkpage = AM_MKP_TRK_A;
        ev(AM_EV_PAD, 1, 100);
        ev(AM_EV_PAD, 1, 0);
        press(AM_B_FADER_BANK);                         /* (GROUP B: pad 9 = SOLO 5) */
        ev(AM_EV_PAD, 8, 100);
        ev(AM_EV_PAD, 8, 0);
        S(HSW(0x01, 2), HSW(0x04, 3));
        /* page 3: V-Pots CC 40+n (40|n CW); assign row on zone 0B; page 4: jog CC 0D, ZOOM = the cursor MODE key,
         * F1-F8 zone 1B; MARKER / NUDGE knobs: none in HUI */
        press(AM_B_FADER_BANK);
        i0 = nsent;
        ev(AM_EV_ENC, 1, 2);
        ev(AM_EV_ENC, 1, -2);
        ev(AM_EV_PAD, 8, 100);
        ev(AM_EV_PAD, 8, 0);
        ev(AM_EV_PAD, 9, 100);
        ev(AM_EV_PAD, 9, 0);
        S(0xB0, 0x41, 0x42, 0xB0, 0x41, 0x02, HSW(0x0B, 1), HSW(0x0B, 7));
        press(AM_B_FADER_BANK);
        fm1_ms += 300;
        i0 = nsent;
        ev(AM_EV_ENC, 0, 1);
        fm1_ms += 300;
        ev(AM_EV_ENC, 0, -2);
        ev(AM_EV_ENC, 4, 1);
        ev(AM_EV_ENC, 5, 1);
        ev(AM_EV_PAD, 0, 100);
        ev(AM_EV_PAD, 0, 0);
        ev(AM_EV_PAD, 8, 100);
        ev(AM_EV_PAD, 8, 0);
        S(0xB0, 0x0D, 0x01, 0xB0, 0x0D, 0x42, HSW(0x0D, 2), HSW(0x1B, 0));
        am.mkpage = AM_MKP_TRK_A;                       /* (back to GROUP A: pad 2 = MUTE 2; NAV's next is SELECTED) */
        am.dirty |= AM_D_HEAD | AM_D_PADS | AM_D_BODY;
        run_ms(400);
        /* HUI in: LEDs (CC 0C zone, 2C 40|port), faders (CC n, 20+n), rings (CC 10+n), meters (A0), display SysEx */
        mk_in(0x90, 0x00, 0x00);
        mk_in(0xB0, 0x0C, 0x0E);
        mk_in(0xB0, 0x2C, 0x44);                        /* PLAY on */
        mk_in(0xB0, 0x0C, 0x01);
        mk_in(0xB0, 0x2C, 0x42);                        /* MUTE 2 on */
        mk_in(0xB0, 0x01, 0x40);
        mk_in(0xB0, 0x21, 0x00);
        mk_in(0xB0, 0x12, 0x06);
        mk_in(0xA0, 0x03, 0x0C);
        {
            static const uint8_t D10[] = {0x00, 0x00, 0x66, 0x05, 0x00, 0x10, 0x02, 'V', 'o', 'x', ' '};
            static const uint8_t D11[] = {0x00, 0x00, 0x66, 0x05, 0x00, 0x11, 0x05, 0x04, 0x13, 0x02, 0x01};
            static const uint8_t D10L[] = {0x00, 0x00, 0x66, 0x05, 0x10, 0x00, 'K', 'i', 'c', 'k'};   /* (no sub-ID 00) */
            static const uint8_t D11D[] = {0x00, 0x00, 0x66, 0x05, 0x00, 0x11, 0x30, 0x02, 0x01};    /* (30: a dot alone) */
            mk_sx(D10, sizeof D10);
            mk_sx(D11D, sizeof D11D);
            CHECK(strcmp(am_mk.htime, "12.") == 0);
            mk_sx(D11, sizeof D11);
            mk_sx(D10L, sizeof D10L);
            CHECK(memcmp(am_mk.hdisp[2], "Vox ", 4) == 0 && memcmp(am_mk.hdisp[0], "Kick", 4) == 0);
            CHECK(strcmp(am_mk.htime, "123.45") == 0);
        }
        run_ms(50);
        frame();
        CHECK(fm1_led[AM_B_SEQ_PLAY] == 1 && am_mk.fader[1] == 8192 && am_mk.ring[2] == 6 && am_mk.vu[3] == 12);
        CHECK(padled_rgb[1] == (255u << 16 | 110u << 8 | 0u));
        mk_in(0xB0, 0x0C, 0x0E);
        mk_in(0xB0, 0x2C, 0x04);
        run_ms(20);
        CHECK(fm1_led[AM_B_SEQ_PLAY] == 0);
        mk_in(0xB0, 0x0C, 0x0E);
        mk_in(0xB0, 0x2C, 0x44);
        mk_in(0x90, 0x00, 0x00);
        redraw();
        dump("daw_hui");
        am.mkpage = AM_MKP_VPOTS;
        redraw();
        dump("daw_hui_vpots");
        am.mkpage = AM_MKP_TRK_A;
        /* (HUI parity, page by page) the 8 DAW MODE pages as in MCU: every pad's function either HUI's switch (CC 0F zone,
         * 2F 40|port .. port) or, with none in HUI, nothing sent and "NOT IN HUI" (its cell greyed); the strip buttons
         * (GROUP A / B, V-POTS' V-Sel, SELECTED's M S R) on their zone; the V-Pots CC 40+n */
        {
            static const char *const PGN[AM_MKP_N] = {"GROUP A", "GROUP B", "V-POTS", "NAV", "SELECTED", "SHIFT", "F-KEYS", "VIEWS"};
            uint32_t pg, p, k, n_in[AM_MKP_N] = {0}, n_na[AM_MKP_N] = {0};
            uint8_t b[512];
            uint32_t m;
            mk_in(0x90, 0x00, 0x00);
            mk_in(0xB0, 0x0C, 0x02);
            mk_in(0xB0, 0x2C, 0x41);                    /* strip 3 selected (zone 2 port 1) */
            run_ms(20);
            CHECK(am_mk_selected() == 2);
            for (pg = 0; pg < AM_MKP_N; pg++) {
                am.mkpage = (uint8_t)pg;
                for (p = 0; p < 16u; p++) {
                    uint32_t kind = am_mk_pad_led(pg, p, &k), j, zone, port, hit = 0;
                    if (kind == 2u || (kind == 1u && am_mk_mod_of(k)))
                        continue;                       /* (TRACK < >, the modifiers: their own tests) */
                    if (kind == 0u && (pg == AM_MKP_SEL ? p > 2u : pg == AM_MKP_VPOTS && p > 7u))
                        continue;
                    am.msg_ms = 0;
                    am.msg[0] = 0;
                    fm1_ms += 50;
                    i0 = nsent;
                    ev(AM_EV_PAD, (int)p, 100);
                    ev(AM_EV_PAD, (int)p, 0);
                    m = mk_bytes(i0, b, sizeof b);
                    if (kind == 1u && !am_mk_has(k)) {
                        CHECK(m == 0 && strcmp(am.msg, "NOT IN HUI") == 0);
                        n_na[pg]++;
                        continue;
                    }
                    if (kind == 1u) {
                        zone = AM_MK_FN[k].zone;
                        port = AM_MK_FN[k].port & 7u;
                    } else {
                        zone = am_mk_pad_strip(pg, p);
                        port = AM_MKS_PORT[k % AM_MKS_N];
                    }
                    for (j = 0; j + 6u <= m; j += 3u)
                        if (b[j] == 0xB0 && b[j + 1] == 0x0F && b[j + 2] == zone && b[j + 4] == 0x2F && b[j + 5] == (0x40 | port))
                            hit = 1;
                    if (!hit)
                        printf("  HUI page %s pad %u: no switch zone %02X port %u\n", PGN[pg], p + 1, zone, port);
                    CHECK(hit);
                    n_in[pg]++;
                }
                printf("  HUI page %-8s: %2u pads HUI switches, %2u n/a in HUI\n", PGN[pg], n_in[pg], n_na[pg]);
            }
            CHECK(n_in[AM_MKP_TRK_A] == 16 && n_in[AM_MKP_TRK_B] == 16 && n_na[AM_MKP_TRK_A] == 0);
            CHECK(n_in[AM_MKP_FKEYS] >= 8 && n_na[AM_MKP_FKEYS] == 8);   /* (F1-F8 zone 1B; SHIFT+F1..F8: none) */
            am.mkpage = AM_MKP_VPOTS;
            for (p = 0; p < 8u; p++) {
                fm1_ms += 300;
                i0 = nsent;
                ev(AM_EV_ENC, (int)p, 1);
                m = mk_bytes(i0, b, sizeof b);
                CHECK(m == 3 && b[0] == 0xB0 && b[1] == 0x40 + p && b[2] == (0x40 | 1));
                fm1_ms += 300;
                i0 = nsent;
                ev(AM_EV_ENC, (int)p, -1);
                m = mk_bytes(i0, b, sizeof b);
                CHECK(m == 3 && b[0] == 0xB0 && b[1] == 0x40 + p && b[2] == 1);
            }
            am.msg_ms = 0;
            /* (PAN stuck, HUI) the word PAN by the ring's centre LED (0x40) or PAN (zone 0B port 2) lit; INPUT lit:
             * not PAN any more */
            mk_in(0x90, 0x00, 0x00);
            mk_in(0xB0, 0x0C, 0x0B);
            mk_in(0xB0, 0x2C, 0x01);                    /* INPUT on: zone 0B port 1 */
            mk_in(0xB0, 0x10, 0x06);
            CHECK(!am_mk_vbar_word(0)[0]);
            mk_in(0xB0, 0x10, 0x46);
            CHECK(!strcmp(am_mk_vbar_word(0), "<C>"));
            mk_in(0xB0, 0x2C, 0x41);
            mk_in(0xB0, 0x2C, 0x42);                    /* PAN on */
            mk_in(0xB0, 0x10, 0x09);
            CHECK(!strcmp(am_mk_vbar_word(0), "R>"));
            mk_in(0xB0, 0x2C, 0x02);
            mk_in(0xB0, 0x2C, 0x01);
            mk_in(0xB0, 0x10, 0x00);
            /* (HUI: meters, faders, timecode) the meter A0 strip, side << 4 | step 0-12: left always, right when louder
             * (one bar a strip), 13+ ignored */
            mk_in(0x90, 0x00, 0x00);
            mk_in(0xA0, 0x05, 0x08);
            CHECK(am_mk.vu[5] == 8);
            mk_in(0xA0, 0x05, 0x1A);
            CHECK(am_mk.vu[5] == 10);
            mk_in(0xA0, 0x05, 0x13);
            CHECK(am_mk.vu[5] == 10);
            mk_in(0xA0, 0x05, 0x02);
            mk_in(0xA0, 0x05, 0x0D);
            CHECK(am_mk.vu[5] == 2);
            /* a fader in: CC s the MSB (kept), CC 20+s the LSB (then set) */
            am_mk.fknown &= (uint16_t)~(1u << 4);
            mk_in(0xB0, 0x04, 0x50);
            CHECK(!(am_mk.fknown & (1u << 4)));
            mk_in(0xB0, 0x24, 0x10);
            CHECK(am_mk.fader[4] == (0x50u << 7 | 0x10u) && (am_mk.fknown & (1u << 4)));
            /* a fader out (GROUP B, F1 = strip 5): touch (zone 4 port 0), CC 04 MSB + CC 24 LSB, the touch let go after */
            am.mkpage = AM_MKP_TRK_B;
            am.fphys[0] = 0xFF;
            am.mkfown[0] = 0;
            fm1_ms += 1000;
            i0 = nsent;
            ev(AM_EV_FADER, 0, 80);
            ev(AM_EV_FADER, 0, 90);
            run_ms(600);
            m = mk_bytes(i0, b, sizeof b);
            {
                uint32_t j, touch = 0, msb = 0, rel = 0;
                for (j = 0; j + 6u <= m; j += 3u) {
                    if (b[j] == 0xB0 && b[j + 1] == 0x0F && b[j + 2] == 4 && b[j + 4] == 0x2F && b[j + 5] == 0x40) touch = j + 1u;
                    if (b[j] == 0xB0 && b[j + 1] == 0x0F && b[j + 2] == 4 && b[j + 4] == 0x2F && b[j + 5] == 0x00) rel = j + 1u;
                }
                for (j = 0; j + 6u <= m; j += 3u)
                    if (b[j] == 0xB0 && b[j + 1] == 0x04 && b[j + 3] == 0xB0 && b[j + 4] == 0x24 && b[j + 2] == 90u * 16383u / 127u >> 7)
                        msb = j + 1u;
                if (!(touch && msb && rel && touch < msb && msb < rel))
                    printf("  HUI fader out: touch %u msb %u release %u (%u bytes)\n", touch, msb, rel, m);
                CHECK(touch && msb && rel && touch < msb && msb < rel);
            }
            /* the timecode: SysEx 11, digits right to left, 10 + n a dot after the digit */
            {
                static const uint8_t TC8[] = {0x00, 0x00, 0x66, 0x05, 0x00, 0x11, 0x00, 0x00, 0x13, 0x00, 0x12, 0x00, 0x11, 0x00};
                mk_sx(TC8, sizeof TC8);
                printf("  HUI timecode: \"%s\"\n", am_mk.htime);
                CHECK(strcmp(am_mk.htime, "01.02.03.00") == 0);
            }
            am.mkpage = AM_MKP_TRK_A;
        }
        am.mkpage = AM_MKP_TRK_A;
        /* no ping for 3 s: offline, the LEDs cleared */
        run_ms(3100);
        CHECK(!am_mk_online() && am_mk.hled[0x0E] == 0 && am_mk.hled[1] == 0);
        run_ms(20);
        CHECK(fm1_led[AM_B_SEQ_PLAY] == 0);
        {
            static const uint8_t DQ[] = {0x00, 0x00, 0x66, 0x14, 0x00};
            i0 = nsent;
            mk_sx(DQ, sizeof DQ);
            CHECK(nsent == i0);
        }
        /* kept: HUI after a restart; GLOBE + KNOB BANK leaves DAW MODE: a pad held let go, the adapter stops, the
         * LEDs off, ARBI MACKIE ignored */
        boot();
        CHECK(am_mk.proto == AM_MK_HUI);
        am_pers_set(AM_P_MCU);
        mk_in(0x90, 0x00, 0x00);
        CHECK(am_mk_online());
        fm1_led[AM_B_SEQ] = 1;
        ev(AM_EV_PAD, 0, 100);
        i0 = nsent;
        ev(AM_EV_BTN, AM_B_GLOBE, 1);
        ev(AM_EV_BTN, AM_B_KNOB_BANK, 1);
        ev(AM_EV_BTN, AM_B_KNOB_BANK, 0);
        ev(AM_EV_BTN, AM_B_GLOBE, 0);
        S(0xB0, 0x0F, 0x00, 0xB0, 0x2F, 0x02);          /* (MUTE 1's release) */
        CHECK(am.pers != AM_P_MCU && !am_mk.active && fm1_led[AM_B_SEQ] == 0 && am.mkpad[0] == 0);
        i0 = nsent;
        mk_in(0x90, 0x00, 0x00);
        CHECK(nsent == i0);
        am_mk.proto = AM_MK_MCU;
        am.dawp = am.dawm = AM_DW_MCU;                  /* (DAW PROTOCOL back to MCU, kept) */
        am_save_now();
        am_vq_r = am_vq_w;
        am_vr_r = am_vr_w;
        am_hq_r = am_hq_w;
#undef HSW
#undef T
#undef S
#undef CBL
    }

    /* 33. the play buttons (stage 2o, MIDI CTRL: ARP, NOTE REPEAT, SCALE, CHORD; tapped on / off, held their page); chords (types, DIATONIC, inversion, voicing), their feel
     * (strum, humanize), the arpeggiator (patterns, rate, gate, octaves, latch) on its own tempo and on MIDI clock;
     * every note started ended, whatever changed meanwhile; the pads in CHORD; record v10; the editor's part 3 */
    {
        am_kb_t kb;
        am_kx_t x;
        uint8_t c[AM_KX_NOTES], q[AM_ARP_SEQ];
        uint16_t d[AM_KX_NOTES];
        int8_t dv[AM_KX_NOTES];
        uint32_t n, rs = 7;
#define NOTES(...) (sizeof((uint8_t[]){__VA_ARGS__}))
#define HAS(arr, cnt, ...) (cnt == NOTES(__VA_ARGS__) && !memcmp(arr, (uint8_t[]){__VA_ARGS__}, cnt))
        am_kb_defaults(&kb);
        am_kx_defaults(&x);
        CHECK(am_kx_ok(&x) && x.on == 0 && x.ctype == AM_CT_DIA && x.rate == AM_RT_16 && x.gate == 50 &&
              x.aoct == 1 && x.bpm == 120 && x.strum == 25 && sizeof(am_kx_t) == 16u && AM_ST_VER == 13u);
        /* the chord types on C4 (60) */
        x.ctype = AM_CT_MAJ;  n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 64, 67));
        x.ctype = AM_CT_MIN;  n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 63, 67));
        x.ctype = AM_CT_DIM;  n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 63, 66));
        x.ctype = AM_CT_AUG;  n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 64, 68));
        x.ctype = AM_CT_SUS2; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 62, 67));
        x.ctype = AM_CT_SUS4; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 65, 67));
        x.ctype = AM_CT_7;    n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 64, 67, 70));
        x.ctype = AM_CT_MAJ7; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 64, 67, 71));
        x.ctype = AM_CT_MIN7; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 63, 67, 70));
        x.ctype = AM_CT_DIA;  n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 64, 67));   /* (no scale: MAJ) */
        /* inversions, voicings */
        x.ctype = AM_CT_MAJ; x.inv = 1; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 64, 67, 72));
        x.inv = 2; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 67, 72, 76));
        x.inv = 3; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 67, 72, 76));   /* (a triad: 2 at most) */
        x.ctype = AM_CT_MAJ7; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 71, 72, 76, 79));
        x.inv = 0; x.voicing = AM_VO_DROP2; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 55, 60, 64, 71));
        x.ctype = AM_CT_MAJ; x.voicing = AM_VO_OPEN; n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 67, 76));
        x.voicing = AM_VO_CLOSE;
        n = am_kx_chord(&kb, &x, 125, c); CHECK(HAS(c, n, 125));   /* (above 127: left out) */
        CHECK(am_kx_chord(&kb, &x, -1, c) == 0 && am_kx_chord(&kb, &x, 128, c) == 0);
        /* DIATONIC in C major / A minor: the scale's own triads */
        kb.scale = AM_SC_MAJ; kb.root = 0; x.ctype = AM_CT_DIA;
        n = am_kx_chord(&kb, &x, 62, c); CHECK(HAS(c, n, 62, 65, 69));       /* Dm */
        n = am_kx_chord(&kb, &x, 71, c); CHECK(HAS(c, n, 71, 74, 77));       /* Bdim */
        n = am_kx_chord(&kb, &x, 67, c); CHECK(HAS(c, n, 67, 71, 74));       /* G */
        kb.scale = AM_SC_NMIN; kb.root = 9;
        n = am_kx_chord(&kb, &x, 64, c); CHECK(HAS(c, n, 64, 67, 71));       /* Em */
        n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 64, 67));       /* C */
        x.ctype = AM_CT_MIN7;                                                 /* (a type wins over the scale) */
        n = am_kx_chord(&kb, &x, 60, c); CHECK(HAS(c, n, 60, 63, 67, 70));
        /* the feel: strum times, ALT, HARP, humanize's bounds */
        x.ctype = AM_CT_MAJ; x.strum = 25;
        n = am_kx_chord(&kb, &x, 60, c);
        x.feel = AM_FL_BLOCK; n = am_kx_feel(&x, c, 3, 0, &rs, d, dv); CHECK(n == 3 && d[0] == 0 && d[1] == 0 && d[2] == 0);
        x.feel = AM_FL_UP; am_kx_feel(&x, c, 3, 0, &rs, d, dv); CHECK(d[0] == 0 && d[1] == 25 && d[2] == 50);
        x.feel = AM_FL_DOWN; am_kx_feel(&x, c, 3, 0, &rs, d, dv); CHECK(d[0] == 50 && d[1] == 25 && d[2] == 0);
        x.feel = AM_FL_UPSLOW; am_kx_feel(&x, c, 3, 0, &rs, d, dv); CHECK(d[0] == 0 && d[1] == 75 && d[2] == 150);
        x.feel = AM_FL_ALT; am_kx_feel(&x, c, 3, 0, &rs, d, dv); CHECK(d[2] == 50);
        am_kx_feel(&x, c, 3, 1, &rs, d, dv); CHECK(d[0] == 50 && d[2] == 0);
        x.feel = AM_FL_HARP; n = am_kx_feel(&x, c, 3, 0, &rs, d, dv);
        CHECK(HAS(c, n, 60, 64, 67, 72, 76, 79) && d[1] == 37 && d[5] == 185);
        {
            int bad = 0;
            for (int t = 0; t < 400; t++) {
                n = am_kx_chord(&kb, &x, 60, c);
                x.feel = t & 1 ? AM_FL_HUMH : AM_FL_HUML;
                n = am_kx_feel(&x, c, n, 0, &rs, d, dv);
                for (uint32_t i = 0; i < n; i++)
                    bad += d[i] > (t & 1 ? 40 : 15) || dv[i] > (t & 1 ? 20 : 8) || dv[i] < (t & 1 ? -20 : -8);
            }
            CHECK(bad == 0);
        }
        /* the arp's orders */
        {
            const uint8_t pool[3] = {64, 60, 67}, dup[3] = {60, 60, 64};
            n = am_arp_seq(AM_AR_UP, pool, 3, 1, q);     CHECK(HAS(q, n, 60, 64, 67));
            n = am_arp_seq(AM_AR_DOWN, pool, 3, 1, q);   CHECK(HAS(q, n, 67, 64, 60));
            n = am_arp_seq(AM_AR_UPDOWN, pool, 3, 1, q); CHECK(HAS(q, n, 60, 64, 67, 64));
            n = am_arp_seq(AM_AR_PLAYED, pool, 3, 1, q); CHECK(HAS(q, n, 64, 60, 67));
            n = am_arp_seq(AM_AR_UP, pool, 3, 2, q);     CHECK(HAS(q, n, 60, 64, 67, 72, 76, 79));
            n = am_arp_seq(AM_AR_UPDOWN, pool, 3, 2, q); CHECK(n == 10 && q[5] == 79 && q[6] == 76 && q[9] == 64);
            n = am_arp_seq(AM_AR_UP, dup, 3, 1, q);      CHECK(HAS(q, n, 60, 64));
            n = am_arp_seq(AM_AR_UPDOWN, dup, 2, 1, q);  CHECK(HAS(q, n, 60));
            CHECK(am_arp_step_us(AM_RT_16, 120) == 125000u && am_arp_step_us(AM_RT_4, 60) == 1000000u &&
                  am_arp_step_us(AM_RT_8T, 120) == 166666u);
        }
    }
    {
        uint8_t in[3] = {0xF8, 0, 0}, q[AM_ARP_SEQ];
        int ons, offs;
#define KEY(k, v) ev(AM_EV_KEY, (k), (v))
#define HOLD(b) do { ev(AM_EV_BTN, (b), 1); run_ms(520); ev(AM_EV_BTN, (b), 0); } while (0)
#define ST(i) ((sent[i] >> 8) & 0xFFu)
#define D1(i) ((sent[i] >> 16) & 0x7Fu)
#define D2(i) ((sent[i] >> 24) & 0x7Fu)
#define COUNT_NOTES(from)                                                                                              \
        do {                                                                                                           \
            ons = offs = 0;                                                                                            \
            for (uint32_t i_ = (from); i_ < nsent; i_++) {                                                              \
                if ((ST(i_) & 0xF0u) == 0x90u && D2(i_)) ons++;                                                         \
                if ((ST(i_) & 0xF0u) == 0x80u || ((ST(i_) & 0xF0u) == 0x90u && !D2(i_))) offs++;                       \
            }                                                                                                          \
        } while (0)
/* every note-on matched by one note-off of the same note and channel, none left (sounding: none held) */
#define BALANCED(from) bal_ok(from)
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        am.oct = 0;
        fm1_ms += 1000;
        CHECK(am.kx.on == 0 && am_st.cur.kx.bpm == 120);
        /* the four play buttons: tapped on / off (their LED: am_leds); held 500 ms their page; tapped there, or
         * GLOBE: back */
        press(AM_B_ARP);
        CHECK((am.kx.on & AM_KXO_ARP) && am.page == AM_PG_KNOBS && !strcmp(am.msg, "ARP ON"));
        press(AM_B_ARP);
        CHECK(!(am.kx.on & AM_KXO_ARP));
        press(AM_B_NOTE_REPEAT);
        CHECK(am.kx.on == AM_KXO_RPT);
        press(AM_B_NOTE_REPEAT);
        press(AM_B_CHORD);
        CHECK(am.kx.on == AM_KXO_CHORD);
        press(AM_B_CHORD);
        CHECK(am.kb.scale == AM_SC_CHROM);
        press(AM_B_SCALE);                              /* (CHROMATIC -> the last scale: MAJOR at first) */
        CHECK(am.kb.scale == AM_SC_MAJ && !strcmp(am.msg, "SCALE ON"));
        am.kb.scale = AM_SC_DOR;
        press(AM_B_SCALE);
        CHECK(am.kb.scale == AM_SC_CHROM && am.kx.lscale == AM_SC_DOR);
        press(AM_B_SCALE);
        CHECK(am.kb.scale == AM_SC_DOR);
        press(AM_B_SCALE);
        HOLD(AM_B_ARP);
        CHECK(am.page == AM_PG_KEYS && am.kxpage == AM_KXP_ARP && am.kxret == AM_PG_KNOBS && !am.kx.on);
        press(AM_B_ARP);
        CHECK(am.page == AM_PG_KNOBS && !am.kx.on);
        press(AM_B_FADER_BANK);
        HOLD(AM_B_NOTE_REPEAT);
        CHECK(am.page == AM_PG_KEYS && am.kxpage == AM_KXP_RPT && am.kxret == AM_PG_FADERS);
        HOLD(AM_B_CHORD);                               /* (another held there: its page, the way back kept) */
        CHECK(am.kxpage == AM_KXP_CHORD && am.kxret == AM_PG_FADERS);
        press(AM_B_ARP);                                /* (another tapped there: its function) */
        CHECK(am.kx.on == AM_KXO_ARP && am.page == AM_PG_KEYS);
        press(AM_B_ARP);
        press(AM_B_GLOBE);
        CHECK(am.page == AM_PG_FADERS);
        press(AM_B_KNOB_BANK);
        /* ARP page knobs */
        HOLD(AM_B_ARP);
        fm1_ms += 300; ev(AM_EV_ENC, 0, 1); ev(AM_EV_ENC, 1, 1); ev(AM_EV_ENC, 2, -2); ev(AM_EV_ENC, 3, 5);
        ev(AM_EV_ENC, 4, 1);
        CHECK(am.kx.arp == AM_AR_DOWN && am.kx.rate == AM_RT_32 && am.kx.gate == 40 && am.kx.aoct == 4 && am.kx.latch);
        fm1_ms += 300; ev(AM_EV_ENC, 0, -1); ev(AM_EV_ENC, 1, -1); ev(AM_EV_ENC, 2, 2); ev(AM_EV_ENC, 3, -5);
        ev(AM_EV_ENC, 4, -1);
        fm1_ms += 300; ev(AM_EV_ENC, 5, 1);
        CHECK(am.kx.bpm == 121);
        fm1_ms += 300; ev(AM_EV_ENC, 5, -1);
        am.kx.on = AM_KXO_ARP;                          /* (the page shows it on) */
        redraw();
        dump("play_arp_page");
        am.kx.on = 0;
        press(AM_B_ARP);                                /* (tapped on its page: back) */
        CHECK(am.page == AM_PG_KNOBS && !am.kx.on);
        /* REPEAT page */
        HOLD(AM_B_NOTE_REPEAT);
        fm1_ms += 300; ev(AM_EV_ENC, 0, -1); ev(AM_EV_ENC, 1, 2);
        CHECK(am.kx.rrate == AM_RT_8 && am.kx.rgate == 60);
        fm1_ms += 300; ev(AM_EV_ENC, 0, 1); ev(AM_EV_ENC, 1, -2);
        redraw();
        dump("play_repeat_page");
        /* SCALE page: root, scale, mode, transpose, the curves' presets, the channel; SEQ REC the curve view */
        HOLD(AM_B_SCALE);
        CHECK(am.kxpage == AM_KXP_SCALE);
        fm1_ms += 300; ev(AM_EV_ENC, 0, 2); ev(AM_EV_ENC, 1, 5); ev(AM_EV_ENC, 2, 1); ev(AM_EV_ENC, 3, 3);
        CHECK(am.kb.root == 2 && am.kb.scale == AM_SC_DOR && am.kx.lscale == AM_SC_DOR && am.kb.mode == AM_KBM_MAP &&
              am.kb.trans == 3);
        fm1_ms += 300; ev(AM_EV_ENC, 4, 2); ev(AM_EV_ENC, 5, 4); ev(AM_EV_ENC, 6, 1);
        CHECK(am.kb.vc[0][0] == AM_VC_HARD && am.kb.vc[1][0] == AM_VC_CUSTOM && am.kb.vc[1][3] == 43 && am.kb.ch == 1);
        {
            char b[40];
            str_cpy(b, "x", sizeof b);
            am_kx_label(b, sizeof b, 0);
            CHECK(!strcmp(b, "x"));                     /* (nothing on: the scale's own label stays) */
        }
        redraw();
        dump("play_scale_page");
        press(AM_B_SEQ_REC);
        CHECK(am.gcurve == 1 && !am.learn);
        press(AM_B_RIGHT);
        CHECK(am.gcurve == 2);
        redraw();
        dump("play_scale_padcurve");
        press(AM_B_SEQ_REC);
        CHECK(am.gcurve == 0 && am.page == AM_PG_KEYS);
        fm1_ms += 300; ev(AM_EV_ENC, 2, -1); ev(AM_EV_ENC, 3, -3); ev(AM_EV_ENC, 6, -1);
        am.kb.vc[0][0] = AM_VC_LINEAR; am.kb.vc[1][0] = AM_VC_LINEAR;
        fm1_ms += 300; ev(AM_EV_ENC, 0, -2);
        press(AM_B_SCALE);                              /* (on its page: back) */
        CHECK(am.page == AM_PG_KNOBS && am.kb.scale == AM_SC_DOR);
        press(AM_B_SCALE);                              /* scale off for the chord tests */
        /* CHORD page */
        HOLD(AM_B_CHORD);
        fm1_ms += 300; ev(AM_EV_ENC, 0, 1); ev(AM_EV_ENC, 2, 1); ev(AM_EV_ENC, 3, 2); ev(AM_EV_ENC, 4, 1);
        CHECK(am.kx.ctype == AM_CT_MAJ && am.kx.inv == 1 && am.kx.voicing == AM_VO_DROP2 && am.kx.strum == 30);
        fm1_ms += 300; ev(AM_EV_ENC, 2, -1); ev(AM_EV_ENC, 3, -2); ev(AM_EV_ENC, 4, -1);
        press(AM_B_CHORD);                              /* (tapped on its page: back, still off) */
        CHECK(am.page == AM_PG_KNOBS && !am.kx.on);
        press(AM_B_CHORD);                              /* on */
        run_ms(3100);
        CHECK(am_st.cur.ver == AM_ST_VER && am_st.cur.kx.on == AM_KXO_CHORD && am_st.cur.kx.ctype == AM_CT_MAJ &&
              am_rec_valid(&am_st.cur));
        HOLD(AM_B_CHORD);
        redraw();
        dump("play_chord_page");
        press(AM_B_GLOBE);
        /* CHORD, BLOCK: 3 notes at once on ARBI KEYS, ended at the release */
        am.kx.feel = AM_FL_BLOCK;
        nsent = 0;
        KEY(12, 100);
        CHECK(nsent == 0);                              /* (started by the poll) */
        run_ms(5);
        CHECK(nsent == 3 && ST(0) == 0x90 && D1(0) == 60 && D1(1) == 64 && D1(2) == 67 && D2(0) == 100 &&
              ((sent[0] >> 4) & 15u) == AM_CBL_KEYS);
        {
            char b[40] = "";
            am_held_chord(b);
            CHECK(!strcmp(b, "C"));
            am_kx_label(b, sizeof b, 0);
            CHECK(!strcmp(b, "C BLOCK"));
        }
        redraw();
        dump("play_chord_held");
        KEY(12, 0);
        CHECK(nsent == 6 && D1(3) == 60 && D1(4) == 64 && D1(5) == 67 && (ST(3) & 0xF0u) == 0x80u);
        /* STRUM UP: 25 ms apart; let go at 30 ms: the third never starts */
        am.kx.feel = AM_FL_UP;
        nsent = 0;
        KEY(14, 90);                                    /* D: D F# A */
        run_ms(5);
        CHECK(nsent == 1 && D1(0) == 62);
        run_ms(15);
        CHECK(nsent == 1);                              /* (20 ms: not yet) */
        run_ms(5);
        CHECK(nsent == 2 && D1(1) == 66);
        KEY(14, 0);
        run_ms(100);
        CHECK(BALANCED(0) && nsent == 4);
        /* STRUM DOWN high to low; HUMANIZE: every note ended */
        am.kx.feel = AM_FL_DOWN;
        nsent = 0;
        KEY(12, 100); run_ms(60);
        CHECK(nsent == 3 && D1(0) == 67 && D1(2) == 60);
        KEY(12, 0);
        am.kx.feel = AM_FL_HUMH;
        nsent = 0;
        for (int t = 0; t < 20; t++) { KEY(12 + t % 5, 100); run_ms(10); KEY(12 + t % 5, 0); run_ms(5); }
        run_ms(100);
        COUNT_NOTES(0);
        CHECK(ons == offs && ons > 0 && BALANCED(0));
        /* CHORD off while a chord is held: the notes it started end at the release */
        am.kx.feel = AM_FL_BLOCK;
        nsent = 0;
        KEY(12, 100); run_ms(5);
        press(AM_B_CHORD);
        CHECK(!am.kx.on);
        KEY(12, 0);
        CHECK(nsent == 6 && D1(3) == 60 && D1(5) == 67 && BALANCED(0));
        press(AM_B_CHORD);
        /* the pads in CHORD: types latched (again: DIATONIC; MIN held: MIN7), feels; no notes */
        nsent = 0;
        ev(AM_EV_PAD, 15, 100); ev(AM_EV_PAD, 15, 0);
        CHECK(am.kx.ctype == AM_CT_MAJ7 && nsent == 0);
        ev(AM_EV_PAD, 15, 100); ev(AM_EV_PAD, 15, 0);
        CHECK(am.kx.ctype == AM_CT_DIA);
        ev(AM_EV_PAD, 9, 100); ev(AM_EV_PAD, 9, 0);
        CHECK(am.kx.ctype == AM_CT_MIN);
        ev(AM_EV_PAD, 9, 100); run_ms(450);
        CHECK(am.kx.ctype == AM_CT_MIN7);
        ev(AM_EV_PAD, 9, 0);
        CHECK(am.kx.ctype == AM_CT_MIN7);
        ev(AM_EV_PAD, 3, 100); ev(AM_EV_PAD, 3, 0);
        CHECK(am.kx.feel == AM_FL_UPSLOW && nsent == 0);
        frame();
        CHECK(padled_rgb[3] != 0 && padled_rgb[9] == 0xFFFFFFu && padled_rgb[8] != padled_rgb[9]);
        ev(AM_EV_PAD, 0, 100); ev(AM_EV_PAD, 0, 0);
        ev(AM_EV_PAD, 8, 100); ev(AM_EV_PAD, 8, 0);
        CHECK(am.kx.feel == AM_FL_BLOCK && am.kx.ctype == AM_CT_MAJ);
        press(AM_B_CHORD);                              /* (CHORD off: the pads play notes again) */
        nsent = 0;
        ev(AM_EV_PAD, 8, 100); ev(AM_EV_PAD, 8, 0);
        CHECK(nsent == 2 && D1(0) == 36);
        /* the arp, its own tempo: UP, 1/16 at 120 BPM (125 ms), gate 50 % */
        press(AM_B_ARP);
        CHECK(am.kx.on == AM_KXO_ARP && am.kx.arp == AM_AR_UP);
        nsent = 0;
        KEY(16, 100);                                   /* E, then C */
        KEY(12, 90);
        CHECK(nsent == 0);
        {
            uint32_t t0 = fm1_ms, on_t[8], on_n[8], k = 0, off_t = 0;
            for (int s = 0; s < 120; s++) {
                uint32_t b = nsent;
                fm1_ms += 5; am_pers_poll();
                for (uint32_t i = b; i < nsent; i++) {
                    if (ST(i) == 0x90 && k < 8) { on_t[k] = fm1_ms - t0; on_n[k++] = D1(i); }
                    if (ST(i) == 0x80 && !off_t) off_t = fm1_ms - t0;
                }
            }
            CHECK(k == 5 && on_n[0] == 60 && on_n[1] == 64 && on_n[2] == 60 && on_n[3] == 64 && on_n[4] == 60);
            CHECK(on_t[0] == 5 && on_t[1] >= 125 && on_t[1] <= 135 && on_t[4] >= 500 && on_t[4] <= 510);
            CHECK(off_t >= 65 && off_t <= 75);
        }
        KEY(16, 0);
        KEY(12, 0);
        run_ms(200);
        CHECK(BALANCED(0) && am.apool_n == 0 && am.anote == 0);
        /* LATCH: let go, it goes on; a new hold replaces the notes; LATCH off: they go */
        am.kx.latch = 1;
        nsent = 0;
        KEY(12, 100); KEY(12, 0);
        run_ms(300);
        COUNT_NOTES(0);
        CHECK(ons >= 2 && am.apool_n == 1);
        KEY(19, 100); KEY(19, 0);                       /* G alone */
        CHECK(am.apool_n == 1 && am.apool[0][0] == 67);
        KEY(16, 100);
        KEY(17, 100);                                   /* (E and F held together: both) */
        KEY(16, 0); KEY(17, 0);
        CHECK(am.apool_n == 2);
        HOLD(AM_B_ARP);
        fm1_ms += 300; ev(AM_EV_ENC, 4, -1);            /* LATCH off on the ARP page */
        CHECK(am.kx.latch == 0 && am.apool_n == 0);
        press(AM_B_GLOBE);
        run_ms(200);
        CHECK(BALANCED(0) && am.anote == 0);
        /* MIDI clock: steps on the ticks (1/16: 6), from START; its length from the ticks' spacing */
        nsent = 0;
        KEY(12, 100); KEY(16, 100);
        in[0] = 0xFA; am_pers_rx_cable(in, 0);
        {
            int ok = 1, steps = 0;
            for (int t = 0; t < 24; t++) {
                uint32_t b = nsent;
                in[0] = 0xF8;
                am_pers_rx_cable(in, 0);
                for (uint32_t i = b; i < nsent; i++)
                    if (ST(i) == 0x90) { steps++; ok &= t % 6 == 0; }
                for (int m = 0; m < 4; m++) { fm1_ms += 5; am_pers_poll(); }   /* (20 ms a tick: 125 BPM) */
            }
            CHECK(ok && steps == 4 && am_clk_on() && am.clk_iv16 == 320u);
        }
        {
            char b[40] = "";
            am_kx_label(b, sizeof b, 0);
            CHECK(!strcmp(b, "ARP 1/16"));
        }
        HOLD(AM_B_ARP);
        redraw();
        dump("play_arp_sync");
        press(AM_B_GLOBE);
        in[0] = 0xFC; am_pers_rx_cable(in, 0);          /* stopped: its own tempo again */
        CHECK(!am_clk_on());
        nsent = 0;
        run_ms(260);
        COUNT_NOTES(0);
        CHECK(ons == 3);                                /* (0, 125, 250 ms) */
        KEY(12, 0); KEY(16, 0);
        run_ms(200);
        /* the arp over a CHORD: the chord's notes, UP over 2 octaves */
        press(AM_B_CHORD);
        am.kx.ctype = AM_CT_MAJ;
        am.kx.aoct = 2;
        nsent = 0;
        KEY(12, 100);
        {
            uint32_t k = 0, on_n[8];
            for (int s = 0; s < 160; s++) {
                uint32_t b = nsent;
                fm1_ms += 5; am_pers_poll();
                for (uint32_t i = b; i < nsent; i++)
                    if (ST(i) == 0x90 && k < 8) on_n[k++] = D1(i);
            }
            CHECK(k == 7 && on_n[0] == 60 && on_n[1] == 64 && on_n[2] == 67 && on_n[3] == 72 && on_n[5] == 79 && on_n[6] == 60);
        }
        {
            char b[40] = "";
            am_kx_label(b, sizeof b, 0);
            CHECK(!strcmp(b, "C ARP 1/16"));
        }
        /* the arp switched off while held: its note ends, the key then plays nothing */
        press(AM_B_ARP);
        CHECK(!(am.kx.on & AM_KXO_ARP) && am.anote == 0 && am.apool_n == 0);
        KEY(12, 0);
        run_ms(50);
        CHECK(BALANCED(0));
        am.kx.aoct = 1;
        /* NOTE REPEAT on a key: own tempo 1/16 at 120 BPM, gate 50 %: on at 0, off at ~62, on at 125 ... */
        press(AM_B_CHORD);                              /* (CHORD off) */
        press(AM_B_NOTE_REPEAT);
        CHECK(am.kx.on == AM_KXO_RPT);
        nsent = 0;
        KEY(12, 100);
        {
            uint32_t t0 = fm1_ms, on_t[8], k = 0, off_t[8], j = 0;
            for (int s = 0; s < 80; s++) {
                uint32_t b = nsent;
                fm1_ms += 5; am_pers_poll();
                for (uint32_t i = b; i < nsent; i++) {
                    if (ST(i) == 0x90 && D2(i) && k < 8) on_t[k++] = fm1_ms - t0;
                    if (ST(i) == 0x80 && j < 8) off_t[j++] = fm1_ms - t0;
                }
            }
            CHECK(nsent > 0 && D1(0) == 60 && k == 3 && on_t[0] >= 125 && on_t[0] <= 135 && on_t[1] >= 250 &&
                  on_t[1] <= 260 && j == 3 && off_t[0] >= 60 && off_t[0] <= 70);
        }
        KEY(12, 0);                                     /* (released while its gate is closed: no second off) */
        run_ms(100);
        CHECK(BALANCED(0) && !am.krpt_off);
        /* NOTE REPEAT on a chord: all its notes again each step */
        press(AM_B_CHORD);
        nsent = 0;
        KEY(12, 100);
        run_ms(140);
        COUNT_NOTES(0);
        CHECK(ons == 6 && offs == 3);
        {
            char b[40] = "";
            am_kx_label(b, sizeof b, 0);
            CHECK(!strcmp(b, "C BLOCK RPT 1/16"));
        }
        HOLD(AM_B_NOTE_REPEAT);
        redraw();
        dump("play_repeat_chord");
        press(AM_B_GLOBE);
        KEY(12, 0);
        run_ms(50);
        CHECK(BALANCED(0));
        /* NOTE REPEAT on a pad: its pressure the velocity */
        press(AM_B_CHORD);
        nsent = 0;
        ev(AM_EV_PAD, 8, 100);
        run_ms(70);                                     /* (the gate closes) */
        fm1_in.pad_press[8] = 40;
        run_ms(70);
        {
            int found = 0;
            for (uint32_t i = 0; i < nsent; i++)
                if (ST(i) == 0x99 && D2(i) == 40 && D1(i) == 36) found = 1;
            CHECK(found);
        }
        fm1_in.pad_press[8] = 0;
        ev(AM_EV_PAD, 8, 0);
        run_ms(50);
        CHECK(BALANCED(0) && !am.prpt_off);
        /* ARP and NOTE REPEAT at once: the arp wins, repeat paused ("(RPT)"); arp off: repeat again */
        press(AM_B_ARP);
        CHECK(am.kx.on == (AM_KXO_ARP | AM_KXO_RPT) && !AM_KX_RPT());
        {
            char b[40] = "";
            am_kx_label(b, sizeof b, 0);
            CHECK(!strcmp(b, "ARP 1/16 (RPT)"));
        }
        nsent = 0;
        KEY(12, 100); KEY(16, 100);
        run_ms(300);
        COUNT_NOTES(0);
        CHECK(ons == 3);                                /* (the arp's steps only: 0, 125, 250) */
        press(AM_B_ARP);                                /* arp off: its note ends; held keys play nothing */
        run_ms(300);
        KEY(12, 0); KEY(16, 0);
        run_ms(100);
        CHECK(BALANCED(0));
        /* repeat switched off while its gate holds a note off: the note sounds again (then ends at the release) */
        nsent = 0;
        KEY(12, 100);
        run_ms(200);                                    /* (on 0, off ~62, on 125, off ~187) */
        CHECK(am.krpt_off != 0);
        press(AM_B_NOTE_REPEAT);
        CHECK(!am.krpt_off);
        KEY(12, 0);
        run_ms(50);
        CHECK(BALANCED(0));
        /* repeat on MIDI clock: a step every 6 ticks */
        press(AM_B_NOTE_REPEAT);
        nsent = 0;
        KEY(12, 100);
        in[0] = 0xFA; am_pers_rx_cable(in, 0);
        {
            int ons_ = 0;
            for (int t = 0; t < 24; t++) {
                uint32_t b = nsent;
                in[0] = 0xF8;
                am_pers_rx_cable(in, 0);
                for (uint32_t i = b; i < nsent; i++)
                    if (ST(i) == 0x90 && D2(i)) ons_++;
                for (int m = 0; m < 4; m++) { fm1_ms += 5; am_pers_poll(); }
            }
            CHECK(ons_ == 4);
        }
        in[0] = 0xFC; am_pers_rx_cable(in, 0);
        KEY(12, 0);
        run_ms(50);
        CHECK(BALANCED(0));
        press(AM_B_NOTE_REPEAT);
        /* DAW MODE while a chord is held: every note ended; the play buttons are DAW MODE's there */
        press(AM_B_CHORD);
        nsent = 0;
        KEY(12, 100); run_ms(5);
        am_pers_set(AM_P_MCU);
        CHECK(BALANCED(0));
        press(AM_B_ARP);
        HOLD(AM_B_SCALE);
        CHECK(am.page != AM_PG_KEYS && (am.kx.on & AM_KXO_ARP) == 0);
        nsent = 0;
        KEY(12, 100); run_ms(5); KEY(12, 0);
        CHECK(nsent == 2);                              /* (DAW MODE's keybed: plain notes) */
        am_pers_set(AM_P_DUMB);
        /* the editor: KEYBED part 3 (15 bytes) both ways */
        am_vq_r = am_vq_w;
        {
            uint8_t *q_ = am_vr[am_vr_w % AM_VR];
            am_kx_t y;
            am_kx_defaults(&y);
            y.on = AM_KXO_CHORD | AM_KXO_RPT; y.ctype = AM_CT_SUS4; y.feel = AM_FL_HARP; y.arp = AM_AR_PLAYED; y.bpm = 99;
            y.rrate = AM_RT_8T;
            memset(q_, 0, AM_VH_N);
            q_[0] = AM_VH_KEYBED; q_[2] = 3;
            memcpy(q_ + 3, &y, AM_KX_WIRE);
            am_vr_w++;
            am_pers_poll();
            CHECK(am.kx.ctype == AM_CT_SUS4 && am.kx.feel == AM_FL_HARP && am.kx.arp == AM_AR_PLAYED && am.kx.bpm == 99 &&
                  am.kx.on == (AM_KXO_CHORD | AM_KXO_RPT) && am.kx.rrate == AM_RT_8T);
            q_ = am_vr[am_vr_w % AM_VR];                 /* (not valid: left as it was) */
            memset(q_, 0, AM_VH_N);
            q_[0] = AM_VH_KEYBED; q_[2] = 3;
            memcpy(q_ + 3, &y, AM_KX_WIRE);
            q_[3 + 11] = 250;                           /* (BPM 250) */
            am_vr_w++;
            am_pers_poll();
            CHECK(am.kx.bpm == 99);
            CHECK(am_kb_pack(3, q) == 17 && q[16] == 0x80 && q[0] == 3 && q[1] == (AM_KXO_CHORD | AM_KXO_RPT) && q[2] == AM_CT_SUS4 &&
                  q[12] == 99 && q[13] == AM_RT_8T);
        }
        HELPER(AM_VH_CTRL_GET, 4, 0, 0);
        {
            int got = 0;
            for (int p = 0; p < 10; p++) {
                for (uint32_t k = 0; k < VQN(); k++)
                    if (VQ(k)[0] == AM_VH_KEYBED_UP && VQ(k)[2] == 3) got = VQ(k)[3] == (AM_KXO_CHORD | AM_KXO_RPT) && VQ(k)[14] == 99;
                am_vq_r = am_vq_w;
                fm1_ms += 5;
                am_pers_poll();
            }
            CHECK(got);
        }
        /* record v10: a v9 record migrates (the keybed kept, the play buttons off at their defaults); a bad one is not
         * taken */
        run_ms(3100);
        {
            am_rec_t r = am_st.cur;
            CHECK(r.kx.bpm == 99 && am_rec_valid(&r));
            memset(nor, 0xFF, sizeof nor);
            r.ver = 9;
            r.mkproto &= 1u;                            /* (a v9 record: MCU / HUI only) */
            memset(&r.kx, 0, sizeof r.kx);
            r.kb.root = 5;
            r.seq = 80;
            r.crc = am_crc32(&r, AM_ST_REC - 4u);
            CHECK(!am_rec_valid(&r) && am_rec_v45_valid(&r, 9u));
            memcpy(nor, &r, sizeof r);
            boot();
            CHECK(am_st.slot == -1 && am_st.cur.ver == AM_ST_VER && am.kb.root == 5 && am.kx.bpm == 120 &&
                  am.kx.on == 0 && am_kx_ok(&am.kx));
            r.ver = 10; r.kx.gate = 3; r.crc = am_crc32(&r, AM_ST_REC - 4u);
            CHECK(!am_rec_valid(&r));
        }
#undef ST
#undef D1
#undef D2
#undef COUNT_NOTES
#undef BALANCED
#undef KEY
#undef HOLD
#undef NOTES
#undef HAS
    }
    /* the other screens: boot, FM1 REMOTE (not linked / linked), DAW */
    lcd_fill(0, 0, 240, 240, T_BG);
    am_ui_boot();
    dump("boot");
    boot();
    am_pers_set(AM_P_REMOTE);
    am.msg_ms = 0;
    redraw();
    dump("remote_nolink");
    {
        uint8_t fr[5 + 42 + 116], *q = fr + 5;
        const char *L[4] = {"CUTOFF", "RESO", "ATTACK", "RELEASE"}, *V[4] = {"2.4", "35", "12", "800"};
        const char *U[4] = {"kHz", "%", "ms", "ms"};
        int R[4] = {600, 350, 120, 800};
        memset(fr, 0, sizeof fr);
        fr[0] = 0x7D; fr[1] = 0x46; fr[2] = 0x4C; fr[3] = 0x54; fr[4] = 7;
        q[13] = 1;
        memcpy(q + 18, "WARM PAD", 8);
        memcpy(q + 34, "ANALOG", 6);
        for (int i = 0; i < 4; i++) {
            uint8_t *c = q + 42 + 29 * i;
            memcpy(c, L[i], strlen(L[i])); memcpy(c + 10, V[i], strlen(V[i])); memcpy(c + 20, U[i], strlen(U[i]));
            c[26] = (uint8_t)((R[i] + 1) & 127); c[27] = (uint8_t)((R[i] + 1) >> 7);
        }
        am_pers_rx_sysex(fr, sizeof fr);
    }

    /* ===== stage 2p: the PATCH pages ===== */
    {
#define HQN() (am_hq_w - am_hq_r)
#define HQ(i) (am_hq[(am_hq_r + (i)) % AM_HQ])
#define PKT(i) sent[i]
#ifndef CBL
#define CBL(i) ((sent[i] >> 4) & 15u)
#endif
#define PST(i) ((sent[i] >> 8) & 0xFFu)
#define PD1(i) ((sent[i] >> 16) & 0xFFu)
#define PD2(i) ((sent[i] >> 24) & 0xFFu)
        uint8_t m[AM_VH_N];
        legacy_ports = 1;
        memset(pnor, 0xFF, sizeof pnor);
        memset(snor, 0xFF, sizeof snor);
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        CHECK(apt.sec[1] == -1 && apt.sec[2] == -1 && !apt.st_ok && !am_pp_page_used(0) && apt.page == 0);
        CHECK(sizeof apt.pg == 3968u && sizeof apt.pool == 3072u && sizeof apt.st == 3072u);
        /* the link up: the info goes with the rest */
        am_vq_r = am_vq_w;
        HELPER(AM_VH_PING, 1, 0, 0);
        {
            int info = 0;
            for (uint32_t k = 0; k < VQN(); k++)
                if (VQ(k)[0] == AM_VH_PP_INFO_UP) {
                    uint32_t c = am_pp_st_crc();
                    info = VQ(k)[3] == 0 && VQ(k)[4] == (c & 0xFFu) && VQ(k)[9] == AM_PP_VER;
                }
            CHECK(info);
        }
        /* the editor sets page 1: pads 1-4, the knobs, sequence 0 */
#define SEND(...) do { static const uint8_t z_[] = {__VA_ARGS__}; memset(m, 0, sizeof m); memcpy(m, z_, sizeof z_); \
                       memcpy(am_vr[am_vr_w % AM_VR], m, AM_VH_N); am_vr_w++; am_pers_poll(); } while (0)
        am_vq_r = am_vq_w;
        SEND(AM_VH_PP_PADS, 0, 0, 0, 4,
             AM_PK_CC, 0x10 | 2, 20, 127, 0, 0, 0, 0, 0, 0, 0, 0,            /* P1 CC 20 127 / 0, ch 3, ARBI KEYS */
             AM_PK_KEY, 0, 0x01, 0x06, 0, 0, 0, 0, 0, 0, 0, 0,                /* P2 CTRL+C */
             AM_PK_TEXT, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0,                     /* P3 the string in sequence 0 */
             AM_PK_CLICK, AM_PC_POINT, 0, 0, 0, 0, 0x00, 0x40, 0x00, 0x20, 0, 0);   /* P4 a click at 16384, 8192 */
        CHECK(apt.pg[0].pad[0].t == AM_PK_CC && apt.pg[0].pad[1].b == 0x06 && apt.pg[0].pad[3].x[1] == 0x40 && apt.sets == 1);
        CHECK(VQN() >= 1 && VQ(0)[0] == AM_VH_PP_PADS_UP && VQ(0)[2] == 0 && VQ(0)[3] == 0 && VQ(0)[5] == AM_PK_CC &&
              VQ(0)[5 + 12] == AM_PK_KEY);              /* (back as kept) */
        SEND(AM_VH_PP_KNOBS, 0, 0,
             AM_KT_CC, 0x20, 30, 0, 0, 0, 0,                                   /* K1 CC 30 on both ports */
             AM_KT_MOUSE, 0, AM_KA_X, 4, 0, 0, 0,                              /* K2 the pointer X, 4 a detent */
             AM_KT_CWMIDI, 0, 40, 127, 41, 1, 0,                               /* K3 CW CC 40 = 127, CCW CC 41 = 1 */
             AM_KT_CWKEY, 0, 0, 0x4F, 0, 0x50, 0,                              /* K4 RIGHT / LEFT */
             0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
        CHECK(apt.pg[0].knob[1].t == AM_KT_MOUSE && apt.pg[0].knob[3].d == 0x50);
        SEND(AM_VH_PP_SEQ, 0, 0,
             AM_SO_CHAR, 'H', 0, AM_SO_CHAR, 'i', 0, AM_SO_DELAY, 100, 0, AM_SO_KEY, 0, 0x28, AM_SO_CC, 50, 64,
             AM_SO_NEXT, 1, 0);
        SEND(AM_VH_PP_SEQ, 0, 1, AM_SO_CHAR, '!', 0);
        CHECK(apt.pool[0][0].op == AM_SO_CHAR && apt.pool[0][5].op == AM_SO_NEXT && apt.pool[1][0].a == '!');
        /* refused: a pad of no kind, a knob's mouse speed 0, a step's NEXT past the pool: kept as they were */
        {
            uint32_t r0 = apt.refused;
            SEND(AM_VH_PP_PADS, 0, 0, 0, 1, 40, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
            SEND(AM_VH_PP_KNOBS, 0, 0, AM_KT_MOUSE, 0, AM_KA_X, 0, 0, 0, 0);
            SEND(AM_VH_PP_SEQ, 0, 2, AM_SO_NEXT, 64, 0);
            SEND(AM_VH_PP_PADS, 0, 0, 14, 4, AM_PK_CC, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0);   /* (past pad 16) */
            CHECK(apt.refused == r0 + 4 && apt.pg[0].pad[0].t == AM_PK_CC && apt.pg[0].knob[0].t == AM_KT_CC &&
                  apt.pool[2][0].op == AM_SO_END);
        }
        /* titles: page 1's name (the titles record), P1 "VOL UP", K1 "CUTOFF" */
        SEND(AM_VH_TITLES, 0, AM_TK_PPAGE, 0, 1, 'E', 'D', 'I', 'T', 0);
        SEND(AM_VH_PP_STITLES, 0, 0, 0, 1, 'v', 'o', 'l', ' ', 'u', 'p', 0, 0);
        SEND(AM_VH_PP_STITLES, 0, 16, 0, 1, 'C', 'U', 'T', 'O', 'F', 'F', '#', 0);
        {
            char t[9];
            am_pp_title(0, 0, t);
            CHECK(strcmp(t, "VOL UP") == 0 && strcmp(am_tt.ppage[0], "EDIT") == 0);
            am_pp_title(0, 16, t);
            CHECK(strcmp(t, "CUTOFF") == 0);            /* (8 A-Z 0-9 space: '#' a space, trailing dropped) */
        }
        /* saved 1 s later: PAGES and POOL in two of the three sectors, the titles in theirs */
        pnor_progs = snor_progs = 0;
        run_ms(1100);
        CHECK(pnor_progs == 2 && snor_progs == 1 && apt.sec[1] >= 0 && apt.sec[2] >= 0 && apt.sec[1] != apt.sec[2] &&
              apt.st_ok && apt.fails == 0);
        /* PATCH tapped on the knob page: the PATCH page (page 1) */
        am_vq_r = am_vq_w;
        press(AM_B_PATCH);
        CHECK(am.page == AM_PG_PATCH && apt.page == 0 && am.pret == AM_PG_KNOBS);
        {
            char t[16];
            am_card_t c[8];
            am_pers_title(t, sizeof t);
            CHECK(strcmp(t, "PATCH 1") == 0);
            am_pers_cards(c);
            CHECK(strcmp(c[0].title, "CUTOFF") == 0 && strcmp(c[0].val, "CC30") == 0 && strcmp(c[1].val, "MOUSE X") == 0 &&
                  strcmp(c[3].val, "RIGHT") == 0 && c[4].dim && !c[0].dim);
        }
        redraw();
        dump("patch_page");
        /* the screen: two short knob rows (K1 at y 23), the 16 pads under them 4 x 4 (card x 3 + 59 c, y 67 + 38 r,
         * 57 x 35, rounded): P1 in its LED colour to its edge, P6 and P9 (empty) dark inside a grey ring, nothing framed */
#define PPE(p) fb[(67 + 38 * ((p) / 4) + 17) * 240 + 3 + 59 * ((p) % 4)]       /* a pad card's left edge (mid height) */
#define PPI(p) fb[(67 + 38 * ((p) / 4) + 17) * 240 + 6 + 59 * ((p) % 4)]       /* .. 3 px inside it */
        {
            uint8_t c0[3];
            am_pp_pad_led(0, c0);
            CHECK(PPE(0) == RGB(c0[0], c0[1], c0[2]) && PPI(0) == RGB(c0[0], c0[1], c0[2]) && PPI(5) == T_SURF &&
                  PPE(5) == RGB(120, 120, 124) && PPI(8) == T_SURF && fb[25 * 240 + 4] == T_SURF);
            CHECK(strcmp(am_pp_foot(), "PATCH: NEXT  KNOB/FADER BANK: BACK") == 0);   /* (the strip's lines: the footer) */
        }
        /* P1: CC 20 127 on ARBI KEYS ch 3; let go: 0 */
        nsent = 0;
        ev(AM_EV_PAD, 0, 100);
        CHECK(nsent == 1 && CBL(0) == AM_CBL_KEYS && PST(0) == 0xB2 && PD1(0) == 20 && PD2(0) == 127);
        frame();                                        /* (only what changed: P1 white while held, framed) */
        CHECK(PPI(0) == RGB(240, 240, 240) && PPE(0) == RGB(250, 250, 250) && apt.lastp == 1);
        CHECK(strncmp(apt.last, "P1 VOL UP  CC 20", 16) == 0 && am_pp_foot() == apt.last);   /* (in the footer, 3 s) */
        ev(AM_EV_PAD, 0, 0);
        CHECK(nsent == 2 && PD2(1) == 0);
        /* P2: CTRL+C held while the pad is (keyboard report 3), let go: up */
        am_hq_r = am_hq_w;
        ev(AM_EV_PAD, 1, 100);
        CHECK(HQN() == 1 && HQ(0)[0] == 3 && HQ(0)[1] == 0x01 && HQ(0)[2] == 0x06 && HQ(0)[3] == 0);
        ev(AM_EV_PAD, 1, 0);
        CHECK(HQN() == 2 && HQ(1)[0] == 3 && HQ(1)[1] == 0 && HQ(1)[2] == 0);
        /* P4: the pointer to its point, LEFT down while held (absolute report 4) */
        am_hq_r = am_hq_w;
        ev(AM_EV_PAD, 3, 100);
        CHECK(HQN() == 1 && HQ(0)[0] == 4 && HQ(0)[1] == 1 && (HQ(0)[2] | HQ(0)[3] << 8) == 16384 &&
              (HQ(0)[4] | HQ(0)[5] << 8) == 8192);
        ev(AM_EV_PAD, 3, 0);
        CHECK(HQN() == 2 && HQ(1)[0] == 4 && HQ(1)[1] == 0 && (HQ(1)[2] | HQ(1)[3] << 8) == 16384);
        /* P3: "Hi", 100 ms, ENTER, CC 50 64, then sequence 1's "!" (US layout: shifted keys); typed as a hand would:
         * a character or a tap, then AM_PP_TYPE_MS before the next step */
        am_hq_r = am_hq_w;
        nsent = 0;
        ev(AM_EV_PAD, 2, 100);
        ev(AM_EV_PAD, 2, 0);
        fm1_ms += 1; am_pers_poll();
        CHECK(HQN() == 2 && HQ(0)[1] == 0x02 && HQ(0)[2] == 0x0B && HQ(1)[2] == 0);   /* H (shifted), then a pause */
        run_ms(AM_PP_TYPE_MS - 5u);
        CHECK(HQN() == 2);
        run_ms(10);
        CHECK(HQN() == 4 && HQ(2)[1] == 0 && HQ(2)[2] == 0x0C);                       /* i */
        run_ms(60);
        CHECK(HQN() == 4 && nsent == 0);                /* (the delay) */
        run_ms(60);
        CHECK(HQN() == 6 && HQ(4)[2] == 0x28 && nsent == 0);                          /* ENTER, then a pause */
        run_ms(AM_PP_TYPE_MS + 5u);
        CHECK(HQN() == 8 && nsent == 1 && PST(0) == 0xB0 && PD1(0) == 50 && HQ(6)[1] == 0x02 && HQ(6)[2] == 0x1E);
        run_ms(AM_PP_TYPE_MS + 5u);                     /* ("!": its pause, then the end) */
        CHECK(!apt.run[0].on);
        /* the knobs: K1 CC 30 (both ports), K2 the pointer, K3 CW / CCW CCs, K4 RIGHT / LEFT tapped */
        nsent = 0;
        am_hq_r = am_hq_w;
        turn(0, 3, 100);
        CHECK(nsent == 6 && CBL(0) == AM_CBL_MIDI && CBL(1) == AM_CBL_KEYS && PD1(0) == 30 && PD2(0) == 1 && PD2(5) == 3 &&
              apt.kv[0][0] == 3);
        am_hq_r = am_hq_w;
        amm.curve = AM_MC_NORMAL;
        turn(1, 2, 200);                                /* (slow: 1 px a detent; fast: NORMAL's 16 x speed 4 / 8) */
        CHECK(HQN() == 2 && HQ(0)[0] == 1 && (int8_t)HQ(0)[2] == 1 && HQ(0)[3] == 0 && (int8_t)HQ(1)[2] == 1);
        am_hq_r = am_hq_w;
        turn(1, 2, 10);
        CHECK(HQN() == 2 && (int8_t)HQ(0)[2] == 8 && (int8_t)HQ(1)[2] == 8);
        am_hq_r = am_hq_w;
        turn(1, -1, 10);                                /* (the other way: slow again) */
        CHECK(HQN() == 1 && (int8_t)HQ(0)[2] == -1);
        nsent = 0;
        turn(2, -2, 100);
        CHECK(nsent == 2 && PD1(0) == 41 && PD2(0) == 1);
        am_hq_r = am_hq_w;
        turn(3, 1, 100);
        CHECK(HQN() == 2 && HQ(0)[0] == 3 && HQ(0)[2] == 0x4F && HQ(1)[2] == 0);
        /* a knob turned: no view over the page, its card only; the pads and the footer stay */
        redraw();
        turn(0, 1, 100);
        frame();
        CHECK(PPI(5) == T_SURF && PPE(5) == RGB(120, 120, 124) && fb[25 * 240 + 4] != T_BG && fb[230 * 240 + 5] == UX_BAND);
        /* PATCH + OCT+: the 2 x 4 knob cards of the main page under the header, the 16 pads small under them (two rows
         * of 8, y 192 and 216; no strip, no footer); PATCH + OCT-: the page again. OCT+ / OCT- alone: the octave */
        {
            static uint16_t snap[240 * 240];
            int8_t o0 = am.oct;
            uint32_t g0;
            uint8_t cc[3] = {0xB0, 20, 99};
            ev(AM_EV_BTN, AM_B_PATCH, 1);
            press(AM_B_OCT_UP);
            ev(AM_EV_BTN, AM_B_PATCH, 0);
            CHECK(apt.kgrid == 1 && am.page == AM_PG_PATCH && am.oct == o0 && !apt.dn && apt.page == 0);
            frame();
            CHECK(fb[2 * 240 + 2] != T_BG && fb[(22 + 85) * 240 + 5] == T_LINE && fb[(22 + 54) * 240 + 3] == T_LINE &&
                  fb[230 * 240 + 5] != UX_BAND && fb[(192 + 11) * 240 + 3] != T_BG && fb[(216 + 11) * 240 + 3] != T_BG &&
                  fb[(192 + 11) * 240 + 31] == T_BG && fb[238 * 240 + 5] == T_BG && am_kg_ok == 0xFF && am_kgp_ok == 3);
            dump("patch_knobs_pads");
            g0 = am_kg_drawn;                           /* a turn: that card alone, nothing cleared */
            turn(0, 1, 30);
            lcd_px = lcd_fills = 0;
            frame();
            CHECK(am_kg_drawn == g0 + 1 && lcd_fills == 0 && lcd_px == 57u * 84u && am_kg_shown[0].kind == AM_CK_KNOB &&
                  am_kg_shown[0].ratio == apt.kv[0][0] * 1000 / 127);
            frame();                                    /* nothing changed: nothing drawn */
            CHECK(am_kg_drawn == g0 + 1);
            am_pers_rx_cable(cc, AM_CBL_MIDI);          /* (the DAW's feedback for MIDI CTRL's K1: not this page's) */
            frame();
            CHECK(am_kg_drawn == g0 + 1);
            {   /* a pad pressed: its row of pads only (lit while held), no card */
                uint32_t p0;
                apt.lastp = 0;                          /* (pad 10 empty: the press frames it white, pressed last) */
                am.dirty |= AM_D_PADS;
                frame();
                p0 = am_kgp_drawn;
                ev(AM_EV_PAD, 9, 100);
                frame();
                CHECK(am_kgp_drawn == p0 + 1 && am_kg_drawn == g0 + 1);
                dump("patch_knobs_pad_held");
                ev(AM_EV_PAD, 9, 0);
                frame();
            }
            memcpy(snap, fb, sizeof snap);
            redraw();                                   /* (the whole screen again: the same pixels) */
            CHECK(memcmp(snap + 22 * 240, fb + 22 * 240, sizeof snap - 22 * 240 * sizeof snap[0]) == 0);
            press(AM_B_OCT_UP);                         /* alone: the octave */
            CHECK(apt.kgrid == 1 && am.oct == o0 + 1);
            press(AM_B_OCT_DN);
            CHECK(am.oct == o0);
            press(AM_B_RIGHT);                          /* < >: the pages, still the knobs alone */
            frame();
            CHECK(apt.page == 1 && apt.kgrid == 1 && fb[230 * 240 + 5] != UX_BAND);
            press(AM_B_LEFT);
            frame();
            ev(AM_EV_BTN, AM_B_PATCH, 1);
            press(AM_B_OCT_DN);
            ev(AM_EV_BTN, AM_B_PATCH, 0);
            CHECK(apt.kgrid == 0 && am.oct == o0 && apt.page == 0);
            frame();
            CHECK(PPI(5) == T_SURF && PPE(5) == RGB(120, 120, 124) && fb[230 * 240 + 5] == UX_BAND);
            am_page_to(AM_PG_KNOBS);                    /* from another page: PATCH, the knobs alone */
            ev(AM_EV_BTN, AM_B_PATCH, 1);
            press(AM_B_OCT_UP);
            ev(AM_EV_BTN, AM_B_PATCH, 0);
            CHECK(am.page == AM_PG_PATCH && apt.kgrid == 1 && am.oct == o0);
            ev(AM_EV_BTN, AM_B_PATCH, 1);
            press(AM_B_OCT_DN);
            ev(AM_EV_BTN, AM_B_PATCH, 0);
            CHECK(am.page == AM_PG_PATCH && apt.kgrid == 0);
            frame();
        }
        /* the pads lit: set ones in their colour, empty ones dark; a held one white */
        redraw();
        CHECK(padled_rgb[0] != 0 && padled_rgb[5] == 0);
        ev(AM_EV_PAD, 1, 100);
        redraw();
        CHECK(padled_rgb[1] == 0xF0F0F0u);
        CHECK(PPI(1) == RGB(240, 240, 240) && PPE(1) == RGB(250, 250, 250) &&
              PPE(0) != RGB(250, 250, 250));            /* (P2 held and framed; P1 no longer) */
        dump("patch_pads_held");
#undef PPE
#undef PPI
        /* leaving with a key held: let go */
        am_hq_r = am_hq_w;
        press(AM_B_KNOB_BANK);
        CHECK(am.page == AM_PG_KNOBS && HQN() >= 1 && HQ(0)[0] == 3 && HQ(0)[1] == 0 && HQ(0)[2] == 0 && !apt.held);
        /* PATCH held: the map on the pads (page 1 white, a page with something coloured, empty dark) */
        apt.pg[4].pad[0].t = AM_PK_CLICK;
        ev(AM_EV_BTN, AM_B_PATCH, 1);
        redraw();
        CHECK(apt.dn && padled_rgb[0] == 0xDCDCDCu && padled_rgb[4] != 0 && padled_rgb[2] == 0);
        dump("patch_map");
        ev(AM_EV_PAD, 6, 100);                          /* + pad 7: page 7 */
        ev(AM_EV_PAD, 6, 0);
        CHECK(am.page == AM_PG_PATCH && apt.page == 6);
        press(AM_B_RIGHT);                              /* + >: page 8 */
        CHECK(apt.page == 7);
        ev(AM_EV_BTN, AM_B_PATCH, 0);
        CHECK(!apt.dn && am.page == AM_PG_PATCH && apt.page == 7);   /* (used: the release does not step) */
        press(AM_B_PATCH);                              /* a tap on a page: the next with something (page 1) */
        CHECK(apt.page == 0);
        press(AM_B_PATCH);
        CHECK(apt.page == 4);
        press(AM_B_LEFT);                               /* < >: any page */
        CHECK(apt.page == 3);
        press(AM_B_FADER_BANK);
        CHECK(am.page == AM_PG_FADERS);
        press(AM_B_PATCH);                              /* back: the page shown last */
        CHECK(am.page == AM_PG_PATCH && apt.page == 3);
        apt.pg[4].pad[0].t = 0;
        /* a named page: the header */
        apt.page = 0;
        redraw();
        dump("patch_named");
        /* PATCH, PARA and FX: each its own page from the others (PARA: the knob side last shown) */
        press(AM_B_KNOB_BANK);
        CHECK(am.page == AM_PG_KNOBS && am.kmret == AM_PG_KNOBS);
        press(AM_B_PATCH);
        CHECK(am.page == AM_PG_PATCH && apt.page == 0);
        press(AM_B_FX);
        CHECK(am.page == AM_PG_FX && am.fxret == AM_PG_PATCH);
        press(AM_B_FX);                                 /* FX tapped on the FX pages: back to PATCH */
        CHECK(am.page == AM_PG_PATCH && apt.page == 0);
        press(AM_B_FX);
        press(AM_B_PATCH);                              /* PATCH from the FX pages */
        CHECK(am.page == AM_PG_PATCH && apt.page == 0);
        press(AM_B_PARA);                               /* PARA: the knob grid (shown last) */
        CHECK(am.page == AM_PG_KNOBS);
        press(AM_B_PARA);
        CHECK(am.page == AM_PG_MOUSE && am.kmret == AM_PG_MOUSE);
        press(AM_B_PATCH);
        CHECK(am.page == AM_PG_PATCH);
        press(AM_B_PARA);                               /* .. Mouse Mode when that was last */
        CHECK(am.page == AM_PG_MOUSE);
        press(AM_B_FX);
        CHECK(am.page == AM_PG_FX && am.fxret == AM_PG_MOUSE);
        press(AM_B_PATCH);
        press(AM_B_FX);
        press(AM_B_PARA);                               /* the FX pages (from PATCH): PARA the knob side, Mouse */
        CHECK(am.page == AM_PG_MOUSE);
        press(AM_B_PARA);                               /* (Mouse Mode: PARA back to the knobs, as before) */
        CHECK(am.page == AM_PG_KNOBS);
        press(AM_B_FADER_BANK);
        press(AM_B_PATCH);
        press(AM_B_PARA);                               /* (the faders shown last: back to them) */
        CHECK(am.page == AM_PG_FADERS);
        press(AM_B_PATCH);
        CHECK(am.page == AM_PG_PATCH);
        /* the faders play on; SEQ REC does not start learn here */
        nsent = 0;
        ev(AM_EV_FADER, 0, 90);
        fm1_ms += 300;
        ev(AM_EV_FADER, 0, 60);
        press(AM_B_SEQ_REC);
        CHECK(!am.learn && am.page == AM_PG_PATCH);
        /* power cycle: everything back */
        boot();
        CHECK(apt.pg[0].pad[0].t == AM_PK_CC && apt.pg[0].knob[3].b == 0x4F && apt.pool[0][1].a == 'i' && apt.st_ok &&
              strcmp(am_tt.ppage[0], "EDIT") == 0);
        {
            char t[9];
            am_pp_title(0, 16, t);
            CHECK(strcmp(t, "CUTOFF") == 0);
        }
        /* three sectors taking turns: a PAGES save never in the POOL's sector, a cut save leaves the old record */
        {
            int8_t pl = apt.sec[2], pg0 = apt.sec[1];
            apt.pg[1].pad[0].t = AM_PK_MIDDLE;
            CHECK(am_pp_save(AM_PPR_PAGES) == 0 && apt.sec[1] != pl && apt.sec[1] != pg0 && apt.sec[2] == pl);
            apt.pg[1].pad[1].t = AM_PK_RIGHT;
            CHECK(am_pp_save(AM_PPR_PAGES) == 0 && apt.sec[1] == pg0 && apt.sec[2] == pl);
            /* a cut: the erase done, the record half-written: the read-back fails, the old one stays live */
            {
                int8_t before = apt.sec[1];
                uint32_t f0 = apt.fails;
                apt.pg[1].pad[2].t = AM_PK_MOVE;
                memset(pnor + (uint32_t)(3 - before - pl) * 4096u, 0xFF, 4096);   /* (the spare: erased) */
                memcpy(pnor + (uint32_t)(3 - before - pl) * 4096u, &apt, 100);   /* (part of a record: not valid) */
                boot();
                CHECK(apt.sec[1] == before && apt.pg[1].pad[1].t == AM_PK_RIGHT && apt.pg[1].pad[2].t == 0 && apt.fails == f0);
            }
        }
        /* the titles' sector cut during its write: lost (st_ok 0, the CRC of none); the helper sends them again */
        {
            uint32_t c0;
            SEND(AM_VH_PP_STITLES, 0, 1, 0, 1, 'M', 'U', 'T', 'E', 0, 0, 0, 0);
            snor_cut_next = 1;
            run_ms(1100);
            CHECK(!apt.st_ok && apt.fails >= 1);
            boot();
            CHECK(!apt.st_ok && apt.st[0][0] == 0);
            c0 = am_pp_st_crc();
            amm.linked = 0;
            am_vq_r = am_vq_w;
            HELPER(AM_VH_PING, 1, 0, 0);
            {
                int got = 0;
                for (uint32_t k = 0; k < VQN(); k++)
                    if (VQ(k)[0] == AM_VH_PP_INFO_UP)
                        got = VQ(k)[3] == 0 && (VQ(k)[4] | VQ(k)[5] << 8 | VQ(k)[6] << 16 | (uint32_t)VQ(k)[7] << 24) == c0;
                CHECK(got);
            }
            SEND(AM_VH_PP_STITLES, 0, 0, 0, 2, 'V', 'O', 'L', ' ', 'U', 'P', 0, 0, 'M', 'U', 'T', 'E', 0, 0, 0, 0);
            run_ms(1100);
            CHECK(apt.st_ok && apt.st[1][0] == 'M');
            boot();
            CHECK(apt.st_ok && apt.st[0][0] == 'V' && apt.st[1][3] == 'E');
        }
        /* PP_GET: everything goes up (64 pad blocks + 16 pedals (v13), 16 knob pages, 64 sequences, 55 title reports,
         * the info) */
        {
            int pads = 0, knobs = 0, seqs = 0, tts = 0, info = 0;
            amm.linked = 1;
            amm.link_ms = fm1_ms;
            am_vq_r = am_vq_w;
            HELPER(AM_VH_PP_GET, 3, 0, 0);
            for (int k = 0; k < 400; k++) {
                while (am_vq_r != am_vq_w) {
                    const uint8_t *q = am_vq[am_vq_r % AM_VQ];
                    pads += q[0] == AM_VH_PP_PADS_UP;
                    knobs += q[0] == AM_VH_PP_KNOBS_UP;
                    seqs += q[0] == AM_VH_PP_SEQ_UP;
                    tts += q[0] == AM_VH_PP_STITLES_UP;
                    info += q[0] == AM_VH_PP_INFO_UP;
                    am_vq_r++;
                }
                fm1_ms += 1;
                amm.link_ms = fm1_ms;
                am_pers_poll();
            }
            CHECK(pads == 64 + 16 && knobs == 16 && seqs == 64 && tts == 55 && info == 1);
        }
        /* a multi-action's CLICK: where the pointer is (the relative report's buttons), after a MOVE: there */
        {
            am_page_to(AM_PG_PATCH);
            apt.page = 0;
            apt.pg[0].pad[7].t = AM_PK_MULTI;
            apt.pg[0].pad[7].a = 5;
            memset(apt.pool[5], 0, sizeof apt.pool[5]);
            apt.pool[5][0] = (am_pstep_t){AM_SO_MOVEX, 0x00, 0x10};
            apt.pool[5][1] = (am_pstep_t){AM_SO_MOVEY, 0x00, 0x20};
            apt.pool[5][2] = (am_pstep_t){AM_SO_CLICK, 2, 0};
            apt.pool[5][3] = (am_pstep_t){AM_SO_CLICK, 1, 1};
            apt.pool[5][4] = (am_pstep_t){AM_SO_CLICK, 1, 2};
            am_hq_r = am_hq_w;
            ev(AM_EV_PAD, 7, 100);
            ev(AM_EV_PAD, 7, 0);
            fm1_ms += 1; am_pers_poll();
            CHECK(HQN() == 5 && HQ(0)[0] == 4 && (HQ(0)[2] | HQ(0)[3] << 8) == 0x1000 && (HQ(0)[4] | HQ(0)[5] << 8) == 0x2000 &&
                  HQ(1)[0] == 1 && HQ(1)[1] == 2 && HQ(2)[0] == 1 && HQ(2)[1] == 0 && HQ(3)[1] == 1 && HQ(4)[1] == 0 && !apt.rbtn);
            apt.pg[0].pad[7].t = 0;
        }
        /* a DRAG pad (the helper's CLICK + DRAG): to the start, LEFT down there, moved with it held, up at the target
         * (the absolute pointer, report 4: id, buttons, x, y); a step past BTNUP is valid, one past AM_SO_N not */
        {
            am_pstep_t bad = {AM_SO_N, 0, 0};
            am_ppad_t dp = {AM_PK_DRAG, 0, 5, 0, 0, 0, {0, 0}, {0, 0}, {0, 0}};
            CHECK(am_pp_pad_ok(&dp) && !am_pp_step_ok(&bad));
            apt.pg[0].pad[8] = dp;
            memset(apt.pool[5], 0, sizeof apt.pool[5]);
            apt.pool[5][0] = (am_pstep_t){AM_SO_MOVEX, 0xE8, 0x03};   /* 1000, 2000 */
            apt.pool[5][1] = (am_pstep_t){AM_SO_MOVEY, 0xD0, 0x07};
            apt.pool[5][2] = (am_pstep_t){AM_SO_BTNDN, 1, 0};
            apt.pool[5][3] = (am_pstep_t){AM_SO_MOVEX, 0xB8, 0x0B};   /* 3000, 4000 */
            apt.pool[5][4] = (am_pstep_t){AM_SO_MOVEY, 0xA0, 0x0F};
            apt.pool[5][5] = (am_pstep_t){AM_SO_BTNUP, 1, 0};
            am_hq_r = am_hq_w;
            ev(AM_EV_PAD, 8, 100);
            ev(AM_EV_PAD, 8, 0);
            fm1_ms += 1; am_pers_poll();
#define ABS(i, b, x, y) (HQ(i)[0] == 4 && HQ(i)[1] == (b) && (HQ(i)[2] | HQ(i)[3] << 8) == (x) && (HQ(i)[4] | HQ(i)[5] << 8) == (y))
            CHECK(HQN() == 4 && ABS(0, 0, 1000, 2000) && ABS(1, 1, 1000, 2000) && ABS(2, 1, 3000, 4000) &&
                  ABS(3, 0, 3000, 4000) && !apt.abtn);
#undef ABS
            {
                char t[24];
                am_pp_pad_does(&dp, t, sizeof t);
                CHECK(strcmp(t, "DRAG") == 0);
            }
            apt.pg[0].pad[8].t = 0;
        }
        /* a SYSEX pad on BOTH ports: F0 7E 7F 06 01 F7 (Identity Request) as 2 packets on ARBI MIDI (CIN 4, CIN 7), then
         * on ARBI KEYS; a byte with no F0 before it dropped; an SX step with a data byte past 7F refused */
        {
            am_ppad_t sp = {AM_PK_SYSEX, 2u << 4, 6, 0, 0, 0, {0, 0}, {0, 0}, {0, 0}};
            am_pstep_t bad = {AM_SO_SX, 0x90, 0xFF};
            CHECK(am_pp_pad_ok(&sp) && !am_pp_step_ok(&bad));
            apt.pg[0].pad[9] = sp;
            memset(apt.pool[6], 0, sizeof apt.pool[6]);
            apt.pool[6][0] = (am_pstep_t){AM_SO_SX, 0x05, 0xFF};       /* (before F0: dropped) */
            apt.pool[6][1] = (am_pstep_t){AM_SO_SX, 0xF0, 0x7E};
            apt.pool[6][2] = (am_pstep_t){AM_SO_SX, 0x7F, 0x06};
            apt.pool[6][3] = (am_pstep_t){AM_SO_SX, 0x01, 0xF7};
            nsent = 0;
            ev(AM_EV_PAD, 9, 100);
            ev(AM_EV_PAD, 9, 0);
            fm1_ms += 1; am_pers_poll();
            CHECK(nsent == 4 && sent[0] == (0x04u | AM_CBL_MIDI << 4 | 0xF0u << 8 | 0x7Eu << 16 | 0x7Fu << 24) &&
                  sent[1] == (0x07u | AM_CBL_MIDI << 4 | 0x06u << 8 | 0x01u << 16 | 0xF7u << 24) &&
                  sent[2] == (0x04u | AM_CBL_KEYS << 4 | 0xF0u << 8 | 0x7Eu << 16 | 0x7Fu << 24) &&
                  sent[3] == (0x07u | AM_CBL_KEYS << 4 | 0x06u << 8 | 0x01u << 16 | 0xF7u << 24));
            {
                char t[24];
                am_pp_pad_does(&sp, t, sizeof t);
                CHECK(strcmp(t, "SYSEX") == 0);
            }
            apt.pg[0].pad[9].t = 0;
        }
        /* window spots (a DRAG whose start and target are in windows): SPOT asks the helper, the run waits for its answer;
         * the pointer there, LEFT down, the target glided to (4 moves, 25 ms apart), up; no answer in 400 ms: on without */
        {
            am_ppad_t dw = {AM_PK_DRAG, 0, 7, 0, 0, 0, {0, 0}, {0, 0}, {0, 0}};
            uint8_t at[8] = {AM_VH_PP_SPOT_AT, 0, 0, 1, 0xE8, 0x03, 0xD0, 0x07};     /* run 0: 1000, 2000 */
            apt.pg[0].pad[10] = dw;
            memset(apt.pool[7], 0, sizeof apt.pool[7]);
            apt.pool[7][0] = (am_pstep_t){AM_SO_SPOT, 3, 0};
            apt.pool[7][1] = (am_pstep_t){AM_SO_BTNDN, 1, 0};
            apt.pool[7][2] = (am_pstep_t){AM_SO_SPOT, 4, 1};
            apt.pool[7][3] = (am_pstep_t){AM_SO_BTNUP, 1, 0};
            amm.linked = 1;
            am_vq_r = am_vq_w;
            am_hq_r = am_hq_w;
            ev(AM_EV_PAD, 10, 100);
            ev(AM_EV_PAD, 10, 0);
            fm1_ms += 1; am_pers_poll();
            CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_PP_SPOT_UP && VQ(0)[2] == 3 && VQ(0)[3] == 0 && HQN() == 0 &&
                  apt.run[0].spot == 1);
            run_ms(50);
            CHECK(HQN() == 0);                          /* (waiting for the answer) */
            am_pp_vh_in(at);
            fm1_ms += 1; am_pers_poll();
#define ABS(i, b, x, y) (HQ(i)[0] == 4 && HQ(i)[1] == (b) && (HQ(i)[2] | HQ(i)[3] << 8) == (x) && (HQ(i)[4] | HQ(i)[5] << 8) == (y))
            CHECK(ABS(0, 0, 1000, 2000) && ABS(1, 1, 1000, 2000) && VQN() == 2 && VQ(1)[2] == 4 && apt.run[0].spot == 3);
            at[4] = 0x28; at[5] = 0x23; at[6] = 0x70; at[7] = 0x17;            /* 9000, 6000 */
            am_pp_vh_in(at);
            run_ms(120);
            CHECK(HQN() == 7 && ABS(2, 1, 3000, 3000) && ABS(5, 1, 9000, 6000) && ABS(6, 0, 9000, 6000) && !apt.abtn &&
                  !apt.run[0].on);
#undef ABS
            /* no answer: on without it after 400 ms (the button let go all the same) */
            am_vq_r = am_vq_w;
            am_hq_r = am_hq_w;
            ev(AM_EV_PAD, 10, 100);
            ev(AM_EV_PAD, 10, 0);
            for (uint32_t t_ = 0; t_ < 1000u; t_ += 5) { fm1_ms += 5; amm.link_ms = fm1_ms; am_pers_poll(); }   /* (slow) */
            CHECK(!apt.run[0].on && strcmp(am.msg, "NO WINDOW ANSWER") == 0 && !apt.abtn);
            /* a CLICK pad tied to a window: its sequence (SPOT, BTNDN); let go: up, the run stopped */
            {
                am_ppad_t cw = {AM_PK_CLICK, AM_PC_WIN, 7, 0, 0, 0, {0, 0}, {0, 0}, {0, 0}};
                CHECK(am_pp_pad_ok(&cw));
                cw.a = AM_PP_SEQS;
                CHECK(!am_pp_pad_ok(&cw));
            }
            apt.pg[0].pad[10].t = 0;
        }
        /* the drag knobs: MOUSE DRAG (the relative mouse: the button down, moved, up MOUSE RELEASE ms after the last
         * detent), CLICK DRAG (to its spot first: the helper says where; absolute), CLICK DRAG SNAP (back on the spot after
         * the button goes up); SEQ REC held + a drag knob: its spot saved by the helper; no spot: NOT SET */
        {
            am_pknob_t md = {AM_KT_MDRAG, 0, 0, 4, 0xFF, 1, 0}, cd = {AM_KT_CDRAG, 0, 1, 2, 3, 1, 0}, bad = md;
            uint8_t at[8] = {AM_VH_PP_SPOT_AT, 0, 0x86, 1, 0xE8, 0x03, 0xD0, 0x07};     /* knob 7's spot: 1000, 2000 */
            uint32_t rel = am_mouse_rel_ms();
            bad.d = 3;
            CHECK(am_pp_knob_ok(&md) && am_pp_knob_ok(&cd) && !am_pp_knob_ok(&bad));
            am_page_to(AM_PG_PATCH);
            apt.page = 0;
            apt.pg[0].knob[5] = md;
            apt.pg[0].knob[6] = cd;
            amm.linked = 1;
            am_hq_r = am_hq_w;
            for (uint32_t t_ = 0; t_ < 1000u; t_ += 5) { fm1_ms += 5; amm.link_ms = fm1_ms; am_pers_poll(); }   /* (slow) */
            amm.curve = AM_MC_NORMAL;
            turn(5, 2, 10);
                             /* K6 MOUSE DRAG L R, speed 4: down, +1 (slow), +8 (fast) */
            CHECK(HQN() == 3 && HQ(0)[0] == 1 && HQ(0)[1] == 1 && HQ(0)[2] == 0 && HQ(1)[1] == 1 && (int8_t)HQ(1)[2] == 1 &&
                  (int8_t)HQ(2)[2] == 8 && apt.kd.on);
            run_ms(rel + 10u);
            CHECK(HQN() == 4 && HQ(3)[0] == 1 && HQ(3)[1] == 0 && !apt.kd.on);
#define ABS(i, b, x, y) (HQ(i)[0] == 4 && HQ(i)[1] == (b) && (HQ(i)[2] | HQ(i)[3] << 8) == (x) && (HQ(i)[4] | HQ(i)[5] << 8) == (y))
            am_hq_r = am_hq_w;
            am_vq_r = am_vq_w;
            turn(6, 1, 10);                             /* K7 CLICK DRAG UP DN, speed 2: its spot asked */

            CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_PP_SPOT_UP && VQ(0)[2] == 3 && VQ(0)[3] == 0x86 && HQN() == 0 && apt.kd.wait);
            turn(6, 1, 10);                             /* (one more while waiting: kept) */
            am_pp_vh_in(at);
            CHECK(ABS(0, 0, 1000, 2000) && ABS(1, 1, 1000, 2000) && ABS(2, 1, 1000, 2000 - 34) && !apt.kd.wait);
            run_ms(rel + 10u);                          /* (2 detents, slow: 1 px each, 17 a px) */
            CHECK(HQN() == 4 && ABS(3, 0, 1000, 2000 - 34) && !apt.kd.on);
            apt.pg[0].knob[6].t = AM_KT_CSNAP;          /* CLICK DRAG SNAP: then back on the spot */
            am_hq_r = am_hq_w;
            turn(6, -1, 10);
            am_pp_vh_in(at);
            run_ms(rel + 10u);
            CHECK(HQN() == 5 && ABS(2, 1, 1000, 2000 + 17) && ABS(3, 0, 1000, 2000 + 17) && ABS(4, 0, 1000, 2000));

            /* SEQ REC held + K7: saved (once a hold); a CLICK DRAG with no spot: NOT SET */
            am_vq_r = am_vq_w;
            ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
            turn(6, 1, 10);
            turn(6, 1, 10);
            ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
            CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_PP_KSAVE_UP && VQ(0)[2] == 0 && VQ(0)[3] == 6 && strcmp(am.msg, "K7 SAVED") == 0 &&
                  !apt.kd.on && !am.learn);
            apt.pg[0].knob[6].c = 0xFF;
            turn(6, 1, 10);
            CHECK(strcmp(am.msg, "K7 NOT SET") == 0 && !apt.kd.on);
#undef ABS
            apt.pg[0].knob[5].t = apt.pg[0].knob[6].t = 0;
        }
#define RUNL(ms_) do { for (uint32_t t_ = 0; t_ < (ms_); t_ += 5) { fm1_ms += 5; amm.link_ms = fm1_ms; am_pers_poll(); } } while (0)
        /* (faders) the editor sets page 1's faders (F1 CC 74 on ch 3, 20..100; F2 MASTER; F4 PLUGIN ACTION slot 0),
         * titles, its bend WHEEL; ALL PAGES: F3 CC 7, the bend JOG (RIGHT / LEFT) */
        {
            uint32_t r0 = apt.refused, k, n0, hq0;
            amm.linked = 1;
            am_vq_r = am_vq_w;
            SEND(AM_VH_PP_FADERS, 0, 0,
                 AM_FT_CC, 2, 74, 20, 100, 0, 3,   AM_FT_VOL, 0, AM_FV_MASTER, 0, 0, 0, 5,
                 0, 0, 0, 0, 0, 0, 0,              AM_FT_ACTION, 0, 0, 0, 0, 0, 0,
                 'C', 'U', 'T', 0, 0, 0,  0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  'P', 'L', 'U', 'G', 0, 0,
                 AM_BT_WHEEL, 0, 8, 0, 0, 0, 0);
            CHECK(apt.refused == r0 && apt.fd[0][0].t == AM_FT_CC && apt.fd[0][0].c == 100 && apt.fd[0][1].a == AM_FV_MASTER &&
                  apt.ft[0][0][2] == 'T' && apt.bend[0].t == AM_BT_WHEEL && apt.bend[0].b == 8 && apt.pl_ms);
            for (k = 0, n0 = 0; k < VQN(); k++)       /* (back as kept) */
                n0 += VQ(k)[0] == AM_VH_PP_FADERS_UP && VQ(k)[2] == 0 && VQ(k)[3] == AM_FT_CC && VQ(k)[3 + 28] == 'C' &&
                      VQ(k)[3 + 52] == AM_BT_WHEEL;
            CHECK(n0 == 1);
            SEND(AM_VH_PP_FADERS, 0, AM_PP_ALL,
                 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,  AM_FT_CC, 0, 7, 0, 127, 0, 0,  0, 0, 0, 0, 0, 0, 0,
                 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  'V', 'O', 'L', 0, 0, 0,  0, 0, 0, 0, 0, 0,
                 AM_BT_JOG, 0, 0x4F, 0, 0x50, 4, 0);
            CHECK(apt.fd[AM_PP_ALL][2].a == 7 && apt.bend[AM_PP_ALL].t == AM_BT_JOG);
            /* refused: a VOL of no kind, a CC past 127, a title not A-Z 0-9, a bend WHEEL speed 0, past ALL PAGES */
            SEND(AM_VH_PP_FADERS, 0, 1, AM_FT_VOL, 0, 9, 0, 0, 0, 0);
            SEND(AM_VH_PP_FADERS, 0, 1, AM_FT_CC, 0, 200, 0, 127, 0, 0);
            SEND(AM_VH_PP_FADERS, 0, 1, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,
                 'a', 0, 0, 0, 0, 0);
            SEND(AM_VH_PP_FADERS, 0, 1, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,
                 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  AM_BT_WHEEL, 0, 0, 0, 0, 0, 0);
            SEND(AM_VH_PP_FADERS, 0, 17, AM_FT_CC, 0, 1, 0, 127, 0, 0);
            CHECK(apt.refused == r0 + 5 && !apt.fd[1][0].t && !apt.bend[1].t && am_pp_page_used(0));
            /* the bend's DRAG options: no button (moved only), left / right, no snap back; c 2 refused */
            {
#define FZ 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0, \
           0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0
                SEND(AM_VH_PP_FADERS, 0, 1, FZ, AM_BT_DRAG, 5, 0, 1, 1, 0, 0);
                CHECK(apt.refused == r0 + 5 && apt.bend[1].t == AM_BT_DRAG && apt.bend[1].b == 0 && apt.bend[1].c == 1 &&
                      apt.bend[1].d == 1);
                SEND(AM_VH_PP_FADERS, 0, 1, FZ, AM_BT_DRAG, 5, 3, 0, 0, 0, 0);
                SEND(AM_VH_PP_FADERS, 0, 1, FZ, AM_BT_DRAG, 5, 1, 2, 0, 0, 0);
                CHECK(apt.refused == r0 + 7 && apt.bend[1].b == 0);
                SEND(AM_VH_PP_FADERS, 0, 1, FZ);
                CHECK(!apt.bend[1].t);
#undef FZ
            }

            /* page 1 shown: F1 its CC (the range 20..100, ch 3), F3 ALL PAGES' CC 7, the jitter filter */
            am_page_to(AM_PG_PATCH);
            am_pp_goto(0);
            nsent = 0;
            am.fphys[0] = 0xFF;
            ev(AM_EV_FADER, 0, 127);
            CHECK(nsent == 1 && PST(0) == (0xB0 | 2) && PD1(0) == 74 && PD2(0) == 100);
            ev(AM_EV_FADER, 0, 0);
            CHECK(nsent == 2 && PD2(1) == 20);
            fm1_ms += 1000;
            ev(AM_EV_FADER, 0, 1);                      /* (a 1-step wobble at rest: nothing) */
            CHECK(nsent == 2);
            ev(AM_EV_FADER, 2, 64);
            CHECK(nsent == 3 && PST(2) == 0xB0 && PD1(2) == 7 && PD2(2) == 64 && apt.fx.v[AM_PP_ALL][2] == 64);
            redraw();
            dump("patch_take_fader");                   /* (Mouse Mode's takeover screen: F3, ALL PAGES) */
            CHECK(apt.fx.tk == 1 && apt.fx.last == 2);
            /* F2 MASTER: the level to the helper (FMOVE_UP set fader value), AM_VOL_SET_MS apart */
            am_vq_r = am_vq_w;
            fm1_ms += 100;
            ev(AM_EV_FADER, 1, 90);
            RUNL(30);
            n0 = 0;
            for (k = 0; k < VQN(); k++)
                if (VQ(k)[0] == AM_VH_PP_FMOVE_UP && VQ(k)[2] == 0 && VQ(k)[3] == 1 && VQ(k)[4] == 90)
                    n0++;
            CHECK(n0 == 1 && nsent == 3);
            /* the Windows mixer moved it to 30: taken over again only when the fader reaches it */
            fm1_ms += 1000;
            SEND(AM_VH_PP_FVAL, 0, 0, 1, 30);
            CHECK(apt.fx.v[0][1] == 30 && !((apt.fx.pick >> 1) & 1u));
            am_vq_r = am_vq_w;
            ev(AM_EV_FADER, 1, 80);
            RUNL(30);
            CHECK(VQN() == 0 || VQ(0)[0] != AM_VH_PP_FMOVE_UP);
            redraw();
            dump("patch_take_pickup");                  /* (not taken over: the mark at 30, the cap at 80) */
            CHECK(apt.fx.tk == 1 && apt.fx.last == 1);
            ev(AM_EV_FADER, 1, 31);
            ev(AM_EV_FADER, 1, 28);                     /* (crossed 30: taken over) */
            RUNL(30);
            n0 = 0;
            for (k = 0; k < VQN(); k++)
                if (VQ(k)[0] == AM_VH_PP_FMOVE_UP && VQ(k)[4] == 28)
                    n0++;
            CHECK(n0 == 1 && ((apt.fx.pick >> 1) & 1u));
            /* the page shown: its helper levels asked for (FGET_UP page) */
            CHECK(apt.fx.get_up == 1);
            /* the bend WHEEL: off the centre a step at once, faster the further it is bent; the centre: stops */
            hq0 = HQN();
            ev(AM_EV_BEND, 0, 8191);
            RUNL(5);
            CHECK(HQN() > hq0 && HQ(HQN() - 1)[0] == 1 && (int8_t)HQ(HQN() - 1)[4] == 1);
            am_hq_r = am_hq_w;
            RUNL(1000);
            n0 = HQN();                                 /* (full bend, speed 8: about 32 a second) */
            am_hq_r = am_hq_w;
            ev(AM_EV_BEND, 0, -2600);
            RUNL(1000);
            CHECK(n0 >= 24 && n0 <= 40 && HQN() >= 3 && HQN() < n0 && (int8_t)HQ(1)[4] == -1);
            ev(AM_EV_BEND, 0, 0);
            am_hq_r = am_hq_w;
            RUNL(500);
            CHECK(HQN() == 0 && !apt.fx.bon);
            /* page 2: nothing of its own: ALL PAGES' bend JOG (RIGHT bent up), F1 the fader bank's again */
            am_pp_goto(1);
            am_hq_r = am_hq_w;
            ev(AM_EV_BEND, 0, 8000);
            RUNL(5);
            CHECK(HQN() >= 2 && HQ(0)[0] == 3 && HQ(0)[2] == 0x4F);
            ev(AM_EV_BEND, 0, 0);
            CHECK(!am_pp_fader(0, 40));
            /* the bend DRAG: to the helper (BEND_UP set s16), the centre too; a page left: at once */
            memset(&apt.bend[AM_PP_ALL], 0, sizeof apt.bend[AM_PP_ALL]);   /* (the JOG's keys gone: c, d are DRAG options now) */
            apt.bend[AM_PP_ALL].t = AM_BT_DRAG; apt.bend[AM_PP_ALL].a = 8; apt.bend[AM_PP_ALL].b = 1;
            apt.pl_ms = fm1_ms | 1u;
#define LASTB(o) ({ int r_ = -1; for (k = 0; k < VQN(); k++) if (VQ(k)[0] == AM_VH_PP_BEND_UP) r_ = (int)k; r_ < 0 ? -1 : (int)VQ(r_)[o]; })
            am_vq_r = am_vq_w;
            fm1_ms += 100;
            ev(AM_EV_BEND, 0, 4000);
            RUNL(20);
            CHECK(LASTB(2) == AM_PP_ALL && (int16_t)(LASTB(3) | LASTB(4) << 8) == 4000 && apt.fx.bsent_on);
            redraw();
            dump("patch_take_bend");                    /* (DRAG SNAP, +48 %, from the centre) */
            CHECK(apt.fx.tk == 2);
            am_vq_r = am_vq_w;
            ev(AM_EV_BEND, 0, 0);
            RUNL(20);
            redraw();
            dump("patch_take_snap");                    /* (back at the centre: SNAPPING BACK) */
            CHECK(apt.fx.tk == 2 && apt.fx.bcen_ms);
            CHECK(LASTB(3) == 0 && LASTB(4) == 0 && LASTB(5) == 0 && !apt.fx.bsent_on);
            ev(AM_EV_BEND, 0, -3000);
            RUNL(20);
            am_vq_r = am_vq_w;
            am_page_to(AM_PG_KNOBS);
            RUNL(10);
            CHECK(LASTB(3) == 0 && LASTB(5) == 1 && !apt.fx.bsent_on);
#undef LASTB

            ev(AM_EV_BEND, 0, 0);
            /* the wheel resting off the centre (600 of 8192: past the 6 % dead zone): moving at first; still for 1/4 s:
             * learnt as the rest, back at the centre (DRAG: 0 sent); from it 6 % to start, 4 % to stop (hysteresis) */
            am_page_to(AM_PG_PATCH);
            am_pp_goto(0);
            RUNL(1100);                                 /* (the rest 0 learnt from the last move) */
            apt.fx.bofs = 0;
            ev(AM_EV_BEND, 0, 600);
            CHECK(apt.fx.bon && apt.fx.b == 600);
            RUNL(150);
            CHECK(apt.fx.bon);
            RUNL(200);
            CHECK(!apt.fx.bon && apt.fx.bofs == 600 && apt.fx.b == 0);
            ev(AM_EV_BEND, 0, 600 + 400);               /* (5 %: inside 6 %, still at the centre) */
            CHECK(!apt.fx.bon);
            ev(AM_EV_BEND, 0, 600 + 600);
            CHECK(apt.fx.bon && apt.fx.b == 600);
            ev(AM_EV_BEND, 0, 600 + 350);               /* (4.3 %: still off the centre) */
            CHECK(apt.fx.bon);
            ev(AM_EV_BEND, 0, 600 + 300);
            CHECK(!apt.fx.bon);
            ev(AM_EV_BEND, 0, 3000);                    /* (bent and held there: not learnt, past 10 %) */
            RUNL(1500);
            CHECK(apt.fx.bon && apt.fx.bofs == 600);
            ev(AM_EV_BEND, 0, 0);
            RUNL(300);
            CHECK(!apt.fx.bon && apt.fx.bofs == 0);
            RUNL(1400);                                 /* (the takeover screen gone: the page again) */
            CHECK(!apt.fx.tk);
            /* the pedal with an action on this page: its takeover, DOWN while held, UP for 1 s */
            am_pp_ped(apt.page)->t = AM_PK_CC;
            ev(AM_EV_PEDAL, 0, 1);
            CHECK(apt.fx.tk == 3 && apt.fx.ped_on && !apt.fx.tk_ms);
            redraw();
            dump("patch_take_pedal");
            RUNL(1500);
            CHECK(apt.fx.tk == 3);
            ev(AM_EV_PEDAL, 0, 0);
            CHECK(apt.fx.tk == 3 && !apt.fx.ped_on);
            RUNL(1100);
            CHECK(!apt.fx.tk);
            am_pp_ped(apt.page)->t = 0;



            am_page_to(AM_PG_PATCH);
            am_pp_goto(0);
            /* kept: the POOL record after 1 s, read back */
            RUNL(1200);
            {
                am_pfader_t f0 = apt.fd[0][0];
                memset(apt.fd, 0, sizeof apt.fd);
                memset(apt.bend, 0, sizeof apt.bend);
                am_pp_load();
                CHECK(!memcmp(&apt.fd[0][0], &f0, sizeof f0));
                CHECK(apt.bend[0].t == AM_BT_WHEEL);
                CHECK(apt.ft[AM_PP_ALL][2][0] == 'V');
                CHECK(apt.bend[AM_PP_ALL].t == AM_BT_DRAG);

            }
            /* the pads' text: black on a light pad, white on a dark one (pad 1 yellow, pad 2 blue), the larger font */
            apt.pg[0].pad[0].t = AM_PK_CC; apt.pg[0].pad[0].col = 4;
            apt.pg[0].pad[1].t = AM_PK_CC; apt.pg[0].pad[1].col = 10;
            apt.fx.show_ms = 0;
            am.wstrip_ms = 0;                          /* (the knob rows, not the wheel strip) */
            redraw();
            dump("patch_pads_text");
            apt.pg[0].pad[0].t = apt.pg[0].pad[1].t = 0;
            memset(apt.fd, 0, sizeof apt.fd);
            memset(apt.ft, 0, sizeof apt.ft);
            memset(apt.bend, 0, sizeof apt.bend);
            am_page_to(AM_PG_KNOBS);
        }
        /* a pad's app: the helper asked to open it; without the helper: said */
        apt.pg[0].pad[5].t = AM_PK_APP;

        am_page_to(AM_PG_PATCH);
        apt.page = 0;
        am_vq_r = am_vq_w;
        ev(AM_EV_PAD, 5, 100);
        ev(AM_EV_PAD, 5, 0);
        CHECK(VQN() == 1 && VQ(0)[0] == AM_VH_PP_RUN && VQ(0)[2] == 0 && VQ(0)[3] == 5);
        amm.linked = 0;
        ev(AM_EV_PAD, 5, 100);
        ev(AM_EV_PAD, 5, 0);
        CHECK(strcmp(am.msg, "NO HELPER") == 0);
        apt.pg[0].pad[5].t = 0;
        am_page_to(AM_PG_KNOBS);
        memset(pnor, 0xFF, sizeof pnor);
        memset(snor, 0xFF, sizeof snor);
        boot();
    }
    redraw();
    dump("remote_linked");
    am_pers_set(AM_P_MCU);
    am.msg_ms = 0;
    redraw();
    dump("daw");

    /* ===== stage 2r: what a knob's card shows (SHOW: FULL / TITLE / KNOB) ===== */
    {
        am_card_t c[8];
        uint8_t *q;
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        am.kbank = 0;
        am.learn = 0;
        memset(am.kname[0][0], 0, AM_NAME_N); memcpy(am.kname[0][0], "CUTOFF", 6);
        am.kmode[0][0] = AM_KM_ABS; am.kdisp[0][0] = AM_KD_TITLE;
        am.kmode[0][1] = AM_KM_CW; am.kdisp[0][1] = AM_KD_KNOB;
        am.kmode[0][2] = AM_KM_CW; am.kdisp[0][2] = AM_KD_FULL;
        am.kmode[0][3] = AM_KM_CW; am.kdisp[0][3] = AM_KD_TITLE; memset(am.kname[0][3], 0, AM_NAME_N);
        am_pers_cards(c);
        CHECK(c[0].kind == AM_CK_FX && strcmp(c[0].title, "CUTOFF") == 0 && strcmp(c[0].label, "K1") == 0 && c[0].val[0] == 0 &&
              c[0].tcol == 0 && c[0].cc[0] == 0);
        CHECK(c[1].kind == AM_CK_ENDLESS && c[1].ratio >= 0 && c[2].kind == AM_CK_CW && c[3].kind == AM_CK_FX &&
              strncmp(c[3].title, "CC", 2) == 0);           /* (no title: "CC20" as the title) */
        nsent = 0;
        turn(1, 1, 100);                                    /* a KNOB card turned: still sends its CW CC, "CW" shown */
        am_pers_cards(c);
        CHECK(count_msg(0xB0) >= 1 && c[1].kind == AM_CK_ENDLESS && strcmp(c[1].val, "CW") == 0);
        redraw();
        dump("knob_show_title_knob");
        /* the link: bits 1..2 of byte [3] both ways; 3 refused */
        am_vq_r = am_vq_w;
        q = am_vr[am_vr_w % AM_VR];
        memset(q, 0, AM_VH_N);
        q[0] = AM_VH_CTRL; q[2] = 2;
        {
            uint8_t a2[17] = {5, 30, AM_KM_CW, 0, 0 | AM_KD_KNOB << 1 | 2 << 4, 40, 127, 41, 1, 'Z', 'O', 'O', 'M', 0, 0, 0, 0};
            uint8_t x2[17] = {6, 31, AM_KM_ABS, 0, 3 << 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};   /* SHOW 3: not valid */
            memcpy(q + 3, a2, 17); memcpy(q + 20, x2, 17);
        }
        am_vr_w++;
        {
            uint8_t k6 = am.kcc[0][6];
            am_pers_poll();
            CHECK(am.kdisp[0][5] == AM_KD_KNOB && am.kch[0][5] == 2 && am.kmode[0][5] == AM_KM_CW && am.kcc[0][6] == k6);
        }
        {
            uint8_t o[16];
            am_ctl_pack(5, o);
            CHECK(o[3] == (AM_KD_KNOB << 1 | 2 << 4));
            am_glob_pack(o);
            CHECK(o[7] == 3);
        }
        /* the config page: SHOW last; KNOB only for CW / CCW; kept by SEQ REC */
        am.nsel = 0;
        am_cf_open(0);                                      /* K1: ABSOLUTE, TITLE */
        {
            uint8_t r[8];
            uint32_t n = am_cf_rows(r);
            CHECK(r[n - 1u] == AM_CR_SHOW && am.cf_v[AM_CR_SHOW] == AM_KD_TITLE);
            am.cf_row = (uint8_t)(n - 1u);
        }
        turn(0, 1, 100);                                    /* TITLE -> FULL (ABSOLUTE: FULL / TITLE only) */
        CHECK(am.cf_v[AM_CR_SHOW] == AM_KD_FULL);
        turn(0, 1, 100);
        CHECK(am.cf_v[AM_CR_SHOW] == AM_KD_TITLE);
        am_cf_close(1);
        CHECK(am.kdisp[0][0] == AM_KD_TITLE);
        am_cf_open(1);                                      /* K2: CW / CCW, KNOB */
        {
            uint8_t r[8];
            uint32_t n = am_cf_rows(r);
            am.cf_row = (uint8_t)(n - 1u);
            CHECK(n == 8u && am.cf_v[AM_CR_SHOW] == AM_KD_KNOB);
        }
        turn(0, 1, 100);
        CHECK(am.cf_v[AM_CR_SHOW] == AM_KD_FULL);
        turn(0, -1, 100);
        CHECK(am.cf_v[AM_CR_SHOW] == AM_KD_KNOB);
        {
            am_card_t cc[8];
            am_pers_cards(cc);
            CHECK(strcmp(cc[7].label, "SHOW") == 0 && strcmp(cc[7].val, "KNOB") == 0);
        }
        redraw();
        dump("knob_config_show");
        am_cf_close(1);
        /* saved and back after a power cycle */
        am_save_now();
        CHECK(am_st.cur.kdisp[0][0] == AM_KD_TITLE && am_st.cur.kdisp[0][1] == AM_KD_KNOB && am_st.cur.kdisp[0][5] == AM_KD_KNOB &&
              am_st.cur.ver == AM_ST_VER);
        boot();
        CHECK(am.kdisp[0][0] == AM_KD_TITLE && am.kdisp[0][1] == AM_KD_KNOB && am.kdisp[0][2] == AM_KD_FULL);
        /* a v11 record: every card FULL */
        {
            am_rec_t r = am_st.cur, m;
            r.ver = 11u;
            memset(r.kdisp, 0x55, sizeof r.kdisp);          /* (v11: reserved bytes, whatever they were) */
            r.crc = am_crc32(&r, AM_ST_REC - 4u);
            CHECK(am_rec_v45_valid(&r, 11u));
            am_rec_migrate_v45(&m, &r);
            CHECK(m.ver == AM_ST_VER && m.kdisp[0][0] == AM_KD_FULL && m.kdisp[3][7] == AM_KD_FULL && m.knob_cc[0][0] == r.knob_cc[0][0]);
        }
    }

    /* ===== stage 2s: DAW MODE's sustain pedal (PLAY / STOP default, TAP / MOMENTARY; OFF: CC 64) ===== */
    {
        uint8_t r[AM_GROWS_MAX], o[24];
        char l[24], v[24];
        int ch, d1, d2;
        am_pers_set(AM_P_MCU);
        am_mk.proto = AM_MK_MCU;
        memset(am_mk.led, 0, sizeof am_mk.led);
        CHECK(am.dped == AM_DP_PLAYSTOP && am.dpmode == AM_DPM_TAP);   /* (the defaults) */
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);                          /* TAP, the DAW stopped: PLAY pressed and let go */
        CHECK(nsent == 2 && ((sent[0] >> 8) & 0xFFu) == 0x90u && ((sent[0] >> 16) & 127u) == 94u && ((sent[0] >> 24) & 127u) == 127u &&
              ((sent[1] >> 24) & 127u) == 0u && CBL(0) == AM_CBL_MACKIE);
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(nsent == 2 && am.pedal == 0);             /* (TAP: the release does nothing; no CC 64) */
        am_mk.led[94u >> 3] |= (uint8_t)(1u << (94u & 7u));   /* the DAW plays (its PLAY LED) */
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);                          /* .. the pedal: STOP */
        CHECK(nsent == 2 && ((sent[0] >> 16) & 127u) == 93u);
        ev(AM_EV_PEDAL, 0, 0);
        am_mk.led[94u >> 3] &= (uint8_t)~(1u << (94u & 7u));
        am.dpmode = AM_DPM_MOMENT;                      /* MOMENTARY PLAY / STOP: plays while held */
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);
        CHECK(nsent == 2 && ((sent[0] >> 16) & 127u) == 94u);
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(nsent == 4 && ((sent[2] >> 16) & 127u) == 93u);
        am.dped = AM_DP_CYCLE;                          /* MOMENTARY CYCLE: on while held, off again */
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);
        ev(AM_EV_PEDAL, 0, 1);                          /* (a repeat: nothing) */
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(nsent == 4 && ((sent[0] >> 16) & 127u) == 86u && ((sent[2] >> 16) & 127u) == 86u);
        am.dpmode = AM_DPM_TAP;
        am.dped = AM_DP_REC;
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(nsent == 2 && ((sent[0] >> 16) & 127u) == 95u);
        am.dped = AM_DP_OFF;                            /* OFF: CC 64 as in the other modes */
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 64 && d2 == 127);
        am.dped = AM_DP_PLAYSTOP;                       /* (held as CC 64: its release still ends the sustain) */
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 64 && d2 == 0 && am.pedal == 0);
        am_pers_set(AM_P_DUMB);                         /* the other modes: CC 64 whatever DAW PEDAL says */
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 64 && d2 == 127);
        ev(AM_EV_PEDAL, 0, 0);
        /* the GLOBAL rows */
        CHECK(am_grows(r) == 39 && r[36] == (AM_GR_DPEDAL << 2) && r[37] == (AM_GR_DPMODE << 2));
        am_grow_text(r[36], l, v, sizeof l);
        CHECK(strcmp(l, "DAW PEDAL") == 0 && strcmp(v, "PLAY/STOP") == 0);
        am_page_to(AM_PG_GLOBAL);
        am.grow = 36;
        am_glob_turn(-1);
        CHECK(am.dped == AM_DP_OFF);
        am_grow_text(r[36], l, v, sizeof l);
        CHECK(strcmp(v, "OFF (CC 64)") == 0);
        am_glob_turn(-1);
        CHECK(am.dped == AM_DP_ALL - 1u);               /* (v13: past DROP, every Mackie button; the last: SHIFT + F8) */
        am_grow_text(r[36], l, v, sizeof l);
        CHECK(strcmp(v, am_mk_fn_name(AM_MKF_N - 1u)) == 0 && strstr(v, "8") != 0);
        am_glob_turn(1);
        am_glob_turn(1);
        am.grow = 37;
        am_glob_turn(1);
        am_grow_text(r[37], l, v, sizeof l);
        CHECK(am.dped == AM_DP_PLAYSTOP && am.dpmode == AM_DPM_MOMENT && strcmp(l, "DAW PEDAL MODE") == 0 &&
              strcmp(v, "MOMENTARY") == 0);
        am_grow_fix();
        am.dirty |= AM_D_ALL;
        redraw();
        dump("global_daw_pedal");
        /* the editor link: GLOBAL_UP [7] 3, [19] [20]; GLOBAL with [9] 3 sets them, a bad one refused */
        am_glob_pack(o);
        CHECK(o[7] == 3 && o[19] == AM_DP_PLAYSTOP && o[20] == AM_DPM_MOMENT);
        {
            uint8_t m[3 + 21] = {AM_VH_GLOBAL, 1, 1, 30, 0, 0, 0, 0, 0, 3};
            memcpy(m + 10, am.sport, AM_SRC_N);
            memcpy(m + 10 + AM_SRC_N, am.sch, 4);
            m[21] = AM_DP_UNDO;
            m[22] = AM_DPM_TAP;
            am_glob_in(m);
            CHECK(am.dped == AM_DP_UNDO && am.dpmode == AM_DPM_TAP);
            m[21] = AM_DP_ALL;
            am_glob_in(m);
            CHECK(am.dped == AM_DP_UNDO);
            m[9] = 1;                                   /* (a 2q editor: the pedal kept) */
            m[21] = AM_DP_STOP;
            am_glob_in(m);
            CHECK(am.dped == AM_DP_UNDO);
        }
        /* saved, and a v11 record read as PLAY / STOP, TAP */
        am.dped = AM_DP_MARKER;
        am.dpmode = AM_DPM_MOMENT;
        am_save_now();
        CHECK(am_st.cur.dped == AM_DP_MARKER && am_st.cur.dpmode == AM_DPM_MOMENT);
        {
            am_rec_t a = am_st.cur, b;
            a.ver = 11u;
            memset(a.kdisp, 0x55, sizeof a.kdisp);
            a.dped = 0x55;
            a.dpmode = 0x55;
            a.crc = am_crc32(&a, AM_ST_REC - 4u);
            CHECK(am_rec_v45_valid(&a, 11u));
            am_rec_migrate_v45(&b, &a);
            CHECK(b.ver == AM_ST_VER && b.dped == AM_DP_PLAYSTOP && b.dpmode == AM_DPM_TAP);
        }
        am.dped = AM_DP_PLAYSTOP;
        am.dpmode = AM_DPM_TAP;
        am_page_to(AM_PG_KNOBS);
    }

    /* ===== stage 3: FM1 REMOTE, the SMK side (the pads as the FM-1's white keys, KEYS PANEL, < >, MASTER / track
     * volumes over op 4, the FM-1's LEDs on the buttons and pads) ===== */
    {
#define W(i) wire[i]
        uint8_t fr[5 + 42 + 116];
        am_card_t c[8];
        am_pers_set(AM_P_REMOTE);
        memset(fr, 0, sizeof fr);
        fr[0] = 0x7D; fr[1] = 0x46; fr[2] = 0x4C; fr[3] = 0x54; fr[4] = 7;
        fr[6] = (uint8_t)(1u << (FB_SEQ - 7) | 1u << (FB_PLAY - 7));   /* lb: SEQ, PLAY lit */
        fr[8] = 1;                                      /* lk: key 0 (F3) lit (bit 0); key 9 (D4) dim */
        fr[5 + 9 + 1] = (uint8_t)(1u << (9 - 7));
        memcpy(fr + 5 + 18, "BASS 1", 6);
        am_pers_rx_sysex(fr, sizeof fr);
        CHECK(amp.linked && amp.lb == ((1u << FB_SEQ) | (1u << FB_PLAY)) && amp.lk == 1u && amp.dk == (1u << 9));
        CHECK(am_remote_btn_lit(AM_B_SEQ) && am_remote_btn_lit(AM_B_SEQ_PLAY) && !am_remote_btn_lit(AM_B_FX) &&
              !am_remote_btn_lit(AM_B_KNOB_BANK));
        redraw();
        CHECK(padled_rgb[8] == 0xE6E6E6u && padled_rgb[0] == 0 && padled_rgb[13] == 0x181818u);   /* (pad 9: lower row
                                                         * first, F3; pad 14: white key 6, D4, dim) */
        dump("remote_pads_lit");
        /* a pad: the FM-1's white key, held while it is (op 3 k0..k3) */
        nwire = 0;
        ev(AM_EV_PAD, 8, 100);
        CHECK(nwire == 1 && W(5) == 3 && W(8) == 1 && W(9) == 0 && W(10) == 0 && W(11) == 0 && W(19) == 0xF7);
        ev(AM_EV_PAD, 1, 100);                          /* upper row, 2nd: white key 10 (A4: key 16) */
        CHECK(nwire == 2 && W(8) == 1 && W(9) == 0 && W(10) == (1u << (16 - 14)));
        redraw();
        CHECK(padled_rgb[8] == 0xFF3C00u && padled_rgb[1] == 0xFF3C00u);
        ev(AM_EV_PAD, 8, 0);
        ev(AM_EV_PAD, 1, 0);
        CHECK(nwire == 4 && W(8) == 0 && W(10) == 0);
        /* the keybed: MIDI notes, KEYS PANEL (FADER BANK): the FM-1's keys */
        nsent = 0;
        nwire = 0;
        am.oct = 0;
        ev(AM_EV_KEY, 5, 100);                          /* F3 (48 + 5 = 53): a MIDI note */
        CHECK(nsent == 1 && nwire == 0);
        ev(AM_EV_KEY, 5, 0);
        press(AM_B_FADER_BANK);
        CHECK(am.rkeys == 1);
        nsent = 0;
        ev(AM_EV_KEY, 5, 100);                          /* F3: FM-1 key 0 */
        ev(AM_EV_KEY, 31, 100);                         /* G5 (79): key 26 */
        ev(AM_EV_KEY, 0, 100);                          /* C3: below F3, nothing */
        CHECK(nsent == 0 && am.rkey[5] == 1 && am.rkey[31] == 27 && am.rkey[0] == 0 && W(8) == 1 && W(11) == (1u << (26 - 21)));
        redraw();
        dump("remote_keys_panel");
        press(AM_B_FADER_BANK);                         /* back to MIDI: the FM-1 keys let go */
        CHECK(am.rkeys == 0 && am.rkey[5] == 0 && W(8) == 0 && W(11) == 0 && nsent == 0);
        ev(AM_EV_KEY, 5, 0);
        ev(AM_EV_KEY, 31, 0);
        ev(AM_EV_KEY, 0, 0);
        CHECK(nsent == 0 && W(8) == 0);                 /* (the releases: nothing more) */
        /* the printed buttons: each its FM-1 button, held while it is (op 3 b0 b1), all 14 once */
        {
            static const uint8_t BM[14][2] = {
                {AM_B_PATCH, FB_HOME}, {AM_B_PARA, FB_SAVE}, {AM_B_ARP, FB_ARP}, {AM_B_SEQ, FB_SEQ}, {AM_B_FX, FB_FX},
                {AM_B_SEQ_PLAY, FB_PLAY}, {AM_B_SEQ_REC, FB_REC}, {AM_B_NOTE_REPEAT, FB_SCL}, {AM_B_SCALE, FB_ENV},
                {AM_B_CHORD, FB_LFO}, {AM_B_BT, FB_EDIT}, {AM_B_GLOBE, FB_GLO}, {AM_B_OCT_DN, FB_OCTDN}, {AM_B_OCT_UP, FB_OCTUP}};
            uint32_t seen = 0, k;
            for (k = 0; k < 14u; k++) {
                uint32_t was_lb = amp.lb;
                int wait = BM[k][0] == AM_B_ARP || BM[k][0] == AM_B_GLOBE;
                nwire = 0;
                ev(AM_EV_BTN, BM[k][0], 1);
                if (wait) {                             /* (waits for a key; tapped: pressed there for 60 ms) */
                    CHECK(nwire == 0);
                    ev(AM_EV_BTN, BM[k][0], 0);
                }
                CHECK(W(5) == 3 && ((uint32_t)W(6) | (uint32_t)W(7) << 7) == (1u << BM[k][1]));
                if (wait) {
                    fm1_ms += 30; am_pers_poll();
                    CHECK(amp.btns == (1u << BM[k][1]));
                    fm1_ms += 40; am_pers_poll();
                } else
                ev(AM_EV_BTN, BM[k][0], 0);
                CHECK(W(5) == 3 && W(6) == 0 && W(7) == 0);
                amp.lb = 1u << BM[k][1];                /* its light on the same button */
                CHECK(am_remote_btn_lit(BM[k][0]));
                amp.lb = was_lb;
                seen |= 1u << BM[k][1];
            }
            CHECK(seen == 0x3FFFu && am.pers == AM_P_REMOTE);
        }
        /* MIDI CTRL's keybed here: GLOBE / ARP + keys, nothing of them to the FM-1 */
        {
#define BTNS amp.btns
#define KEYS_(k) (ev(AM_EV_KEY, (k), 100), ev(AM_EV_KEY, (k), 0))
            am_kx_t kx0 = am.kx;
            am_kb_t kb0 = am.kb;
            uint8_t kch0 = am.kb.ch;
            uint32_t n0;
            CHECK(am.rch == 0);
            nwire = 0; nsent = 0;
            ev(AM_EV_BTN, AM_B_GLOBE, 1);
            KEYS_(2);                                   /* GLOBE + D3: channel 3 */
            ev(AM_EV_BTN, AM_B_GLOBE, 0);
            fm1_ms += 100; am_pers_poll();
            CHECK(am.rch == 3 && am.kb.ch == kch0 && nwire == 0 && nsent == 0 && !strcmp(am.bn_v, "3"));
            ev(AM_EV_KEY, 5, 100);
            CHECK(nsent == 1 && ((sent[0] >> 8) & 0xFFu) == 0x92u);
            ev(AM_EV_KEY, 5, 0);
            am_pers_foot(am.msg, sizeof am.msg);
            am.msg[0] = 0;
            ev(AM_EV_BTN, AM_B_GLOBE, 1);
            KEYS_(2);                                   /* again: the FM-1's track */
            ev(AM_EV_BTN, AM_B_GLOBE, 0);
            CHECK(am.rch == 0 && !strcmp(am.bn_v, "FM-1 TRACK"));
            ev(AM_EV_BTN, AM_B_ARP, 1);                 /* ARP + G#3 LATCH, + C5 the rate */
            KEYS_(8);
            KEYS_(24);
            ev(AM_EV_BTN, AM_B_ARP, 0);
            fm1_ms += 100; am_pers_poll();
            CHECK(am.kx.latch != kx0.latch && am.kx.rate == AM_SC_RATE[0] && am.kx.on == kx0.on && nwire == 0);
            am_kx_set(&kx0);
            /* SCALE, CHORD, NOTE REPEAT: the FM-1's at once, a key with them plays */
            nsent = 0;
            ev(AM_EV_BTN, AM_B_SCALE, 1);
            CHECK(BTNS == (1u << FB_ENV));
            ev(AM_EV_KEY, 26, 100);
            CHECK(nsent == 1 && am.kb.root == kb0.root && am.kb.scale == kb0.scale);
            ev(AM_EV_KEY, 26, 0);
            ev(AM_EV_BTN, AM_B_SCALE, 0);
            CHECK(BTNS == 0);
            ev(AM_EV_BTN, AM_B_GLOBE, 1);
            ev(AM_EV_BTN, AM_B_SEQ_PLAY, 1);              /* GLOBE + another button: the FM-1's both */
            CHECK(BTNS == (1u << FB_GLO | 1u << FB_PLAY));
            ev(AM_EV_BTN, AM_B_SEQ_PLAY, 0);
            ev(AM_EV_BTN, AM_B_GLOBE, 0);
            fm1_ms += 100; am_pers_poll();
            CHECK(BTNS == 0);
            {                                           /* GLOBE + ARP, NOTE REPEAT, CHORD, SCALE: the SMK's on / off */
                static const uint8_t GB[3] = {AM_B_ARP, AM_B_NOTE_REPEAT, AM_B_CHORD}, GO[3] = {AM_KXO_ARP, AM_KXO_RPT, AM_KXO_CHORD};
                uint32_t g;
                for (g = 0; g < 6u; g++) {
                    uint8_t on = am.kx.on;
                    ev(AM_EV_BTN, AM_B_GLOBE, 1);
                    ev(AM_EV_BTN, GB[g % 3u], 1);
                    ev(AM_EV_BTN, g & 1u ? AM_B_GLOBE : GB[g % 3u], 0);   /* (either let go first) */
                    ev(AM_EV_BTN, g & 1u ? GB[g % 3u] : AM_B_GLOBE, 0);
                    fm1_ms += 100; am_pers_poll();
                    CHECK((on ^ am.kx.on) == GO[g % 3u] && BTNS == 0 && am.kxb_dn == 0);
                }
                g = am.kb.scale;
                ev(AM_EV_BTN, AM_B_GLOBE, 1);
                ev(AM_EV_BTN, AM_B_SCALE, 1);
                ev(AM_EV_BTN, AM_B_SCALE, 0);
                CHECK((am.kb.scale == AM_SC_CHROM) != (g == AM_SC_CHROM) && BTNS == 0);
                g = am.kx.on;
                ev(AM_EV_BTN, AM_B_CHORD, 1);           /* GLOBE + CHORD + a key: SPLIT, CHORD as it was */
                KEYS_(12);
                ev(AM_EV_BTN, AM_B_CHORD, 0);
                ev(AM_EV_BTN, AM_B_GLOBE, 0);
                fm1_ms += 100; am_pers_poll();
                CHECK(am.split == AM_SPL_SINGLE && am.spoint == 12 && am.kx.on == g && BTNS == 0);
                am_split_set(AM_SPL_OFF, 0);
            }
            am_kx_set(&kx0);
            am.kb = kb0;
            am.kx.on = AM_KXO_CHORD;
            nsent = 0;
            ev(AM_EV_KEY, 12, 100);
            fm1_ms += 500; am_pers_poll();
            CHECK(nsent >= 3 && ((sent[0] >> 4) & 15u) == 0);
            ev(AM_EV_KEY, 12, 0);
            am.kx.on = AM_KXO_ARP;                      /* ARP: a key held, its steps; let go: ended */
            nsent = 0;
            ev(AM_EV_KEY, 12, 100);
            for (n0 = 0; n0 < 200u; n0++) { fm1_ms += 10; am_pers_poll(); }
            CHECK(nsent >= 4);
            ev(AM_EV_KEY, 12, 0);
            for (n0 = 0; n0 < 50u; n0++) { fm1_ms += 10; am_pers_poll(); }
            CHECK(am.anote == 0);
            am_kx_set(&kx0);
            /* the FM-1's own holds: ARP + a pad at once; ARP alone after 400 ms; then a key: no tap there */
            nwire = 0;
            ev(AM_EV_BTN, AM_B_ARP, 1);
            ev(AM_EV_PAD, 8, 100);
            CHECK(nwire == 2 && BTNS == (1u << FB_ARP) && W(8) == 1);
            ev(AM_EV_PAD, 8, 0);
            ev(AM_EV_BTN, AM_B_ARP, 0);
            fm1_ms += 100; am_pers_poll();
            CHECK(BTNS == 0);
            ev(AM_EV_BTN, AM_B_ARP, 1);
            nwire = 0;
            fm1_ms += 390; am_pers_poll();
            CHECK(nwire == 0 || BTNS == 0);
            fm1_ms += 20; am_pers_poll();
            CHECK(BTNS == (1u << FB_ARP));
            KEYS_(8);
            ev(AM_EV_BTN, AM_B_ARP, 0);
            fm1_ms += 200; am_pers_poll();
            CHECK(BTNS == (1u << FB_ARP));
            fm1_ms += 600; am_pers_poll();
            CHECK(BTNS == 0);
            am_kx_set(&kx0);
            am.kb = kb0;
#undef BTNS
#undef KEYS_
        }
        /* < >: Program Change on the FM-1's selected track, on port 1 (cable 0) */
#define LAST sent[nsent - 1]
#define FACE(tr, nm) (fr[5 + 13] = (tr), memcpy(fr + 5 + 18, nm, 6), am_pers_rx_sysex(fr, sizeof fr))
        am.oct = 0;
        FACE(2, "BASS 1");
        nwire = 0;
        press(AM_B_RIGHT);                              /* the first: program 0 */
        CHECK(nwire == 0 && LAST == (0x0Cu | 0xC2u << 8));
        fm1_ms += 500; FACE(2, "BASS 2"); press(AM_B_RIGHT);
        CHECK(LAST == (0x0Cu | 0xC2u << 8 | 1u << 16));
        fm1_ms += 500; FACE(2, "BASS 3"); press(AM_B_RIGHT);
        CHECK(LAST == (0x0Cu | 0xC2u << 8 | 2u << 16));
        fm1_ms += 500; press(AM_B_RIGHT);               /* 2 changed nothing (past the last): still 2 */
        CHECK(LAST == (0x0Cu | 0xC2u << 8 | 2u << 16));
        fm1_ms += 500; press(AM_B_LEFT);                /* .. and back: 0 */
        CHECK(LAST == (0x0Cu | 0xC2u << 8));
        press(AM_B_LEFT);
        CHECK(LAST == (0x0Cu | 0xC2u << 8));
        FACE(1, "LEAD 1"); press(AM_B_RIGHT);           /* another track: its own number */
        CHECK(LAST == (0x0Cu | 0xC1u << 8));
        /* the keybed, the wheels, the pedal: that track's channel, port 1 whatever GLOBAL's ports are */
        nsent = 0;
        ev(AM_EV_KEY, 0, 90);
        CHECK(nsent == 1 && LAST == (0x09u | 0x91u << 8 | 48u << 16 | 90u << 24));
        FACE(3, "PAD  1");                              /* (the track changes: the note ends where it began) */
        ev(AM_EV_KEY, 0, 0);
        CHECK(nsent == 2 && (LAST & 0xFFFFFFu) == (0x08u | 0x81u << 8 | 48u << 16));
        ev(AM_EV_BEND, 0, 8191);
        CHECK(LAST == (0x0Eu | 0xE3u << 8 | 127u << 16 | 127u << 24));
        ev(AM_EV_MODW, 0, 100);
        CHECK(LAST == (0x0Bu | 0xB3u << 8 | 1u << 16 | 100u << 24));
        nsent = 0;
        FACE(0, "PAD  2");                              /* the wheels held: 3 at rest, 0 takes them */
        CHECK(nsent == 4 && sent[0] == (0x0Eu | 0xE3u << 8 | 64u << 24) && sent[1] == (0x0Eu | 0xE0u << 8 | 127u << 16 | 127u << 24) &&
              sent[2] == (0x0Bu | 0xB3u << 8 | 1u << 16) && sent[3] == (0x0Bu | 0xB0u << 8 | 1u << 16 | 100u << 24));
        ev(AM_EV_BEND, 0, 0);
        ev(AM_EV_MODW, 0, 0);
        CHECK(LAST == (0x0Bu | 0xB0u << 8 | 1u << 16));
        ev(AM_EV_PEDAL, 0, 1);
        CHECK(LAST == (0x0Bu | 0xB0u << 8 | 64u << 16 | 127u << 24));
        ev(AM_EV_PEDAL, 0, 0);
        press(AM_B_OCT_UP);                             /* OCT+: the FM-1's button and the keybed */
        ev(AM_EV_KEY, 0, 90);
        CHECK(am.oct == 1 && LAST == (0x09u | 0x90u << 8 | 60u << 16 | 90u << 24));
        ev(AM_EV_KEY, 0, 0);
        press(AM_B_OCT_DN);
        CHECK(am.oct == 0);
#undef LAST
#undef FACE
        /* K1 MASTER, the faders the tracks' volumes: op 4 */
        turn(0, 1, 100);
        CHECK(W(5) == 4 && W(6) == 0 && W(7) == 65 && W(8) == 0xF7 && wire_n == 9);
        am_pers_cards(c);
        CHECK(strcmp(c[0].label, "MASTER") == 0 && strcmp(c[0].val, "+") == 0 && !c[0].dim);
        {                                               /* the faders: the selected track's CUTOFF RESONANCE DELAY REVERB */
            static const uint8_t FC[4] = {74, 71, 94, 91};
            static const char *const FL[4] = {"CUTOFF", "RESONANCE", "DELAY", "REVERB"};
            uint32_t k;
            fr[5 + 13] = 2;
            am_pers_rx_sysex(fr, sizeof fr);
            for (k = 0; k < 4u; k++) {
                ev(AM_EV_FADER, k, (int)(20u + k));
                CHECK(sent[nsent - 1] == (0x0Bu | 0xB2u << 8 | (uint32_t)FC[k] << 16 | (20u + k) << 24) && strstr(am.msg, FL[k]) != 0);
            }
        }
        /* the link gone: no LEDs; leaving FM1 REMOTE lets go of the keys */
        fm1_ms += 4000;
        AM_PROTO_PANEL.poll();
        CHECK(!amp.linked && amp.lb == 0 && !am_remote_btn_lit(AM_B_SEQ));
        ev(AM_EV_PAD, 3, 100);
        am_pers_set(AM_P_DUMB);
        CHECK(am.rpads == 0 && amp.keys == 0 && amp.on == 0);
        ev(AM_EV_PAD, 3, 0);
#undef W
    }

    /* ===== V2: the plugin action transport (am_v2.c) inside AM_VH_V2 reports, a simulated helper: nothing before its
     * CAPABILITY_SYNC; then ours and DISCOVER; register (handles, the same identity the same handle, bad identities,
     * every slot taken: BUSY), trigger and its result (the wrong one: dropped; none: TIMEOUT), FEEDBACK, UPDATE,
     * unknown / bad reports, UNREGISTER, the link gone (UNAVAIL, kept) and back (the same handle) ===== */
    {
#define V2IN(cmd, pl, n)                                                                                               \
    do {                                                                                                               \
        uint8_t *q_ = am_vr[am_vr_w % AM_VR];                                                                          \
        memset(q_, 0, AM_VH_N);                                                                                        \
        q_[0] = AM_VH_V2; q_[2] = AM_V2_VER; q_[3] = (cmd); q_[4] = (uint8_t)(n);                                      \
        memcpy(q_ + 5, (pl), (n));                                                                                     \
        am_vr_w++;                                                                                                     \
        am_pers_poll();                                                                                                \
    } while (0)
#define V2UP(k) (VQ(k)[0] == AM_VH_V2 && VQ(k)[2] == AM_V2_VER)
        static const uint8_t caps[4] = {2, 0, 1, 0};
        static const uint8_t rping[] = "\x07" "com.arbi.test\0ping", rpong[] = "\x08" "com.arbi.test\0pong";
        static const uint8_t rbad[] = "\x09" "com.arbi.test\0";
        uint8_t pl[60];
        uint32_t k, bad0;
        am_pers_set(AM_P_DUMB);
        memset(&am_v2, 0, sizeof am_v2);
        am_vq_r = am_vq_w;
        V2IN(AM_V2_REGISTER, rping, sizeof rping);      /* before CAPABILITY_SYNC: dropped, nothing up but HELLO */
        CHECK(amm.linked && !am_v2.on && am_v2.bad == 1 && am_v2.a[0].state == AM_V2S_EMPTY);
        for (k = 0; k < VQN(); k++)
            CHECK(!V2UP(k));
        am_vq_r = am_vq_w;
        V2IN(AM_V2_CAPS, caps, 4);                      /* the helper speaks V2: ours, then DISCOVER */
        CHECK(am_v2.on && am_v2.hcaps == 1 && VQN() == 2 && V2UP(0) && VQ(0)[3] == AM_V2_CAPS && VQ(0)[4] == 6 &&
              VQ(0)[5] == 2 && VQ(0)[7] == AM_V2_CAPS_SMK && VQ(0)[9] == AM_V2_N && VQ(0)[10] == AM_V2_MAX &&
              V2UP(1) && VQ(1)[3] == AM_V2_DISCOVER && VQ(1)[4] == 0);
        am_vq_r = am_vq_w;
        V2IN(AM_V2_REGISTER, rping, sizeof rping);      /* handle 0 */
        CHECK(VQN() == 1 && V2UP(0) && VQ(0)[3] == AM_V2_RESULT && VQ(0)[5] == 7 && VQ(0)[6] == AM_V2R_SUCCESS &&
              VQ(0)[7] == 0 && am_v2.a[0].state == AM_V2S_AVAILABLE && strcmp(am_v2.a[0].aid, "ping") == 0);
        am_vq_r = am_vq_w;
        V2IN(AM_V2_REGISTER, rpong, sizeof rpong);      /* handle 1 */
        V2IN(AM_V2_REGISTER, rping, sizeof rping);      /* again: handle 0, no new slot */
        V2IN(AM_V2_REGISTER, rbad, sizeof rbad);        /* no action id: INVALID */
        CHECK(VQN() == 3 && VQ(0)[7] == 1 && VQ(1)[5] == 7 && VQ(1)[7] == 0 && VQ(2)[5] == 9 && VQ(2)[6] == AM_V2R_INVALID &&
              VQ(2)[7] == 0xFF && am_v2.a[2].state == AM_V2S_EMPTY);
        /* a control used: TRIGGER handle 0, PRESS, value 1, from PATCH pad 10 on page 3 */
        am_vq_r = am_vq_w;
        CHECK(am_v2_trigger(0, AM_V2T_PRESS, 1, 5, 2, 9) == 1 && am_v2.a[0].state == AM_V2S_ACTIVE && am_v2.a[0].trig == 1);
        CHECK(VQN() == 1 && V2UP(0) && VQ(0)[3] == AM_V2_TRIGGER && VQ(0)[4] == 8 && VQ(0)[6] == 0 &&
              VQ(0)[7] == AM_V2T_PRESS && VQ(0)[8] == 1 && VQ(0)[9] == 0 && VQ(0)[10] == 5 && VQ(0)[11] == 2 && VQ(0)[12] == 9);
        pl[0] = (uint8_t)(VQ(0)[5] + 1); pl[1] = AM_V2R_SUCCESS; pl[2] = 0;   /* another trigger's result: dropped */
        bad0 = am_v2.bad;
        V2IN(AM_V2_RESULT, pl, 3);
        CHECK(am_v2.bad == bad0 + 1 && am_v2.a[0].state == AM_V2S_ACTIVE);
        pl[0] = VQ(0)[5];                               /* its own: done */
        V2IN(AM_V2_RESULT, pl, 3);
        CHECK(am_v2.a[0].state == AM_V2S_AVAILABLE && am_v2.a[0].last == AM_V2R_SUCCESS);
        am_vq_r = am_vq_w;
        CHECK(am_v2_trigger(0, AM_V2T_TURN, -3, 6, 2, 1) == 1 && VQ(0)[8] == 0xFD && VQ(0)[9] == 0xFF);   /* (-3 LE) */
        for (k = 0; k < AM_V2_TMO_MS / 500u + 1u; k++) {   /* no result: TIMEOUT (the link kept by pings) */
            HELPER(AM_VH_PING, 0, 0, 0);
            run_ms(500);
        }
        CHECK(am_v2.a[0].state == AM_V2S_AVAILABLE && am_v2.a[0].last == AM_V2R_TIMEOUT && amm.linked);
        /* FEEDBACK: text, value, LED; UPDATE: the parameters (17: INVALID) */
        pl[0] = 1; pl[1] = AM_V2F_TEXT; memcpy(pl + 2, "TRACK 4", 7);
        V2IN(AM_V2_FEEDBACK, pl, 9);
        pl[0] = 1; pl[1] = AM_V2F_VALUE; pl[2] = 0xFB; pl[3] = 0xFF;
        V2IN(AM_V2_FEEDBACK, pl, 4);
        pl[0] = 1; pl[1] = AM_V2F_LED; pl[2] = 1;
        V2IN(AM_V2_FEEDBACK, pl, 3);
        CHECK(strcmp(am_v2.a[1].text, "TRACK 4") == 0 && am_v2.a[1].val == -5 && am_v2.a[1].led == 1);
        am_vq_r = am_vq_w;
        pl[0] = 11; pl[1] = 1; pl[2] = 3; pl[3] = 4; pl[4] = 1; pl[5] = 0x7F;
        V2IN(AM_V2_UPDATE, pl, 6);
        pl[0] = 12; pl[2] = 17;
        V2IN(AM_V2_UPDATE, pl, 6);
        CHECK(VQN() == 2 && VQ(0)[5] == 11 && VQ(0)[6] == AM_V2R_SUCCESS && VQ(1)[5] == 12 && VQ(1)[6] == AM_V2R_INVALID &&
              am_v2.a[1].np == 3 && am_v2.a[1].par[0] == 4 && am_v2.a[1].par[2] == 0x7F);
        /* unknown command: UNSUPPORTED; another version, a length past the report: dropped, nothing up */
        am_vq_r = am_vq_w;
        pl[0] = 13;
        V2IN(0x4F, pl, 1);
        CHECK(VQN() == 1 && VQ(0)[5] == 13 && VQ(0)[6] == AM_V2R_UNSUPPORTED);
        am_vq_r = am_vq_w;
        bad0 = am_v2.bad;
        memset(pl, 'a', sizeof pl);
        V2IN(AM_V2_REGISTER, pl, 60);                   /* (60 > 59: past the report) */
        {
            uint8_t *q = am_vr[am_vr_w % AM_VR];
            memset(q, 0, AM_VH_N);
            q[0] = AM_VH_V2; q[2] = 3; q[3] = AM_V2_REGISTER; q[4] = sizeof rpong;
            memcpy(q + 5, rpong, sizeof rpong);
            am_vr_w++;
            am_pers_poll();
        }
        CHECK(am_v2.bad == bad0 + 2 && VQN() == 0);
        /* UNREGISTER: UNAVAIL, kept; no trigger for it */
        am_vq_r = am_vq_w;
        pl[0] = 14; pl[1] = 1;
        V2IN(AM_V2_UNREGISTER, pl, 2);
        CHECK(VQN() == 1 && VQ(0)[6] == AM_V2R_SUCCESS && am_v2.a[1].state == AM_V2S_UNAVAIL &&
              strcmp(am_v2.a[1].aid, "pong") == 0 && am_v2_trigger(1, AM_V2T_PRESS, 1, 5, 0, 0) == 0);
        /* every slot taken: BUSY */
        for (k = 2; k < AM_V2_N; k++) {
            uint8_t r[20];
            r[0] = (uint8_t)k;
            memcpy(r + 1, "com.x\0a", 8);
            r[7] = (uint8_t)('a' + k);
            r[8] = 0;
            V2IN(AM_V2_REGISTER, r, 9);
        }
        am_vq_r = am_vq_w;
        {
            uint8_t r[] = "\x20" "com.x\0zz";
            V2IN(AM_V2_REGISTER, r, sizeof r);
        }
        CHECK(VQN() == 1 && VQ(0)[6] == AM_V2R_BUSY && am_v2.a[AM_V2_N - 1u].state == AM_V2S_AVAILABLE);
        /* the link gone: no V2, every action UNAVAIL (kept); back: CAPABILITY_SYNC, the same identity the same handle */
        run_ms(AM_LINK_MS + 100u);
        CHECK(!amm.linked && !am_v2.on && am_v2.a[0].state == AM_V2S_UNAVAIL && strcmp(am_v2.a[0].pid, "com.arbi.test") == 0 &&
              am_v2_trigger(0, AM_V2T_PRESS, 1, 5, 0, 0) == 0);
        V2IN(AM_V2_CAPS, caps, 4);
        am_vq_r = am_vq_w;
        V2IN(AM_V2_REGISTER, rpong, sizeof rpong);
        CHECK(VQN() == 1 && VQ(0)[6] == AM_V2R_SUCCESS && VQ(0)[7] == 1 && am_v2.a[1].state == AM_V2S_AVAILABLE &&
              am_v2.a[0].state == AM_V2S_UNAVAIL);
        /* PATCH ACTION pads / knobs: the slot's identity from the helper (AM_VH_PP_ACT), a press / release / turn: TRIGGER
         * with the control; no identity, the plugin gone: said, nothing sent; a result not SUCCESS: said; FEEDBACK:
         * the card's text, the pad's LED; the slots kept with the titles (their CRC in PP_INFO_UP) */
        {
#define PPACT(slot, ids, n)                                                                                            \
    do {                                                                                                               \
        uint8_t *q_ = am_vr[am_vr_w % AM_VR];                                                                          \
        memset(q_, 0, AM_VH_N);                                                                                        \
        q_[0] = AM_VH_PP_ACT; q_[2] = (slot);                                                                          \
        memcpy(q_ + 3, (ids), (n));                                                                                    \
        am_vr_w++;                                                                                                     \
        am_pers_poll();                                                                                                \
    } while (0)
            char nm[16];
            uint8_t rgb[3];
            uint32_t crc;
            PPACT(2, "com.arbi.test\0pong", 19);
            PPACT(4, "com.arbi.test\0ping", 19);
            PPACT(5, "com arbi\0x", 11);                /* (a space: not an identity, ignored) */
            CHECK(strcmp(apt.act[2][0], "com.arbi.test") == 0 && strcmp(apt.act[2][1], "pong") == 0 &&
                  strcmp(apt.act[4][1], "ping") == 0 && !apt.act[5][0][0] && apt.st_ms);
            am_page_to(AM_PG_PATCH);
            am_pp_goto(0);
            apt.pg[0].pad[4].t = AM_PK_ACTION; apt.pg[0].pad[4].a = 2;
            apt.pg[0].pad[5].t = AM_PK_ACTION; apt.pg[0].pad[5].a = 3;   /* (slot 3: nothing set) */
            apt.pg[0].pad[6].t = AM_PK_ACTION; apt.pg[0].pad[6].a = 4;   /* (ping: UNAVAIL) */
            apt.pg[0].knob[3].t = AM_KT_ACTION; apt.pg[0].knob[3].a = 2;
            CHECK(am_pp_pad_ok(&apt.pg[0].pad[4]) && am_pp_knob_ok(&apt.pg[0].knob[3]));
            apt.pg[0].pad[7].t = AM_PK_ACTION; apt.pg[0].pad[7].a = AM_PP_ACTS;
            CHECK(!am_pp_pad_ok(&apt.pg[0].pad[7]));
            apt.pg[0].pad[7].t = 0; apt.pg[0].pad[7].a = 0;
            am_vq_r = am_vq_w;
            ev(AM_EV_PAD, 4, 100);
            ev(AM_EV_PAD, 4, 0);
            turn(3, -1, 50);
            CHECK(VQN() == 3 && V2UP(0) && VQ(0)[3] == AM_V2_TRIGGER && VQ(0)[6] == 1 && VQ(0)[7] == AM_V2T_PRESS &&
                  VQ(0)[8] == 100 && VQ(0)[10] == 5 && VQ(0)[11] == 0 && VQ(0)[12] == 4 &&
                  VQ(1)[7] == AM_V2T_RELEASE && VQ(1)[8] == 0 &&
                  VQ(2)[7] == AM_V2T_TURN && VQ(2)[8] == 0xFF && VQ(2)[9] == 0xFF && VQ(2)[10] == 6 && VQ(2)[12] == 3);
            pl[0] = VQ(2)[5]; pl[1] = AM_V2R_FAILED; pl[2] = 1;   /* the turn's result: FAILED, said */
            V2IN(AM_V2_RESULT, pl, 3);
            CHECK(strcmp(am.msg, "PLUGIN FAILED") == 0);
            am_vq_r = am_vq_w;
            ev(AM_EV_PAD, 5, 100); ev(AM_EV_PAD, 5, 0);
            CHECK(VQN() == 0 && strcmp(am.msg, "NO ACTION SET") == 0);
            ev(AM_EV_PAD, 6, 100); ev(AM_EV_PAD, 6, 0);
            CHECK(VQN() == 0 && strcmp(am.msg, "PLUGIN NOT THERE") == 0);
            am_v2.a[1].text[0] = 0;                     /* (no FEEDBACK text: the action id; "TRACK 4" above) */
            am_pp_act_name(2, nm, sizeof nm);
            CHECK(strcmp(nm, "pong") == 0);
            pl[0] = 1; pl[1] = AM_V2F_TEXT; memcpy(pl + 2, "MUTE ON", 7);
            V2IN(AM_V2_FEEDBACK, pl, 9);
            pl[0] = 1; pl[1] = AM_V2F_LED; pl[2] = 1;
            V2IN(AM_V2_FEEDBACK, pl, 3);
            am_pp_act_name(2, nm, sizeof nm);
            am_pp_pad_led(4, rgb);
            CHECK(strcmp(nm, "MUTE ON") == 0 && rgb[0] == 240 && (am.dirty & AM_D_PADS));
            redraw();
            dump("patch_action_pad");
            am_pp_pad_led(6, rgb);                      /* (ping: no LED feedback) */
            CHECK(rgb[0] != 240 || rgb[1] != 240);
            /* COMPANION pads / knobs: no plugin slot; used: CONTROL up with the control (no Companion link: said);
             * LOOK down: the card's text, the pad's colour (pressed: white), a knob's text; < > on its page: CONTROL
             * kind 7 (Companion's pages), not ours; the link gone: the looks gone */
            {
                static const char *const LT[16] = {"PLAY", "STOP", "REC", "LOOP", "MUTE 1", "MUTE 2", "SOLO 1",
                                                   "SOLO 2", "SCENE A", "SCENE B", "CAM 1", "CAM 2", "GO LIVE",
                                                   "OBS REC", "MARKER", "PAGE 2"};
                static const uint8_t LC[16][3] = {{0, 200, 60}, {200, 0, 0}, {255, 40, 40}, {255, 160, 0},
                                                  {60, 60, 255}, {60, 60, 255}, {255, 220, 0}, {255, 220, 0},
                                                  {0, 180, 200}, {0, 180, 200}, {160, 0, 200}, {160, 0, 200},
                                                  {255, 0, 120}, {200, 0, 0}, {120, 120, 120}, {0, 0, 0}};
                am_ppage_t keep = apt.pg[0];
                am_ppshow_t sv;
                am_card_t kc[8];
                uint32_t bad0, j;
                apt.pg[0].pad[8].t = AM_PK_COMP;
                apt.pg[0].knob[5].t = AM_KT_COMP;
                CHECK(am_pp_pad_ok(&apt.pg[0].pad[8]) && am_pp_knob_ok(&apt.pg[0].knob[5]) && am_pp_comp_page(0) &&
                      !am_pp_comp_page(1));
                am_v2.hcaps &= (uint16_t)~AM_V2C_COMP;
                am_vq_r = am_vq_w;
                ev(AM_EV_PAD, 8, 100); ev(AM_EV_PAD, 8, 0);
                CHECK(VQN() == 0 && strcmp(am.msg, "NO COMPANION LINK") == 0);
                am_v2.hcaps |= AM_V2C_COMP;
                ev(AM_EV_PAD, 8, 90); ev(AM_EV_PAD, 8, 0);
                ev(AM_EV_ENC, 5, 1);                    /* (no time passed: the BT test after) */
                CHECK(VQN() == 3 && V2UP(0) && VQ(0)[3] == AM_V2_CONTROL && VQ(0)[4] == 6 &&
                      VQ(0)[5] == AM_V2T_PRESS && VQ(0)[6] == 90 && VQ(0)[7] == 0 && VQ(0)[8] == 5 && VQ(0)[9] == 0 &&
                      VQ(0)[10] == 8 && VQ(1)[5] == AM_V2T_RELEASE && VQ(1)[6] == 0 &&
                      VQ(2)[5] == AM_V2T_TURN && VQ(2)[6] >= 1 && VQ(2)[6] < 0x80 && VQ(2)[7] == 0 && VQ(2)[8] == 6 &&
                      VQ(2)[10] == 5);
                am_vq_r = am_vq_w;
                ev(AM_EV_BTN, AM_B_RIGHT, 1); ev(AM_EV_BTN, AM_B_RIGHT, 0);
                ev(AM_EV_BTN, AM_B_LEFT, 1); ev(AM_EV_BTN, AM_B_LEFT, 0);
                CHECK(VQN() == 2 && VQ(0)[3] == AM_V2_CONTROL && VQ(0)[6] == 1 && VQ(0)[7] == 0 && VQ(0)[8] == 7 &&
                      VQ(1)[6] == 0xFF && VQ(1)[7] == 0xFF && VQ(1)[8] == 7 && apt.page == 0);
                pl[0] = 8; pl[1] = 200; pl[2] = 10; pl[3] = 20; pl[4] = 0; memcpy(pl + 5, "REC ARM", 7);
                V2IN(AM_V2_LOOK, pl, 12);
                am_pp_pad_led(8, rgb);
                am_pp_view(8, &sv);
                CHECK(rgb[0] == 200 && rgb[1] == 10 && rgb[2] == 20 && strcmp(sv.n, "REC ARM") == 0);
                pl[0] = 21; pl[1] = pl[2] = pl[3] = 0; pl[4] = 0; memcpy(pl + 5, "PAN 1 WITH A LONG NAME", 22);
                V2IN(AM_V2_LOOK, pl, 27);
                am_pp_cards(kc);
                CHECK(strcmp(kc[5].val, "PAN 1 WITH A") == 0 || strncmp(kc[5].val, "PAN 1 WITH A", sizeof kc[5].val - 1) == 0);
                pl[0] = 8; pl[4] = 1; memcpy(pl + 5, "REC ARM", 7);
                V2IN(AM_V2_LOOK, pl, 12);
                am_pp_pad_led(8, rgb);
                CHECK(rgb[0] == 240 && rgb[1] == 240 && rgb[2] == 240);
                bad0 = am_v2.bad;
                pl[0] = AM_V2_CN;
                V2IN(AM_V2_LOOK, pl, 12);
                V2IN(AM_V2_LOOK, pl, 4);
                CHECK(am_v2.bad == bad0 + 2u);
                /* the whole page (the screen's picture): 16 pads, 8 knobs, Companion's texts and colours */
                for (j = 0; j < 16u; j++) {
                    apt.pg[0].pad[j].t = AM_PK_COMP;
                    pl[0] = (uint8_t)j; pl[1] = LC[j][0]; pl[2] = LC[j][1]; pl[3] = LC[j][2]; pl[4] = 0;
                    memcpy(pl + 5, LT[j], strlen(LT[j]));
                    V2IN(AM_V2_LOOK, pl, 5u + (uint32_t)strlen(LT[j]));
                }
                for (j = 0; j < 8u; j++) {
                    static const char *const KT[8] = {"VOL 1", "VOL 2", "VOL 3", "VOL 4", "PAN 1", "PAN 2", "FADE", "ZOOM"};
                    apt.pg[0].knob[j].t = AM_KT_COMP;
                    pl[0] = (uint8_t)(16u + j); pl[1] = pl[2] = pl[3] = pl[4] = 0;
                    memcpy(pl + 5, KT[j], strlen(KT[j]));
                    V2IN(AM_V2_LOOK, pl, 5u + (uint32_t)strlen(KT[j]));
                }
                char stk[AM_PP_SLOTS][AM_PP_TN];
                memcpy(stk, apt.st, sizeof stk);
                memset(apt.st, 0, sizeof stk);
                apt.lastp = 0;
                am_pers_poll();
                am.dirty = AM_D_ALL;
                redraw();
                dump("patch_companion");
                am_pp_pad_led(15, rgb);
                apt.last_ms = 0;
                CHECK(rgb[0] == 0 && rgb[1] == 0 && rgb[2] == 0 && strcmp(am_pp_strip(), "COMPANION   < > ITS PAGES") == 0);
                {
                    uint8_t on = am_v2.on;
                    uint16_t hc = am_v2.hcaps;
                    am_v2_act_t ka[AM_V2_N];
                    memcpy(ka, am_v2.a, sizeof ka);
                    am_v2_link_lost();
                    am_pp_pad_led(0, rgb);
                    am_pp_view(0, &sv);
                    CHECK(!am_v2.look[0].text[0] && rgb[0] == 0 && rgb[1] == 0 && strcmp(sv.n, "COMPANION") == 0);
                    am_v2.on = on;
                    am_v2.hcaps = hc;
                    memcpy(am_v2.a, ka, sizeof ka);
                }
                apt.pg[0] = keep;
                memcpy(apt.st, stk, sizeof stk);
                memset(am_v2.look, 0, sizeof am_v2.look);
                am_vq_r = am_vq_w;
            }
            /* INFO_UP: the slots' CRC at [8..11]; the slots kept with the titles */
            am_vq_r = am_vq_w;
            apt.up_info = 1;
            am_pers_poll();
            crc = am_pp_act_crc();
            for (k = 0; k < VQN() && VQ(k)[0] != AM_VH_PP_INFO_UP; k++)
                ;
            CHECK(k < VQN() && VQ(k)[10] == (uint8_t)crc && VQ(k)[13] == (uint8_t)(crc >> 24));
            CHECK(am_pp_save_titles() == 0);
            memset(apt.act, 0, sizeof apt.act);
            am_pp_load();
            CHECK(strcmp(apt.act[2][0], "com.arbi.test") == 0 && strcmp(apt.act[2][1], "pong") == 0 && am_pp_act_crc() == crc);
            PPACT(2, "", 1);                            /* cleared */
            CHECK(!apt.act[2][0][0]);
            memset(apt.act, 0, sizeof apt.act);
            CHECK(am_pp_save_titles() == 0);
            memset(&apt.pg[0], 0, sizeof apt.pg[0]);
            am_page_to(AM_PG_KNOBS);
#undef PPACT
        }
        run_ms(AM_LINK_MS + 100u);
#undef V2UP
#undef V2IN
    }

    /* ===== v13: the stock SMK-37 shortcuts (GLOBE / ARP / SCALE held + a key), KEYS CH FROM (SMK / HOST), OMNI ===== */
    {
#define KEY(k, v) ev(AM_EV_KEY, (k), (v))
#define TAPK(k) do { KEY((k), 100); KEY((k), 0); } while (0)
#define WITH(b, k) do { ev(AM_EV_BTN, (b), 1); TAPK(k); ev(AM_EV_BTN, (b), 0); } while (0)
#define HOLD(b) do { ev(AM_EV_BTN, (b), 1); run_ms(520); ev(AM_EV_BTN, (b), 0); } while (0)
#define ST(i) ((sent[i] >> 8) & 0xFFu)
#define D1(i) ((sent[i] >> 16) & 0x7Fu)
#define BALANCED(from) bal_ok(from)
        uint8_t q[24], m[64], r[AM_GROWS_MAX], pool[3] = {60, 64, 67}, seq[AM_ARP_SEQ];
        char l[24], v[24];
        int ch, d1, d2, n;
        uint32_t i, from;
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        am.oct = 0;
        fm1_ms += 1000;
        CHECK(am.kchm == AM_KCHM_SMK && am.swing == 0 && am.omni == AM_OM_OFF && am.kb.ch == 0);
        /* GLOBE + 48-63: the keys' channel on the fly; no note, no GLOBAL page at GLOBE's release */
        nsent = 0;
        WITH(AM_B_GLOBE, 4);                            /* (note 52: channel 5) */
        CHECK(am.kb.ch == 4 && count_msg(0x90) == 0 && count_msg(0x80) == 0 && am.page == AM_PG_KNOBS &&
              !strcmp(am.msg, "KEYS CHANNEL 5"));
        TAPK(10);
        CHECK(last_msg(0x90, &ch, &d1, &d2) && ch == 4 && d1 == 58 && last_msg(0x80, &ch, 0, 0) && ch == 4);
        WITH(AM_B_GLOBE, 15);                           /* (note 63: channel 16) */
        CHECK(am.kb.ch == 15);
        ev(AM_EV_BTN, AM_B_GLOBE, 1);                   /* a key outside the shortcuts: nothing, still no note */
        nsent = 0;
        TAPK(33);                                       /* (note 81) */
        ev(AM_EV_BTN, AM_B_GLOBE, 0);
        CHECK(nsent == 0 && am.page == AM_PG_KNOBS && am.omni == AM_OM_OFF);
        KEY(2, 100);                                    /* a key sounding before GLOBE: its release ends it as usual */
        ev(AM_EV_BTN, AM_B_GLOBE, 1);
        KEY(2, 0);
        ev(AM_EV_BTN, AM_B_GLOBE, 0);
        CHECK(last_msg(0x80, &ch, &d1, 0) && ch == 15 && d1 == 50 && am.ksc == 0);
        CHECK(am.page == AM_PG_GLOBAL);                 /* (no shortcut while held: a tap, the GLOBAL page as before) */
        press(AM_B_GLOBE);
        CHECK(am.page == AM_PG_KNOBS);
        /* KEYS CH FROM HOST: the SMK's ways refused, the Deck's taken */
        am.kchm = AM_KCHM_HOST;
        WITH(AM_B_GLOBE, 0);
        CHECK(am.kb.ch == 15 && !strcmp(am.msg, "CHANNEL SET BY HOST"));
        HOLD(AM_B_SCALE);
        CHECK(am.page == AM_PG_KEYS && am.kxpage == AM_KXP_SCALE);
        am_kx_turn(6, 1);
        CHECK(am.kb.ch == 15);
        {
            am_card_t cc[8];
            am_pers_cards(cc);
            CHECK(cc[6].dim == 1);
        }
        press(AM_B_SCALE);
        CHECK(am.page == AM_PG_KNOBS);
        CHECK(am_kb_pack(0, q) == 19 && q[4] == 15 && q[18] == (0x80 | AM_KCHM_HOST));
        memset(m, 0, sizeof m);
        m[0] = AM_VH_KEYBED;
        memcpy(m + 2, q, 19);
        m[6] = 2;                                       /* the Deck: channel 3 */
        am_kb_in(m);
        CHECK(am.kb.ch == 2 && am.kchm == AM_KCHM_HOST);
        m[20] = 0;                                      /* (an older Deck: KEYS CH FROM kept) */
        am_kb_in(m);
        CHECK(am.kchm == AM_KCHM_HOST);
        m[20] = 0x80 | AM_KCHM_N;                       /* (not valid: all refused) */
        m[6] = 7;
        am_kb_in(m);
        CHECK(am.kb.ch == 2 && am.kchm == AM_KCHM_HOST);
        m[20] = 0x80 | AM_KCHM_SMK;                     /* the Deck: back to the SMK */
        am_kb_in(m);
        CHECK(am.kb.ch == 7 && am.kchm == AM_KCHM_SMK);
        WITH(AM_B_GLOBE, 0);
        CHECK(am.kb.ch == 0);
        /* the GLOBAL row KEYS CH FROM (the last) */
        CHECK(am_grows(r) == 39 && r[38] == (AM_GR_KCHM << 2));
        am_grow_text(r[38], l, v, sizeof l);
        CHECK(!strcmp(l, "KEYS CH FROM") && !strcmp(v, "SMK"));
        am_page_to(AM_PG_GLOBAL);
        am.grow = 38;
        am_glob_turn(1);
        am_grow_text(r[38], l, v, sizeof l);
        CHECK(am.kchm == AM_KCHM_HOST && !strcmp(v, "HOST"));
        am.grow = 31;                                   /* (KEYS CH: refused while HOST) */
        am_glob_turn(1);
        CHECK(am.kb.ch == 0 && !strcmp(am_grow_hint(r[31]), "SET BY THE HOST (KEYS CH FROM)"));
        am.grow = 38;
        am_glob_turn(1);
        CHECK(am.kchm == AM_KCHM_SMK);
        am_page_to(AM_PG_KNOBS);
        /* ARP + keys: pattern, octaves, latch, gate, tap, swing, tempo, rate; ARP's release neither toggles nor opens */
        WITH(AM_B_ARP, 2);
        CHECK(am.kx.arp == AM_AR_UPDNI && !strcmp(am.msg, "ARP UP DN IN") && !am.kx.on && am.page == AM_PG_KNOBS);
        WITH(AM_B_ARP, 3);
        CHECK(am.kx.arp == AM_AR_UPDOWN);
        WITH(AM_B_ARP, 5);
        CHECK(am.kx.arp == AM_AR_PLAYED);
        WITH(AM_B_ARP, 6);
        CHECK(am.kx.arp == AM_AR_REPEAT);
        WITH(AM_B_ARP, 0);
        CHECK(am.kx.arp == AM_AR_UP);
        WITH(AM_B_ARP, 7);
        CHECK(am.kx.aoct == 2);
        am.kx.aoct = 4;
        WITH(AM_B_ARP, 7);
        CHECK(am.kx.aoct == 1);
        WITH(AM_B_ARP, 8);
        CHECK(am.kx.latch == 1);
        WITH(AM_B_ARP, 8);
        CHECK(am.kx.latch == 0);
        WITH(AM_B_ARP, 9);
        CHECK(am.kx.gate == 60 && !strcmp(am.msg, "ARP GATE 60 %"));
        WITH(AM_B_ARP, 10);
        WITH(AM_B_ARP, 10);
        CHECK(am.kx.gate == 40);
        ev(AM_EV_BTN, AM_B_ARP, 1);                     /* TAP: two taps 400 ms apart, 150 BPM */
        TAPK(11);
        CHECK(!strcmp(am.msg, "TAP") && am.kx.bpm == 120);
        fm1_ms += 400;
        TAPK(11);
        ev(AM_EV_BTN, AM_B_ARP, 0);
        CHECK(am.kx.bpm == 150 && !strcmp(am.msg, "TEMPO 150") && !am.kx.on);
        WITH(AM_B_ARP, 14);
        WITH(AM_B_ARP, 14);
        WITH(AM_B_ARP, 15);
        CHECK(am.kx.bpm == 151);
        for (i = 0; i < 7u; i++) WITH(AM_B_ARP, 12);
        CHECK(am.swing == AM_SWING_MAX && !strcmp(am.msg, "ARP SWING 75 %"));
        WITH(AM_B_ARP, 13);
        CHECK(am.swing == 20);
        {
            static const uint8_t RT[8] = {AM_RT_4, AM_RT_4T, AM_RT_8, AM_RT_8T, AM_RT_16, AM_RT_16T, AM_RT_32, AM_RT_32T};
            for (i = 0; i < 8u; i++) {
                WITH(AM_B_ARP, 24 + i);
                CHECK(am.kx.rate == RT[i]);
            }
        }
        CHECK(!strcmp(am.msg, "ARP RATE 1/32T"));
        /* the new patterns' order; the swing's delay */
        CHECK(am_arp_seq(AM_AR_UPDNI, pool, 3, 1, seq) == 6 && seq[2] == 67 && seq[3] == 67 && seq[5] == 60);
        CHECK(am_arp_seq(AM_AR_REPEAT, pool, 3, 1, seq) == 6 && seq[0] == 60 && seq[1] == 60 && seq[4] == 67 && seq[5] == 67);
        CHECK(am_arp_seq(AM_AR_UPDOWN, pool, 3, 1, seq) == 4 && seq[3] == 64);
        CHECK(am_arp_swing_us(125000, 25) == 62500 && am_arp_swing_us(6, 25) == 3 && am_arp_swing_us(6, 0) == 0);
        {                                               /* own clock, 1/16 at 120 BPM (125 ms): the 2nd step at 125 ms
                                                         * straight, at 187 ms with SWING 75 % */
            am_kx_t x = am.kx;
            x.on = AM_KXO_ARP;
            x.rate = AM_RT_16;
            x.bpm = 120;
            x.latch = 0;
            am_kx_set(&x);
            for (n = 0; n < 2; n++) {
                am.swing = n ? AM_SWING_MAX : 0;
                nsent = 0;
                KEY(12, 100);
                run_ms(150);
                CHECK(count_msg(0x90) == (n ? 1 : 2));
                run_ms(50);
                CHECK(count_msg(0x90) == 2);
                KEY(12, 0);
                run_ms(200);
            }
            x.on = 0;
            am_kx_set(&x);
            am.swing = 20;
        }
        /* SCALE + 72-83: the root; the scale turned on if it was off */
        am.kb.scale = AM_SC_CHROM;
        am.kx.lscale = AM_SC_DOR;
        WITH(AM_B_SCALE, 31);                           /* (note 79: G) */
        CHECK(am.kb.root == 7 && am.kb.scale == AM_SC_DOR && !strcmp(am.msg, "SCALE G") && am.page == AM_PG_KNOBS);
        WITH(AM_B_SCALE, 25);
        CHECK(am.kb.root == 1 && am.kb.scale == AM_SC_DOR);
        am.kb.scale = AM_SC_CHROM;
        am.kb.root = 0;
        /* GLOBE + 64-71: no presets (told); GLOBE + 84: PANIC on all 16 channels, both ports */
        nsent = 0;
        WITH(AM_B_GLOBE, 18);
        CHECK(nsent == 0 && !strcmp(am.msg, "SYNC PRESET 3: NONE YET"));
        KEY(5, 100);
        nsent = 0;
        WITH(AM_B_GLOBE, 36);
        for (i = 0, n = 0; i < nsent; i++)
            n += (ST(i) & 0xF0u) == 0xB0u && D1(i) == 123u;
        CHECK(n == 32 && !strcmp(am.msg, "RESET ALL NOTES OFF") && count_msg(0x80) == 1 && am.key_note[5] == 0);
        /* the mode takeover: the whole screen names it for 500 ms, then the page again (all of it) */
        CHECK(am.bn_ms && !strcmp(am.bn_t, "RESET") && !strcmp(am.bn_v, "ALL NOTES OFF"));
        redraw();
        dump("mode_takeover_reset");
        run_ms(490);
        CHECK(am.bn_ms != 0);
        run_ms(20);
        CHECK(am.bn_ms == 0 && (am.dirty & AM_D_ALL) == AM_D_ALL);
        frame();        KEY(5, 0);
        /* OMNI: GLOBE + 72-78; the keys on every channel of the group; faders 1-4 CC 7 on 4 of them, KNOB BANK the
         * other 4 in 1-8 / 9-16 */
        WITH(AM_B_GLOBE, 25);
        CHECK(am.omni == AM_OM_1_4 && !strcmp(am.msg, "OMNI 1-4"));
        from = nsent;
        KEY(0, 90);
        for (i = from, n = 0; i < nsent; i++)
            n |= (ST(i) & 0xF0u) == 0x90u && D1(i) == 48u ? 1 << (ST(i) & 15u) : 0;
        CHECK(n == 0xF);
        WITH(AM_B_GLOBE, 27);                           /* (another group while a key sounds: its notes ended first) */
        CHECK(am.omni == AM_OM_9_12 && BALANCED(from));
        KEY(0, 0);
        from = nsent;
        TAPK(3);
        CHECK(BALANCED(from) && last_msg(0x90, &ch, 0, 0) && ch == 11);
        /* the pads: channel n on / off in the group (pad 10: channel 10 off); outside the group: nothing, no note */
        KEY(1, 90);
        from = nsent;
        ev(AM_EV_PAD, 9, 100);
        ev(AM_EV_PAD, 9, 0);
        CHECK(!((am.omask >> 9) & 1u) && !strcmp(am.msg, "CH 10 OFF") && BALANCED(from) == 0 && count_msg(0x80) >= 4);
        KEY(1, 0);
        from = nsent;
        ev(AM_EV_PAD, 0, 100);
        ev(AM_EV_PAD, 0, 0);
        CHECK(nsent == from && ((am.omask >> 0) & 1u));
        TAPK(3);
        for (i = from, n = 0; i < nsent; i++)
            n |= (ST(i) & 0xF0u) == 0x90u ? 1 << (ST(i) & 15u) : 0;
        CHECK(n == ((1 << 8) | (1 << 10) | (1 << 11)) && BALANCED(from));
        frame();
#define PADRGB(p) ((uint32_t)AM_PAD_RGB[p][0] << 16 | (uint32_t)AM_PAD_RGB[p][1] << 8 | AM_PAD_RGB[p][2])
        am.dirty |= AM_D_PADS;
        frame();
        CHECK(padled_rgb[0] == 0 && padled_rgb[8] == PADRGB(8) && padled_rgb[9] != PADRGB(9) && padled_rgb[9] != 0);
#undef PADRGB
        ev(AM_EV_PAD, 9, 100);
        ev(AM_EV_PAD, 9, 0);
        CHECK(((am.omask >> 9) & 1u) && !strcmp(am.msg, "CH 10 ON"));
        /* the sustain pedal, mod wheel, pitch bend: every channel of the group (switched on); the pedal's release
         * where it was pressed, whatever OMNI is by then */
#define CHANS(st, d) do { n = 0; for (i = from; i < nsent; i++) \
                         if ((ST(i) & 0xF0u) == (st) && ((st) == 0xE0u || D1(i) == (d))) n |= 1 << (ST(i) & 15u); } while (0)
        ev(AM_EV_PAD, 10, 100);                         /* (channel 11 off) */
        ev(AM_EV_PAD, 10, 0);
        from = nsent;
        ev(AM_EV_PEDAL, 0, 1);
        CHANS(0xB0u, 64);
        CHECK(n == ((1 << 8) | (1 << 9) | (1 << 11)));
        from = nsent;
        ev(AM_EV_MODW, 0, 70);
        CHANS(0xB0u, 1);
        CHECK(n == ((1 << 8) | (1 << 9) | (1 << 11)));
        from = nsent;
        ev(AM_EV_BEND, 0, 1000);
        CHANS(0xE0u, 0);
        CHECK(n == ((1 << 8) | (1 << 9) | (1 << 11)));
        ev(AM_EV_BEND, 0, 0);
        ev(AM_EV_MODW, 0, 0);
        WITH(AM_B_GLOBE, 25);                           /* OMNI 1-4 while the pedal is down: it ended on 9-12 */
        from = nsent;
        ev(AM_EV_PEDAL, 0, 0);
        CHANS(0xB0u, 64);
        CHECK(n == 0 && am.pedal == 0);                 /* (am_notes_off at the group change sent its release) */
        from = nsent;
        ev(AM_EV_PEDAL, 0, 1);
        ev(AM_EV_PEDAL, 0, 0);
        CHANS(0xB0u, 64);
        CHECK(n == 0x0F);
        WITH(AM_B_GLOBE, 27);                           /* (back to 9-12 for what follows) */
        nsent = 0;
        ev(AM_EV_FADER, 1, 90);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && ch == 9 && d1 == 7 && d2 == 90 && !strcmp(am.msg, "VOL CH 10 90"));
        WITH(AM_B_GLOBE, 29);                           /* OMNI 1-8: faders ch 1-4, KNOB BANK: 5-8 */
        CHECK(am.omni == AM_OM_1_8 && !strcmp(am.msg, "OMNI 1-8 FADERS 1-4"));
        ev(AM_EV_FADER, 3, 20);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && ch == 3 && d1 == 7 && d2 == 20);
        press(AM_B_KNOB_BANK);
        CHECK(am.opage == 1 && am.kbank == 0 && !strcmp(am.msg, "OMNI 1-8 FADERS 5-8"));
        ev(AM_EV_FADER, 3, 40);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && ch == 7 && d2 == 40);
        from = nsent;
        TAPK(0);
        for (i = from, n = 0; i < nsent; i++)
            n += (ST(i) & 0xF0u) == 0x90u;
        CHECK(n == 8 && BALANCED(from));
        WITH(AM_B_GLOBE, 30);                           /* 9-16 */
        press(AM_B_KNOB_BANK);
        ev(AM_EV_FADER, 0, 64);
        CHECK(am.omni == AM_OM_9_16 && last_msg(0xB0, &ch, 0, 0) && ch == 12);
        /* SPLIT: GLOBE + CHORD + a key: SINGLE (lower ch 1, upper ch 2); the key again: 4 CH (1-4 / 5-8); again: OFF.
         * ARP / CHORD: the lower zone's; OMNI off; GLOBE + CHORD: no chord on / off, no page */
#define SPLITK(k) do { ev(AM_EV_BTN, AM_B_GLOBE, 1); ev(AM_EV_BTN, AM_B_CHORD, 1); TAPK(k); run_ms(600); \
                       ev(AM_EV_BTN, AM_B_CHORD, 0); ev(AM_EV_BTN, AM_B_GLOBE, 0); } while (0)
        SPLITK(12);                                     /* (note 60: C4) */
        CHECK(am.split == AM_SPL_SINGLE && am.spoint == 12 && am.omni == AM_OM_OFF && !(am.kx.on & AM_KXO_CHORD) &&
              am.page == AM_PG_KNOBS && !strcmp(am.msg, "SPLIT C4 CH 1 / 2"));
        TAPK(11);
        CHECK(last_msg(0x90, &ch, &d1, 0) && ch == 0 && d1 == 59);
        TAPK(12);
        CHECK(last_msg(0x90, &ch, &d1, 0) && ch == 1 && d1 == 60);
        from = nsent;                                   /* (SPLIT SINGLE: the pedal and wheels on both zones) */
        ev(AM_EV_PEDAL, 0, 1);
        ev(AM_EV_PEDAL, 0, 0);
        CHANS(0xB0u, 64);
        CHECK(n == 0x3);
        from = nsent;
        ev(AM_EV_BEND, 0, -500);
        ev(AM_EV_BEND, 0, 0);
        CHANS(0xE0u, 0);
        CHECK(n == 0x3);
        {
            am_kx_t x = am.kx;
            x.on = AM_KXO_ARP;
            am_kx_set(&x);
            nsent = 0;
            KEY(20, 100);                               /* the upper zone: plain, at once */
            CHECK(last_msg(0x90, &ch, &d1, 0) && ch == 1 && d1 == 68 && am.apool_n == 0);
            KEY(2, 100);                                /* the lower zone: the arp's */
            CHECK(am.apool_n == 1);
            run_ms(10);
            CHECK(last_msg(0x90, &ch, &d1, 0) && ch == 0 && d1 == 50);
            KEY(2, 0);
            KEY(20, 0);
            run_ms(300);
            x.on = 0;
            am_kx_set(&x);
        }
        SPLITK(12);
        CHECK(am.split == AM_SPL_4CH && !strcmp(am.msg, "SPLIT C4 CH 1-4 / 5-8"));
        from = nsent;
        TAPK(0);
        for (i = from, n = 0; i < nsent; i++)
            n |= (ST(i) & 0xF0u) == 0x90u ? 1 << (ST(i) & 15u) : 0;
        CHECK(n == 0x0F && BALANCED(from));
        ev(AM_EV_PAD, 5, 100);                          /* (pad 6: channel 6 off) */
        ev(AM_EV_PAD, 5, 0);
        from = nsent;
        TAPK(30);
        for (i = from, n = 0; i < nsent; i++)
            n |= (ST(i) & 0xF0u) == 0x90u ? 1 << (ST(i) & 15u) : 0;
        CHECK(n == 0xD0 && BALANCED(from));
        press(AM_B_KNOB_BANK);
        ev(AM_EV_FADER, 0, 33);
        CHECK(am.opage == 1 && last_msg(0xB0, &ch, &d1, &d2) && ch == 4 && d1 == 7 && d2 == 33);
        CHECK(am.bn_ms && !strcmp(am.bn_t, "SPLIT") && !strcmp(am.bn_v, "FADERS 5-8"));
        redraw();
        dump("mode_takeover_split");
        run_ms(600);
        SPLITK(20);                                     /* another key: moved, 4 CH kept */
        CHECK(am.split == AM_SPL_4CH && am.spoint == 20);
        SPLITK(20);
        CHECK(am.split == AM_SPL_OFF && !strcmp(am.msg, "SPLIT OFF"));
        SPLITK(12);
        WITH(AM_B_GLOBE, 30);                           /* OMNI 9-16: SPLIT off */
        CHECK(am.split == AM_SPL_OFF && am.omni == AM_OM_9_16);
        SPLITK(12);                                     /* .. and SPLIT: OMNI off */
        CHECK(am.split == AM_SPL_SINGLE && am.omni == AM_OM_OFF);
        am_save_now();
        CHECK(am_st.cur.split == AM_SPL_SINGLE && am_st.cur.spoint == 12 && am_st.cur.omni == AM_OM_OFF);
        WITH(AM_B_GLOBE, 30);
        run_ms(600);
#undef SPLITK
#undef CHANS
        /* saved: KEYS CH FROM, swing, OMNI; a v12 record read with them off */
        am.kchm = AM_KCHM_HOST;
        am_save_now();
        CHECK(am_st.cur.ver == 13u && am_st.cur.kchm == AM_KCHM_HOST && am_st.cur.swing == 20 && am_st.cur.omni == AM_OM_9_16);
        boot();
        CHECK(am.kchm == AM_KCHM_HOST && am.swing == 20 && am.omni == AM_OM_9_16 && am.opage == 0);
        {
            am_rec_t a = am_st.cur, b;
            a.ver = 12u;
            a.kchm = a.swing = a.omni = 0x55;           /* (v12: reserved bytes) */
            a.crc = am_crc32(&a, AM_ST_REC - 4u);
            CHECK(am_rec_v45_valid(&a, 12u) && !am_rec_valid(&a));
            am_rec_migrate_v45(&b, &a);
            CHECK(b.ver == 13u && b.kchm == AM_KCHM_SMK && b.swing == 0 && b.omni == AM_OM_OFF && b.split == AM_SPL_OFF &&
                  b.spoint == 0);
        }
        am_pers_set(AM_P_DUMB);
        WITH(AM_B_GLOBE, 24);                           /* OMNI OFF */
        CHECK(am.omni == AM_OM_OFF && !strcmp(am.msg, "OMNI OFF"));
        am.kchm = AM_KCHM_SMK;
        am.swing = 0;
        am_save_now();
#undef BALANCED
#undef D1
#undef ST
#undef HOLD
#undef WITH
#undef TAPK
#undef KEY
    }

    /* ===== v13: the GLOBAL tabs (MODES, ZONES, CALIBRATE), OMNI's velocity zones, the wheels' calibration, DAW PEDAL's
     * Mackie buttons, the PATCH pages' pedal, the editor link (MODES / MODES_UP) ===== */
    {
#define KEY(k, v) ev(AM_EV_KEY, (k), (v))
#define ST(i) ((sent[i] >> 8) & 0xFFu)
#define D1(i) ((sent[i] >> 16) & 0x7Fu)
#define D2(i) ((sent[i] >> 24) & 0x7Fu)
        uint8_t r[AM_GROWS_MAX], m[AM_VH_N], mo[AM_MODES_N];
        char l[24], v[24];
        int ch, d1, d2, n, c;
        int32_t bb, mw;
        uint32_t i, from, chans;
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        am.oct = 0;
        fm1_ms += 1000;
        memset(&am_tt.x, 0, sizeof am_tt.x);
        am.omni = AM_OM_OFF;
        am.split = AM_SPL_OFF;
        am.kb.vc[0][0] = AM_VC_LINEAR;
        am.spoint = 0;                                  /* (the record keeps an earlier section's split key) */
        /* the tabs: OCT- / OCT+ on the GLOBAL page (the octave untouched); the header names the tab */
        press(AM_B_GLOBE);
        CHECK(am.page == AM_PG_GLOBAL && am.gtab == AM_GT_SET && am_grows(r) == 39);
        press(AM_B_OCT_UP);
        am_pers_title(l, sizeof l);
        CHECK(am.gtab == AM_GT_MODES && am.oct == 0 && am_grows(r) == 9 && r[8] == (AM_GR_DAWP << 2) && r[0] == (AM_GR_OMNI << 2) && !strcmp(l, "MODES"));
        redraw();
        dump("global_modes");
        am.grow = 0;
        am_glob_turn(1);
        CHECK(am.omni == AM_OM_1_4);
        am.grow = 1;
        am_glob_turn(1);
        CHECK(am.split == AM_SPL_SINGLE && am.omni == AM_OM_OFF);
        am.grow = 2;
        am_glob_turn(1);
        am_grow_text(r[2], l, v, sizeof l);
        CHECK(am.spoint == 1 && !strcmp(l, "SPLIT KEY") && !strcmp(v, "C#3"));
        am.grow = 1;
        am_glob_turn(-1);
        CHECK(am.split == AM_SPL_OFF);
        am.grow = 5;
        am_glob_turn(1);
        am_grow_text(r[5], l, v, sizeof l);
        CHECK(am.swing == 1 && !strcmp(v, "51%"));
        /* ZONES: OMNI's channels, each on / velocity LOW, HIGH / RESCALE */
        press(AM_B_OCT_UP);
        CHECK(am.gtab == AM_GT_ZONES && am_grows(r) == 2 && r[1] == (AM_GR_ZNONE << 2));
        am.grow = 0;
        am_glob_turn(1);                                /* OMNI 1-4 */
        CHECK(am.omni == AM_OM_1_4 && am_grows(r) == 17 && r[2] == ((AM_GR_Z0 + AM_ZF_LO * 4u) << 2 | 0u));
        am_grow_text(r[3], l, v, sizeof l);
        CHECK(!strcmp(l, "CH 1 VEL HIGH") && !strcmp(v, "127"));
        am.grow = 3;
        for (i = 0; i < 63u; i++) am_glob_turn(-1);     /* ch 1: 1..64 */
        am.grow = 6;
        for (i = 0; i < 64u; i++) am_glob_turn(1);      /* ch 2: 65..127, stretched */
        am.grow = 8;
        am_glob_turn(1);
        am_grow_text(r[6], l, v, sizeof l);
        CHECK(am_tt.x.ztop[0] == 63 && am_tt.x.zlo[1] == 64 && (am_tt.x.zsc & 2u) && !strcmp(l, "CH 2 VEL LOW") &&
              !strcmp(v, "65") && amm.tt_ms);
        am.grow = 2;                                    /* (a LOW above HIGH: not past it) */
        for (i = 0; i < 80u; i++) am_glob_turn(1);
        CHECK(am_tt.x.zlo[0] == 63 && am_tt.x.ztop[0] == 63);
        for (i = 0; i < 63u; i++) am_glob_turn(-1);
        CHECK(am_tt.x.zlo[0] == 0);
        am_grow_fix();
        run_ms(510);                                    /* (the takeover gone) */
        redraw();
        dump("global_zones");
        am_page_to(AM_PG_KNOBS);
        from = nsent;
        KEY(0, 40);                                     /* soft: ch 1, 3, 4 (ch 2 starts at 65) */
        for (i = from, chans = 0; i < nsent; i++)
            if ((ST(i) & 0xF0u) == 0x90u) chans |= 1u << (ST(i) & 15u);
        CHECK(chans == 0xDu);
        KEY(0, 0);
        CHECK(bal_ok(from));
        from = nsent;
        KEY(0, 100);                                    /* hard: ch 2 (stretched: 1 + 35 * 126 / 62 = 72), 3, 4 */
        for (i = from, chans = 0, c = -1; i < nsent; i++)
            if ((ST(i) & 0xF0u) == 0x90u) {
                chans |= 1u << (ST(i) & 15u);
                if ((ST(i) & 15u) == 1u) c = (int)D2(i);
            }
        CHECK(chans == 0xEu && c == 72);
        KEY(0, 0);
        CHECK(bal_ok(from));
        run_ms(1100);                                   /* (kept with the titles 1 s later) */
        memset(&am_tt.x, 0x00, sizeof am_tt.x);
        am_titles_load();
        CHECK(am_tt.x.ztop[0] == 63 && am_tt.x.zlo[1] == 64 && (am_tt.x.zsc & 2u));
        /* CALIBRATE: SEQ REC measures (the wheels at rest: the centres), they move fully, SEQ REC keeps; nothing sent
         * meanwhile; turned left: AUTOMATIC again */
        press(AM_B_GLOBE);
        CHECK(am.page == AM_PG_GLOBAL && am.gtab == AM_GT_ZONES);
        press(AM_B_OCT_UP);
        CHECK(am.gtab == AM_GT_CAL && am_grows(r) == 5 && r[0] == (AM_GR_WCAL << 2) && r[3] == (AM_GR_KCURVE << 2));
        fm1_in.wheel[0] = 512;
        fm1_in.wheel[1] = 300;
        am.grow = 0;
        press(AM_B_SEQ_REC);
        CHECK(am.wcap == 1 && !am.gcurve);
        nsent = 0;
        ev(AM_EV_BEND, 0, 3000);
        ev(AM_EV_MODW, 0, 90);
        CHECK(nsent == 0);
        fm1_in.wheel[0] = 100; run_ms(10);
        fm1_in.wheel[0] = 900; run_ms(10);
        fm1_in.wheel[0] = 512; fm1_in.wheel[1] = 900; run_ms(10);
        fm1_in.wheel[1] = 300; run_ms(10);
        am_grow_text(r[1], l, v, sizeof l);
        CHECK(!strcmp(v, "512 / 300"));
        run_ms(510);
        redraw();
        dump("global_calibrate");
        press(AM_B_SEQ_REC);
        CHECK(am.wcap == 0 && am_tt.x.wcal == (AM_WC_BEND | AM_WC_MOD) && am_tt.x.blo == 100 && am_tt.x.bmid == 512 &&
              am_tt.x.bhi == 900 && am_tt.x.mrest == 300 && am_tt.x.mmax == 900 && !strcmp(am.msg, "WHEELS CALIBRATED"));
        bb = mw = -1;
        CHECK(am_wcal_map(512, 300, &bb, &mw) == 3u && bb == 0 && mw == 0);
        CHECK(am_wcal_map(900, 900, &bb, &mw) == 3u && bb == 8191 && mw == 127);
        CHECK(am_wcal_map(100, 600, &bb, &mw) == 3u && bb == -8192 && mw == 63);
        CHECK(am_wcal_map(515, 300, &bb, &mw) == 3u && bb == 0);   /* (the dead band) */
        am.grow = 2;
        am_glob_turn(1);
        am_glob_turn(1);
        CHECK(am_tt.x.wdead == AM_XT_DEAD + 2u);
        am.grow = 0;                                    /* a wheel barely moved: left as it was */
        press(AM_B_SEQ_REC);
        fm1_in.wheel[0] = 530; run_ms(10);
        press(AM_B_SEQ_REC);
        CHECK(am_tt.x.blo == 100 && !strcmp(am.msg, "WHEELS NOT MOVED"));
        am_glob_turn(-1);
        CHECK(am_tt.x.wcal == 0 && am_wcal_map(900, 900, &bb, &mw) == 0u);
        press(AM_B_SEQ_REC);                            /* (measuring, then the tab left: dropped) */
        press(AM_B_OCT_UP);
        CHECK(am.gtab == AM_GT_SET && am.wcap == 0);
        press(AM_B_OCT_DN);
        CHECK(am.gtab == AM_GT_CAL);
        press(AM_B_GLOBE);
        CHECK(am.page == AM_PG_KNOBS);
        /* DAW PEDAL: any Mackie button; TAP a press of it, MOMENTARY held while the pedal is */
        am_pers_set(AM_P_MCU);
        am_mk.proto = AM_MK_MCU;
        am.dped = (uint8_t)(AM_DP_N + AM_MKF_MARKER);
        am.dpmode = AM_DPM_TAP;
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(nsent == 2 && ((sent[0] >> 16) & 127u) == AM_MK_FN[AM_MKF_MARKER].note && D2(0) == 127u && D2(1) == 0u);
        am.dped = (uint8_t)(AM_DP_N + AM_MKF_SCRUB);
        am.dpmode = AM_DPM_MOMENT;
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);
        CHECK(nsent == 1 && D1(0) == AM_MK_FN[AM_MKF_SCRUB].note && D2(0) == 127u && !strcmp(am.msg, "PEDAL SCRUB"));
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(nsent == 2 && D2(1) == 0u);
        am_grows(r);
        am.dped = AM_DP_PLAYSTOP;
        am.dpmode = AM_DPM_TAP;
        am_pers_set(AM_P_DUMB);
        /* the PATCH pages' pedal: a page's slot (helper link: first 16, n 1); on that page the pedal does it, not CC 64;
         * a page without one, or another page: CC 64 */
        am_vq_r = am_vq_w;
        memset(m, 0, sizeof m);
        m[0] = AM_VH_PP_PADS;
        m[2] = 0;
        m[3] = 16;
        m[4] = 1;
        m[5] = AM_PK_CC;
        m[7] = 20;
        m[8] = 127;
        am_pp_vh_in(m);
        CHECK(am_pp_ped(0)->t == AM_PK_CC && am_pp_ped(0)->a == 20 && (apt.up_ped & 1u) && amm.tt_ms);
        m[5] = AM_PK_N;                                 /* (not valid: refused, the slot kept) */
        n = (int)apt.refused;
        am_pp_vh_in(m);
        CHECK(apt.refused == (uint32_t)n + 1u && am_pp_ped(0)->t == AM_PK_CC);
        am_page_to(AM_PG_PATCH);
        apt.page = 0;
        nsent = 0;
        ev(AM_EV_PEDAL, 0, 1);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 20 && d2 == 127 && !strncmp(apt.last, "PEDAL  CC", 9));
        ev(AM_EV_PEDAL, 0, 0);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 20 && d2 == 0 && am.pedal == 0);
        apt.page = 1;
        ev(AM_EV_PEDAL, 0, 1);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 64 && d2 == 127);
        ev(AM_EV_PEDAL, 0, 0);
        am_page_to(AM_PG_KNOBS);
        apt.page = 0;
        ev(AM_EV_PEDAL, 0, 1);
        CHECK(last_msg(0xB0, &ch, &d1, &d2) && d1 == 64 && d2 == 127);
        ev(AM_EV_PEDAL, 0, 0);
        for (i = 0; i < 300u && apt.up_ped; i++) {      /* (up as first 16, n 1) */
            fm1_ms++;
            amm.linked = 1;
            amm.link_ms = fm1_ms;
            am_pers_poll();
        }
        for (i = 0, n = 0; i < am_vq_w - am_vq_r; i++) {
            const uint8_t *q = am_vq[(am_vq_r + i) % AM_VQ];
            if (q[0] == AM_VH_PP_PADS_UP && q[3] == 16 && q[4] == 1 && q[5] == AM_PK_CC && q[7] == 20)
                n++;
        }
        CHECK(n == 1);
        /* the editor link: MODES_UP as the SMK has it; MODES sets all or nothing */
        am_modes_pack(mo);
        CHECK(mo[0] == 1 && mo[1] == AM_OM_1_4 && mo[4] == 1 && mo[26] == 63 && mo[11] == 64 && mo[42] == 2);
        memset(m, 0, sizeof m);
        m[0] = AM_VH_MODES;
        memcpy(m + 2, mo, AM_MODES_N);
        m[2 + 1] = AM_OM_5_8;
        m[2 + 10 + 4] = 10;                             /* ch 5: 11..127 */
        am_modes_in(m);
        CHECK(am.omni == AM_OM_5_8 && am_tt.x.zlo[4] == 10 && amm.modes_up);
        m[2 + 2] = AM_SPL_SINGLE;                       /* (OMNI and SPLIT both: refused) */
        am_modes_in(m);
        CHECK(am.omni == AM_OM_5_8 && am.split == AM_SPL_OFF);
        m[2 + 2] = 0;
        m[2 + 10 + 4] = 100;                            /* (LOW above HIGH: refused) */
        m[2 + 26 + 4] = 100;
        am_modes_in(m);
        CHECK(am_tt.x.zlo[4] == 10);
        am_tt.x.wcal = 3;
        m[2 + 10 + 4] = 10;
        m[2 + 26 + 4] = 0;
        m[2 + 6] = AM_WC_MOD;                           /* (the editor: bend back to AUTOMATIC) */
        am_modes_in(m);
        CHECK(am_tt.x.wcal == AM_WC_MOD);
        /* (left as found) */
        am_omni_set(AM_OM_OFF);
        memset(&am_tt.x, 0, sizeof am_tt.x);
        am_titles_save();
        am.swing = 0;
        run_ms(600);
#undef D2
#undef D1
#undef ST
#undef KEY
    }

    /* ===== the Deck's SMK SCREEN: the hello, a whole redraw, the RECTs over the helper link put back together give
     * exactly the screen; then only what changes; no hello for 3 s: nothing coded or sent ===== */
    {
        uint8_t m[AM_VH_N];
        uint32_t i, s0, n_;
        int done;
        boot();
        am_pers_set(AM_P_DUMB);
        am_page_to(AM_PG_KNOBS);
        fm1_ms += 1000;
        frame();
        am_vq_r = am_vq_w;
        memset(scr_fb, 0, sizeof scr_fb);
        memset(m, 0, sizeof m);
        m[0] = AM_VH_SCREEN;
        m[2] = 1;
        am_mouse_vh_in(m);
        CHECK(bs.on && ams.hellos == 1 && amm.linked);
#define SCR_RUN()                                                                                                      \
        for (i = 0, done = 0; i < 2000u && !done; i++) {                                                                \
            am_screen_tick();                                                                                          \
            frame();                                                                                                   \
            scr_take();                                                                                                \
            fm1_ms += 2;                                                                                               \
            done = scr_syncs > s0 && bs.qr == bs.qw && !bs.lost && !bs.all && ams.at >= ams.n && !am.dirty;            \
        }
        s0 = scr_syncs;
        SCR_RUN();
        CHECK(done && scr_infos == 1 && ams.redraws >= 1 && scr_bad == 0 && scr_rects > 0);
        CHECK(memcmp(scr_fb, fb, sizeof fb) == 0);      /* (the Deck sees exactly the screen) */
        s0 = scr_syncs;
        i = scr_rects;
        press(AM_B_FADER_BANK);                         /* a change: what is drawn goes; the picture still the same */
        SCR_RUN();
        CHECK(done && scr_rects > i && scr_bad == 0 && memcmp(scr_fb, fb, sizeof fb) == 0);
        press(AM_B_KNOB_BANK);
        s0 = scr_syncs;
        SCR_RUN();
        CHECK(done && memcmp(scr_fb, fb, sizeof fb) == 0);
        i = scr_rects;                                  /* nothing drawn: nothing sent (no RECT, no SYNC) */
        s0 = scr_syncs;
        am_screen_tick();
        scr_take();
        CHECK(scr_rects == i && scr_syncs == s0);
        fm1_ms += BS_TIMEOUT + 10u;                     /* the window closed (no hello): it stops */
        am_screen_tick();
        CHECK(!bs.on);
        n_ = scr_rects;
        press(AM_B_FADER_BANK);
        frame();
        am_screen_tick();
        scr_take();
        CHECK(scr_rects == n_ && bs.qr == bs.qw);
        press(AM_B_KNOB_BANK);
        frame();
#undef SCR_RUN
    }

    /* ===== a mode's 800 ms splash; DAW MODE's flavours (GLOBE + FADER BANK: MACKIE > HUI > ABLETON PUSH > FL STUDIO);
     * ABLETON PUSH's controls (the SD Plus script's CCs on ARBI MACKIE), its feedback; FL STUDIO = the MCU protocol ===== */
    {
#define SENT_IS(i, st, d1_, d2_) (((sent[i] >> 8) & 0xFFu) == (st) && ((sent[i] >> 16) & 127u) == (d1_) && \
                                  ((sent[i] >> 24) & 127u) == (d2_) && ((sent[i] >> 4) & 15u) == AM_CBL_MACKIE)
#define GLOBE_WITH(b) do { ev(AM_EV_BTN, AM_B_GLOBE, 1); press(b); ev(AM_EV_BTN, AM_B_GLOBE, 0); } while (0)
        char t[24];
        uint8_t fb3[3];
        boot();
        am.dawm = AM_DW_MCU;
        am_mk.proto = AM_MK_MCU;
        am_splash_on = 1;
        am_pers_set(AM_P_DUMB);
        CHECK(am.bn_ms && am.bn_len == AM_SPLASH_MS && !strcmp(am.bn_t, "MODE") && !strcmp(am.bn_v, "MIDI CTRL"));
        redraw();
        dump("splash_midi_ctrl");
        run_ms(790);
        CHECK(am.bn_ms != 0);
        run_ms(20);
        CHECK(am.bn_ms == 0);
        am_mode_name(t, sizeof t);                      /* the header's top left: the mode's name, not "ARBI MIDI" */
        CHECK(!strcmp(t, "MIDI CTRL"));
        /* GLOBE + FADER BANK from another mode: MCU; then HUI, ABLETON PUSH, FL STUDIO, MCU ..; GLOBE + KNOB BANK: on */
        GLOBE_WITH(AM_B_FADER_BANK);
        CHECK(am.pers == AM_P_MCU && am.dawm == AM_DW_MCU && am_mk.active && am_mk.proto == AM_MK_MCU && !strcmp(am.bn_v, "MCU"));
        am_mode_name(t, sizeof t);
        CHECK(!strcmp(t, "DAW MODE"));
        am.mkpage = AM_MKP_VPOTS;                       /* (GROUP A / B: "GROUP A") */
        am_pers_title(t, sizeof t);
        CHECK(!strcmp(t, "MCU"));
        GLOBE_WITH(AM_B_FADER_BANK);
        CHECK(am.dawm == AM_DW_HUI && am_mk.active && am_mk.proto == AM_MK_HUI && !strcmp(am.bn_v, "HUI"));
        am_pers_title(t, sizeof t);
        CHECK(!strcmp(t, "HUI"));
        GLOBE_WITH(AM_B_FADER_BANK);
        am_mode_name(t, sizeof t);
        CHECK(!strcmp(t, "ABLETON PUSH"));
        CHECK(am.pers == AM_P_MCU && am.dawm == AM_DW_ABL && !am_mk.active && !strcmp(am.bn_v, "ABLETON PUSH") && AM_ABL() &&
              am.page == AM_PG_KNOBS);                  /* (no GLOBAL page at GLOBE's release) */
        GLOBE_WITH(AM_B_FADER_BANK);
        CHECK(am.dawm == AM_DW_FL && am_mk.active && am_mk.proto == AM_MK_MCU && !strcmp(am.bn_v, "FL STUDIO"));
        am_mode_name(t, sizeof t);
        CHECK(!strcmp(t, "FL STUDIO"));
        am_pers_title(t, sizeof t);
        CHECK(!t[0]);
        run_ms(810);
        redraw();
        dump("fl_studio");
        GLOBE_WITH(AM_B_FADER_BANK);
        CHECK(am.dawm == AM_DW_MCU && am_mk.active);
        GLOBE_WITH(AM_B_KNOB_BANK);
        CHECK(am.pers == AM_P_DUMB && !strcmp(am.bn_v, "MIDI CTRL"));
        GLOBE_WITH(AM_B_KNOB_BANK);
        CHECK(am.pers == AM_P_REMOTE && !strcmp(am.bn_v, "FM1 REMOTE"));
        am_mode_name(t, sizeof t);
        CHECK(!strcmp(t, "FM1 REMOTE"));
        GLOBE_WITH(AM_B_FADER_BANK);                    /* (from FM1 REMOTE too) */
        CHECK(am.pers == AM_P_MCU && am.dawm == AM_DW_MCU && !strcmp(am.bn_v, "MCU"));
        am_pers_set(AM_P_REMOTE);
        GLOBE_WITH(AM_B_KNOB_BANK);                     /* DAW MODE: MCU (its splash: MCU) */
        CHECK(am.pers == AM_P_MCU && am.dawm == AM_DW_MCU && !strcmp(am.bn_v, "MCU") && am_mk.active &&
              am_mk.proto == AM_MK_MCU);
        am.dawp = AM_DW_HUI;                            /* (the GLOBAL page's DAW PROTOCOL HUI) */
        GLOBE_WITH(AM_B_KNOB_BANK);
        GLOBE_WITH(AM_B_KNOB_BANK);
        GLOBE_WITH(AM_B_KNOB_BANK);
        CHECK(am.dawm == AM_DW_HUI && am_mk.proto == AM_MK_HUI && am_mk.active && !strcmp(am.bn_v, "HUI"));
        GLOBE_WITH(AM_B_FADER_BANK);                    /* (from DAW MODE: ABLETON PUSH) */
        CHECK(am.dawm == AM_DW_ABL && !am_mk.active && !strcmp(am.bn_v, "ABLETON PUSH") && AM_ABL());
        redraw();
        dump("splash_ableton");
        run_ms(810);
        /* ABLETON PUSH: no script yet; its values; the 5 pages; the pads, knobs, faders, buttons: all on Port 2, channel 9 */
#define ABL_IN(c_, v_) do { fb3[0] = 0xB8; fb3[1] = (uint8_t)(c_); fb3[2] = (uint8_t)(v_); am_pers_rx_cable(fb3, AM_CBL_KEYS); } while (0)
#define ABL_IS(i_, c_, v_) (((sent[i_] >> 4) & 15u) == AM_CBL_KEYS && ((sent[i_] >> 8) & 0xFFu) == 0xB8u && \
                            ((sent[i_] >> 16) & 127u) == (c_) && ((sent[i_] >> 24) & 127u) == (v_))
        redraw();
        dump("push_no_live");
        nsent = 0;
        turn(0, 1, 100);                                /* (Live does not answer: nothing to turn) */
        CHECK(nsent == 0 && !abl.linked && abl.page == AM_ABP_CLIPS);
        run_ms(1000);
        CHECK(nsent == 1 && ABL_IS(0, AM_AC_HELLO, 127u));
        {
            static const uint8_t ST[16] = {50, 0, 50, 50, 127, 50, 100, 0, 50, 0, 110, 50, 0, 50, 127, 50};
            static const uint8_t CT[8] = {127, 50, 50, 50, 50, 127, 50, 50};
            static const uint8_t VOL[4] = {108, 90, 60, 0}, DB[4] = {110, 104, 91, 0}, PAN[4] = {64, 32, 127, 70};
            uint32_t i;
            for (i = 0; i < 4u; i++) { ABL_IN(1 + i, VOL[i]); ABL_IN(5 + i, PAN[i]); ABL_IN(80 + i, DB[i]); }
            for (i = 0; i < 8u; i++) ABL_IN(10 + i, 16 * i);
            for (i = 0; i < 6u; i++) ABL_IN(20 + i, i == 1u || i == 5u ? 64 : 100);
            for (i = 0; i < 16u; i++) ABL_IN(40 + i, ST[i]);
            for (i = 0; i < 8u; i++) ABL_IN(94 + i, CT[i]);
            ABL_IN(93, 1);                              /* (the box's rows 2, 3 active) */
            ABL_IN(84, 108); ABL_IN(85, 110); ABL_IN(90, 6); ABL_IN(91, 4); ABL_IN(92, 2); ABL_IN(102, 1);
            ABL_IN(106, 1285 >> 7); ABL_IN(107, 1285 & 127);
        }
        CHECK(abl.linked);
        redraw();
        dump("push_1_clips");
        am_pers_title(t, sizeof t);
        CHECK(!strcmp(t, "PUSH"));
        CHECK(padled_rgb[0] == (230u << 8 | 40u) && padled_rgb[3] == 0 && padled_rgb[10] == 255u << 16);   /* play, empty, rec */
        nsent = 0;
        ev(AM_EV_PAD, 8, 100);
        ev(AM_EV_PAD, 8, 0);
        CHECK(nsent == 2 && ABL_IS(0, 48u, 127u) && ABL_IS(1, 48u, 0u));
        nsent = 0;
        turn(1, 1, 100);                                /* K2: PAN 2 from 32 */
        turn(4, -1, 100);                               /* K5: the scene box; K8: the tempo */
        turn(7, 1, 100);
        CHECK(nsent == 3 && ABL_IS(0, 6u, 33u) && ABL_IS(1, 30u, 63u) && ABL_IS(2, 33u, 65u));
        ABL_IN(107, 1295 & 127);
        {
            am_card_t k[8];
            am_pers_cards(k);                           /* (page 1: the value in the knob's cell, for a second) */
            CHECK(k[7].hot && !strcmp(k[7].title, "129.5") && !strcmp(k[0].title, "PAN 1"));
            ev(AM_EV_FADER, 0, 108);
            am_pers_cards(k);
            CHECK(k[0].hot && !strcmp(k[0].title, "0dB") && !k[7].hot && !k[4].hot);
            redraw();
            dump("push_1_fader");
            run_ms(1100);
            am_pers_cards(k);
            CHECK(!k[0].hot && !strcmp(k[0].title, "PAN 1"));
        }
        ABL_IN(93, 2);                                  /* (the active rows down: the same pad, another clip) */
        redraw();
        dump("push_1_rows_3_4");
        CHECK(padled_rgb[2] == 255u << 16 && padled_rgb[8] == 0 && padled_rgb[10] == (230u << 8 | 40u));
        ABL_IN(93, 1);
        nsent = 0;
        ev(AM_EV_FADER, 1, 90);
        ev(AM_EV_FADER, 3, 40);
        CHECK(nsent == 2 && ABL_IS(0, 2u, 90u) && ABL_IS(1, 4u, 40u));
        nsent = 0;
        press(AM_B_LEFT); press(AM_B_PARA); press(AM_B_FX); press(AM_B_SEQ);
        press(AM_B_SEQ_PLAY); press(AM_B_SEQ_REC); press(AM_B_BT);
        CHECK(nsent == 14 && ABL_IS(12, 66u, 127u) && ABL_IS(13, 66u, 0u) && ABL_IS(0, 60u, 127u) && ABL_IS(2, 71u, 127u) && ABL_IS(4, 72u, 127u) && ABL_IS(6, 73u, 127u) &&
              ABL_IS(8, 74u, 127u) && ABL_IS(10, 75u, 127u));
        {                                               /* KNOB BANK the previous page, FADER BANK the next (round); the
                                                         * page's name top right, not DAW MODE's GROUP A / B */
            static const char *const N[5] = {"PUSH", "PUSH KNOBS", "MIXER", "PARAM", "STRIP"};
            static uint16_t was[240 * 240];
            uint8_t mp = am.mkpage;
            uint32_t i;
            nsent = 0;
            for (i = 1; i <= 5u; i++) {
                press(AM_B_FADER_BANK);
                am_pers_title(t, sizeof t);
                CHECK(abl.page == i % 5u && !strcmp(t, N[i % 5u]));
            }
            press(AM_B_KNOB_BANK);
            am_pers_title(t, sizeof t);
            CHECK(abl.page == AM_ABP_SEL && !strcmp(t, "STRIP"));
            press(AM_B_KNOB_BANK);
            CHECK(abl.page == AM_ABP_DEVICE);
            press(AM_B_FADER_BANK); press(AM_B_FADER_BANK);
            CHECK(abl.page == AM_ABP_CLIPS && nsent == 0);  /* (nothing to Live: the device's next 8 parameters are
                                                             * PARAM's pad of the device picked) */
            am.mkpage = AM_MKP_TRK_B;                   /* (DAW MODE's page left on a group: not drawn here) */
            redraw();
            memcpy(was, fb, sizeof was);
            am.mkpage = AM_MKP_VPOTS;
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            am.mkpage = mp;
        }
        {                                               /* BT: lit on the beat while Live plays, Live's word 10x a
                                                         * second and up to 15 ms late */
            uint32_t ms, t0, edges = 0, bad = 0, was = 0;
            fm1_ms = (fm1_ms + 999u) / 1000u * 1000u;   /* (a round start: the count does not hang on the time so far) */
            t0 = fm1_ms;
            ABL_IN(106, 1200 >> 7); ABL_IN(107, 1200 & 127); ABL_IN(74, 127);     /* 120 BPM: 500 ms */
            for (ms = 0; ms < 5000u; ms += 5) {
                if (ms % 100u == 0)
                    ABL_IN(67, ((ms + 500u - (ms / 100u * 7u) % 16u) % 500u) * 128u / 500u);
                fm1_ms = t0 + ms;
                am_pers_poll();
                if (ms >= 500u && fm1_led[AM_B_BT] && !was) {
                    edges++;
                    if (ms % 500u > 30u && ms % 500u < 470u)
                        bad++;
                }
                was = fm1_led[AM_B_BT];
            }
            CHECK(edges >= 9 && edges <= 10 && !bad);
            ABL_IN(74, 0);
            run_ms(300);
            CHECK(!fm1_led[AM_B_BT]);
            ABL_IN(106, 1295 >> 7); ABL_IN(107, 1295 & 127);
        }
        {                                               /* OCT+: the keys' octave, nothing to the script */
            int n0, n1;
            ev(AM_EV_KEY, 0, 100); ev(AM_EV_KEY, 0, 0);
            last_msg(0x90, 0, &n0, 0);
            nsent = 0;
            press(AM_B_OCT_UP);
            CHECK(nsent == 0 && am.oct == 1);
            ev(AM_EV_KEY, 0, 100); ev(AM_EV_KEY, 0, 0);
            last_msg(0x90, 0, &n1, 0);
            press(AM_B_OCT_DN);
            CHECK(n1 == n0 + 12 && am.oct == 0);
        }
        {                                               /* PATCH: the pads play notes on Port 1, again: clips */
            static uint16_t was[240 * 240];
            int c1, d1, d2;
            nsent = 0;
            press(AM_B_PATCH);
            CHECK(nsent == 0 && abl.drums);
            ev(AM_EV_PAD, 8, 100);
            ev(AM_EV_PAD, 8, 0);
            CHECK(nsent == 2 && CBL(0) == AM_CBL_MIDI && CBL(1) == AM_CBL_MIDI && last_msg(0x90, &c1, &d1, &d2) && c1 == 9 &&
                  d1 == 36 && d2 > 0 && last_msg(0x80, &c1, &d1, 0) && c1 == 9 && d1 == 36);
            am_pers_title(t, sizeof t);
            CHECK(!strcmp(t, "PUSH DRUMS"));
            ev(AM_EV_PAD, 2, 127);
            frame();
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            dump("push_1_drums");
            nsent = 0;
            press(AM_B_PATCH);                          /* (held over the change: its note still ends) */
            ev(AM_EV_PAD, 2, 0);
            CHECK(nsent == 1 && last_msg(0x80, 0, &d1, 0) && d1 == 46 && !abl.drums);
            nsent = 0;
            ev(AM_EV_PAD, 0, 100);
            ev(AM_EV_PAD, 0, 0);
            CHECK(nsent == 2 && ABL_IS(0, 40u, 127u));
        }
        {                                               /* page 3: MUTE, SOLO; pad 16 ARM; pad 8 MUTE */
            press(AM_B_FADER_BANK); press(AM_B_FADER_BANK);
            ABL_IN(113, 127); ABL_IN(118, 127); ABL_IN(86, 127);
            nsent = 0;
            ev(AM_EV_PAD, 1, 100); ev(AM_EV_PAD, 1, 0);
            ev(AM_EV_PAD, 10, 100); ev(AM_EV_PAD, 10, 0);
            CHECK(nsent == 4 && ABL_IS(0, 113u, 127u) && ABL_IS(1, 113u, 0u) && ABL_IS(2, 118u, 127u));
            redraw();
            dump("push_3_mute");
            {                                           /* a level: its bar alone; a fader: that strip alone */
                static uint16_t was[240 * 240];
                uint32_t s0 = am_mx_drawn, b0 = am_mx_bars;
                ABL_IN(76, 60); ABL_IN(77, 100); ABL_IN(78, 127); ABL_IN(79, 20);
                frame();
                CHECK(am_mx_drawn == s0 && am_mx_bars == b0 + 4u);
                ABL_IN(2, 64);
                frame();
                CHECK(am_mx_drawn == s0 + 1u && am_mx_bars == b0 + 4u);
                memcpy(was, fb, sizeof was);
                redraw();
                CHECK(!memcmp(was, fb, sizeof was));
                dump("push_3_mute");
                ev(AM_EV_ENC, 4, -3);
                frame();
                CHECK(strcmp(am_mx_shown[0].top, "0dB") && am_mx_shown[0].top[str_len(am_mx_shown[0].top) - 1] == 'L');
            }
            {                                           /* the levels: up at once, down smoothly between Live's (10 / s);
                                                         * the peak line held 1 s; drawn alone each frame */
                static uint16_t was[240 * 240];
                uint32_t b0;
                am.dirty = 0;
                ABL_IN(76, 120);                        /* as Live sends it, up or down: its bar alone, next frame */
                CHECK((am.dirty & AM_D_METER) && !(am.dirty & AM_D_CARDS));
                b0 = am_mx_bars;
                frame();
                CHECK(am_mx_bars == b0 + 1u && am_mx_level[0] == (120u | 120u << 8));   /* (no right side yet: the left) */
                ABL_IN(76, 20);
                frame();
                CHECK(am_mx_bars == b0 + 2u && am_mx_level[0] == (20u | 20u << 8));
                fb3[0] = 0xB9; fb3[1] = 76; fb3[2] = 90;    /* the right side (channel 10): its own bar */
                am_pers_rx_cable(fb3, AM_CBL_KEYS);
                CHECK(abl.stereo && abl.mr[0] == 90u && (am.dirty & AM_D_METER));
                frame();
                CHECK(am_mx_bars > b0 + 2u && am_mx_level[0] == (20u | 90u << 8));   /* (the others: their right sides now apart) */
                fb3[0] = 0xB9; fb3[1] = 77; fb3[2] = 127;   /* over 0 dB: red above the gap */
                am_pers_rx_cable(fb3, AM_CBL_KEYS);
                ABL_IN(77, 112);
                am.dirty = 0;
                run_ms(1000);
                ABL_IN(110, 1);
                CHECK(!(am.dirty & AM_D_METER));        /* (nothing new: nothing drawn) */
                ABL_IN(76, 110);
                frame();
                memcpy(was, fb, sizeof was);
                redraw();
                CHECK(!memcmp(was, fb, sizeof was));
                dump("push_3_mixer_peaks");
            }
            CHECK(padled_rgb[0] == (255u << 16 | 120u << 8) && padled_rgb[1] == (44u << 16 | 22u << 8) && padled_rgb[10] == (130u << 8 | 255u));
            nsent = 0;
            ev(AM_EV_PAD, 15, 100); ev(AM_EV_PAD, 15, 0);
            CHECK(nsent == 0 && abl.arm);
            ev(AM_EV_PAD, 0, 100); ev(AM_EV_PAD, 0, 0);
            ev(AM_EV_PAD, 8, 100); ev(AM_EV_PAD, 8, 0);
            CHECK(nsent == 4 && ABL_IS(0, 86u, 127u) && ABL_IS(2, 116u, 127u));
            redraw();
            dump("push_3_arm");
            CHECK(padled_rgb[0] == 255u << 16);
            press(AM_B_PATCH);
            CHECK(!abl.drums);
            ev(AM_EV_PAD, 7, 100); ev(AM_EV_PAD, 7, 0);
            CHECK(!abl.arm);
            press(AM_B_FADER_BANK); press(AM_B_FADER_BANK); press(AM_B_FADER_BANK);
        }
        ABL_IN(AM_AC_BOX, 4);                           /* (the box moved: the names follow) */
        {
            am_card_t k[8];
            am_pers_cards(k);
            CHECK(!strcmp(k[0].label, "PAN 5") && !strcmp(k[5].val, "5-8") && !strcmp(k[4].val, "2-3"));
            ABL_IN(AM_AC_BOX, 0);
        }
        {                                               /* pages 2..5: what is drawn after a page change = drawn whole */
            static const char *const F[4] = {"push_2_knobs", "push_3_mixer", "push_4_param", "push_5_strip"};
            static uint16_t was[240 * 240];
            uint32_t i;
            for (i = 0; i < 5u; i++) {
                press(AM_B_FADER_BANK);
                frame();
                memcpy(was, fb, sizeof was);
                redraw();
                CHECK(abl.page == (i + 1u) % 5u && !memcmp(was, fb, sizeof was));
                if (abl.page == AM_ABP_SEL) {           /* (v8) STRIP: the selected track's meter in the header, alone */
                    uint32_t b0 = am_sm_bars;
                    CHECK(am_sm_w > 100);
                    am.dirty = 0;
                    ABL_IN(AM_AC_SMETER, 100);
                    CHECK((am.dirty & AM_D_METER) && !(am.dirty & (AM_D_CARDS | AM_D_HEAD)));
                    frame();
                    CHECK(am_sm_bars == b0 + 1u && am_sm_level == 100u);
                    fb3[0] = 0xB9; fb3[1] = AM_AC_SMETER; fb3[2] = 120;   /* the right side, over 0 dB */
                    am_pers_rx_cable(fb3, AM_CBL_KEYS);
                    CHECK(abl.smr == 120u && (am.dirty & AM_D_METER));
                    frame();
                    CHECK(am_sm_bars == b0 + 2u && am_sm_level == (100u | 120u << 8));
                    am.dirty = 0;
                    fb3[0] = 0xB9; fb3[1] = AM_AC_SMETER; fb3[2] = 120;   /* (the same again: nothing) */
                    am_pers_rx_cable(fb3, AM_CBL_KEYS);
                    ABL_IN(AM_AC_SMETER, 100);
                    CHECK(!(am.dirty & AM_D_METER));
                    memcpy(was, fb, sizeof was);
                    redraw();
                    CHECK(!memcmp(was, fb, sizeof was));
                } else {
                    CHECK(am_sm_w == 0);                /* (the other pages: no such meter) */
                }
                if (i < 4u) dump(F[i]);
            }
        }
        press(AM_B_KNOB_BANK); press(AM_B_KNOB_BANK);    /* (back from page 1: 5, 4) */
        {                                               /* page 4: GLOBE + < >: the device; < > alone: the track; the
                                                         * pedal: play / stop */
            static uint16_t was[240 * 240];
            ABL_IN(69, 5); ABL_IN(68, 2);
            frame();
            am_pers_title(t, sizeof t);
            CHECK(abl.page == AM_ABP_DEVICE && !strcmp(t, "PARAM"));
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            dump("push_4_focus");
            nsent = 0;
            ev(AM_EV_BTN, AM_B_GLOBE, 1);
            press(AM_B_RIGHT); press(AM_B_LEFT);
            ev(AM_EV_BTN, AM_B_GLOBE, 0);
            CHECK(nsent == 4 && ABL_IS(0, 63u, 127u) && ABL_IS(2, 62u, 127u) && AM_ABL() && abl.page == AM_ABP_DEVICE);
            press(AM_B_RIGHT);
            CHECK(nsent == 6 && ABL_IS(4, 61u, 127u));
            nsent = 0;
            ev(AM_EV_PEDAL, 0, 1); ev(AM_EV_PEDAL, 0, 0);
            CHECK(nsent == 2 && ABL_IS(0, 74u, 127u) && ABL_IS(1, 74u, 0u));
        }
        {                                               /* GLOBE + PARA: MIDI CTRL's Mouse Mode, its settings */
            static uint16_t was[240 * 240];
            uint8_t km = am.kmret, pg = am.page, ap = abl.page;
            uint32_t i, set = 0;
            ev(AM_EV_BTN, AM_B_GLOBE, 1);
            press(AM_B_PARA);
            ev(AM_EV_BTN, AM_B_GLOBE, 0);
            CHECK(AM_ABL() && am.page == AM_PG_MOUSE && am.mret == pg && am.kmret == km);
            am_pers_title(t, sizeof t);
            CHECK(!strcmp(t, "MOUSE"));
            HELPER(AM_VH_PING, 1, 0, 0);
            HELPER(AM_VH_MAP, 0x21, 0x00, 0);
            am.msg_ms = 0;
            frame();
            CHECK(padled_rgb[0] == 0xFF2828u && padled_rgb[5] == 0x00FF8Cu && padled_rgb[7] == 0 && fm1_led[AM_B_PARA]);
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            dump("push_mouse");
            am_hq_r = am_hq_w;                          /* K3 drags, K5 moves; nothing to Live */
            nsent = 0;
            fm1_ms += 500; ev(AM_EV_ENC, 2, 1);
            CHECK(HQN() == 2 && HQIS(0, 1, 0, 0, 0, 0) && HQIS(1, 1, 1, 0, 0, 0) && nsent == 0);
            run_ms(10u * amm.rel10 - 10u);
            CHECK(amm.btn == 1);
            run_ms(15);
            CHECK(amm.btn == 0);
            am_vq_r = am_vq_w;                          /* a pad: the pointer, with the pad's own action */
            nsent = 0;
            ev(AM_EV_PAD, 5, 100); ev(AM_EV_PAD, 5, 0);
            for (i = 0; i < VQN(); i++)
                set |= VQ(i)[0] == AM_VH_PAD_GO && VQ(i)[2] == 5 && VQ(i)[3] == amm.pad_act[5];
            CHECK(set && nsent == 0);
            ev(AM_EV_FADER, 1, 77);                     /* a fader: the track's volume; PLAY, the octave: as before */
            press(AM_B_SEQ_PLAY);
            CHECK(nsent == 3 && ABL_IS(0, 2u, 77u) && ABL_IS(1, 74u, 127u) && !amm.vshow);
            HELPER(AM_VH_PING, 1, 0, 0);                /* PARA held: the pad page, a pad: its position saved */
            ev(AM_EV_BTN, AM_B_PARA, 1);
            run_ms(450);
            CHECK(am.page == AM_PG_PADS);
            am_pers_title(t, sizeof t);
            CHECK(!strcmp(t, "PAD MOUSE"));
            am_vq_r = am_vq_w;
            ev(AM_EV_PAD, 7, 100); ev(AM_EV_PAD, 7, 0);
            for (set = 0, i = 0; i < VQN(); i++)
                set |= VQ(i)[0] == AM_VH_PAD_SAVE && VQ(i)[2] == 7;
            press(AM_B_RIGHT);
            CHECK(set && am.psel == 8);
            am.msg_ms = 0;
            frame();
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            dump("push_mouse_pads");
            ev(AM_EV_BTN, AM_B_PARA, 0);
            CHECK(am.page == AM_PG_MOUSE);
            fm1_ms += 500; ev(AM_EV_ENC, 2, 1);
            CHECK(amm.btn == 1);
            press(AM_B_PARA);                           /* PARA tapped: back, the mouse button let go */
            CHECK(AM_ABL() && am.page == pg && abl.page == ap && amm.want == 0);
            ABL_IN(110, 1);
            run_ms(5);
            frame();
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            CHECK(!fm1_led[AM_B_PARA]);
            for (i = 0; i < 2u; i++) {                  /* opened and closed by GLOBE + PARA; by KNOB BANK */
                ev(AM_EV_BTN, AM_B_GLOBE, 1); press(AM_B_PARA); ev(AM_EV_BTN, AM_B_GLOBE, 0);
                CHECK(am.page == AM_PG_MOUSE);
                if (i) {
                    press(AM_B_KNOB_BANK);
                } else {
                    ev(AM_EV_BTN, AM_B_GLOBE, 1); press(AM_B_PARA); ev(AM_EV_BTN, AM_B_GLOBE, 0);
                }
                CHECK(am.page == pg && abl.page == ap);
            }
            __typeof__(abl) live = abl;
            ev(AM_EV_BTN, AM_B_GLOBE, 1); press(AM_B_PARA);     /* the next DAW from here: closed too */
            press(AM_B_FADER_BANK);
            CHECK(!AM_ABL() && am.page == pg);
            press(AM_B_FADER_BANK); press(AM_B_FADER_BANK); press(AM_B_FADER_BANK);
            ev(AM_EV_BTN, AM_B_GLOBE, 0);
            run_ms(3000);
            CHECK(AM_ABL() && am.page == pg);
            abl = live;
            ABL_IN(110, 1);
            redraw();
        }
        __typeof__(abl) live2 = abl;
        {                                               /* PARAM's pads: 1 on / off, 2 HOT SWAP, 3 Mouse Mode's knobs on /
                                                         * off, 4-6 the device's toggles, 7 / 8 the device, 9-16 devices
                                                         * 1-8; Live's texts: the device's name top left, the knobs' names
                                                         * and values */
#define ABL_TEXT(k_, s_) do { const char *q_ = (s_); ABL_IN(34, (k_)); while (*q_) { ABL_IN(35, *q_); q_++; } \
                              ABL_IN(36, 0); } while (0)
            static uint16_t was[240 * 240];
            uint8_t pg = am.page;
            uint32_t i, c3;
            am_card_t k[8];
            char pb[16];
            CHECK(abl.page == AM_ABP_DEVICE && abl.v[AM_AC_NDEV] == 5 && abl.v[AM_AC_DEV] == 2);
            ABL_IN(56, 127); ABL_IN(57, 0); ABL_IN(29, 2); ABL_IN(26, 127); ABL_IN(27, 0);
            frame();
            CHECK(padled_rgb[0] == 0xFFE600u && padled_rgb[1] == 0x361600u && padled_rgb[2] == 0x005AFFu &&
                  padled_rgb[3] == 0xFF00C8u && padled_rgb[4] == 0x300028u && padled_rgb[5] == 0 &&
                  padled_rgb[6] == 0x464646u && padled_rgb[7] == 0x464646u && padled_rgb[8] == 0x001E28u &&
                  padled_rgb[9] == 0x00C8FFu && padled_rgb[12] == 0x001E28u && padled_rgb[13] == 0 && padled_rgb[15] == 0);
            ABL_IN(56, 0);
            frame();
            CHECK(padled_rgb[0] == 0x322C00u);          /* (the device off: dim yellow) */
            ABL_IN(56, 127);
            am_pers_cards(k);                           /* no text from Live yet: PARAM n, its %, ABLETON PUSH */
            am_mode_name(t, sizeof t);
            CHECK(!strcmp(k[0].label, "PARAM 1") && !strcmp(k[0].val, "0%") && !strcmp(t, "ABLETON PUSH"));
            ABL_TEXT(0, "Operator"); ABL_TEXT(1, "Filter Freq"); ABL_TEXT(2, "Osc-A Lvl"); ABL_TEXT(12, "1.20 kHz");
            ABL_TEXT(13, "-6.0 dB"); ABL_TEXT(9, "Osc-A On"); ABL_TEXT(10, "Filter On"); ABL_TEXT(14, "");
            am_pers_cards(k);
            am_mode_name(t, sizeof t);
            CHECK(!strcmp(t, "Operator") && !strcmp(k[0].label, "Filter Fr") && !strcmp(k[0].val, "1.20 kHz") &&
                  !strcmp(k[1].label, "Osc-A Lvl") && !strcmp(k[1].val, "-6.0 dB") && !strcmp(k[2].label, "PARAM 3") &&
                  !strcmp(k[2].val, "--") && k[2].dim);   /* (no name from Live there: a gap in the bank) */
            am_abl_small_text(3, pb, sizeof pb);
            CHECK(!strcmp(pb, "Osc-"));
            am_abl_small_text(5, pb, sizeof pb);
            CHECK(!pb[0]);
            ABL_TEXT(0, "Glue Compressor Extra Long");  /* (a long name: cut, drawn whole) */
            am_mode_name(t, sizeof t);
            CHECK(!strcmp(t, "Glue Compressor "));
            frame();
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            ABL_TEXT(0, "Operator");
            press(AM_B_FADER_BANK);                     /* (another page: ABLETON PUSH again) */
            am_mode_name(t, sizeof t);
            CHECK(!strcmp(t, "ABLETON PUSH"));
            press(AM_B_KNOB_BANK);
            nsent = 0;                                  /* pads 4, 5: the toggles; 6 (the device has 2): nothing */
            ev(AM_EV_PAD, 3, 100); ev(AM_EV_PAD, 3, 0);
            ev(AM_EV_PAD, 4, 100); ev(AM_EV_PAD, 4, 0);
            ev(AM_EV_PAD, 5, 100); ev(AM_EV_PAD, 5, 0);
            CHECK(nsent == 4 && ABL_IS(0, 26u, 127u) && ABL_IS(1, 26u, 0u) && ABL_IS(2, 27u, 127u) && ABL_IS(3, 27u, 0u) &&
                  am.page == pg);
            nsent = 0;
            ev(AM_EV_PAD, 0, 100); ev(AM_EV_PAD, 0, 0); /* on / off; the previous / next device; device 5, 1 */
            ev(AM_EV_PAD, 6, 100); ev(AM_EV_PAD, 6, 0);
            ev(AM_EV_PAD, 7, 100); ev(AM_EV_PAD, 7, 0);
            ev(AM_EV_PAD, 12, 100); ev(AM_EV_PAD, 12, 0);
            ev(AM_EV_PAD, 8, 100); ev(AM_EV_PAD, 8, 0);
            CHECK(nsent == 10 && ABL_IS(0, 56u, 127u) && ABL_IS(1, 56u, 0u) && ABL_IS(2, 62u, 127u) && ABL_IS(3, 62u, 0u) &&
                  ABL_IS(4, 63u, 127u) && ABL_IS(5, 63u, 0u) && ABL_IS(6, 58u, 5u) && ABL_IS(7, 58u, 0u) &&
                  ABL_IS(8, 58u, 1u) && ABL_IS(9, 58u, 0u));
            nsent = 0;                                  /* HOT SWAP tapped: on, again: off */
            ev(AM_EV_PAD, 1, 100); run_ms(100); ev(AM_EV_PAD, 1, 0);
            CHECK(nsent == 1 && ABL_IS(0, 57u, 127u) && abl.v[57] == 127);
            frame();
            CHECK(padled_rgb[1] == 0xFF6E00u);
            ev(AM_EV_PAD, 1, 100); run_ms(100); ev(AM_EV_PAD, 1, 0);
            CHECK(nsent == 2 && ABL_IS(1, 57u, 1u) && abl.v[57] == 0);
            nsent = 0;                                  /* held: on while held */
            ev(AM_EV_PAD, 1, 100); run_ms(600); ev(AM_EV_PAD, 1, 0);
            CHECK(nsent == 2 && ABL_IS(0, 57u, 127u) && ABL_IS(1, 57u, 1u));
            ABL_IN(57, 127);                            /* (on in Live) held: on still */
            nsent = 0;
            ev(AM_EV_PAD, 1, 100); run_ms(600); ev(AM_EV_PAD, 1, 0);
            CHECK(nsent == 0 && abl.v[57] == 127);
            ABL_IN(57, 0);
            press(AM_B_PATCH);                          /* (PATCH: not on PARAM) */
            CHECK(!abl.drums);
            frame();
            redraw();
            dump("push_4_param");
            nsent = 0;                                  /* pad 3 tapped: Mouse Mode's screen and knobs, blinking green */
            HELPER(AM_VH_PING, 1, 0, 0);
            ev(AM_EV_PAD, 2, 100); ev(AM_EV_PAD, 2, 0);
            CHECK(abl.peek && am.page == AM_PG_MOUSE && AM_ABL() && abl.page == AM_ABP_DEVICE && nsent == 0);
            am_pers_title(t, sizeof t);
            CHECK(!strcmp(t, "MOUSE"));
            fm1_ms = (fm1_ms / 500u + 1u) * 500u + 10u;
            am_pers_poll();
            frame();
            c3 = padled_rgb[2];
            CHECK(padled_rgb[0] == 0xFFE600u && padled_rgb[3] == 0xFF00C8u && (c3 == 0x00E628u || c3 == 0));
            run_ms(250);
            frame();
            CHECK(padled_rgb[2] != c3 && (padled_rgb[2] == 0x00E628u || padled_rgb[2] == 0));
            am_hq_r = am_hq_w;                          /* K3: the mouse drags; nothing to Live */
            fm1_ms += 500; ev(AM_EV_ENC, 2, 1);
            CHECK(HQN() >= 1 && amm.btn == 1 && nsent == 0);
            {                                           /* K8: the AI KNOB (CC 9, 64 + the turn); K7: the wheel */
                uint32_t q0;
                nsent = 0;
                am_pers_cards(k);
                CHECK(!strcmp(k[7].label, "AI KNOB") && !strcmp(k[7].val, "CLICK ONE") && !strcmp(k[6].label, "SCROLL") &&
                      !strcmp(k[6].val, "UP DN"));
                ev(AM_EV_ENC, 7, 3);
                ev(AM_EV_ENC, 7, -2);
                CHECK(nsent == 2 && ABL_IS(0, 9u, 67u) && ABL_IS(1, 9u, 62u));
                ABL_TEXT(22, "Filter Fr");
                ABL_TEXT(23, "1.20 kHz");
                am_pers_cards(k);
                CHECK(!strcmp(k[7].label, "Filter Fr") && !strcmp(k[7].val, "1.20 kHz") && k[7].hot);
                run_ms(3000);
                ABL_IN(110, 1);                         /* (the script's heartbeat meanwhile) */
                am_pers_cards(k);
                CHECK(!strcmp(k[7].label, "AI KNOB") && !strcmp(k[7].val, "Filter Fr") && !k[7].hot);
                nsent = 0;
                q0 = HQN();
                amm.wh = 0;
                fm1_ms += 500; ev(AM_EV_ENC, 6, 1);
                CHECK(nsent == 0 && HQN() > q0);       /* (the wheel: a HID report, nothing to Live) */
                ev(AM_EV_ENC, 7, 1);
                am_pers_cards(k);
                CHECK(k[6].hot && k[7].hot && !strcmp(k[7].label, "Filter Fr"));
                nsent = 0;
            }
            am.msg_ms = 0;
            {
                char ft[48];
                am_pers_foot(ft, sizeof ft);
                CHECK(strstr(ft, "PAD 3: BACK TO PARAM") != 0);
            }
            frame();
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            dump("push_4_param_mouse");
            ev(AM_EV_FADER, 0, 50);                     /* the faders, the other pads: this mode's still */
            ev(AM_EV_PAD, 6, 100); ev(AM_EV_PAD, 6, 0);
            CHECK(nsent == 3 && ABL_IS(0, 1u, 50u) && ABL_IS(1, 62u, 127u) && am.page == AM_PG_MOUSE);
            nsent = 0;
            ev(AM_EV_PAD, 2, 100); ev(AM_EV_PAD, 2, 0); /* pad 3 again: PARAM, the mouse button up, nothing stuck */
            CHECK(!abl.peek && am.page == pg && amm.want == 0 && !amm.drag && nsent == 0 && AM_ABLV());
            am_pers_title(t, sizeof t);
            CHECK(!strcmp(t, "PARAM"));
            run_ms(300);
            frame();
            CHECK(padled_rgb[2] == 0x005AFFu && amm.btn == 0);
            nsent = 0;
            turn(0, 1, 100);                            /* (the knobs: PARAM's again) */
            CHECK(nsent == 1 && ((sent[0] >> 16) & 127u) == 10u);
            ev(AM_EV_PAD, 2, 100); ev(AM_EV_PAD, 2, 0); /* FADER BANK meanwhile: off, the next page */
            fm1_ms += 500; ev(AM_EV_ENC, 2, 1);
            press(AM_B_FADER_BANK);
            CHECK(!abl.peek && am.page == pg && abl.page == AM_ABP_SEL && amm.want == 0);
            press(AM_B_KNOB_BANK);
            ev(AM_EV_PAD, 2, 100); ev(AM_EV_PAD, 2, 0); /* on over a mode change: off */
            am_daw_leave();
            CHECK(!abl.peek && am.page == pg);
            am_daw_enter();
            abl = live2;
            {                                           /* PARAM: SEQ REC held = LEARN; tapped = RECORD */
                static uint16_t w2[240 * 240];
                int8_t oc;
                char sm[8];
                abl.page = AM_ABP_DEVICE;
                am.dirty |= AM_D_ALL;
                ABL_IN(90, 8); ABL_IN(29, 2); ABL_TEXT(9, "Osc-A On"); ABL_TEXT(10, "Filter On");
                ABL_IN(68, 1); ABL_IN(69, 5); ABL_TEXT(0, "Operator");
                {
                    static const char *const PN[8] = {"Algorithm", "Osc-A Lvl", "Filter Freq", "Filter Res",
                                                      "Osc-B Lvl", "Osc-C Lvl", "Osc-D Lvl", "Transpose"};
                    static const char *const PV[8] = {"1", "0.0 dB", "1.20 kHz", "0.31", "-12 dB", "-inf dB",
                                                      "-inf dB", "0 st"};
                    uint32_t q;
                    for (q = 0; q < 8u; q++) {
                        ABL_TEXT(1u + q, PN[q]);
                        ABL_TEXT(12u + q, PV[q]);
                        ABL_IN(10u + q, 20u + q * 12u);
                    }
                }
                nsent = 0;
                press(AM_B_SEQ_REC);
                CHECK(nsent == 2 && ABL_IS(0, 75u, 127u) && ABL_IS(1, 75u, 0u) && !abl.lrn);
                nsent = 0;
                ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
                run_ms(200);
                CHECK(abl.lrn == 1 && nsent == 0);
                run_ms(250);
                CHECK(abl.lrn == 2 && nsent == 1 && ABL_IS(0, 39u, 127u));
                am_pers_title(t, sizeof t);
                CHECK(!strcmp(t, "LEARN"));
                am_mode_name(t, sizeof t);
                CHECK(!strcmp(t, "CLICK A CONTROL"));
                ABL_TEXT(20, "!");
                am_mode_name(t, sizeof t);
                CHECK(!strcmp(t, "NOT THIS DEVICE"));
                ABL_TEXT(20, "Filter Freq");
                am_mode_name(t, sizeof t);
                CHECK(!strcmp(t, "Filter Freq"));
                nsent = 0;                              /* K3 takes it; pad 5 */
                ev(AM_EV_ENC, 2, 1);
                ev(AM_EV_PAD, 4, 100); ev(AM_EV_PAD, 4, 0);
                CHECK(nsent == 2 && ABL_IS(0, 39u, 3u) && ABL_IS(1, 39u, 10u));
                oc = am.oct;                            /* OCT- held: back to Live's own; OCT+: all; no octave */
                ev(AM_EV_BTN, AM_B_OCT_DN, 1);
                nsent = 0;
                ev(AM_EV_ENC, 0, -1);
                ev(AM_EV_PAD, 3, 100); ev(AM_EV_PAD, 3, 0);
                ev(AM_EV_BTN, AM_B_OCT_DN, 0);
                press(AM_B_OCT_UP);
                CHECK(nsent == 3 && ABL_IS(0, 39u, 33u) && ABL_IS(1, 39u, 41u) && ABL_IS(2, 39u, 64u) && am.oct == oc);
                nsent = 0;                              /* (the banks, PATCH, the other pads: nothing meanwhile) */
                press(AM_B_KNOB_BANK);
                press(AM_B_PATCH);
                ev(AM_EV_PAD, 9, 100); ev(AM_EV_PAD, 9, 0);
                CHECK(nsent == 0 && abl.page == AM_ABP_DEVICE && !abl.drums);
                ev(AM_EV_FADER, 0, 33);                 /* (the faders: as ever) */
                CHECK(nsent == 1 && ABL_IS(0, 1u, 33u));
                ABL_IN(18, 4); ABL_IN(19, 4);           /* the script: K3, pad 5 learned */
                frame();
                CHECK(padled_rgb[3] == 0x0078A0u && padled_rgb[4] == 0x0078A0u && padled_rgb[5] == 0x0078A0u);
                memcpy(w2, fb, sizeof w2);
                redraw();
                CHECK(!memcmp(w2, fb, sizeof w2));
                dump("push_4_param_learn");
                nsent = 0;
                ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
                CHECK(!abl.lrn && nsent == 1 && ABL_IS(0, 39u, 0u));
                am_pers_cards(k);
                am_abl_small_text(4, sm, sizeof sm);
                CHECK(k[2].hot && !k[1].hot && !strcmp(sm, "*Fil"));
                am_pers_title(t, sizeof t);
                CHECK(!strcmp(t, "PARAM"));
                frame();
                dump("push_4_param_learned");
                ev(AM_EV_BTN, AM_B_SEQ_REC, 1);         /* a knob at once: LEARN without the wait */
                nsent = 0;
                ev(AM_EV_ENC, 1, 1);
                ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
                CHECK(nsent == 3 && ABL_IS(0, 39u, 127u) && ABL_IS(1, 39u, 2u) && ABL_IS(2, 39u, 0u));
                /* a new bank: its name a moment */
                ABL_TEXT(21, "Oscillator");
                am_mode_name(t, sizeof t);
                CHECK(!strcmp(t, "Oscillator"));
                run_ms(1600);
                am_mode_name(t, sizeof t);
                CHECK(!strcmp(t, "Operator"));
                ev(AM_EV_BTN, AM_B_SEQ_REC, 1);         /* leaving the mode in LEARN: ended */
                run_ms(450);
                nsent = 0;
                am_daw_leave();
                CHECK(!abl.lrn && nsent >= 1 && ABL_IS(0, 39u, 0u));
                ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
                am_daw_enter();
                abl = live2;
                abl.page = AM_ABP_CLIPS;                /* the other pages: RECORD as before */
                nsent = 0;
                ev(AM_EV_BTN, AM_B_SEQ_REC, 1);
                CHECK(nsent == 1 && ABL_IS(0, 75u, 127u));
                ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
                abl = live2;
            }
            {                                           /* pads 6 ARM, 7 REC, 14 PLAY, 15 STOP on every page but PARAM */
                static const uint8_t PG[4] = {AM_ABP_CLIPS, AM_ABP_KNOBS, AM_ABP_TRACKS, AM_ABP_SEL};
                uint32_t q;
                abl = live2;
                abl.drums = 0;
                ABL_IN(110, 1);
                ABL_IN(100, 0); ABL_IN(96, 0);          /* (record off, nothing held) */
                for (q = 0; q < 4u; q++) {
                    abl.page = PG[q];
                    am.dirty |= AM_D_ALL;
                    nsent = 0;
                    ev(AM_EV_PAD, 5, 100); ev(AM_EV_PAD, 5, 0);
                    ev(AM_EV_PAD, 6, 100); ev(AM_EV_PAD, 6, 0);
                    ev(AM_EV_PAD, 13, 100); ev(AM_EV_PAD, 13, 0);
                    ev(AM_EV_PAD, 14, 100); ev(AM_EV_PAD, 14, 0);
                    CHECK(nsent == 8 && ABL_IS(0, 45u, 127u) && ABL_IS(2, 54u, 127u) && ABL_IS(4, 53u, 127u) &&
                          ABL_IS(6, 46u, 127u));       /* (the script's pads 6 ARM, 15 REC, 14 PLAY, 7 STOP clips) */
                    frame();
                    CHECK(padled_rgb[6] == 0x320000u && padled_rgb[14] == 0x362C00u);
                    ABL_IN(100, 127);                   /* Live records: pad 7 bright red */
                    frame();
                    CHECK(padled_rgb[6] == 0xFF0000u && padled_rgb[14] == 0x362C00u);
                    ABL_IN(100, 0);
                }
                abl.page = AM_ABP_CLIPS;
                am.dirty |= AM_D_ALL;
                frame();
                dump("push_1_transport_pads");
                abl.page = AM_ABP_DEVICE;               /* PARAM: as before (pad 7 the previous device) */
                nsent = 0;
                ev(AM_EV_PAD, 6, 100); ev(AM_EV_PAD, 6, 0);
                CHECK(nsent >= 1 && ABL_IS(0, 62u, 127u));
                abl = live2;
            }
            {                                           /* PARAM: OCT- / OCT+ halves A / B (the keys' octave elsewhere) */
                int8_t oc;
                abl = live2;
                ABL_IN(110, 1);
                abl.page = AM_ABP_DEVICE;
                am.dirty |= AM_D_ALL;
                oc = am.oct;
                nsent = 0;
                press(AM_B_OCT_UP);
                press(AM_B_OCT_DN);
                CHECK(nsent == 2 && ABL_IS(0, 65u, 127u) && ABL_IS(1, 65u, 1u) && am.oct == oc);
                ABL_IN(103, 2);
                am_pers_title(t, sizeof t);
                CHECK(!strcmp(t, "PARAM B"));
                ABL_IN(103, 3);
                am_pers_title(t, sizeof t);
                CHECK(!strcmp(t, "PARAM A"));
                frame();
                dump("push_4_param_a");
                ev(AM_EV_BTN, AM_B_OCT_DN, 1);          /* (both: the UBOOT combo, no bank) */
                nsent = 0;
                ev(AM_EV_BTN, AM_B_OCT_UP, 1);
                ev(AM_EV_BTN, AM_B_OCT_UP, 0);
                ev(AM_EV_BTN, AM_B_OCT_DN, 0);
                CHECK(nsent == 0);
                ev(AM_EV_BTN, AM_B_SEQ_REC, 1);         /* SEQ REC held: OCT+ LEARN's clear all, no bank */
                nsent = 0;
                press(AM_B_OCT_UP);
                CHECK(nsent == 2 && ABL_IS(0, 39u, 127u) && ABL_IS(1, 39u, 64u));
                ev(AM_EV_BTN, AM_B_SEQ_REC, 0);
                abl.page = AM_ABP_CLIPS;                /* the other pages: the keys' octave */
                nsent = 0;
                press(AM_B_OCT_UP);
                CHECK(nsent == 0 && am.oct == oc + 1);
                press(AM_B_OCT_DN);
                CHECK(am.oct == oc);
                abl = live2;
            }
#undef ABL_TEXT
        }
        {                                               /* GLOBE tapped: PEDAL SETUP; the pedal's action, TAP / MOMENTARY;
                                                         * OFF: CC 64; KNOB BANK, GLOBE close it */
            static uint16_t was[240 * 240];
            uint8_t pg = am.page, ap = abl.page;
            uint32_t a;
            int d1, d2;
            am_card_t k[8];
            press(AM_B_GLOBE);
            am_pers_title(t, sizeof t);
            CHECK(abl.pset && am.page == pg && AM_ABLV() && !strcmp(t, "PEDAL SETUP") && am.aped == 0);
            ABL_IN(38, 1 | 16);                         /* (Live: playing, LOOP on) */
            am_pers_cards(k);
            CHECK(!strcmp(k[0].val, "PLAY/STOP") && !strcmp(k[1].val, "TAP") && !strcmp(k[2].val, "ON") &&
                  !strcmp(k[6].label, "LOOP") && !strcmp(k[6].val, "ON") && !strcmp(k[3].val, "OFF"));
            frame();
            CHECK(padled_rgb[0] == 0x00C8FFu && padled_rgb[1] == 0x001E28u && padled_rgb[15] == 0x28282Au &&
                  padled_rgb[13] == 0);
            nsent = 0;                                  /* PLAY / STOP, TAP: the script's PLAY, as before */
            ev(AM_EV_PEDAL, 0, 1); ev(AM_EV_PEDAL, 0, 0);
            CHECK(nsent == 2 && ABL_IS(0, 74u, 127u) && ABL_IS(1, 74u, 0u));
            for (a = 0; a < AM_AP_OFF; a++) {           /* each action: TAP CC 37 = a + 1; MOMENTARY a + 33, a + 65 */
                ev(AM_EV_PAD, a, 100); ev(AM_EV_PAD, a, 0);
                CHECK((am.aped & 0x7Fu) == a);
                nsent = 0;
                ev(AM_EV_PEDAL, 0, 1); ev(AM_EV_PEDAL, 0, 0);
                if (a)
                    CHECK(nsent == 2 && ABL_IS(0, 37u, a + 1u) && ABL_IS(1, 37u, 0u));
                ev(AM_EV_PAD, 15, 100); ev(AM_EV_PAD, 15, 0);
                CHECK(am.aped == (a | AM_AP_MOM));
                nsent = 0;
                ev(AM_EV_PEDAL, 0, 1);
                ev(AM_EV_PAD, 3, 100); ev(AM_EV_PAD, 3, 0);     /* (the pedal down: no change meanwhile) */
                ev(AM_EV_PEDAL, 0, 0);
                CHECK(nsent == 2 && ABL_IS(0, 37u, a + 33u) && ABL_IS(1, 37u, a + 65u) && am.aped == (a | AM_AP_MOM));
                ev(AM_EV_PAD, 15, 100); ev(AM_EV_PAD, 15, 0);
            }
            press(AM_B_RIGHT);                          /* < >, K1, K2: the same picks */
            CHECK(am.aped == AM_AP_OFF);
            press(AM_B_RIGHT);
            CHECK(am.aped == AM_AP_PLAYSTOP);
            press(AM_B_LEFT);
            ev(AM_EV_ENC, 0, -1);
            CHECK(am.aped == AM_AP_CLIP);
            ev(AM_EV_ENC, 0, 1);
            CHECK(am.aped == AM_AP_OFF);
            nsent = 0;                                  /* OFF: CC 64 as MIDI CTRL's, nothing to Live */
            ev(AM_EV_PEDAL, 0, 1);
            CHECK(last_msg(0xB0, 0, &d1, &d2) && d1 == 64 && d2 == 127 && nsent == 1);
            ev(AM_EV_PEDAL, 0, 0);
            CHECK(last_msg(0xB0, 0, &d1, &d2) && d1 == 64 && d2 == 0);
            am_pers_cards(k);
            CHECK(!strcmp(k[0].val, "OFF CC64") && !strcmp(k[1].val, "CC 64"));
            ev(AM_EV_PAD, AM_AP_LOOP, 100); ev(AM_EV_PAD, AM_AP_LOOP, 0);
            ev(AM_EV_ENC, 1, 1);
            CHECK(am.aped == (AM_AP_LOOP | AM_AP_MOM));
            frame();
            memcpy(was, fb, sizeof was);
            redraw();
            CHECK(!memcmp(was, fb, sizeof was));
            dump("push_pedal_setup");
            nsent = 0;                                  /* the faders: this mode's meanwhile */
            ev(AM_EV_FADER, 0, 40);
            CHECK(nsent == 1 && ABL_IS(0, 1u, 40u));
            press(AM_B_KNOB_BANK);                      /* KNOB BANK: closed, the page as it was */
            CHECK(!abl.pset && abl.page == ap && am.page == pg);
            press(AM_B_GLOBE);
            press(AM_B_GLOBE);                          /* GLOBE again: closed */
            CHECK(!abl.pset && abl.page == ap);
            press(AM_B_GLOBE);
            press(AM_B_PATCH);                          /* (PATCH there: nothing) */
            CHECK(abl.pset && !abl.drums && am.page == pg);
            ev(AM_EV_BTN, AM_B_GLOBE, 1);               /* GLOBE + < > (held with another): as before, no tap */
            press(AM_B_RIGHT);
            ev(AM_EV_BTN, AM_B_GLOBE, 0);
            CHECK(abl.pset);
            press(AM_B_GLOBE);
            CHECK(am.page == pg && !abl.pset && AM_ABLV());
            nsent = 0;                                  /* LOOP, MOMENTARY, outside the page too */
            ev(AM_EV_PEDAL, 0, 1); ev(AM_EV_PEDAL, 0, 0);
            CHECK(nsent == 2 && ABL_IS(0, 37u, AM_AP_LOOP + 33u) && ABL_IS(1, 37u, AM_AP_LOOP + 65u));
        }
        nsent = 0;
        turn(2, 1, 100);                                /* page 4, K3: PARAM 3 from 32; K7: the device has 6 */
        turn(6, 1, 100);
        CHECK(nsent == 1 && ABL_IS(0, 12u, 33u));
        fb3[0] = 0xB8; fb3[1] = 12; fb3[2] = 99;        /* (ARBI MACKIE: not the script's port) */
        am_pers_rx_cable(fb3, AM_CBL_MACKIE);
        CHECK(abl.v[12] == 33);
        nsent = 0;                                      /* the keys: notes, as DAW MODE's */
        ev(AM_EV_KEY, 0, 100);
        ev(AM_EV_KEY, 0, 0);
        CHECK(count_msg(0x90) == 1 && count_msg(0xB0) == 0);
        run_ms(4000);
        CHECK(!abl.linked);                             /* (the script gone) */
        /* kept: the flavour (record mkproto 2) */
        am_save_now();
        CHECK(am_st.cur.mkproto == (AM_DW_ABL | 4u));     /* (bit 2: DAW PROTOCOL HUI) */
        boot();
        CHECK(am.dawm == AM_DW_ABL && am.dawp == AM_DW_HUI && am_mk.proto == AM_MK_MCU);
        CHECK(am.aped == (AM_AP_LOOP | AM_AP_MOM));     /* (PEDAL SETUP's pick: kept over the reboot) */
        am.aped = 0;
        am_pers_set(AM_P_MCU);
        run_ms(810);
        GLOBE_WITH(AM_B_FADER_BANK);                    /* FL STUDIO: the Mackie adapter, MCU */
        am_pers_title(t, sizeof t);
        CHECK(am.dawm == AM_DW_FL && am_mk.active && am_mk.proto == AM_MK_MCU && !strcmp(am.bn_v, "FL STUDIO") &&
              !strcmp(t, "GROUP A"));                   /* (its name: top left) */
        GLOBE_WITH(AM_B_FADER_BANK);
        CHECK(am.dawm == AM_DW_MCU);
        am.dawp = AM_DW_MCU;
        am_pers_set(AM_P_DUMB);
        run_ms(810);
        am_save_now();
        am_splash_on = 0;
#undef GLOBE_WITH
#undef SENT_IS
    }

    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
