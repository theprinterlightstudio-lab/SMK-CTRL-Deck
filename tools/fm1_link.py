#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""FM1 REMOTE through the computer: passes the PANEL messages between an SMK-37 (ARBI MIDI) and an FM-1 (ARBI MPE 1),
both on USB. The FM-1 presses the SMK's buttons, keys and detents as its own and sends its screen back; nothing is
installed on it and nothing but PANEL messages is passed. Ctrl+C stops. Needs: pip install python-rtmidi

  python tools/fm1_link.py [--fm1 NAME] [--smk NAME] [--seconds N] [-v]"""
import argparse
import queue
import sys
import time

import rtmidi

PANEL = [0xF0, 0x7D, 0x46, 0x4C, 0x54]
LET_GO = PANEL + [3] + [0] * 6 + [64] * 7 + [0xF7]     # no button, no key, no detent
STREAM_OFF = PANEL + [0, 0xF7]
SECOND_PORTS = ("MIDIIN", "MIDIOUT", "Port 2", "Port 3")


def find(names, want):
    """The index of the device's first port, or None."""
    for index, name in enumerate(names):
        if want.lower() in name.lower() and not any(text in name for text in SECOND_PORTS):
            return index
    return None


class Device:
    """One device's MIDI in and out; received PANEL messages go to `inbox` as (device, message)."""

    def __init__(self, name, inbox):
        self.name = name
        self.inbox = inbox
        self.midi_in = self.midi_out = None
        self.count = 0

    def present(self):
        probe = rtmidi.MidiOut()
        try:
            return find(probe.get_ports(), self.name) is not None
        finally:
            probe.delete()

    def open(self):
        self.midi_in, self.midi_out = rtmidi.MidiIn(queue_size_limit=4096), rtmidi.MidiOut()
        source, target = find(self.midi_in.get_ports(), self.name), find(self.midi_out.get_ports(), self.name)
        if source is None or target is None:
            self.close()
            return False
        try:
            self.midi_in.ignore_types(sysex=False, timing=True, active_sense=True)
            self.midi_in.set_callback(self._received)
            self.midi_in.open_port(source)
            self.midi_out.open_port(target)
        except (rtmidi.SystemError, rtmidi.InvalidUseError) as error:
            print("%s: can not open (%s)" % (self.name, error))
            self.close()
            return False
        return True

    def _received(self, event, _data=None):
        message = event[0]
        if message[:5] == PANEL and message[-1] == 0xF7:
            self.count += 1
            self.inbox.put((self, message))

    def send(self, message):
        try:
            self.midi_out.send_message(message)
            return True
        except Exception as error:                      # (the device unplugged)
            print("%s: %s" % (self.name, error))
            return False

    def close(self):
        for midi in (self.midi_in, self.midi_out):
            if midi is None:
                continue
            try:
                midi.close_port()
                midi.delete()
            except Exception:                           # (WinMM: a message still arriving, or the device unplugged)
                pass
        self.midi_in = self.midi_out = None


def link(smk, fm1, inbox, until, verbose):
    """Pass messages until a device goes or the time is over; False: look for the devices again."""
    looked = time.time()
    while not until or time.time() < until:
        try:
            sender, message = inbox.get(timeout=0.25)
        except queue.Empty:
            sender = None
        if sender is not None:
            if verbose and message[5] != 7 and not (sender is smk and message[5] == 1):
                print("%s  %s" % (sender.name, bytes(message[5:-1]).hex(" ")))
            if not (fm1 if sender is smk else smk).send(message):
                return False
        if time.time() - looked > 2.0:
            looked = time.time()
            if not (smk.present() and fm1.present()):
                return False
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--fm1", default="ARBI MPE 1")
    parser.add_argument("--smk", default="ARBI MIDI")
    parser.add_argument("--seconds", type=float, default=0, help="stop after this long")
    parser.add_argument("-v", action="store_true", help="print what is pressed and turned")
    args = parser.parse_args()
    until = time.time() + args.seconds if args.seconds else 0
    waiting = False
    try:
        while not until or time.time() < until:
            inbox = queue.Queue()
            smk, fm1 = Device(args.smk, inbox), Device(args.fm1, inbox)
            if smk.open() and fm1.open():
                waiting = False
                print("linked: %s <-> %s" % (args.smk, args.fm1), flush=True)
                try:
                    link(smk, fm1, inbox, until, args.v)
                finally:
                    fm1.send(LET_GO)                    # nothing stays pressed on the FM-1
                    fm1.send(STREAM_OFF)
                    time.sleep(0.2)                     # (its last messages arrive before the ports close)
                    print("passed on: %d from the SMK, %d from the FM-1" % (smk.count, fm1.count), flush=True)
            elif not waiting:
                waiting = True
                print("waiting for both devices ...", flush=True)
            smk.close()
            fm1.close()
            if not until or time.time() < until:
                time.sleep(1.0)
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
