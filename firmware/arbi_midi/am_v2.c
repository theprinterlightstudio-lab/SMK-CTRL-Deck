/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI V2: the generic plugin action transport (architecture.md 5, 8) over the helper link (am_hid.h, EP3).
 *
 * Every V2 message rides in one V1 report with its own command, AM_VH_V2 (0x50, both ways), so no V1 report changes
 * and the V2 command IDs cannot meet a V1 one:
 *   [0] AM_VH_V2  [1] seq (the link's, as every report)  [2] version (AM_V2_VER)  [3] V2 command  [4] payload length
 *   [5..63] payload (AM_V2_MAX, 59 bytes)
 * A report of another version, a length past the report or a command unknown here is dropped (am_v2.bad).
 *
 * The SMK speaks V2 only after the helper's CAPABILITY_SYNC: an older helper never sees a V2 report. Then the SMK
 * answers with its own CAPABILITY_SYNC and asks for the actions (ACTION_DISCOVER).
 *
 * Actions: the helper registers a plugin action by its stable identity ("com.arbi.cubase" + "track.select", each 1..27
 * characters 0x21..0x7E); the SMK gives it a runtime handle (0..AM_V2_N - 1, its slot). The same identity again: the
 * same handle (made AVAILABLE again). UNREGISTER or the link gone: UNAVAIL, the identity kept (8.5). Handles are not
 * saved: the assignments to controls will keep the identity (a later stage) and find the handle again.
 *
 *   ACTION_REGISTER     PC -> SMK  req, plugin_id NUL action_id NUL            -> RESULT req code handle
 *   ACTION_UNREGISTER   PC -> SMK  req, handle (0xFF: every one)               -> RESULT req code handle
 *   ACTION_TRIGGER      SMK -> PC  tseq, handle, type (AM_V2T_*), value (s16 LE), control kind, page, index
 *                                                                              <- RESULT tseq code handle
 *   ACTION_RESULT       both       req, code (AM_V2R_*), handle
 *   ACTION_FEEDBACK     PC -> SMK  handle, what (AM_V2F_*), data: VALUE s16 LE; LED 0 / 1; TEXT up to 16 characters
 *   ACTION_UPDATE       PC -> SMK  req, handle, n (0..16), n parameter bytes   -> RESULT req code handle
 *   ACTION_DISCOVER     SMK -> PC  (none): register your actions (again)
 *   CAPABILITY_SYNC     both       major, minor, caps (u16 LE, AM_V2C_*), slots, max payload
 *   CONTROL             SMK -> PC  type (AM_V2T_*), value (s16 LE), control kind (5 a pad, 6 a knob, 7 < > on its
 *                                  page: value -1 / +1), page, index: a COMPANION pad / knob used (no handle, no result)
 *   LOOK                PC -> SMK  control (0..15 a pad, 16..23 a knob), r g b, flags (bit 0 pressed), text (up to
 *                                  AM_V2_CT - 1 characters): how a COMPANION pad / knob looks (the Satellite's KEY-STATE)
 * (CONTROL / LOOK: AM_V2C_COMP, the COMPANION pads and knobs, am_patch.c: no plugin action slot used)
 * A trigger without its result within AM_V2_TMO_MS: TIMEOUT (the entry's last result). */
#define AM_V2_VER 2u
#define AM_V2_MAX 59u                                   /* payload bytes in one report (64 - 5) */
#define AM_V2_N 16u                                     /* registry slots: handles 0..15 */
#define AM_V2_ID 28u                                    /* an identity: 27 characters + NUL */
#define AM_V2_TMO_MS 1000u
enum { AM_V2_REGISTER = 0x40, AM_V2_UNREGISTER = 0x41, AM_V2_TRIGGER = 0x42, AM_V2_RESULT = 0x43, AM_V2_FEEDBACK = 0x44,
       AM_V2_UPDATE = 0x45, AM_V2_DISCOVER = 0x46, AM_V2_CAPS = 0x47, AM_V2_CONTROL = 0x48, AM_V2_LOOK = 0x49 };
enum { AM_V2R_SUCCESS, AM_V2R_FAILED, AM_V2R_BUSY, AM_V2R_UNAVAILABLE, AM_V2R_INVALID, AM_V2R_TIMEOUT, AM_V2R_UNSUPPORTED,
       AM_V2R_NONE = 0xFF };
enum { AM_V2S_EMPTY, AM_V2S_AVAILABLE, AM_V2S_ACTIVE, AM_V2S_UNAVAIL };   /* ACTIVE: a trigger waits for its result */
enum { AM_V2T_PRESS = 1, AM_V2T_RELEASE = 2, AM_V2T_TURN = 3, AM_V2T_SET = 4 };   /* SET: (faders) a PATCH fader, 0..127 */
enum { AM_V2F_VALUE, AM_V2F_LED, AM_V2F_TEXT };
enum { AM_V2C_ACTIONS = 1, AM_V2C_FEEDBACK = 2, AM_V2C_UPDATE = 4, AM_V2C_COMP = 8 };
#define AM_V2_CAPS_SMK (AM_V2C_ACTIONS | AM_V2C_FEEDBACK | AM_V2C_UPDATE | AM_V2C_COMP)
#define AM_V2_CN 24u                                    /* COMPANION looks: the 16 pads, the 8 knobs */
#define AM_V2_CT 13u                                    /* a look's text: 12 characters + NUL */
typedef struct { uint8_t rgb[3], on; char text[AM_V2_CT]; } am_v2_look_t;

typedef struct {
    char pid[AM_V2_ID], aid[AM_V2_ID];                  /* the stable identity */
    uint8_t state;                                      /* AM_V2S_* */
    uint8_t last;                                       /* the last trigger's result (AM_V2R_*; NONE: none yet) */
    uint8_t tseq;                                       /* the trigger waiting (ACTIVE) */
    uint8_t np, par[16];                                /* ACTION_UPDATE's parameters */
    uint8_t led;                                        /* FEEDBACK: LED, value, text */
    int16_t val;
    char text[17];
    uint16_t trig;                                      /* triggers sent */
    uint32_t t_ms;                                      /* the last trigger (fm1_ms) */
} am_v2_act_t;
static struct {
    uint8_t on;                                         /* the helper speaks V2 (its CAPABILITY_SYNC came) */
    uint16_t hcaps;                                     /* .. what it can */
    uint8_t tseq;                                       /* the next trigger's number */
    uint8_t want_caps, want_disc;                       /* to send (the ring was full) */
    uint32_t bad, sent, got;                            /* (the tests) dropped reports, V2 reports up, in */
    uint8_t said, said_code;                            /* a trigger's result to show (not SUCCESS: TIMEOUT ..) */
    uint8_t fb_new;                                     /* FEEDBACK came: the cards, the LEDs drawn again */
    am_v2_act_t a[AM_V2_N];
    am_v2_look_t look[AM_V2_CN];                        /* (LOOK) the COMPANION pads' and knobs' looks; link gone: none */
} am_v2;

static int am_v2_send(uint32_t cmd, const uint8_t *p, uint32_t n)   /* 0: the ring full */
{
    uint8_t b[3u + AM_V2_MAX];
    uint32_t i;
    if (n > AM_V2_MAX)
        return 0;
    b[0] = AM_V2_VER;
    b[1] = (uint8_t)cmd;
    b[2] = (uint8_t)n;
    for (i = 0; i < n; i++)
        b[3 + i] = p[i];
    if (!am_vh_send(AM_VH_V2, b, 3u + n))
        return 0;
    am_v2.sent++;
    return 1;
}
static void am_v2_result(uint32_t req, uint32_t code, uint32_t h)
{
    uint8_t p[3] = {(uint8_t)req, (uint8_t)code, (uint8_t)h};
    am_v2_send(AM_V2_RESULT, p, 3);
}
static int am_v2_caps_send(void)
{
    uint8_t p[6] = {AM_V2_VER, 0, (uint8_t)AM_V2_CAPS_SMK, (uint8_t)(AM_V2_CAPS_SMK >> 8), AM_V2_N, AM_V2_MAX};
    return am_v2_send(AM_V2_CAPS, p, 6);
}
/* an identity: 1..27 characters 0x21..0x7E then NUL, within the n bytes at s; its length + 1, 0 if not */
static uint32_t am_v2_id(const uint8_t *s, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n && i < AM_V2_ID; i++) {
        if (!s[i])
            return i ? i + 1u : 0u;
        if (s[i] < 0x21u || s[i] > 0x7Eu)
            return 0;
    }
    return 0;
}
static void am_v2_register(const uint8_t *p, uint32_t n)
{
    uint32_t lp, la, i, free = AM_V2_N;
    if (n < 1u)
        return;
    lp = am_v2_id(p + 1, n - 1u);
    la = lp ? am_v2_id(p + 1 + lp, n - 1u - lp) : 0u;
    if (!la) {
        am_v2_result(p[0], AM_V2R_INVALID, 0xFF);
        return;
    }
    for (i = 0; i < AM_V2_N; i++) {
        am_v2_act_t *a = &am_v2.a[i];
        if (a->state == AM_V2S_EMPTY) {
            if (free == AM_V2_N)
                free = i;
        } else if (str_eq(a->pid, (const char *)p + 1) && str_eq(a->aid, (const char *)p + 1 + lp)) {
            break;                                      /* (again: the same handle) */
        }
    }
    if (i == AM_V2_N) {
        if (free == AM_V2_N) {
            am_v2_result(p[0], AM_V2R_BUSY, 0xFF);      /* (every slot taken) */
            return;
        }
        i = free;
        memset(&am_v2.a[i], 0, sizeof am_v2.a[i]);
        str_cpy(am_v2.a[i].pid, (const char *)p + 1, AM_V2_ID);
        str_cpy(am_v2.a[i].aid, (const char *)p + 1 + lp, AM_V2_ID);
        am_v2.a[i].last = AM_V2R_NONE;
    }
    am_v2.a[i].state = AM_V2S_AVAILABLE;
    am_v2_result(p[0], AM_V2R_SUCCESS, i);
}
static void am_v2_unavail(uint32_t i)
{
    if (am_v2.a[i].state != AM_V2S_EMPTY)
        am_v2.a[i].state = AM_V2S_UNAVAIL;
}
static am_v2_act_t *am_v2_at(uint32_t h)                 /* a registered handle, or 0 */
{
    return h < AM_V2_N && am_v2.a[h].state != AM_V2S_EMPTY ? &am_v2.a[h] : 0;
}
/* one V2 report from the helper (AM_VH_V2) */
static void am_v2_in(const uint8_t *m)
{
    uint32_t cmd = m[3], n = m[4], i;
    const uint8_t *p = m + 5;
    am_v2_act_t *a;
    if (m[2] != AM_V2_VER || n > AM_V2_MAX) {
        am_v2.bad++;
        return;
    }
    am_v2.got++;
    if (cmd == AM_V2_CAPS) {
        if (n < 4u) {
            am_v2.bad++;
            return;
        }
        am_v2.on = 1;
        am_v2.hcaps = (uint16_t)(p[2] | p[3] << 8);
        am_v2.want_caps = am_v2.want_disc = 1;          /* (sent by am_v2_poll: ours, then "your actions") */
        return;
    }
    if (!am_v2.on) {                                    /* (nothing before the helper said it speaks V2) */
        am_v2.bad++;
        return;
    }
    switch (cmd) {
    case AM_V2_REGISTER:
        am_v2_register(p, n);
        break;
    case AM_V2_UNREGISTER:
        if (n < 2u) {
            am_v2.bad++;
        } else if (p[1] == 0xFFu) {
            for (i = 0; i < AM_V2_N; i++)
                am_v2_unavail(i);
            am_v2_result(p[0], AM_V2R_SUCCESS, 0xFF);
        } else if ((a = am_v2_at(p[1])) != 0) {
            am_v2_unavail(p[1]);
            am_v2_result(p[0], AM_V2R_SUCCESS, p[1]);
        } else {
            am_v2_result(p[0], AM_V2R_INVALID, p[1]);
        }
        break;
    case AM_V2_RESULT:                                  /* a trigger's result: tseq, code, handle */
        if (n >= 3u && (a = am_v2_at(p[2])) != 0 && a->state == AM_V2S_ACTIVE && a->tseq == p[0]) {
            a->last = p[1] <= AM_V2R_UNSUPPORTED ? p[1] : AM_V2R_FAILED;
            a->state = AM_V2S_AVAILABLE;
            if (a->last != AM_V2R_SUCCESS) {
                am_v2.said = 1;
                am_v2.said_code = a->last;
            }
        } else {
            am_v2.bad++;
        }
        break;
    case AM_V2_FEEDBACK:
        am_v2.fb_new = 1;                               /* (the cards, the LEDs drawn again) */
        if (n < 3u || (a = am_v2_at(p[0])) == 0) {
            am_v2.bad++;
        } else if (p[1] == AM_V2F_VALUE && n >= 4u) {
            a->val = (int16_t)(p[2] | p[3] << 8);
        } else if (p[1] == AM_V2F_LED) {
            a->led = (uint8_t)(p[2] != 0u);
        } else if (p[1] == AM_V2F_TEXT) {
            for (i = 0; i + 2u < n && i < 16u && p[2 + i] >= 0x20u && p[2 + i] <= 0x7Eu; i++)
                a->text[i] = (char)p[2 + i];
            a->text[i] = 0;
        } else {
            am_v2.bad++;
        }
        break;
    case AM_V2_LOOK:
        if (n < 5u || p[0] >= AM_V2_CN) {
            am_v2.bad++;
        } else {
            am_v2_look_t *l = &am_v2.look[p[0]];
            l->rgb[0] = p[1];
            l->rgb[1] = p[2];
            l->rgb[2] = p[3];
            l->on = (uint8_t)(p[4] & 1u);
            for (i = 0; i + 5u < n && i + 1u < AM_V2_CT && p[5 + i] >= 0x20u && p[5 + i] <= 0x7Eu; i++)
                l->text[i] = (char)p[5 + i];
            l->text[i] = 0;
            am_v2.fb_new = 1;
        }
        break;
    case AM_V2_UPDATE:
        if (n < 3u) {
            am_v2.bad++;
        } else if ((a = am_v2_at(p[1])) == 0) {
            am_v2_result(p[0], AM_V2R_INVALID, p[1]);
        } else if (p[2] > 16u || n < 3u + p[2]) {
            am_v2_result(p[0], AM_V2R_INVALID, p[1]);
        } else {
            a->np = p[2];
            memcpy(a->par, p + 3, p[2]);
            am_v2_result(p[0], AM_V2R_SUCCESS, p[1]);
        }
        break;
    default:                                            /* (TRIGGER, DISCOVER: the SMK's to send; unknown) */
        if (n >= 1u)
            am_v2_result(p[0], AM_V2R_UNSUPPORTED, 0xFF);
        else
            am_v2.bad++;
        break;
    }
}
/* the registered action of that identity: its handle (AM_V2_N: none) */
static uint32_t am_v2_find(const char *pid, const char *aid)
{
    uint32_t i;
    for (i = 0; i < AM_V2_N; i++)
        if (am_v2.a[i].state != AM_V2S_EMPTY && str_eq(am_v2.a[i].pid, pid) && str_eq(am_v2.a[i].aid, aid))
            return i;
    return AM_V2_N;
}
/* a control assigned to plugin action h used: ACTION_TRIGGER (1: sent; 0: no V2 helper, not available, ring full) */
static int am_v2_trigger(uint32_t h, uint32_t type, int32_t value, uint32_t kind, uint32_t page, uint32_t idx)
{
    am_v2_act_t *a = am_v2_at(h);
    uint8_t p[8];
    if (!am_v2.on || !a || a->state == AM_V2S_UNAVAIL)
        return 0;
    value = value > 32767 ? 32767 : value < -32768 ? -32768 : value;
    p[0] = am_v2.tseq;
    p[1] = (uint8_t)h;
    p[2] = (uint8_t)type;
    p[3] = (uint8_t)value;
    p[4] = (uint8_t)((uint32_t)value >> 8);
    p[5] = (uint8_t)kind;
    p[6] = (uint8_t)page;
    p[7] = (uint8_t)idx;
    if (!am_v2_send(AM_V2_TRIGGER, p, 8))
        return 0;
    a->tseq = am_v2.tseq++;
    a->state = AM_V2S_ACTIVE;
    a->t_ms = fm1_ms;
    a->trig++;
    return 1;
}
/* a COMPANION pad / knob used, or < > on its page: CONTROL (1: sent; 0: no V2 helper, ring full) */
static int am_v2_control(uint32_t type, int32_t value, uint32_t kind, uint32_t page, uint32_t idx)
{
    uint8_t p[6];
    if (!am_v2.on || !(am_v2.hcaps & AM_V2C_COMP))
        return 0;
    value = value > 32767 ? 32767 : value < -32768 ? -32768 : value;
    p[0] = (uint8_t)type;
    p[1] = (uint8_t)value;
    p[2] = (uint8_t)((uint32_t)value >> 8);
    p[3] = (uint8_t)kind;
    p[4] = (uint8_t)page;
    p[5] = (uint8_t)idx;
    return am_v2_send(AM_V2_CONTROL, p, 6);
}
static void am_v2_poll(void)
{
    uint32_t i;
    if (!am_v2.on)
        return;
    if (am_v2.want_caps && am_v2_caps_send())
        am_v2.want_caps = 0;
    if (!am_v2.want_caps && am_v2.want_disc && am_v2_send(AM_V2_DISCOVER, 0, 0))
        am_v2.want_disc = 0;
    for (i = 0; i < AM_V2_N; i++)
        if (am_v2.a[i].state == AM_V2S_ACTIVE && fm1_ms - am_v2.a[i].t_ms >= AM_V2_TMO_MS) {
            am_v2.a[i].last = AM_V2R_TIMEOUT;
            am_v2.a[i].state = AM_V2S_AVAILABLE;
            am_v2.said = 1;
            am_v2.said_code = AM_V2R_TIMEOUT;
        }
}
static void am_v2_link_lost(void)                       /* the helper gone: no V2, every action UNAVAIL (kept) */
{
    uint32_t i;
    am_v2.on = 0;
    am_v2.hcaps = 0;
    am_v2.want_caps = am_v2.want_disc = 0;
    for (i = 0; i < AM_V2_N; i++)
        am_v2_unavail(i);
    memset(am_v2.look, 0, sizeof am_v2.look);           /* (no Companion: its looks not left on the SMK) */
    am_v2.fb_new = 1;
}
