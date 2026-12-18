# SMK-37 Ableton Push control surface: a 4 scene x 4 track box, its mixer, the device, the transport.
# The pads play two of the box's scenes at a time, the active rows: pads 8 / 16 and knob 5 move them, and at the
# box's edge the box.
# Live: Settings > Link, Tempo & MIDI > Control Surface SMK_AbletonPush, Input and Output: ARBI MIDI (Port 2).
#
# Everything is a CC on channel 9 (0xB8). The same numbers are in firmware/arbi_midi/am_ableton.c (AM_AC_*).

from __future__ import absolute_import, print_function, unicode_literals

import time

import Live
from _Framework.ControlSurface import ControlSurface

CHANNEL = 8
STATUS = 0xB0 | CHANNEL
TRACKS = 4
SCENES = 4
PAD_ROWS = 2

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
TEXT_LEN = (20, 12)     # the device's name, the others: characters at most
TEXT_VALUE_S = 0.04     # the values' texts: a batch (what changed) at most 25 times a second
CC_TRACK_PREV = 60
CC_TRACK_NEXT = 61
CC_DEVICE_PREV = 62
CC_DEVICE_NEXT = 63
CC_DEVICE_BANK = 65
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
CC_METER = 76           # 76-79: the box's tracks' levels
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
CC_MUTE = 112           # 112-115, as CC_ARM
CC_SOLO = 116           # 116-119, as CC_ARM
CC_HELLO = 110          # from the SMK: send everything; to the SMK: the heartbeat

STATE_OFF = 0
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
    """The louder side of the track's level meter; a track without audio: its MIDI level."""
    try:
        if track.has_audio_output:
            level = max(track.output_meter_left, track.output_meter_right)
        else:
            level = track.output_meter_level
    except RuntimeError:
        level = 0.0
    return clamp(int(round(level * 127)), 0, 127)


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
        self._show_box()
        self.log_message('SMK_AbletonPush ready (v3: PARAM pads, names, values, PEDAL SETUP): channel 9, use ARBI MIDI (Port 2)')

    # ---- Live's callbacks

    def build_midi_map(self, midi_map_handle):
        super(SMK_AbletonPush, self).build_midi_map(midi_map_handle)
        for cc in range(128):
            Live.MidiMap.forward_midi_cc(self._c_instance.handle(), midi_map_handle, CHANNEL, cc)

    def receive_midi(self, midi_bytes):
        if len(midi_bytes) == 3 and midi_bytes[0] == STATUS:
            self._guard(self._on_cc, midi_bytes[1], midi_bytes[2])
            self._guard(self._send_state)
        else:
            super(SMK_AbletonPush, self).receive_midi(midi_bytes)

    def update_display(self):   # Live calls it about every 100 ms
        super(SMK_AbletonPush, self).update_display()
        self._guard(self._send_beat)
        self._guard(self._send_state)
        self._guard(self._send_upkeep)

    def refresh_state(self):
        super(SMK_AbletonPush, self).refresh_state()
        self._sent = {}
        self._texts = {}

    def disconnect(self):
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
            self._device_bank += 1
        self.song().view.select_device(device)
        try:
            self.song().appointed_device = device
        except Exception:
            pass
        view = Live.Application.get_application().view
        view.show_view('Detail')
        view.show_view('Detail/DeviceChain')
        view.focus_view('Detail/DeviceChain')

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
        """The selected device's first 3 on / off parameters (two values), Device On left out."""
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
        return found

    @staticmethod
    def _flip(parameter):
        parameter.value = parameter.min if parameter.value > parameter.min else parameter.max

    def _device_parameters(self):
        """The selected device's 8 parameters in the bank (parameter 0, Device On, left out)."""
        device = self.song().view.selected_track.view.selected_device
        if device != self._device:
            self._device = device
            self._device_bank = 0
        if device is None:
            return []
        parameters = list(device.parameters)[1:]
        if self._device_bank * 8 >= len(parameters):
            self._device_bank = 0
        return parameters[self._device_bank * 8:self._device_bank * 8 + 8]

    # ---- from the SMK

    def _on_cc(self, cc, value):
        if cc == CC_HELLO:
            self._sent = {}
            self._texts = {}
            self._show_box()
            return
        if CC_VOLUME <= cc < CC_PARAM + 8 or CC_SELECTED <= cc < CC_SELECTED + 6:
            self._sent[cc] = value
            self._held_until[cc] = time.time() + HOLD_S
            self._on_absolute(cc, value)
        elif CC_ROWS <= cc <= CC_TEMPO:
            self._on_relative(cc, value - 64)
        elif cc == CC_DEVICE_PICK:
            if value:
                self._pick_device(value - 1)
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
            if cc - CC_PARAM < len(parameters):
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
        elif pad == 5:
            self._toggle_arm(song.view.selected_track)
        elif pad == 6:
            song.stop_all_clips()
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
        elif cc == CC_DEVICE_BANK:
            self._device_bank += 1
        elif cc == CC_DEVICE_ON:
            switch = self._device_on()
            if switch is not None and switch.is_enabled:
                self._flip(switch)
        elif CC_TOGGLE <= cc < CC_TOGGLE + 3:
            toggles = self._toggles()
            if cc - CC_TOGGLE < len(toggles):
                self._flip(toggles[cc - CC_TOGGLE])
        elif cc == CC_TAP_TEMPO:
            song.tap_tempo()
        elif cc in (CC_REWIND, CC_FORWARD):
            bar = song.signature_numerator * 4.0 / song.signature_denominator
            song.current_song_time = max(0.0, song.current_song_time + (-bar if cc == CC_REWIND else bar))
        elif cc == CC_STOP:
            song.stop_playing()
        elif cc == CC_PLAY:
            self._play_stop()
        elif cc == CC_RECORD:
            song.record_mode = not song.record_mode

    # ---- to the SMK

    def _send_cc(self, cc, value):
        value = int(clamp(value, 0, 127))
        if self._sent.get(cc) != value and time.time() >= self._held_until.get(cc, 0.0):
            self._sent[cc] = value
            self._send_midi((STATUS, cc, value))

    def _send_text(self, slot, text):
        """A text to the SMK when it changed: its slot, its characters (ASCII; others '?'), the end."""
        text = ''.join(c if 32 <= ord(c) < 127 else '?' for c in text)[:TEXT_LEN[slot != TEXT_DEVICE]]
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
            cc = known[(self._resend_at + step) % len(known)]
            if time.time() >= self._held_until.get(cc, 0.0):
                self._send_midi((STATUS, cc, self._sent[cc]))
        self._resend_at += RESEND_PER_TICK
        if time.time() - self._heartbeat_at >= HEARTBEAT_S:
            self._heartbeat_at = time.time()
            self._send_midi((STATUS, CC_HELLO, 1))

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

        for index, track in enumerate(tracks):
            self._send_cc(CC_VOLUME + index, param_to_cc(track.mixer_device.volume))
            self._send_cc(CC_PAN + index, pan_to_cc(track.mixer_device.panning))
            self._send_cc(CC_DB + index, db_to_cc(track.mixer_device.volume))
            self._send_cc(CC_METER + index, meter_to_cc(track))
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
        parameters = self._device_parameters()
        self._send_cc(CC_PARAM_COUNT, len(parameters))
        for index, parameter in enumerate(parameters):
            self._send_cc(CC_PARAM + index, param_to_cc(parameter))
        toggles = self._toggles()
        self._send_cc(CC_TOGGLE_COUNT, len(toggles))
        for index, parameter in enumerate(toggles):
            self._send_cc(CC_TOGGLE + index, 127 if parameter.value > parameter.min else 0)
        self._send_text(TEXT_DEVICE, device.name if device is not None else '')
        for index in range(8):
            self._send_text(TEXT_PARAM_NAME + index, parameters[index].name if index < len(parameters) else '')
        for index in range(3):
            self._send_text(TEXT_TOGGLE_NAME + index, toggles[index].name if index < len(toggles) else '')
        bank = (device, self._device_bank)
        if bank != self._text_bank or time.time() - self._text_at >= TEXT_VALUE_S:   # (another device or bank: now)
            self._text_bank = bank
            self._text_at = time.time()
            for index in range(8):
                self._send_text(TEXT_PARAM_VALUE + index,
                                self._value_text(parameters[index]) if index < len(parameters) else '')

        for row in range(SCENES):
            for column in range(TRACKS):
                self._send_cc(CC_CLIP + row * TRACKS + column, self._clip_state(self._slot(row, column)))
        controls = (self._scene_is_on(self._active_row),
                    selected.can_be_armed and selected.arm,
                    6 in self._pads,
                    7 in self._pads,
                    self._scene_is_on(self._active_row + 1),
                    song.is_playing,
                    song.record_mode,
                    15 in self._pads)
        for index, on in enumerate(controls):
            self._send_cc(CC_CONTROL + index, STATE_ON if on else STATE_READY)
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
