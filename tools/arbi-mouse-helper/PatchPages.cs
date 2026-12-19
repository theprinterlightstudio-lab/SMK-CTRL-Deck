// ARBI Mouse Helper, stage 2p: the SMK-37's PATCH pages (MIDI CTRL). 16 pages, each 16 pads and 8 knobs; what each does
// is set here and kept in Documents\SMK37_Mouse\patch.ini (the master copy: the SMK gets it at every link when it
// differs), the 8-character slot titles too (the SMK keeps a copy, PP_INFO_UP's CRC says when it lost them).
//   firmware/arbi_midi/am_patch.c (the engine), am_hid.h (AM_VH_PP_*), keyboard and absolute pointer: HID IDs 3 / 4.
// Built with ArbiMouseHelper.cs (build-helper.bat).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Text;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    static class PP
    {
        public const byte PADS_UP = 0x39, KNOBS_UP = 0x3A, SEQ_UP = 0x3B, INFO_UP = 0x3C, RUN = 0x3D, STITLES_UP = 0x3E;
        public const byte SPOT_UP = 0x3F, SPOT_AT = 0x95;          // a sequence's window spot: where is it now? / there
        public const byte KSAVE_UP = 0x43;                         // SEQ REC held + a drag knob: the pointer is its spot
        public const byte PADS = 0x8D, KNOBS = 0x8E, SEQ = 0x8F, GET = 0x93, STITLES = 0x94;
        public const byte ACT = 0x96;                              // (V2) a plugin action slot: slot, plugin NUL action NUL
        public const int ACTS = 16, ACT_ID = 28;                   // the slots; an identity's room (27 + NUL), as am_patch.c
        public const byte TK_PPAGE = 3;                            // TITLES kind: a PATCH page's name
        public const byte SK_PAD = 5, SK_KNOB = 6, SK_PAGE = 7;    // SELECT_UP kinds
        public const byte SK_SHOWN = 8;                            // SELECT_UP 8 page sub: the page the SMK shows
        public const int PAGES = 16, PADS_N = 16, KNOBS_N = 8, SLOTS = 24, SEQS = 64, STEPS = 16, TN = 8;
        public const int PED = 16;                                 // (v13) a page's sustain pedal: pad slot 16 (PADS first 16, n 1)
        // (faders) a page's 4 faders and its pitch bend wheel; set 16 ALL PAGES (a page's own wins). FADERS / FADERS_UP: set,
        // 4 x 7, 4 x 6 titles, the bend 7; FMOVE_UP set fader value (a SYSTEM VOLUME fader moved); FGET_UP page (0xFF
        // none): its levels wanted; BEND_UP set s16 now (MOUSE DRAG SNAP); FVAL set fader value (0xFF none)
        public const byte FADERS = 0x99, FADERS_UP = 0x46, FMOVE_UP = 0x47, FGET_UP = 0x48, BEND_UP = 0x49, FVAL = 0x9A;
        public const int FSETS = 17, ALL = 16, FADERS_N = 4, FTN = 6, FREC = 59;
        public const byte SK_FADER = 9;                            // SELECT_UP kind: a PATCH fader (page * 4 + fader)
        public const int FT_NONE = 0, FT_CC = 1, FT_VOL = 2, FT_ACTION = 3, FT_LAST = 3;
        public static readonly string[] FT_NAMES = { "NONE", "MIDI CC", "SYSTEM VOLUME", "PLUGIN ACTION" };
        public const int FV_MASTER = 0, FV_MIC = 1, FV_APP = 2, FV_FOCUS = 3;
        public static readonly string[] FV_NAMES = { "MASTER VOLUME", "MIC VOLUME", "APP VOLUME", "FOCUSED APP VOLUME" };
        public static readonly string[] FV_SHORT = { "MASTER", "MIC", "APP", "FOCUS" };
        public const int BT_PITCH = 0, BT_DRAG = 1, BT_WHEEL = 2, BT_JOG = 3, BT_LAST = 3;
        public static readonly string[] BT_NAMES = { "PITCH BEND  (as before)", "MOUSE DRAG / MOVE", "MOUSE WHEEL", "JOG  (repeat a shortcut)" };
        public static readonly string[] BEND_BTNS = { "LEFT", "RIGHT", "MIDDLE", "NONE  (move only)" };   // (DRAG: Btn 1 2 4 0)
        public static string CleanFTitle(string t) { string s = CleanTitle(t); return s.Length > FTN ? s.Substring(0, FTN).TrimEnd() : s; }
        // a pad's action (am_patch.c AM_PK_*)
        public const int PK_NONE = 0, PK_CC = 1, PK_NOTE = 2, PK_MOVE = 3, PK_CLICK = 4, PK_RIGHT = 5, PK_MIDDLE = 6,
                         PK_KEY = 7, PK_TEXT = 8, PK_APP = 9, PK_MULTI = 10, PK_DRAG = 11, PK_SYSEX = 12, PK_ACTION = 13,
                         PK_LAST = 13;                         // (ACTION: a V2 plugin action, V2Link.cs)
        public const int PK_COMP = 14, KT_COMP = 9;                // (C_COMP) a COMPANION pad / knob: compiled from the
                                                                   // Satellite action sat.k<n> on pad n (sat.e<n>, knob n)
        public static readonly string[] PK_NAMES = { "NONE", "MIDI CC", "MIDI NOTE", "MOUSE MOVE", "CLICK", "RIGHT CLICK",
                                                     "MIDDLE CLICK", "SHORTCUT", "KEY STRING", "OPEN APP", "MULTI-ACTION",
                                                     "CLICK + DRAG", "SYSEX", "PLUGIN ACTION" };
        // a knob's (AM_KT_*); MOUSE's axis
        public const int KT_NONE = 0, KT_CC = 1, KT_MOUSE = 2, KT_CWMIDI = 3, KT_CWKEY = 4, KT_MDRAG = 5, KT_CDRAG = 6,
                         KT_CSNAP = 7, KT_ACTION = 8, KT_LAST = 8;
        public static bool KDrag(int t) { return t == KT_MDRAG || t == KT_CDRAG || t == KT_CSNAP; }
        public static readonly string[] DAXES = { "L R", "UP DN" };   // a drag knob's axis (CW: right / up)
        public static readonly string[] KT_NAMES = { "NONE", "MIDI CC", "MOUSE MOVE", "CW / CCW MIDI", "CW / CCW HOTKEY",
                                                     "MOUSE DRAG", "CLICK DRAG", "CLICK DRAG SNAP", "PLUGIN ACTION" };
        public static readonly string[] AXES = { "POINTER X", "POINTER Y", "WHEEL", "H WHEEL" };
        // a step (AM_SO_*); MOVE and TYPE are the helper's: MOVE = MOVEX + MOVEY, TYPE = one CHAR a character
        public const int SO_END = 0, SO_KEY = 1, SO_DOWN = 2, SO_UP = 3, SO_CHAR = 4, SO_DELAY = 5, SO_CC = 6, SO_NOTE = 7,
                         SO_CLICK = 8, SO_MOVEX = 9, SO_MOVEY = 10, SO_WHEEL = 11, SO_APP = 12, SO_NEXT = 13,
                         SO_BTNDN = 14, SO_BTNUP = 15,                 // (the absolute pointer's buttons: CLICK + DRAG)
                         SO_SX = 16,                                   // (a SysEx byte or two: SYSEX)
                         SO_SPOT = 17;                                 // (a window spot: the helper says where; b 1 glide)
        public const int SO_MOVE = 100, SO_TYPE = 101, SO_SYSEX = 102;   // (SYSEX: SX steps, S the hex)
        public static readonly int[] STEP_OPS = { SO_KEY, SO_DOWN, SO_UP, SO_TYPE, SO_DELAY, SO_CC, SO_NOTE, SO_CLICK, SO_MOVE,
                                                  SO_WHEEL, SO_APP, SO_SYSEX };
        public static readonly string[] STEP_NAMES = { "SHORTCUT (tap)", "KEYS DOWN (hold)", "ALL KEYS UP", "TYPE TEXT",
                                                       "DELAY", "MIDI CC", "MIDI NOTE", "CLICK", "MOVE POINTER", "WHEEL", "OPEN APP",
                                                       "SYSEX" };
        public static readonly string[] PORTS = { "ARBI MIDI", "ARBI KEYS", "BOTH" };
        // a knob's big view on the SMK while it is turned (am_patch.c AM_KV_*): by its kind (MIDI: the encoder), or set
        public static readonly string[] VIEWS = { "AUTO  (MIDI: ENCODER)", "ENCODER", "ARROWS  (CCW / CW)" };
        public static readonly string[] BUTTONS = { "LEFT", "RIGHT", "MIDDLE" };
        public static readonly string[] CLICK_MODES = { "CLICK", "DOWN", "UP" };

        // the keys (HID usages) the editor offers, and their names
        public static readonly List<KeyValuePair<string, int>> KEYS = MakeKeys();
        static List<KeyValuePair<string, int>> MakeKeys()
        {
            List<KeyValuePair<string, int>> l = new List<KeyValuePair<string, int>>();
            for (int i = 0; i < 26; i++) l.Add(new KeyValuePair<string, int>(((char)('A' + i)).ToString(), 0x04 + i));
            for (int i = 1; i <= 9; i++) l.Add(new KeyValuePair<string, int>(i.ToString(), 0x1D + i));
            l.Add(new KeyValuePair<string, int>("0", 0x27));
            for (int i = 1; i <= 12; i++) l.Add(new KeyValuePair<string, int>("F" + i, 0x39 + i));
            for (int i = 13; i <= 24; i++) l.Add(new KeyValuePair<string, int>("F" + i, 0x68 + i - 13));
            string[] n = { "ENTER", "ESC", "BKSP", "TAB", "SPACE", "-", "=", "[", "]", "\\", ";", "'", "`", ",", ".", "/",
                           "PRTSC", "SCRLK", "PAUSE", "INS", "HOME", "PGUP", "DEL", "END", "PGDN", "RIGHT", "LEFT", "DOWN", "UP",
                           "MENU", "KP/", "KP*", "KP-", "KP+", "KPENTER", "MUTE", "VOL UP", "VOL DOWN" };
            int[] u = { 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38,
                        0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50, 0x51, 0x52, 0x65, 0x54, 0x55, 0x56, 0x57, 0x58,
                        0x7F, 0x80, 0x81 };
            for (int i = 0; i < n.Length; i++) l.Add(new KeyValuePair<string, int>(n[i], u[i]));
            return l;
        }
        public static string KeyName(int usage)
        {
            foreach (KeyValuePair<string, int> k in KEYS) if (k.Value == usage) return k.Key;
            return usage == 0 ? "" : "KEY " + usage;
        }
        public static int KeyIndex(int usage)
        {
            for (int i = 0; i < KEYS.Count; i++) if (KEYS[i].Value == usage) return i;
            return -1;
        }
        public static string Combo(int mods, int key)                // "CTRL+SHIFT+C"
        {
            string[] mn = { "CTRL", "SHIFT", "ALT", "WIN" };
            List<string> p = new List<string>();
            for (int i = 0; i < 4; i++) if ((((mods | mods >> 4) >> i) & 1) != 0) p.Add(mn[i]);
            if (key != 0) p.Add(KeyName(key));
            return p.Count == 0 ? "-" : string.Join("+", p.ToArray());
        }
        // the US layout: a character's key | 0x200 shifted, 0 none (the firmware's AM_US_KEYS)
        static readonly byte[] US = {
            0x2C, 0x9E, 0xB4, 0xA0, 0xA1, 0xA2, 0xA4, 0x34, 0xA6, 0xA7, 0xA5, 0xAE, 0x36, 0x2D, 0x37, 0x38, 0x27, 0x1E, 0x1F,
            0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0xB3, 0x33, 0xB6, 0x2E, 0xB7, 0xB8, 0x9F, 0x84, 0x85, 0x86, 0x87, 0x88,
            0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B,
            0x9C, 0x9D, 0x2F, 0x31, 0x30, 0xA3, 0xAD, 0x35, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
            0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0xAF, 0xB1, 0xB0, 0xB5 };
        public static bool Typable(char c) { return c == '\n' || c == '\t' || (c >= 32 && c <= 126); }
        public const int SX_MAX = 48;                              // a SysEx message: at most (am_patch.c AM_PP_SXN)
        public static readonly string[] POSMODES = { "WINDOW  (follows the window)", "SCREEN  (a fixed point)" };
        // a screen point (pixels) as the SMK's absolute pointer has it: 0..32767 across the main screen
        public static void Norm(int px, int py, out int x, out int y)
        {
            System.Drawing.Rectangle r = Screen.PrimaryScreen.Bounds;
            x = Math.Max(0, Math.Min(32767, (int)((long)(px - r.Left) * 32767 / Math.Max(1, r.Width - 1))));
            y = Math.Max(0, Math.Min(32767, (int)((long)(py - r.Top) * 32767 / Math.Max(1, r.Height - 1))));
        }
        // a SysEx typed in hex ("F0 7E 7F 06 01 F7", "f07e7f060101f7", commas too): its bytes, F0 put in front and F7 at
        // the end when missing; null and why: not hex, a data byte past 7F, too long
        public static List<byte> SysEx(string hex, out string why)
        {
            List<byte> b = new List<byte>();
            string h = "";
            why = null;
            foreach (char c in (hex ?? "").Replace("0x", " ").Replace("0X", " "))
                if (Uri.IsHexDigit(c)) h += c;
                else if (c != ' ' && c != ',' && c != '\t' && c != '\r' && c != '\n' && c != '$') {
                    why = "not hex: '" + c + "'";
                    return null;
                }
            if (h.Length == 0) { why = "empty"; return null; }
            if (h.Length % 2 != 0) { why = "an odd number of hex digits"; return null; }
            for (int i = 0; i < h.Length; i += 2) b.Add(Convert.ToByte(h.Substring(i, 2), 16));
            if (b[0] != 0xF0) b.Insert(0, 0xF0);
            if (b[b.Count - 1] != 0xF7) b.Add(0xF7);
            for (int i = 1; i < b.Count - 1; i++)
                if (b[i] > 0x7F) { why = "byte " + (i + 1) + " is " + b[i].ToString("X2") + " (data: 00..7F)"; return null; }
            if (b.Count > SX_MAX) { why = b.Count + " bytes (at most " + SX_MAX + ")"; return null; }
            return b;
        }
        public static string Hex(List<byte> b)
        {
            StringBuilder s = new StringBuilder();
            foreach (byte x in b) s.Append(s.Length > 0 ? " " : "").Append(x.ToString("X2"));
            return s.ToString();
        }
        // a SysEx's steps for the SMK: SX a b (b 0xFF: none)
        public static void SxSteps(List<byte> b, List<byte[]> r)
        {
            for (int i = 0; i < b.Count; i += 2)
                r.Add(new byte[] { SO_SX, b[i], i + 1 < b.Count ? b[i + 1] : (byte)0xFF });
        }
        public static int UsKey(char c)
        {
            if (c == '\n') return 0x28;
            if (c == '\t') return 0x2B;
            if (c < 32 || c > 126) return 0;
            return (US[c - 32] & 0x7F) | ((US[c - 32] & 0x80) != 0 ? 0x200 : 0);
        }
        public static string CleanTitle(string t)                  // 8: A-Z 0-9 space (as the SMK keeps them)
        {
            StringBuilder b = new StringBuilder();
            foreach (char ch in (t ?? "").ToUpperInvariant())
                if (b.Length < TN && ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' '))
                    b.Append(ch);
            return b.ToString().TrimEnd();
        }
        public static uint Crc32(byte[] b)                         // (am_crc32)
        {
            uint c = 0xFFFFFFFFu;
            foreach (byte x in b) {
                c ^= x;
                for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
            }
            return ~c;
        }
        public static string B64(string s) { return Convert.ToBase64String(Encoding.UTF8.GetBytes(s ?? "")); }
        public static string Un64(string s)
        {
            try { return Encoding.UTF8.GetString(Convert.FromBase64String(s)); } catch (Exception) { return ""; }
        }
    }

    // a point inside a window (Ctrl + click in WINDOW mode): the window found again as the mouse pads find theirs
    // (Pick.Find: exe, title, class), the point its top-left + DX DY
    class PSpot
    {
        public int DX, DY;
        public string Exe = "", Title = "", Class = "";
        public bool Screen;                                        // (compiled only: a screen point NX NY, 0..32767)
        public int NX, NY;
        public PSpot Clone() { return (PSpot)MemberwiseClone(); }
        public PadEntry Entry()
        {
            PadEntry e = new PadEntry();
            e.Set = true; e.Window = true; e.DX = DX; e.DY = DY; e.Exe = Exe; e.Title = Title; e.Class = Class;
            return e;
        }
        public static PSpot In(WinInfo w, int x, int y)          // the point x y (pixels) in window w
        {
            PSpot s = new PSpot();
            s.DX = x - w.L; s.DY = y - w.T; s.Exe = w.Exe; s.Title = w.Title; s.Class = w.Class;
            return s;
        }
        public string Describe() { return "in \"" + (Title.Length > 28 ? Title.Substring(0, 28) + "..." : Title) + "\" +" + DX + ",+" + DY; }
        public static string Ser(PSpot s) { return s == null ? "" : PP.B64(s.DX + "|" + s.DY + "|" + s.Exe + "|" + s.Title + "|" + s.Class); }
        public static PSpot De(string t)
        {
            string[] f = PP.Un64(t ?? "").Split('|');
            if (f.Length < 5) return null;
            PSpot s = new PSpot();
            int.TryParse(f[0], out s.DX);
            int.TryParse(f[1], out s.DY);
            s.Exe = f[2]; s.Title = f[3]; s.Class = f[4];
            return s;
        }
        public static PSpot Copy(PSpot s) { return s == null ? null : s.Clone(); }
    }

    class PStep
    {
        public int Op = PP.SO_KEY, A, B;
        public string S = "";                                      // TYPE: the text; APP: the path
        public bool WinMode = true;                                // MOVE: a Ctrl + click is kept in its window (else the screen)
        public PSpot W;                                            // MOVE: the point in a window (null: A B on the screen)
        public PStep Clone() { PStep s = (PStep)MemberwiseClone(); s.W = PSpot.Copy(W); return s; }
        public string Describe()
        {
            switch (Op) {
            case PP.SO_KEY: return "SHORTCUT " + PP.Combo(A, B);
            case PP.SO_DOWN: return "HOLD " + PP.Combo(A, B);
            case PP.SO_UP: return "ALL KEYS UP";
            case PP.SO_TYPE: return "TYPE \"" + (S.Length > 24 ? S.Substring(0, 24) + "..." : S).Replace("\n", "⏎") + "\"" +
                                    (B == 1 ? " ⏎" : "");
            case PP.SO_DELAY: return "DELAY " + A + " ms";
            case PP.SO_CC: return "CC " + A + " = " + B;
            case PP.SO_NOTE: return B > 0 ? "NOTE " + A + " ON " + B : "NOTE " + A + " OFF";
            case PP.SO_CLICK: return PP.BUTTONS[Bit(A)] + " " + PP.CLICK_MODES[B % 3];
            case PP.SO_MOVE: return W != null ? "MOVE TO " + W.Describe() : "MOVE TO " + A + ", " + B;
            case PP.SO_WHEEL: return "WHEEL " + (A != 0 ? "V " + A : "") + (B != 0 ? " H " + B : "");
            case PP.SO_APP: return "OPEN " + Path.GetFileName(S);
            case PP.SO_SYSEX: return "SYSEX " + (S.Length > 30 ? S.Substring(0, 30) + "..." : S);
            }
            return "?";
        }
        static int Bit(int a) { return (a & 2) != 0 ? 1 : (a & 4) != 0 ? 2 : 0; }
        public string Ser() { return Op + ":" + A + ":" + B + ":" + PP.B64(S) + ":" + PSpot.Ser(W) + ":" + (WinMode ? 1 : 0); }
        public static PStep De(string t)
        {
            string[] f = t.Split(':');
            PStep s = new PStep();
            if (f.Length < 4) return null;
            int.TryParse(f[0], out s.Op);
            int.TryParse(f[1], out s.A);
            int.TryParse(f[2], out s.B);
            s.S = PP.Un64(f[3]);
            if (f.Length >= 6) {                                   // (the window spot: older files have none)
                s.W = f[4].Length > 0 ? PSpot.De(f[4]) : null;
                s.WinMode = f[5] != "0";
            }
            return s;
        }
    }

    class PPad
    {
        public int T, Ch, Port, A, B = 127, C, Col, X, Y;
        public int X2, Y2;                                         // CLICK + DRAG: the target (X Y: the start; A: the button)
        public bool Toggle, AtPoint;
        public bool Enter;                                         // KEY STRING: ENTER pressed after the text
        public bool WinMode = true;                                // a Ctrl + click is kept in its window (else the screen)
        public PSpot W, W2;                                        // the point / a drag's start, its target in a window (null:
                                                                   // X Y / X2 Y2 on the screen)
        public string Title = "", Text = "", App = "";
        public string Plugin = "", Action = "";                 // PLUGIN ACTION: its stable identity
        public List<PStep> Steps = new List<PStep>();
        public PPad Clone()
        {
            PPad p = (PPad)MemberwiseClone();
            p.W = PSpot.Copy(W);
            p.W2 = PSpot.Copy(W2);
            p.Steps = new List<PStep>();
            foreach (PStep s in Steps) p.Steps.Add(s.Clone());
            return p;
        }
        public string Describe()
        {
            switch (T) {
            case PP.PK_CC: return "CC " + A + (Toggle ? " TOGGLE" : "") + (Ch != 0 ? " CH" + (Ch + 1) : "");
            case PP.PK_NOTE: return "NOTE " + A + (Toggle ? " TOGGLE" : "") + (Ch != 0 ? " CH" + (Ch + 1) : "");
            case PP.PK_MOVE: return "MOVE " + X + "," + Y;
            case PP.PK_CLICK: case PP.PK_RIGHT: case PP.PK_MIDDLE:
                return PP.PK_NAMES[T] + (AtPoint ? " AT POINT" : "");
            case PP.PK_KEY: return PP.Combo(A, B);
            case PP.PK_TEXT: return "\"" + (Text.Length > 12 ? Text.Substring(0, 12) + "..." : Text).Replace("\n", "⏎") + "\"" +
                                    (Enter ? " ⏎" : "");
            case PP.PK_APP: return App.StartsWith(Helper.MUTE) ? Helper.MuteName(App) + " (toggle)" : "OPEN " + Path.GetFileNameWithoutExtension(App);
            case PP.PK_MULTI: return Steps.Count + (Steps.Count == 1 ? " STEP" : " STEPS");
            case PP.PK_DRAG: return (A == 2 ? "RIGHT " : A == 4 ? "MIDDLE " : "") + "DRAG " + X + "," + Y + " → " + X2 + "," + Y2;
            case PP.PK_SYSEX: return "SYSEX " + (Text.Length > 20 ? Text.Substring(0, 20) + "..." : Text);
            case PP.PK_ACTION: return Action.Length > 0 ? Action : "(no action)";
            }
            return "";
        }
        public bool Used { get { return T != 0 || Title.Length > 0; } }
    }

    // (faders) a PATCH fader: MIDI CC (A the CC, B at the bottom, C at the top), SYSTEM VOLUME (A: FV_*; APP: App the
    // program's exe), PLUGIN ACTION (its value 0..127 as a SET trigger)
    class PFader
    {
        public int T, Ch, Port, A, B, C = 127, Col;
        public string Title = "", App = "";
        public string Plugin = "", Action = "";
        public PFader Clone() { return (PFader)MemberwiseClone(); }
        public bool Used { get { return T != 0 || Title.Length > 0; } }
        public string Short()                                      // (the tile, the SMK's title when none: 6)
        {
            switch (T) {
            case PP.FT_CC: return "CC " + A;
            case PP.FT_VOL: return A == PP.FV_APP && App.Length > 0 ? Path.GetFileNameWithoutExtension(App).ToUpperInvariant() : PP.FV_SHORT[A & 3];
            case PP.FT_ACTION: return Action.Length > 0 ? Action : "PLUGIN";
            }
            return "";
        }
        public string Describe()
        {
            switch (T) {
            case PP.FT_CC: return "CC " + A + " " + B + ".." + C + (Ch != 0 ? " CH" + (Ch + 1) : "");
            case PP.FT_VOL: return PP.FV_NAMES[A & 3] + (A == PP.FV_APP ? ": " + (App.Length > 0 ? App : "(no app)") : "");
            case PP.FT_ACTION: return "PLUGIN " + (Action.Length > 0 ? Plugin + " / " + Action : "(no action)");
            }
            return "";
        }
    }
    // (faders) a PATCH page's pitch bend wheel: PITCH BEND, MOUSE DRAG SNAP (Speed, Btn 1 / 2 / 4), MOUSE WHEEL (Axis 0
    // vertical, 1 horizontal; Speed), JOG (bent up: UpMods UpKey, down: DnMods DnKey; Speed)
    class PBend
    {
        public int T, Speed = 8, Btn = 1, Axis, UpMods, UpKey = 0x4F, DnMods, DnKey = 0x50;
        public bool NoSnap;                                        // (DRAG) not snapped back: the button up at the centre, the pointer left there
        public string DragName()                                   // "DRAG SNAP V", "MOVE H"
        {
            return (Btn == 0 ? "MOVE" : "DRAG") + (NoSnap ? "" : " SNAP") + (Axis == 1 ? " H" : " V");
        }
        public PBend Clone() { return (PBend)MemberwiseClone(); }
        public bool Used { get { return T != 0; } }
        public string Describe()
        {
            switch (T) {
            case PP.BT_DRAG: return (Btn == 0 ? "MOUSE MOVE," : "MOUSE DRAG (" + PP.BUTTONS[Btn == 2 ? 1 : Btn == 4 ? 2 : 0] + " BUTTON),") +
                                    (Axis == 1 ? " LEFT / RIGHT" : " UP / DOWN") + (NoSnap ? "" : ", SNAP BACK") + " x" + Speed;
            case PP.BT_WHEEL: return (Axis == 1 ? "H WHEEL" : "WHEEL") + " x" + Speed;
            case PP.BT_JOG: return "JOG \u25B2 " + PP.Combo(UpMods, UpKey) + " / \u25BC " + PP.Combo(DnMods, DnKey) + " x" + Speed;
            }
            return "PITCH BEND";
        }
    }

    class PKnob
    {
        public int T, Ch, Port, A, B, C, D, Col;
        public int View;                                           // its big view while turned: 0 AUTO, 1 ENCODER, 2 ARROWS
        public string Title = "";
        public string Plugin = "", Action = "";                 // PLUGIN ACTION: its stable identity
        public int X, Y;                                           // a CLICK DRAG's spot on the screen (0..32767)
        public PSpot W;                                            // .. or in a window
        public bool WinMode = true;                                // a Ctrl + click / SEQ REC + turn: kept in its window
        public PKnob Clone() { PKnob k = (PKnob)MemberwiseClone(); k.W = PSpot.Copy(W); return k; }
        public bool HasSpot { get { return W != null || X != 0 || Y != 0; } }
        public string Describe()
        {
            switch (T) {
            case PP.KT_CC: return "CC " + A + (Ch != 0 ? " CH" + (Ch + 1) : "");
            case PP.KT_MOUSE: return PP.AXES[A % 4] + " x" + B;
            case PP.KT_CWMIDI: return "CW CC" + A + "=" + B + " / CCW CC" + C + "=" + D;
            case PP.KT_CWKEY: return "CW " + PP.Combo(A, B) + " / CCW " + PP.Combo(C, D);
            case PP.KT_MDRAG: case PP.KT_CDRAG: case PP.KT_CSNAP:
                return PP.KT_NAMES[T] + " " + PP.DAXES[A & 1] + " x" + B +
                       (T == PP.KT_MDRAG ? "" : HasSpot ? (W != null ? " " + W.Describe() : " at " + X + "," + Y) : " (no spot)");
            case PP.KT_ACTION: return "PLUGIN " + (Action.Length > 0 ? Plugin + " / " + Action : "(no action)");
            }
            return "";
        }
        public bool Used { get { return T != 0 || Title.Length > 0; } }
        // for a tile: a line or two that fit 70 px ("CW CC40=127" / "CCW CC41=1")
        public string Tile()
        {
            switch (T) {
            case PP.KT_CC: return "CC " + A + (Ch != 0 ? "\nCH " + (Ch + 1) : "");
            case PP.KT_MOUSE: return PP.AXES[A % 4] + "\nx" + B;
            case PP.KT_CWMIDI: return "\u25B6 CC" + A + "=" + B + "\n\u25C0 CC" + C + "=" + D;
            case PP.KT_CWKEY: return "\u25B6 " + PP.Combo(A, B) + "\n\u25C0 " + PP.Combo(C, D);
            case PP.KT_MDRAG: return "DRAG " + PP.DAXES[A & 1] + "\nx" + B;
            case PP.KT_CDRAG: case PP.KT_CSNAP:
                return (T == PP.KT_CDRAG ? "CLICK DRAG " : "DRAG SNAP ") + PP.DAXES[A & 1] + "\n" + (HasSpot ? (W != null ? "WINDOW" : "SCREEN") : "NO SPOT");
            case PP.KT_ACTION: return "PLUGIN\n" + (Action.Length > 0 ? Action : "-");
            }
            return "";
        }
    }

    // the 16 pages: what each pad / knob does (in the editor's words), the page names; compiled to the SMK's bytes
    class PatchBook
    {
        public PPad[,] Pad = new PPad[PP.PAGES, PP.PED + 1];      // (pad 16: the page's sustain pedal, v13)
        public PKnob[,] Knob = new PKnob[PP.PAGES, PP.KNOBS_N];
        public PFader[,] Fader = new PFader[PP.FSETS, PP.FADERS_N];   // (faders) set 16: ALL PAGES
        public PBend[] Bend = new PBend[PP.FSETS];
        // the fader / bend that plays on page p: its own, else ALL PAGES' (all: whether that is ALL's)
        public PFader FaderOn(int p, int i, out bool all)
        {
            all = !Fader[p, i].Used && Fader[PP.ALL, i].Used;
            return all ? Fader[PP.ALL, i] : Fader[p, i];
        }
        public PBend BendOn(int p, out bool all)
        {
            all = !Bend[p].Used && Bend[PP.ALL].Used;
            return all ? Bend[PP.ALL] : Bend[p];
        }
        public string[] PageName = new string[PP.PAGES];
        public string Path;
        public bool HasFile;                                       // patch.ini was there (else: the SMK's adopted)
        public PatchBook(string path)
        {
            Path = path;
            Clear();
            Load();
        }
        public void Clear()
        {
            for (int p = 0; p < PP.PAGES; p++) {
                PageName[p] = "";
                for (int i = 0; i <= PP.PED; i++) Pad[p, i] = new PPad();
                for (int i = 0; i < PP.KNOBS_N; i++) Knob[p, i] = new PKnob();
            }
            for (int s = 0; s < PP.FSETS; s++) {
                Bend[s] = new PBend();
                for (int i = 0; i < PP.FADERS_N; i++) Fader[s, i] = new PFader();
            }
        }
        public PatchBook Clone()
        {
            PatchBook b = (PatchBook)MemberwiseClone();
            b.Pad = new PPad[PP.PAGES, PP.PED + 1];
            b.Knob = new PKnob[PP.PAGES, PP.KNOBS_N];
            b.PageName = (string[])PageName.Clone();
            b.Fader = new PFader[PP.FSETS, PP.FADERS_N];
            b.Bend = new PBend[PP.FSETS];
            for (int s = 0; s < PP.FSETS; s++) {
                b.Bend[s] = Bend[s].Clone();
                for (int i = 0; i < PP.FADERS_N; i++) b.Fader[s, i] = Fader[s, i].Clone();
            }
            for (int p = 0; p < PP.PAGES; p++) {
                for (int i = 0; i <= PP.PED; i++) b.Pad[p, i] = Pad[p, i].Clone();
                for (int i = 0; i < PP.KNOBS_N; i++) b.Knob[p, i] = Knob[p, i].Clone();
            }
            return b;
        }
        public bool PageUsed(int p)
        {
            if (PageName[p].Length > 0) return true;
            for (int i = 0; i <= PP.PED; i++) if (Pad[p, i].Used) return true;
            for (int i = 0; i < PP.KNOBS_N; i++) if (Knob[p, i].Used) return true;
            for (int i = 0; i < PP.FADERS_N; i++) if (Fader[p, i].Used) return true;
            return Bend[p].Used;
        }
        public bool Any()
        {
            for (int p = 0; p < PP.PAGES; p++) if (PageUsed(p)) return true;
            for (int i = 0; i < PP.FADERS_N; i++) if (Fader[PP.ALL, i].Used) return true;
            return Bend[PP.ALL].Used;
        }
        // a slot's settings to put on another (copy and paste, a drag): "ITS OWN" colour made the one it shows (a pad's:
        // its number's; a knob's: its page's), so it looks the same where it lands
        public static PPad CopyOf(PPad d, int pad)
        {
            PPad c = d.Clone();
            if (c.Col == 0 && c.Used) c.Col = pad % 16 + 1;
            return c;
        }
        public static PKnob CopyOf(PKnob k, int page)
        {
            PKnob c = k.Clone();
            if (c.Col == 0 && c.Used) c.Col = page % 16 + 1;
            return c;
        }
        public string Ser()
        {
            StringBuilder b = new StringBuilder();
            b.AppendLine("; ARBI Mouse Helper: the SMK-37's PATCH pages (the master copy; the SMK gets it when it differs)");
            for (int p = 0; p < PP.PAGES; p++) {
                if (PageName[p].Length > 0) b.AppendLine("N" + p + "=" + PP.B64(PageName[p]));
                for (int i = 0; i <= PP.PED; i++) {                    // ("P3.16": page 4's pedal)
                    PPad d = Pad[p, i];
                    if (!d.Used) continue;
                    List<string> st = new List<string>();
                    foreach (PStep s in d.Steps) st.Add(s.Ser());
                    b.AppendLine("P" + p + "." + i + "=" + string.Join(",", new string[] {
                        d.T.ToString(), d.Ch.ToString(), d.Port.ToString(), d.A.ToString(), d.B.ToString(), d.C.ToString(),
                        d.Col.ToString(), d.X.ToString(), d.Y.ToString(), d.Toggle ? "1" : "0", d.AtPoint ? "1" : "0",
                        PP.B64(d.Title), PP.B64(d.Text), PP.B64(d.App), string.Join(";", st.ToArray()),
                        d.Enter ? "1" : "0", d.X2.ToString(), d.Y2.ToString(), PSpot.Ser(d.W), PSpot.Ser(d.W2),
                        d.WinMode ? "1" : "0", PP.B64(d.Plugin + "\n" + d.Action) }));
                }
                for (int i = 0; i < PP.KNOBS_N; i++) {
                    PKnob k = Knob[p, i];
                    if (!k.Used) continue;
                    b.AppendLine("K" + p + "." + i + "=" + string.Join(",", new string[] {
                        k.T.ToString(), k.Ch.ToString(), k.Port.ToString(), k.A.ToString(), k.B.ToString(), k.C.ToString(),
                        k.D.ToString(), k.Col.ToString(), PP.B64(k.Title), k.View.ToString(), k.X.ToString(), k.Y.ToString(),
                        PSpot.Ser(k.W), k.WinMode ? "1" : "0", PP.B64(k.Plugin + "\n" + k.Action) }));
                }
            }
            for (int s = 0; s < PP.FSETS; s++) {                   // (faders) "F16.2": ALL PAGES' fader 3
                for (int i = 0; i < PP.FADERS_N; i++) {
                    PFader f = Fader[s, i];
                    if (!f.Used) continue;
                    b.AppendLine("F" + s + "." + i + "=" + string.Join(",", new string[] {
                        f.T.ToString(), f.Ch.ToString(), f.Port.ToString(), f.A.ToString(), f.B.ToString(), f.C.ToString(),
                        f.Col.ToString(), PP.B64(f.Title), PP.B64(f.App), PP.B64(f.Plugin + "\n" + f.Action) }));
                }
                PBend e = Bend[s];
                if (e.Used)
                    b.AppendLine("B" + s + "=" + string.Join(",", new string[] { e.T.ToString(), e.Speed.ToString(), e.Btn.ToString(),
                        e.Axis.ToString(), e.UpMods.ToString(), e.UpKey.ToString(), e.DnMods.ToString(), e.DnKey.ToString(),
                        e.NoSnap ? "1" : "0" }));
            }
            return b.ToString();
        }
        public void Load()
        {
            try {
                if (Path == null || !File.Exists(Path)) return;
                HasFile = true;
                Deser(File.ReadAllLines(Path));
            } catch (Exception) {
            }
        }
        public void Deser(string[] lines)
        {
            Clear();
            foreach (string line in lines) {
                int eq = line.IndexOf('=');
                if (eq < 2 || line.StartsWith(";")) continue;
                string k = line.Substring(0, eq).Trim(), v = line.Substring(eq + 1).Trim();
                int p, i;
                if (k[0] == 'N' && int.TryParse(k.Substring(1), out p) && p >= 0 && p < PP.PAGES) {
                    PageName[p] = Titles.Clean(PP.Un64(v));
                    continue;
                }
                if (k[0] == 'B' && int.TryParse(k.Substring(1), out p) && p >= 0 && p < PP.FSETS) {   // (faders) a bend
                    string[] g = v.Split(',');
                    int[] q = new int[9];
                    for (int j = 0; j < 9 && j < g.Length; j++) int.TryParse(g[j], out q[j]);
                    PBend e = new PBend();
                    e.T = Math.Max(0, Math.Min(PP.BT_LAST, q[0])); e.Speed = Math.Max(1, Math.Min(16, q[1]));
                    e.Btn = q[2] == 2 || q[2] == 4 || q[2] == 0 ? q[2] : 1; e.Axis = q[3] & 1;
                    e.NoSnap = q[8] == 1;
                    e.UpMods = q[4] & 0xFF; e.UpKey = q[5] & 0xFF; e.DnMods = q[6] & 0xFF; e.DnKey = q[7] & 0xFF;
                    Bend[p] = e;
                    continue;
                }
                if (k[0] == 'F') {                                 // (faders) a fader
                    string[] fi = k.Substring(1).Split('.'), g = v.Split(',');
                    int s, j;
                    if (fi.Length != 2 || !int.TryParse(fi[0], out s) || !int.TryParse(fi[1], out j) || s < 0 || s >= PP.FSETS ||
                        j < 0 || j >= PP.FADERS_N || g.Length < 10) continue;
                    int[] q = new int[7];
                    for (int x = 0; x < 7; x++) int.TryParse(g[x], out q[x]);
                    PFader nf = new PFader();
                    nf.T = Math.Max(0, Math.Min(PP.FT_LAST, q[0])); nf.Ch = q[1] & 15; nf.Port = Math.Min(2, Math.Max(0, q[2]));
                    nf.A = q[3]; nf.B = q[4]; nf.C = q[5]; nf.Col = Math.Max(0, Math.Min(16, q[6]));
                    nf.Title = PP.CleanFTitle(PP.Un64(g[7]));
                    nf.App = PP.Un64(g[8]);
                    Ident(PP.Un64(g[9]), out nf.Plugin, out nf.Action);
                    Fader[s, j] = nf;
                    continue;
                }
                string[] pi = k.Substring(1).Split('.');
                if (pi.Length != 2 || !int.TryParse(pi[0], out p) || !int.TryParse(pi[1], out i) || p < 0 || p >= PP.PAGES || i < 0)
                    continue;
                string[] f = v.Split(',');
                int[] n = new int[11];
                for (int j = 0; j < 11 && j < f.Length; j++) int.TryParse(f[j], out n[j]);
                if (k[0] == 'P' && i <= PP.PED && f.Length >= 15) {
                    PPad d = new PPad();
                    d.T = n[0]; d.Ch = n[1]; d.Port = n[2]; d.A = n[3]; d.B = n[4]; d.C = n[5]; d.Col = n[6]; d.X = n[7]; d.Y = n[8];
                    d.Toggle = n[9] != 0; d.AtPoint = n[10] != 0;
                    d.Title = PP.CleanTitle(PP.Un64(f[11]));
                    d.Text = PP.Un64(f[12]);
                    d.App = PP.Un64(f[13]);
                    foreach (string s in f[14].Split(';')) {
                        PStep st = s.Length > 0 ? PStep.De(s) : null;
                        if (st != null) d.Steps.Add(st);
                    }
                    if (f.Length >= 18) {                          // (ENTER, the drag's target: older files have none)
                        d.Enter = f[15] == "1";
                        int.TryParse(f[16], out d.X2);
                        int.TryParse(f[17], out d.Y2);
                    }
                    if (f.Length >= 21) {                          // (the window spots: older files have none)
                        d.W = f[18].Length > 0 ? PSpot.De(f[18]) : null;
                        d.W2 = f[19].Length > 0 ? PSpot.De(f[19]) : null;
                        d.WinMode = f[20] != "0";
                    }
                    if (f.Length >= 22) Ident(PP.Un64(f[21]), out d.Plugin, out d.Action);   // (V2: older files have none)
                    Pad[p, i] = d;
                } else if (k[0] == 'K' && i < PP.KNOBS_N && f.Length >= 9) {
                    PKnob q = new PKnob();
                    q.T = n[0]; q.Ch = n[1]; q.Port = n[2]; q.A = n[3]; q.B = n[4]; q.C = n[5]; q.D = n[6]; q.Col = n[7];
                    q.Title = PP.CleanTitle(PP.Un64(f[8]));
                    if (f.Length >= 10) int.TryParse(f[9], out q.View);   // (older files: AUTO)
                    if (f.Length >= 14) {                          // (a drag knob's spot: older files have none)
                        int.TryParse(f[10], out q.X);
                        int.TryParse(f[11], out q.Y);
                        q.W = f[12].Length > 0 ? PSpot.De(f[12]) : null;
                        q.WinMode = f[13] != "0";
                    }
                    if (f.Length >= 15) Ident(PP.Un64(f[14]), out q.Plugin, out q.Action);
                    Knob[p, i] = q;
                }
            }
        }
        static void Ident(string s, out string plugin, out string action)   // "plugin\naction" (both valid, or none)
        {
            string[] a = s.Split('\n');
            bool ok = a.Length == 2 && V2.IdOk(a[0]) && V2.IdOk(a[1]);
            plugin = ok ? a[0] : "";
            action = ok ? a[1] : "";
        }
        public void Save()
        {
            try {
                if (Path == null) return;
                File.WriteAllText(Path, Ser());
                HasFile = true;
            } catch (Exception) {
            }
        }

        // ---- the SMK's bytes ----
        public class Compiled
        {
            public byte[][] Pads = new byte[PP.PAGES][];           // 17 x 12 a page (the 17th: the pedal, v13)
            public byte[][] Knobs = new byte[PP.PAGES][];          // 8 x 7
            public byte[][] Pool = new byte[PP.SEQS][];            // 16 x 3
            public byte[] Titles = new byte[PP.PAGES * PP.SLOTS * PP.TN];
            public List<string> StepApps = new List<string>();     // a step's app (index: its a)
            public List<PSpot> Spots = new List<PSpot>();          // the window spots (a SPOT's a): the helper answers
                                                                   // the SMK's AM_VH_PP_SPOT_UP with them
            public int SeqsUsed;
            public string Error;
            public string[,] Acts = new string[PP.ACTS, 2];        // (V2) the plugin action slots: plugin, action
            public byte[] ActBytes = new byte[PP.ACTS * 2 * PP.ACT_ID];   // .. as the SMK keeps them (their CRC)
            public byte[][] Faders = new byte[PP.FSETS][];         // (faders) 4 x 7, 4 x 6 titles, the bend 7
        }
        // a plugin action's slot (the same identity: the same slot; -1: all 16 taken)
        static int ActSlot(Compiled c, string plugin, string action)
        {
            for (int s = 0; s < PP.ACTS; s++) {
                if (c.Acts[s, 0] == null) {
                    c.Acts[s, 0] = plugin;
                    c.Acts[s, 1] = action;
                    byte[] a = Encoding.ASCII.GetBytes(plugin), b = Encoding.ASCII.GetBytes(action);
                    Array.Copy(a, 0, c.ActBytes, s * 2 * PP.ACT_ID, a.Length);
                    Array.Copy(b, 0, c.ActBytes, (s * 2 + 1) * PP.ACT_ID, b.Length);
                    return s;
                }
                if (c.Acts[s, 0] == plugin && c.Acts[s, 1] == action) return s;
            }
            return -1;
        }
        // a PLUGIN ACTION pad / knob: its slot; none (no identity, 16 taken, or the SMK not V2: actions false): 0 type
        static int ActOf(Compiled c, bool actions, string plugin, string action, string where)
        {
            if (!actions || !V2.IdOk(plugin) || !V2.IdOk(action)) return -1;
            int s = ActSlot(c, plugin, action);
            if (s < 0) c.Error = "Too many plugin actions: the SMK keeps 16 (" + where + " left out).";
            return s;
        }
        static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
        static byte Cp(int ch, int port, bool toggle, bool point)
        {
            return (byte)((ch & 15) | (Clamp(port, 0, 2) << 4) | (toggle ? 0x40 : 0) | (point ? 0x80 : 0));
        }
        // a window spot's step (b 1: glided to); its number in the compiled list (256 at most)
        static byte[] Spot(Compiled c, PSpot w, int glide)
        {
            if (c.Spots.Count >= 256) {
                c.Error = "Too many window points (256 at most).";
                return new byte[] { PP.SO_DELAY, 0, 0 };
            }
            c.Spots.Add(w);
            return new byte[] { PP.SO_SPOT, (byte)(c.Spots.Count - 1), (byte)glide };
        }
        // a pad's steps as the SMK runs them (3 B each, no END)
        static List<byte[]> Raw(PPad d, Compiled c)
        {
            List<byte[]> r = new List<byte[]>();
            if (d.T == PP.PK_TEXT) {
                foreach (char ch in d.Text.Replace("\r\n", "\n"))
                    if (PP.Typable(ch)) r.Add(new byte[] { PP.SO_CHAR, (byte)ch, 0 });
                if (d.Enter) r.Add(new byte[] { PP.SO_KEY, 0, 0x28 });   // (ENTER tapped after the text)
                return r;
            }
            if (d.T == PP.PK_SYSEX) {                                  // its bytes, two a step
                string why;
                List<byte> sx = PP.SysEx(d.Text, out why);
                if (sx != null) PP.SxSteps(sx, r);
                return r;
            }
            if (d.T == PP.PK_DRAG) {                                   // to the start, the button down, 4 moves, up
                int btn = (d.A & 7) != 0 ? d.A & 7 : 1;
                int x0 = Clamp(d.X, 0, 32767), y0 = Clamp(d.Y, 0, 32767), x1 = Clamp(d.X2, 0, 32767), y1 = Clamp(d.Y2, 0, 32767);
                if (d.W != null) r.Add(Spot(c, d.W, 0));               // (in a window: where the helper says it is now)
                else {
                    r.Add(new byte[] { PP.SO_MOVEX, (byte)x0, (byte)(x0 >> 8) });
                    r.Add(new byte[] { PP.SO_MOVEY, (byte)y0, (byte)(y0 >> 8) });
                }
                r.Add(new byte[] { PP.SO_DELAY, 50, 0 });
                r.Add(new byte[] { PP.SO_BTNDN, (byte)btn, 0 });
                r.Add(new byte[] { PP.SO_DELAY, 80, 0 });
                if (d.W2 != null || d.W != null) {                     // a window's point: glided to it, or jumped
                    if (d.W2 != null) r.Add(Spot(c, d.W2, 1));
                    else {
                        r.Add(new byte[] { PP.SO_MOVEX, (byte)x1, (byte)(x1 >> 8) });
                        r.Add(new byte[] { PP.SO_MOVEY, (byte)y1, (byte)(y1 >> 8) });
                    }
                    r.Add(new byte[] { PP.SO_DELAY, 80, 0 });
                    r.Add(new byte[] { PP.SO_BTNUP, (byte)btn, 0 });
                    return r;
                }
                for (int k = 1; k <= 4; k++) {                         // (in steps: some programs need to see it move)
                    int x = x0 + (x1 - x0) * k / 4, y = y0 + (y1 - y0) * k / 4;
                    r.Add(new byte[] { PP.SO_MOVEX, (byte)x, (byte)(x >> 8) });
                    r.Add(new byte[] { PP.SO_MOVEY, (byte)y, (byte)(y >> 8) });
                    r.Add(new byte[] { PP.SO_DELAY, (byte)(k < 4 ? 25 : 80), 0 });
                }
                r.Add(new byte[] { PP.SO_BTNUP, (byte)btn, 0 });
                return r;
            }
            foreach (PStep s in d.Steps) {
                switch (s.Op) {
                case PP.SO_TYPE:
                    foreach (char ch in (s.S ?? "").Replace("\r\n", "\n"))
                        if (PP.Typable(ch)) r.Add(new byte[] { PP.SO_CHAR, (byte)ch, 0 });
                    if (s.B == 1) r.Add(new byte[] { PP.SO_KEY, 0, 0x28 });   // (ENTER after the text)
                    break;
                case PP.SO_MOVE: {
                    if (s.W != null) { r.Add(Spot(c, s.W, 0)); break; }   // (in a window: where the helper says)
                    int x = Clamp(s.A, 0, 32767), y = Clamp(s.B, 0, 32767);
                    r.Add(new byte[] { PP.SO_MOVEX, (byte)x, (byte)(x >> 8) });
                    r.Add(new byte[] { PP.SO_MOVEY, (byte)y, (byte)(y >> 8) });
                    break;
                }
                case PP.SO_DELAY:
                    for (int ms = Clamp(s.A, 0, 600000); ms > 0; ms -= 60000) {
                        int m = Math.Min(ms, 60000);
                        r.Add(new byte[] { PP.SO_DELAY, (byte)m, (byte)(m >> 8) });
                    }
                    break;
                case PP.SO_APP: {
                    int k = c.StepApps.IndexOf(s.S ?? "");
                    if (k < 0) { k = c.StepApps.Count; c.StepApps.Add(s.S ?? ""); }
                    r.Add(new byte[] { PP.SO_APP, (byte)Math.Min(k, 255), 0 });
                    break;
                }
                case PP.SO_CC:
                case PP.SO_NOTE:
                    r.Add(new byte[] { (byte)s.Op, (byte)Clamp(s.A, 0, 127), (byte)Clamp(s.B, 0, 127) });
                    break;
                case PP.SO_CLICK:
                    r.Add(new byte[] { PP.SO_CLICK, (byte)(s.A & 7), (byte)Clamp(s.B, 0, 2) });
                    break;
                case PP.SO_SYSEX: {
                    string why;
                    List<byte> sx = PP.SysEx(s.S, out why);
                    if (sx != null) PP.SxSteps(sx, r);
                    break;
                }
                case PP.SO_WHEEL:
                    r.Add(new byte[] { PP.SO_WHEEL, (byte)(sbyte)Clamp(s.A, -127, 127), (byte)(sbyte)Clamp(s.B, -127, 127) });
                    break;
                case PP.SO_KEY:
                case PP.SO_DOWN:
                    r.Add(new byte[] { (byte)s.Op, (byte)(s.A & 0xFF), (byte)(s.B & 0xFF) });
                    break;
                case PP.SO_UP:
                    r.Add(new byte[] { PP.SO_UP, 0, 0 });
                    break;
                }
            }
            return r;
        }
        // into sequences: 16 a sequence, longer: 15 + NEXT; the first sequence's number (-1: no room)
        static int Place(List<byte[]> r, Compiled c)
        {
            int first = c.SeqsUsed, i = 0;
            if (r.Count == 0) {
                if (c.SeqsUsed >= PP.SEQS) return -1;
                c.Pool[c.SeqsUsed++] = new byte[48];
                return first;
            }
            while (i < r.Count) {
                if (c.SeqsUsed >= PP.SEQS) return -1;
                byte[] s = new byte[48];
                int n = r.Count - i <= 16 ? r.Count - i : 15;
                for (int j = 0; j < n; j++) Array.Copy(r[i + j], 0, s, 3 * j, 3);
                i += n;
                int me = c.SeqsUsed++;
                if (i < r.Count) { s[45] = PP.SO_NEXT; s[46] = (byte)(me + 1); }
                c.Pool[me] = s;
            }
            return first;
        }
        // actions false: the PLUGIN ACTION pads / knobs left out (an SMK without V2 would refuse their page); comp: the
        // SMK has COMPANION pads / knobs: the Satellite's sat.k<n> on pad n, sat.e<n> on knob n one (no plugin slot)
        public static bool SatPad(PPad d, int i) { return i < PP.PADS_N && d.T == PP.PK_ACTION && d.Plugin == DeckPlugin.ID && d.Action == "sat.k" + i; }
        public static bool SatKnob(PKnob k, int i) { return k.T == PP.KT_ACTION && k.Plugin == DeckPlugin.ID && k.Action == "sat.e" + i; }
        public Compiled Compile(bool actions = true, bool comp = false)
        {
            Compiled c = new Compiled();
            for (int p = 0; p < PP.PAGES; p++) {
                c.Pads[p] = new byte[(PP.PED + 1) * 12];
                c.Knobs[p] = new byte[8 * 7];
                for (int i = 0; i <= PP.PED; i++) {
                    PPad d = Pad[p, i];
                    string where = "page " + (p + 1) + (i == PP.PED ? " pedal" : " pad " + (i + 1));
                    byte[] o = new byte[12];
                    o[0] = (byte)Clamp(d.T, 0, PP.PK_LAST);
                    o[1] = Cp(d.Ch, d.Port, d.Toggle && (d.T == PP.PK_CC || d.T == PP.PK_NOTE), d.AtPoint);
                    o[5] = (byte)Clamp(d.Col, 0, 16);
                    int x = Clamp(d.X, 0, 32767), y = Clamp(d.Y, 0, 32767);
                    o[6] = (byte)x; o[7] = (byte)(x >> 8); o[8] = (byte)y; o[9] = (byte)(y >> 8);
                    switch (d.T) {
                    case PP.PK_CC:
                    case PP.PK_NOTE:
                        o[2] = (byte)Clamp(d.A, 0, 127); o[3] = (byte)Clamp(d.B, 0, 127); o[4] = (byte)Clamp(d.C, 0, 127);
                        break;
                    case PP.PK_KEY:
                        o[2] = (byte)(d.A & 0xFF); o[3] = (byte)(d.B & 0xFF);
                        break;
                    case PP.PK_MOVE:
                    case PP.PK_CLICK:
                    case PP.PK_RIGHT:
                    case PP.PK_MIDDLE: {                           // a point in a window: SPOT (CLICK: the button down)
                        if (d.W == null || (d.T != PP.PK_MOVE && !d.AtPoint)) break;
                        List<byte[]> r = new List<byte[]>();
                        r.Add(Spot(c, d.W, 0));
                        if (d.T != PP.PK_MOVE)
                            r.Add(new byte[] { PP.SO_BTNDN, (byte)(d.T == PP.PK_RIGHT ? 2 : d.T == PP.PK_MIDDLE ? 4 : 1), 0 });
                        int s = Place(r, c);
                        if (s < 0) {
                            c.Error = "Too many steps: the SMK keeps 64 x 16 (" + where + " left out).";
                            o[0] = 0;
                        } else {
                            o[1] |= 0x40;                          // (am_patch.c AM_PC_WIN)
                            o[2] = (byte)s;
                        }
                        break;
                    }
                    case PP.PK_ACTION: {
                        if (comp && SatPad(d, i)) { o[0] = PP.PK_COMP; break; }
                        int s = ActOf(c, actions, d.Plugin, d.Action, where);
                        if (s < 0) o[0] = 0; else o[2] = (byte)s;
                        break;
                    }
                    case PP.PK_TEXT:
                    case PP.PK_MULTI:
                    case PP.PK_DRAG:
                    case PP.PK_SYSEX: {
                        int s = Place(Raw(d, c), c);
                        if (s < 0) {
                            c.Error = "Too many steps: the SMK keeps 64 x 16 (" + where + " left out).";
                            o[0] = 0;
                        } else
                            o[2] = (byte)s;
                        break;
                    }
                    }
                    Array.Copy(o, 0, c.Pads[p], 12 * i, 12);
                    if (i < PP.PADS_N) Put(c.Titles, p * PP.SLOTS + i, d.Title);   // (the pedal: no title)
                }
                for (int i = 0; i < PP.KNOBS_N; i++) {
                    PKnob k = Knob[p, i];
                    byte[] o = new byte[7];
                    o[0] = (byte)Clamp(k.T, 0, PP.KT_LAST);
                    o[1] = Cp(k.Ch, k.Port, k.View == 1, k.View == 2);    // (bit 6 ENCODER, bit 7 ARROWS: AM_KV_*)
                    o[6] = (byte)Clamp(k.Col, 0, 16);
                    if (k.T == PP.KT_CC) o[2] = (byte)Clamp(k.A, 0, 127);
                    else if (k.T == PP.KT_MOUSE) { o[2] = (byte)Clamp(k.A, 0, 3); o[3] = (byte)Clamp(k.B, 1, 16); }
                    else if (k.T == PP.KT_CWMIDI) {
                        o[2] = (byte)Clamp(k.A, 0, 127); o[3] = (byte)Clamp(k.B, 0, 127);
                        o[4] = (byte)Clamp(k.C, 0, 127); o[5] = (byte)Clamp(k.D, 0, 127);
                    } else if (k.T == PP.KT_CWKEY) {
                        o[2] = (byte)k.A; o[3] = (byte)k.B; o[4] = (byte)k.C; o[5] = (byte)k.D;
                    } else if (k.T == PP.KT_ACTION && comp && SatKnob(k, i)) {
                        o[0] = PP.KT_COMP;
                    } else if (k.T == PP.KT_ACTION) {
                        int s = ActOf(c, actions, k.Plugin, k.Action, "page " + (p + 1) + " knob " + (i + 1));
                        if (s < 0) o[0] = 0; else o[2] = (byte)s;
                    } else if (PP.KDrag(k.T)) {                    // axis, speed, the spot (0xFF none), the button
                        o[2] = (byte)(k.A & 1); o[3] = (byte)Clamp(k.B, 1, 16);
                        int d = k.D & 7;
                        o[5] = (byte)(d == 2 || d == 4 ? d : 1);
                        o[4] = 0xFF;
                        if (k.T != PP.KT_MDRAG && k.HasSpot) {
                            PSpot sp = k.W;
                            if (sp == null) { sp = new PSpot(); sp.Screen = true; sp.NX = Clamp(k.X, 0, 32767); sp.NY = Clamp(k.Y, 0, 32767); }
                            byte[] st = Spot(c, sp, 0);
                            if (st[0] == PP.SO_SPOT) o[4] = st[1];
                        }
                    }
                    Array.Copy(o, 0, c.Knobs[p], 7 * i, 7);
                    Put(c.Titles, p * PP.SLOTS + 16 + i, k.Title);
                }
            }
            for (int s = 0; s < PP.SEQS; s++)
                if (c.Pool[s] == null) c.Pool[s] = new byte[48];
            for (int s = 0; s < PP.FSETS; s++) c.Faders[s] = FaderBytes(c, s, actions);
            return c;
        }
        // (faders) a set's bytes as the SMK keeps them (am_patch.c am_pfader_t, the titles, am_pbend_t)
        byte[] FaderBytes(Compiled c, int s, bool actions)
        {
            byte[] o = new byte[PP.FREC];
            for (int i = 0; i < PP.FADERS_N; i++) {
                PFader f = Fader[s, i];
                int at = 7 * i;
                o[at] = (byte)Clamp(f.T, 0, PP.FT_LAST);
                o[at + 6] = (byte)Clamp(f.Col, 0, 16);
                if (f.T == PP.FT_CC) {
                    o[at + 1] = Cp(f.Ch, f.Port, false, false);
                    o[at + 2] = (byte)Clamp(f.A, 0, 127); o[at + 3] = (byte)Clamp(f.B, 0, 127); o[at + 4] = (byte)Clamp(f.C, 0, 127);
                } else if (f.T == PP.FT_VOL) {
                    o[at + 2] = (byte)(f.A & 3);
                } else if (f.T == PP.FT_ACTION) {
                    int a = ActOf(c, actions, f.Plugin, f.Action, (s == PP.ALL ? "ALL PAGES" : "page " + (s + 1)) + " fader " + (i + 1));
                    if (a < 0) o[at] = 0; else o[at + 2] = (byte)a;
                }
                string t = PP.CleanFTitle(f.Title.Length > 0 ? f.Title : f.T == PP.FT_VOL && f.A == PP.FV_APP ? f.Short() : "");
                for (int k = 0; k < PP.FTN; k++) o[28 + 6 * i + k] = (byte)(k < t.Length ? t[k] : 0);
            }
            PBend e = Bend[s];
            int b = 52;
            o[b] = (byte)Clamp(e.T, 0, PP.BT_LAST);
            if (e.T == PP.BT_DRAG) {
                o[b + 1] = (byte)Clamp(e.Speed, 1, 16); o[b + 2] = (byte)(e.Btn == 2 || e.Btn == 4 || e.Btn == 0 ? e.Btn : 1);
                o[b + 3] = (byte)(e.Axis & 1); o[b + 4] = (byte)(e.NoSnap ? 1 : 0);   // (am_pbend_t c, d)
            }

            else if (e.T == PP.BT_WHEEL) { o[b + 1] = (byte)(e.Axis & 1); o[b + 2] = (byte)Clamp(e.Speed, 1, 16); }
            else if (e.T == PP.BT_JOG) {
                o[b + 1] = (byte)e.UpMods; o[b + 2] = (byte)e.UpKey; o[b + 3] = (byte)e.DnMods; o[b + 4] = (byte)e.DnKey;
                o[b + 5] = (byte)Clamp(e.Speed, 1, 16);
                if (e.UpKey == 0 && e.DnKey == 0) o[b] = 0;        // (no key: the SMK would refuse it)
            }
            return o;
        }

        static void Put(byte[] t, int slot, string title)
        {
            string s = PP.CleanTitle(title);
            for (int k = 0; k < PP.TN; k++) t[slot * PP.TN + k] = (byte)(k < s.Length ? s[k] : 0);
        }

        // ---- the SMK's bytes back to the editor's words (a new PC: the SMK's pages adopted) ----
        public void Adopt(byte[][] pads, byte[][] knobs, byte[][] pool, byte[] titles)
        {
            Clear();
            for (int p = 0; p < PP.PAGES; p++) {
                for (int i = 0; i <= PP.PED && 12 * i + 12 <= pads[p].Length; i++) {   // (and its pedal, v13)
                    byte[] o = new byte[12];
                    Array.Copy(pads[p], 12 * i, o, 0, 12);
                    PPad d = new PPad();
                    d.T = o[0] <= PP.PK_LAST ? o[0] : 0;
                    d.Ch = o[1] & 15; d.Port = Math.Min(2, (o[1] >> 4) & 3);
                    d.Toggle = (o[1] & 0x40) != 0; d.AtPoint = (o[1] & 0x80) != 0;
                    d.A = o[2]; d.B = o[3]; d.C = o[4]; d.Col = o[5];
                    d.X = o[6] | o[7] << 8; d.Y = o[8] | o[9] << 8;
                    if (d.T == PP.PK_TEXT || d.T == PP.PK_MULTI || d.T == PP.PK_DRAG || d.T == PP.PK_SYSEX) {
                        d.Steps = Decode(pool, o[2]);
                        d.A = 0;
                        if (d.T == PP.PK_TEXT) {
                            StringBuilder b = new StringBuilder();
                            foreach (PStep s in d.Steps) if (s.Op == PP.SO_TYPE) b.Append(s.S);
                            d.Text = b.ToString();
                            PStep last = d.Steps.Count > 0 ? d.Steps[d.Steps.Count - 1] : null;
                            d.Enter = last != null && ((last.Op == PP.SO_KEY && last.A == 0 && last.B == 0x28) ||
                                                       (last.Op == PP.SO_TYPE && last.B == 1));
                            d.Steps.Clear();
                        } else if (d.T == PP.PK_SYSEX) {          // its one SYSEX step: the hex
                            d.Text = d.Steps.Count > 0 && d.Steps[0].Op == PP.SO_SYSEX ? d.Steps[0].S : "";
                            d.Steps.Clear();
                        } else if (d.T == PP.PK_DRAG) {           // the first MOVE the start, the last the target
                            bool first = true;
                            foreach (PStep s in d.Steps) {
                                if (s.Op == PP.SO_MOVE) {
                                    if (first) { d.X = s.A; d.Y = s.B; first = false; }
                                    d.X2 = s.A; d.Y2 = s.B;
                                } else if (s.Op == PP.SO_BTNDN) d.A = s.A & 7;
                            }
                            d.Steps.Clear();
                        }
                    }
                    d.Title = i < PP.PADS_N ? Get(titles, p * PP.SLOTS + i) : "";
                    Pad[p, i] = d;
                }
                for (int i = 0; i < PP.KNOBS_N; i++) {
                    PKnob k = new PKnob();
                    int o = 7 * i;
                    k.T = knobs[p][o] <= PP.KT_LAST ? knobs[p][o] : 0;
                    k.Ch = knobs[p][o + 1] & 15; k.Port = Math.Min(2, (knobs[p][o + 1] >> 4) & 3);
                    k.A = knobs[p][o + 2]; k.B = knobs[p][o + 3]; k.C = knobs[p][o + 4]; k.D = knobs[p][o + 5];
                    k.Col = knobs[p][o + 6];
                    k.View = (knobs[p][o + 1] & 0x40) != 0 ? 1 : (knobs[p][o + 1] & 0x80) != 0 ? 2 : 0;
                    k.Title = Get(titles, p * PP.SLOTS + 16 + i);
                    Knob[p, i] = k;
                }
            }
        }
        public void AdoptTitles(byte[] t)
        {
            for (int p = 0; p < PP.PAGES; p++) {
                for (int i = 0; i < PP.PADS_N; i++) Pad[p, i].Title = Get(t, p * PP.SLOTS + i);
                for (int i = 0; i < PP.KNOBS_N; i++) Knob[p, i].Title = Get(t, p * PP.SLOTS + 16 + i);
            }
        }
        static string Get(byte[] t, int slot)
        {
            if (t == null) return "";
            StringBuilder b = new StringBuilder();
            for (int k = 0; k < PP.TN && t[slot * PP.TN + k] != 0; k++) b.Append((char)t[slot * PP.TN + k]);
            return PP.CleanTitle(b.ToString());
        }
        public static List<PStep> Decode(byte[][] pool, int seq)
        {
            List<PStep> l = new List<PStep>();
            int hops = 0, step = 0, mx = -1;
            while (seq < PP.SEQS && step < PP.STEPS && hops <= 16) {
                int op = pool[seq][3 * step], a = pool[seq][3 * step + 1], b = pool[seq][3 * step + 2];
                step++;
                if (op == PP.SO_END) break;
                if (op == PP.SO_NEXT) { seq = a; step = 0; hops++; continue; }
                PStep s = new PStep();
                s.Op = op; s.A = a; s.B = b;
                if (op == PP.SO_CHAR) {
                    PStep last = l.Count > 0 ? l[l.Count - 1] : null;
                    if (last != null && last.Op == PP.SO_TYPE && last.B == 0) { last.S += (char)a; continue; }   // (after its ENTER: a new one)
                    s.Op = PP.SO_TYPE; s.S = ((char)a).ToString(); s.A = 0;
                } else if (op == PP.SO_KEY && a == 0 && b == 0x28 && l.Count > 0 && l[l.Count - 1].Op == PP.SO_TYPE &&
                           l[l.Count - 1].B == 0) {
                    l[l.Count - 1].B = 1;                             // (typed text, then ENTER: the text's ENTER)
                    continue;
                } else if (op == PP.SO_MOVEX) { mx = a | b << 8; continue; }
                else if (op == PP.SO_MOVEY) { s.Op = PP.SO_MOVE; s.A = Math.Max(0, mx); s.B = a | b << 8; }
                else if (op == PP.SO_DELAY) { s.A = a | b << 8; s.B = 0; }
                else if (op == PP.SO_WHEEL) { s.A = (sbyte)a; s.B = (sbyte)b; }
                else if (op == PP.SO_APP) { s.S = ""; }
                else if (op == PP.SO_SPOT) { s.Op = PP.SO_MOVE; s.A = s.B = 0; }   // (the window: the helper's, not the SMK's)
                else if (op == PP.SO_SX) {
                    PStep last = l.Count > 0 ? l[l.Count - 1] : null;
                    string add = a.ToString("X2") + (b != 0xFF ? " " + b.ToString("X2") : "");
                    if (last != null && last.Op == PP.SO_SYSEX && !last.S.EndsWith("F7")) { last.S += " " + add; continue; }
                    s.Op = PP.SO_SYSEX; s.S = add; s.A = s.B = 0;
                }
                l.Add(s);
            }
            return l;
        }
    }

    partial class Helper
    {
        // ---- the PATCH pages (stage 2p): the master copy here, the SMK's as it sent it ----
        public PatchBook PB;
        public Action PatchChanged;                                // the SMK's copy / info came (the editor)
        public volatile bool PPSeen;                               // this link: the SMK answered (stage 2p firmware)
        public int PPPage = -1;                                    // the PATCH page the SMK shows (-1 not known)
        public bool PPOnPatch, PPTitlesOk;
        public uint PPTitlesCrc;
        public uint PPActCrc;                                      // (V2) the SMK's plugin action slots' CRC (PP_INFO_UP [8..11])
        byte[][] smkPads = new byte[PP.PAGES][], smkKnobs = new byte[PP.PAGES][], smkPool = new byte[PP.SEQS][];
        bool[] padBlk = new bool[64], knobPg = new bool[PP.PAGES], seqOk = new bool[PP.SEQS];
        bool[] pedPg = new bool[PP.PAGES];                         // (v13) the SMK sent its page's pedal
        public volatile bool PPedSeen;                             // .. this link: the SMK has the PATCH pedal (v13 firmware)
        byte[] smkTitles = new byte[PP.PAGES * PP.SLOTS * PP.TN];
        byte[][] smkFad = new byte[PP.FSETS][];                    // (faders) the SMK's sets as it sent them
        bool[] fadOk = new bool[PP.FSETS];
        public volatile bool PFadSeen;                             // .. this link: the SMK has PATCH faders
        bool pushed;                                               // this link: the master copy compared and sent
        List<string> stepApps = new List<string>();
        List<PSpot> stepSpots = new List<PSpot>();
        public List<string> PPRefused = new List<string>();
        public int PPSent;                                         // (the tests) reports sent by the last push
        void PatchInit()
        {
            PB = new PatchBook(P.Path == null ? null : Path.Combine(Path.GetDirectoryName(P.Path), "patch.ini"));
            for (int p = 0; p < PP.PAGES; p++) { smkPads[p] = new byte[(PP.PED + 1) * 12]; smkKnobs[p] = new byte[56]; }
            for (int s = 0; s < PP.SEQS; s++) smkPool[s] = new byte[48];
            for (int s = 0; s < PP.FSETS; s++) smkFad[s] = new byte[PP.FREC];
            PatchBook.Compiled c0 = PB.Compile();
            stepApps = c0.StepApps;
            stepSpots = c0.Spots;
        }
        void PatchLinkUp()
        {
            PPSeen = false;
            pushed = false;
            healN = 0;
            for (int i = 0; i < 64; i++) padBlk[i] = false;
            for (int i = 0; i < PP.PAGES; i++) knobPg[i] = pedPg[i] = false;
            PPedSeen = false;
            PFadSeen = false;
            for (int i = 0; i < PP.FSETS; i++) fadOk[i] = false;
            FaderLinkUp();
            for (int i = 0; i < PP.SEQS; i++) seqOk[i] = false;
            Send(Proto.Msg(PP.GET, seq++, 1));                     // (every page and sequence; an older SMK: ignored)
        }
        bool SmkComplete()
        {
            foreach (bool b in padBlk) if (!b) return false;
            foreach (bool b in knobPg) if (!b) return false;
            foreach (bool b in seqOk) if (!b) return false;
            return true;
        }
        // the master copy to the SMK: what differs (all: everything); titles when the SMK's CRC is not ours
        public int PushPatch(bool all)
        {
            lock (this) {
                if (!Online) return -1;
                PatchBook.Compiled c = PB.Compile(V2On, V2Comp);   // (no V2 on the SMK: no PLUGIN ACTION pads, knobs)
                stepApps = c.StepApps;
                stepSpots = c.Spots;
                int n = 0;
                for (int p = 0; p < PP.PAGES; p++) {
                    for (int b = 0; b < 4; b++) {
                        bool same = padBlk[p * 4 + b] && !all;
                        for (int j = 0; j < 48 && same; j++) same = c.Pads[p][48 * b + j] == smkPads[p][48 * b + j];
                        if (same) continue;
                        byte[] a = new byte[3 + 48];
                        a[0] = (byte)p; a[1] = (byte)(4 * b); a[2] = 4;
                        Array.Copy(c.Pads[p], 48 * b, a, 3, 48);
                        Send(Proto.Msg(PP.PADS, seq++, a));
                        n++;
                    }
                    if (PPedSeen) {                                // (v13) the page's pedal (an older SMK: none sent)
                        bool ps = pedPg[p] && !all;
                        for (int j = 0; j < 12 && ps; j++) ps = c.Pads[p][12 * PP.PED + j] == smkPads[p][12 * PP.PED + j];
                        if (!ps) {
                            byte[] a = new byte[3 + 12];
                            a[0] = (byte)p; a[1] = (byte)PP.PED; a[2] = 1;
                            Array.Copy(c.Pads[p], 12 * PP.PED, a, 3, 12);
                            Send(Proto.Msg(PP.PADS, seq++, a));
                            n++;
                        }
                    }
                    bool ks = knobPg[p] && !all;
                    for (int j = 0; j < 56 && ks; j++) ks = c.Knobs[p][j] == smkKnobs[p][j];
                    if (!ks) {
                        byte[] a = new byte[1 + 56];
                        a[0] = (byte)p;
                        Array.Copy(c.Knobs[p], 0, a, 1, 56);
                        Send(Proto.Msg(PP.KNOBS, seq++, a));
                        n++;
                    }
                }
                for (int s = 0; s < PP.FSETS && PFadSeen; s++) {    // (faders) an SMK without them: none sent
                    bool same = fadOk[s] && !all;
                    for (int j = 0; j < PP.FREC && same; j++) same = c.Faders[s][j] == smkFad[s][j];
                    if (same) continue;
                    byte[] a = new byte[1 + PP.FREC];
                    a[0] = (byte)s;
                    Array.Copy(c.Faders[s], 0, a, 1, PP.FREC);
                    Send(Proto.Msg(PP.FADERS, seq++, a));
                    n++;
                }
                for (int s = 0; s < PP.SEQS; s++) {
                    bool same = seqOk[s] && !all;
                    for (int j = 0; j < 48 && same; j++) same = c.Pool[s][j] == smkPool[s][j];
                    if (same) continue;
                    byte[] a = new byte[1 + 48];
                    a[0] = (byte)s;
                    Array.Copy(c.Pool[s], 0, a, 1, 48);
                    Send(Proto.Msg(PP.SEQ, seq++, a));
                    n++;
                }
                if (all || !PPTitlesOk || PPTitlesCrc != PP.Crc32(c.Titles))
                    n += SendSlotTitles(c.Titles);
                if (V2On && (all || PPActCrc != PP.Crc32(c.ActBytes)))
                    n += SendActs(c);
                n += SendPageNames();
                PPSent = n;
                pushed = true;
                return n;
            }
        }
        // every few seconds (the ping): the SMK's pads / knobs as it reported them against the master copy; a report it
        // never got (or pages sent before V2 came up) sent again. -1: not checked, 0: the same, else the reports sent
        int healN;
        public int PatchHeal()
        {
            lock (this) {
                if (!pushed || !Online || healN >= 3) return -1;   // (3 tries without the SMK agreeing: left)
                PatchBook.Compiled c = PB.Compile(V2On, V2Comp);
                bool differ = false;
                for (int p = 0; p < PP.PAGES && !differ; p++) {
                    for (int j = 0; j < 16 * 12 && !differ; j++) differ = padBlk[p * 4 + j / 48] && c.Pads[p][j] != smkPads[p][j];
                    for (int j = 0; j < 56 && !differ; j++) differ = knobPg[p] && c.Knobs[p][j] != smkKnobs[p][j];
                }
                for (int s = 0; s < PP.FSETS && !differ; s++)
                    for (int j = 0; j < PP.FREC && !differ; j++) differ = fadOk[s] && c.Faders[s][j] != smkFad[s][j];
                if (!differ) { healN = 0; return 0; }
                healN++;
                int n = PushPatch(false);
                Program.Log("PATCH pages: the SMK's differed from the master copy, " + n + " reports sent again");
                return n;
            }
        }
        int SendActs(PatchBook.Compiled c)                         // (V2) the 16 plugin action slots (empty: cleared)
        {
            for (int s = 0; s < PP.ACTS; s++) {
                string id = c.Acts[s, 0] == null ? "\0" : c.Acts[s, 0] + "\0" + c.Acts[s, 1] + "\0";
                byte[] b = Encoding.ASCII.GetBytes(id), a = new byte[1 + b.Length];
                a[0] = (byte)s;
                Array.Copy(b, 0, a, 1, b.Length);
                Send(Proto.Msg(PP.ACT, seq++, a));
            }
            return PP.ACTS;
        }
        int SendSlotTitles(byte[] t)
        {
            int n = 0;
            for (int f = 0; f < PP.PAGES * PP.SLOTS; f += 7) {
                int k = Math.Min(7, PP.PAGES * PP.SLOTS - f);
                byte[] a = new byte[3 + 8 * k];
                a[0] = (byte)f; a[1] = (byte)(f >> 8); a[2] = (byte)k;
                Array.Copy(t, f * 8, a, 3, 8 * k);
                Send(Proto.Msg(PP.STITLES, seq++, a));
                n++;
            }
            return n;
        }
        int SendPageNames()                                        // TITLES kind 3, exactly (an empty one clears)
        {
            int n = 0;
            for (int f = 0; f < PP.PAGES; f += 3) {
                int k = Math.Min(3, PP.PAGES - f);
                byte[] a = new byte[3 + 16 * k];
                a[0] = (byte)(PP.TK_PPAGE | Proto.EXACT); a[1] = (byte)f; a[2] = (byte)k;
                for (int j = 0; j < k; j++) {
                    byte[] s = Encoding.ASCII.GetBytes(Titles.Clean(PB.PageName[f + j]));
                    Array.Copy(s, 0, a, 3 + 16 * j, Math.Min(15, s.Length));
                }
                Send(Proto.Msg(Proto.TITLES, seq++, a));
                n++;
            }
            return n;
        }
        void PatchIn(byte[] m)
        {
            switch (m[0]) {
            case PP.PADS_UP: {
                int p = m[2], f = m[3], n = Math.Min(4, (int)m[4]);
                if (p < PP.PAGES && f == PP.PED && n == 1) {       // (v13) the page's pedal
                    Array.Copy(m, 5, smkPads[p], 12 * PP.PED, 12);
                    pedPg[p] = true;
                    PPedSeen = true;
                    break;
                }
                if (p >= PP.PAGES || f + n > 16 || f % 4 != 0) break;
                Array.Copy(m, 5, smkPads[p], 12 * f, 12 * n);
                padBlk[p * 4 + f / 4] = true;
                break;
            }
            case PP.FADERS_UP:                                     // (faders) set, 59
                if (m[2] >= PP.FSETS) break;
                Array.Copy(m, 3, smkFad[m[2]], 0, PP.FREC);
                fadOk[m[2]] = true;
                PFadSeen = true;
                break;
            case PP.FMOVE_UP:                                      // (faders) a SYSTEM VOLUME fader moved: set fader value
                FaderMoved(m[2], m[3], m[4]);
                return;
            case PP.FGET_UP:                                       // (faders) the page shown (0xFF none): its levels
                FaderWatch(m[2]);
                return;
            case PP.BEND_UP:                                       // (faders) MOUSE DRAG SNAP: set s16 now
                BendIn(m[2], (short)(m[3] | m[4] << 8), m[5] != 0);
                return;
            case PP.KNOBS_UP:
                if (m[2] >= PP.PAGES) break;

                Array.Copy(m, 3, smkKnobs[m[2]], 0, 56);
                knobPg[m[2]] = true;
                break;
            case PP.SEQ_UP:
                if (m[2] >= PP.SEQS) break;
                Array.Copy(m, 3, smkPool[m[2]], 0, 48);
                seqOk[m[2]] = true;
                break;
            case PP.STITLES_UP: {
                int f = m[2] | m[3] << 8, n = Math.Min(7, (int)m[4]);
                if (f + n <= PP.PAGES * PP.SLOTS) Array.Copy(m, 5, smkTitles, f * 8, 8 * n);
                break;
            }
            case PP.INFO_UP:
                PPPage = m[2] & 15;
                PPTitlesOk = m[3] != 0;
                PPTitlesCrc = (uint)(m[4] | m[5] << 8 | m[6] << 16 | m[7] << 24);
                PPOnPatch = m[8] != 0;
                PPActCrc = (uint)(m[10] | m[11] << 8 | m[12] << 16 | m[13] << 24);   // (an SMK without V2: 0)
                break;
            case PP.RUN:
                RunApp(m[2], m[3], m[4]);
                break;
            case PP.SPOT_UP:
                AnswerSpot(m[2], m[3]);
                return;
            case PP.KSAVE_UP:
                KnobSave(m[2], m[3]);
                return;
            default:
                return;
            }
            PPSeen = true;
            if (!pushed && SmkComplete()) {
                if (PB.HasFile || PB.Any()) {
                    PushPatch(false);                              // (the master copy: what the SMK lacks)
                } else {
                    bool any = false;
                    for (int p = 0; p < PP.PAGES && !any; p++)
                        for (int j = 0; j < 16 * 12 && !any; j += 12) any = smkPads[p][j] != 0;
                    pushed = true;
                    if (any) {                                     // (a new PC: the SMK's pages are the master now)
                        PB.Adopt(smkPads, smkKnobs, smkPool, PPTitlesOk ? smkTitles : null);
                        PB.Save();
                        adoptTitles = true;
                        Send(Proto.Msg(PP.GET, seq++, 2));         // (its titles: adopted when they come)
                    }
                }
            }
            if (m[0] == PP.STITLES_UP && adoptTitles && (m[2] | m[3] << 8) + m[4] >= PP.PAGES * PP.SLOTS) {
                adoptTitles = false;                       // (the last of the SMK's titles: into the adopted pages)
                PB.AdoptTitles(smkTitles);
                PB.Save();
            }
            if (PatchChanged != null) PatchChanged();
        }
        bool adoptTitles;
        public string LastRun = "";
        void RunApp(int page, int pad, int idx)
        {
            string app = page < PP.PAGES && pad <= PP.PED ? PB.Pad[page, pad].App : idx < stepApps.Count ? stepApps[idx] : "";
            LastRun = app;
            if (MuteApp(app)) return;                              // (faders) "sys:mute:..": a MUTE pad (PatchFaders.cs)
            if (Companion.RunApp(app)) return;                     // ("companion:<spec>": a Companion button, Companion.cs)
            if (string.IsNullOrEmpty(app) || NoLaunch) return;
            try {
                ProcessStartInfo si = new ProcessStartInfo(app);
                si.UseShellExecute = true;
                Process.Start(si);
            } catch (Exception e) {
                Program.Log("PATCH: could not open " + app + ": " + e.Message);
            }
        }
        // AM_VH_PP_SPOT_UP spot run: where that window spot is now (0..32767 on the main screen), or not found
        void AnswerSpot(int id, int run)
        {
            int x = 0, y = 0, px, py;
            bool ok = false;
            PSpot sp = id < stepSpots.Count ? stepSpots[id] : null;
            if (sp != null && sp.Screen) {
                x = sp.NX;
                y = sp.NY;
                ok = true;
            } else if (sp != null) {
                PadEntry e = sp.Entry();
                WinInfo w = Pick.Find(e, Win.All(), Win.Foreground());
                if (w != null && !w.Minimized && Pick.Target(e, w, out px, out py)) {
                    PP.Norm(px, py, out x, out y);
                    ok = true;
                }
            }
            Send(Proto.Msg(PP.SPOT_AT, seq++, (byte)run, (byte)(ok ? 1 : 0), (byte)x, (byte)(x >> 8), (byte)y, (byte)(y >> 8)));
        }
        public Action<int, int, PKnob> KnobSaved;                  // (the editor: its staged copy too)
        // a knob's spot from where the pointer is now: in its window (WINDOW mode), else a screen point
        public static void KnobPoint(PKnob k, int px, int py, IWindows win)
        {
            k.W = null;
            if (k.WinMode) {
                WinInfo w = Pick.SaveWindow(win.Foreground(), win.AtPoint(px, py));
                if (w != null) k.W = PSpot.In(w, px, py);
            }
            PP.Norm(px, py, out k.X, out k.Y);
        }
        void KnobSave(int page, int knob)
        {
            if (page >= PP.PAGES || knob >= PP.KNOBS_N) return;
            int px, py;
            Ptr.Get(out px, out py);
            PKnob k = PB.Knob[page, knob];
            KnobPoint(k, px, py, Win);
            PB.Save();
            PushPatch(false);                                      // (its spot's number to the SMK)
            if (KnobSaved != null) KnobSaved(page, knob, k.Clone());
            if (PatchChanged != null) PatchChanged();
        }
        public bool NoLaunch;                                      // (the tests)
        public void SpotsForTests(PatchBook b) { lock (this) stepSpots = b.Compile().Spots; }
        public bool SmkHasPatch { get { return PPSeen; } }
        public void FeedForTests(byte[] m) { lock (this) PatchIn(m); }
    }
}
