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
    def __init__(self, name, parameters):
        self.name, self.parameters = name, [Param('Device On', 1.0, 0.0, 1.0, True, ('Off', 'On'))] + parameters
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


class SongView(object):
    def __init__(self, track):
        self.selected_track = track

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

    def update_display(self):
        pass

    def refresh_state(self):
        pass


cs_mod.ControlSurface = ControlSurface
sys.modules.update({'Live': live, '_Framework': framework, '_Framework.ControlSurface': cs_mod})
sys.path.insert(0, ROOT)

SYNTH = Device('Operator', [Param('Filter Freq', 0.5, unit='Hz'), Param('Osc-A On', 1.0, 0, 1, True, ('Off', 'On')),
                            Param('Resonance', 0.2), Param('Filter On', 0.0, 0, 1, True, ('Off', 'On')),
                            Param('Mode', 0.0, 0, 3, True, ('A', 'B', 'C', 'D')), Param('Retrig', 1.0, 0, 1, True)])
EQ = Device('EQ Eight', [Param('1 Gain A', 0.0, -15.0, 15.0, unit='dB')])
TRACK = Track('Bass', [SYNTH, EQ])
SONG = Song(TRACK)
TRACK.view.selected_device = SYNTH

from SMK_AbletonPush.smk_ableton_push import SMK_AbletonPush  # noqa: E402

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
check('v3' in s.logs[-1], 'the ready line names v3')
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
print('script: %s' % ('ALL PASS' if not failed else '%d FAILED' % failed))
sys.exit(1 if failed else 0)
