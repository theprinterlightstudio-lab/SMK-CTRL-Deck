"""SMK_AbletonPush without Live: a fake Live object model, the SMK's CCs in, what the script sends out checked.
Run: python tools/smk_ableton_push_test/test_script.py (from ARBI-MIDI-CTRL)."""
import os
import sys
import time
import types

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


# ---- a fake Live

class Param(object):
    def __init__(self, name, value=0.0, lo=0.0, hi=1.0, quantized=False, items=(), unit=''):
        self.name = self.original_name = name
        self.value, self.min, self.max = value, lo, hi
        self.is_quantized, self.value_items, self.is_enabled, self.unit = quantized, list(items), True, unit

    def str_for_value(self, v):
        if self.value_items:
            return self.value_items[int(round(v))]
        return '%.1f %s' % (v, self.unit) if self.unit else '%.2f' % v

    def __str__(self):
        return self.str_for_value(self.value)


class Device(object):
    def __init__(self, name, parameters, kind=None):
        self.name, self.parameters = name, [Param('Device On', 1.0, 0.0, 1.0, True, ('Off', 'On'))] + parameters
        self.class_name, self.class_display_name = kind or name.replace(' ', ''), name
        self.can_have_chains, self.chains = False, []


class Mixer(object):
    def __init__(self):
        self.volume = Param('Volume', 0.85, unit='dB')
        self.panning = Param('Pan', 0.0, -1.0, 1.0)
        self.sends = []


class TrackView(object):
    selected_device = None


class Track(object):
    def __init__(self, name, devices):
        self.name, self.devices, self.mixer_device, self.view = name, devices, Mixer(), TrackView()
        self.clip_slots, self.mute, self.solo, self.arm, self.can_be_armed = [], False, False, False, True
        self.has_audio_output, self.output_meter_left = True, 0.0
        self.output_meter_right = self.output_meter_level = 0.0
        self.meter_listeners = {}

    def _listen(meter):
        def add(self, f):
            self.meter_listeners.setdefault(meter, []).append(f)

        def remove(self, f):
            self.meter_listeners[meter].remove(f)

        def has(self, f):
            return f in self.meter_listeners.get(meter, [])
        return add, remove, has
    add_output_meter_left_listener, remove_output_meter_left_listener, output_meter_left_has_listener = _listen('output_meter_left')
    add_output_meter_right_listener, remove_output_meter_right_listener, output_meter_right_has_listener = _listen('output_meter_right')
    add_output_meter_level_listener, remove_output_meter_level_listener, output_meter_level_has_listener = _listen('output_meter_level')

    def fire(self, meter='output_meter_left'):
        for f in list(self.meter_listeners.get(meter, [])):
            f()


class SongView(object):
    def __init__(self, track):
        self.selected_track = track
        self.selected_parameter = None

    def select_device(self, device):
        self.selected_track.view.selected_device = device


class Song(object):
    def __init__(self, track):
        self.visible_tracks, self.return_tracks, self.master_track = [track], [], Track('Master', [])
        self.scenes, self.view, self.tempo, self.is_playing, self.record_mode = [], SongView(track), 120.0, False, False
        self.appointed_device = None
        self.session_record = self.arrangement_overdub = self.loop = self.metronome = False
        self.can_undo = self.can_capture_midi = True
        self.current_song_time, self.signature_numerator, self.signature_denominator = 0.0, 4, 4
        self.calls = []
        self.view.selected_scene = types.SimpleNamespace(fire=lambda: self.calls.append('scene'))
        self.view.highlighted_clip_slot = types.SimpleNamespace(fire=lambda: self.calls.append('clip'))

    def start_playing(self):
        self.is_playing = True

    def stop_playing(self):
        self.is_playing = False

    def tap_tempo(self):
        self.calls.append('tap')

    def undo(self):
        self.calls.append('undo')

    def capture_midi(self):
        self.calls.append('capture')


class AppView(object):
    def __init__(self):
        self.browse_mode, self.shown, self.focused = False, [], None

    def toggle_browse(self):
        self.browse_mode = not self.browse_mode

    def show_view(self, name):
        self.shown.append(name)

    def focus_view(self, name):
        self.focused = name


APP = types.SimpleNamespace(view=AppView())
live = types.ModuleType('Live')
live.Application = types.SimpleNamespace(get_application=lambda: APP)
live.MidiMap = types.SimpleNamespace(forward_midi_cc=lambda *a: None)
framework = types.ModuleType('_Framework')
cs_mod = types.ModuleType('_Framework.ControlSurface')


class ControlSurface(object):
    def __init__(self, c_instance):
        self._c_instance = c_instance
        self.out, self.logs = [], []

    def log_message(self, text):
        self.logs.append(text)

    def song(self):
        return SONG

    def _send_midi(self, message):
        self.out.append(tuple(message))

    def disconnect(self):
        pass

    def update_display(self):
        pass

    def refresh_state(self):
        pass


cs_mod.ControlSurface = ControlSurface
generic = types.ModuleType('_Generic')                  # Live's banks, a device's worth (Compressor's)
devices_mod = types.ModuleType('_Generic.Devices')
devices_mod.DEVICE_DICT = {'Compressor2': (('Threshold', 'Ratio', 'Attack', 'Release', 'Knee', 'Model', 'Dry/Wet',
                                            'Output Gain'), ('Makeup', '', 'Lookahead', '', '', '', '', ''))}
devices_mod.DEVICE_BOB_DICT = {'Compressor2': (('Threshold', 'Ratio', 'Output Gain', 'Attack', 'Release', 'Dry/Wet',
                                                '', ''),)}
devices_mod.BANK_NAME_DICT = {'Compressor2': ('Compression', 'Sidechain')}
sys.modules.update({'Live': live, '_Framework': framework, '_Framework.ControlSurface': cs_mod, '_Generic': generic,
                    '_Generic.Devices': devices_mod})
sys.path.insert(0, ROOT)

SYNTH = Device('Operator', [Param('Filter Freq', 0.5, unit='Hz'), Param('Osc-A On', 1.0, 0, 1, True, ('Off', 'On')),
                            Param('Resonance', 0.2), Param('Filter On', 0.0, 0, 1, True, ('Off', 'On')),
                            Param('Mode', 0.0, 0, 3, True, ('A', 'B', 'C', 'D')), Param('Retrig', 1.0, 0, 1, True)])
EQ = Device('EQ Eight', [Param('1 Gain A', 0.0, -15.0, 15.0, unit='dB')])
TRACK = Track('Bass', [SYNTH, EQ])
SONG = Song(TRACK)
TRACK.view.selected_device = SYNTH

import tempfile  # noqa: E402

import SMK_AbletonPush.smk_ableton_push as script  # noqa: E402
from SMK_AbletonPush.smk_ableton_push import SMK_AbletonPush  # noqa: E402

LEARN_DIR = tempfile.mkdtemp()
script.LEARN_FILE = os.path.join(LEARN_DIR, 'ableton_learn.json')

failed = 0


def check(ok, what):
    global failed
    if not ok:
        failed += 1
        print('FAIL', what)


def texts(out):
    """The texts in what was sent: {slot: text}."""
    found, slot, chars = {}, None, []
    for status, cc, value in out:
        if cc == 34:
            slot, chars = value, []
        elif cc == 35:
            chars.append(chr(value))
        elif cc == 36:
            found[slot] = ''.join(chars)
    return found


class C(object):
    def set_session_highlight(self, *a):
        pass

    def handle(self):
        return 0


s = SMK_AbletonPush(C())
check('v9' in s.logs[-1], 'the ready line names v9')
s.out = []
s.receive_midi((0xB8, 110, 127))                         # HELLO: everything
t = texts(s.out)
check(t.get(0) == 'Operator', 'the device name: %r' % t.get(0))
check(t.get(1) == 'Filter Freq' and t.get(2) == 'Osc-A On', 'the parameter names: %r %r' % (t.get(1), t.get(2)))
check(t.get(12) == '0.5 Hz' and t.get(13) == 'On', 'the values as Live shows them: %r %r' % (t.get(12), t.get(13)))
check(t.get(9) == 'Osc-A On' and t.get(10) == 'Filter On' and t.get(11) == 'Retrig', 'the 3 toggles (Mode has 4)')
check((0xB8, 29, 3) in s.out and (0xB8, 26, 127) in s.out and (0xB8, 27, 0) in s.out, 'the toggles count, states')
check((0xB8, 56, 127) in s.out, 'Device On: on')

s.out = []                                               # pad 1: Device On off; again on
s.receive_midi((0xB8, 56, 127)); s.receive_midi((0xB8, 56, 0))
check(SYNTH.parameters[0].value == 0.0 and (0xB8, 56, 0) in s.out, 'pad 1: the device off, its LED told')
s.receive_midi((0xB8, 56, 127))
check(SYNTH.parameters[0].value == 1.0, 'pad 1 again: on')
s.receive_midi((0xB8, 27, 127)); s.receive_midi((0xB8, 27, 0))   # pad 5: Filter On
check(SYNTH.parameters[4].value == 1.0, 'pad 5: the second toggle on')

s.out = []                                               # pad 10: device 2 selected, appointed, shown, focused
s.receive_midi((0xB8, 58, 2)); s.receive_midi((0xB8, 58, 0))
check(TRACK.view.selected_device is EQ and SONG.appointed_device is EQ, 'pad 10: EQ Eight selected and appointed')
check('Detail/DeviceChain' in APP.view.shown and APP.view.focused == 'Detail/DeviceChain', 'shown and focused')
t = texts(s.out)
check(t.get(0) == 'EQ Eight' and t.get(1) == '1 Gain A' and t.get(2) == '' and t.get(9) == '', 'EQ Eight: %r' % t)
check((0xB8, 29, 0) in s.out, 'EQ Eight: no toggles')

s.out = []                                               # a value moved: its text alone, at most 25 batches a second
EQ.parameters[1].value = -6.0
s.update_display()
check(not texts(s.out), 'within 40 ms of the last batch: held back')
time.sleep(0.05)
s.update_display()
t = texts(s.out)
check(list(t) == [12] and t[12] == '-6.0 dB', 'only the changed value: %r' % t)
s.out = []
time.sleep(0.05)
s.update_display()
check(not texts(s.out), 'nothing changed: nothing sent')

s.receive_midi((0xB8, 57, 127))                          # pad 2: hot swap on, off
check(APP.view.browse_mode, 'hot swap on')
s.receive_midi((0xB8, 57, 1))
check(not APP.view.browse_mode, 'hot swap off')
check(not [l for l in s.logs if 'Error' in l or 'has no' in l], 'no failure logged: %r' % s.logs)
# the pedal (PEDAL SETUP): CC 37 = action + 1 tapped, + 33 held down, + 65 let go; the states back on CC 38
def pedal(action, mom=False):
    if mom:
        s.receive_midi((0xB8, 37, 33 + action)); s.receive_midi((0xB8, 37, 65 + action))
    else:
        s.receive_midi((0xB8, 37, 1 + action)); s.receive_midi((0xB8, 37, 0))


s.out = []
pedal(0)
check(SONG.is_playing, 'PLAY/STOP tapped: playing')
check((0xB8, 38, 1) in s.out, 'the state: playing (bit 0)')
pedal(0)
check(not SONG.is_playing, 'PLAY/STOP again: stopped')
s.receive_midi((0xB8, 37, 33))
check(SONG.is_playing, 'PLAY/STOP held: playing')
s.receive_midi((0xB8, 37, 65))
check(not SONG.is_playing, '.. let go: stopped')
for index, attr in ((1, 'record_mode'), (2, 'session_record'), (3, 'arrangement_overdub'), (5, 'loop'),
                    (6, 'metronome')):
    pedal(index)
    check(getattr(SONG, attr), '%s tapped: on' % attr)
    pedal(index)
    check(not getattr(SONG, attr), '%s tapped again: off' % attr)
    s.receive_midi((0xB8, 37, 33 + index))
    check(getattr(SONG, attr), '%s held: on' % attr)
    s.receive_midi((0xB8, 37, 65 + index))
    check(not getattr(SONG, attr), '%s let go: off' % attr)
SONG.is_playing = True
pedal(4)
check(not SONG.is_playing, 'STOP: stopped')
SONG.calls = []
for index in (7, 8, 9, 10, 11):
    pedal(index)
    pedal(index, True)                                   # (MOMENTARY: fired on the press alone)
check(SONG.calls == ['tap', 'tap', 'undo', 'undo', 'capture', 'capture', 'scene', 'scene', 'clip', 'clip'],
      'TAP TEMPO, UNDO, CAPTURE, SCENE, CLIP: %r' % SONG.calls)
SONG.loop = SONG.metronome = SONG.record_mode = True
s.out = []
s.update_display()
check((0xB8, 38, 2 + 16 + 32) in s.out, 'the state: record, loop, metronome')
s.receive_midi((0xB8, 37, 13)); s.receive_midi((0xB8, 37, 45))  # (OFF / unknown: nothing, no failure)
check(not [l for l in s.logs if 'Error' in l], 'no failure logged: %r' % s.logs)
# Live's own banks ("Best of" first, as Push), racks / plug-ins in order; LEARN over them, kept per device type
COMP = Device('Compressor', [Param(n) for n in ('Threshold', 'Ratio', 'Attack', 'Release', 'Knee', 'Model', 'Dry/Wet',
                                               'Output Gain', 'Makeup', 'Lookahead', 'Env Mode')], 'Compressor2')
PLUG = Device('Serum', [Param('P%d' % i) for i in range(1, 12)], 'PluginDevice')
TRACK.devices = [SYNTH, EQ, COMP, PLUG]
TRACK.view.selected_device = COMP


def state(surface=None):
    surface = surface or s
    surface.out = []
    surface.receive_midi((0xB8, 110, 127))
    return texts(surface.out), surface.out


t, out = state()
check(t.get(21) == 'Best of' and [t.get(k) for k in range(1, 9)] ==
      ['Threshold', 'Ratio', 'Output Gain', 'Attack', 'Release', 'Dry/Wet', '', ''] and (0xB8, 90, 6) in out,
      'Compressor: Best of first: %r' % t)
s.receive_midi((0xB8, 65, 127)); s.receive_midi((0xB8, 65, 0))
t, out = state()
check(t.get(21) == 'Compression' and t.get(1) == 'Threshold' and t.get(8) == 'Output Gain' and (0xB8, 103, 2) in out,
      'OCT+: half B, bank 2: %r' % t)
s.receive_midi((0xB8, 65, 127)); s.receive_midi((0xB8, 65, 0))
t, out = state()
check(t.get(21) == 'Compression' and (0xB8, 103, 2) in out, 'OCT+ again: still B')
s.receive_midi((0xB8, 65, 1)); s.receive_midi((0xB8, 65, 0))
t, out = state()
check(t.get(21) == 'Best of' and (0xB8, 103, 1) in out, 'OCT-: half A, bank 1: %r' % t)
s.receive_midi((0xB8, 58, 3)); s.receive_midi((0xB8, 58, 0))   # its pad again: the next pair, its A (bank 3)
t, out = state()
check(t.get(21) == 'Sidechain' and t.get(1) == 'Makeup' and t.get(2) == '' and t.get(3) == 'Lookahead' and
      (0xB8, 90, 3) in out and (0xB8, 103, 3) in out, 'the next pair: bank 3, its gap: %r' % t)
s.receive_midi((0xB8, 65, 127))                          # B past the last bank: empty ("--" on the SMK)
t, out = state()
check(t.get(1) == '' and t.get(8) == '' and t.get(21) == '' and (0xB8, 90, 0) in out and (0xB8, 103, 4) in out,
      'B past the last: empty: %r' % t)
s.receive_midi((0xB8, 58, 3)); s.receive_midi((0xB8, 58, 0))   # the next pair after the last: the first
t, out = state()
check(t.get(21) == 'Best of' and (0xB8, 103, 1) in out, 'after the last pair: the first: %r' % t)
s.receive_midi((0xB8, 11, 100))                          # (the gap's knob: nothing, no failure)
TRACK.view.selected_device = PLUG
t, out = state()
check(t.get(21) == 'PARAMS 1-8' and t.get(1) == 'P1' and t.get(8) == 'P8', 'a plug-in: its order: %r' % t)
s.receive_midi((0xB8, 65, 127))
t, out = state()
check(t.get(21) == 'PARAMS 9-11' and t.get(1) == 'P9' and t.get(3) == 'P11' and t.get(4) == '', 'its B: %r' % t)
s.receive_midi((0xB8, 65, 1))

TRACK.view.selected_device = COMP                        # LEARN
t, out = state()
s.out = []
s.receive_midi((0xB8, 39, 127))
check(texts(s.out).get(20) == '', 'LEARN: nothing clicked yet')
SONG.view.selected_parameter = SYNTH.parameters[1]
s.out = []
s.update_display()
check(texts(s.out).get(20) == '!', "LEARN: another device's control")
s.receive_midi((0xB8, 39, 1))
check(not os.path.exists(script.LEARN_FILE), '.. not taken')
SONG.view.selected_parameter = COMP.parameters[10]       # Lookahead on K1
s.out = []
s.update_display()
check(texts(s.out).get(20) == 'Lookahead', 'LEARN: the control clicked')
s.receive_midi((0xB8, 39, 1))
t, out = state()
check(t.get(1) == 'Lookahead' and t.get(2) == 'Ratio' and (0xB8, 18, 1) in out, 'K1 learned: %r' % t)
s.receive_midi((0xB8, 10, 127))
check(COMP.parameters[10].value == 1.0, 'K1 turns Lookahead')
SONG.view.selected_parameter = COMP.parameters[9]        # Makeup (not on / off) on pad 5
s.receive_midi((0xB8, 39, 10))
s.receive_midi((0xB8, 39, 0))
t, out = state()
check(t.get(10) == 'Makeup' and t.get(9) == '' and (0xB8, 29, 2) in out and (0xB8, 19, 4) in out,
      'pad 5 learned: %r' % t)
s.out = []
s.receive_midi((0xB8, 27, 127)); s.receive_midi((0xB8, 27, 0))
check(COMP.parameters[9].value == 1.0, 'pad 5: Makeup to its top')
check((0xB8, 27, 127) in s.out, "pad 5's LED: on")
s.receive_midi((0xB8, 27, 127)); s.receive_midi((0xB8, 27, 0))
check(COMP.parameters[9].value == 0.0, 'pad 5 again: its bottom')

s2 = SMK_AbletonPush(C())                                # kept: a new script (Live started again) has them
t, out = state(s2)
check(t.get(1) == 'Lookahead' and t.get(10) == 'Makeup', 'kept over a reload: %r' % t)
COMP2 = Device('Glue', [Param(n) for n in ('Threshold', 'Ratio', 'Attack', 'Release', 'Knee', 'Model', 'Dry/Wet',
                                           'Output Gain', 'Makeup', 'Lookahead')], 'Compressor2')
TRACK.devices.append(COMP2)
TRACK.view.selected_device = COMP2
t, out = state(s2)
check(t.get(1) == 'Lookahead', 'the same type: the same layout')
TRACK.view.selected_device = PLUG
t, out = state(s2)
check(t.get(1) == 'P1' and (0xB8, 18, 0) in out and (0xB8, 19, 0) in out, 'another type: its own')
TRACK.view.selected_device = COMP
state(s2)
s2.receive_midi((0xB8, 39, 127))
s2.receive_midi((0xB8, 39, 33))                          # K1 back to Live's
t, out = state(s2)
check(t.get(1) == 'Threshold' and t.get(10) == 'Makeup' and (0xB8, 18, 0) in out, 'K1 cleared: %r' % t)
s2.receive_midi((0xB8, 39, 64))                          # all back
s2.receive_midi((0xB8, 39, 0))
t, out = state(s2)
check(t.get(10) == 'Filter On' or t.get(10) == '', 'pads cleared: %r' % t.get(10))
import json  # noqa: E402
check(json.load(open(script.LEARN_FILE)) == {}, 'the file: empty again')
check(any(name.startswith('ableton_learn.20') for name in os.listdir(LEARN_DIR)), "the day's copy kept")
check(not [l for l in s.logs + s2.logs if 'Error' in l], 'no failure logged: %r' % (s.logs + s2.logs))

# the AI KNOB (CC 9, 64 + the turn): the control clicked last in Live, any; its name and value back (texts 22, 23)
SONG.view.selected_parameter = None
s.out = []
s.receive_midi((0xB8, 9, 70))                            # (nothing clicked: nothing, no failure)
check(texts(s.out).get(22, '') == '', 'AI KNOB: no control')
VOLUME = TRACK.mixer_device.volume
VOLUME.value = 0.5
SONG.view.selected_parameter = VOLUME                    # the track's volume: not a device's, turned all the same
s.out = []
s.receive_midi((0xB8, 9, 64 + 10))
t = texts(s.out)
check(abs(VOLUME.value - (0.5 + 10 / 127.0)) < 1e-9, 'AI KNOB: +10 steps: %r' % VOLUME.value)
check(t.get(22) == 'Volume' and t.get(23) == VOLUME.str_for_value(VOLUME.value), 'AI KNOB: its name, value: %r' % t)
s.receive_midi((0xB8, 9, 64 - 63)); s.receive_midi((0xB8, 9, 64 - 63))
check(VOLUME.value == 0.0, 'AI KNOB: stops at the bottom')
MODE = SYNTH.parameters[5]                               # a choice: one item a turn
MODE.value = 1.0
SONG.view.selected_parameter = MODE
s.receive_midi((0xB8, 9, 64 + 5))
check(MODE.value == 2.0, 'AI KNOB: a choice, one item: %r' % MODE.value)
s.receive_midi((0xB8, 9, 64 + 1)); s.receive_midi((0xB8, 9, 64 + 1))
check(MODE.value == 3.0, 'AI KNOB: a choice stops at its last')
check(not [l for l in s.logs if 'Error' in l], 'no failure logged (AI KNOB): %r' % s.logs)
SONG.view.selected_parameter = None

# the meters, fast: Live's meter listeners on the box's tracks; changes alone, 40 / s at most per track
s.update_display()
track = s._meter_tracks[0] if s._meter_tracks else None
check(track is not None and track.output_meter_left_has_listener(s._meter_bound[0][2]), 'meters: listened to')


class Clock(object):
    t = 1000.0

    def time(self):
        return self.t


clock, real_time = Clock(), script.time
script.time = clock
s.out = []
for ms in range(1000):                                   # Live: the level moving each ms for 1 s
    clock.t = 1000.0 + ms / 1000.0
    track.output_meter_left = (ms % 50) / 50.0
    track.fire()
sent = [m for m in s.out if m[1] == 76 and m[0] == 0xB8]
check(36 <= len(sent) <= 41, 'meters: %d / s sent from the listener (40 at most)' % len(sent))
s.out = []
clock.t += 1.0
track.output_meter_left, track.output_meter_right = 0.5, 0.25   # left and right apart: channels 9 and 10
track.fire()
check((0xB8, 76, 64) in s.out and (0xB9, 76, 32) in s.out, 'meters: left ch 9, right ch 10: %r' % s.out)
s.out = []
clock.t += 1.0
track.output_meter_left = track.output_meter_right = 0.0
track.fire()
check([m for m in s.out if m[1] == 76] == [(0xB8, 76, 0), (0xB9, 76, 0)], 'meters: silence at once: %r' % s.out)
s.out = []
track.fire()
clock.t += 1.0
track.fire()
check(not [m for m in s.out if m[1] == 76], 'meters: unchanged: nothing sent')
# STRIP's meter (v8): the selected track's levels on CC 108, left channel 9, right channel 10; it follows the selection
sel = SONG.view.selected_track
check(len(s._meter_tracks) == 5 and s._meter_tracks[4] is sel, 'STRIP meter: the selected track listened to')
s.out = []
clock.t += 1.0
sel.output_meter_left, sel.output_meter_right = 1.0, 0.5
sel.fire()
check((0xB8, 108, 127) in s.out and (0xB9, 108, 64) in s.out, 'STRIP meter: CC 108 left / right: %r' % s.out)
other = SONG.master_track                               # (the master selected: its meter too)
SONG.view.selected_track = other
s.update_display()
check(s._meter_tracks[4] is other and not sel.output_meter_right_has_listener(
      [f for t, m, f in s._meter_bound if t is other][0]), 'STRIP meter: follows the selected track')
s.out = []
clock.t += 1.0
other.output_meter_left, other.output_meter_right = 0.25, 0.25
other.fire()
other.fire('output_meter_right')
check((0xB8, 108, 32) in s.out and (0xB9, 108, 32) in s.out, 'STRIP meter: the new track sent: %r' % s.out)
SONG.view.selected_track = sel
s.update_display()
# MCU LIVE meters (v9): the SMK in MCU / HUI mode asks (SysEx, each second) for its Mackie bank's levels: the bank's 8
# tracks on channels 11 / 12 CC 0-7 while asked for; its selected track told again when the asking starts
s.out = []
clock.t += 10.0
s.receive_midi(script.MCU_ASK + (0, 0xF7))
check(len(s._meter_tracks) == 13 and s._meter_tracks[5] is sel and s._meter_tracks[6] is None,
      'MCU meters: the bank tracks listened to: %r' % s._meter_tracks)
check((0xB8, 102, 0) in s.out, 'MCU meters: the selected track told again: %r' % s.out)
check((0xBA, 1, 0) in s.out and (0xBB, 7, 0) in s.out, 'MCU meters: no track there: silent: %r' % s.out)
s.out = []
clock.t += 1.0
sel.output_meter_left, sel.output_meter_right = 0.75, 0.25
sel.fire()
check((0xBA, 0, 95) in s.out and (0xBB, 0, 32) in s.out, 'MCU meters: strip 1 left / right: %r' % s.out)
s.out = []
clock.t += 1.0
s.receive_midi(script.MCU_ASK + (1, 0xF7))                 # (the bank moved: the first track is 2nd: none here)
check(s._meter_tracks[5] is None, 'MCU meters: the bank follows the ask')
clock.t += 4.0                                           # (not asked for 3 s: none)
s.update_display()
check(len(s._meter_tracks) == 5, 'MCU meters: not asked: stopped')
s.out = []
sel.output_meter_left = 0.1
sel.fire()
check(not [m for m in s.out if m[0] in (0xBA, 0xBB)], 'MCU meters: nothing sent when not asked')
script.time = real_time
bound = list(s._meter_bound)
s.disconnect()
check(not any(t.output_meter_left_has_listener(f) or t.output_meter_right_has_listener(f) for t, m, f in bound),
      'meters: no listener left after disconnect')
check(not [l for l in s.logs if 'Error' in l], 'no failure logged (meters): %r' % s.logs)

print('script: %s' % ('ALL PASS' if not failed else '%d FAILED' % failed))
sys.exit(1 if failed else 0)
