# SMK FL Studio: the SMK-37's FL STUDIO mode (GLOBE + pad 5)

Needs a recent FL Studio (21 or later advised). Until this script answers, the six pages show empty, "Waiting for FL
Studio" on top: KNOB BANK / FADER BANK look through them, the keys play. FL as a plain Mackie Control: GLOBE + pad 3 (MCU).

## Install
1. Copy the folder `SMK_FLStudio` into `Documents\Image-Line\FL Studio\Settings\Hardware\`.
2. In FL Studio: OPTIONS > MIDI Settings.
   - **Output**: the SMK's third port (ARBI MACKIE): switch it on, give it port number 10.
   - **Input**: the same port: switch it on, controller type **SMK FL Studio (user)**, port number 10 too.
   - **Input**: the port the keys use (ARBI MIDI or ARBI KEYS): switch it on, controller type *(generic controller)*.
     Not the third port, and only one of the two if the keys go to both (else each key sounds twice).
3. On the SMK: GLOBE + pad 5. The six pages come up when the script answers.

## Everywhere
| Control | Does |
|---|---|
| KNOB BANK / FADER BANK | the page before / after |
| < > | the channel before / after (PATTERNS: pattern; MIXER, effects: mixer track) |
| PLAY / REC | play or stop / record |
| GLOBE + PLAY / GLOBE + REC | pattern or song / metronome |
| BT | tap tempo (STEPS: 4 channels; PLUGIN: effects) |
| PATCH, PARA, FX, SEQ | the 4 boxes at the foot of the screen, left to right |
| OCT- OCT+ | the keys' octave (STEPS: page; CHANNELS: 16 channels on) |
| Faders | volume of the mixer bank's first 4 tracks |
| ARP, NOTE REPEAT, SCALE, CHORD | the keys, as in MIDI CTRL |

## Pages
- **CHANNELS**: K1-K8 volume; pads: channels, played and selected; PLAY, MUTE, SOLO, SELECT.
- **STEPS**: a pad puts a step on; tapped again off. K1-K8 set the step touched last. Held, or a knob turned, it stays on.
  Pitch, velocity, fine pitch, pan, mod X, mod Y, shift, release. BT: 4 channels, the yellow frame is the one the pads play.
- **DRUMS**: FPC's pads: the left 4 x 2 the lower half, the right 4 x 2 the upper. Another plugin: notes from C3.
- **PATTERNS**: pads pick, + a new one. Box CLONE; CLEAR asks, a second press takes the pattern's steps out (piano roll stays).
- **PLUGIN**: K1-K8 the channel's plugin (VST too), GLOBE + < > the next 8. Pads: the scale's notes. BT: the effects of the
  mixer track selected: pads 1-10 the slot, K1-K8 its knobs, NEXT 8.
- **MIXER**: 8 tracks; K1-K8 volume or pan (box 1); lower pads mute, solo or arm. GLOBE + < > 8 tracks on.

## Not yet seen in FL Studio itself
Written from FL's scripting manual and tested with a stand-in (`tools/smk_fl_studio_test`). To look at first:
the colours (red and blue swapped?), which FPC pad is which, the step playing in patterns, SHIFT's range.
