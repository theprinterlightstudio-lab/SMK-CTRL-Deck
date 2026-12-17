/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the control mapping engine. Each personality has one map: every physical control -> an action
 * (am_core.h AM_A_*). The personality (am_personality.c) turns actions into messages for its adapter.
 * Stage 1: fixed tables. TODO stage 2: 4 knob banks x 8, 4 fader banks x 4 (KNOB BANK / FADER BANK), MIDI learn
 * (a control's CC taken from the next CC received), pad layers, < > program change, stored per bank in the flash. */

typedef struct {
    am_act_t key;               /* every keybed key (num: the MIDI note of key 0, the lowest C) */
    am_act_t enc[8];            /* K1..K8 */
    am_act_t fader[4];
    am_act_t bend, modw;
    am_act_t btn[AM_NBTN];
} am_map_t;

#define A(t, c, n) {(t), (c), (n)}
#define NONE_ A(AM_A_NONE, 0, 0)
#define TODO_ A(AM_A_TODO, 0, 0)

/* DUMB MIDI: keys -> notes with velocity on channel 1 (C3 = 48 at octave 0), K1..K8 -> CC 20..27, faders 1..4 ->
 * CC 52..55 (the defaults: learn and the flash give the CC numbers, am_personality.c / am_store.c), pitch wheel -> bend, mod wheel -> CC 1, OCTAVE- / + the octave. GLOBE: with KNOB BANK the
 * personality switch (am_personality.c), alone nothing yet */
static const am_map_t AM_MAP_DUMB = {
    A(AM_A_NOTE, 0, 48),
    {A(AM_A_CC_ENC, 0, 20), A(AM_A_CC_ENC, 0, 21), A(AM_A_CC_ENC, 0, 22), A(AM_A_CC_ENC, 0, 23),
     A(AM_A_CC_ENC, 0, 24), A(AM_A_CC_ENC, 0, 25), A(AM_A_CC_ENC, 0, 26), A(AM_A_CC_ENC, 0, 27)},
    {A(AM_A_CC_ABS, 0, 52), A(AM_A_CC_ABS, 0, 53), A(AM_A_CC_ABS, 0, 54), A(AM_A_CC_ABS, 0, 55)},
    A(AM_A_BEND, 0, 0), A(AM_A_CC_ABS, 0, 1),
    {/* KNOB BANK, FADER BANK (the pages and banks), < > (program change): am_personality.c */
     NONE_, NONE_, NONE_, NONE_,
     /* OCTAVE-    */ A(AM_A_OCT, 0, 0), /* OCTAVE+ */ A(AM_A_OCT, 0, 1),
     /* ARP        */ TODO_, /* NOTE REPEAT */ TODO_, /* SCALE */ TODO_, /* CHORD */ TODO_,
     /* GLOBE      */ NONE_, /* BT */ TODO_, /* PATCH */ TODO_, /* PARA */ TODO_, /* FX */ TODO_,
     /* SEQ        */ TODO_, /* SEQ PLAY */ TODO_, /* SEQ REC */ NONE_},   /* SEQ REC held: learn (am_personality.c) */
};

/* FM1 REMOTE (stage 3): keys, wheels as Dumb MIDI (the FM-1 plays standard MIDI); K2..K8 -> the FM-1's
 * SELECT ALGORITHM PRESETS KNOB 1..4 detents over PANEL; the printed buttons -> the FM-1's labels (panel.c B_FX ..):
 * FX FX, NOTE REPEAT SCL, SCALE ENV, CHORD LFO, PARA SAVE, BT EDIT, GLOBE GLO, PATCH HOME, ARP, SEQ, SEQ PLAY PLAY,
 * SEQ REC REC, OCTAVE- / + OCT- / OCT+ (and the keybed's octave); < > MIDI Program Change (am_remote_event). KNOB BANK reserved (with GLOBE: the
 * personality switch); FADER BANK: KEYS MIDI / PANEL (the keybed presses the FM-1's keys F3..G5). K1 MASTER
 * (PANEL op 4: the FM-1 side takes it from stage 4); the faders CUTOFF, RESONANCE, DELAY, REVERB of the selected track,
 * as CC 74 71 94 91 (the FM-1's standard map). The pads: the FM-1's 16 white keys
 * (am_personality.c am_remote_pad), lit as the FM-1 lights them */
enum { FB_FX, FB_SCL, FB_ENV, FB_LFO, FB_EDIT, FB_GLO, FB_HOME, FB_SAVE, FB_ARP, FB_SEQ, FB_PLAY, FB_REC,
       FB_OCTDN, FB_OCTUP };
static const am_map_t AM_MAP_REMOTE = {
    A(AM_A_NOTE, 0, 48),
    {A(AM_A_PANEL_VOL, 0, 0), A(AM_A_PANEL_ENC, 0, 0), A(AM_A_PANEL_ENC, 0, 1), A(AM_A_PANEL_ENC, 0, 2),
     A(AM_A_PANEL_ENC, 0, 3), A(AM_A_PANEL_ENC, 0, 4), A(AM_A_PANEL_ENC, 0, 5), A(AM_A_PANEL_ENC, 0, 6)},
    {A(AM_A_CC_ABS, 0, 74), A(AM_A_CC_ABS, 0, 71), A(AM_A_CC_ABS, 0, 94), A(AM_A_CC_ABS, 0, 91)},
    A(AM_A_BEND, 0, 0), A(AM_A_CC_ABS, 0, 1),
    {/* KNOB BANK  */ A(AM_A_RESERVED, 0, 0), /* FADER BANK */ A(AM_A_PANEL_KEYS, 0, 0),
     /* <          */ NONE_, /* > */ NONE_,          /* (Program Change: am_remote_event) */
     /* OCTAVE-    */ A(AM_A_PANEL_BTN, 0, FB_OCTDN), /* OCTAVE+ */ A(AM_A_PANEL_BTN, 0, FB_OCTUP),
     /* ARP        */ A(AM_A_PANEL_BTN, 0, FB_ARP), /* NOTE REPEAT */ A(AM_A_PANEL_BTN, 0, FB_SCL),
     /* SCALE      */ A(AM_A_PANEL_BTN, 0, FB_ENV), /* CHORD */ A(AM_A_PANEL_BTN, 0, FB_LFO),
     /* GLOBE      */ A(AM_A_PANEL_BTN, 0, FB_GLO), /* BT */ A(AM_A_PANEL_BTN, 0, FB_EDIT),
     /* PATCH      */ A(AM_A_PANEL_BTN, 0, FB_HOME), /* PARA */ A(AM_A_PANEL_BTN, 0, FB_SAVE),
     /* FX         */ A(AM_A_PANEL_BTN, 0, FB_FX), /* SEQ */ A(AM_A_PANEL_BTN, 0, FB_SEQ),
     /* SEQ PLAY   */ A(AM_A_PANEL_BTN, 0, FB_PLAY), /* SEQ REC */ A(AM_A_PANEL_BTN, 0, FB_REC)},
};

/* DAW MODE (MCU / HUI, stages 2m / 2n): the keybed and the wheels as MIDI CTRL plays them, on ARBI KEYS; the knobs,
 * faders, pads and the other buttons (OCTAVE- / + too: BANK) speak Mackie Control or HUI on ARBI MACKIE
 * (am_personality.c am_mcu_event, am_proto_mcu.c). GLOBE + KNOB BANK: the next personality */
static const am_map_t AM_MAP_MCU = {
    A(AM_A_NOTE, 0, 48),
    {NONE_, NONE_, NONE_, NONE_, NONE_, NONE_, NONE_, NONE_},
    {NONE_, NONE_, NONE_, NONE_},
    A(AM_A_BEND, 0, 0), A(AM_A_CC_ABS, 0, 1),
    {A(AM_A_RESERVED, 0, 0), NONE_, NONE_, NONE_, NONE_, NONE_, NONE_, NONE_, NONE_, NONE_,
     NONE_, NONE_, NONE_, NONE_, NONE_, NONE_, NONE_, NONE_},
};
#undef A
#undef NONE_
#undef TODO_

static const am_map_t *const AM_MAPS[AM_P_COUNT] = {&AM_MAP_DUMB, &AM_MAP_REMOTE, &AM_MAP_MCU};

/* the action of event e in personality p */
static const am_act_t *am_map_act(uint32_t p, const am_ev_t *e)
{
    static const am_act_t none = {AM_A_NONE, 0, 0};
    const am_map_t *m = AM_MAPS[p < AM_P_COUNT ? p : 0u];
    switch (e->kind) {
    case AM_EV_KEY:   return &m->key;
    case AM_EV_ENC:   return e->id < 8u ? &m->enc[e->id] : &none;
    case AM_EV_FADER: return e->id < 4u ? &m->fader[e->id] : &none;
    case AM_EV_BEND:  return &m->bend;
    case AM_EV_MODW:  return &m->modw;
    case AM_EV_BTN:   return e->id < AM_NBTN ? &m->btn[e->id] : &none;
    default:          return &none;                     /* AM_EV_PAD: TODO stage 2 */
    }
}
