// SPDX-License-Identifier: GPL-3.0-only
// SMK CTRL Deck: FM1 REMOTE through this PC. An SMK-37 (ARBI MIDI, FM1 REMOTE) and an FM-1 (ARBI MPE 1), both on USB:
// the SMK's PANEL messages (F0 7D 46 4C 54 op .. F7) go to the FM-1, which presses them as its own buttons, keys and
// knobs, and its screen and lights come back. The SMK's keybed, wheels, pedal, faders and Program Change (MIDI channel
// messages on its port 1) go to the FM-1 too. Opened by itself while both are there; nothing else passes, and nothing at
// all unless the SMK is in FM1 REMOTE. Nothing is installed or set on the FM-1. Built with
// ArbiMouseHelper.cs (build-helper.bat).
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;

namespace ArbiMouseHelper
{
    // what passes (no MIDI calls: the self test runs it)
    class Fm1Filter
    {
        static readonly byte[] HDR = { 0xF0, 0x7D, 0x46, 0x4C, 0x54 };
        public static readonly byte[] LET_GO = { 0xF0, 0x7D, 0x46, 0x4C, 0x54, 3, 0, 0, 0, 0, 0, 0, 64, 64, 64, 64, 64, 64, 64, 0xF7 };
        public static readonly byte[] STREAM_OFF = { 0xF0, 0x7D, 0x46, 0x4C, 0x54, 0, 0xF7 };
        public const int QUIET_MS = 3500;                          // (the SMK says "still here" every second)
        public volatile bool Active;                               // the SMK is in FM1 REMOTE
        int heard;
        public static int Op(byte[] m)
        {
            if (m.Length < 7 || m[m.Length - 1] != 0xF7) return -1;
            for (int i = 0; i < HDR.Length; i++) if (m[i] != HDR[i]) return -1;
            return m[5];
        }
        public bool Passes(bool fromSmk, byte[] m, int now)
        {
            int op = Op(m);
            if (fromSmk) {
                if (op != 0 && op != 1 && op != 3 && op != 4) return false;
                Active = op != 0;
                heard = now;
                return true;
            }
            return Active && (op == 1 || op == 2 || op == 7);
        }
        // the SMK's channel messages (notes, CC, bend, Program Change) while in FM1 REMOTE; a note or pedal let go
        // always passes when its press did
        readonly bool[] held = new bool[16 * 128], pedal = new bool[16];
        public bool PassesShort(uint m)
        {
            uint st = m & 0xF0, ch = m & 15, d1 = m >> 8 & 127, d2 = m >> 16 & 127;
            if ((m & 0xFF) < 0x80 || st == 0xF0) return false;
            bool noteOn = st == 0x90 && d2 > 0, noteOff = st == 0x80 || (st == 0x90 && d2 == 0), ped = st == 0xB0 && d1 == 64;
            uint n = ch * 128 + d1;
            bool pass = Active || (noteOff && held[n]) || (ped && d2 < 64 && pedal[ch]);
            if (!pass) return false;
            if (noteOn) held[n] = true;
            if (noteOff) held[n] = false;
            if (ped) pedal[ch] = d2 >= 64;
            return true;
        }
        public List<uint> Releases()                               // what is still held, let go (the link over)
        {
            List<uint> r = new List<uint>();
            for (uint n = 0; n < held.Length; n++) if (held[n]) r.Add(0x80 | n / 128 | (n % 128) << 8);
            for (uint c = 0; c < 16; c++) if (pedal[c]) r.Add(0xB0 | c | 64 << 8);
            Array.Clear(held, 0, held.Length);
            Array.Clear(pedal, 0, pedal.Length);
            return r;
        }
        public void Tick(int now) { if (Active && now - heard > QUIET_MS) Active = false; }
    }

    class Fm1Link : IDisposable
    {
        const int SMK = 0, FM1 = 1;
        static readonly string[] NAME = { "SMK-37", "FM-1" };
        class Side
        {
            public IntPtr In, Out;
            public List<IntPtr> Bufs = new List<IntPtr>();
            public List<byte> Part = new List<byte>();             // (a SysEx message in more than one buffer)
        }
        readonly Side[] side = { new Side(), new Side() };
        readonly Queue<object[]> q = new Queue<object[]>();
        readonly AutoResetEvent ev = new AutoResetEvent(false);
        readonly Mm.InProc cb;                                     // (kept: the callback must not be collected)
        readonly Fm1Filter filter = new Fm1Filter();
        readonly Thread th, notes;
        readonly Queue<uint> nq = new Queue<uint>();               // the channel messages: their own thread, so a screen
        readonly AutoResetEvent nev = new AutoResetEvent(false);   // on its way to the SMK does not hold a note up
        readonly object fmOut = new object();                      // (the FM-1's output: not closed while a note is sent)
        volatile bool on, quit, broken;
        bool isOpen;
        int nextTry, fmHeard;
        public long ToFm1, ToSmk;                                  // messages passed
        public volatile string State = "off";

        public Fm1Link()
        {
            cb = Callback;
            th = new Thread(Work);
            th.IsBackground = true;
            th.Name = "fm1 link";
            th.Start();
            notes = new Thread(Notes);
            notes.IsBackground = true;
            notes.Priority = ThreadPriority.AboveNormal;
            notes.Name = "fm1 notes";
            notes.Start();
        }
        void Notes()
        {
            while (!quit) {
                nev.WaitOne(250);
                while (true) {
                    uint m;
                    lock (nq) {
                        if (nq.Count == 0) break;
                        m = nq.Dequeue();
                    }
                    lock (fmOut)
                        if (side[FM1].Out != IntPtr.Zero && filter.PassesShort(m) && Mm.midiOutShortMsg(side[FM1].Out, m) == 0) ToFm1++;
                }
            }
        }
        public bool On { get { return on; } }
        public void Set(bool v) { on = v; ev.Set(); }

        public static bool IsFm1(string dev)                       // its first port ("MIDIIN2 (..)": not)
        {
            string d = (dev ?? "").Trim().ToLowerInvariant();
            return d.IndexOf("arbi mpe", StringComparison.Ordinal) >= 0 && !d.StartsWith("midiin") && !d.StartsWith("midiout");
        }
        static int Find(List<string> names, int s)
        {
            for (int i = 0; i < names.Count; i++)
                if (s == SMK ? Ports.SmkPort(names[i]) == 0 : IsFm1(names[i])) return i;
            return -1;
        }
        void Callback(IntPtr h, uint msg, IntPtr inst, IntPtr p1, IntPtr p2)
        {
            if (msg == Mm.MIM_DATA && inst.ToInt32() == SMK) {
                lock (nq) if (nq.Count < 4096) nq.Enqueue((uint)p1.ToInt64());
                nev.Set();
                return;
            }
            if (msg != Mm.MIM_LONGDATA) return;                    // (the FM-1's own notes: not this link's)
            lock (q) q.Enqueue(new object[] { inst.ToInt32(), p1 });
            ev.Set();
        }
        void Work()
        {
            int last = Environment.TickCount - 1000;
            while (!quit) {
                ev.WaitOne(250);
                while (!broken) {
                    object[] m;
                    lock (q) m = q.Count > 0 ? q.Dequeue() : null;
                    if (m == null) break;
                    try { Take((int)m[0], (IntPtr)m[1]); } catch (Exception e) { broken = true; Program.Log("fm1 link: " + e.Message); }
                }
                int now = Environment.TickCount;
                filter.Tick(now);
                if (broken || now - last > 500 || !on) {
                    last = now;
                    try { Reconcile(now); } catch (Exception e) { State = "error: " + e.Message; nextTry = now + 3000; }
                }
            }
            Close();
        }
        void Take(int s, IntPtr hp)
        {
            int n = Marshal.ReadInt32(hp, Mm.REC);
            if (n > 0) {
                Mm.HDR d = (Mm.HDR)Marshal.PtrToStructure(hp, typeof(Mm.HDR));
                byte[] b = new byte[n];
                Marshal.Copy(d.Data, b, 0, n);
                List<byte> part = side[s].Part;
                foreach (byte x in b) {
                    if (x == 0xF0) part.Clear();
                    else if (part.Count == 0 || part.Count > 1024) { part.Clear(); continue; }
                    part.Add(x);
                    if (x != 0xF7) continue;
                    Message(s, part.ToArray());
                    part.Clear();
                }
            }
            Mm.midiInAddBuffer(side[s].In, hp, Mm.HSZ);            // (the buffer back for the next SysEx)
        }
        void Message(int s, byte[] m)
        {
            int now = Environment.TickCount;
            bool was = filter.Active;
            if (s == FM1 && Fm1Filter.Op(m) >= 0) fmHeard = now;
            if (!filter.Passes(s == SMK, m, now)) return;
            if (!was && filter.Active) fmHeard = now;
            if (!Send(side[1 - s].Out, m)) { broken = true; return; }
            if (s == SMK) ToFm1++; else ToSmk++;
        }
        static bool Send(IntPtr o, byte[] m)
        {
            if (o == IntPtr.Zero) return false;
            IntPtr h = Mm.NewHdr(m.Length);
            Mm.HDR d = (Mm.HDR)Marshal.PtrToStructure(h, typeof(Mm.HDR));
            Marshal.Copy(m, 0, d.Data, m.Length);
            bool ok = false;
            if (Mm.midiOutPrepareHeader(o, h, Mm.HSZ) == 0) {
                if (Mm.midiOutLongMsg(o, h, Mm.HSZ) == 0) {
                    int t0 = Environment.TickCount;
                    while (!(ok = (Marshal.ReadInt32(h, Mm.FLAGS) & Mm.MHDR_DONE) != 0) && Environment.TickCount - t0 < 500) Thread.Sleep(1);
                }
                if (Mm.midiOutUnprepareHeader(o, h, Mm.HSZ) != 0) return false;   // (still the driver's: not freed)
            }
            Mm.FreeHdr(h);
            return ok;
        }
        void Reconcile(int now)
        {
            if (!on) {
                Close();
                nextTry = now;
                State = "off";
                return;
            }
            List<string> ins = Mm.Ins(), outs = Mm.Outs();
            bool smk = Find(ins, SMK) >= 0 && Find(outs, SMK) >= 0, fm1 = Find(ins, FM1) >= 0 && Find(outs, FM1) >= 0;
            // the FM-1 answers the SMK's every second: silent, it was unplugged and is back, or another firmware runs
            bool silent = isOpen && filter.Active && now - fmHeard > 5000;
            if (isOpen && (broken || !smk || !fm1 || silent)) {
                Close();
                nextTry = now + (smk && fm1 ? 1000 : 0);
            }
            broken = false;
            if (!smk || !fm1) {
                State = "waiting for " + (smk ? "the FM-1 (USB mode, not HOST)" : fm1 ? "the SMK-37" : "the SMK-37 and the FM-1");
                return;
            }
            if (!isOpen && now - nextTry >= 0) {
                for (int s = 0; s < 2; s++)
                    if (!Open(s, Find(ins, s), Find(outs, s))) {
                        Close();
                        State = "could not open the " + NAME[s] + "'s port (in use by another program?)";
                        nextTry = now + 3000;
                        return;
                    }
                isOpen = true;
                fmHeard = now;
                Program.Log("fm1 link: open");
            }
            if (isOpen)
                State = filter.Active ? "linked" : "ready: choose FM1 REMOTE on the SMK-37";
        }
        bool Open(int s, int i, int o)
        {
            Side d = side[s];
            if (Mm.midiOutOpen(out d.Out, (uint)o, IntPtr.Zero, IntPtr.Zero, 0) != 0) { d.Out = IntPtr.Zero; return false; }
            if (Mm.midiInOpen(out d.In, (uint)i, cb, new IntPtr(s), Mm.CALLBACK_FUNCTION) != 0) { d.In = IntPtr.Zero; return false; }
            for (int k = 0; k < 8; k++) {
                IntPtr hp = Mm.NewHdr(1024);
                if (Mm.midiInPrepareHeader(d.In, hp, Mm.HSZ) == 0 && Mm.midiInAddBuffer(d.In, hp, Mm.HSZ) == 0) d.Bufs.Add(hp);
                else Mm.FreeHdr(hp);
            }
            return d.Bufs.Count > 0 && Mm.midiInStart(d.In) == 0;
        }
        void Close()
        {
            if (isOpen && filter.Active) {                         // nothing stays pressed on the FM-1
                Send(side[FM1].Out, Fm1Filter.LET_GO);
                Send(side[FM1].Out, Fm1Filter.STREAM_OFF);
            }
            if (isOpen) Program.Log("fm1 link: closed");
            isOpen = false;
            filter.Active = false;
            foreach (Side d in side) {
                if (d.In != IntPtr.Zero) {
                    Mm.midiInStop(d.In);
                    Mm.midiInReset(d.In);
                    foreach (IntPtr b in d.Bufs)                   // (one the driver keeps: left to it, not freed)
                        if (Mm.midiInUnprepareHeader(d.In, b, Mm.HSZ) == 0) Mm.FreeHdr(b);
                    d.Bufs.Clear();
                    Mm.midiInClose(d.In);
                    d.In = IntPtr.Zero;
                }
                lock (fmOut)
                    if (d.Out != IntPtr.Zero) {
                        if (d == side[FM1]) foreach (uint m in filter.Releases()) Mm.midiOutShortMsg(d.Out, m);
                        Mm.midiOutClose(d.Out);
                        d.Out = IntPtr.Zero;
                    }
                d.Part.Clear();
            }
            lock (q) q.Clear();
            lock (nq) nq.Clear();
        }
        public void Dispose()
        {
            quit = true;
            ev.Set();
            nev.Set();
            th.Join(3000);
        }
    }
}
