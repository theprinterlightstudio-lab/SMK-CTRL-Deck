// SPDX-License-Identifier: GPL-3.0-only
// SMK CTRL Deck: the MIDI port relay (PORTS tab). The SMK's 3 USB MIDI ports <-> Windows MIDI Services basic
// loopbacks, copied verbatim (SysEx too), only while "Relay on" is set (off by default). The loopbacks are made
// only on Arbi's press ("Create missing ports", a confirm box): midi.exe basic-loopback create -n <name> -s.
// Nothing here removes or renames a port; MidiKeys_IN / MidiKeys_OUT and every other port are never opened.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace ArbiMouseHelper
{
    // one direction: an input port's messages sent to an output port
    class Route
    {
        public string From, To;                                    // winmm names (a pattern: see Ports.Match)
        public bool FromSmk;                                       // true: the SMK's USB port is the input
        public int Pair;                                           // 0 ARBI MIDI, 1 ARBI KEYS, 2 ARBI MACKIE
        public long Count;                                         // messages copied
        public string State = "off";
        public int Backoff = 3000;                                 // (SMB: 3 s, doubled up to 30 s, never given up)
        public int NextTry;
        public Route(int pair, bool fromSmk, string from, string to) { Pair = pair; FromSmk = fromSmk; From = from; To = to; }
    }

    static class Ports
    {
        public static readonly string[] SMK = { "ARBI MIDI", "ARBI KEYS", "ARBI MACKIE" };
        public static readonly string[] TO_DAW = { "ArbiMidi_OUT", "ArbiKeys_OUT", "Mackie2Daw" };   // the DAW reads these
        public static readonly string[] FROM_DAW = { "ArbiMidi_IN", "ArbiKeys_IN", "Daw2Mackie" };   // the DAW writes these
        public static readonly string[] LOOPS = { "ArbiMidi_OUT", "ArbiMidi_IN", "ArbiKeys_OUT", "ArbiKeys_IN", "Mackie2Daw", "Daw2Mackie" };

        public static List<Route> Routes()
        {
            List<Route> r = new List<Route>();
            for (int p = 0; p < 3; p++) {
                r.Add(new Route(p, true, SMK[p], TO_DAW[p]));
                r.Add(new Route(p, false, FROM_DAW[p], SMK[p]));
            }
            return r;
        }
        static string Norm(string s) { return (s ?? "").Trim().ToLowerInvariant(); }
        // a loopback: its exact name (trimmed, any case; Windows may add " (n)"); an SMK port: a name holding it
        public static bool Match(string want, string dev)
        {
            string w = Norm(want), d = Norm(dev);
            if (Array.IndexOf(LOOPS, want) >= 0)
                return d == w || Regex.IsMatch(d, "^" + Regex.Escape(w) + @"( \(\d+\))?$");
            int want2 = Array.IndexOf(SMK, want);
            return want2 >= 0 ? SmkPort(dev) == want2 : d.IndexOf(w, StringComparison.Ordinal) >= 0;
        }
        // which SMK port a device name is: its own name ("ARBI KEYS"), or winmm's legacy names for one device with
        // 3 ports: "ARBI MIDI", "MIDIIN2 (ARBI MIDI)" / "MIDIOUT2 (ARBI MIDI)", "MIDIIN3 (ARBI MIDI)"; -1: not the SMK
        public static int SmkPort(string dev)
        {
            string d = Norm(dev);
            if (d.IndexOf("arbi keys", StringComparison.Ordinal) >= 0) return 1;
            if (d.IndexOf("arbi mackie", StringComparison.Ordinal) >= 0) return 2;
            if (d.IndexOf("arbi midi", StringComparison.Ordinal) < 0) return -1;
            Match m = Regex.Match(d, @"^midi(in|out)(\d+) \(");
            if (!m.Success) return 0;
            int n = int.Parse(m.Groups[2].Value);
            return n == 2 ? 1 : n == 3 ? 2 : -1;
        }
        // a route that would send a port into itself (or into a loopback's own other side): refused
        public static string Refuse(Route r)
        {
            if (Norm(r.From) == Norm(r.To)) return "a port into itself";
            if (r.From.StartsWith("MidiKeys", StringComparison.OrdinalIgnoreCase) || r.To.StartsWith("MidiKeys", StringComparison.OrdinalIgnoreCase))
                return "MidiKeys ports are not this helper's";
            if (!r.FromSmk && Array.IndexOf(TO_DAW, r.From) >= 0) return "the DAW's side of a loopback";
            return null;
        }

        // ---- Windows MIDI Services: midi.exe (read: the saved basic loopbacks; create: only on a press) ----
        public static string MidiExe()
        {
            string p = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), @"Windows MIDI Services\Tools\midi.exe");
            if (File.Exists(p)) return p;
            p = @"C:\Program Files\Windows MIDI Services\Tools\midi.exe";
            return File.Exists(p) ? p : null;
        }
        public static string Run(string exe, string args, out int code)
        {
            code = -1;
            ProcessStartInfo si = new ProcessStartInfo(exe, args);
            si.UseShellExecute = false;
            si.CreateNoWindow = true;
            si.RedirectStandardOutput = si.RedirectStandardError = true;
            using (Process pr = Process.Start(si)) {
                string o = pr.StandardOutput.ReadToEnd() + pr.StandardError.ReadToEnd();
                if (!pr.WaitForExit(20000)) { try { pr.Kill(); } catch (Exception) { } return o + "\n(timed out)"; }
                code = pr.ExitCode;
                return o;
            }
        }
        // the basic loopback names in midi.exe's list ("name": "..."), or null: midi.exe missing / no answer
        public static List<string> LoopbackNames(string listOutput)
        {
            List<string> n = new List<string>();
            foreach (Match m in Regex.Matches(listOutput ?? "", "\"name\"\\s*:\\s*\"([^\"]+)\""))
                n.Add(m.Groups[1].Value);
            return n;
        }
        public static List<string> Missing(List<string> have, List<string> devices)
        {
            List<string> miss = new List<string>();
            foreach (string l in LOOPS) {
                bool ok = false;
                foreach (string h in have) if (Match(l, h)) ok = true;
                foreach (string d in devices) if (Match(l, d)) ok = true;
                if (!ok) miss.Add(l);
            }
            return miss;
        }
    }

    // ---- winmm ----
    static class Mm
    {
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        public struct INCAPS { public ushort Mid, Pid; public uint Ver; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Name; public uint Support; }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        public struct OUTCAPS { public ushort Mid, Pid; public uint Ver; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Name;
                                public ushort Tech, Voices, Notes, Mask; public uint Support; }
        [StructLayout(LayoutKind.Sequential)]
        public struct HDR { public IntPtr Data; public uint Length, Recorded; public IntPtr User; public uint Flags; public IntPtr Next, Res; public uint Offset;
                            [MarshalAs(UnmanagedType.ByValArray, SizeConst = 8)] public IntPtr[] Reserved; }
        public delegate void InProc(IntPtr h, uint msg, IntPtr inst, IntPtr p1, IntPtr p2);
        public const uint CALLBACK_FUNCTION = 0x30000, MIM_DATA = 0x3C3, MIM_LONGDATA = 0x3C4, MHDR_DONE = 1;
        [DllImport("winmm.dll")] public static extern uint midiInGetNumDevs();
        [DllImport("winmm.dll")] public static extern uint midiOutGetNumDevs();
        [DllImport("winmm.dll", CharSet = CharSet.Unicode)] public static extern uint midiInGetDevCapsW(UIntPtr id, ref INCAPS c, uint sz);
        [DllImport("winmm.dll", CharSet = CharSet.Unicode)] public static extern uint midiOutGetDevCapsW(UIntPtr id, ref OUTCAPS c, uint sz);
        [DllImport("winmm.dll")] public static extern uint midiInOpen(out IntPtr h, uint id, InProc cb, IntPtr inst, uint flags);
        [DllImport("winmm.dll")] public static extern uint midiInStart(IntPtr h);
        [DllImport("winmm.dll")] public static extern uint midiInStop(IntPtr h);
        [DllImport("winmm.dll")] public static extern uint midiInReset(IntPtr h);
        [DllImport("winmm.dll")] public static extern uint midiInClose(IntPtr h);
        [DllImport("winmm.dll")] public static extern uint midiInPrepareHeader(IntPtr h, IntPtr hdr, uint sz);
        [DllImport("winmm.dll")] public static extern uint midiInUnprepareHeader(IntPtr h, IntPtr hdr, uint sz);
        [DllImport("winmm.dll")] public static extern uint midiInAddBuffer(IntPtr h, IntPtr hdr, uint sz);
        [DllImport("winmm.dll")] public static extern uint midiOutOpen(out IntPtr h, uint id, IntPtr cb, IntPtr inst, uint flags);
        [DllImport("winmm.dll")] public static extern uint midiOutClose(IntPtr h);
        [DllImport("winmm.dll")] public static extern uint midiOutShortMsg(IntPtr h, uint msg);
        [DllImport("winmm.dll")] public static extern uint midiOutLongMsg(IntPtr h, IntPtr hdr, uint sz);
        [DllImport("winmm.dll")] public static extern uint midiOutPrepareHeader(IntPtr h, IntPtr hdr, uint sz);
        [DllImport("winmm.dll")] public static extern uint midiOutUnprepareHeader(IntPtr h, IntPtr hdr, uint sz);
        public static readonly uint HSZ = (uint)Marshal.SizeOf(typeof(HDR));
        public static readonly int REC = (int)Marshal.OffsetOf(typeof(HDR), "Recorded"), FLAGS = (int)Marshal.OffsetOf(typeof(HDR), "Flags");

        public static List<string> Ins()
        {
            List<string> l = new List<string>();
            uint n = midiInGetNumDevs();
            for (uint i = 0; i < n; i++) {
                INCAPS c = new INCAPS();
                l.Add(midiInGetDevCapsW(new UIntPtr(i), ref c, (uint)Marshal.SizeOf(c)) == 0 ? c.Name : "");
            }
            return l;
        }
        public static List<string> Outs()
        {
            List<string> l = new List<string>();
            uint n = midiOutGetNumDevs();
            for (uint i = 0; i < n; i++) {
                OUTCAPS c = new OUTCAPS();
                l.Add(midiOutGetDevCapsW(new UIntPtr(i), ref c, (uint)Marshal.SizeOf(c)) == 0 ? c.Name : "");
            }
            return l;
        }
        public static IntPtr NewHdr(int size)
        {
            IntPtr hp = Marshal.AllocHGlobal((int)HSZ);
            HDR d = new HDR();
            d.Data = Marshal.AllocHGlobal(size);
            d.Length = (uint)size;
            d.Reserved = new IntPtr[8];
            Marshal.StructureToPtr(d, hp, false);
            return hp;
        }
        public static void FreeHdr(IntPtr hp)
        {
            HDR d = (HDR)Marshal.PtrToStructure(hp, typeof(HDR));
            Marshal.FreeHGlobal(d.Data);
            Marshal.FreeHGlobal(hp);
        }
    }

    // the relay: each route an input opened with a callback; the callback only queues, a thread sends (winmm's rule:
    // no MIDI calls inside its callback). Retried every 3 s, doubling up to 30 s, while a port is missing.
    class Relay : IDisposable
    {
        class Open
        {
            public Route R;
            public IntPtr In, Out;
            public List<IntPtr> Bufs = new List<IntPtr>();
        }
        public readonly List<Route> Routes = Ports.Routes();
        readonly List<Open> open = new List<Open>();
        readonly Queue<object[]> q = new Queue<object[]>();
        readonly AutoResetEvent ev = new AutoResetEvent(false);
        readonly Mm.InProc cb;                                     // (kept: the callback must not be collected)
        volatile bool on, quit;
        Thread th;

        public Relay()
        {
            cb = Callback;
            th = new Thread(Work);
            th.IsBackground = true;
            th.Name = "relay";
            th.Start();
        }
        public bool On { get { return on; } }
        public void Set(bool v)
        {
            lock (q) {
                on = v;
                foreach (Route r in Routes) { r.Backoff = 3000; r.NextTry = 0; }
            }
            ev.Set();
        }
        void Callback(IntPtr h, uint msg, IntPtr inst, IntPtr p1, IntPtr p2)
        {
            if (msg != Mm.MIM_DATA && msg != Mm.MIM_LONGDATA) return;
            lock (q) q.Enqueue(new object[] { inst.ToInt32(), msg, p1 });
            ev.Set();
        }
        void Work()
        {
            int last = 0;
            while (!quit) {
                ev.WaitOne(250);
                object[] m;
                while (true) {
                    lock (q) m = q.Count > 0 ? q.Dequeue() : null;
                    if (m == null) break;
                    Pass((int)m[0], (uint)m[1], (IntPtr)m[2]);
                }
                if (Environment.TickCount - last > 500) {
                    last = Environment.TickCount;
                    Reconcile();
                }
            }
            CloseAll();
        }
        void Pass(int idx, uint msg, IntPtr p1)
        {
            Open o;
            lock (open) o = idx >= 0 && idx < open.Count ? open[idx] : null;
            if (o == null || o.In == IntPtr.Zero) return;
            if (msg == Mm.MIM_DATA) {
                Mm.midiOutShortMsg(o.Out, (uint)p1.ToInt64());
                o.R.Count++;
                return;
            }
            int n = Marshal.ReadInt32(p1, Mm.REC);
            if (n > 0) {                                           // SysEx: sent as it came (MCU LCD, handshake)
                Mm.HDR d = (Mm.HDR)Marshal.PtrToStructure(p1, typeof(Mm.HDR));
                IntPtr oh = Mm.NewHdr(n);
                Mm.HDR od = (Mm.HDR)Marshal.PtrToStructure(oh, typeof(Mm.HDR));
                byte[] b = new byte[n];
                Marshal.Copy(d.Data, b, 0, n);
                Marshal.Copy(b, 0, od.Data, n);
                if (Mm.midiOutPrepareHeader(o.Out, oh, Mm.HSZ) == 0) {
                    if (Mm.midiOutLongMsg(o.Out, oh, Mm.HSZ) == 0) {
                        int t0 = Environment.TickCount;
                        while ((Marshal.ReadInt32(oh, Mm.FLAGS) & Mm.MHDR_DONE) == 0 && Environment.TickCount - t0 < 500) Thread.Sleep(1);
                    }
                    Mm.midiOutUnprepareHeader(o.Out, oh, Mm.HSZ);
                }
                Mm.FreeHdr(oh);
                o.R.Count++;
            }
            if (on && !quit)
                Mm.midiInAddBuffer(o.In, p1, Mm.HSZ);              // (the buffer back for the next SysEx)
        }
        static int Find(List<string> names, string want)
        {
            for (int i = 0; i < names.Count; i++) if (Ports.Match(want, names[i])) return i;
            return -1;
        }
        void Reconcile()
        {
            if (!on) {
                if (open.Count > 0) CloseAll();
                foreach (Route r in Routes) r.State = "off";
                return;
            }
            List<string> ins = null, outs = null;
            foreach (Route r in Routes) {
                bool isOpen = false;
                lock (open) foreach (Open o in open) if (o.R == r && o.In != IntPtr.Zero) isOpen = true;
                if (isOpen || Environment.TickCount - r.NextTry < 0) continue;
                string why = Ports.Refuse(r);
                if (why != null) { r.State = "refused: " + why; continue; }
                if (ins == null) { ins = Mm.Ins(); outs = Mm.Outs(); }
                int i = Find(ins, r.From), o2 = Find(outs, r.To);
                if (i < 0 || o2 < 0) {
                    r.State = "(UNAVAILABLE) " + (i < 0 ? r.From : r.To) + " not found";
                    r.NextTry = Environment.TickCount + r.Backoff;
                    r.Backoff = Math.Min(r.Backoff * 2, 30000);
                    continue;
                }
                Open op = new Open();
                op.R = r;
                int idx;
                lock (open) { open.Add(op); idx = open.Count - 1; }
                uint e1 = Mm.midiOutOpen(out op.Out, (uint)o2, IntPtr.Zero, IntPtr.Zero, 0);
                uint e2 = e1 != 0 ? 1 : Mm.midiInOpen(out op.In, (uint)i, cb, new IntPtr(idx), Mm.CALLBACK_FUNCTION);
                if (e1 != 0 || e2 != 0) {
                    if (op.Out != IntPtr.Zero && e1 == 0) Mm.midiOutClose(op.Out);
                    op.In = op.Out = IntPtr.Zero;
                    r.State = "(UNAVAILABLE) could not open " + (e1 != 0 ? r.To : r.From) + " (in use?)";
                    r.NextTry = Environment.TickCount + r.Backoff;
                    r.Backoff = Math.Min(r.Backoff * 2, 30000);
                    continue;
                }
                for (int k = 0; k < 4; k++) {
                    IntPtr hp = Mm.NewHdr(4096);
                    if (Mm.midiInPrepareHeader(op.In, hp, Mm.HSZ) == 0 && Mm.midiInAddBuffer(op.In, hp, Mm.HSZ) == 0) op.Bufs.Add(hp);
                    else Mm.FreeHdr(hp);
                }
                Mm.midiInStart(op.In);
                r.Backoff = 3000;
                r.State = "relaying";
            }
            // a port unplugged: its handles closed, tried again
            List<string> nowIn = Mm.Ins();
            lock (open)
                foreach (Open o in open)
                    if (o.In != IntPtr.Zero && Find(nowIn, o.R.From) < 0) {
                        Shut(o);
                        o.R.State = "(UNAVAILABLE) " + o.R.From + " gone";
                        o.R.NextTry = Environment.TickCount + o.R.Backoff;
                    }
        }
        void Shut(Open o)
        {
            if (o.In != IntPtr.Zero) {
                IntPtr h = o.In;
                o.In = IntPtr.Zero;                                // (Pass: nothing re-added)
                Mm.midiInStop(h);
                Mm.midiInReset(h);
                foreach (IntPtr b in o.Bufs) { Mm.midiInUnprepareHeader(h, b, Mm.HSZ); Mm.FreeHdr(b); }
                o.Bufs.Clear();
                Mm.midiInClose(h);
            }
            if (o.Out != IntPtr.Zero) { Mm.midiOutClose(o.Out); o.Out = IntPtr.Zero; }
        }
        void CloseAll()
        {
            lock (open) {
                foreach (Open o in open) Shut(o);
                open.Clear();
            }
            lock (q) q.Clear();
        }
        public void Dispose()
        {
            quit = true;
            on = false;
            ev.Set();
            if (th != null) th.Join(2000);
        }
    }
}
