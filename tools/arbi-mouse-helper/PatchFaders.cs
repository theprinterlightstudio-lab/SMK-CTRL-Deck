// SPDX-License-Identifier: GPL-3.0-only
// (faders) the PATCH pages' faders and pitch bend wheel, the Deck's side:
//  - SYSTEM VOLUME faders (MASTER, MIC, an APP by its exe, the FOCUSED app): the SMK says where the fader is
//    (FMOVE_UP set fader value 0..127), the Deck sets that Windows level (Core Audio: the default endpoints,
//    IAudioSessionManager2 / ISimpleAudioVolume for an app's sessions). The page the SMK shows (FGET_UP): its levels are
//    watched (every 300 ms) and sent down when they change (FVAL set fader value), so the SMK's soft takeover follows the
//    Windows mixer.
//  - the MUTE pads: OPEN APP pads whose app is "sys:mute:master", "sys:mute:mic", "sys:mute:focus", "sys:mute:app:<exe>"
//    (RunApp: PatchPages.cs): the mute toggled.
//  - the bend's MOUSE DRAG SNAP (BEND_UP set s16 now): off the centre the button down where the pointer is, the pointer
//    moved up (bent up) / down, faster the further it is bent (speed x (1/2 + 23/2 x^2) px every 10 ms at speed 8 / 8);
//    back at the centre for 300 ms (or the page left: now): the button up, the pointer back where it started.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;

namespace ArbiMouseHelper
{
    // ---- the levels a SYSTEM VOLUME fader sets (real: Core Audio; tests: a fake) ----
    interface IAudioLevels
    {
        int Get(int what, string exe);                         // percent, -1 none (what: PP.FV_*; exe: APP's)
        bool Set(int what, string exe, int pct);
        bool Mute(int what, string exe);                       // toggled; false: none
        List<string> Apps();                                   // the programs playing now (exe names)
    }

    [ComImport, Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioEndpointVolumeFull
    {
        [PreserveSig] int RegisterControlChangeNotify(IntPtr n);
        [PreserveSig] int UnregisterControlChangeNotify(IntPtr n);
        [PreserveSig] int GetChannelCount(out uint n);
        [PreserveSig] int SetMasterVolumeLevel(float db, ref Guid ctx);
        [PreserveSig] int SetMasterVolumeLevelScalar(float v, ref Guid ctx);
        [PreserveSig] int GetMasterVolumeLevel(out float db);
        [PreserveSig] int GetMasterVolumeLevelScalar(out float v);
        [PreserveSig] int SetChannelVolumeLevel(uint ch, float db, ref Guid ctx);
        [PreserveSig] int SetChannelVolumeLevelScalar(uint ch, float v, ref Guid ctx);
        [PreserveSig] int GetChannelVolumeLevel(uint ch, out float db);
        [PreserveSig] int GetChannelVolumeLevelScalar(uint ch, out float v);
        [PreserveSig] int SetMute([MarshalAs(UnmanagedType.Bool)] bool mute, ref Guid ctx);
        [PreserveSig] int GetMute([MarshalAs(UnmanagedType.Bool)] out bool mute);
    }
    [ComImport, Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioSessionManager2
    {
        [PreserveSig] int GetAudioSessionControl(IntPtr guid, uint flags, out IntPtr ctl);
        [PreserveSig] int GetSimpleAudioVolume(IntPtr guid, uint flags, out IntPtr vol);
        [PreserveSig] int GetSessionEnumerator(out IAudioSessionEnumerator e);
    }
    [ComImport, Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioSessionEnumerator
    {
        [PreserveSig] int GetCount(out int n);
        [PreserveSig] int GetSession(int i, out IAudioSessionControl2 s);
    }
    [ComImport, Guid("bfb7ff88-7239-4fc9-8fa2-07c950be9c6d"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioSessionControl2
    {
        [PreserveSig] int GetState(out int state);
        [PreserveSig] int GetDisplayName([MarshalAs(UnmanagedType.LPWStr)] out string name);
        [PreserveSig] int SetDisplayName([MarshalAs(UnmanagedType.LPWStr)] string name, ref Guid ctx);
        [PreserveSig] int GetIconPath([MarshalAs(UnmanagedType.LPWStr)] out string path);
        [PreserveSig] int SetIconPath([MarshalAs(UnmanagedType.LPWStr)] string path, ref Guid ctx);
        [PreserveSig] int GetGroupingParam(out Guid g);
        [PreserveSig] int SetGroupingParam(ref Guid g, ref Guid ctx);
        [PreserveSig] int RegisterAudioSessionNotification(IntPtr n);
        [PreserveSig] int UnregisterAudioSessionNotification(IntPtr n);
        [PreserveSig] int GetSessionIdentifier([MarshalAs(UnmanagedType.LPWStr)] out string id);
        [PreserveSig] int GetSessionInstanceIdentifier([MarshalAs(UnmanagedType.LPWStr)] out string id);
        [PreserveSig] int GetProcessId(out uint pid);
        [PreserveSig] int IsSystemSoundsSession();
        [PreserveSig] int SetDuckingPreference([MarshalAs(UnmanagedType.Bool)] bool optOut);
    }
    [ComImport, Guid("87CE5498-68D6-44E5-9215-6DA47EF883D8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface ISimpleAudioVolume
    {
        [PreserveSig] int SetMasterVolume(float v, ref Guid ctx);
        [PreserveSig] int GetMasterVolume(out float v);
        [PreserveSig] int SetMute([MarshalAs(UnmanagedType.Bool)] bool mute, ref Guid ctx);
        [PreserveSig] int GetMute([MarshalAs(UnmanagedType.Bool)] out bool mute);
    }

    class CoreAudioLevels : IAudioLevels
    {
        static Guid IID_EPV = new Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), IID_ASM2 = new Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"),
                    CTX = Guid.Empty;
        static object Activate(int flow, Guid iid)
        {
            try {
                IMMDeviceEnumerator en = (IMMDeviceEnumerator)new MMDeviceEnumeratorCo();
                IMMDevice dev;
                if (en.GetDefaultAudioEndpoint(flow, 0, out dev) != 0 || dev == null) return null;
                object o;
                return dev.Activate(ref iid, 23, IntPtr.Zero, out o) == 0 ? o : null;   // (CLSCTX_ALL)
            } catch (Exception) {
                return null;
            }
        }
        static IAudioEndpointVolumeFull Endpoint(int what) { return Activate(what == PP.FV_MIC ? 1 : 0, IID_EPV) as IAudioEndpointVolumeFull; }
        // the sessions of exe (on the default output) as ISimpleAudioVolume
        static List<ISimpleAudioVolume> Sessions(string exe)
        {
            List<ISimpleAudioVolume> l = new List<ISimpleAudioVolume>();
            string want = Norm(exe);
            if (want.Length == 0) return l;
            foreach (KeyValuePair<string, ISimpleAudioVolume> s in All())
                if (s.Key == want) l.Add(s.Value);
            return l;
        }
        static string Norm(string exe) { return Path.GetFileNameWithoutExtension(exe ?? "").ToLowerInvariant(); }
        static List<KeyValuePair<string, ISimpleAudioVolume>> All()
        {
            List<KeyValuePair<string, ISimpleAudioVolume>> l = new List<KeyValuePair<string, ISimpleAudioVolume>>();
            try {
                IAudioSessionManager2 m = Activate(0, IID_ASM2) as IAudioSessionManager2;
                IAudioSessionEnumerator e;
                int n;
                if (m == null || m.GetSessionEnumerator(out e) != 0 || e.GetCount(out n) != 0) return l;
                for (int i = 0; i < n; i++) {
                    IAudioSessionControl2 c;
                    uint pid;
                    if (e.GetSession(i, out c) != 0 || c == null || c.GetProcessId(out pid) != 0 || pid == 0) continue;
                    string name;
                    try { name = Process.GetProcessById((int)pid).ProcessName.ToLowerInvariant(); } catch (Exception) { continue; }
                    ISimpleAudioVolume v = c as ISimpleAudioVolume;
                    if (v != null) l.Add(new KeyValuePair<string, ISimpleAudioVolume>(name, v));
                }
            } catch (Exception) {
            }
            return l;
        }
        public static string Focused()                         // the exe of the window in front ("" none)
        {
            try {
                uint pid;
                Native.GetWindowThreadProcessId(Native.GetForegroundWindow(), out pid);
                return pid == 0 ? "" : Process.GetProcessById((int)pid).ProcessName;
            } catch (Exception) {
                return "";
            }
        }
        public int Get(int what, string exe)
        {
            float s;
            if (what == PP.FV_MASTER || what == PP.FV_MIC) {
                IAudioEndpointVolumeFull v = Endpoint(what);
                return v != null && v.GetMasterVolumeLevelScalar(out s) == 0 ? Vol.FromScalar(s) : -1;
            }
            foreach (ISimpleAudioVolume v in Sessions(what == PP.FV_FOCUS ? Focused() : exe))
                if (v.GetMasterVolume(out s) == 0) return Vol.FromScalar(s);
            return -1;
        }
        public bool Set(int what, string exe, int pct)
        {
            if (what == PP.FV_MASTER || what == PP.FV_MIC) {
                IAudioEndpointVolumeFull v = Endpoint(what);
                return v != null && v.SetMasterVolumeLevelScalar(Vol.ToScalar(pct), ref CTX) == 0;
            }
            bool any = false;
            foreach (ISimpleAudioVolume v in Sessions(what == PP.FV_FOCUS ? Focused() : exe))
                any |= v.SetMasterVolume(Vol.ToScalar(pct), ref CTX) == 0;
            return any;
        }
        public bool Mute(int what, string exe)
        {
            bool m;
            if (what == PP.FV_MASTER || what == PP.FV_MIC) {
                IAudioEndpointVolumeFull v = Endpoint(what);
                return v != null && v.GetMute(out m) == 0 && v.SetMute(!m, ref CTX) == 0;
            }
            List<ISimpleAudioVolume> l = Sessions(what == PP.FV_FOCUS ? Focused() : exe);
            if (l.Count == 0 || l[0].GetMute(out m) != 0) return false;
            foreach (ISimpleAudioVolume v in l) v.SetMute(!m, ref CTX);   // (all its sessions the same way)
            return true;
        }
        public List<string> Apps()
        {
            List<string> l = new List<string>();
            foreach (KeyValuePair<string, ISimpleAudioVolume> s in All())
                if (!l.Contains(s.Key)) l.Add(s.Key);
            l.Sort();
            return l;
        }
    }

    partial class Helper
    {
        public IAudioLevels Audio = new CoreAudioLevels();
        public const string MUTE = "sys:mute:";                   // a MUTE pad's app: sys:mute:master | mic | focus | app:<exe>
        // a MUTE pad (RunApp): true when it was one
        public bool MuteApp(string app)
        {
            if (app == null || !app.StartsWith(MUTE)) return false;
            string w = app.Substring(MUTE.Length);
            int what = w == "master" ? PP.FV_MASTER : w == "mic" ? PP.FV_MIC : w == "focus" ? PP.FV_FOCUS : PP.FV_APP;
            string exe = what == PP.FV_APP && w.StartsWith("app:") ? w.Substring(4) : "";
            if (!Audio.Mute(what, exe)) Program.Log("PATCH: MUTE " + w + ": nothing to mute");
            return true;
        }
        public static string MuteName(string app)                 // "MUTE CHROME" ("" not a MUTE pad)
        {
            if (app == null || !app.StartsWith(MUTE)) return "";
            string w = app.Substring(MUTE.Length);
            return "MUTE " + (w.StartsWith("app:") ? Path.GetFileNameWithoutExtension(w.Substring(4)) : w).ToUpperInvariant();
        }

        // ---- SYSTEM VOLUME faders ----
        int fWatch = -1;                                           // the page the SMK shows with a SYSTEM VOLUME fader
        int[] fSent = { -2, -2, -2, -2 };                          // the level sent last (0..127, -1 none; -2 not yet)
        int[] fSetAt = new int[4];                                 // (Environment.TickCount) set from the SMK: not echoed
        System.Threading.Timer fTimer;
        public int FaderSets;                                      // (the tests) levels set from the SMK
        void FaderLinkUp() { fWatch = -1; }
        static int ToPct(int v) { return (Math.Max(0, Math.Min(127, v)) * 100 + 63) / 127; }
        static int To127(int pct) { return (Math.Max(0, Math.Min(100, pct)) * 127 + 50) / 100; }
        void FaderMoved(int set, int i, int v)
        {
            if (set >= PP.FSETS || i >= PP.FADERS_N) return;
            PFader f = PB.Fader[set, i];
            if (f.T != PP.FT_VOL) return;
            if (Audio.Set(f.A & 3, f.App, ToPct(v))) FaderSets++;
            fSetAt[i] = Environment.TickCount;
            fSent[i] = v;
        }
        public void FaderWatch(int page)
        {
            fWatch = page < PP.PAGES ? page : -1;
            for (int i = 0; i < 4; i++) { fSent[i] = -2; fSetAt[i] = Environment.TickCount - 1000; }   // (all sent again)
            if (fWatch >= 0) {
                if (fTimer == null) fTimer = new System.Threading.Timer(delegate { lock (this) FaderPoll(); }, null, 300, 300);
                FaderPoll();
            }
        }
        // the watched page's SYSTEM VOLUME levels: down when they changed (not just after the SMK set them)
        public int FaderPoll()
        {
            int n = 0;
            if (fWatch < 0 || !Online) return 0;
            for (int i = 0; i < PP.FADERS_N; i++) {
                bool all;
                PFader f = PB.FaderOn(fWatch, i, out all);
                if (f.T != PP.FT_VOL || (fSent[i] != -2 && Environment.TickCount - fSetAt[i] < 400)) continue;
                int pct = Audio.Get(f.A & 3, f.App), v = pct < 0 ? -1 : To127(pct);
                if (v == fSent[i]) continue;
                fSent[i] = v;
                Send(Proto.Msg(PP.FVAL, seq++, (byte)(all ? PP.ALL : fWatch), (byte)i, (byte)(v < 0 ? 0xFF : v)));
                n++;
            }
            return n;
        }

        // ---- the bend's MOUSE DRAG / MOVE: the button (none: moved only), up / down or left / right, snapped back or not ----
        readonly object bendLock = new object();
        int bendV, bendX0, bendY0, bendBtn, bendCen;
        bool bendDown;
        double bendAcc;
        PBend bendCfg;
        System.Threading.Timer bendT;
        public bool NoBendTimer = false;                                // (the tests: BendTick called by hand)
        static uint BtnDown(int b) { return b == 2 ? Native.RIGHTDOWN : b == 4 ? 0x0020u : Native.LEFTDOWN; }
        static uint BtnUp(int b) { return b == 2 ? Native.RIGHTUP : b == 4 ? 0x0040u : Native.LEFTUP; }
        void BendIn(int set, short v, bool now)
        {
            lock (bendLock) {
                PBend b = set < PP.FSETS ? PB.Bend[set] : null;
                if (b == null || b.T != PP.BT_DRAG) { BendStop(); return; }
                if (v != 0) {
                    if (!bendDown) {
                        Ptr.Get(out bendX0, out bendY0);
                        bendBtn = b.Btn;
                        if (bendBtn != 0) Ptr.Input(BtnDown(bendBtn), 0, 0, 0);
                        bendDown = true;
                        bendAcc = 0;
                    }
                    bendV = v;
                    bendCfg = b;
                    bendCen = 0;
                    if (bendT == null && !NoBendTimer) bendT = new System.Threading.Timer(delegate { BendTick(); }, null, 10, 10);
                } else {
                    bendV = 0;
                    if (now || (bendCfg != null && bendCfg.NoSnap)) BendStop(); else bendCen = Environment.TickCount | 1;
                }
            }
        }
        public void BendTick()
        {
            lock (bendLock) {
                if (!bendDown) return;
                if (bendV == 0) {
                    if (bendCen != 0 && Environment.TickCount - bendCen >= 300) BendStop();
                    return;
                }
                bendAcc += BendRate(bendV, bendCfg.Speed);

                int d = (int)bendAcc;
                bendAcc -= d;
                if (d > 0) {
                    if (bendCfg.Axis == 1) Ptr.Input(Native.MOVE, bendV > 0 ? d : -d, 0, 0);   // (bent up: right)
                    else Ptr.Input(Native.MOVE, 0, bendV > 0 ? -d : d, 0);                      // (bent up: the pointer up)
                }
            }
        }
        public void BendStop()
        {
            lock (bendLock) {
                if (bendDown) {
                    if (bendBtn != 0) Ptr.Input(BtnUp(bendBtn), 0, 0, 0);
                    if (bendCfg == null || !bendCfg.NoSnap) Ptr.Set(bendX0, bendY0);   // (snapped back where it started)
                    bendDown = false;
                }

                bendV = 0;
                bendCen = 0;
                if (bendT != null) { bendT.Dispose(); bendT = null; }
            }
        }
        public bool BendDragging { get { return bendDown; } }
        // px a 10 ms tick: just past the SMK's dead zone (4 %: 328 of 8192) 0.2 (1 px steps, 20 px a second, whatever the
        // speed), smoothly (x squared) up to speed / 8 x 11.5 at full bend (speed 8: 1150 px a second)
        public static double BendRate(int v, int speed)
        {
            double x = Math.Max(0.0, Math.Min(1.0, (Math.Abs(v) - 328) / (8192.0 - 328))), top = Math.Max(0.2, speed / 8.0 * 11.5);
            return 0.2 + (top - 0.2) * x * x;
        }

        public void BendCentreForTests() { lock (bendLock) bendCen = Environment.TickCount - 400; }
    }
}

namespace ArbiMouseHelper
{
    // (the self-tests) levels kept here: what was set, muted
    class FakeAudio : IAudioLevels
    {
        public Dictionary<string, int> Lv = new Dictionary<string, int>();
        public List<string> Log = new List<string>();
        static string K(int what, string exe) { return what == PP.FV_APP ? "app:" + exe.ToLowerInvariant() : PP.FV_SHORT[what & 3]; }
        public int Get(int what, string exe) { int v; return Lv.TryGetValue(K(what, exe), out v) ? v : -1; }
        public bool Set(int what, string exe, int pct) { Lv[K(what, exe)] = pct; Log.Add("set " + K(what, exe) + " " + pct); return true; }
        public bool Mute(int what, string exe) { Log.Add("mute " + K(what, exe)); return true; }
        public List<string> Apps() { return new List<string> { "chrome", "spotify" }; }
        public string Take() { string s = string.Join("; ", Log.ToArray()); Log.Clear(); return s; }
    }
}
