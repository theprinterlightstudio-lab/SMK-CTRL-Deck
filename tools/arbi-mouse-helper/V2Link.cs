// SPDX-License-Identifier: GPL-3.0-only
// SMK CTRL Deck, V2: the generic plugin action transport (architecture.md 5, 8; the SMK's side: firmware/arbi_midi/am_v2.c).
// Every V2 message rides in one report with its own command, V2.ENV (0x50, both ways), so no V1 report changes:
//   [0] 0x50  [1] seq  [2] version (2)  [3] V2 command  [4] payload length  [5..63] payload (59 bytes at most)
// At the SMK's HELLO the Deck sends CAPABILITY_SYNC; the SMK answers with its own and ACTION_DISCOVER: the Deck registers
// each action it has (plugin id + action id, stable) and keeps the runtime handle the SMK gives. ACTION_TRIGGER (the
// SMK: a control assigned to an action was used) runs the action and goes back as ACTION_RESULT. Built with
// ArbiMouseHelper.cs (build-helper.bat).
using System;
using System.Collections.Generic;
using System.Text;

namespace ArbiMouseHelper
{
    static class V2
    {
        public const byte ENV = 0x50, VER = 2, MAX = 59;
        public const byte REGISTER = 0x40, UNREGISTER = 0x41, TRIGGER = 0x42, RESULT = 0x43, FEEDBACK = 0x44, UPDATE = 0x45,
                          DISCOVER = 0x46, CAPS = 0x47,
                          CONTROL = 0x48, LOOK = 0x49;      // (C_COMP) a COMPANION pad / knob used; how one looks
        // results (both ways)
        public const byte SUCCESS = 0, FAILED = 1, BUSY = 2, UNAVAILABLE = 3, INVALID = 4, TIMEOUT = 5, UNSUPPORTED = 6;
        public const byte T_PRESS = 1, T_RELEASE = 2, T_TURN = 3;           // a trigger's type
        public const byte F_VALUE = 0, F_LED = 1, F_TEXT = 2;               // FEEDBACK's what
        public const ushort C_ACTIONS = 1, C_FEEDBACK = 2, C_UPDATE = 4;    // capabilities
        public const ushort C_COMP = 8;                                      // COMPANION pads / knobs: CONTROL up, LOOK down
        public const ushort CAPS_DECK = C_ACTIONS | C_FEEDBACK | C_UPDATE | C_COMP;
        public const int LOOK_T = 12;                                        // a LOOK's text: 12 characters
        public const int ID_MAX = 27;                                        // an identity: 1..27 characters 0x21..0x7E
        public static bool IdOk(string s)
        {
            if (string.IsNullOrEmpty(s) || s.Length > ID_MAX) return false;
            foreach (char c in s) if (c < 0x21 || c > 0x7E) return false;
            return true;
        }
        public static byte[] Msg(byte seq, byte cmd, params byte[] pl)
        {
            byte[] a = new byte[3 + pl.Length];
            a[0] = VER;
            a[1] = cmd;
            a[2] = (byte)pl.Length;
            Array.Copy(pl, 0, a, 3, pl.Length);
            return Proto.Msg(ENV, seq, a);
        }
    }

    // the Deck's own plugin, com.arbi.deck: media keys, the system volume (a knob: turned the level, its text on the
    // SMK's card; pressed: mute). Every action answers SUCCESS, or UNAVAILABLE (no audio device)
    static class DeckPlugin
    {
        public const string ID = "com.arbi.deck";
        [System.Runtime.InteropServices.DllImport("user32.dll")]
        static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
        public static Action<byte> Key = delegate(byte vk) {   // (the tests: replaced, no key pressed)
            keybd_event(vk, 0, 0, UIntPtr.Zero);
            keybd_event(vk, 0, 2, UIntPtr.Zero);               // KEYEVENTF_KEYUP
        };
        public static Func<int> VolGet = delegate { return Vol.Get(Proto.VOL_OUT); };
        public static Func<int, int> VolSet = delegate(int pct) { return Vol.Set(Proto.VOL_OUT, pct); };
        static Func<V2Trigger, byte> Tap(byte vk)               // a media key on a press (a turn: one a detent)
        {
            return delegate(V2Trigger t) {
                if (t.Type == V2.T_PRESS) Key(vk);
                else if (t.Type == V2.T_TURN) for (int i = 0; i < Math.Min(8, Math.Abs((int)t.Value)); i++) Key(vk);
                return V2.SUCCESS;
            };
        }
        public static void Install(Helper h)
        {
            h.V2Add(ID, "media.playpause", Tap(0xB3));
            h.V2Add(ID, "media.next", Tap(0xB0));
            h.V2Add(ID, "media.prev", Tap(0xB1));
            V2Action vol = null;
            vol = h.V2Add(ID, "volume", delegate(V2Trigger t) {
                if (t.Type == V2.T_PRESS) {
                    Key(0xAD);                                  // VK_VOLUME_MUTE
                    return V2.SUCCESS;
                }
                if (t.Type != V2.T_TURN) return V2.SUCCESS;
                int v = VolGet();
                if (v < 0) return V2.UNAVAILABLE;
                v = VolSet(Vol.Step(v, 2 * t.Value));
                if (v < 0) return V2.UNAVAILABLE;
                h.V2Feedback(vol, "VOL " + v + "%");
                return V2.SUCCESS;
            });
        }
    }

    // a control on the SMK used: what the action is told
    class V2Trigger
    {
        public byte Type;                                       // V2.T_*
        public short Value;                                     // a turn's detents, a press's velocity ..
        public byte Kind, Page, Index;                          // the control (SELECT_UP's kinds: 5 a PATCH pad, 6 a knob)
    }

    class V2Action
    {
        public string Plugin, Action;                           // the stable identity ("com.arbi.cubase", "track.select")
        public Func<V2Trigger, byte> Run;                       // runs it: V2.SUCCESS, FAILED, BUSY ..
        public int Handle = -1;                                 // the SMK's runtime handle (-1: not registered now)
        public int Runs;
    }

    partial class Helper
    {
        public bool V2On;                                       // the SMK answered CAPABILITY_SYNC (this link)
        public ushort V2SmkCaps;
        public int V2Slots;
        public readonly List<V2Action> V2Actions = new List<V2Action>();
        public int V2Bad;                                       // (the tests) V2 reports dropped

        // an action this Deck can run (a plugin's): registered now when the SMK speaks V2, else at its DISCOVER
        public V2Action V2Add(string plugin, string action, Func<V2Trigger, byte> run)
        {
            if (!V2.IdOk(plugin) || !V2.IdOk(action)) throw new ArgumentException("V2: an id is 1.." + V2.ID_MAX + " characters, no spaces");
            V2Action a = V2Actions.Find(x => x.Plugin == plugin && x.Action == action);
            if (a == null) {
                a = new V2Action { Plugin = plugin, Action = action };
                V2Actions.Add(a);
            }
            a.Run = run;
            if (V2On) V2Register(V2Actions.IndexOf(a));
            return a;
        }
        public void V2Remove(V2Action a)
        {
            int i = V2Actions.IndexOf(a);
            if (i < 0) return;
            if (V2On && a.Handle >= 0) Send(V2.Msg(seq++, V2.UNREGISTER, (byte)i, (byte)a.Handle));
            a.Handle = -1;
            a.Run = null;                                       // (kept in the list: its index is its request number)
        }
        public void V2Feedback(V2Action a, string text)
        {
            if (!V2On || a.Handle < 0) return;
            byte[] t = Encoding.ASCII.GetBytes(text.Length > 16 ? text.Substring(0, 16) : text);
            byte[] p = new byte[2 + t.Length];
            p[0] = (byte)a.Handle;
            p[1] = V2.F_TEXT;
            Array.Copy(t, 0, p, 2, t.Length);
            Send(V2.Msg(seq++, V2.FEEDBACK, p));
        }
        public void V2Feedback(V2Action a, short value)
        {
            if (V2On && a.Handle >= 0) Send(V2.Msg(seq++, V2.FEEDBACK, (byte)a.Handle, V2.F_VALUE, (byte)value, (byte)(value >> 8)));
        }
        public void V2Led(V2Action a, bool on)
        {
            if (V2On && a.Handle >= 0) Send(V2.Msg(seq++, V2.FEEDBACK, (byte)a.Handle, V2.F_LED, (byte)(on ? 1 : 0)));
        }
        public bool V2Comp { get { return V2On && (V2SmkCaps & V2.C_COMP) != 0; } }   // the SMK has COMPANION pads / knobs
        // how a COMPANION pad (0..15) / knob (16..23) looks: its colour (the card, the pad's LED), pressed, its text
        public void V2Look(int i, System.Drawing.Color c, bool pressed, string text)
        {
            if (!V2Comp || i < 0 || i >= 24) return;
            string t = (text ?? "").Replace("\r", "").Replace("\n", " ").Replace("\\n", " ").Trim().ToUpperInvariant();
            StringBuilder sb = new StringBuilder();
            foreach (char ch in t) if (ch >= 0x20 && ch <= 0x7E && sb.Length < V2.LOOK_T) sb.Append(ch);
            byte[] tb = Encoding.ASCII.GetBytes(sb.ToString().TrimEnd());
            byte[] p = new byte[5 + tb.Length];
            p[0] = (byte)i; p[1] = c.R; p[2] = c.G; p[3] = c.B; p[4] = (byte)(pressed ? 1 : 0);
            Array.Copy(tb, 0, p, 5, tb.Length);
            Send(V2.Msg(seq++, V2.LOOK, p));
        }
        public void V2Update(V2Action a, byte[] par)
        {
            if (!V2On || a.Handle < 0 || par.Length > 16) return;
            byte[] p = new byte[3 + par.Length];
            p[0] = (byte)V2Actions.IndexOf(a);
            p[1] = (byte)a.Handle;
            p[2] = (byte)par.Length;
            Array.Copy(par, 0, p, 3, par.Length);
            Send(V2.Msg(seq++, V2.UPDATE, p));
        }

        // the SMK's HELLO (the link came up): V2 starts again from CAPABILITY_SYNC
        void V2Hello()
        {
            V2On = false;
            foreach (V2Action a in V2Actions) a.Handle = -1;
            v2Tries = 0;
            v2Said = false;
            V2Caps();
        }
        void V2Caps() { Send(V2.Msg(seq++, V2.CAPS, V2.VER, 0, (byte)V2.CAPS_DECK, (byte)(V2.CAPS_DECK >> 8), 0, V2.MAX)); }
        // CAPABILITY_SYNC goes out last in the burst after HELLO, and the SMK's receive ring (8) can drop it: V2 would
        // stay off for the whole link. Asked again once a second (the ping), up to V2_TRIES times, until it answers
        public const int V2_TRIES = 10;
        int v2Tries = V2_TRIES;
        bool v2Said;                                 // (V2_TRIES: none to do; V2Hello: 0)
        public void V2Retry()
        {
            if (V2On || v2Tries >= V2_TRIES) return;
            v2Tries++;
            Program.Log("V2: no answer to CAPABILITY_SYNC, asked again (" + v2Tries + ")");
            V2Caps();
        }
        void V2Register(int i)                                  // the request number: the action's index
        {
            V2Action a = V2Actions[i];
            if (a.Run == null || i > 255) return;
            if (V2Comp && a.Plugin == DeckPlugin.ID && (a.Action.StartsWith("sat.k") || a.Action.StartsWith("sat.e")))
                return;                                         // (COMPANION pads / knobs: no handle used; the SMK has 16)
            byte[] p = Encoding.ASCII.GetBytes("\0" + a.Plugin + "\0" + a.Action + "\0");
            p[0] = (byte)i;
            Send(V2.Msg(seq++, V2.REGISTER, p));
        }
        void V2In(byte[] m)
        {
            int n = m[4];
            if (m[2] != V2.VER || n > V2.MAX) { V2Bad++; return; }
            byte[] p = new byte[n];
            Array.Copy(m, 5, p, 0, n);
            switch (m[3]) {
            case V2.CAPS:
                if (n < 4) { V2Bad++; return; }
                V2On = true;
                V2SmkCaps = (ushort)(p[2] | p[3] << 8);
                V2Slots = n >= 5 ? p[4] : 0;
                if (!v2Said) Program.Log("V2: on, the SMK's caps " + V2SmkCaps + (V2Comp ? " (COMPANION pages)" : ""));
                v2Said = true;
                if (pushed) PushPatch(false);                   // (the PATCH pages pushed without V2: their actions now)
                SatLooks();                                     // (COMPANION pads: Companion's looks again)
                break;
            case V2.CONTROL:                                    // type, value (s16), kind (5 pad, 6 knob, 7 < >), page, index
                if (n < 6 || !V2On) { V2Bad++; return; }
                SatControl(p[0], (short)(p[1] | p[2] << 8), p[3], p[5]);
                break;
            case V2.DISCOVER:                                   // the SMK: register your actions (again)
                if (!V2On) { V2Bad++; return; }
                for (int i = 0; i < V2Actions.Count; i++) V2Register(i);
                break;
            case V2.RESULT:                                     // req, code, handle: a REGISTER's (req: the action's index)
                if (n < 3 || p[0] >= V2Actions.Count) { V2Bad++; return; }
                V2Actions[p[0]].Handle = p[1] == V2.SUCCESS && p[2] != 0xFF ? p[2] : -1;
                break;
            case V2.TRIGGER: {                                  // tseq, handle, type, value (s16), kind, page, index
                if (n < 8 || !V2On) { V2Bad++; return; }
                V2Action a = V2Actions.Find(x => x.Handle == p[1] && x.Run != null);
                byte code = V2.UNAVAILABLE;
                if (a != null) {
                    V2Trigger t = new V2Trigger { Type = p[2], Value = (short)(p[3] | p[4] << 8), Kind = p[5], Page = p[6], Index = p[7] };
                    try {
                        code = a.Run(t);
                        a.Runs++;
                    } catch (Exception) {
                        code = V2.FAILED;
                    }
                }
                Send(V2.Msg(seq++, V2.RESULT, p[0], code, p[1]));
                break;
            }
            default:
                V2Bad++;
                break;
            }
        }
    }
}
