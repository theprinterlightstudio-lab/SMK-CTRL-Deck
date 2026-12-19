/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the USB HID mouse (Mouse Mode). Included by the generated USB file (build/arbi-midi/gen/am_usb.c, made by
 * tools/build_arbi_midi.py from firmware/src/usb.c; firmware/src/usb.c itself is not changed) and by the host test.
 *
 * The device stays what it was, with one interface added at the end:
 *   IF 0  audio control         (as before)
 *   IF 1  MIDI streaming        EP1 OUT / EP1 IN bulk (as before: notes, PANEL, UBOOT SysEx, M-UPGRADE)
 *   IF 2  HID mouse (new)       EP2 IN interrupt, 8 bytes, every 1 ms (full speed); boot interface, mouse protocol
 *   IF 3  HID vendor (new)      EP3 IN + EP3 OUT interrupt, 64 bytes, 1 ms; usage page 0xFF00: the link to the PC
 *                               helper (tools/arbi-mouse-helper: pointer position, snap back, pads.ini). HID, not
 *                               MIDI: Windows lets several programs open a HID device, the DAW keeps the MIDI port.
 * The device descriptor, strings, VID / PID and the MIDI interface's numbers and endpoints are unchanged.
 *
 * The reports (report IDs; in boot protocol only the mouse's 3 bytes, no ID, and no volume keys):
 *   ID 1, the mouse (6 bytes): buttons (bit 0 left, 1 right, 2 middle), X -127..127 (right +), Y (down +),
 *         wheel (up +), AC Pan (right +), the horizontal wheel
 *   ID 2, consumer keys (2 bytes): bit 0 Volume Up, bit 1 Volume Down (fader 4 without the PC helper)
 *   ID 3, (stage 2p) a keyboard (8 bytes): the modifiers (bit 0 L CTRL, 1 L SHIFT, 2 L ALT, 3 L GUI ..), 6 key codes
 *         (no reserved byte: the endpoint's 8 bytes hold it with the ID); the PATCH pages' shortcuts and key strings
 *   ID 4, (stage 2p) an absolute pointer (6 bytes): buttons, X 0..32767, Y 0..32767 (the primary screen): a PATCH
 *         pad's mouse point
 * The main loop queues reports (am_hid_push, am_hid_push_cc), usb_poll (TIMER5 ISR) sends one per free EP2 slot. */
#pragma once
#include <stdint.h>

#define AM_HID_EP 2u
#define AM_HID_REP 8u                                   /* a ring entry: the report ID, then up to 7 bytes */
#define AM_HID_MOUSE_N 6u                               /* ID 1's report: the ID + 5 bytes */

static const uint8_t AM_HID_REPORT[] = {
    0x05, 0x01,                                         /* usage page: generic desktop */
    0x09, 0x02,                                         /* usage: mouse */
    0xA1, 0x01,                                         /* collection: application */
    0x85, 0x01,                                         /*   report ID 1 */
    0x09, 0x01,                                         /*   usage: pointer */
    0xA1, 0x00,                                         /*   collection: physical */
    0x05, 0x09,                                         /*     usage page: buttons */
    0x19, 0x01, 0x29, 0x03,                             /*     buttons 1..3 */
    0x15, 0x00, 0x25, 0x01,                             /*     0..1 */
    0x95, 0x03, 0x75, 0x01, 0x81, 0x02,                 /*     3 x 1 bit: input (data, variable, absolute) */
    0x95, 0x01, 0x75, 0x05, 0x81, 0x03,                 /*     5 bits padding: input (constant) */
    0x05, 0x01,                                         /*     usage page: generic desktop */
    0x09, 0x30, 0x09, 0x31, 0x09, 0x38,                 /*     X, Y, wheel */
    0x15, 0x81, 0x25, 0x7F,                             /*     -127..127 */
    0x75, 0x08, 0x95, 0x03, 0x81, 0x06,                 /*     3 x 8 bits: input (data, variable, relative) */
    0x05, 0x0C,                                         /*     usage page: consumer */
    0x0A, 0x38, 0x02,                                   /*     usage: AC Pan */
    0x95, 0x01, 0x81, 0x06,                             /*     1 x 8 bits: input (data, variable, relative) */
    0xC0,                                               /*   end collection */
    0xC0,                                               /* end collection */
    0x05, 0x0C,                                         /* usage page: consumer */
    0x09, 0x01,                                         /* usage: consumer control */
    0xA1, 0x01,                                         /* collection: application */
    0x85, 0x02,                                         /*   report ID 2 */
    0x15, 0x00, 0x25, 0x01,                             /*   0..1 */
    0x09, 0xE9, 0x09, 0xEA,                             /*   Volume Up, Volume Down */
    0x75, 0x01, 0x95, 0x02, 0x81, 0x02,                 /*   2 x 1 bit: input (data, variable, absolute) */
    0x95, 0x06, 0x81, 0x03,                             /*   6 bits padding */
    0xC0,                                               /* end collection */
    0x05, 0x01,                                         /* (stage 2p) usage page: generic desktop */
    0x09, 0x06,                                         /* usage: keyboard */
    0xA1, 0x01,                                         /* collection: application */
    0x85, 0x03,                                         /*   report ID 3 */
    0x05, 0x07,                                         /*   usage page: keyboard */
    0x19, 0xE0, 0x29, 0xE7,                             /*   the 8 modifiers */
    0x15, 0x00, 0x25, 0x01,                             /*   0..1 */
    0x75, 0x01, 0x95, 0x08, 0x81, 0x02,                 /*   8 x 1 bit: input (data, variable, absolute) */
    0x19, 0x00, 0x29, 0xE7,                             /*   key codes 0..231 */
    0x15, 0x00, 0x26, 0xE7, 0x00,                       /*   0..231 */
    0x75, 0x08, 0x95, 0x06, 0x81, 0x00,                 /*   6 x 8 bits: input (data, array) */
    0xC0,                                               /* end collection */
    0x05, 0x01,                                         /* (stage 2p) usage page: generic desktop */
    0x09, 0x02,                                         /* usage: mouse */
    0xA1, 0x01,                                         /* collection: application */
    0x85, 0x04,                                         /*   report ID 4 */
    0x09, 0x01,                                         /*   usage: pointer */
    0xA1, 0x00,                                         /*   collection: physical */
    0x05, 0x09,                                         /*     usage page: buttons */
    0x19, 0x01, 0x29, 0x03,                             /*     buttons 1..3 */
    0x15, 0x00, 0x25, 0x01,                             /*     0..1 */
    0x95, 0x03, 0x75, 0x01, 0x81, 0x02,                 /*     3 x 1 bit */
    0x95, 0x01, 0x75, 0x05, 0x81, 0x03,                 /*     5 bits padding */
    0x05, 0x01,                                         /*     usage page: generic desktop */
    0x09, 0x30, 0x09, 0x31,                             /*     X, Y */
    0x15, 0x00, 0x26, 0xFF, 0x7F,                       /*     0..32767 */
    0x75, 0x10, 0x95, 0x02, 0x81, 0x02,                 /*     2 x 16 bits: input (data, variable, absolute) */
    0xC0,                                               /*   end collection */
    0xC0,                                               /* end collection */
};
#define AM_HID_RLEN 183u
typedef char am_hid_rlen_ok[sizeof AM_HID_REPORT == AM_HID_RLEN ? 1 : -1];

/* the HID class descriptor (in the configuration, and for GET_DESCRIPTOR 0x21) */
#define AM_HID_CLASS 9, 0x21, 0x11, 0x01, 0, 1, 0x22, AM_HID_RLEN & 0xFF, AM_HID_RLEN >> 8
static const uint8_t AM_HID_CLASS_DESC[9] = {AM_HID_CLASS};
/* the interface (number n): interface, HID, EP2 IN interrupt (8 bytes, 1 ms) */
#define AM_HID_IF(n)                                                                                 \
    9, 4, (n), 0, 1, 3, 1, 2, 0,                           /* HID, boot interface, mouse */             \
    AM_HID_CLASS,                                                                                    \
    7, 5, 0x80 | AM_HID_EP, 3, 8, 0, 1,
#define AM_HID_LEN 25u

/* the main loop -> TIMER5 ring of reports */
#define AM_HQ 64u
static uint8_t am_hq[AM_HQ][AM_HID_REP];
static volatile uint32_t am_hq_w, am_hq_r;
static uint8_t am_hid_proto = 1;                        /* SET_PROTOCOL: 0 boot (3 bytes), 1 report */
static uint8_t am_hid_idle;
static uint32_t am_hid_sent;                            /* reports sent (diagnostics) */

static int am_hid_room(void) { return am_hq_w - am_hq_r < AM_HQ; }
static int am_hid_push(uint32_t btn, int32_t x, int32_t y, int32_t wheel, int32_t pan)   /* 0: the ring is full */
{
    uint8_t *q;
    if (!am_hid_room())
        return 0;
    q = am_hq[am_hq_w % AM_HQ];
    q[0] = 1;                                           /* report ID 1: the mouse */
    q[1] = (uint8_t)(btn & 7u);
    q[2] = (uint8_t)(int8_t)x;
    q[3] = (uint8_t)(int8_t)y;
    q[4] = (uint8_t)(int8_t)wheel;
    q[5] = (uint8_t)(int8_t)pan;
    __asm__ volatile("" ::: "memory");                  /* (the slot written before the index) */
    am_hq_w++;
    return 1;
}
/* report ID 2: the consumer keys held (bit 0 Volume Up, bit 1 Volume Down; 0 = let go); 0: the ring is full */
static int am_hid_push_cc(uint32_t keys)
{
    uint8_t *q;
    if (!am_hid_room())
        return 0;
    q = am_hq[am_hq_w % AM_HQ];
    q[0] = 2;
    q[1] = (uint8_t)(keys & 3u);
    q[2] = q[3] = q[4] = q[5] = q[6] = q[7] = 0;
    __asm__ volatile("" ::: "memory");
    am_hq_w++;
    return 1;
}
/* (stage 2p) report ID 3: the modifiers and up to 6 keys held (k: 0-terminated or 6); 0: the ring is full */
static int am_hid_push_kb(uint32_t mods, const uint8_t *k)
{
    uint8_t *q;
    uint32_t i;
    if (!am_hid_room())
        return 0;
    q = am_hq[am_hq_w % AM_HQ];
    q[0] = 3;
    q[1] = (uint8_t)mods;
    for (i = 0; i < 6u; i++)
        q[2 + i] = k ? k[i] : 0u;
    __asm__ volatile("" ::: "memory");
    am_hq_w++;
    return 1;
}
/* (stage 2p) report ID 4: the pointer at x, y (0..32767 across the primary screen), the buttons held */
static int am_hid_push_abs(uint32_t btn, uint32_t x, uint32_t y)
{
    uint8_t *q;
    if (!am_hid_room())
        return 0;
    q = am_hq[am_hq_w % AM_HQ];
    q[0] = 4;
    q[1] = (uint8_t)(btn & 7u);
    q[2] = (uint8_t)(x & 0xFFu);
    q[3] = (uint8_t)((x >> 8) & 0x7Fu);
    q[4] = (uint8_t)(y & 0xFFu);
    q[5] = (uint8_t)((y >> 8) & 0x7Fu);
    q[6] = q[7] = 0;
    __asm__ volatile("" ::: "memory");
    am_hq_w++;
    return 1;
}
static uint32_t am_hid_len(uint32_t id) { return id == 2u ? 2u : id == 3u ? 8u : AM_HID_MOUSE_N; }   /* (4: 6, as 1) */

/* the SETUP requests the HID interface needs (expanded inside usb.c's ep0 SETUP switch: s, wvalue, wlength, ack,
 * stall, e0_send are usb.c's) */
#define AM_HID_SETUP_CASES(ifn)                                                                      \
    case 0x8106:                                        /* GET_DESCRIPTOR, interface: HID / report */ \
        if (s[4] == (ifn) && (wvalue >> 8) == 0x22u) {                                               \
            e0_send(AM_HID_REPORT, AM_HID_RLEN, wlength);                                            \
            return;                                                                                  \
        }                                                                                            \
        if (s[4] == (ifn) && (wvalue >> 8) == 0x21u) {                                               \
            e0_send(AM_HID_CLASS_DESC, 9, wlength);                                                  \
            return;                                                                                  \
        }                                                                                            \
        if (s[4] == (ifn) + 1 && (wvalue >> 8) == 0x22u) {   /* IF 3: the vendor link */               \
            e0_send(AM_VH_REPORT, AM_VH_RLEN, wlength);                                              \
            return;                                                                                  \
        }                                                                                            \
        if (s[4] == (ifn) + 1 && (wvalue >> 8) == 0x21u) {                                           \
            e0_send(AM_VH_CLASS_DESC, 9, wlength);                                                   \
            return;                                                                                  \
        }                                                                                            \
        goto stall;                                                                                  \
    case 0x210A:                                        /* SET_IDLE: (reports only on change anyway) */ \
        am_hid_idle = s[3];                                                                          \
        goto ack;                                                                                    \
    case 0x210B:                                        /* SET_PROTOCOL: 0 boot, 1 report */         \
        if (s[4] == (ifn))                                                                           \
            am_hid_proto = (uint8_t)(wvalue & 1u);                                                   \
        goto ack;                                                                                    \
    case 0xA102:                                        /* GET_IDLE */                               \
        e0_send(&am_hid_idle, 1, wlength);                                                           \
        return;                                                                                      \
    case 0xA103:                                        /* GET_PROTOCOL */                           \
        e0_send(&am_hid_proto, 1, wlength);                                                          \
        return;                                                                                      \
    case 0xA101: {                                      /* GET_REPORT: nothing moving, no key; IF 3: 0s */ \
        static const uint8_t z[AM_VH_N] = {0};                                                       \
        static const uint8_t zm[AM_HID_MOUSE_N] = {1}, zc[2] = {2}, zk[8] = {3}, za[6] = {4};       \
        if (s[4] == (ifn) + 1)                                                                       \
            e0_send(z, AM_VH_N, wlength);                                                            \
        else if ((wvalue & 0xFFu) == 2u)                                                             \
            e0_send(zc, 2, wlength);                                                                 \
        else if ((wvalue & 0xFFu) == 3u)                                                             \
            e0_send(zk, 8, wlength);                                                                 \
        else if ((wvalue & 0xFFu) == 4u)                                                             \
            e0_send(za, 6, wlength);                                                                 \
        else                                                                                         \
            e0_send(zm, AM_HID_MOUSE_N, wlength);                                                    \
        return;                                                                                      \
    }

static void am_pp_vh_in(const uint8_t *m);              /* (stage 2p: am_patch.c, after am_mouse.c) */
static void am_pp_link_up(void);
static void am_hid_ep_config(void);                     /* (am_hid.c, after usb.c) */
static void am_hid_tx(uint32_t ir);                     /* (usb_poll: its INTRRX1 read, ir) */
static void am_hid_reset(void);

/* ---- IF 3: the vendor HID link to the PC helper (ARBI Mouse Helper) ----
 * One 64-byte report each way, no report ID. Byte 0 the command, 1 a sequence number, 2.. the arguments.
 * SMK -> PC (IN):  AM_VH_SNAP_BEGIN axis      take the pointer position (and the clipboard "X,Y"), LEFT down, ack
 *                  AM_VH_MOVE dx16 dy16       move the pointer (relative, SendInput)
 *                  AM_VH_SNAP_END             LEFT up, the pointer back to the position taken
 *                  AM_VH_PAD_GO pad action    the pointer to the pad's position, then its action
 *                  AM_VH_PAD_SAVE pad action  the pointer position saved for the pad (pads.ini)
 *                  AM_VH_PAD_ACTION pad action   the pad's action changed
 *                  AM_VH_PAD_CLEAR pad        the pad's position removed
 *                  AM_VH_HELLO                (the link came up) send the map
 *                  AM_VH_VOL_SET which pct    the default output (which 0) / input (1) device level, 0..100 %
 *                  AM_VH_VOL_GET which        its level, please (sent back as AM_VH_VOL)
 *                  AM_VH_FX_SAVE slot beh     an FX page knob slot (page * 8 + knob): the pointer position saved
 *                                             (beh: AM_FB_* | AM_PA_WIN for WINDOW; fxpages.ini)
 *                  AM_VH_FX_BEGIN slot beh    an FX knob turned: the pointer remembered, to the slot's point, LEFT
 *                                             down for a drag; AM_VH_FX_RESULT back (ok: the moves may go)
 *                  AM_VH_WHEEL v16 h16        (in an FX knob) the wheel (+ up) / the horizontal wheel (+ right), notches
 *                                             (AM_VH_MOVE in an FX drag; AM_VH_SNAP_END: LEFT up, the pointer back)
 *                  AM_VH_FX_BEH slot beh      a slot's behaviour changed;  AM_VH_FX_CLEAR slot: its position removed
 * PC -> SMK (OUT): AM_VH_PING version         every second: the helper is there
 *                  AM_VH_MAP on16 act[16]     the pads with a position, their actions (pads.ini)
 *                  AM_VH_SNAP_ACK             the position is taken, LEFT is down
 *                  AM_VH_PAD_RESULT pad cmd ok why   a pad request done (ok 0: why 1 no position, 2 window not found,
 *                                             3 outside the window, 4 resave the pad (a mode change not convertible))
 *                  AM_VH_FX_MAP set[16] win[16]   per FX page the slots with a position / in WINDOW mode
 *                  AM_VH_FX_RESULT slot cmd ok why   an FX request done (why as AM_VH_PAD_RESULT)
 *                  AM_VH_RESET what           "Reset all saved coordinates" (bit 0 the pads: none set, actions HOVER
 *                                             in NEW PAD MODE; bit 1 the FX pages: no slots, behaviours DRAG SNAP UP DN)
 *                  AM_VH_TITLES kind first n t[n][16]   titles (kind 0 FX slots, 1 pads, 2 FX pages; bit 7: exactly these,
 *                                             an empty one clears; else a merge: empty ones left as they are); n 1..3
 * SMK -> PC (IN):  AM_VH_TITLES_UP kind first n t[n][16]   after the link comes up: the titles the SMK keeps (the
 *                                             helper takes those it has none for: a reinstalled helper gets them back)
 *                  AM_VH_VOL which pct        a device level (255: no such device); on connect, after each
 *                                             VOL_SET / VOL_GET, and when it changed outside (the fader picks up again)
 *                  AM_VH_SELECT_UP kind index   a control used on the SMK (kind 0 an FX slot, 1 a pad, 2 an FX page):
 *                                             the helper's editor selects it
 *                  AM_VH_FX_BEHS_UP beh[32]   after the link comes up: every FX slot's behaviour (2 bits each)
 * PC -> SMK (OUT): AM_VH_FX_BEHS beh[32]      the helper's editor: every FX slot's behaviour (kept as the SMK's own)
 *                  AM_VH_PAD_ACTS act[16]     the helper's editor: every pad's action byte
 *                  AM_VH_SELECT kind index    the control selected in the helper's editor (255: none, 254: the editor
 *                                             closed; SELECT_UP only while it is open): the SMK
 *                                             frames it (an FX slot: its page shown); kind 3 a MIDI CTRL knob
 *                                             (bank * 8 + knob), 4 a fader (bank * 4 + fader): its bank and page shown
 *                  AM_VH_CTRL_GET what        the helper's editor speaks CTRL: bit 0 every knob and fader, bit 1 the
 *                                             global settings, please (CTRL_UP / GLOBAL_UP); then changes made on the
 *                                             SMK go up as they happen (until the link drops)
 *                  AM_VH_CTRL n e[n][17]      MIDI CTRL controls set (n 1..3): e = g (0..31 knob bank * 8 + knob,
 *                                             32..47 fader 32 + bank * 4 + fader), then 16 bytes: CC, mode (AM_KM_*),
 *                                             format (AM_RF_*), step (1 FIXED), CW CC, CW VAL, CCW CC, CCW VAL, title
 *                                             (8: A-Z 0-9 space, 0-padded); a fader: CC, 0 x 7, title. One not valid
 *                                             (or too wide for the card) is left as it was; each goes back as CTRL_UP
 *                  AM_VH_GLOBAL c r s y p f   the global settings: Mouse Mode curve (AM_MC_*), release (10 ms, 10..50),
 *                                             scroll speed, Y inverted, NEW PAD MODE, NEW FX MODE (0 / AM_PA_WIN)
 * SMK -> PC (IN):  AM_VH_CTRL_UP n e[n][17]   controls as the SMK has them (as AM_VH_CTRL)
 *                  AM_VH_GLOBAL_UP c r s y p f   the global settings as the SMK has them
 * Stage 2k, the keybed (MIDI CTRL; CTRL_GET bit 2 asks for it, then changes go up as they happen):
 * PC -> SMK (OUT): AM_VH_KEYBED 0 root scale mode ch trans+24 vc[2][6]   the settings (am_store.c am_kb_t: root 0..11,
 *                                             AM_SC_*, AM_KBM_*, 0..15, -24..24; a curve: preset AM_VC_*, FIXED,
 *                                             CUSTOM's 4 points 1..127); all or nothing
 *                  AM_VH_KEYBED p first n o[n][3]   (p 1 keys 0..18, 2 keys 19..36) per key AM_KO_*, note / CC, CC
 *                                             value (0 velocity, 1 127); one not valid: left as it was
 * SMK -> PC (IN):  AM_VH_KEYBED_UP ..         the same, as the SMK has it (after each KEYBED, at CTRL_GET, on change)
 * v13, both ways: part 0's byte 18 = 0x80 | KEYS CH FROM (AM_KCHM_*), part 3's byte 16 = 0x80 | the arp's swing
 *                                             (0..AM_SWING_MAX); 0 from an older helper: left as it was
 * v13, the GLOBAL tabs MODES / ZONES / CALIBRATE (CTRL_GET bit 3 asks; then changes go up as they happen):
 * PC -> SMK (OUT): AM_VH_MODES 1 omni split spoint swing kchm wcal wdead omask[2] zlo[16] ztop[16] zsc[2]
 *                                             (am_store.c AM_OM_*, AM_SPL_*, key 0..36, 0..25, AM_KCHM_*; wcal: bits
 *                                             kept, the others cleared: AUTOMATIC (measuring is the SMK's); the dead
 *                                             band 0..40; the pads' channels on; a channel's window 1 + zlo .. 127 -
 *                                             ztop, RESCALE bits); all or nothing
 * SMK -> PC (IN):  AM_VH_MODES_UP ..          the same, + blo bmid bhi mrest mmax (16-bit LE, the wheels as measured)
 * AM_VH_PP_PADS / PADS_UP first 16, n 1: a PATCH page's sustain pedal slot (an older helper: refused / ignored)
 *                  AM_VH_KEYS_UP mask[5] vin vout src hits   the keys sounding (bit each, 37), the last velocity in /
 *                                             through its curve, 0 a key / 1 a pad, a count (the editor's live view)
 * Stage 2l, DAW feedback: AM_VH_GLOBAL / GLOBAL_UP gain [8] the FEEDBACK mode (AM_FBM_*; an older helper's 0: ON);
 * SMK -> PC (IN):  AM_VH_VALUES_UP k[32] f[16]   the knobs' values (bank * 8 + knob), the faders' last value
 *                                             (bank * 4 + fader, 0xFF none): as played and as the DAW set them
 * Stage 2q, ports and channels: AM_VH_CTRL / CTRL_UP's step byte carries the channel in bits 4..7 (a fader's: its
 *                                             byte 3); AM_VH_GLOBAL / GLOBAL_UP gain [7] 1, [8..14] each source's port
 *                                             (AM_SRC_*: AM_PT_*), [15..18] the bend's, mod wheel's, pedal's, pads'
 *                                             channel (0..15); an older helper's [7] 0: they are left as they were
 * Stage 2p, the PATCH pages (am_patch.c; a pad 12 B, a knob 7 B, a step 3 B as kept there):
 * PC -> SMK (OUT): AM_VH_PP_GET what           bit 0 every page and sequence, bit 1 the slot titles; the info always
 *                  AM_VH_PP_PADS page first n p[n][12]   pads first.. (n 1..4); all valid or none kept
 *                  AM_VH_PP_KNOBS page k[8][7]           a page's knobs
 *                  AM_VH_PP_SEQ seq s[16][3]             a sequence (a key string, a multi-action)
 *                  AM_VH_PP_STITLES first16 n t[n][8]    slot titles (page * 24 + slot: pads 0..15, knobs 16..23)
 * SMK -> PC (IN):  AM_VH_PP_PADS_UP / KNOBS_UP / SEQ_UP / STITLES_UP   the same, as the SMK keeps it (after each set,
 *                                             at PP_GET); AM_VH_PP_INFO_UP page titles_ok crc32 on_patch version (at
 *                                             link-up, after titles): the helper sends its titles again when the CRC
 *                                             differs; AM_VH_PP_RUN page pad app: open the app (pad 255: a step's app)
 *                  AM_VH_SELECT_UP kind 5 page * 16 + pad, 6 page * 8 + knob, 7 the page: used on the SMK
 *                  AM_VH_SELECT_UP 8 page sub   the page the SMK shows (MIDI CTRL; am_personality.c AM_PG_*: 0 KNOBS,
 *                                             1 FADERS, 2 GLOBAL, 3 a control's CONFIG, 4 MOUSE, 5 its PADS, 6 FX,
 *                                             7 KEYS, 8 PATCH; sub: the knob / fader bank, the FX page, the PATCH
 *                                             page, else 0): when it changes and when the editor opens; the editor
 *                                             shows the same tab
 *                  AM_VH_PP_SPOT_UP spot run: a sequence's SPOT: where is that window spot now? (run | 0x80: a drag
 *                                             knob's, run & 7 the knob)
 *                  AM_VH_PP_KSAVE_UP page knob: SEQ REC held + a drag knob: the pointer saved as its spot
 * PC -> SMK (OUT): AM_VH_PP_SPOT_AT run ok x y (16-bit LE, 0..32767 on the main screen; ok 0: window not found)
 * A pad's action byte: AM_PA_* in bits 0..1, bit 7 its mode (AM_PA_WIN: WINDOW, else ABSOLUTE).
 * PC -> SMK (OUT): AM_VH_PP_ACT slot plugin_id NUL action_id NUL   a plugin action slot (0..15; plugin_id empty:
 *                                             cleared): what a PATCH pad / knob of type ACTION (its a) triggers;
 *                                             kept with the titles; its CRC in AM_VH_PP_INFO_UP [8..11]
 * V2 (am_v2.c), both ways:  AM_VH_V2 version command length payload[59]   the plugin action transport
 *                                             (architecture.md 8): only after the helper's CAPABILITY_SYNC. */
enum {
    AM_VH_SNAP_BEGIN = 0x10, AM_VH_MOVE = 0x11, AM_VH_SNAP_END = 0x12, AM_VH_WHEEL = 0x13,
    AM_VH_FX_SAVE = 0x24, AM_VH_FX_BEGIN = 0x25, AM_VH_FX_BEH = 0x26, AM_VH_FX_CLEAR = 0x27,
    AM_VH_PAD_GO = 0x20, AM_VH_PAD_SAVE = 0x21, AM_VH_PAD_ACTION = 0x22, AM_VH_PAD_CLEAR = 0x23,
    AM_VH_HELLO = 0x30, AM_VH_TITLES_UP = 0x31, AM_VH_SELECT_UP = 0x32, AM_VH_FX_BEHS_UP = 0x33,
    AM_VH_CTRL_UP = 0x34, AM_VH_GLOBAL_UP = 0x35, AM_VH_KEYBED_UP = 0x36, AM_VH_KEYS_UP = 0x37,
    AM_VH_VALUES_UP = 0x38,
    AM_VH_PP_PADS_UP = 0x39, AM_VH_PP_KNOBS_UP = 0x3A, AM_VH_PP_SEQ_UP = 0x3B, AM_VH_PP_INFO_UP = 0x3C,
    AM_VH_PP_RUN = 0x3D, AM_VH_PP_STITLES_UP = 0x3E, AM_VH_PP_SPOT_UP = 0x3F, AM_VH_PP_KSAVE_UP = 0x43,
    AM_VH_VOL_SET = 0x40, AM_VH_VOL_GET = 0x42,
    AM_VH_MAP = 0x80, AM_VH_PING = 0x81, AM_VH_VOL = 0x82, AM_VH_FX_MAP = 0x83, AM_VH_RESET = 0x84, AM_VH_TITLES = 0x85,
    AM_VH_FX_BEHS = 0x86, AM_VH_PAD_ACTS = 0x87, AM_VH_SELECT = 0x88, AM_VH_CTRL = 0x89, AM_VH_GLOBAL = 0x8A,
    AM_VH_CTRL_GET = 0x8B, AM_VH_KEYBED = 0x8C,
    AM_VH_PP_PADS = 0x8D, AM_VH_PP_KNOBS = 0x8E, AM_VH_PP_SEQ = 0x8F, AM_VH_PP_GET = 0x93, AM_VH_PP_STITLES = 0x94,
    AM_VH_PP_SPOT_AT = 0x95, AM_VH_PP_ACT = 0x96, AM_VH_MODES = 0x97, AM_VH_MODES_UP = 0x44,
    AM_VH_SCREEN = 0x98, AM_VH_SCREEN_UP = 0x45,       /* the Deck's SMK SCREEN window (am_screen.c) */
    /* (faders) a set's faders and bend: set, 4 x 7, 4 x 6 titles, the bend 7 (both ways); a helper fader moved: page,
     * fader, value; the page shown (0xFF none): its helper faders' levels wanted; the bend (DRAG): page, s16; a helper
     * fader's level: page, fader, value (0xFF none) */
    AM_VH_PP_FADERS = 0x99, AM_VH_PP_FADERS_UP = 0x46, AM_VH_PP_FMOVE_UP = 0x47, AM_VH_PP_FGET_UP = 0x48,
    AM_VH_PP_BEND_UP = 0x49, AM_VH_PP_FVAL = 0x9A,
    AM_VH_SNAP_ACK = 0x90, AM_VH_PAD_RESULT = 0x91, AM_VH_FX_RESULT = 0x92,
    AM_VH_V2 = 0x50,                                    /* both ways: a V2 message inside (am_v2.c: its own header) */
};
#define AM_VH_EP 3u
#define AM_VH_N 64u                                     /* the report size */
static const uint8_t AM_VH_REPORT[] = {
    0x06, 0x00, 0xFF,                                   /* usage page: vendor 0xFF00 */
    0x09, 0x01,                                         /* usage 1 */
    0xA1, 0x01,                                         /* collection: application */
    0x09, 0x02,                                         /*   usage 2 */
    0x15, 0x00, 0x26, 0xFF, 0x00,                       /*   0..255 */
    0x75, 0x08, 0x95, 0x40,                             /*   64 x 8 bits */
    0x81, 0x02,                                         /*   input (data, variable, absolute) */
    0x09, 0x03,                                         /*   usage 3 */
    0x91, 0x02,                                         /*   output (data, variable, absolute) */
    0xC0,                                               /* end collection */
};
#define AM_VH_RLEN 25u
typedef char am_vh_rlen_ok[sizeof AM_VH_REPORT == AM_VH_RLEN ? 1 : -1];
#define AM_VH_CLASS 9, 0x21, 0x11, 0x01, 0, 1, 0x22, AM_VH_RLEN & 0xFF, AM_VH_RLEN >> 8
static const uint8_t AM_VH_CLASS_DESC[9] = {AM_VH_CLASS};
#define AM_VH_IF(n)                                                                                  \
    9, 4, (n), 0, 2, 3, 0, 0, 0,                           /* HID, no boot interface */                 \
    AM_VH_CLASS,                                                                                     \
    7, 5, 0x80 | AM_VH_EP, 3, AM_VH_N, 0, 1,               /* EP3 IN interrupt, 64 bytes, 1 ms */       \
    7, 5, AM_VH_EP, 3, AM_VH_N, 0, 1,                      /* EP3 OUT interrupt */
#define AM_VH_LEN 32u
/* the interfaces ARBI MIDI adds after the audio + MIDI ones, as usb.c's configuration takes them */
#define AM_HID_IFS(n) AM_HID_IF(n) AM_VH_IF((n) + 1)
#define AM_HID_IFS_LEN (AM_HID_LEN + AM_VH_LEN)
#define AM_HID_NIF 2
#define AM_HID_EP_LAST AM_VH_EP

/* the rings: main loop -> TIMER5 (IN reports), TIMER5 -> main loop (OUT reports) */
#define AM_VQ 16u
#define AM_VR 8u
static uint8_t am_vq[AM_VQ][AM_VH_N];
static volatile uint32_t am_vq_w, am_vq_r;
static uint8_t am_vr[AM_VR][AM_VH_N];
static volatile uint32_t am_vr_w, am_vr_r;
static uint8_t am_vh_seq;
static uint32_t am_vh_sent, am_vh_got;

static int am_vh_room(void) { return am_vq_w - am_vq_r < AM_VQ; }
/* queue one report to the helper: cmd and up to 20 argument bytes; 0 = the ring is full */
static int am_vh_send(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint8_t *q;
    uint32_t i;
    if (!am_vh_room())
        return 0;
    q = am_vq[am_vq_w % AM_VQ];
    for (i = 0; i < AM_VH_N; i++)
        q[i] = 0;
    q[0] = (uint8_t)cmd;
    q[1] = am_vh_seq++;
    for (i = 0; i < n && i < AM_VH_N - 2u; i++)
        q[2 + i] = a[i];
    __asm__ volatile("" ::: "memory");
    am_vq_w++;
    return 1;
}
/* the next report from the helper (copied to m); 0 = none */
static int am_vh_recv(uint8_t *m)
{
    uint32_t i;
    if (am_vr_r == am_vr_w)
        return 0;
    __asm__ volatile("" ::: "memory");
    for (i = 0; i < AM_VH_N; i++)
        m[i] = am_vr[am_vr_r % AM_VR][i];
    __asm__ volatile("" ::: "memory");
    am_vr_r++;
    return 1;
}
