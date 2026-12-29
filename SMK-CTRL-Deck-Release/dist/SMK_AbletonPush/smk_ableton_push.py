# SMK-37 Ableton Push control surface: a 4 scene x 4 track box, its mixer, the device, the transport.
# The pads play two of the box's scenes at a time, the active rows: pads 8 / 16 and knob 5 move them, and at the
# box's edge the box.
# Live: Settings > Link, Tempo & MIDI > Control Surface SMK_AbletonPush, Input and Output: ARBI MIDI (Port 2).
#
# Everything is a CC on channel 9 (0xB8). The same numbers are in firmware/arbi_midi/am_ableton.c (AM_AC_*).

from __future__ import absolute_import, print_function, unicode_literals

import datetime
import json
import math
import os
import re
import time

import Live
from _Framework.ControlSurface import ControlSurface

try:    # Live's own parameter banks for its devices (the ones Push uses): the names per bank, the "best of" bank
    from _Generic.Devices import BANK_NAME_DICT, DEVICE_BOB_DICT, DEVICE_DICT
except Exception:   # (not there: the devices' own order)
    BANK_NAME_DICT, DEVICE_BOB_DICT, DEVICE_DICT = {}, {}, {}

CHANNEL = 8
STATUS = 0xB0 | CHANNEL
TRACKS = 4
SCENES = 4
PAD_ROWS = 2
NUMBER = re.compile(r'\s*([-+]?\d+(?:\.\d+)?)\s*(.*?)\s*$')    # a value's text: its number, its unit

CC_VOLUME = 1           # 1-4, absolute
CC_PAN = 5              # 5-8, absolute
CC_PARAM = 10           # 10-17, absolute
CC_SELECTED = 20        # 20-25: volume, pan, send A, send B, master, master pan; absolute
CC_ROWS = 30            # 30-33: relative, 64 + steps
CC_TRACK_BOX = 31
CC_TRACK = 32
CC_TEMPO = 33
CC_PAD = 40             # 40-55 from the SMK: pads 1-16, 127 / 0
CC_CLIP = 40            # 40-55 to the SMK: the box's clips' states, row by row
CC_DEVICE_ON = 56       # PARAM pad 1: pressed 127 toggles the selected device's Device On; back: 127 on / 0 off
CC_HOT_SWAP = 57        # PARAM pad 2: 127 Hot-Swap on, 1 off (0: let go); back: 127 on / 0 off
CC_DEVICE_PICK = 58     # PARAM pads 9-16: 1-8 selects device 1-8, appoints it, shows and focuses it (the selected
                        # one again: its next 8 parameters)
CC_TOGGLE = 26          # 26-28 PARAM pads 4-6: pressed 127 toggles the device's on/off parameter 1-3; back 127 / 0
CC_TOGGLE_COUNT = 29    # how many of those the device has, 0-3
CC_TEXT_SLOT = 34       # a text to the SMK: CC 34 = its slot, CC 35 one character each (ASCII 32-126), CC 36 the end
CC_TEXT_CHAR = 35
CC_TEXT_END = 36
CC_SONG = 37            # the pedal (PEDAL SETUP): action + 1 tapped, + 33 held down (MOMENTARY), + 65 let go; 0 nothing
CC_SONG_STATE = 38      # to the SMK: bits playing, record, session record, overdub, loop, metronome
SONG_ACTIONS = ('play_stop', 'record', 'session_record', 'overdub', 'stop', 'loop', 'metronome', 'tap_tempo', 'undo',
                'capture_midi', 'launch_scene', 'launch_clip')   # (12, OFF: the SMK's own CC 64, nothing here)
TEXT_DEVICE = 0         # the slots: the selected device's name; 1-8 the 8 parameters' names; 9-11 the toggles'
TEXT_PARAM_NAME = 1     # names; 12-19 the 8 parameters' values as Live shows them ("-6.0 dB", "440 Hz", "On")
TEXT_TOGGLE_NAME = 9
TEXT_PARAM_VALUE = 12
TEXT_LEARN = 20         # LEARN: the control clicked in Live ('' none, '!' not the selected device's)
TEXT_BANK = 21          # the bank's name (Live's own banks), '' none
TEXT_AI_NAME = 22       # the AI KNOB's control (the one clicked last in Live): its name ('' none), its value
TEXT_AI_VALUE = 23
CC_AI_KNOB = 9          # from the SMK (PARAM pad 3's K8): 64 + the turn; the control clicked last in Live, any (a
                        # device's, the mixer's, a plug-in's), turned: 1/127 of its range a step, a choice one item
TEXT_LEN = (20, 12)     # the device's name and LEARN's, the others: characters at most
CC_LEARN = 39           # from the SMK (PARAM, SEQ REC held): 127 / 0 LEARN on / off; 1-8 knob 1-8, 9-11 pad 4-6 take
                        # the control clicked in Live (+ 32: back to Live's own); 64 the device's all back
CC_LEARNED = 18         # 18 / 19 to the SMK: the learned ones, bits: knobs 1-7; knob 8, pads 4-6
RACKS = ('InstrumentGroupDevice', 'DrumGroupDevice', 'AudioEffectGroupDevice', 'MidiEffectGroupDevice')
LEARN_FILE = os.path.join(os.path.expanduser('~'), 'Documents', 'SMK37_Mouse', 'ableton_learn.json')
TEXT_VALUE_S = 0.04     # the values' texts: a batch (what changed) at most 25 times a second
CC_TRACK_PREV = 60
CC_TRACK_NEXT = 61
CC_DEVICE_PREV = 62
CC_DEVICE_NEXT = 63
BANK_SET = 4            # PARAM's banks A B C D: 4 x 8 = 32 parameters; the device's pad again: the next 4 (E F G H ..)
CC_DEVICE_BANK = 65     # PARAM's OCT- / OCT+: 1 the bank before, 127 the next, inside the 4 shown (one past the device's
                        # last bank: empty, "--", learnable)
CC_BANK_INDEX = 103     # to the SMK: the bank shown, from 1 (1-4: A-D, 5-8: E-H ..)
CC_BANK_MASK = 70       # to the SMK: bits 0-3, which of the 4 banks shown have something in them
CC_CENTRED = 59         # to the SMK: knobs 1-7 (bits) that turn from their middle, as Live draws them (Pitch, Pan);
CC_CENTRED_8 = 109      # knob 8 (bit 0)
CC_TAP_TEMPO = 66
CC_BEAT = 67            # while Live plays: the place in the beat, 0-127
CC_DEVICE_INDEX = 68    # the selected device, from 1 (0: none), and how many
CC_DEVICE_COUNT = 69
CC_REWIND = 71
CC_FORWARD = 72
CC_STOP = 73
CC_PLAY = 74
CC_RECORD = 75
CC_DB = 80              # 80-85 (to the SMK): volumes 1-4, selected, master: 0 = -inf, else dB + 110
CC_METER = 76           # 76-79: the box's tracks' left levels (the right: the same CCs on channel 10): sent from
                        # Live's meter listeners as they change, 40 / s at
METER_S = 0.025         # most per track (update_display, 10 / s, sends what a listener skipped)
CC_SMETER = 108         # the selected track's levels, as CC_METER (left channel 9, right channel 10): STRIP's meter
SMETER = 4              # (its place among the meters listened to, after the box's 4)
MCU_ASK = (0xF0, 0x7D, 0x53, 0x4D, 0x4B, 0x01)   # the SMK in MCU / HUI mode asks (each second, SysEx: no track records it):
                        # ... <the Mackie bank's first track> F7: the bank's 8 tracks' levels (visible tracks, then the
MCU_STATUS = 0xBA       # returns: as Live's Mackie script counts them), left channel 11 CC 0-7, right channel 12
MCU_KEY = 1000          # (in _sent: the levels sent to it, + 2 * place + side; a right side of channel 10: CC + 128)
MCU_S = 3.0             # sent while asked for, this long after the last ask
CC_ARM = 86             # 86-89, the box's tracks: pressed 127 / 0; back: on 127, off 0
CC_PARAM_COUNT = 90
CC_TRACK_COUNT = 91
CC_SEND_COUNT = 92
CC_ACTIVE_ROW = 93      # the first active row in the box, 0-2
CC_CONTROL = 94         # 94-101: the states of pads 5-8, 13-16
CC_SELECTED_TRACK = 102
CC_SCENE_OFFSET = 104
CC_TRACK_OFFSET = 105
CC_BPM_HIGH = 106       # BPM * 10, 14 bits
CC_BPM_LOW = 107
CC_ARM_ALL = 111        # from the SMK (pad 15 held): every track armed; all armed already: every one off
CC_MUTE = 112           # 112-115, as CC_ARM
CC_SOLO = 116           # 116-119, as CC_ARM
CC_HELLO = 110          # from the SMK: send everything; to the SMK: the heartbeat

# DRUMS and STEPS: their own CCs, channel 13 (0xBC), both ways; sent only while the SMK shows one of the two pages.
DRUM_CHANNEL = 12       # The same numbers are in firmware/arbi_midi/am_drums.c (AM_DC_*)
DRUM_STATUS = 0xB0 | DRUM_CHANNEL
DRUM_KEY = 2000         # (in _sent and _held_until: DRUM_KEY + the CC)
DC_VIEW = 1             # from the SMK: the page shown: 0 another, 1 DRUMS, 2 STEPS; 3, 4: the same with 32 pads
DC_SELECT = 2           # 1-16: the visible pad selected; DC_MUTE, DC_SOLO: toggled
DC_MUTE = 3
DC_SOLO = 4
DC_SCROLL = 5           # 1 the 16 pads below, 127 above
DC_KNOB = 10            # 10-13, absolute, both ways: DRUMS volume, pan, send A, pitch; to the SMK on STEPS: velocity,
DC_KNOB_HAS = 14        # length, chance, nudge. 14: which exist, 15: which turn from their middle (bits)
DC_KNOB_MID = 15
DC_STEP_DOWN = 20       # 1-16: a step pressed: empty: a note; 21 let go: a note that was there and not edited: removed
DC_STEP_UP = 21
DC_STEP_KNOB = 24       # 24-27: 64 + the turn: the steps held, else the cursor's; no note there: new notes'
DC_STEP_PAGE = 28       # 1 the 16 steps before, 127 after
DC_GRID = 29            # both ways: 64 + the turn; back: its place in GRIDS
DC_PAD_TURN = 30        # 64 + the turn: the pad before / after (no Drum Rack: the note)
DC_CURSOR = 31          # 64 + the turn: STEPS' cursor, over the pages; back: its step on the page, 1-16
DC_TOGGLE = 32          # a note at the cursor / the one there removed
DC_PAD = 40             # 40-55 to the SMK: the visible pads: 1 a sound, 2 muted, 4 solo (bits)
DC_PAD_SEL = 56         # the selected one, 1-16, 0 none visible
DC_BASE = 57            # the first one's note
DC_RACK = 58            # 1: the track has a Drum Rack
DC_STEP = 60            # 60-75: the steps: 0 empty, else the velocity
DC_INSIDE = 76          # how many of the 16 are inside the clip's loop
DC_PLACE_OTHER = 78     # .. on the other page of the pair (32 pads)
DC_PLACE = 79           # where the clip plays on this page: 0-127 (8 a step); DC_AWAY: elsewhere, or it does not play
DC_AWAY = 88
DC_OTHER = 100          # 32 pads: 100-115 the other 16: as DC_PAD (8 the selected one), as DC_STEP
DC_INSIDE_OTHER = 116   # as DC_INSIDE
DC_HALF = 117           # DRUMS: 1: the 16 pads played are the upper half
TEXT_OTHER_NAME = 46    # texts 46-61: the other 16 pads' names
DC_PAGE = 80            # the page of 16 steps, from 1, and how many
DC_PAGES = 81
DC_CLIP = 83            # 0 no clip (a step makes one), 1 a clip, 2 not a MIDI track
TEXT_PAD_NAME = 24      # texts 24-39 the visible pads' names, 40 the selected one's, 41 the rack's, 42-45 the 4 knobs'
TEXT_PAD_SEL = 40       # values
TEXT_RACK = 41
TEXT_KNOB = 42
GRIDS = (('1/4', 1.0), ('1/8', 0.5), ('1/8T', 1.0 / 3), ('1/16', 0.25), ('1/16T', 1.0 / 6), ('1/32', 0.125))
STEPS = 16
FIRST_PAD = 36          # C1: Live's first 16 pads
PITCH_NAMES = ('Transpose', 'Pitch', 'Tune')
NOTE_NAMES = ('C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B')

STATE_OFF = 0
STATE_ARMED = 60        # (the control pad REC: not recording, every track armed)
STATE_READY = 50
STATE_QUEUED = 100
STATE_RECORDING = 110
STATE_ON = 127

HEARTBEAT_S = 1.0
HOLD_S = 0.4            # a control being turned: nothing sent back to it meanwhile
RESEND_PER_TICK = 4     # a few known values again every tick, so a lost message heals


def clamp(value, low, high):
    return max(low, min(high, value))


def param_to_cc(param):
    span = param.max - param.min
    return int(round((param.value - param.min) / span * 127)) if span else 0


def cc_to_param(param, value):
    if param.is_enabled:
        target = param.min + (param.max - param.min) * value / 127.0
        param.value = round(target) if param.is_quantized else target


def pan_to_cc(param):
    return int(round(64 + param.value * (63 if param.value > 0 else 64)))


def cc_to_pan(param, value):
    if param.is_enabled:
        param.value = (value - 64) / (63.0 if value > 64 else 64.0)


def meter_to_cc(track):
    """The track's level meter, left and right, as Live shows them (0..127 each); a track without audio: its MIDI level
    on both."""
    try:
        if track.has_audio_output:
            left, right = track.output_meter_left, track.output_meter_right
        else:
            left = right = track.output_meter_level
    except RuntimeError:
        left = right = 0.0
    return clamp(int(round(left * 127)), 0, 127), clamp(int(round(right * 127)), 0, 127)


def is_centred(param):
    """The control's zero is in its middle (-24..24 st, 50L..50R): Live draws its knob from the top. Some keep 0..1
    inside and only show such a range: their ends' texts tell."""
    if param.is_quantized or not param.max > param.min:
        return False
    if param.min < 0 < param.max:
        return abs(param.min + param.max) < (param.max - param.min) * 0.001
    try:
        low, high = (NUMBER.match(str(param.str_for_value(v))) for v in (param.min, param.max))
        if not low or not high or low.group(2) != high.group(2):
            left, right = (str(param.str_for_value(v)).strip() for v in (param.min, param.max))
            return left[-1:] == 'L' and right[-1:] == 'R' and left[:-1] == right[:-1] != ''
        return float(low.group(1)) == -float(high.group(1)) != 0.0
    except Exception:
        return False


def db_to_cc(param):
    try:
        return clamp(int(round(float(param.str_for_value(param.value).split()[0]))) + 110, 1, 127)
    except (ValueError, OverflowError):  # "-inf dB"
        return 0


class SMK_AbletonPush(ControlSurface):

    def __init__(self, c_instance):
        super(SMK_AbletonPush, self).__init__(c_instance)
        self._scene_offset = 0
        self._active_row = 0
        self._track_offset = 0
        self._device_bank = 0
        self._device = None
        self._sent = {}
        self._texts = {}
        self._text_at = 0.0
        self._text_bank = None
        self._held_until = {}
        self._pads = set()
        self._resend_at = 0
        self._heartbeat_at = 0.0
        self._failure = None
        self._learning = False
        self._bank_cache = None
        self._centred = {}
        self._learn_file = LEARN_FILE
        self._learned = self._load_learned()
        self._ai_at = 0.0
        self._meter_bound = []          # (track, meter, listener): the box's tracks' meters listened to
        self._meter_tracks = []
        self._meter_at = {}
        self._show_box()
        self._mcu_first, self._mcu_at = 0, 0.0
        self._greeted = False
        self._view, self._wide = 0, False   # DRUMS 1 / STEPS 2 (DC_VIEW), 32 pads
        self._free_note = FIRST_PAD     # (no Drum Rack: the note STEPS writes)
        self._grid, self._step_page, self._cursor = 3, 0, 0
        self._held_steps = {}           # step: [there before, edited]
        self._new_note = [100, 1.0, 100]    # what a new note gets: velocity, length in steps, chance %
        self._notes_clip = self._notes_key = None
        self._notes_steps = {}
        self._pitch_cache = None
        self.log_message('SMK_AbletonPush ready (v10: PARAM pads, names, values, PEDAL SETUP, best-of banks, 4 banks A-D, DRUMS, STEPS, LEARN, AI KNOB, fast meters, STRIP meter, MCU LIVE meters): channel 9, use ARBI MIDI (Port 2)')

    # ---- Live's callbacks

    def build_midi_map(self, midi_map_handle):
        super(SMK_AbletonPush, self).build_midi_map(midi_map_handle)
        for cc in range(128):
            Live.MidiMap.forward_midi_cc(self._c_instance.handle(), midi_map_handle, CHANNEL, cc)
            Live.MidiMap.forward_midi_cc(self._c_instance.handle(), midi_map_handle, DRUM_CHANNEL, cc)

    def receive_midi(self, midi_bytes):
        if len(midi_bytes) == len(MCU_ASK) + 2 and tuple(midi_bytes[:len(MCU_ASK)]) == MCU_ASK:
            self._guard(self._on_mcu_ask, midi_bytes[len(MCU_ASK)])
            self._guard(self._send_state)
        elif len(midi_bytes) == 3 and midi_bytes[0] == STATUS:
            self._guard(self._on_cc, midi_bytes[1], midi_bytes[2])
            self._guard(self._send_state)
        elif len(midi_bytes) == 3 and midi_bytes[0] == DRUM_STATUS:
            self._guard(self._on_drum_cc, midi_bytes[1], midi_bytes[2])
            self._guard(self._send_drums)
        else:
            super(SMK_AbletonPush, self).receive_midi(midi_bytes)

    def update_display(self):   # Live calls it about every 100 ms
        super(SMK_AbletonPush, self).update_display()
        self._guard(self._send_beat)
        self._guard(self._send_state)
        self._guard(self._send_drums)
        self._guard(self._send_upkeep)

    def refresh_state(self):
        super(SMK_AbletonPush, self).refresh_state()
        self._bank_cache = None
        self._sent = {}
        self._texts = {}

    def disconnect(self):
        self._unbind_meters()
        self._bind_notes(None)
        self._c_instance.set_session_highlight(-1, -1, -1, -1, False)
        super(SMK_AbletonPush, self).disconnect()

    def _guard(self, function, *args):
        """A failure is logged, once while it repeats, and does not stop the rest."""
        try:
            function(*args)
        except Exception as error:
            text = '%s%r: %s: %s' % (function.__name__, args, type(error).__name__, error)
            if text != self._failure:
                self._failure = text
                self.log_message('SMK_AbletonPush: ' + text)

    # ---- the box, the tracks

    def _all_tracks(self):
        return list(self.song().visible_tracks)

    def _box_tracks(self):
        return self._all_tracks()[self._track_offset:self._track_offset + TRACKS]

    def _selectable_tracks(self):
        song = self.song()
        return self._all_tracks() + list(song.return_tracks) + [song.master_track]

    def _selected_index(self):
        tracks = self._selectable_tracks()
        selected = self.song().view.selected_track
        return tracks.index(selected) if selected in tracks else 0

    def _show_box(self):
        self._c_instance.set_session_highlight(self._track_offset, self._scene_offset, TRACKS, SCENES, False)

    def _move_box(self, tracks):
        self._track_offset = clamp(self._track_offset + tracks, 0, max(0, len(self._all_tracks()) - TRACKS))
        self._show_box()

    def _move_rows(self, steps):
        count = len(self.song().scenes)
        first = clamp(self._scene_offset + self._active_row + steps, 0, max(0, count - PAD_ROWS))
        self._scene_offset = clamp(self._scene_offset, first - (SCENES - PAD_ROWS), first)
        self._scene_offset = clamp(self._scene_offset, 0, max(0, count - SCENES))
        self._active_row = first - self._scene_offset
        self._show_box()

    def _select_track(self, steps):
        tracks = self._selectable_tracks()
        self.song().view.selected_track = tracks[clamp(self._selected_index() + steps, 0, len(tracks) - 1)]

    def _scene(self, row):
        scenes = self.song().scenes
        index = self._scene_offset + row
        return scenes[index] if index < len(scenes) else None

    def _slot(self, row, column):
        tracks = self._box_tracks()
        index = self._scene_offset + row
        if column < len(tracks) and index < len(tracks[column].clip_slots):
            return tracks[column].clip_slots[index]
        return None

    def _devices(self, holder=None):
        """The selected track's devices in order; after a rack those of its chain that is open in Live."""
        found = []
        for device in (holder or self.song().view.selected_track).devices:
            found.append(device)
            if device.can_have_chains:
                chain = device.view.selected_chain or (list(device.chains) or [None])[0]
                if chain is not None:
                    found.extend(self._devices(chain))
        return found

    def _select_device(self, steps):
        devices = self._devices()
        if devices:
            selected = self.song().view.selected_track.view.selected_device
            index = devices.index(selected) + steps if selected in devices else 0
            self.song().view.select_device(devices[clamp(index, 0, len(devices) - 1)])

    def _pick_device(self, index):
        """Device index of the selected track: selected, appointed (the blue hand), shown and focused in Live."""
        devices = self._devices()
        if index >= len(devices):
            return
        device = devices[index]
        if self.song().view.selected_track.view.selected_device == device:
            self._bank()
            self._next_set()
        self.song().view.select_device(device)
        try:
            self.song().appointed_device = device
        except Exception:
            pass
        view = Live.Application.get_application().view
        view.show_view('Detail')
        view.show_view('Detail/DeviceChain')
        view.focus_view('Detail/DeviceChain')
        try:                                            # show the plugin's own UI (expanded, not collapsed)
            device.view.is_collapsed = False
        except Exception:
            pass
        kind = '%s %s' % (getattr(device, 'class_name', ''), getattr(device, 'class_display_name', ''))
        if 'Plugin' in kind:                            # only plug-ins have a native UI window
            try:                                        # open the plugin's native UI window (VST/AU)
                device.is_editor_open = True
            except Exception:
                pass
            try:                                        # fallback for hosts exposing it on the view
                device.view.is_editor_open = True
            except Exception:
                pass
        try:                                            # open the plugin window where Live exposes it
            device.view.show()
        except Exception:
            pass

    def _song_action(self, index, how):
        """The pedal's action: 'tap' toggles / fires it; 'down' / 'up' (MOMENTARY): on while held, where that means
        something (play, the records, overdub, loop, metronome); the others fire on 'down' alone."""
        if index >= len(SONG_ACTIONS):
            return
        song, name = self.song(), SONG_ACTIONS[index]
        switches = {'record': 'record_mode', 'session_record': 'session_record', 'overdub': 'arrangement_overdub',
                    'loop': 'loop', 'metronome': 'metronome'}
        if name in switches:
            if how == 'tap':
                setattr(song, switches[name], not getattr(song, switches[name]))
            else:
                setattr(song, switches[name], how == 'down')
        elif name == 'play_stop':
            if how == 'tap':
                self._play_stop()
            elif how == 'down':
                song.start_playing()
            else:
                song.stop_playing()
        elif how == 'up':
            return
        elif name == 'stop':
            song.stop_playing()
        elif name == 'tap_tempo':
            song.tap_tempo()
        elif name == 'undo':
            if song.can_undo:
                song.undo()
        elif name == 'capture_midi':
            if song.can_capture_midi:
                song.capture_midi()
        elif name == 'launch_scene':
            song.view.selected_scene.fire()
        elif name == 'launch_clip':
            slot = song.view.highlighted_clip_slot
            if slot is not None:
                slot.fire()

    def _step_bank(self, value):
        """PARAM's OCT- (1): the bank before; OCT+ (127): the next, inside the 4 shown."""
        self._bank()
        first = self._device_bank - self._device_bank % BANK_SET
        self._device_bank = clamp(self._device_bank + (-1 if value == 1 else 1), first, first + BANK_SET - 1)

    def _next_set(self):
        """The device's pad again: the next 4 banks, their first (after the last: A)."""
        count = len(self._bank_cache[0]) if self._bank_cache else 1
        first = self._device_bank - self._device_bank % BANK_SET + BANK_SET
        self._device_bank = first if first < count else 0

    def _bank_mask(self, device):
        """Which of the 4 banks shown have something: Live's, or a LEARNed control."""
        if device is None or not self._bank_cache:
            return 0
        banks, learned = self._bank_cache[0], self._learned_for(device).get('banks', {})
        first = self._device_bank - self._device_bank % BANK_SET
        return sum(1 << bit for bit in range(BANK_SET)
                   if learned.get(str(first + bit)) or
                   (first + bit < len(banks) and any(p is not None for p in banks[first + bit])))

    def _is_centred(self, parameter):
        """is_centred, asked of Live once per control of the device."""
        key = parameter.original_name
        if key not in self._centred:
            self._centred[key] = is_centred(parameter)
        return self._centred[key]

    def _ai_knob(self, steps):
        """The AI KNOB: the control clicked last in Live turned (as css_sideshowfx's AI Knob, but by steps: no jump)."""
        parameter = self.song().view.selected_parameter
        if parameter is None or not steps or not parameter.is_enabled:
            return
        if parameter.is_quantized:
            value = parameter.value + (1 if steps > 0 else -1)
        else:
            value = parameter.value + steps * (parameter.max - parameter.min) / 127.0
        parameter.value = clamp(value, parameter.min, parameter.max)
        self._ai_at = 0.0                                   # (its value back at once)

    def _hot_swap(self, on):
        view = Live.Application.get_application().view
        if bool(view.browse_mode) != on:
            view.toggle_browse()

    def _device_on(self):
        """The selected device's Device On: parameter 0 (Live's devices, racks and plug-ins alike), else found by name."""
        device = self.song().view.selected_track.view.selected_device
        if device is None:
            return None
        parameters = list(device.parameters)
        for parameter in parameters[:1] + parameters:
            if parameter.original_name == 'Device On' or parameter.name == 'Device On':
                return parameter
        self.log_message('SMK_AbletonPush: %s has no Device On' % device.name)
        return None

    def _toggles(self):
        """Pads 4-6: the selected device's first 3 on / off parameters (two values, Device On left out); a pad LEARNed:
        its control instead. None: nothing on that pad."""
        device = self.song().view.selected_track.view.selected_device
        if device is None:
            return []
        switch = self._device_on()
        found = []
        for parameter in device.parameters:
            if parameter == switch or not parameter.is_enabled or not parameter.is_quantized:
                continue
            if len(list(parameter.value_items)) == 2 or parameter.max - parameter.min == 1:
                found.append(parameter)
                if len(found) == 3:
                    break
        found += [None] * (3 - len(found))
        learned = self._learned_for(device).get('pads', {})
        for index in range(3):
            parameter = self._find(device, learned.get(str(index)))
            if parameter is not None:
                found[index] = parameter
        while found and found[-1] is None:
            found.pop()
        return found

    @staticmethod
    def _flip(parameter):
        parameter.value = parameter.min if parameter.value > parameter.min else parameter.max

    @staticmethod
    def _banks(device):
        """The device's banks of 8 (None: a gap) and their names: Live's own for its devices ("Best of" first, as Push);
        racks (their macros), plug-ins (Configure's order), Max and the others: their parameters in order, no name."""
        def by_name(name):
            for parameter in device.parameters:
                if name and parameter.original_name == name:
                    return parameter
            return None
        kind = device.class_name
        if kind in DEVICE_DICT and kind not in RACKS:
            banks = [[by_name(name) for name in bank][:8] for bank in DEVICE_DICT[kind]]
            names = list(BANK_NAME_DICT.get(kind, ()))
            names += [''] * (len(banks) - len(names))
            best = DEVICE_BOB_DICT.get(kind)
            best = (best if isinstance(best[0], str) else best[0]) if best else None
            if best and tuple(best) != tuple(DEVICE_DICT[kind][0]):     # (the same as bank 1: not twice)
                banks.insert(0, [by_name(name) for name in best][:8])
                names.insert(0, 'Best of')
            if banks and any(parameter is not None for bank in banks for parameter in bank):
                return banks, names
        parameters = list(device.parameters)[1:]
        banks = [parameters[at:at + 8] for at in range(0, len(parameters), 8)] or [[]]
        word = 'MACROS' if kind in RACKS else 'PARAMS'
        return banks, ['%s %d-%d' % (word, at * 8 + 1, at * 8 + len(bank)) if len(banks) > 1 else ''
                       for at, bank in enumerate(banks)]

    def _bank(self):
        """The selected device, its bank's 8 (None: none), the bank's name."""
        device = self.song().view.selected_track.view.selected_device
        if device != self._device:
            self._device = device
            self._device_bank = 0
            self._bank_cache = None
            self._centred = {}
        if device is None:
            return None, [], ''
        if self._bank_cache is None:                     # (looked up by name once per device, not every tick)
            self._bank_cache = self._banks(device)
        banks, names = self._bank_cache
        if self._device_bank - self._device_bank % BANK_SET >= max(1, len(banks)):   # (past the last bank, in its 4: empty)
            self._device_bank = 0
        if self._device_bank < len(banks):
            parameters, bank_name = list(banks[self._device_bank]) + [None] * 8, names[self._device_bank]
        else:
            parameters, bank_name = [None] * 8, ''
        learned = self._learned_for(device).get('banks', {}).get(str(self._device_bank), {})
        for slot in range(8):
            parameter = self._find(device, learned.get(str(slot)))
            if parameter is not None:
                parameters[slot] = parameter
        parameters = parameters[:8]
        while parameters and parameters[-1] is None:
            parameters.pop()
        return device, parameters, bank_name

    def _device_parameters(self):
        """The selected device's 8 parameters in the bank, learned ones over Live's (None: a gap)."""
        return self._bank()[1]

    # ---- LEARN: a knob / pad 4-6 takes a control of the device, per device type and bank, kept in LEARN_FILE

    @staticmethod
    def _device_key(device):
        """Live's devices: their type ("Operator"); racks, plug-ins, Max: the type and its name ("PluginDevice:Serum")."""
        kind = device.class_name
        if kind in DEVICE_DICT and kind not in RACKS:
            return kind
        name = device.class_display_name if 'Plugin' in kind else device.name
        return '%s:%s' % (kind, name)

    def _learned_for(self, device):
        return self._learned.get(self._device_key(device), {}) if device is not None else {}

    @staticmethod
    def _find(device, saved):
        """A saved control [name, index] back: the parameter at that index with that name, else the first so named."""
        if not saved:
            return None
        name, index = saved[0], saved[1] if len(saved) > 1 else -1
        parameters = list(device.parameters)
        if 0 <= index < len(parameters) and parameters[index].original_name == name:
            return parameters[index]
        for parameter in parameters:
            if parameter.original_name == name:
                return parameter
        return None

    def _load_learned(self):
        try:
            with open(self._learn_file, 'r') as source:
                learned = json.load(source)
            return learned if isinstance(learned, dict) else {}
        except (IOError, OSError, ValueError):
            return {}

    def _save_learned(self):
        """Written whole to a new file, then put in place; the day's first change: the file before kept as
        ableton_learn.YYYY-MM-DD.json."""
        folder = os.path.dirname(self._learn_file)
        if not os.path.isdir(folder):
            os.makedirs(folder)
        day = self._learn_file[:-5] + datetime.date.today().strftime('.%Y-%m-%d.json')
        if os.path.exists(self._learn_file) and not os.path.exists(day):
            with open(self._learn_file, 'rb') as source, open(day, 'wb') as target:
                target.write(source.read())
        temporary = self._learn_file + '.new'
        with open(temporary, 'w') as target:
            json.dump(self._learned, target, indent=1, sort_keys=True)
        os.replace(temporary, self._learn_file)

    def _selected_parameter(self, device):
        """The control clicked in Live, if it is the device's (else False: another's)."""
        parameter = self.song().view.selected_parameter
        if parameter is None:
            return None
        return parameter if device is not None and parameter in list(device.parameters) else False

    def _on_learn(self, value):
        if value in (0, 127):
            self._learning = value == 127
            self._texts.pop(TEXT_LEARN, None)
            return
        device = self._bank()[0]
        if device is None:
            return
        key = self._device_key(device)
        entry = self._learned.setdefault(key, {})
        if value == 64:
            self._learned.pop(key, None)
        else:
            clear, slot = value > 32, (value - 1) % 32
            where = (entry.setdefault('pads', {}) if slot >= 8 else
                     entry.setdefault('banks', {}).setdefault(str(self._device_bank), {}))
            name = str(slot - 8 if slot >= 8 else slot)
            if clear:
                where.pop(name, None)
            else:
                parameter = self._selected_parameter(device)
                if not parameter:
                    return
                saved = [parameter.original_name, list(device.parameters).index(parameter)]
                if where.get(name) == saved:
                    return
                where[name] = saved
            for bank in list(entry.get('banks', {})):
                if not entry['banks'][bank]:
                    del entry['banks'][bank]
            for part in ('banks', 'pads'):
                if part in entry and not entry[part]:
                    del entry[part]
            if not entry:
                self._learned.pop(key, None)
        self._save_learned()

    # ---- from the SMK

    def _on_cc(self, cc, value):
        if cc == CC_HELLO:
            self._bank_cache = None
            self._sent = {}
            self._texts = {}
            self._show_box()
            return
        if cc == CC_AI_KNOB:                             # (9: between the pans and the parameters)
            self._ai_knob(value - 64)
        elif CC_VOLUME <= cc < CC_PAN + 4 or CC_PARAM <= cc < CC_PARAM + 8 or CC_SELECTED <= cc < CC_SELECTED + 6:
            self._sent[cc] = value
            self._held_until[cc] = time.time() + HOLD_S
            self._on_absolute(cc, value)
        elif CC_ROWS <= cc <= CC_TEMPO:
            self._on_relative(cc, value - 64)
        elif cc == CC_DEVICE_PICK:
            if value:
                self._pick_device(value - 1)
        elif cc == CC_LEARN:
            self._on_learn(value)
        elif cc == CC_DEVICE_BANK:
            if value:
                self._step_bank(value)
        elif cc == CC_SONG:
            if value:
                self._song_action((value - 1) % 32, 'tap' if value < 33 else 'down' if value < 65 else 'up')
        elif cc == CC_HOT_SWAP:
            if value:
                self._hot_swap(value == 127)
        elif CC_PAD <= cc < CC_PAD + 16:
            pad = cc - CC_PAD
            if value:
                self._pads.add(pad)
                self._on_pad(pad)
            else:
                self._pads.discard(pad)
        elif value:
            self._on_button(cc)

    def _on_absolute(self, cc, value):
        if cc < CC_PARAM:
            tracks = self._box_tracks()
            index = (cc - 1) % 4
            if cc < CC_PAN + 4 and index < len(tracks):
                mixer = tracks[index].mixer_device
                if cc < CC_PAN:
                    cc_to_param(mixer.volume, value)
                else:
                    cc_to_pan(mixer.panning, value)
        elif cc < CC_SELECTED:
            parameters = self._device_parameters()
            if cc - CC_PARAM < len(parameters) and parameters[cc - CC_PARAM] is not None:
                cc_to_param(parameters[cc - CC_PARAM], value)
        else:
            mixer = self.song().view.selected_track.mixer_device
            master = self.song().master_track.mixer_device
            index = cc - CC_SELECTED
            if index in (2, 3):
                if index - 2 < len(mixer.sends):
                    cc_to_param(mixer.sends[index - 2], value)
            elif index in (1, 5):
                cc_to_pan((mixer if index == 1 else master).panning, value)
            else:
                cc_to_param((mixer if index == 0 else master).volume, value)

    def _on_relative(self, cc, steps):
        if cc == CC_ROWS:
            self._move_rows(-steps)         # (right: up)
        elif cc == CC_TRACK_BOX:
            self._move_box(steps)
        elif cc == CC_TRACK:
            self._select_track(steps)
        else:
            self.song().tempo = clamp(self.song().tempo + steps, 20.0, 999.0)

    def _on_pad(self, pad):
        song = self.song()
        row, column = divmod(pad, 8)
        if column < TRACKS:
            slot = self._slot(self._active_row + row, column)
            if slot is not None:
                slot.fire()
        elif column == 4:
            scene = self._scene(self._active_row + row)
            if scene is not None:
                scene.fire()
        elif pad in (5, 6):
            self._move_box(-1 if pad == 5 else 1)
        elif column == 7:
            self._move_rows(-1 if row == 0 else 1)
        elif pad == 13:
            self._play_stop()
        elif pad == 14:
            song.record_mode = not song.record_mode

    def _toggle_track(self, toggle, index):
        tracks = self._box_tracks()
        if index < len(tracks):
            toggle(tracks[index])

    def _toggle_mute(self, track):
        track.mute = not track.mute

    def _toggle_solo(self, track):
        """Live's Exclusive Solo option: the other tracks' solo off."""
        song = self.song()
        on = not track.solo
        if on and song.exclusive_solo:
            for other in list(song.tracks) + list(song.return_tracks):
                if other != track and other.solo:
                    other.solo = False
        track.solo = on

    def _toggle_arm(self, track):
        """Live's Exclusive Arm option: the other tracks' arm off."""
        song = self.song()
        if not track.can_be_armed:
            return
        on = not track.arm
        if on and song.exclusive_arm:
            for other in song.tracks:
                if other != track and other.can_be_armed and other.arm:
                    other.arm = False
        track.arm = on

    def _armable(self):
        return [track for track in self.song().tracks if track.can_be_armed]

    def _arm_all(self):
        tracks = self._armable()
        on = not all(track.arm for track in tracks)
        for track in tracks:
            if track.arm != on:
                track.arm = on

    def _play_stop(self):
        song = self.song()
        if song.is_playing:
            song.stop_playing()
        else:
            song.start_playing()

    def _on_button(self, cc):
        song = self.song()
        if cc in (CC_TRACK_PREV, CC_TRACK_NEXT):
            self._select_track(-1 if cc == CC_TRACK_PREV else 1)
        elif CC_ARM <= cc < CC_ARM + TRACKS:
            self._toggle_track(self._toggle_arm, cc - CC_ARM)
        elif CC_MUTE <= cc < CC_MUTE + TRACKS:
            self._toggle_track(self._toggle_mute, cc - CC_MUTE)
        elif CC_SOLO <= cc < CC_SOLO + TRACKS:
            self._toggle_track(self._toggle_solo, cc - CC_SOLO)
        elif cc in (CC_DEVICE_PREV, CC_DEVICE_NEXT):
            self._select_device(-1 if cc == CC_DEVICE_PREV else 1)
        elif cc == CC_DEVICE_ON:
            switch = self._device_on()
            if switch is not None and switch.is_enabled:
                self._flip(switch)
        elif CC_TOGGLE <= cc < CC_TOGGLE + 3:
            toggles = self._toggles()
            if cc - CC_TOGGLE < len(toggles) and toggles[cc - CC_TOGGLE] is not None:
                if toggles[cc - CC_TOGGLE].is_enabled:
                    self._flip(toggles[cc - CC_TOGGLE])
        elif cc == CC_TAP_TEMPO:
            song.tap_tempo()
        elif cc in (CC_REWIND, CC_FORWARD):
            bar = song.signature_numerator * 4.0 / song.signature_denominator
            song.current_song_time = max(0.0, song.current_song_time + (-bar if cc == CC_REWIND else bar))
        elif cc == CC_ARM_ALL:
            self._arm_all()
        elif cc == CC_STOP:
            song.stop_playing()
        elif cc == CC_PLAY:
            self._play_stop()
        elif cc == CC_RECORD:
            song.record_mode = not song.record_mode

    # ---- the meters, fast: Live's meter listeners (they fire as the level moves, faster than update_display)

    def _bind_meters(self, tracks):
        """The box's tracks' meters listened to, and the selected track's (SMETER); again when they change. None: a
        place with no track."""
        if len(tracks) == len(self._meter_tracks) and all(a is b for a, b in zip(tracks, self._meter_tracks)):
            return
        self._unbind_meters()
        for index, track in enumerate(tracks):
            if track is None:
                continue
            listener = (lambda index=index: self._guard(self._meter_changed, index))
            meters = ('output_meter_left', 'output_meter_right') if track.has_audio_output else ('output_meter_level',)
            for meter in meters:
                add = getattr(track, 'add_%s_listener' % meter, None)
                if add is not None:
                    add(listener)
                    self._meter_bound.append((track, meter, listener))
        self._meter_tracks = list(tracks)

    def _unbind_meters(self):
        for track, meter, listener in self._meter_bound:
            try:
                if getattr(track, '%s_has_listener' % meter)(listener):
                    getattr(track, 'remove_%s_listener' % meter)(listener)
            except Exception:   # (a track deleted meanwhile)
                pass
        self._meter_bound = []
        self._meter_tracks = []

    def _meter_changed(self, index):
        """A box track's level moved: sent at once when it changed, 40 / s at most for the track."""
        now = time.time()
        if index >= len(self._meter_tracks) or self._meter_tracks[index] is None or \
                now - self._meter_at.get(index, 0.0) < METER_S:
            return
        if self._send_meter(index, self._meter_tracks[index]):
            self._meter_at[index] = now

    def _on_mcu_ask(self, first):
        """The SMK (MCU / HUI) asks for its bank's levels: the tracks from `first`; its selected track told again when the
        asking starts (the SMK finds the bank from it)."""
        if time.time() - self._mcu_at > MCU_S:
            self._sent.pop(CC_SELECTED_TRACK, None)
        self._mcu_first, self._mcu_at = first, time.time()

    def _mcu_tracks(self):
        """The Mackie bank's 8 tracks while the SMK asks (None: no track there), else none."""
        if time.time() - self._mcu_at > MCU_S:
            return []
        song = self.song()
        tracks = list(song.visible_tracks) + list(song.return_tracks)
        return (tracks[self._mcu_first:self._mcu_first + 8] + [None] * 8)[:8]

    def _send_meter(self, index, track):
        """A box track's levels, the sides that changed: left CC 76+, channel 9; right the same CC, channel 10. The
        selected track's (index SMETER): CC 108."""
        sent = False
        if index > SMETER:                              # (the MCU bank's: channels 11 / 12, CC 0-7)
            status, cc, key0 = MCU_STATUS, index - SMETER - 1, MCU_KEY + 2 * index
        else:
            status, cc = STATUS, CC_SMETER if index == SMETER else CC_METER + index
            key0 = cc
        for side, value in enumerate(meter_to_cc(track)):
            key = key0 + (1 if index > SMETER else 128) * side
            if self._sent.get(key) != value:
                self._sent[key] = value
                self._send_midi((status + side, cc, value))
                sent = True
        return sent

    # ---- DRUMS, STEPS: the track's Drum Rack, the selected pad's notes in the clip

    def _rack(self, holder=None):
        """The selected track's Drum Rack; None: it has none (Live gives no pads for one inside another rack)."""
        for device in (holder or self.song().view.selected_track).devices:
            if getattr(device, 'can_have_drum_pads', False) and len(device.drum_pads):
                return device
            if device.can_have_chains:
                for chain in device.chains:
                    found = self._rack(chain)
                    if found is not None:
                        return found
        return None

    @staticmethod
    def _visible_pads(rack):
        return sorted(rack.visible_drum_pads, key=lambda pad: pad.note)[:16] if rack is not None else []

    def _pad(self, rack, index):
        pads = self._visible_pads(rack)
        return pads[index] if 0 <= index < len(pads) else None

    def _note(self, rack):
        """The note STEPS shows: the selected pad's; no Drum Rack: the one picked with PAD."""
        pad = rack.view.selected_drum_pad if rack is not None else None
        return pad.note if pad is not None else self._free_note

    def _scroll_pads(self, rack, position):
        rack.view.drum_pads_scroll_position = clamp(position, 0, 28)     # (a row of 4 each: 9 = C1)

    def _turn_pad(self, rack, steps):
        if rack is None:
            self._free_note = clamp(self._free_note + steps, 0, 127)
            return
        pads = sorted((pad for pad in rack.drum_pads if pad.chains), key=lambda pad: pad.note)
        if not pads or not steps:
            return
        note = self._note(rack)
        after = [pad for pad in pads if pad.note > note][:steps] if steps > 0 else \
            [pad for pad in pads if pad.note < note][steps:][::-1]
        if after:
            rack.view.selected_drum_pad = after[-1]
            note, visible = after[-1].note, self._visible_pads(rack)
            if visible and not visible[0].note <= note <= visible[-1].note:
                self._scroll_pads(rack, (FIRST_PAD + (note - FIRST_PAD) // 16 * 16) // 4)

    def _pad_knobs(self, rack):
        """The selected pad's volume, pan, send A, pitch (None: it has none)."""
        pad = rack.view.selected_drum_pad if rack is not None else None
        chain = pad.chains[0] if pad is not None and pad.chains else None
        if chain is None:
            return [None] * 4
        mixer, devices = chain.mixer_device, list(chain.devices)
        if self._pitch_cache is None or self._pitch_cache[0] != chain or self._pitch_cache[1] != devices:
            named = {}
            for device in devices:
                for parameter in device.parameters:
                    named.setdefault(parameter.original_name, parameter)
            self._pitch_cache = chain, devices, next((named[name] for name in PITCH_NAMES if name in named), None)
        return [mixer.volume, mixer.panning, mixer.sends[0] if len(mixer.sends) else None, self._pitch_cache[2]]

    def _clip(self, make=False):
        """The clip STEPS edits: the slot highlighted in Live, if it is the track's and has one; else the one the track
        plays. make: none there: a new one, a bar long, in the highlighted slot (else the first empty)."""
        song = self.song()
        track = song.view.selected_track
        if not getattr(track, 'has_midi_input', False):
            return None
        slots, slot = list(track.clip_slots), song.view.highlighted_clip_slot
        slot = slot if slot in slots else None
        if slot is not None and slot.has_clip:
            return slot.clip
        playing = track.playing_slot_index
        if 0 <= playing < len(slots) and slots[playing].has_clip:
            return slots[playing].clip
        if not make:
            return None
        slot = slot or next((one for one in slots if not one.has_clip), None)
        if slot is None:
            return None
        slot.create_clip(song.signature_numerator * 4.0 / song.signature_denominator)
        if song.is_playing:
            slot.fire()
        return slot.clip

    def _step_count(self, clip):
        return max(1, int(math.ceil((clip.loop_end - clip.loop_start) / GRIDS[self._grid][1] - 1e-6)))

    def _step_range(self, clip, step, page=None):
        """The time that is this step's: a half step before and after its line (so an early note is its own), the loop's
        first and last steps not past its ends."""
        length = GRIDS[self._grid][1]
        number = (self._step_page if page is None else page) * STEPS + step
        line = clip.loop_start + number * length
        return (line if number == 0 else line - length / 2.0,
                line + (length if number >= self._step_count(clip) - 1 else length / 2.0), line)

    @staticmethod
    def _notes(clip, note, start, end):
        return clip.get_notes_extended(from_time=start, from_pitch=note, time_span=end - start, pitch_span=1)

    def _bind_notes(self, clip):
        """The clip's notes listened to: read again when they change."""
        if clip == self._notes_clip:
            return
        if self._notes_clip is not None:
            try:
                if self._notes_clip.notes_has_listener(self._notes_changed):
                    self._notes_clip.remove_notes_listener(self._notes_changed)
            except Exception:       # (the clip deleted meanwhile)
                pass
        self._notes_clip, self._notes_key, self._held_steps = clip, None, {}
        if clip is not None:
            clip.add_notes_listener(self._notes_changed)

    def _notes_changed(self):
        self._notes_key = None

    def _step_velocities(self, clip, note, page):
        """The page's 16 steps: the loudest note's velocity, 0 empty."""
        key = (note, self._grid, clip.loop_start, clip.loop_end)
        if key != self._notes_key:
            self._notes_key, self._notes_steps = key, {}
        if page not in self._notes_steps:
            inside = clamp(self._step_count(clip) - page * STEPS, 0, STEPS)
            ranges = [self._step_range(clip, step, page) for step in range(inside)]
            notes = list(self._notes(clip, note, ranges[0][0], ranges[-1][1])) if ranges else []
            steps = [max([clamp(int(round(one.velocity)), 1, 127) for one in notes
                          if start <= one.start_time < end] or [0]) for start, end, _ in ranges]
            self._notes_steps[page] = steps + [0] * (STEPS - len(steps))
        return self._notes_steps[page]

    def _undoable(self, function, *args):
        """One step of Live's Undo."""
        song = self.song()
        song.begin_undo_step()
        try:
            function(*args)
        finally:
            song.end_undo_step()

    def _step_total(self):
        clip = self._clip()
        return self._step_count(clip) if clip is not None else STEPS

    def _move_cursor(self, to):
        """The cursor on step `to` of the clip, its page shown."""
        page, self._cursor = divmod(clamp(to, 0, self._step_total() - 1), STEPS)
        if page != self._step_page:
            self._step_page, self._held_steps = page, {}

    def _toggle_step(self):
        self._step_down(self._cursor)
        self._step_up(self._cursor)

    def _edited_steps(self):
        """What K1-K4 change: the steps held, else the cursor's if it has a note; {}: what new notes get."""
        clip = self._clip()
        if self._held_steps or clip is None:
            return self._held_steps
        start, end, _ = self._step_range(clip, self._cursor)
        return {self._cursor: [True, False]} if len(self._notes(clip, self._note(self._rack()), start, end)) else {}

    def _step_down(self, step):
        clip = self._clip(True)
        if clip is None:
            return
        self._bind_notes(clip)
        if self._step_page * STEPS + step >= self._step_count(clip):
            return
        self._cursor = step
        note = self._note(self._rack())
        start, end, line = self._step_range(clip, step)
        there = len(self._notes(clip, note, start, end)) > 0
        if not there:
            velocity, length, chance = self._new_note
            clip.add_new_notes((Live.Clip.MidiNoteSpecification(
                pitch=note, start_time=line, duration=length * GRIDS[self._grid][1], velocity=velocity,
                probability=chance / 100.0),))
        self._held_steps[step] = [there, False]
        self._notes_key = None

    def _step_up(self, step):
        there, edited = self._held_steps.pop(step, (False, False))
        clip = self._clip()
        if not there or edited or clip is None or clip != self._notes_clip:
            return
        start, end, _ = self._step_range(clip, step)
        clip.remove_notes_extended(from_time=start, from_pitch=self._note(self._rack()), time_span=end - start, pitch_span=1)
        self._notes_key = None

    def _turn_step(self, edited, which, steps):
        """Velocity, length, chance, nudge: of the notes of _edited_steps, or (none) what new notes get."""
        limits = ((1, 127, 1), (0.25, 16.0, 0.25), (0, 100, 1))
        if not edited:
            if which < 3:
                low, high, by = limits[which]
                self._new_note[which] = clamp(self._new_note[which] + steps * by, low, high)
            return
        clip = self._clip()
        if clip is None or clip != self._notes_clip:
            return
        grid, note = GRIDS[self._grid][1], self._note(self._rack())
        for step, held in edited.items():
            start, end, line = self._step_range(clip, step)
            notes = self._notes(clip, note, start, end)
            if not len(notes):
                continue
            for one in notes:
                if which == 0:
                    one.velocity = clamp(one.velocity + steps, 1, 127)
                elif which == 1:
                    one.duration = clamp(one.duration + steps * 0.25 * grid, 0.25 * grid, 16.0 * grid)
                elif which == 2:
                    one.probability = clamp(one.probability + steps / 100.0, 0.0, 1.0)
                else:                                   # (inside its step: a half less a bit, never out of it)
                    one.start_time = clamp(one.start_time + steps * grid / 100.0, max(start, line - 0.45 * grid),
                                           line + 0.45 * grid)
            clip.apply_note_modifications(notes)
            held[1] = True
        self._notes_key = None

    def _on_drum_cc(self, cc, value):
        rack = self._rack()
        if cc == DC_VIEW:
            if value != self._view + (2 if self._wide else 0):
                self._view, self._wide = value - 2 if value > 2 else value, value > 2
                self._held_steps = {}
                self._sent = {key: sent for key, sent in self._sent.items() if key < DRUM_KEY}
                self._texts = {slot: text for slot, text in self._texts.items() if slot < TEXT_PAD_NAME}
                if not value:
                    self._bind_notes(None)
        elif DC_KNOB <= cc < DC_KNOB + 4:
            knob = self._pad_knobs(rack)[cc - DC_KNOB]
            if self._view == 1 and knob is not None:
                self._sent[DRUM_KEY + cc] = value
                self._held_until[DRUM_KEY + cc] = time.time() + HOLD_S
                (cc_to_pan if cc == DC_KNOB + 1 else cc_to_param)(knob, value)
        elif cc in (DC_SELECT, DC_MUTE, DC_SOLO):
            pad = self._pad(rack, value - 1)
            if pad is None:
                if cc == DC_SELECT and rack is None and value:
                    self._free_note = clamp(FIRST_PAD + value - 1, 0, 127)
            elif cc == DC_SELECT:
                if rack.view.selected_drum_pad != pad:
                    rack.view.selected_drum_pad = pad
            elif cc == DC_MUTE:
                pad.mute = not pad.mute
            else:
                pad.solo = not pad.solo
        elif cc == DC_SCROLL and value:
            if rack is not None:
                self._scroll_pads(rack, rack.view.drum_pads_scroll_position + (-4 if value == 1 else 4))
        elif cc == DC_STEP_DOWN and 1 <= value <= STEPS:
            self._undoable(self._step_down, value - 1)
        elif cc == DC_STEP_UP and 1 <= value <= STEPS:
            if self._held_steps.get(value - 1, (False,))[0]:
                self._undoable(self._step_up, value - 1)
            else:
                self._held_steps.pop(value - 1, None)
        elif DC_STEP_KNOB <= cc < DC_STEP_KNOB + 4:
            edited = self._edited_steps()
            if edited:
                self._undoable(self._turn_step, edited, cc - DC_STEP_KNOB, value - 64)
            else:
                self._turn_step(edited, cc - DC_STEP_KNOB, value - 64)
        elif cc == DC_CURSOR:
            self._move_cursor(self._step_page * STEPS + self._cursor + value - 64)
        elif cc == DC_TOGGLE and value:
            self._undoable(self._toggle_step)
        elif cc == DC_STEP_PAGE and value:
            self._held_steps = {}
            self._step_page = max(0, self._step_page + (-1 if value == 1 else 1))    # (_send_drums: not past the last)
        elif cc == DC_GRID:
            before = GRIDS[self._grid][1]
            self._grid = clamp(self._grid + (1 if value > 64 else -1 if value < 64 else 0), 0, len(GRIDS) - 1)
            self._held_steps = {}                       # (the cursor: about the same place)
            self._move_cursor(int((self._step_page * STEPS + self._cursor) * before / GRIDS[self._grid][1] + 1e-6))
        elif cc == DC_PAD_TURN:
            self._held_steps = {}
            self._turn_pad(rack, value - 64)

    def _send_drum(self, cc, value):
        key, value = DRUM_KEY + cc, int(clamp(value, 0, 127))
        if self._sent.get(key) != value and time.time() >= self._held_until.get(key, 0.0):
            self._sent[key] = value
            self._send_midi((DRUM_STATUS, cc, value))

    def _send_knobs(self, knobs, middle):
        """The page's 4 knobs: (its place 0..1, its text) each, None: none."""
        self._send_drum(DC_KNOB_HAS, sum(1 << at for at, knob in enumerate(knobs) if knob is not None))
        self._send_drum(DC_KNOB_MID, middle)
        for at, knob in enumerate(knobs):
            if knob is not None:
                self._send_drum(DC_KNOB + at, int(round(clamp(knob[0], 0.0, 1.0) * 127)))
            self._send_text(TEXT_KNOB + at, knob[1] if knob is not None else '')

    def _send_drums(self):
        if not self._view:
            return
        rack = self._rack()
        note = self._note(rack)
        pad = rack.view.selected_drum_pad if rack is not None else None
        self._send_drum(DC_RACK, 1 if rack is not None else 0)
        self._send_text(TEXT_PAD_SEL, pad.name if pad is not None else '%s%d' % (NOTE_NAMES[note % 12], note // 12 - 2))
        if self._view == 1:
            self._send_pads(rack, note)
        else:
            self._send_steps(note)

    def _send_pads(self, rack, note):
        pads = self._visible_pads(rack)
        base = pads[0].note if pads else FIRST_PAD
        self._send_drum(DC_BASE, base)
        self._send_drum(DC_PAD_SEL, note - base + 1 if 0 <= note - base < 16 else 0)
        self._send_text(TEXT_RACK, rack.name if rack is not None else '')
        for index in range(16):
            pad = pads[index] if index < len(pads) else None
            sound = pad is not None and len(pad.chains) > 0
            self._send_drum(DC_PAD + index, (1 | (2 if pad.mute else 0) | (4 if pad.solo else 0)) if sound else 0)
            self._send_text(TEXT_PAD_NAME + index, pad.name if sound else '')
        if self._wide:                                  # (two times 16, C1's the lower: the half not played)
            upper = (base - FIRST_PAD) // 16 % 2
            first = base + (-16 if upper else 16)
            self._send_drum(DC_HALF, upper)
            for index in range(16):
                at = first + index
                pad = rack.drum_pads[at] if pads and 0 <= at < 128 else None
                sound = pad is not None and len(pad.chains) > 0
                self._send_drum(DC_OTHER + index, (1 | (2 if pad.mute else 0) | (4 if pad.solo else 0) |
                                                   (8 if at == note else 0)) if sound else 0)
                self._send_text(TEXT_OTHER_NAME + index, pad.name if sound else '')
        knobs = self._pad_knobs(rack)
        self._send_knobs([None if knob is None else
                          (pan_to_cc(knob) / 127.0 if at == 1 else param_to_cc(knob) / 127.0, self._value_text(knob))
                          for at, knob in enumerate(knobs)],
                         2 | (8 if knobs[3] is not None and is_centred(knobs[3]) else 0))

    def _send_steps(self, note):
        track = self.song().view.selected_track
        clip = self._clip()
        self._bind_notes(clip)
        self._send_drum(DC_GRID, self._grid)
        self._send_drum(DC_CLIP, 1 if clip is not None else 0 if getattr(track, 'has_midi_input', False) else 2)
        grid = GRIDS[self._grid][1]
        velocity, length, chance, nudge = self._new_note + [None]
        if clip is None:
            self._step_page = 0
            steps, inside, pages, place, count = [0] * STEPS, STEPS, 1, None, STEPS
        else:
            count = self._step_count(clip)
            pages = (count + STEPS - 1) // STEPS
            self._step_page = min(self._step_page, pages - 1)
            inside = min(STEPS, count - self._step_page * STEPS)
            steps = self._step_velocities(clip, note, self._step_page)
            place = None
            if clip.is_playing and self.song().is_playing:
                place = int((clip.playing_position - clip.loop_start) / grid * 8) - self._step_page * STEPS * 8
            self._cursor = min(self._cursor, inside - 1)
            for step in sorted(self._held_steps) or [self._cursor]:     # (its own note's values)
                start, end, line = self._step_range(clip, step)
                notes = list(self._notes(clip, note, start, end))
                if notes:
                    velocity, length = int(round(notes[0].velocity)), notes[0].duration / grid
                    chance, nudge = int(round(notes[0].probability * 100)), (notes[0].start_time - line) / grid * 100
                    break
        for step in range(STEPS):
            self._send_drum(DC_STEP + step, steps[step])
        self._send_drum(DC_INSIDE, inside)
        self._send_drum(DC_CURSOR, self._cursor + 1)
        self._send_drum(DC_PAGE, self._step_page + 1)
        self._send_drum(DC_PAGES, pages)
        other = self._step_page ^ 1                     # (32 pads: the pair's other page)
        if self._wide:
            beyond = self._step_velocities(clip, note, other) if clip is not None else [0] * STEPS
            for step in range(STEPS):
                self._send_drum(DC_OTHER + step, beyond[step])
            self._send_drum(DC_INSIDE_OTHER, clamp(count - other * STEPS, 0, STEPS))
        there = None if place is None else place + (self._step_page - other) * STEPS * 8
        if self._wide and there is not None and 0 <= there < 128:
            self._sent.pop(DRUM_KEY + DC_AWAY, None)
            self._send_midi((DRUM_STATUS, DC_PLACE_OTHER, there))
        elif place is not None and 0 <= place < 128:
            self._sent.pop(DRUM_KEY + DC_AWAY, None)
            self._send_midi((DRUM_STATUS, DC_PLACE, place))
        else:
            self._send_drum(DC_AWAY, 1)
        self._send_knobs([(velocity / 127.0, '%d' % velocity),
                          (math.sqrt(length / 16.0), '%s STEP' % ('%.2f' % length).rstrip('0').rstrip('.')),
                          (chance / 100.0, '%d %%' % chance),
                          None if nudge is None else (nudge / 100.0 + 0.5, '%+d %%' % round(nudge) if round(nudge) else '0')], 8)

    # ---- to the SMK

    def _send_cc(self, cc, value):
        value = int(clamp(value, 0, 127))
        if self._sent.get(cc) != value and time.time() >= self._held_until.get(cc, 0.0):
            self._sent[cc] = value
            self._send_midi((STATUS, cc, value))

    def _send_text(self, slot, text):
        """A text to the SMK when it changed: its slot, its characters (ASCII; others '?'), the end."""
        text = ''.join(c if 32 <= ord(c) < 127 else '?' for c in text)[:TEXT_LEN[slot not in (TEXT_DEVICE, TEXT_LEARN)]]
        if self._texts.get(slot) == text:
            return
        self._texts[slot] = text
        self._send_midi((STATUS, CC_TEXT_SLOT, slot))
        for c in text:
            self._send_midi((STATUS, CC_TEXT_CHAR, ord(c)))
        self._send_midi((STATUS, CC_TEXT_END, 0))

    @staticmethod
    def _value_text(parameter):
        try:
            return parameter.str_for_value(parameter.value)
        except Exception:
            return str(parameter)

    def _send_beat(self):
        song = self.song()
        if song.is_playing:
            self._send_midi((STATUS, CC_BEAT, int(song.current_song_time % 1.0 * 128) & 127))

    def _send_upkeep(self):
        known = sorted(self._sent)
        for step in range(min(RESEND_PER_TICK, len(known))):
            key = known[(self._resend_at + step) % len(known)]
            if key >= DRUM_KEY:                         # (DRUMS, STEPS: only while shown)
                if self._view and time.time() >= self._held_until.get(key, 0.0):
                    self._send_midi((DRUM_STATUS, key - DRUM_KEY, self._sent[key]))
            elif key >= MCU_KEY:                        # (the MCU bank's levels: only while the SMK asks for them)
                strip, side = divmod(key - MCU_KEY, 2)
                if time.time() - self._mcu_at <= MCU_S:
                    self._send_midi((MCU_STATUS + side, strip - SMETER - 1, self._sent[key]))
            elif key >= 128:                            # (a level's right side: channel 10)
                self._send_midi((STATUS + 1, key - 128, self._sent[key]))
            elif time.time() >= self._held_until.get(key, 0.0):
                self._send_midi((STATUS, key, self._sent[key]))
        self._resend_at += RESEND_PER_TICK
        if time.time() - self._heartbeat_at >= HEARTBEAT_S:
            self._heartbeat_at = time.time()
            self._send_midi((STATUS, CC_HELLO, 1 if self._greeted else 2))   # (2: just started: which page shows?)
            self._greeted = True

    def _clip_state(self, slot):
        if slot is None:
            return STATE_OFF
        if slot.is_triggered:
            return STATE_QUEUED
        if slot.is_recording:
            return STATE_RECORDING
        if slot.is_playing:
            return STATE_ON
        return STATE_READY if slot.has_clip else STATE_OFF

    def _scene_is_on(self, row):
        """True: launched, or a clip of it in the box plays."""
        scene = self._scene(row)
        slots = [self._slot(row, column) for column in range(TRACKS)]
        return scene is not None and (scene.is_triggered or any(slot and slot.is_playing for slot in slots))

    def _send_state(self):
        song = self.song()
        self._move_box_into_song()
        tracks = self._box_tracks()
        selected = song.view.selected_track
        master = song.master_track.mixer_device
        tempo = int(round(song.tempo * 10))

        self._send_cc(CC_TRACK_COUNT, len(tracks))
        self._send_cc(CC_TRACK_OFFSET, self._track_offset)
        self._send_cc(CC_SCENE_OFFSET, self._scene_offset)
        self._send_cc(CC_ACTIVE_ROW, self._active_row)
        self._send_cc(CC_SELECTED_TRACK, self._selected_index())
        self._send_cc(CC_BPM_HIGH, tempo >> 7)
        self._send_cc(CC_BPM_LOW, tempo & 127)

        mcu = self._mcu_tracks()
        self._bind_meters((list(tracks) + [None] * SMETER)[:SMETER] + [selected] + mcu)
        self._send_meter(SMETER, selected)
        for index, track in enumerate(mcu):
            if track is not None:
                self._send_meter(SMETER + 1 + index, track)
            else:                                       # (no track there: silent)
                for side in range(2):
                    if self._sent.get(MCU_KEY + 2 * (SMETER + 1 + index) + side) != 0:
                        self._sent[MCU_KEY + 2 * (SMETER + 1 + index) + side] = 0
                        self._send_midi((MCU_STATUS + side, index, 0))
        for index, track in enumerate(tracks):
            self._send_cc(CC_VOLUME + index, param_to_cc(track.mixer_device.volume))
            self._send_cc(CC_PAN + index, pan_to_cc(track.mixer_device.panning))
            self._send_cc(CC_DB + index, db_to_cc(track.mixer_device.volume))
            self._send_meter(index, track)
            self._send_cc(CC_MUTE + index, STATE_ON if track.mute else STATE_OFF)
            self._send_cc(CC_SOLO + index, STATE_ON if track.solo else STATE_OFF)
            self._send_cc(CC_ARM + index, STATE_ON if track.can_be_armed and track.arm else STATE_OFF)

        mixer = selected.mixer_device
        self._send_cc(CC_SEND_COUNT, min(2, len(mixer.sends)))
        self._send_cc(CC_SELECTED, param_to_cc(mixer.volume))
        self._send_cc(CC_SELECTED + 1, pan_to_cc(mixer.panning))
        for index, send in enumerate(list(mixer.sends)[:2]):
            self._send_cc(CC_SELECTED + 2 + index, param_to_cc(send))
        self._send_cc(CC_SELECTED + 4, param_to_cc(master.volume))
        self._send_cc(CC_SELECTED + 5, pan_to_cc(master.panning))
        self._send_cc(CC_DB + 4, db_to_cc(mixer.volume))
        self._send_cc(CC_DB + 5, db_to_cc(master.volume))

        devices = self._devices()
        device = selected.view.selected_device
        self._send_cc(CC_DEVICE_COUNT, len(devices))
        self._send_cc(CC_DEVICE_INDEX, devices.index(device) + 1 if device in devices else 0)
        switch = self._device_on()
        self._send_cc(CC_DEVICE_ON, 127 if switch is not None and switch.value > switch.min else 0)
        self._send_cc(CC_HOT_SWAP, 127 if Live.Application.get_application().view.browse_mode else 0)
        device, parameters, bank_name = self._bank()
        self._send_cc(CC_BANK_INDEX, self._device_bank + 1 if device is not None else 0)
        self._send_cc(CC_BANK_MASK, self._bank_mask(device))
        centred = sum(1 << index for index, parameter in enumerate(parameters)
                      if parameter is not None and self._is_centred(parameter))
        self._send_cc(CC_CENTRED, centred & 127)
        self._send_cc(CC_CENTRED_8, centred >> 7)
        self._send_cc(CC_PARAM_COUNT, len(parameters))
        for index, parameter in enumerate(parameters):
            if parameter is not None:
                self._send_cc(CC_PARAM + index, param_to_cc(parameter))
        toggles = self._toggles()
        self._send_cc(CC_TOGGLE_COUNT, len(toggles))
        for index, parameter in enumerate(toggles):
            if parameter is not None:
                self._send_cc(CC_TOGGLE + index, 127 if parameter.value > parameter.min else 0)
        learned = self._learned_for(device)
        bits = sum(1 << int(slot) for slot in learned.get('banks', {}).get(str(self._device_bank), {}))
        bits |= sum(1 << (8 + int(pad)) for pad in learned.get('pads', {}))
        self._send_cc(CC_LEARNED, bits & 127)
        self._send_cc(CC_LEARNED + 1, bits >> 7)
        self._send_text(TEXT_DEVICE, device.name if device is not None else '')
        self._send_text(TEXT_BANK, bank_name)
        for index in range(8):
            name = parameters[index].name if index < len(parameters) and parameters[index] is not None else ''
            self._send_text(TEXT_PARAM_NAME + index, name)
        for index in range(3):
            name = toggles[index].name if index < len(toggles) and toggles[index] is not None else ''
            self._send_text(TEXT_TOGGLE_NAME + index, name)
        clicked = song.view.selected_parameter            # the AI KNOB's control: its name, its value (throttled)
        self._send_text(TEXT_AI_NAME, clicked.name if clicked is not None else '')
        if time.time() - self._ai_at >= TEXT_VALUE_S:
            self._ai_at = time.time()
            self._send_text(TEXT_AI_VALUE, self._value_text(clicked) if clicked is not None else '')
        if self._learning:
            clicked = self._selected_parameter(device)
            self._send_text(TEXT_LEARN, '!' if clicked is False else clicked.name if clicked else '')
        bank = (device, self._device_bank)
        if bank != self._text_bank or time.time() - self._text_at >= TEXT_VALUE_S:   # (another device or bank: now)
            self._text_bank = bank
            self._text_at = time.time()
            for index in range(8):
                self._send_text(TEXT_PARAM_VALUE + index, self._value_text(parameters[index])
                                if index < len(parameters) and parameters[index] is not None else '')

        for row in range(SCENES):
            for column in range(TRACKS):
                self._send_cc(CC_CLIP + row * TRACKS + column, self._clip_state(self._slot(row, column)))
        armable = self._armable()
        armed = len(armable) > 0 and all(track.arm for track in armable)
        controls = (self._scene_is_on(self._active_row),
                    5 in self._pads,
                    6 in self._pads,
                    7 in self._pads,
                    self._scene_is_on(self._active_row + 1),
                    song.is_playing,
                    song.record_mode,
                    15 in self._pads)
        for index, on in enumerate(controls):
            self._send_cc(CC_CONTROL + index, STATE_ON if on else STATE_ARMED if index == 6 and armed else STATE_READY)
        self._send_cc(CC_SONG_STATE, sum(1 << bit for bit, on in enumerate(
            (song.is_playing, song.record_mode, song.session_record, song.arrangement_overdub, song.loop,
             song.metronome)) if on))
        self._send_cc(CC_PLAY, 127 if song.is_playing else 0)
        self._send_cc(CC_RECORD, 127 if song.record_mode else 0)

    def _move_box_into_song(self):
        """Tracks or scenes were deleted: the box back inside the set."""
        if (self._track_offset > max(0, len(self._all_tracks()) - TRACKS) or
                self._scene_offset > max(0, len(self.song().scenes) - SCENES)):
            self._move_box(0)
            self._move_rows(0)
