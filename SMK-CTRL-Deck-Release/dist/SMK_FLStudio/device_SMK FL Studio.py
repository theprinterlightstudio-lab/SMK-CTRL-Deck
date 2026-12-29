# name=SMK FL Studio
# SPDX-License-Identifier: GPL-3.0-only
# ARBI MIDI's FL STUDIO mode (GLOBE + pad 5) on the SMK-37: this script decides what the SMK's knobs, pads, buttons and
# screen do; the firmware (firmware/arbi_midi/am_flstudio.c) draws it. It lives on the SMK's THIRD port (ARBI MACKIE);
# the keys play on their own port, as any keyboard in FL Studio.
#
# SMK -> FL: SysEx F0 7D 53 46 01 <version> <flag> F7 every second (flag 0 alive, 1 send all of it, 3 mode left);
#   note 0x9F: a pad (velocity 0: let go); CC 0xBF: 1-6 the keybed's scale (root, mask low 7, mask high 5, octave + 3,
#   on: 1 scale 2 chord 4 arp, -), 7 the pedal, 16-23 knobs (64 + steps), 32-35 faders, 64-81 buttons.
# FL -> SMK: SysEx F0 7D 53 46 02 then records <type> <length> <bytes>.. F7 (R_* below); CC 0xBF 1: the step playing.
import channels
import device
import general
import midi
import mixer
import patterns
import plugins
import transport
import utils

VERSION = 1
HEAD = [0xF0, 0x7D, 0x53, 0x46, 0x02]
FRAME_MAX = 116                 # bytes of records in one SysEx (the SMK takes 128)
FRAMES_PER_IDLE = 2             # OnIdle: about every 20 ms

R_HELLO, R_PAGE, R_KNOB, R_PAD, R_CHIP, R_STRIP, R_GRID, R_FOOT, R_POS, R_METER, R_LEDS = range(1, 12)

CHANNELS, STEPS, DRUMS, PATTERNS, PLUGIN, MIXER = range(6)
PAGES = 6
TITLES = ("CHANNELS", "STEPS", "DRUMS", "PATTERNS", "PLUGIN", "MIXER")

# the SMK's buttons (am_core.h AM_B_*)
B_KNOB, B_FADER, B_LEFT, B_RIGHT, B_OCTDN, B_OCTUP = range(6)
B_GLOBE, B_BT, B_PATCH, B_PARA, B_FX, B_SEQ, B_PLAY, B_REC = 10, 11, 12, 13, 14, 15, 16, 17
CHIP_BTN = (B_PATCH, B_PARA, B_FX, B_SEQ)       # the 4 boxes at the foot of the screen, left to right

K_MID, K_DIM, K_BLUE = 1, 2, 4                  # a knob's flags
P_SEL, P_LED, P_OFF, P_DIM = 1, 2, 4, 8         # a pad's: selected, has a mute light, that light is off, LED dim

ORANGE, GREEN, BLUE = 0xFF9A3C, 0x8FE04A, 0x5CC8F0
GREY, DARK = 0x4A565E, 0x343C42
STEP = ((0x59656D, 0xDCE6EC), (0x7C5557, 0xFFC4B8))     # beats 1 3 / 2 4: off, on
WHITE_KEY, BLACK_KEY = 0xDDE3E6, 0x2A3136
NOTES = ("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")

# step settings: name, FL's number, lowest, highest, usual, steps a detent
PARAMS = (("PITCH", 0, 0, 127, 60, 1), ("VELO", 1, 0, 127, 100, 2), ("FINE", 3, 0, 240, 120, 2), ("PAN", 4, 0, 128, 64, 2),
          ("MOD X", 5, 0, 127, 64, 2), ("MOD Y", 6, 0, 127, 64, 2), ("SHIFT", 7, 0, 24, 0, 1), ("RELEASE", 2, 0, 127, 64, 2))
FPN_SEMITONE, FPN_PRESET = 2, 6
FPT_SAVE, FPT_TAP, FPT_METRONOME = 92, 106, 110
FPT_MARKER = getattr(midi, "FPT_AddMarker", 33)
HOLD_TICKS = 15                 # about 0.3 s: a lit step held this long stays on when let go
CLEAR_TICKS = 125               # about 2.5 s to press CLEAR again
FX_SLOTS = 10


def clamp(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


def ascii7(s, n):
    """Text for the SMK's font: plain letters, at most n."""
    out = [ord(c) if 32 <= ord(c) < 127 or c == "\x01" else 63 for c in str(s)]
    return out[:n]


def wrap(s):
    """A name for a pad: 2 lines of 5 letters at most, a space between them."""
    w = str(s).replace("_", " ").replace("-", " ").split()
    if not w:
        return ""
    if len(w) == 1:
        return w[0][:5]
    return w[0][:5] + " " + w[1][:5]


def rgb(color):
    """FL's colour number as 0xRRGGBB (FL's own utils knows its order)."""
    r, g, b = utils.ColorToRGB(int(color) & 0xFFFFFF)
    return (r & 255) << 16 | (g & 255) << 8 | (b & 255)


def soften(c):
    """A colour the white letters on it can be read on."""
    r, g, b = c >> 16, c >> 8 & 255, c & 255
    top = max(r, g, b)
    if top > 190:
        r, g, b = (x * 190 // top for x in (r, g, b))
    elif top < 70:
        r, g, b = r + 40, g + 46, b + 50
    return r << 16 | g << 8 | b


def led(c):
    """A pad light's colour: purer than the screen's (the lights wash out)."""
    r, g, b = c >> 16, c >> 8 & 255, c & 255
    low = min(r, g, b) * 3 // 4
    return (r - low) << 16 | (g - low) << 8 | (b - low)


def c7(c):
    return [c >> 17 & 127, c >> 9 & 127, c >> 1 & 127]


def attempt(f, default=None):
    """FL's answer, or default where this FL (or this plugin) has none."""
    try:
        return f()
    except Exception:
        return default


class Smk:
    def __init__(self):
        self.page = CHANNELS
        self.heard = -10 ** 6           # ticks: the SMK's last hello
        self.live = False
        self.tick = 0
        self.sent = {}                  # what the SMK shows: (record, index) -> bytes
        self.queue = {}
        self.dirty = True
        self.glob = False
        self.pads = 0                   # pads held, a bit each
        self.playing_pads = {}          # pad -> (channel's global index, note)
        self.mode = "PLAY"              # CHANNELS: PLAY MUTE SOLO SELECT
        self.mix = "MUTE"               # MIXER: MUTE SOLO ARM
        self.mix_pan = False
        self.mix_bank = 0
        self.wide = False
        self.effects = False            # PLUGIN: the mixer track's effects, not the channel's instrument
        self.slot = 0
        self.step_page = 0
        self.cursor = 0                 # the step the knobs set (in the pattern)
        self.press = {}                 # pad -> [tick, was on, a knob turned]
        self.pads_hi = False            # DRUMS: FPC's pads 17-32
        self.par_bank = 0
        self.par_of = None
        self.step_now = 127
        self.kb = {1: 0, 2: 127, 3: 31, 4: 3, 5: 0}
        self.clear_at = -10 ** 6
        self.pats = []

    # ---- to the SMK ----
    def rec(self, kind, index, data):
        """A record: goes out only when it differs from what the SMK has."""
        data = [int(b) & 127 for b in data]
        key = (kind, index)
        if self.sent.get(key) == data:
            self.queue.pop(key, None)
        else:
            self.queue[key] = data

    def flush(self, frames):
        while self.queue and frames:
            frames -= 1
            body = []
            for key in list(self.queue):
                data = self.queue[key]
                if body and len(body) + 2 + len(data) > FRAME_MAX:
                    break
                body += [key[0], len(data)] + data
                self.sent[key] = data
                del self.queue[key]
            device.midiOutSysex(bytes(HEAD + body + [0xF7]))

    def everything(self):
        self.sent.clear()
        self.queue.clear()
        self.step_now = -1
        self.dirty = True

    def text(self, s, n):
        t = ascii7(s, n)
        return [len(t)] + t

    def knob(self, i, name, value="", ratio=0.0, flags=0):
        r = int(clamp(ratio, 0.0, 1.0) * 1000 + 0.5)
        self.rec(R_KNOB, i, [i, flags, r >> 7, r & 127] + self.text(name, 11) + self.text(value, 11))

    def no_knob(self, i):
        self.knob(i, "", "", 0, K_DIM)

    def pad(self, i, name="", color=DARK, flags=0, light=None):
        if light is None:
            light = led(color)
        self.rec(R_PAD, i, [i, flags] + c7(color) + c7(light) + self.text(name, 11))

    def no_pad(self, i):
        self.pad(i, "", DARK, 0, 0)

    def chips(self, names, lit):
        for i in range(4):
            self.rec(R_CHIP, i, [i, 1 if lit[i] else 0] + self.text(names[i], 9))

    def head(self, name):
        self.rec(R_PAGE, 0, [self.page, 1 if self.page == STEPS and self.wide else 0] + self.text(name, 18))

    # ---- what FL has ----
    def channel(self):
        n = channels.channelCount()
        return clamp(channels.selectedChannel(), 0, n - 1) if n > 0 else -1

    def pattern_steps(self):
        return clamp(patterns.getPatternLength(patterns.patternNumber()) * 4, 16, 512)

    def track(self):
        return mixer.trackNumber()

    def last_track(self):
        return mixer.trackCount() - 2           # (the last one is FL's "Current")

    def tempo(self):
        t = float(mixer.getCurrentTempo())
        return t / 1000.0 if t > 1000 else t     # (some versions count thousandths)

    def plugin(self):
        """The plugin the PLUGIN page's knobs turn: (index, slot) or None."""
        if self.effects:
            at = (self.track(), self.slot)
        else:
            at = (self.channel(), -1)
        if at[0] < 0 or not attempt(lambda: plugins.isValid(at[0], at[1]), False):
            return None
        return at

    def drum_note(self, p):
        """DRUMS: pad p's FPC pad and note. The left 4 x 2 the lower half of FPC's 4 x 4, the right one the upper."""
        ch = self.channel()
        row, col = (1 if p < 8 else 0), p & 7
        k = (row + (2 if col >= 4 else 0)) * 4 + (col & 3)
        n = attempt(lambda: plugins.getPadInfo(ch, -1, 0), 0) or 0
        if n > 0:
            k += 16 if self.pads_hi and n > 16 else 0
            note = attempt(lambda: plugins.getPadInfo(ch, -1, 1, k), -1)
            return (k, note) if note is not None and note >= 0 else (k, -1)
        return -1, 36 + k + (16 if self.pads_hi else 0)

    def scale_note(self, p):
        """PLUGIN: pad p's note: the lower row from the root, the upper one going on above (a 7-note scale: an octave up)."""
        mask = self.kb[2] | self.kb[3] << 7
        if not self.kb[5] & 1 or not mask & 0xFFF:
            mask = 0xFFF
        degrees = [i for i in range(12) if mask >> i & 1]
        k = (p & 7) + (0 if p >= 8 else 7 if len(degrees) == 7 else 8)
        note = 60 + (self.kb[4] - 3) * 12 + self.kb[1] + degrees[k % len(degrees)] + 12 * (k // len(degrees))
        return note if 0 <= note <= 127 else -1

    # ---- the pages ----
    def draw(self):
        ch = self.channel()
        name = channels.getChannelName(ch) if ch >= 0 else "NO CHANNEL"
        if self.page == CHANNELS:
            self.head(name)
            self.draw_channels(ch)
        elif self.page == STEPS:
            self.head(name)
            self.draw_steps(ch)
        elif self.page == DRUMS:
            self.head(name)
            self.draw_drums(ch)
        elif self.page == PATTERNS:
            self.head(patterns.getPatternName(patterns.patternNumber()))
            self.draw_patterns()
        elif self.page == PLUGIN:
            self.draw_plugin(ch, name)
        else:
            self.head(mixer.getTrackName(self.track()))
            self.draw_mixer()
        self.leds()

    def bank(self, ch):
        return max(ch, 0) // 16 * 16

    def knob_channels(self, ch):
        return max(ch, 0) // 8 * 8                       # K1-K8: the 8 channels the selected one is in

    def draw_channels(self, ch):
        n, first, kfirst = channels.channelCount(), self.bank(ch), self.knob_channels(ch)
        for i in range(8):
            c = kfirst + i
            if c < n:
                v = channels.getChannelVolume(c)
                self.knob(i, channels.getChannelName(c), "%d %%" % round(v * 100), v)
            else:
                self.no_knob(i)
        for i in range(16):
            c = first + i
            if c < n:
                col = soften(rgb(channels.getChannelColor(c)))
                off = bool(channels.isChannelMuted(c))
                self.pad(i, wrap(channels.getChannelName(c)), col, P_LED | (P_OFF if off else 0) | (P_SEL if c == ch else 0) |
                         (P_DIM if off else 0), 0xFFFFFF if c == ch else None)
            else:
                self.no_pad(i)
        names = ("PLAY", "MUTE", "SOLO", "SELECT")
        self.chips(names, [m == self.mode for m in names])

    def step_first(self):
        self.step_page = clamp(self.step_page, 0, (self.pattern_steps() - 1) // 16)
        return self.step_page * 16

    def step_value(self, ch, step, k):
        """A setting of a step that is on, or None."""
        if ch < 0 or not channels.getGridBit(ch, step):
            return None
        name, par, lo, hi, usual, _ = PARAMS[k]
        v = attempt(lambda: channels.getCurrentStepParam(ch, step, par))
        return usual if v is None or v < 0 else v

    def param_top(self, k):
        if PARAMS[k][1] == 7:                           # SHIFT: a step's length in ticks
            return max(1, (attempt(general.getRecPPQ, 96) or 96) // 4 - 1)
        return PARAMS[k][3]

    def draw_steps(self, ch):
        first = self.step_first()
        for k in range(8):
            name, par, lo, hi, usual, _ = PARAMS[k]
            v = self.step_value(ch, self.cursor, k)
            if v is None:
                self.knob(k, name, "--", 0, K_DIM)
                continue
            mid = par in (3, 4)
            if par == 0:
                t = NOTES[v % 12] + str(v // 12)
            elif par == 3:
                t = "%+d ct" % ((v - 120) * 10) if v != 120 else "0 ct"
            elif par == 4:
                t = "C" if v == 64 else ("L%d" % ((64 - v) * 100 // 64) if v < 64 else "R%d" % ((v - 64) * 100 // 64))
            else:
                t = str(v)
            self.knob(k, name, t, (v - lo) / float(self.param_top(k) - lo), (K_MID | K_BLUE) if mid else 0)
        color = soften(rgb(channels.getChannelColor(ch))) if ch >= 0 else GREY
        for i in range(16):
            on = ch >= 0 and bool(channels.getGridBit(ch, first + i))
            beat = i >> 2 & 1
            self.pad(i, str(first + i + 1), STEP[beat][1 if on else 0], (P_SEL if first + i == self.cursor else 0) |
                     (0 if on else P_DIM), led(color) if on else (0x50505A if beat else 0x30303A))
        n, base = channels.channelCount(), max(ch, 0) // 4 * 4
        if self.wide:
            for r in range(4):
                c = base + r
                if c >= n:
                    self.rec(R_GRID, r, [r, 0, 127] + c7(DARK) + [0, 0, 0, 0])
                    continue
                bits = 0
                for i in range(16):
                    bits |= (1 if channels.getGridBit(c, first + i) else 0) << i
                cur = self.cursor - first if c == ch and 0 <= self.cursor - first < 16 else 127
                self.rec(R_GRID, r, [r, 1 if c == ch else 0, cur] + c7(soften(rgb(channels.getChannelColor(c)))) +
                         [bits & 127, bits >> 7 & 127, bits >> 14] + self.text(channels.getChannelName(c), 7))
        pages = (self.pattern_steps() + 15) // 16
        shown = self.step_page // 4 * 4
        note = "CH %d - %d" % (base + 1, min(base + 4, max(n, 1))) if self.wide else "STEP %d" % (self.cursor + 1)
        self.rec(R_FOOT, 0, [self.step_page - shown, shown, min(4, pages - shown)] + self.text(note, 11))

    def draw_drums(self, ch):
        if ch < 0:
            for i in range(8):
                self.no_knob(i)
            for i in range(16):
                self.no_pad(i)
        else:
            v, p = channels.getChannelVolume(ch), channels.getChannelPan(ch)
            self.knob(0, "VOLUME", "%d %%" % round(v * 100), v)
            self.knob(1, "PAN", self.pan_text(p), (p + 1) / 2.0, K_MID | K_BLUE)
            t = attempt(lambda: channels.getChannelPitch(ch), 0.0) or 0.0
            self.knob(2, "PITCH", "%d %%" % round(t * 100), (t + 1) / 2.0, K_MID | K_BLUE)
            fx = channels.getTargetFxTrack(ch)
            self.knob(3, "MIX TRK", str(fx) if fx else "MASTER", fx / float(max(1, self.last_track())))
            self.no_knob(4)
            n = channels.channelCount()
            self.knob(5, "CHAN", str(channels.getChannelName(ch))[:6], ch / float(max(1, n - 1)))
            preset = attempt(lambda: plugins.getName(ch, -1, FPN_PRESET), "") or "--"
            self.knob(6, "PRESET", preset[:6], 0)
            self.tempo_knob(7)
            base = soften(rgb(channels.getChannelColor(ch)))
            for i in range(16):
                k, note = self.drum_note(i)
                if note < 0:
                    self.no_pad(i)
                    continue
                name = attempt(lambda: plugins.getName(ch, -1, FPN_SEMITONE, note), "") or NOTES[note % 12] + str(note // 12)
                col = attempt(lambda: plugins.getPadInfo(ch, -1, 2, k), None) if k >= 0 else None
                col = soften(rgb(col)) if col else base
                self.pad(i, wrap(name), col, P_SEL if self.pads >> i & 1 else 0, 0xFFFFFF if self.pads >> i & 1 else None)
        self.chips(("PLAY", "PRESET <", "PRESET >", "16 MORE"), (True, False, False, self.pads_hi))

    def pan_text(self, p):
        v = int(round(p * 100))
        return "C" if v == 0 else "L%d" % -v if v < 0 else "R%d" % v

    def tempo_knob(self, i):
        t = self.tempo()
        self.knob(i, "TEMPO", "%.1f" % t, (t - 40) / 200.0)

    def pattern_list(self):
        """The patterns in use (and the one shown), in order."""
        now, want, out = patterns.patternNumber(), patterns.patternCount(), []
        top = attempt(patterns.patternMax, 999) or 999
        found = 0
        for i in range(1, top + 1):
            used = not attempt(lambda: patterns.isPatternDefault(i), i > want)
            found += 1 if used else 0
            if used or i == now:
                out.append(i)
            if found >= want and i >= now:
                break
        return out

    def draw_patterns(self):
        now = patterns.patternNumber()
        first = (self.pats.index(now) if now in self.pats else 0) // 16 * 16
        self.scrub_knob()
        self.knob(1, "PATTERN", str(now), (now - 1) / float(max(1, len(self.pats))))
        self.knob(2, "MARKER", "< >", 0.5)
        self.tempo_knob(3)
        for i in range(4, 8):
            self.no_knob(i)
        for i in range(16):
            k = first + i
            if k < len(self.pats):
                n = self.pats[k]
                self.pad(i, wrap(patterns.getPatternName(n)), soften(rgb(patterns.getPatternColor(n))), P_SEL if n == now else 0,
                         0xFFFFFF if n == now else None)
            elif k == len(self.pats):
                self.pad(i, "+", GREY, P_DIM, 0x606060)
            else:
                self.no_pad(i)
        song = transport.getLoopMode() == 1
        asked = self.tick - self.clear_at < CLEAR_TICKS
        self.chips(("PATTERN", "SONG", "CLONE", "CLEAR ?" if asked else "CLEAR"), (not song, song, False, asked))
        self.position()

    def scrub_knob(self):
        t = str(transport.getSongPosHint())
        self.knob(0, "SCRUB", t[:t.rfind(":")] if t.count(":") > 1 else t, attempt(transport.getSongPos, 0.0) or 0.0)

    def position(self):
        now = patterns.patternNumber()
        beats = patterns.getPatternLength(now)
        bars = "%d BAR%s" % (beats // 4, "" if beats == 4 else "S") if beats % 4 == 0 else "%d BEATS" % beats
        at = attempt(transport.getSongPos, 0.0) or 0.0
        self.rec(R_POS, 0, [int(clamp(at, 0, 1) * 127)] + self.text("PATTERN %d" % now, 12) + self.text(bars, 9) +
                 self.text(transport.getSongPosHint(), 11))

    def draw_plugin(self, ch, name):
        at = self.plugin()
        if at != self.par_of:
            self.par_of, self.par_bank = at, 0
        if self.effects:
            tr = self.track()
            title = attempt(lambda: plugins.getPluginName(tr, self.slot), "") if at else mixer.getTrackName(tr)
            self.head(title or mixer.getTrackName(tr))
        else:
            self.head((attempt(lambda: plugins.getPluginName(ch), "") if at else "") or name)
        self.draw_params(at, ch)
        if self.effects:
            for i in range(16):
                if i >= FX_SLOTS:
                    self.no_pad(i)
                    continue
                there = attempt(lambda: plugins.isValid(tr, i), False)
                pn = attempt(lambda: plugins.getPluginName(tr, i), "") if there else ""
                self.pad(i, wrap(pn) if there else str(i + 1), 0x7D5AA6 if there else DARK, P_SEL if i == self.slot else 0,
                         (0xFFFFFF if i == self.slot else 0x7A20FF) if there else (0x303030 if i == self.slot else 0))
            self.chips(("INSTR", "PRESET <", "PRESET >", "NEXT 8"), (False, False, False, False))
            return
        for i in range(16):
            n = self.scale_note(i)
            if n < 0:
                self.no_pad(i)
                continue
            root, black = (n - self.kb[1]) % 12 == 0, "#" in NOTES[n % 12]
            held = self.pads >> i & 1
            self.pad(i, NOTES[n % 12] + str(n // 12), GREEN if held else ORANGE if root else BLACK_KEY if black else WHITE_KEY, 0,
                     0x00FF50 if held else 0xFF5000 if root else 0x202028 if black else 0x606060)
        # (the first box: the keybed's scale; the SMK writes its name there)
        self.chips(("\x01", "SCALE", "CHORD", "ARP"), (self.kb[5] & 1, self.kb[5] & 1, self.kb[5] & 2, self.kb[5] & 4))

    def draw_params(self, at, ch):
        if at is None:
            if self.effects or ch < 0:
                for i in range(8):
                    self.no_knob(i)
                return
            v, p = channels.getChannelVolume(ch), channels.getChannelPan(ch)       # (a sample: no plugin)
            self.knob(0, "VOLUME", "%d %%" % round(v * 100), v)
            self.knob(1, "PAN", self.pan_text(p), (p + 1) / 2.0, K_MID | K_BLUE)
            for i in range(2, 8):
                self.no_knob(i)
            return
        n = attempt(lambda: plugins.getParamCount(at[0], at[1]), 0) or 0
        self.par_bank = clamp(self.par_bank, 0, max(0, (n - 1) // 8))
        for i in range(8):
            k = self.par_bank * 8 + i
            name = attempt(lambda: plugins.getParamName(k, at[0], at[1]), "") if k < n else ""
            if not name:
                self.no_knob(i)
                continue
            v = attempt(lambda: plugins.getParamValue(k, at[0], at[1]), 0.0) or 0.0
            t = attempt(lambda: plugins.getParamValueString(k, at[0], at[1]), "") or "%d %%" % round(v * 100)
            self.knob(i, name, t, v)

    def draw_mixer(self):
        now, last = self.track(), self.last_track()
        for i in range(8):
            t = self.mix_bank * 8 + 1 + i
            self.no_knob(i)
            if t > last:
                self.rec(R_STRIP, i, [i, 2] + c7(DARK) + [64, 0, 0, 0])
                self.no_pad(i)
                self.no_pad(8 + i)
                continue
            col = soften(rgb(mixer.getTrackColor(t)))
            vol, pan = mixer.getTrackVolume(t), mixer.getTrackPan(t)
            if self.mix_pan:
                val = self.pan_text(pan)
            else:
                db = mixer.getTrackVolume(t, 1)
                val = "-INF" if vol <= 0 or db < -99 else "%.1f" % db if abs(db) < 10 else "%d" % round(db)
                val = "0.0" if val == "-0.0" else val
            self.rec(R_STRIP, i, [i, 1 if t == now else 0] + c7(col) + [int((pan + 1) * 63.5), int(clamp(vol, 0, 1) * 127)] +
                     self.text(mixer.getTrackName(t).replace("Insert ", "Ins "), 6) + self.text(val, 5))
            self.pad(i, str(t), col, P_SEL if t == now else 0, 0xFFFFFF if t == now else None)
            if self.mix == "MUTE":
                on = not mixer.isTrackMuted(t)
                self.pad(8 + i, "ON" if on else "OFF", GREEN if on else 0x3A444B, 0, 0x00C030 if on else 0)
            elif self.mix == "SOLO":
                on = bool(mixer.isTrackSolo(t))
                self.pad(8 + i, "S", 0xFFD23C if on else 0x3A444B, 0, 0xFFB000 if on else 0x141000)
            else:
                on = bool(mixer.isTrackArmed(t))
                self.pad(8 + i, "REC", 0xE04038 if on else 0x3A444B, 0, 0xFF0000 if on else 0x180000)
        self.chips(("PAN" if self.mix_pan else "VOLUME", "MUTE", "SOLO", "ARM"),
                   (True, self.mix == "MUTE", self.mix == "SOLO", self.mix == "ARM"))

    def meters(self):
        out, last = [], self.last_track()
        for i in range(8):
            t = self.mix_bank * 8 + 1 + i
            for side in (0, 1):
                p = mixer.getTrackPeaks(t, side) if t <= last else 0
                out.append(int(clamp(max(p, 0) ** 0.5 * 0.88, 0, 1) * 127))
        self.rec(R_METER, 0, out)

    def leds(self):
        bits = 0
        if transport.isPlaying():
            bits |= 1 << B_PLAY
        if transport.isRecording():
            bits |= 1 << B_REC
        lit = {CHANNELS: (None, "MUTE", "SOLO", "SELECT"), MIXER: (None, "MUTE", "SOLO", "ARM")}.get(self.page)
        if lit:
            m = self.mode if self.page == CHANNELS else self.mix
            for i in range(4):
                if lit[i] == m:
                    bits |= 1 << CHIP_BTN[i]
        if (self.page == STEPS and self.wide) or (self.page == PLUGIN and self.effects):
            bits |= 1 << B_BT
        self.rec(R_LEDS, 0, [bits & 127, bits >> 7 & 127, bits >> 14 & 127])

    # ---- from the SMK ----
    def sysex(self, b):
        if len(b) < 8 or list(b[:5]) != [0xF0, 0x7D, 0x53, 0x46, 0x01]:
            return False
        if b[6] == 3:
            self.leave()
            return True
        if b[6] == 1 or not self.live:
            self.everything()
        self.live = True
        self.heard = self.tick
        device.midiOutSysex(bytes(HEAD + [R_HELLO, 1, VERSION, 0xF7]))
        return True

    def leave(self):
        self.live = False
        for p in list(self.playing_pads):
            self.note_off(p)
        self.pads = 0
        self.press.clear()
        self.queue.clear()

    def short(self, status, d1, d2):
        if status in (0x9F, 0x8F) and d1 < 16:
            on = status == 0x9F and d2 > 0
            self.pads = self.pads | 1 << d1 if on else self.pads & ~(1 << d1)
            if on:
                self.pad_down(d1, d2)
            else:
                self.pad_up(d1)
        elif status == 0xBF:
            if 1 <= d1 <= 5:
                self.kb[d1] = d2
            elif d1 == 7:
                self.pedal(d2)
            elif 16 <= d1 < 24 and d2 != 64:
                self.turn(d1 - 16, d2 - 64)
            elif 32 <= d1 < 36:
                t = self.mix_bank * 8 + 1 + d1 - 32
                if t <= self.last_track():
                    mixer.setTrackVolume(t, d2 / 127.0, 2)      # (2: as FL's "pickup" setting says)
            elif 64 <= d1 < 82:
                self.button(d1 - 64, d2 > 0)
        else:
            return
        self.dirty = True

    def note_on(self, p, ch, note, vel):
        g = channels.getChannelIndex(ch)
        self.note_off(p)
        channels.midiNoteOn(g, note, vel)
        self.playing_pads[p] = (g, note)

    def note_off(self, p):
        was = self.playing_pads.pop(p, None)
        if was:
            channels.midiNoteOn(was[0], was[1], 0)

    def pad_down(self, p, vel):
        ch, n = self.channel(), channels.channelCount()
        if self.page == CHANNELS:
            c = self.bank(ch) + p
            if c >= n:
                return
            if self.mode == "MUTE":
                channels.muteChannel(c)
            elif self.mode == "SOLO":
                channels.soloChannel(c)
            else:
                channels.selectOneChannel(c)
                if self.mode == "PLAY":
                    self.note_on(p, c, 60, vel)
        elif self.page == STEPS and ch >= 0:
            step = self.step_first() + p
            was = bool(channels.getGridBit(ch, step))
            self.cursor = step
            if not was:
                channels.setGridBit(ch, step, 1)
            self.press[p] = [self.tick, was, False, ch, step]
        elif self.page == DRUMS and ch >= 0:
            note = self.drum_note(p)[1]
            if note >= 0:
                self.note_on(p, ch, note, vel)
        elif self.page == PATTERNS:
            now = patterns.patternNumber()
            k = (self.pats.index(now) if now in self.pats else 0) // 16 * 16 + p
            if k < len(self.pats):
                patterns.jumpToPattern(self.pats[k])
            elif k == len(self.pats):
                self.new_pattern()
        elif self.page == PLUGIN and self.effects:
            if p < FX_SLOTS:
                self.slot = p
        elif self.page == PLUGIN and ch >= 0:
            note = self.scale_note(p)
            if note >= 0:
                self.note_on(p, ch, note, vel)
        elif self.page == MIXER:
            t = self.mix_bank * 8 + 1 + (p & 7)
            if t > self.last_track():
                return
            if p < 8:
                self.select_track(t)
            elif self.mix == "MUTE":
                mixer.muteTrack(t)
            elif self.mix == "SOLO":
                mixer.soloTrack(t)
            else:
                mixer.armTrack(t)

    def pad_up(self, p):
        self.note_off(p)
        was = self.press.pop(p, None)
        # a step that was on: tapped it goes off; held, or a knob turned meanwhile, it stays
        if was and was[1] and not was[2] and self.tick - was[0] < HOLD_TICKS and was[3] < channels.channelCount():
            channels.setGridBit(was[3], was[4], 0)

    def new_pattern(self):
        if attempt(lambda: patterns.isPatternDefault(patterns.patternNumber()), False):
            return                                      # (the one shown is still empty: it is the new one)
        for i in range(1, (attempt(patterns.patternMax, 999) or 999) + 1):
            if i not in self.pats:
                patterns.jumpToPattern(i)
                return

    def select_track(self, t):
        if hasattr(mixer, "setActiveTrack"):
            mixer.setActiveTrack(t)
        else:
            mixer.setTrackNumber(t)

    def turn(self, k, d):
        ch, n = self.channel(), channels.channelCount()
        if self.page == CHANNELS:
            c = self.knob_channels(ch) + k
            if c < n:
                channels.setChannelVolume(c, clamp(channels.getChannelVolume(c) + d / 100.0, 0.0, 1.0))
        elif self.page == STEPS:
            v = self.step_value(ch, self.cursor, k)
            for held in self.press.values():
                held[2] = True
            if v is not None:
                name, par, lo, hi, usual, by = PARAMS[k]
                v = clamp(v + d * by, lo, self.param_top(k))
                channels.setStepParameterByIndex(ch, patterns.patternNumber(), self.cursor, par, v)
        elif self.page == DRUMS and ch >= 0:
            if k == 0:
                channels.setChannelVolume(ch, clamp(channels.getChannelVolume(ch) + d / 100.0, 0.0, 1.0))
            elif k == 1:
                channels.setChannelPan(ch, clamp(channels.getChannelPan(ch) + d / 50.0, -1.0, 1.0))
            elif k == 2:
                channels.setChannelPitch(ch, clamp(channels.getChannelPitch(ch) + d / 50.0, -1.0, 1.0))
            elif k == 3:
                channels.setTargetFxTrack(ch, clamp(channels.getTargetFxTrack(ch) + d, 0, self.last_track()))
            elif k == 5:
                self.move_channel(1 if d > 0 else -1)
            elif k == 6:
                self.preset((ch, -1), d > 0)
            elif k == 7:
                self.set_tempo(d)
        elif self.page == PATTERNS:
            if k == 0:                                  # SCRUB: a step at a time
                ticks = max(1, (attempt(general.getRecPPQ, 96) or 96) // 4)
                transport.setSongPos(max(0, transport.getSongPos(2) + d * ticks), 2)
            elif k == 1:
                self.move_pattern(1 if d > 0 else -1)
            elif k == 2:
                transport.markerJumpJog(1 if d > 0 else -1)
            elif k == 3:
                self.set_tempo(d)
        elif self.page == PLUGIN:
            at = self.plugin()
            if at is None:
                if ch >= 0 and not self.effects and k == 0:
                    channels.setChannelVolume(ch, clamp(channels.getChannelVolume(ch) + d / 100.0, 0.0, 1.0))
                elif ch >= 0 and not self.effects and k == 1:
                    channels.setChannelPan(ch, clamp(channels.getChannelPan(ch) + d / 50.0, -1.0, 1.0))
                return
            i = self.par_bank * 8 + k
            if i < plugins.getParamCount(at[0], at[1]) and plugins.getParamName(i, at[0], at[1]):
                v = clamp(plugins.getParamValue(i, at[0], at[1]) + d / 100.0, 0.0, 1.0)
                plugins.setParamValue(v, i, at[0], at[1])
        elif self.page == MIXER:
            t = self.mix_bank * 8 + 1 + k
            if t > self.last_track():
                return
            if self.mix_pan:
                mixer.setTrackPan(t, clamp(mixer.getTrackPan(t) + d / 50.0, -1.0, 1.0))
            else:
                mixer.setTrackVolume(t, clamp(mixer.getTrackVolume(t) + d / 100.0, 0.0, 1.0))

    def set_tempo(self, d):
        t = clamp(round(self.tempo()) + d, 10, 522)
        if hasattr(mixer, "setCurrentTempo"):
            raw = float(mixer.getCurrentTempo())
            mixer.setCurrentTempo(t * 1000 if raw > 1000 else t)
        else:
            general.processRECEvent(midi.REC_Tempo, int(t * 1000), midi.REC_Control | midi.REC_UpdateControl)

    def preset(self, at, up):
        if at and attempt(lambda: plugins.isValid(at[0], at[1]), False):
            (plugins.nextPreset if up else plugins.prevPreset)(at[0], at[1])

    def move_channel(self, d):
        ch, n = self.channel(), channels.channelCount()
        if n > 0 and 0 <= ch + d < n:
            channels.selectOneChannel(ch + d)

    def move_pattern(self, d):
        now = patterns.patternNumber()
        k = (self.pats.index(now) if now in self.pats else 0) + d
        if 0 <= k < len(self.pats):
            patterns.jumpToPattern(self.pats[k])

    def move_mix_bank(self, d):
        self.mix_bank = clamp(self.mix_bank + d, 0, max(0, (self.last_track() - 1) // 8))

    def go(self, page):
        for p in list(self.playing_pads):
            self.note_off(p)
        self.press.clear()
        self.page = page % PAGES
        if self.page == MIXER:
            self.follow_track()

    def follow_track(self):
        t = self.track()
        if 1 <= t <= self.last_track():
            self.mix_bank = (t - 1) // 8

    def button(self, b, on):
        if b == B_GLOBE:
            self.glob = on
            return
        if not on:
            return
        ch = self.channel()
        if b == B_KNOB:
            self.go(self.page - 1)
        elif b == B_FADER:
            self.go(self.page + 1)
        elif b in (B_LEFT, B_RIGHT):
            d = 1 if b == B_RIGHT else -1
            if self.page == PLUGIN and self.glob:
                self.par_bank = max(0, self.par_bank + d)
            elif self.page == MIXER and self.glob:
                self.move_mix_bank(d)
            elif self.page == MIXER or (self.page == PLUGIN and self.effects):
                t = self.track() + d
                if 0 <= t <= self.last_track():
                    self.select_track(t)
                    self.follow_track()
            elif self.page == PATTERNS:
                self.move_pattern(d)
            else:
                self.move_channel(d)
        elif b in (B_OCTDN, B_OCTUP):
            d = 1 if b == B_OCTUP else -1
            if self.page == STEPS:
                self.step_page = clamp(self.step_page + d, 0, (self.pattern_steps() - 1) // 16)
            elif self.page == CHANNELS:
                n, c = channels.channelCount(), self.bank(ch) + 16 * d
                if 0 <= c < n:
                    channels.selectOneChannel(c)
        elif b == B_BT:
            if self.page == STEPS:
                self.wide = not self.wide
            elif self.page == PLUGIN:
                self.effects = not self.effects
            else:
                transport.globalTransport(FPT_TAP, 1)
        elif b == B_PLAY:
            if self.glob:
                transport.setLoopMode()
            elif transport.isPlaying():
                transport.stop()
            else:
                transport.start()
        elif b == B_REC:
            if self.glob:
                transport.globalTransport(FPT_METRONOME, 1)
            else:
                transport.record()
        elif b in CHIP_BTN:
            self.chip(CHIP_BTN.index(b), ch)

    def chip(self, i, ch):
        if self.page == CHANNELS:
            want = ("PLAY", "MUTE", "SOLO", "SELECT")[i]
            self.mode = "PLAY" if self.mode == want else want
        elif self.page == DRUMS:
            if i in (1, 2):
                self.preset((ch, -1), i == 2)
            elif i == 3:
                self.pads_hi = not self.pads_hi
        elif self.page == PATTERNS:
            song = transport.getLoopMode() == 1
            if i == 0 and song or i == 1 and not song:
                transport.setLoopMode()
            elif i == 2:
                patterns.clonePattern()
            elif i == 3:
                if self.tick - self.clear_at < CLEAR_TICKS:
                    self.clear_at = -10 ** 6
                    self.clear_steps()
                else:
                    self.clear_at = self.tick           # (asks: CLEAR ? - pressed again it does)
        elif self.page == PLUGIN and self.effects:
            if i == 0:
                self.effects = False
            elif i in (1, 2):
                self.preset(self.plugin(), i == 2)
            else:
                at = self.plugin()
                n = plugins.getParamCount(at[0], at[1]) if at else 0
                self.par_bank = self.par_bank + 1 if (self.par_bank + 1) * 8 < n else 0
        elif self.page == MIXER:
            if i == 0:
                self.mix_pan = not self.mix_pan
            else:
                self.mix = ("MUTE", "SOLO", "ARM")[i - 1]

    def clear_steps(self):
        """The pattern's steps off (every channel). Piano roll notes stay."""
        attempt(lambda: general.saveUndo("SMK: clear steps", 1))
        steps = self.pattern_steps()
        for c in range(channels.channelCount()):
            for s in range(steps):
                if channels.getGridBit(c, s):
                    channels.setGridBit(c, s, 0)

    def pedal(self, f):
        """DAW PEDAL's function (am_proto_mcu.c AM_DP_*), pressed."""
        if f == 1:
            transport.stop() if transport.isPlaying() else transport.start()
        elif f == 2:
            transport.start()
        elif f == 3:
            transport.stop()
        elif f == 4:
            transport.record()
        elif f == 5:
            transport.setLoopMode()
        elif f == 6:
            transport.globalTransport(FPT_MARKER, 1)
        elif f == 7:
            transport.globalTransport(FPT_METRONOME, 1)
        elif f == 8:
            general.undoUp()
        elif f == 9:
            transport.globalTransport(FPT_SAVE, 1)

    # ---- time ----
    def play_step(self):
        """The step playing among the 16 shown, or 127."""
        if self.page != STEPS or not transport.isPlaying() or transport.getLoopMode() == 1:
            return 127
        s = mixer.getSongStepPos() % self.pattern_steps() - self.step_page * 16
        return s if 0 <= s < 16 else 127

    def idle(self):
        self.tick += 1
        if not self.live:
            return
        if self.tick - self.heard > 200:                # (4 s without the SMK's hello)
            self.leave()
            return
        if self.page == PATTERNS and (self.dirty or self.tick % 50 == 0):
            self.pats = self.pattern_list()
        if self.dirty or self.tick % 25 == 0:           # (what FL does not tell of: looked at twice a second)
            self.dirty = False
            self.draw()
        elif self.page == PATTERNS and self.tick % 3 == 0:
            self.position()
        if self.page == MIXER and self.tick % 2 == 0:
            self.meters()
        s = self.play_step()
        if s != self.step_now:
            self.step_now = s
            device.midiOutMsg(0xBF | 1 << 8 | s << 16)
        self.flush(FRAMES_PER_IDLE)


smk = Smk()


def OnInit():
    smk.everything()


def OnDeInit():
    smk.leave()


def OnSysEx(event):
    if event.sysex and smk.sysex(event.sysex):
        event.handled = True


def OnMidiMsg(event):
    if event.status & 0x0F == 0x0F and event.status < 0xF0:
        smk.short(event.status, event.data1, event.data2)
        event.handled = True


def OnRefresh(flags):
    smk.dirty = True


def OnIdle():
    smk.idle()
