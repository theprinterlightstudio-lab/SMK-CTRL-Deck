// SPDX-License-Identifier: GPL-3.0-only
// ARBI Mouse Helper: the PC side of ARBI MIDI's Mouse Mode (SMK-37 Elite, firmware/arbi_midi).
//
// A USB mouse can move the pointer but can not read where it is, use the clipboard or write files. This helper does
// those for the SMK: it talks to the SMK over its vendor HID interface (IF 3, usage page 0xFF00, 64-byte reports;
// firmware/arbi_midi/am_hid.h), NOT over MIDI, so the DAW keeps the "ARBI MIDI" port to itself.
//
//   K1 / K2 SNAP     SNAP_BEGIN: the pointer position is taken (and "X,Y" put on the clipboard, an option), LEFT down,
//                    SNAP_ACK back; MOVE dx dy: the pointer moved (SendInput, relative); SNAP_END: LEFT up, the
//                    pointer put back where it was. (No SNAP_END for 3 s: ended here all the same.)
//   Pads             PAD_SAVE: the pointer position saved for the pad; PAD_GO: the pointer to it, then the pad's
//                    action (HOVER, CLICK, RIGHT CLICK, DOUBLE CLICK); PAD_ACTION (the action, the mode), PAD_CLEAR.
//                    The map (which pads have a position, their actions) goes to the SMK when it connects and after
//                    every change. The action byte: bits 0..1 the action, bit 7 the mode (set: WINDOW).
//   Volume           VOL_SET / VOL_STEP / VOL_GET (0 output, 1 input): the default Windows device's level (Core Audio),
//                    VOL back (percent). Mouse Mode: fader 4 the output, fader 3 the input. Both levels are
//                    told on connect and whenever they change outside (the SMK picks its fader up again).
//   Pad modes        ABSOLUTE: a screen point. WINDOW: a point inside the window it was saved in (the window in front,
//                    or the one under the pointer when that is another top-level window, e.g. a floating plugin
//                    editor): its exe, title, class and the offset from its top-left (DWM frame bounds, no shadow).
//                    Pressed: that window is found again (same exe + exact title; same exe + class + title start;
//                    same exe + class when only one), restored if minimised, brought to the front (FOCUS ON PRESS),
//                    and the pointer goes to its top-left + the offset. Not found / outside it now: no click.
//   FX pages         16 pages (the SMK's pads) x 8 knobs; slot = page * 8 + knob. FX_SAVE slot beh|WIN: the pointer
//                    saved for the slot (WINDOW: the window under the pointer / in front, as the pads); FX_BEGIN slot
//                    beh: the pointer to the slot's saved spot, then DRAG SNAP (LEFT down, MOVE,
//                    SNAP_END: LEFT up) or SCROLL (WHEEL v h, no button); SNAP_END: the pointer snaps to the saved
//                    spot again (WINDOW: the window's top-left now + DX DY), not where it was before; FX_RESULT back.
//                    FX_BEH (DRAG_SNAP_V / _H, SCROLL_V / _H), FX_CLEAR; FX_MAP (set / WINDOW masks per page) on
//                    connect and after every change. Stored in Documents\SMK37_Mouse\fxpages.ini ([Page1_K1]..).
//   Reset            "Reset all saved coordinates" (window and tray): Pads only / FX pages only / Everything. Both ini
//                    copied to Documents\SMK37_Mouse\backup\yyyyMMdd-HHmmss\ first, then cleared; RESET (bit 0 pads,
//                    bit 1 FX) and both maps go to the SMK now, or when it next connects (PendingReset= in pads.ini).
//   Window           its own taskbar button (icon green: SMK linked, grey: not), starts minimised; X minimises it,
//                    Exit quits. One instance: starting it again shows the window. AppUserModelID ARBI.MouseHelper.
//   Install          install-helper.bat [-Startup]: %LOCALAPPDATA%\ARBI Mouse Helper\, Start Menu + Desktop shortcuts;
//                    uninstall-helper.bat removes them (Documents\SMK37_Mouse kept).
//   Storage          %USERPROFILE%\Documents\SMK37_Mouse\pads.ini  ([Pad1]..[Pad16]; [Settings]).
//   Coordinates      virtual-screen pixels (several monitors: can be negative); per-monitor DPI aware (v2), so
//                    physical pixels on every monitor.
//
// Build: build-helper.bat (Windows' own .NET Framework 4 compiler, nothing to install).
// Run:   ArbiMouseHelper.exe                the window (taskbar) and a tray icon (status, options, reset, Exit)
//        ArbiMouseHelper.exe --selftest     the ini, the protocol, window matching and offsets; no SMK needed
//        ArbiMouseHelper.exe --demo-window  opens its own test window, saves a WINDOW point in it, moves the window,
//                                           finds it again with the real Windows calls (no clicks, pointer untouched)
//        ArbiMouseHelper.exe --find         is the SMK's helper interface there? (exit code 0 = found)
//        ArbiMouseHelper.exe --shortcut <lnk> [args]   a shortcut to this exe with the AppUserModelID (the installer)
//        ArbiMouseHelper.exe --window-shot <png>       the window drawn to a picture (no link, no tray icon)
//        ArbiMouseHelper.exe --make-icon <ico> [dir]   arbi-mouse-helper.ico (16..256 px) [+ PNG previews in dir]
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;
using Microsoft.Win32.SafeHandles;

namespace ArbiMouseHelper
{
    // ---- the protocol (firmware/arbi_midi/am_hid.h) ----
    static class Proto
    {
        public const int N = 64;                                   // a report (the HID report ID 0 goes in front)
        public const byte SNAP_BEGIN = 0x10, MOVE = 0x11, SNAP_END = 0x12, WHEEL = 0x13;
        public const byte FX_SAVE = 0x24, FX_BEGIN = 0x25, FX_BEH = 0x26, FX_CLEAR = 0x27;   // [2] slot (page * 8 + knob)
        public const byte FX_MAP = 0x83, FX_RESULT = 0x92, RESET = 0x84;   // RESET: [2] bit 0 pads, bit 1 FX pages
        public const byte TITLES = 0x85, TITLES_UP = 0x31;       // [2] kind (0 FX slots, 1 pads, 2 FX pages; TITLES: bit 7
        public const byte TK_FX = 0, TK_PAD = 1, TK_PAGE = 2, EXACT = 0x80;   // exactly), [3] first, [4] n 1..3, 16 B each at [5..]
        public const byte FX_BEHS = 0x86, PAD_ACTS = 0x87, SELECT = 0x88;   // the editor: every behaviour / action; selected
        public const byte SELECT_UP = 0x32, FX_BEHS_UP = 0x33;  // the SMK: a control used there; its behaviours (link-up)
        public const byte SEL_NONE = 255, SEL_CLOSED = 254;     // SELECT kind: nothing selected / the editor closed
        // MIDI CTRL (stage 2j): SELECT / SELECT_UP kind 3 a knob (bank * 8 + knob), 4 a fader (bank * 4 + fader)
        public const byte TK_KNOB = 3, TK_FADER = 4;
        public const byte CTRL = 0x89, GLOBAL = 0x8A, CTRL_GET = 0x8B;   // n e[n][17] (g, 16 B) / c r s y p f / what (bit 0, 1)
        public const byte CTRL_UP = 0x34, GLOBAL_UP = 0x35;      // the SMK: its controls / its globals (asked; changed there)
        // the keybed (stage 2k): KEYBED [2] part (0 settings, 1 / 2 the keys' overrides); KEYBED_UP the same from the SMK;
        // KEYS_UP the keys sounding (37 bits) + the last velocity in / out / source / count. CTRL_GET bit 2 asks for it
        public const byte KEYBED = 0x8C, KEYBED_UP = 0x36, KEYS_UP = 0x37;
        // stage 2l, DAW feedback: GLOBAL / GLOBAL_UP [8] the FEEDBACK mode (0 ON, 1 PALETTE, 2 OFF); VALUES_UP the 32
        // knobs' values (bank * 8 + knob) and the 16 faders' (bank * 4 + fader, 0xFF none), as played or set by the DAW
        public const byte VALUES_UP = 0x38;
        public const byte PAD_GO = 0x20, PAD_SAVE = 0x21, PAD_ACTION = 0x22, PAD_CLEAR = 0x23, HELLO = 0x30;
        public const byte MAP = 0x80, PING = 0x81, SNAP_ACK = 0x90, PAD_RESULT = 0x91;
        public const byte WIN = 0x80;                              // the action byte's mode bit
        public const byte VOL_SET = 0x40, VOL_STEP = 0x41, VOL_GET = 0x42, VOL = 0x82;   // [2] 0 output, 1 input
        public const byte VOL_OUT = 0, VOL_IN = 1;
        public const byte WHY_NONE = 0, WHY_NOT_SET = 1, WHY_NO_WINDOW = 2, WHY_OUTSIDE = 3, WHY_RESAVE = 4;
        public const byte VERSION = 4;
        public const ushort VID = 0x1209, PID = 0x0001, USAGE_PAGE = 0xFF00;

        public static byte[] Msg(byte cmd, byte seq, params byte[] args)
        {
            byte[] m = new byte[N];
            m[0] = cmd;
            m[1] = seq;
            for (int i = 0; i < args.Length && i < N - 2; i++)
                m[2 + i] = args[i];
            return m;
        }
        public static byte[] FxMap(byte seq, FxPages f)            // [2..17] the slots set per page, [18..33] WINDOW
        {
            byte[] m = Msg(FX_MAP, seq);
            for (int p = 0; p < 16; p++) {
                m[2 + p] = f.Mask(p, false);
                m[18 + p] = f.Mask(p, true);
            }
            return m;
        }
        public static byte[] Map(byte seq, Pads p)
        {
            byte[] m = Msg(MAP, seq);
            ushort on = p.Mask();
            m[2] = (byte)on;
            m[3] = (byte)(on >> 8);
            for (int i = 0; i < 16; i++)
                m[4 + i] = p.Pad[i].ActByte();
            return m;
        }
        public static void Move(byte[] m, out int dx, out int dy)
        {
            dx = (short)(m[2] | m[3] << 8);
            dy = (short)(m[4] | m[5] << 8);
        }
    }

    enum PadAction { Hover = 0, Click = 1, RightClick = 2, DoubleClick = 3 }

    // ---- titles: what the SMK shows for an FX slot, a pad or an FX page instead of the behaviour (up to 15) ----
    static class Titles
    {
        public const int MAX = 15;
        public const string ALLOWED = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -+/.#";
        // as kept and sent: upper case, the characters the SMK's fonts have, 15 at most, no spaces at the ends
        public static string Clean(string s)
        {
            if (s == null)
                return "";
            StringBuilder b = new StringBuilder();
            foreach (char ch in s.ToUpperInvariant())
                if (ALLOWED.IndexOf(ch) >= 0 && b.Length < MAX)
                    b.Append(ch);
            return b.ToString().Trim();
        }
        // the SMK's lines (am_store.c am_tt_wrap): up to 5 characters, a break at a space when the next word fits,
        // a longer word cut every 5, leading spaces dropped, 3 lines at most
        public static List<string> Wrap(string t)
        {
            List<string> o = new List<string>();
            int p = 0;
            t = t ?? "";
            while (p < t.Length && o.Count < 3) {
                while (p < t.Length && t[p] == ' ')
                    p++;
                if (p >= t.Length)
                    break;
                int w = 0;
                while (p + w < t.Length && t[p + w] != ' ')
                    w++;
                if (w > 5) {
                    o.Add(t.Substring(p, 5));
                    p += 5;
                    continue;
                }
                string line = t.Substring(p, w);
                p += w;
                for (;;) {
                    int q = p;
                    while (q < t.Length && t[q] == ' ')
                        q++;
                    int w2 = 0;
                    while (q + w2 < t.Length && t[q + w2] != ' ')
                        w2++;
                    if (w2 == 0 || line.Length + 1 + w2 > 5)
                        break;
                    line += " " + t.Substring(q, w2);
                    p = q + w2;
                }
                o.Add(line);
            }
            return o;
        }
        static readonly int[,] RGB = {
            {255, 40, 40}, {255, 120, 0}, {255, 200, 0}, {200, 255, 0}, {60, 255, 40}, {0, 255, 140}, {0, 230, 230},
            {0, 150, 255}, {40, 60, 255}, {140, 40, 255}, {220, 0, 255}, {255, 0, 160}, {255, 110, 110}, {255, 190, 120},
            {150, 255, 190}, {170, 190, 255}};
        // a pad's (an FX page's) LED colour; for text a dark one lightened (am_mouse.c am_tt_rgb)
        public static Color PadColor(int p, bool text)
        {
            int r = RGB[p & 15, 0], g = RGB[p & 15, 1], b = RGB[p & 15, 2];
            if (text && (r * 30 + g * 59 + b * 11) / 100 < 100) {
                r = (r + 255) / 2;
                g = (g + 255) / 2;
                b = (b + 255) / 2;
            }
            return Color.FromArgb(r, g, b);
        }
    }

    class PadEntry
    {
        public bool Set;
        public bool Window;                                        // WINDOW mode (else ABSOLUTE)
        public int X, Y;                                           // ABSOLUTE: the screen point
        public int DX, DY;                                         // WINDOW: the offset from the window's top-left
        public string Exe = "", Title = "", Class = "";            // WINDOW: the window
        public PadAction Action;
        public string Name = "";                                   // the title the SMK shows (Titles.Clean; kept until typed again)
        public byte ActByte() { return (byte)((int)Action | (Window ? Proto.WIN : 0)); }
    }

    // ---- pads.ini ----
    class Pads
    {
        public PadEntry[] Pad = new PadEntry[16];
        public bool Clipboard = true, FocusOnPress = true, AutoSend;
        public int PendingReset;                                   // a reset not yet told to the SMK (bit 0 pads, 1 FX)
        public int PendingTitles;                                  // titles typed while the SMK was away: sent exactly on connect
        public int PendingSync;                                    // editor behaviours / actions not yet told to the SMK
        public string Path;
        static readonly string[] NAMES = { "HOVER", "CLICK", "RIGHT_CLICK", "DOUBLE_CLICK" };

        public Pads(string path)
        {
            Path = path;
            for (int i = 0; i < 16; i++)
                Pad[i] = new PadEntry();
        }
        public static string DefaultPath()
        {
            return System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
                                          "SMK37_Mouse", "pads.ini");
        }
        public ushort Mask()
        {
            int m = 0;
            for (int i = 0; i < 16; i++)
                if (Pad[i].Set)
                    m |= 1 << i;
            return (ushort)m;
        }
        public static string ActionName(PadAction a) { return NAMES[(int)a & 3]; }
        public static PadAction ParseAction(string s)
        {
            s = s.Trim().ToUpperInvariant().Replace(' ', '_');
            for (int i = 0; i < NAMES.Length; i++)
                if (s == NAMES[i])
                    return (PadAction)i;
            int n;
            if (int.TryParse(s, out n) && n >= 0 && n <= 3)
                return (PadAction)n;
            return PadAction.Hover;
        }

        public void Load()
        {
            for (int i = 0; i < 16; i++)
                Pad[i] = new PadEntry();
            Clipboard = FocusOnPress = true;
            PendingReset = 0;
            PendingTitles = 0;
            PendingSync = 0;
            if (!File.Exists(Path))
                return;
            int cur = -1;                                          // -1 none, -2 [Settings], 0..15 a pad
            bool hx = false, hy = false, hdx = false, hdy = false;
            Action close = delegate {
                if (cur >= 0) {
                    PadEntry e = Pad[cur];
                    e.Set = e.Window ? hdx && hdy && e.Exe.Length > 0 : hx && hy;
                }
            };
            foreach (string raw in File.ReadAllLines(Path, Encoding.UTF8)) {
                string l = raw.Trim();
                if (l.Length == 0 || l[0] == ';' || l[0] == '#')
                    continue;
                if (l[0] == '[') {
                    close();
                    hx = hy = hdx = hdy = false;
                    string sec = l.Trim('[', ']').Trim().ToUpperInvariant();
                    int n;
                    if (sec == "SETTINGS")
                        cur = -2;
                    else if (sec.StartsWith("PAD") && int.TryParse(sec.Substring(3), out n) && n >= 1 && n <= 16)
                        cur = n - 1;
                    else
                        cur = -1;
                    continue;
                }
                int eq = l.IndexOf('=');
                if (eq < 0)
                    continue;
                string k = l.Substring(0, eq).Trim().ToUpperInvariant(), v = l.Substring(eq + 1).Trim();
                int iv;
                if (cur == -2) {
                    if (k == "CLIPBOARD")
                        Clipboard = v != "0";
                    else if (k == "AUTOSEND")
                        AutoSend = v == "1";
                    else if (k == "FOCUSONPRESS")
                        FocusOnPress = v != "0";
                    else if (k == "PENDINGSYNC")
                        PendingSync = v == "1" ? 1 : 0;
                    else if (k == "PENDINGTITLES")
                        PendingTitles = v == "1" ? 1 : 0;
                    else if (k == "PENDINGRESET" && int.TryParse(v, out iv))
                        PendingReset = iv & 3;
                    continue;
                }
                if (cur < 0)
                    continue;
                PadEntry e = Pad[cur];
                if (k == "MODE")
                    e.Window = v.ToUpperInvariant() == "WINDOW";
                else if (k == "X" && int.TryParse(v, out iv)) { e.X = iv; hx = true; }
                else if (k == "Y" && int.TryParse(v, out iv)) { e.Y = iv; hy = true; }
                else if (k == "DX" && int.TryParse(v, out iv)) { e.DX = iv; hdx = true; }
                else if (k == "DY" && int.TryParse(v, out iv)) { e.DY = iv; hdy = true; }
                else if (k == "EXE") e.Exe = v;
                else if (k == "TITLE") e.Title = v;
                else if (k == "CLASS") e.Class = v;
                else if (k == "NAME") e.Name = Titles.Clean(v);
                else if (k == "ACTION") e.Action = ParseAction(v);
            }
            close();
        }

        public void Save()
        {
            string dir = System.IO.Path.GetDirectoryName(Path);
            if (!Directory.Exists(dir))
                Directory.CreateDirectory(dir);
            StringBuilder b = new StringBuilder();
            b.AppendLine("; ARBI Mouse Helper: the SMK-37 Mouse Mode pads. PARA held + a pad saves the pointer here.");
            b.AppendLine("; Mode ABSOLUTE: X Y in virtual-screen pixels. Mode WINDOW: DX DY from the top-left of the window");
            b.AppendLine("; (Exe, Title, Class). Action: HOVER, CLICK, RIGHT_CLICK, DOUBLE_CLICK.");
            b.AppendLine("[Settings]");
            b.AppendLine("Clipboard=" + (Clipboard ? "1" : "0"));
            b.AppendLine("FocusOnPress=" + (FocusOnPress ? "1" : "0"));
            b.AppendLine("AutoSend=" + (AutoSend ? "1" : "0"));
            if (PendingSync != 0)
                b.AppendLine("PendingSync=1");
            if (PendingTitles != 0)
                b.AppendLine("PendingTitles=1");
            if (PendingReset != 0)
                b.AppendLine("PendingReset=" + PendingReset);
            for (int i = 0; i < 16; i++) {
                PadEntry e = Pad[i];
                if (!e.Set && e.Name.Length == 0)
                    continue;
                b.AppendLine();
                b.AppendLine("[Pad" + (i + 1) + "]");
                if (e.Name.Length > 0)
                    b.AppendLine("Name=" + e.Name);
                if (!e.Set)
                    continue;
                b.AppendLine("Mode=" + (e.Window ? "WINDOW" : "ABSOLUTE"));
                if (e.Window) {
                    b.AppendLine("DX=" + e.DX);
                    b.AppendLine("DY=" + e.DY);
                    b.AppendLine("Exe=" + e.Exe);
                    b.AppendLine("Title=" + e.Title.Replace('\r', ' ').Replace('\n', ' '));
                    b.AppendLine("Class=" + e.Class);
                } else {
                    b.AppendLine("X=" + e.X);
                    b.AppendLine("Y=" + e.Y);
                }
                b.AppendLine("Action=" + ActionName(e.Action));
            }
            string tmp = Path + ".tmp";                            // written whole, then put in place
            File.WriteAllText(tmp, b.ToString(), new UTF8Encoding(false));
            if (File.Exists(Path))
                File.Replace(tmp, Path, null);
            else
                File.Move(tmp, Path);
        }
    }

    // ---- fxpages.ini: the FX pages' knob slots (16 pages x 8 knobs; slot = page * 8 + knob) ----
    enum FxBeh { SnapV = 0, SnapH = 1, ScrollV = 2, ScrollH = 3 }
    class FxPages
    {
        public PadEntry[] Slot = new PadEntry[128];                // .Action: the behaviour (FxBeh)
        public string[] PageName = new string[16];                // [Pages] Page1=SERUM: the FX page names (titles)
        public string Path;
        static readonly string[] NAMES = { "DRAG_SNAP_V", "DRAG_SNAP_H", "SCROLL_V", "SCROLL_H" };

        public FxPages(string path)
        {
            Path = path;
            for (int i = 0; i < 128; i++)
                Slot[i] = new PadEntry();
            for (int p = 0; p < 16; p++)
                PageName[p] = "";
        }
        public static string DefaultPath()
        {
            return System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
                                          "SMK37_Mouse", "fxpages.ini");
        }
        public byte Mask(int page, bool window)
        {
            int m = 0;
            for (int k = 0; k < 8; k++) {
                PadEntry e = Slot[page * 8 + k];
                if (e.Set && (!window || e.Window))
                    m |= 1 << k;
            }
            return (byte)m;
        }
        public static string BehName(int b) { return NAMES[b & 3]; }
        public static int ParseBeh(string s)
        {
            s = s.Trim().ToUpperInvariant().Replace(' ', '_');
            for (int i = 0; i < NAMES.Length; i++)
                if (s == NAMES[i])
                    return i;
            int n;
            return int.TryParse(s, out n) && n >= 0 && n <= 3 ? n : 0;
        }

        public void Load()
        {
            for (int i = 0; i < 128; i++)
                Slot[i] = new PadEntry();
            for (int p = 0; p < 16; p++)
                PageName[p] = "";
            if (!File.Exists(Path))
                return;
            int cur = -1;
            bool hx = false, hy = false, hdx = false, hdy = false;
            Action close = delegate {
                if (cur >= 0) {
                    PadEntry e = Slot[cur];
                    e.Set = e.Window ? hdx && hdy && e.Exe.Length > 0 : hx && hy;
                }
            };
            foreach (string raw in File.ReadAllLines(Path, Encoding.UTF8)) {
                string l = raw.Trim();
                if (l.Length == 0 || l[0] == ';' || l[0] == '#')
                    continue;
                if (l[0] == '[') {
                    close();
                    hx = hy = hdx = hdy = false;
                    cur = -1;
                    string sec = l.Trim('[', ']').Trim().ToUpperInvariant();   // PAGE<1..16>_K<1..8>
                    if (sec == "PAGES") {
                        cur = -2;
                        continue;
                    }
                    int us = sec.IndexOf("_K"), p, k;
                    if (sec.StartsWith("PAGE") && us > 4 && int.TryParse(sec.Substring(4, us - 4), out p) &&
                        int.TryParse(sec.Substring(us + 2), out k) && p >= 1 && p <= 16 && k >= 1 && k <= 8)
                        cur = (p - 1) * 8 + k - 1;
                    continue;
                }
                int eq = l.IndexOf('=');
                if (eq >= 0 && cur == -2) {                     // [Pages] PageN=name
                    string pk = l.Substring(0, eq).Trim().ToUpperInvariant();
                    int pn;
                    if (pk.StartsWith("PAGE") && int.TryParse(pk.Substring(4), out pn) && pn >= 1 && pn <= 16)
                        PageName[pn - 1] = Titles.Clean(l.Substring(eq + 1));
                    continue;
                }
                if (eq < 0 || cur < 0)
                    continue;
                string key = l.Substring(0, eq).Trim().ToUpperInvariant(), v = l.Substring(eq + 1).Trim();
                int iv;
                PadEntry e = Slot[cur];
                if (key == "MODE")
                    e.Window = v.ToUpperInvariant() == "WINDOW";
                else if (key == "X" && int.TryParse(v, out iv)) { e.X = iv; hx = true; }
                else if (key == "Y" && int.TryParse(v, out iv)) { e.Y = iv; hy = true; }
                else if (key == "DX" && int.TryParse(v, out iv)) { e.DX = iv; hdx = true; }
                else if (key == "DY" && int.TryParse(v, out iv)) { e.DY = iv; hdy = true; }
                else if (key == "EXE") e.Exe = v;
                else if (key == "TITLE") e.Title = v;
                else if (key == "CLASS") e.Class = v;
                else if (key == "NAME") e.Name = Titles.Clean(v);
                else if (key == "BEHAVIOUR" || key == "BEHAVIOR") e.Action = (PadAction)ParseBeh(v);
            }
            close();
        }

        public void Save()
        {
            string dir = System.IO.Path.GetDirectoryName(Path);
            if (!Directory.Exists(dir))
                Directory.CreateDirectory(dir);
            StringBuilder b = new StringBuilder();
            b.AppendLine("; ARBI Mouse Helper: the SMK-37 FX pages (pad = page, K1..K8 = slots). FX held + a knob saves the");
            b.AppendLine("; pointer here. Mode ABSOLUTE: X Y in virtual-screen pixels. Mode WINDOW: DX DY from the window's");
            b.AppendLine("; top-left (Exe, Title, Class). Behaviour: DRAG_SNAP_V, DRAG_SNAP_H, SCROLL_V, SCROLL_H (the SMK's).");
            b.AppendLine("; Name: the title the SMK shows (up to 15: A-Z 0-9 space - + / . #). [Pages] PageN: the page names.");
            bool anyPage = false;
            for (int p = 0; p < 16; p++)
                anyPage |= PageName[p].Length > 0;
            if (anyPage) {
                b.AppendLine();
                b.AppendLine("[Pages]");
                for (int p = 0; p < 16; p++)
                    if (PageName[p].Length > 0)
                        b.AppendLine("Page" + (p + 1) + "=" + PageName[p]);
            }
            for (int i = 0; i < 128; i++) {
                PadEntry e = Slot[i];
                if (!e.Set && e.Name.Length == 0)
                    continue;
                b.AppendLine();
                b.AppendLine("[Page" + (i / 8 + 1) + "_K" + (i % 8 + 1) + "]");
                if (e.Name.Length > 0)
                    b.AppendLine("Name=" + e.Name);
                if (!e.Set)
                    continue;
                b.AppendLine("Mode=" + (e.Window ? "WINDOW" : "ABSOLUTE"));
                if (e.Window) {
                    b.AppendLine("DX=" + e.DX);
                    b.AppendLine("DY=" + e.DY);
                    b.AppendLine("Exe=" + e.Exe);
                    b.AppendLine("Title=" + e.Title.Replace('\r', ' ').Replace('\n', ' '));
                    b.AppendLine("Class=" + e.Class);
                } else {
                    b.AppendLine("X=" + e.X);
                    b.AppendLine("Y=" + e.Y);
                }
                b.AppendLine("Behaviour=" + BehName((int)e.Action));
            }
            string tmp = Path + ".tmp";
            File.WriteAllText(tmp, b.ToString(), new UTF8Encoding(false));
            if (File.Exists(Path))
                File.Replace(tmp, Path, null);
            else
                File.Move(tmp, Path);
        }
    }

    // ---- the pointer and the buttons (real: Windows; tests: a log) ----
    interface IPointer
    {
        void Get(out int x, out int y);
        void Set(int x, int y);
        void Input(uint flags, int dx, int dy, int data);         // SendInput (Native.LEFTDOWN .., WHEEL, HWHEEL)
    }
    class RealPointer : IPointer
    {
        public void Get(out int x, out int y)
        {
            Native.POINT p;
            Native.GetCursorPos(out p);
            x = p.X;
            y = p.Y;
        }
        public void Set(int x, int y) { Native.SetCursorPos(x, y); }
        public void Input(uint flags, int dx, int dy, int data) { Native.Mouse(flags, dx, dy, data); }
    }

    // ---- windows: what the pads need to know of them (real: Desktop; tests: a fake list) ----
    class WinInfo
    {
        public IntPtr H;
        public string Exe = "", Title = "", Class = "";
        public int L, T, R, B;                                     // the frame (DWM extended frame bounds)
        public bool Minimized;
        public int W { get { return R - L; } }
        public int Hgt { get { return B - T; } }
        public bool Contains(int x, int y) { return x >= L && x < R && y >= T && y < B; }
    }
    interface IWindows
    {
        WinInfo Foreground();                                      // the root window in front, null = none
        WinInfo AtPoint(int x, int y);                             // the root window at a screen point, null = none
        List<WinInfo> All();                                       // the visible top-level windows, front first
        WinInfo Refresh(WinInfo w);                                // read again (after restore / focus), null = gone
        void Restore(WinInfo w);
        void Focus(WinInfo w);
    }

    static class Pick
    {
        // "Serum (Inst 1)", "Kontakt - Track 3", "Plugin [x64]": the part before the DAW's addition
        public static string TitleBase(string t)
        {
            int c = t.Length;
            foreach (string s in new string[] { " (", " - ", " [", " | " }) {
                int i = t.IndexOf(s, StringComparison.Ordinal);
                if (i > 0 && i < c)
                    c = i;
            }
            return t.Substring(0, c).Trim();
        }
        static bool SameExe(WinInfo w, PadEntry e) { return string.Equals(w.Exe, e.Exe, StringComparison.OrdinalIgnoreCase); }
        // the window a WINDOW pad was saved in: 1) same exe + exact title, 2) same exe + class + title start (the
        // DAW's additions may change), 3) same exe + class when only one such window; the one in front wins ties
        public static WinInfo Find(PadEntry e, List<WinInfo> all, WinInfo fg)
        {
            List<WinInfo> c = new List<WinInfo>();
            if (fg != null)
                c.Add(fg);
            foreach (WinInfo w in all)
                if (fg == null || w.H != fg.H)
                    c.Add(w);
            foreach (WinInfo w in c)
                if (SameExe(w, e) && w.Title == e.Title)
                    return w;
            string bs = TitleBase(e.Title);
            if (bs.Length >= 2)
                foreach (WinInfo w in c)
                    if (SameExe(w, e) && w.Class == e.Class && TitleBase(w.Title) == bs)
                        return w;
            WinInfo only = null;
            int n = 0;
            foreach (WinInfo w in c)
                if (SameExe(w, e) && w.Class == e.Class) {
                    only = w;
                    n++;
                }
            return n == 1 ? only : null;
        }
        // where a pad saving in WINDOW mode belongs: the window in front, or the top-level window under the pointer
        // when that is another one (a floating plugin editor over the DAW)
        public static WinInfo SaveWindow(WinInfo fg, WinInfo at) { return at != null ? at : fg; }
        // a WINDOW entry for point (x, y) in window w
        public static void SetWindow(PadEntry e, WinInfo w, int x, int y)
        {
            e.Window = true;
            e.DX = x - w.L;
            e.DY = y - w.T;
            e.Exe = w.Exe;
            e.Title = w.Title;
            e.Class = w.Class;
        }
        // the screen point of a WINDOW entry in window w; false: outside the window (it is smaller now)
        public static bool Target(PadEntry e, WinInfo w, out int x, out int y)
        {
            x = w.L + e.DX;
            y = w.T + e.DY;
            return e.DX >= 0 && e.DY >= 0 && e.DX < w.W && e.DY < w.Hgt;
        }
        // a mode change on a saved pad: converted so it stays on the same spot; false: can not (resave the pad)
        public static bool Convert(PadEntry e, bool toWindow, IWindows ws)
        {
            if (e.Window == toWindow)
                return true;
            if (toWindow) {
                WinInfo w = ws.AtPoint(e.X, e.Y);
                if (w == null)
                    return false;
                SetWindow(e, w, e.X, e.Y);
                return true;
            }
            WinInfo f = Find(e, ws.All(), ws.Foreground());
            int x, y;
            if (f == null || f.Minimized || !Target(e, f, out x, out y))
                return false;
            e.Window = false;
            e.X = x;
            e.Y = y;
            return true;
        }
    }

    // ---- the system volume (Core Audio): the default output (fader 4 in Mouse Mode) and input (pad page K3) ----
    [ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")]
    class MMDeviceEnumeratorCo { }
    [ComImport, Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IMMDeviceEnumerator
    {
        [PreserveSig] int EnumAudioEndpoints(int flow, int mask, out IntPtr devices);
        [PreserveSig] int GetDefaultAudioEndpoint(int flow, int role, out IMMDevice dev);
    }
    [ComImport, Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IMMDevice
    {
        [PreserveSig] int Activate(ref Guid iid, int ctx, IntPtr p, [MarshalAs(UnmanagedType.IUnknown)] out object o);
    }
    [ComImport, Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioEndpointVolume
    {
        [PreserveSig] int RegisterControlChangeNotify(IntPtr n);
        [PreserveSig] int UnregisterControlChangeNotify(IntPtr n);
        [PreserveSig] int GetChannelCount(out uint n);
        [PreserveSig] int SetMasterVolumeLevel(float db, ref Guid ctx);
        [PreserveSig] int SetMasterVolumeLevelScalar(float v, ref Guid ctx);
        [PreserveSig] int GetMasterVolumeLevel(out float db);
        [PreserveSig] int GetMasterVolumeLevelScalar(out float v);
    }
    static class Vol
    {
        static Guid IID_VOL = new Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), CTX = Guid.Empty;
        // the SMK's percent <-> Windows' scalar; a step, clamped
        public static float ToScalar(int pct) { return Math.Max(0, Math.Min(100, pct)) / 100f; }
        public static int FromScalar(float s) { return (int)Math.Round(Math.Max(0f, Math.Min(1f, s)) * 100f); }
        public static int Step(int pct, int step) { return Math.Max(0, Math.Min(100, pct + step)); }
        static IAudioEndpointVolume Endpoint(int which)          // 0 output (eRender), 1 input (eCapture); eConsole
        {
            try {
                IMMDeviceEnumerator en = (IMMDeviceEnumerator)new MMDeviceEnumeratorCo();
                IMMDevice dev;
                if (en.GetDefaultAudioEndpoint(which == Proto.VOL_IN ? 1 : 0, 0, out dev) != 0 || dev == null)
                    return null;
                object o;
                if (dev.Activate(ref IID_VOL, 23, IntPtr.Zero, out o) != 0)   // CLSCTX_ALL
                    return null;
                return o as IAudioEndpointVolume;
            } catch (Exception) {
                return null;
            }
        }
        public static int Get(int which)                       // percent, -1 = no such device
        {
            IAudioEndpointVolume v = Endpoint(which);
            float s;
            if (v == null || v.GetMasterVolumeLevelScalar(out s) != 0)
                return -1;
            return FromScalar(s);
        }
        public static int Set(int which, int pct)              // the level now, -1 = no such device
        {
            IAudioEndpointVolume v = Endpoint(which);
            if (v == null || v.SetMasterVolumeLevelScalar(ToScalar(pct), ref CTX) != 0)
                return -1;
            return Get(which);
        }
    }

    // ---- Windows ----
    static class Native
    {
        [StructLayout(LayoutKind.Sequential)]
        public struct POINT { public int X, Y; }
        [StructLayout(LayoutKind.Sequential)]
        public struct RECT { public int L, T, R, B; }
        [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
        [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
        [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
        [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr v);

        public static void DpiAware()                              // per-monitor v2 (Windows 10 1703+), else system
        {
            try {
                if (SetProcessDpiAwarenessContext(new IntPtr(-4)))
                    return;
            } catch (EntryPointNotFoundException) {
            }
            SetProcessDPIAware();
        }

        [StructLayout(LayoutKind.Sequential)]
        public struct MOUSEINPUT { public int dx, dy; public uint mouseData, dwFlags, time; public IntPtr dwExtraInfo; }
        [StructLayout(LayoutKind.Sequential)]
        public struct INPUT { public uint type; public MOUSEINPUT mi; }   // (MOUSEINPUT: the largest of the union)
        public const uint MOVE = 0x0001, LEFTDOWN = 0x0002, LEFTUP = 0x0004, RIGHTDOWN = 0x0008, RIGHTUP = 0x0010,
                          WHEEL = 0x0800, HWHEEL = 0x1000;
        [DllImport("user32.dll", SetLastError = true)]
        public static extern uint SendInput(uint n, INPUT[] inputs, int size);

        public static void Mouse(uint flags, int dx, int dy) { Mouse(flags, dx, dy, 0); }
        public static void Mouse(uint flags, int dx, int dy, int data)
        {
            INPUT[] i = new INPUT[1];
            i[0].type = 0;
            i[0].mi.dx = dx;
            i[0].mi.dy = dy;
            i[0].mi.dwFlags = flags;
            i[0].mi.mouseData = (uint)data;
            SendInput(1, i, Marshal.SizeOf(typeof(INPUT)));
        }

        // windows
        public delegate bool EnumProc(IntPtr h, IntPtr l);
        [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr l);
        [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
        [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
        [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
        [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
        [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(POINT p);
        [DllImport("user32.dll")] public static extern IntPtr GetAncestor(IntPtr h, uint flags);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
        [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
        [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
        [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
        [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
        [DllImport("user32.dll")] public static extern bool BringWindowToTop(IntPtr h);
        [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
        [DllImport("user32.dll")] public static extern bool AllowSetForegroundWindow(int pid);
        [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
        [DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr h, int attr, out RECT r, int size);
        [DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr h, int attr, out int v, int size);
        [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
        public static extern bool QueryFullProcessImageName(IntPtr h, int flags, StringBuilder s, ref int n);
        [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);

        // HID / SetupAPI
        [DllImport("hid.dll")] public static extern void HidD_GetHidGuid(out Guid g);
        [StructLayout(LayoutKind.Sequential)]
        public struct HIDD_ATTRIBUTES { public int Size; public ushort VendorID, ProductID, VersionNumber; }
        [DllImport("hid.dll")] public static extern bool HidD_GetAttributes(SafeFileHandle h, ref HIDD_ATTRIBUTES a);
        [DllImport("hid.dll")] public static extern bool HidD_GetPreparsedData(SafeFileHandle h, out IntPtr p);
        [DllImport("hid.dll")] public static extern bool HidD_FreePreparsedData(IntPtr p);
        [StructLayout(LayoutKind.Sequential)]
        public struct HIDP_CAPS
        {
            public ushort Usage, UsagePage, InputReportByteLength, OutputReportByteLength, FeatureReportByteLength;
            [MarshalAs(UnmanagedType.ByValArray, SizeConst = 17)] public ushort[] Reserved;
            public ushort NumberLinkCollectionNodes, NumberInputButtonCaps, NumberInputValueCaps, NumberInputDataIndices,
                NumberOutputButtonCaps, NumberOutputValueCaps, NumberOutputDataIndices, NumberFeatureButtonCaps,
                NumberFeatureValueCaps, NumberFeatureDataIndices;
        }
        [DllImport("hid.dll")] public static extern int HidP_GetCaps(IntPtr p, ref HIDP_CAPS c);

        [StructLayout(LayoutKind.Sequential)]
        public struct SP_DEVICE_INTERFACE_DATA { public int cbSize; public Guid InterfaceClassGuid; public int Flags; public IntPtr Reserved; }
        [DllImport("setupapi.dll", SetLastError = true)]
        public static extern IntPtr SetupDiGetClassDevs(ref Guid g, IntPtr e, IntPtr w, int flags);
        [DllImport("setupapi.dll", SetLastError = true)]
        public static extern bool SetupDiEnumDeviceInterfaces(IntPtr set, IntPtr info, ref Guid g, int i, ref SP_DEVICE_INTERFACE_DATA d);
        [DllImport("setupapi.dll", SetLastError = true, CharSet = CharSet.Auto)]
        public static extern bool SetupDiGetDeviceInterfaceDetail(IntPtr set, ref SP_DEVICE_INTERFACE_DATA d, IntPtr detail,
                                                                  int size, out int need, IntPtr info);
        [DllImport("setupapi.dll")] public static extern bool SetupDiDestroyDeviceInfoList(IntPtr set);

        [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Auto)]
        public static extern SafeFileHandle CreateFile(string name, uint access, uint share, IntPtr sec, uint disp,
                                                       uint flags, IntPtr tmpl);
        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool ReadFile(SafeFileHandle h, IntPtr buf, int n, IntPtr read, IntPtr ov);
        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool WriteFile(SafeFileHandle h, IntPtr buf, int n, IntPtr written, IntPtr ov);
        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool GetOverlappedResult(SafeFileHandle h, IntPtr ov, out int n, bool wait);
        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool CancelIo(SafeFileHandle h);
        [DllImport("kernel32.dll")] public static extern bool AttachConsole(int pid);

        public const uint GENERIC_READ = 0x80000000, GENERIC_WRITE = 0x40000000, SHARE_RW = 3, OPEN_EXISTING = 3,
                          FLAG_OVERLAPPED = 0x40000000;
        public const int DIGCF_PRESENT = 2, DIGCF_DEVICEINTERFACE = 0x10, ERROR_IO_PENDING = 997;

        // the SMK's helper interface: VID / PID and the vendor usage page; null = not there
        public static string FindDevice()
        {
            Guid g;
            HidD_GetHidGuid(out g);
            IntPtr set = SetupDiGetClassDevs(ref g, IntPtr.Zero, IntPtr.Zero, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
            if (set == new IntPtr(-1))
                return null;
            try {
                for (int i = 0; ; i++) {
                    SP_DEVICE_INTERFACE_DATA d = new SP_DEVICE_INTERFACE_DATA();
                    d.cbSize = Marshal.SizeOf(d);
                    if (!SetupDiEnumDeviceInterfaces(set, IntPtr.Zero, ref g, i, ref d))
                        return null;
                    int need;
                    SetupDiGetDeviceInterfaceDetail(set, ref d, IntPtr.Zero, 0, out need, IntPtr.Zero);
                    IntPtr det = Marshal.AllocHGlobal(need);
                    try {
                        Marshal.WriteInt32(det, IntPtr.Size == 8 ? 8 : 4 + Marshal.SystemDefaultCharSize);
                        if (!SetupDiGetDeviceInterfaceDetail(set, ref d, det, need, out need, IntPtr.Zero))
                            continue;
                        string path = Marshal.PtrToStringAuto(new IntPtr(det.ToInt64() + 4));
                        if (IsOurs(path))
                            return path;
                    } finally {
                        Marshal.FreeHGlobal(det);
                    }
                }
            } finally {
                SetupDiDestroyDeviceInfoList(set);
            }
        }
        static bool IsOurs(string path)
        {
            using (SafeFileHandle h = CreateFile(path, 0, SHARE_RW, IntPtr.Zero, OPEN_EXISTING, 0, IntPtr.Zero)) {
                if (h.IsInvalid)
                    return false;
                HIDD_ATTRIBUTES a = new HIDD_ATTRIBUTES();
                a.Size = Marshal.SizeOf(a);
                if (!HidD_GetAttributes(h, ref a) || a.VendorID != Proto.VID || a.ProductID != Proto.PID)
                    return false;
                IntPtr p;
                if (!HidD_GetPreparsedData(h, out p))
                    return false;
                try {
                    HIDP_CAPS c = new HIDP_CAPS();
                    HidP_GetCaps(p, ref c);
                    return c.UsagePage == Proto.USAGE_PAGE && c.InputReportByteLength == Proto.N + 1;
                } finally {
                    HidD_FreePreparsedData(p);
                }
            }
        }
    }

    // ---- the real desktop ----
    class Desktop : IWindows
    {
        const uint GA_ROOT = 2;
        static string Exe(IntPtr h)
        {
            uint pid;
            Native.GetWindowThreadProcessId(h, out pid);
            IntPtr p = Native.OpenProcess(0x1000, false, pid);     // PROCESS_QUERY_LIMITED_INFORMATION
            if (p == IntPtr.Zero)
                return "";
            try {
                StringBuilder s = new StringBuilder(1024);
                int n = s.Capacity;
                return Native.QueryFullProcessImageName(p, 0, s, ref n) ? Path.GetFileName(s.ToString()) : "";
            } finally {
                Native.CloseHandle(p);
            }
        }
        public static WinInfo Info(IntPtr h)
        {
            if (h == IntPtr.Zero || !Native.IsWindow(h))
                return null;
            WinInfo w = new WinInfo();
            w.H = h;
            StringBuilder s = new StringBuilder(512);
            Native.GetWindowText(h, s, s.Capacity);
            w.Title = s.ToString();
            s = new StringBuilder(256);
            Native.GetClassName(h, s, s.Capacity);
            w.Class = s.ToString();
            w.Exe = Exe(h);
            w.Minimized = Native.IsIconic(h);
            Native.RECT r;
            if (Native.DwmGetWindowAttribute(h, 9, out r, 16) != 0)   // DWMWA_EXTENDED_FRAME_BOUNDS (no shadow)
                Native.GetWindowRect(h, out r);
            w.L = r.L; w.T = r.T; w.R = r.R; w.B = r.B;
            return w;
        }
        static IntPtr Root(IntPtr h) { return h == IntPtr.Zero ? h : Native.GetAncestor(h, GA_ROOT); }
        public WinInfo Foreground() { return Info(Root(Native.GetForegroundWindow())); }
        public WinInfo AtPoint(int x, int y)
        {
            Native.POINT p;
            p.X = x;
            p.Y = y;
            WinInfo w = Info(Root(Native.WindowFromPoint(p)));
            return w != null && w.Class != "Progman" && w.Class != "WorkerW" ? w : null;   // (not the desktop)
        }
        public List<WinInfo> All()
        {
            List<WinInfo> l = new List<WinInfo>();
            Native.EnumWindows(delegate(IntPtr h, IntPtr x) {
                int cloaked;
                if (!Native.IsWindowVisible(h))
                    return true;
                if (Native.DwmGetWindowAttribute(h, 14, out cloaked, 4) == 0 && cloaked != 0)
                    return true;                                   // (hidden store apps, other desktops)
                WinInfo w = Info(h);
                if (w != null)
                    l.Add(w);
                return true;
            }, IntPtr.Zero);
            return l;
        }
        public WinInfo Refresh(WinInfo w) { return Info(w.H); }
        public void Restore(WinInfo w) { Native.ShowWindow(w.H, 9); }   // SW_RESTORE
        public void Focus(WinInfo w)                               // from a background (tray) program: share the input
        {                                                          // state with the thread in front, then come forward
            IntPtr fg = Native.GetForegroundWindow();
            uint pid, me = Native.GetCurrentThreadId(), them = fg == IntPtr.Zero ? 0 : Native.GetWindowThreadProcessId(fg, out pid);
            Native.AllowSetForegroundWindow(-1);
            bool att = them != 0 && them != me && Native.AttachThreadInput(me, them, true);
            Native.BringWindowToTop(w.H);
            Native.SetForegroundWindow(w.H);
            if (att)
                Native.AttachThreadInput(me, them, false);
        }
    }

    // ---- the link: one HID handle, overlapped reads (a thread) and writes (locked) ----
    class Link : IDisposable
    {
        SafeFileHandle h;
        IntPtr rbuf, rov, wbuf, wov;
        ManualResetEvent rev = new ManualResetEvent(false), wev = new ManualResetEvent(false);
        readonly object wlock = new object();
        static readonly int OVN = Marshal.SizeOf(typeof(NativeOverlapped));

        public static Link Open(string path)
        {
            SafeFileHandle h = Native.CreateFile(path, Native.GENERIC_READ | Native.GENERIC_WRITE, Native.SHARE_RW,
                                                 IntPtr.Zero, Native.OPEN_EXISTING, Native.FLAG_OVERLAPPED, IntPtr.Zero);
            if (h.IsInvalid)
                return null;
            Link l = new Link();
            l.h = h;
            l.rbuf = Marshal.AllocHGlobal(Proto.N + 1);
            l.wbuf = Marshal.AllocHGlobal(Proto.N + 1);
            l.rov = Marshal.AllocHGlobal(OVN);
            l.wov = Marshal.AllocHGlobal(OVN);
            return l;
        }
        static void OvInit(IntPtr ov, ManualResetEvent e)
        {
            NativeOverlapped o = new NativeOverlapped();
            o.EventHandle = e.SafeWaitHandle.DangerousGetHandle();
            Marshal.StructureToPtr(o, ov, false);
        }
        // one report from the SMK (64 bytes), null = timeout; throws when the device is gone
        public byte[] Read(int timeoutMs)
        {
            rev.Reset();
            OvInit(rov, rev);
            if (!Native.ReadFile(h, rbuf, Proto.N + 1, IntPtr.Zero, rov) &&
                Marshal.GetLastWin32Error() != Native.ERROR_IO_PENDING)
                throw new IOException("read failed");
            if (!rev.WaitOne(timeoutMs)) {
                Native.CancelIo(h);
                int dummy;
                Native.GetOverlappedResult(h, rov, out dummy, true);
                return null;
            }
            int n;
            if (!Native.GetOverlappedResult(h, rov, out n, false) || n < 2)
                throw new IOException("read failed");
            byte[] b = new byte[Proto.N];
            Marshal.Copy(new IntPtr(rbuf.ToInt64() + 1), b, 0, Math.Min(Proto.N, n - 1));
            return b;
        }
        public void Write(byte[] m)
        {
            lock (wlock) {
                byte[] b = new byte[Proto.N + 1];                  // report ID 0, then the 64 bytes
                Array.Copy(m, 0, b, 1, Math.Min(m.Length, Proto.N));
                Marshal.Copy(b, 0, wbuf, b.Length);
                wev.Reset();
                OvInit(wov, wev);
                if (!Native.WriteFile(h, wbuf, b.Length, IntPtr.Zero, wov) &&
                    Marshal.GetLastWin32Error() != Native.ERROR_IO_PENDING)
                    throw new IOException("write failed");
                if (!wev.WaitOne(1000)) {
                    Native.CancelIo(h);
                    throw new IOException("write timed out");
                }
                int n;
                if (!Native.GetOverlappedResult(h, wov, out n, false))
                    throw new IOException("write failed");
            }
        }
        public void Dispose()
        {
            if (h != null && !h.IsClosed) {
                Native.CancelIo(h);
                h.Dispose();
            }
            Thread.Sleep(20);                                      // (cancelled I/O finished before the buffers go)
            Marshal.FreeHGlobal(rbuf);
            Marshal.FreeHGlobal(wbuf);
            Marshal.FreeHGlobal(rov);
            Marshal.FreeHGlobal(wov);
        }
    }

    // ---- what the helper does for the SMK ----
    // ---- MIDI CTRL (stage 2j): the SMK's 32 knobs (4 banks x 8) and 16 faders (4 x 4), and its global settings. The SMK
    // keeps them; the helper shows the last it sent (midi.ini, so the editor has them while the SMK is away). A control:
    // 16 bytes, CC, mode (0 ABSOLUTE, 1 RELATIVE, 2 CW / CCW), format (0 SIGNED BIT, 1 BIN OFFSET, 2 2'S COMP), step
    // (1 FIXED), CW CC, CW VAL, CCW CC, CCW VAL, title (8: A-Z 0-9 space); a fader: CC, title. g: 0..31 knobs, 32..47
    // faders. The globals: Mouse Mode curve, release (10 ms), scroll speed, Y inverted, NEW PAD MODE, NEW FX MODE. ----
    class MidiCtl
    {
        public const int N = 48;
        public const int ABS = 0, REL = 1, CW = 2;
        public static readonly string[] MODES = { "ABSOLUTE", "RELATIVE", "CW / CCW" };
        public static readonly string[] FMTS = { "SIGNED BIT", "BIN OFFSET", "2'S COMPLEMENT" };
        public static readonly string[] FMT_SHORT = { "SB", "BIN", "2C" };
        public byte[][] C = new byte[N][];
        public bool[] Known = new bool[N];
        // [6] DAW FEEDBACK (stage 2l); [7] 1: (stage 2q) [8..14] each source's port, [15..18] the bend / mod wheel / pedal /
        // pads channel (an older SMK: [7] 0, they are not sent)
        public const int GN = 21, SRC = 7;                       // (21: stage 2s, the DAW pedal at [19] [20]; 19 before)
        public static readonly string[] SOURCES = { "KEYS", "BEND", "MOD WHEEL", "PEDAL", "KNOBS", "FADERS", "PADS" };
        public static readonly string[] PORTS = { "ARBI MIDI", "ARBI KEYS", "BOTH" };
        public static readonly string[] SCH = { "BEND", "MOD WHEEL", "PEDAL", "PADS" };
        public byte[] G = { 1, 20, 1, 0, 0, 0x80, 0, 1, 2, 2, 2, 2, 2, 2, 2, 0, 0, 0, 9 };
        public bool HasPorts { get { return G.Length >= GN && G[7] >= 1; } }
        public bool KnobShow { get { return G.Length >= GN && G[7] >= 2; } }
        public bool DawPedal { get { return G.Length >= GN && G[7] >= 3; } }    // (stage 2s: DAW MODE's sustain pedal)
        public static readonly string[] DPED = {
            "OFF (CC 64)", "PLAY / STOP", "PLAY", "STOP", "RECORD", "CYCLE", "MARKER", "CLICK", "UNDO", "SAVE", "DROP",
            // (v13) then any Mackie button, in the firmware's order (am_proto_mcu.c AM_MKF_*)
            "MCU BANK <", "MCU BANK >", "MCU CHAN <", "MCU CHAN >", "MCU REWIND", "MCU FAST FWD", "MCU STOP", "MCU PLAY",
            "MCU RECORD", "MCU RETURN TO ZERO", "MCU OPTION", "MCU CYCLE", "MCU MARKER", "MCU UNDO", "MCU SAVE", "MCU CLICK",
            "MCU TRACK", "MCU SEND", "MCU PAN", "MCU EQ", "MCU PLUG-IN", "MCU INSTRUMENT", "MCU FLIP", "MCU GLOBAL", "MCU ZOOM",
            "MCU SCRUB", "MCU UP", "MCU DOWN", "MCU LEFT", "MCU RIGHT", "MCU NUDGE", "MCU DROP", "MCU REPLACE",
            "MCU F1", "MCU F2", "MCU F3", "MCU F4", "MCU F5", "MCU F6", "MCU F7", "MCU F8" };
        public const int DPED_FIXED = 11;                                    // (the first 11: the stage 2s list)
        public static readonly string[] DPMODE = { "TAP", "MOMENTARY" };    // (stage 2r: SHOW in [3] bits 1..2)
        public static int Ch(byte[] c) { return c[3] >> 4; }                 // (stage 2q) a control's channel 0..15
        public static int Step(byte[] c) { return c[3] & 1; }
        public const int SHOW_FULL = 0, SHOW_TITLE = 1, SHOW_KNOB = 2;
        public static int Show(byte[] c) { return (c[3] >> 1) & 3; }      // (stage 2r) what the SMK's card shows
        public bool GKnown;
        public string IniPath;
        public MidiCtl(string path)
        {
            IniPath = path;
            for (int g = 0; g < N; g++) C[g] = new byte[16];
            Load();
        }
        public static bool IsKnob(int g) { return g < 32; }
        public static string Name(int g)
        {
            return g < 32 ? ((char)('A' + g / 8)).ToString() + " K" + (g % 8 + 1)
                          : ((char)('A' + (g - 32) / 4)).ToString() + " F" + ((g - 32) % 4 + 1);
        }
        public static string Title(byte[] c)
        {
            StringBuilder b = new StringBuilder();
            for (int k = 8; k < 16 && c[k] != 0; k++) b.Append((char)c[k]);
            return b.ToString();
        }
        public static string CleanTitle(string t)
        {
            StringBuilder b = new StringBuilder();
            foreach (char ch in (t ?? "").ToUpperInvariant())
                if (b.Length < 8 && ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' '))
                    b.Append(ch);
            return b.ToString().TrimEnd();
        }
        public static void SetTitle(byte[] c, string t)
        {
            t = CleanTitle(t);
            for (int k = 0; k < 8; k++) c[8 + k] = (byte)(k < t.Length ? t[k] : 0);
        }
        // what a control sends, in a line
        public static string Does(byte[] c, bool knob)
        {
            string ch = Ch(c) != 0 ? "  CH " + (Ch(c) + 1) : "";
            if (!knob) return "CC " + c[0] + "  0..127" + ch;
            if (c[1] == CW) return "CW CC" + c[4] + "=" + c[5] + "   CCW CC" + c[6] + "=" + c[7] + ch;
            return (c[1] == REL ? "RELATIVE " + FMT_SHORT[c[2] % 3] : "ABSOLUTE") + "  CC " + c[0] + ch;
        }
        public static bool Same(byte[] a, byte[] b)
        {
            if (a == null || b == null || a.Length != b.Length) return false;
            for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
            return true;
        }
        static string Hex(byte[] b) { return BitConverter.ToString(b).Replace("-", ""); }
        static byte[] Unhex(string h, int n)
        {
            if (h.Length != n * 2) return null;
            byte[] b = new byte[n];
            for (int i = 0; i < n; i++) b[i] = Convert.ToByte(h.Substring(i * 2, 2), 16);
            return b;
        }
        public void Load()
        {
            try {
                if (IniPath == null || !System.IO.File.Exists(IniPath)) return;
                foreach (string line in System.IO.File.ReadAllLines(IniPath)) {
                    int eq = line.IndexOf('=');
                    if (eq < 1) continue;
                    string k = line.Substring(0, eq).Trim(), v = line.Substring(eq + 1);
                    if (v.IndexOf(';') >= 0) v = v.Substring(0, v.IndexOf(';'));   // (a comment after the value)
                    v = v.Trim();
                    int g;
                    if (k == "G") {
                        byte[] b = Unhex(v, GN);
                        if (b == null) {                             // (an older file: 7 or 6; FEEDBACK ON, no ports)
                            byte[] b6 = Unhex(v, 19) ?? Unhex(v, 7) ?? Unhex(v, 6);
                            if (b6 != null) { b = new byte[GN]; Array.Copy(b6, b, b6.Length); }
                        }
                        if (b != null) { G = b; GKnown = true; }
                    } else if (k.StartsWith("C") && int.TryParse(k.Substring(1), out g) && g >= 0 && g < N) {
                        byte[] b = Unhex(v, 16);
                        if (b != null) { C[g] = b; Known[g] = true; }
                    }
                }
            } catch (Exception) {
            }
        }
        public void Save()
        {
            try {
                if (IniPath == null) return;
                StringBuilder b = new StringBuilder();
                b.AppendLine("; ARBI Mouse Helper: the SMK-37's MIDI CTRL knobs / faders and globals as it last sent them");
                for (int g = 0; g < N; g++)
                    if (Known[g]) b.AppendLine("C" + g + "=" + Hex(C[g]) + "    ; " + Name(g) + " " + Title(C[g]));
                if (GKnown) b.AppendLine("G=" + Hex(G));
                System.IO.File.WriteAllText(IniPath, b.ToString());
            } catch (Exception) {
            }
        }
    }

    // the SMK's keybed (MIDI CTRL, stage 2k), as the SMK has it (KEYBED_UP), kept in keybed.ini. The same maths as the
    // firmware (am_keys.c): the note each key plays, the velocity curves
    class KeyBed
    {
        public const int KEYS = 37, BASE = 48, BLK = 19, SN = 17;
        public const int SNAP = 0, MAP = 1, MUTE = 2, CHROM = 0;
        public const int KO_SCALE = 0, KO_NOTE = 1, KO_CC = 2, KO_OFF = 3;
        public const int VC_LINEAR = 0, VC_SOFT = 1, VC_HARD = 2, VC_FIXED = 3, VC_CUSTOM = 4;
        public static readonly string[] SCALES = { "CHROMATIC (off)", "MAJOR", "NATURAL MINOR", "HARMONIC MINOR", "MELODIC MINOR",
                                                   "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYDIAN", "LOCRIAN", "MAJOR PENTATONIC",
                                                   "MINOR PENTATONIC", "BLUES", "WHOLE TONE" };
        public static readonly string[] MODES = { "SNAP", "MAP", "MUTE" };
        public static readonly string[] MODE_TIP = { "an off-scale key plays the nearest scale note (the lower on a tie)",
                                                     "every key plays the next scale degree: all 37 keys in the scale",
                                                     "off-scale keys are silent" };
        public static readonly string[] NOTES = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        public static readonly string[] CURVES = { "LINEAR", "SOFT", "HARD", "FIXED", "CUSTOM" };
        public static readonly string[] KINDS = { "SCALE (as the keybed plays it)", "NOTE", "CC", "OFF" };
        static readonly int[] MASK = { 0xFFF, 0xAB5, 0x5AD, 0x9AD, 0xAAD, 0x6AD, 0x5AB, 0xAD5, 0x6B5, 0x56B, 0x295, 0x4A9, 0x4E9, 0x555 };
        static readonly byte[][] PTS = { new byte[] { 1, 43, 85, 127 }, new byte[] { 1, 58, 100, 127 }, new byte[] { 1, 20, 60, 127 } };
        public byte[] S = Defaults();                              // root scale mode ch trans+24 vc[0][6] vc[1][6]
        public byte[][] Ov = new byte[KEYS][];                     // per key: kind, note / CC, CC value (0 velocity, 1 127)
        public bool Known;
        public string IniPath;
        public static byte[] Defaults() { return new byte[] { 0, 0, 0, 0, 24, 0, 100, 1, 43, 85, 127, 0, 100, 1, 43, 85, 127 }; }
        // stage 2o, the SMK's play buttons ARP / NOTE REPEAT / SCALE / CHORD (KEYBED part 3, am_store.c am_kx_t): on (bits
        // 1 CHORD, 2 ARP, 4 NOTE REPEAT), chord type, feel, inversion, voicing, strum ms; arp pattern, rate, gate %,
        // octaves, latch; BPM; repeat rate, gate %; the scale SCALE turns back on. SCALE on / off is the scale itself
        public const int XN = 15, XO_CHORD = 1, XO_ARP = 2, XO_RPT = 4;
        public static readonly string[] CTYPES = { "DIATONIC (the scale's)", "MAJ", "MIN", "DIM", "AUG", "SUS2", "SUS4", "7", "MAJ7", "MIN7" };
        public static readonly string[] FEELS = { "BLOCK", "STRUM UP", "STRUM DOWN", "STRUM UP SLOW", "UP / DOWN ALT", "HARP ROLL",
                                                  "HUMANIZE LIGHT", "HUMANIZE HEAVY" };
        public static readonly string[] VOICINGS = { "CLOSE", "OPEN", "DROP 2" };
        public static readonly string[] ARPS = { "UP", "DOWN", "UP DOWN", "RANDOM", "AS PLAYED", "UP DOWN INCL", "REPEAT" };
        // (v13) who picks the keybed's channel (KEYBED part 0's byte 18, 0x80 | it): the SMK (GLOBE + keys 48-63 on the
        // fly, its SCALE / GLOBAL pages, and this app) or the HOST (this app alone; the SMK refuses its own ways)
        public const int CHM_SMK = 0, CHM_HOST = 1;
        public static readonly string[] CHMODES = { "SMK (on the fly)", "HOST (this app)" };
        public int ChMode;
        public bool ChModeKnown;                                   // (the SMK sent it: firmware v13 or later)
        public static readonly string[] RATES = { "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T", "1/32T" };
        public byte[] X = XDefaults();
        public static byte[] XDefaults() { return new byte[] { 0, 0, 0, 0, 0, 25, 0, 2, 50, 1, 0, 120, 2, 50, 1 }; }
        public static bool XValid(byte[] x)
        {
            return x.Length == XN && x[0] < 8 && x[1] < CTYPES.Length && x[2] < FEELS.Length && x[3] <= 3 && x[4] < VOICINGS.Length &&
                   x[5] >= 5 && x[5] <= 100 && x[6] < ARPS.Length && x[7] < RATES.Length && x[8] >= 10 && x[8] <= 100 &&
                   x[9] >= 1 && x[9] <= 4 && x[10] <= 1 && x[11] >= 40 && x[11] <= 240 && x[12] < RATES.Length &&
                   x[13] >= 10 && x[13] <= 100 && x[14] >= 1 && x[14] < SCALES.Length;
        }
        public bool SameX(KeyBed o) { return MidiCtl.Same(X, o.X); }
        public string XLabel()                                     // the SMK header's chips (as am_kx_label)
        {
            List<string> c = new List<string>();
            if ((X[0] & XO_CHORD) != 0) c.Add("CHORD " + (X[1] == 0 ? "DIATONIC" : CTYPES[X[1] % CTYPES.Length]) +
                                              ((X[0] & XO_ARP) == 0 ? " " + FEELS[X[2] % FEELS.Length] : ""));
            if ((X[0] & XO_ARP) != 0) c.Add("ARP " + ARPS[X[6] % ARPS.Length] + " " + RATES[X[7] % RATES.Length]);
            if ((X[0] & XO_RPT) != 0) c.Add((X[0] & XO_ARP) != 0 ? "(REPEAT paused by the arp)" : "REPEAT " + RATES[X[12] % RATES.Length]);
            return string.Join("  ·  ", c.ToArray());
        }
        public KeyBed(string path)
        {
            for (int k = 0; k < KEYS; k++) Ov[k] = new byte[3];
            IniPath = path;
            Load();
        }
        public KeyBed Clone()
        {
            KeyBed c = new KeyBed(null);
            c.S = (byte[])S.Clone();
            c.X = (byte[])X.Clone();
            for (int k = 0; k < KEYS; k++) c.Ov[k] = (byte[])Ov[k].Clone();
            c.Known = Known;
            c.ChMode = ChMode;
            c.ChModeKnown = ChModeKnown;
            return c;
        }
        public int Root { get { return S[0]; } }
        public int Scale { get { return S[1]; } }
        public int Mode { get { return S[2]; } }
        public int Ch { get { return S[3]; } }
        public int Trans { get { return S[4] - 24; } }
        public bool SameS(KeyBed o) { return MidiCtl.Same(S, o.S) && ChMode == o.ChMode; }
        public bool SameOv(KeyBed o, int blk)
        {
            for (int k = blk * BLK; k < Math.Min(KEYS, (blk + 1) * BLK); k++)
                if (!MidiCtl.Same(Ov[k], o.Ov[k])) return false;
            return true;
        }
        public bool InScale(int n)
        {
            int pc = ((n - Root) % 12 + 12) % 12;
            return ((MASK[Scale % MASK.Length] >> pc) & 1) != 0;
        }
        // the note key k plays by the scale (b: key 0's note, the octave in); -1 none (am_keys.c am_kb_note)
        public int ScaleNote(int k, int b)
        {
            int n = b + Trans + k;
            if (Scale != CHROM) {
                if (Mode == MAP) {
                    n = b + Trans;
                    while (!InScale(n)) n++;
                    for (int j = 0; j < k; j++) { do n++; while (!InScale(n)); }
                } else if (!InScale(n)) {
                    if (Mode == MUTE) return -1;
                    for (int d = 1; d < 12; d++) {
                        if (InScale(n - d)) { n -= d; break; }
                        if (InScale(n + d)) { n += d; break; }
                    }
                }
            }
            return n < 0 || n > 127 ? -1 : n;
        }
        // what key k plays at octave 0: the note / CC (-1 nothing) and its kind
        public int Out(int k, out int kind)
        {
            kind = Ov[k][0];
            if (kind == KO_OFF) return -1;
            if (kind == KO_NOTE || kind == KO_CC) return Ov[k][1];
            kind = KO_SCALE;
            return ScaleNote(k, BASE);
        }
        public bool OffScale(int k)                                // (shown grey: SNAP moves it, MUTE silences it)
        {
            int kind;
            int n = Out(k, out kind);
            return n < 0 || kind == KO_SCALE && Scale != CHROM && Mode == SNAP && !InScale(BASE + Trans + k);
        }
        public static string NoteName(int n) { return n < 0 ? "-" : NOTES[n % 12] + (n / 12 - 1); }
        public string Plays(int k)
        {
            int kind;
            int n = Out(k, out kind);
            if (kind == KO_OFF) return "OFF";
            if (kind == KO_CC) return "CC" + n + (Ov[k][2] != 0 ? "=127" : "");
            return NoteName(n);
        }
        public string Label()
        {
            return Scale == CHROM ? "CHROMATIC (scale off)" : NOTES[Root % 12] + " " + SCALES[Scale % SCALES.Length] + "  " + MODES[Mode % 3];
        }
        public static byte[] Points(byte[] s, int c)
        {
            int o = 5 + 6 * c;
            if (s[o] == VC_CUSTOM) return new byte[] { s[o + 2], s[o + 3], s[o + 4], s[o + 5] };
            return (byte[])PTS[s[o] < VC_FIXED ? s[o] : 0].Clone();
        }
        // a velocity through curve c (0 keys, 1 pads) of settings s (am_keys.c am_vc_eval)
        public static int Eval(byte[] s, int c, int vin)
        {
            int o = 5 + 6 * c;
            long x = vin < 1 ? 1 : vin > 127 ? 127 : vin;
            if (s[o] == VC_FIXED) return s[o + 1] >= 1 && s[o + 1] <= 127 ? s[o + 1] : 100;
            if (s[o] == VC_LINEAR) return (int)x;
            byte[] q = Points(s, c);
            long[] p = { q[0], q[1], q[2], q[3] }, m = new long[4];
            m[0] = p[1] - p[0];
            m[1] = (p[2] - p[0]) / 2;
            m[2] = (p[3] - p[1]) / 2;
            m[3] = p[3] - p[2];
            long t = (x - 1) * 3 * 32768 / 126, u;
            int i = (int)(t >> 15);
            if (i > 2) { i = 2; u = 32768; } else u = t & 32767;
            long u2 = u * u >> 15, u3 = u2 * u >> 15;
            long y = ((2 * u3 - 3 * u2 + 32768) * p[i] + (u3 - 2 * u2 + u) * m[i] + (-2 * u3 + 3 * u2) * p[i + 1] +
                      (u3 - u2) * m[i + 1]) >> 15;
            return (int)(y < 1 ? 1 : y > 127 ? 127 : y);
        }
        public static bool Valid(byte[] s)
        {
            if (s.Length != SN || s[0] > 11 || s[1] >= SCALES.Length || s[2] > 2 || s[3] > 15 || s[4] > 48) return false;
            for (int c = 0; c < 2; c++) {
                if (s[5 + 6 * c] > VC_CUSTOM) return false;
                for (int i = 1; i < 6; i++) if (s[5 + 6 * c + i] < 1 || s[5 + 6 * c + i] > 127) return false;
            }
            return true;
        }
        public void Load()
        {
            try {
                if (IniPath == null || !System.IO.File.Exists(IniPath)) return;
                foreach (string line in System.IO.File.ReadAllLines(IniPath)) {
                    int eq = line.IndexOf('=');
                    if (eq < 1) continue;
                    string k = line.Substring(0, eq).Trim(), v = line.Substring(eq + 1);
                    if (v.IndexOf(';') >= 0) v = v.Substring(0, v.IndexOf(';'));
                    v = v.Trim();
                    if (k == "S" && v.Length == SN * 2) {
                        byte[] b = new byte[SN];
                        for (int i = 0; i < SN; i++) b[i] = Convert.ToByte(v.Substring(i * 2, 2), 16);
                        if (Valid(b)) { S = b; Known = true; }
                    } else if (k == "X" && v.Length == XN * 2) {
                        byte[] b = new byte[XN];
                        for (int i = 0; i < XN; i++) b[i] = Convert.ToByte(v.Substring(i * 2, 2), 16);
                        if (XValid(b)) X = b;
                    } else if (k == "C" && (v == "0" || v == "1")) {
                        ChMode = v == "1" ? CHM_HOST : CHM_SMK;
                    } else if (k == "O" && v.Length == KEYS * 6) {
                        for (int i = 0; i < KEYS * 3; i++) Ov[i / 3][i % 3] = Convert.ToByte(v.Substring(i * 2, 2), 16);
                    }
                }
            } catch (Exception) {
            }
        }
        public void Save()
        {
            try {
                if (IniPath == null) return;
                StringBuilder b = new StringBuilder();
                b.AppendLine("; ARBI Mouse Helper: the SMK-37's keybed (MIDI CTRL) as it last sent it");
                StringBuilder o = new StringBuilder();
                for (int k = 0; k < KEYS; k++) foreach (byte x in Ov[k]) o.Append(x.ToString("X2"));
                StringBuilder sh = new StringBuilder();
                foreach (byte x in S) sh.Append(x.ToString("X2"));
                b.AppendLine("S=" + sh + "    ; " + Label());
                b.AppendLine("C=" + ChMode + "    ; the channel from: " + CHMODES[ChMode & 1]);
                b.AppendLine("O=" + o);
                StringBuilder xh = new StringBuilder();
                foreach (byte x in X) xh.Append(x.ToString("X2"));
                b.AppendLine("X=" + xh + "    ; " + (XLabel() == "" ? "play buttons off" : XLabel()));
                System.IO.File.WriteAllText(IniPath, b.ToString());
            } catch (Exception) {
            }
        }
    }

    partial class Helper
    {
        public Pads P;
        public FxPages F;
        public IWindows Win = new Desktop();
        public IPointer Ptr = new RealPointer();
        public volatile string Status = "SEARCHING FOR THE SMK-37";
        public volatile bool Connected;
        public Action<string> Clip;                                // puts text on the clipboard (the UI thread)
        public Action Changed;                                     // the status changed (the tray)
        public Action<byte[]> Sent;                                // (the tests: what went to the SMK)
        Link link;
        byte seq;
        volatile bool run = true;
        bool snapping, snapLeft;                                   // a snap / an FX knob open; LEFT pressed in it
        int snapX, snapY;                                          // .. where the pointer goes back to
        int snapLastMs;

        public Helper(Pads p) : this(p, new FxPages(Path.Combine(Path.GetDirectoryName(p.Path), "fxpages.ini"))) { }
        public Helper(Pads p, FxPages f)
        {
            P = p;
            F = f;
            M = new MidiCtl(p.Path == null ? null : Path.Combine(Path.GetDirectoryName(p.Path), "midi.ini"));
            K = new KeyBed(p.Path == null ? null : Path.Combine(Path.GetDirectoryName(p.Path), "keybed.ini"));
            PatchInit();                                           // (stage 2p: PatchPages.cs)
        }

        // ---- the keybed (stage 2k): KEYBED_UP kept, KEYBED sent, KEYS_UP the live view ----
        public KeyBed K;
        public volatile bool KbSeen, XKnown;                       // (XKnown: the SMK has the KEYS page, stage 2o)
        public Action KeysChanged;                                 // KEYS_UP came (the editor lights the keys, the dot)
        public volatile int LiveVin, LiveVout, LiveSrc, LiveHits;
        public long LiveMask;
        byte[] awaitS, awaitX;
        byte[][] awaitOv = new byte[2][];
        static byte[] OvBlock(KeyBed k, int blk)
        {
            int f = blk * KeyBed.BLK, n = Math.Min(KeyBed.BLK, KeyBed.KEYS - f);
            byte[] a = new byte[3 + 3 * n];
            a[0] = (byte)(blk + 1);
            a[1] = (byte)f;
            a[2] = (byte)n;
            for (int j = 0; j < n; j++) Array.Copy(k.Ov[f + j], 0, a, 3 + 3 * j, 3);
            return a;
        }
        // the parts of k that differ from what the SMK has (settings; the 2 override blocks); false: not online
        public bool SendKeybed(KeyBed k)
        {
            lock (this) {
                if (!Online) return false;
                if (!k.SameS(K)) {
                    byte[] a = new byte[2 + KeyBed.SN];
                    Array.Copy(k.S, 0, a, 1, KeyBed.SN);
                    a[1 + KeyBed.SN] = (byte)(0x80 | (k.ChMode & 1));   // (v13: who picks the channel; an older SMK ignores it)
                    awaitS = (byte[])k.S.Clone();
                    Send(Proto.Msg(Proto.KEYBED, seq++, a));
                }
                if (!k.SameX(K)) {                              // (stage 2o: the KEYS page; an older SMK ignores it)
                    byte[] a = new byte[1 + KeyBed.XN];
                    a[0] = 3;
                    Array.Copy(k.X, 0, a, 1, KeyBed.XN);
                    awaitX = (byte[])k.X.Clone();
                    Send(Proto.Msg(Proto.KEYBED, seq++, a));
                }
                for (int b = 0; b < 2; b++)
                    if (!k.SameOv(K, b)) {
                        byte[] a = OvBlock(k, b);
                        awaitOv[b] = a;
                        Send(Proto.Msg(Proto.KEYBED, seq++, a));
                    }
                return true;
            }
        }
        void KeybedUp(byte[] m)
        {
            if (m[2] == 0) {
                byte[] sv = new byte[KeyBed.SN];
                Array.Copy(m, 3, sv, 0, KeyBed.SN);
                if (awaitS != null && !MidiCtl.Same(awaitS, sv)) Refused.Add("KEYBED settings");
                awaitS = null;
                if (KeyBed.Valid(sv)) K.S = sv;
                K.Known = true;
                if (m.Length > 3 + KeyBed.SN && (m[3 + KeyBed.SN] & 0x80) != 0 && (m[3 + KeyBed.SN] & 0x7F) <= KeyBed.CHM_HOST) {
                    K.ChMode = m[3 + KeyBed.SN] & 0x7F;           // (v13) who picks the channel, as the SMK has it
                    K.ChModeKnown = true;
                }
            } else if (m[2] == 3) {                             // (stage 2o) the KEYS page
                byte[] xv = new byte[KeyBed.XN];
                Array.Copy(m, 3, xv, 0, KeyBed.XN);
                if (awaitX != null && !MidiCtl.Same(awaitX, xv)) Refused.Add("play buttons (ARP / REPEAT / SCALE / CHORD)");
                awaitX = null;
                if (KeyBed.XValid(xv)) K.X = xv;
                XKnown = true;
            } else if (m[2] == 1 || m[2] == 2) {
                int f = m[3], n = Math.Min((int)m[4], KeyBed.BLK), b = m[2] - 1;
                for (int j = 0; j < n && f + j < KeyBed.KEYS; j++) Array.Copy(m, 5 + 3 * j, K.Ov[f + j], 0, 3);
                if (awaitOv[b] != null) {
                    for (int j = 0; j < n; j++) {
                        bool same = true;
                        for (int i = 0; i < 3; i++) same &= awaitOv[b][3 + 3 * j + i] == m[5 + 3 * j + i];
                        if (!same) Refused.Add("KEY " + (f + j + 1));
                    }
                    awaitOv[b] = null;
                }
            }
            KbSeen = true;
            K.Save();
            if (MidiChanged != null) MidiChanged();
        }
        // ---- DAW feedback (stage 2l): the knobs' / faders' values as the SMK has them ----
        public byte[] Vals = new byte[48];
        public bool ValsKnown;
        public Action ValsChanged;
        void ValuesUp(byte[] m)
        {
            byte[] v = new byte[48];
            Array.Copy(m, 2, v, 0, 48);
            Vals = v;
            ValsKnown = true;
            if (ValsChanged != null) ValsChanged();
        }
        // the value of control gi (the knobs 0..31, the faders 32..47), -1 not known
        public int Val(int gi)
        {
            if (!ValsKnown || gi < 0 || gi >= 48) return -1;
            return Vals[gi] > 127 ? -1 : Vals[gi];
        }
        void KeysUp(byte[] m)
        {
            long mask = 0;
            for (int i = 0; i < 5; i++) mask |= (long)m[2 + i] << (8 * i);
            LiveMask = mask;
            LiveVin = m[7];
            LiveVout = m[8];
            LiveSrc = m[9];
            LiveHits = m[10];
            if (KeysChanged != null) KeysChanged();
        }


        // ---- MIDI CTRL (stage 2j): read from the SMK (CTRL_GET at link-up), edited in the editor, sent (CTRL / GLOBAL) ----
        public MidiCtl M;
        public Action MidiChanged;                                 // CTRL_UP / GLOBAL_UP came (the editor redraws)
        public volatile bool MidiSeen;                             // this link: the SMK answered (its firmware has CTRL)
        Dictionary<int, byte[]> awaiting = new Dictionary<int, byte[]>();
        byte[] awaitGlob;
        public List<string> Refused = new List<string>();          // sent, the SMK kept its own (a title too wide, ...)
        public void AskMidi()
        {
            lock (this)
                if (link != null) Send(Proto.Msg(Proto.CTRL_GET, seq++, 15));
        }
        public bool SendCtrls(Dictionary<int, byte[]> d)
        {
            lock (this) {
                if (!Online) return false;
                List<int> keys = new List<int>(d.Keys);
                keys.Sort();
                for (int s = 0; s < keys.Count; s += 3) {
                    int n = Math.Min(3, keys.Count - s);
                    byte[] a = new byte[1 + 17 * n];
                    a[0] = (byte)n;
                    for (int j = 0; j < n; j++) {
                        int g = keys[s + j];
                        a[1 + 17 * j] = (byte)g;
                        Array.Copy(d[g], 0, a, 2 + 17 * j, 16);
                        awaiting[g] = (byte[])d[g].Clone();
                    }
                    Send(Proto.Msg(Proto.CTRL, seq++, a));
                }
                return true;
            }
        }
        public bool SendGlobal(byte[] g6)
        {
            lock (this) {
                if (!Online) return false;
                awaitGlob = (byte[])g6.Clone();
                Send(Proto.Msg(Proto.GLOBAL, seq++, g6));
                return true;
            }
        }
        void CtrlUp(byte[] m)
        {
            int n = Math.Min(3, (int)m[2]);
            for (int j = 0; j < n; j++) {
                int o = 3 + 17 * j, g = m[o];
                if (g >= MidiCtl.N) continue;
                byte[] c = new byte[16];
                Array.Copy(m, o + 1, c, 0, 16);
                byte[] want;
                if (awaiting.TryGetValue(g, out want)) {
                    awaiting.Remove(g);
                    if (!MidiCtl.Same(want, c)) Refused.Add(MidiCtl.Name(g));
                }
                M.C[g] = c;
                M.Known[g] = true;
            }
            MidiSeen = true;
            M.Save();
            if (MidiChanged != null) MidiChanged();
        }
        void GlobalUp(byte[] m)
        {
            byte[] g = new byte[MidiCtl.GN];
            Array.Copy(m, 2, g, 0, MidiCtl.GN);           // ([8]: 0 = ON from a 2k SMK too; [9] 0: no ports, 2p before)
            if (g[6] > 2) g[6] = 0;
            if (g[7] == 0) for (int i = 7; i < MidiCtl.GN; i++) g[i] = 0;     // (1 ports, 2 SHOW, 3 the DAW pedal: kept)
            if (g[7] < 3 || g[19] >= MidiCtl.DPED.Length || g[20] >= MidiCtl.DPMODE.Length) { g[19] = 0; g[20] = 0; }
            if (awaitGlob != null && !MidiCtl.Same(awaitGlob, g)) Refused.Add("GLOBAL");
            awaitGlob = null;
            M.G = g;
            M.GKnown = true;
            MidiSeen = true;
            M.Save();
            if (MidiChanged != null) MidiChanged();
        }

        void Send(byte[] m)
        {
            if (Sent != null)
                Sent(m);
            Link l = link;
            if (l == null)
                return;
            try {
                l.Write(m);
            } catch (IOException e) {
                if (WriteLost++ < 20)                              // (a report the SMK never got: said, the first 20)
                    Program.Log("write lost: " + m[0].ToString("X2") + (m[0] == V2.ENV ? "/" + m[3].ToString("X2") : "") + " " + e.Message);
            }
        }
        public int WriteLost;
        int healTick;
        void SendMap() { Send(Proto.Map(seq++, P)); }
        int[] last = { -2, -2 };                                  // the levels last told (an outside change: told)
        void SendVol(int which, int lv)                            // VOL: which, percent (255: no such device)
        {
            last[which & 1] = lv;
            Send(Proto.Msg(Proto.VOL, seq++, (byte)which, (byte)(lv < 0 ? 255 : lv)));
        }
        void Result(int pad, byte cmd, bool ok, byte why)
        {
            Send(Proto.Msg(Proto.PAD_RESULT, seq++, (byte)pad, cmd, (byte)(ok ? 1 : 0), why));
        }
        void SendFxMap() { Send(Proto.FxMap(seq++, F)); }

        // ---- "Reset all saved coordinates": a backup, the ini cleared, the SMK told (now, or when it connects) ----
        public const int RESET_PADS = 1, RESET_FX = 2, RESET_ALL = 3;
        public bool ForceOnline;                                   // (the tests: as if the SMK were connected)
        public bool Online { get { return link != null || ForceOnline; } }
        public int PadCount() { int n = 0; for (int i = 0; i < 16; i++) if (P.Pad[i].Set) n++; return n; }
        public int FxCount() { int n = 0; for (int i = 0; i < 128; i++) if (F.Slot[i].Set) n++; return n; }
        // Documents\SMK37_Mouse\backup\yyyyMMdd-HHmmss\ (pads.ini, fxpages.ini as they were); the folder made
        public string Backup()
        {
            string d = Path.Combine(Path.GetDirectoryName(P.Path), "backup", DateTime.Now.ToString("yyyyMMdd-HHmmss"));
            Directory.CreateDirectory(d);
            if (File.Exists(P.Path))
                File.Copy(P.Path, Path.Combine(d, Path.GetFileName(P.Path)), true);
            if (File.Exists(F.Path))
                File.Copy(F.Path, Path.Combine(d, Path.GetFileName(F.Path)), true);
            return d;
        }
        // what: RESET_PADS / RESET_FX / RESET_ALL; the backup folder back (the link thread tells the SMK)
        public string ResetAll(int what) { return ResetAll(what, false); }
        // clearTitles: also the titles of what is reset (else kept: a title stays until it is typed again)
        public string ResetAll(int what, bool clearTitles)
        {
            lock (this) {
                string d = Backup();
                if ((what & RESET_PADS) != 0)
                    for (int i = 0; i < 16; i++) {
                        string n = P.Pad[i].Name;
                        P.Pad[i] = new PadEntry();             // (no position; HOVER; the SMK: NEW PAD MODE)
                        P.Pad[i].Name = clearTitles ? "" : n;
                    }
                if ((what & RESET_FX) != 0) {
                    for (int i = 0; i < 128; i++) {
                        string n = F.Slot[i].Name;
                        F.Slot[i] = new PadEntry();
                        F.Slot[i].Name = clearTitles ? "" : n;
                    }
                    if (clearTitles)
                        for (int p = 0; p < 16; p++)
                            F.PageName[p] = "";
                    SaveFx();
                }
                P.PendingReset |= what & RESET_ALL;
                if (clearTitles && (what & RESET_ALL) != 0)
                    P.PendingTitles = 1;
                SaveIni();
                return d;
            }
        }

        // ---- the editor (Stream Deck like): two-way selection, spots set from here, staged edits sent together ----
        public void SaveSettings() { lock (this) SaveIni(); }
        public Action<int, int> SmkSelected;                       // SELECT_UP: kind (0 FX slot, 1 pad, 2 FX page), index
        public Func<int, int, Bitmap> Grab;                        // a picture around a screen point (null: none, tests)
        bool syncedLink;                                           // this link: the editor's behaviours sent (FX_BEHS_UP: old)
        public void Run0ForTests() { syncedLink = false; }   // (a new link: the tests)
        public PadEntry Entry(int kind, int i) { return kind == Proto.TK_FX ? F.Slot[i & 127] : P.Pad[i & 15]; }
        public string ThumbPath(int kind, int i)
        {
            return Path.Combine(Path.Combine(Path.GetDirectoryName(P.Path), "thumbs"),
                                kind == Proto.TK_FX ? "fx_p" + (i / 8 + 1) + "_k" + (i % 8 + 1) + ".png" : "pad_" + (i + 1) + ".png");
        }
        // the saved spot's picture (the editor's key): taken at the pointer when a spot is saved
        void Thumb(int kind, int i)
        {
            int x, y;
            Ptr.Get(out x, out y);
            ThumbAt(kind, i, x, y);
        }
        void ThumbAt(int kind, int i, int x, int y)
        {
            if (Grab == null)
                return;
            try {
                using (Bitmap b = Grab(x, y)) {
                    if (b == null)
                        return;
                    string p = ThumbPath(kind, i);
                    Directory.CreateDirectory(Path.GetDirectoryName(p));
                    b.Save(p, System.Drawing.Imaging.ImageFormat.Png);
                }
            } catch (Exception) {
            }
        }
        // the real picture: 120 x 80 around the point, a cross on it
        public static Bitmap ScreenGrab(int x, int y)
        {
            Bitmap b = new Bitmap(120, 80);
            using (Graphics g = Graphics.FromImage(b)) {
                g.CopyFromScreen(x - 60, y - 40, 0, 0, b.Size);
                using (Pen p = new Pen(Color.FromArgb(255, 220, 0), 1)) {
                    g.DrawLine(p, 52, 40, 57, 40); g.DrawLine(p, 63, 40, 68, 40);
                    g.DrawLine(p, 60, 32, 60, 37); g.DrawLine(p, 60, 43, 60, 48);
                }
            }
            return b;
        }
        void SendSel(int kind, int i)
        {
            Send(Proto.Msg(Proto.SELECT, seq++, (byte)kind, (byte)i));
        }
        // the editor's selection: the SMK frames it (an FX slot: its page shown); SEL_NONE, SEL_CLOSED
        public void Select(int kind, int i)
        {
            lock (this)
                if (Online)
                    SendSel(kind, i);
        }
        // the spot for a control set from the editor (Ctrl + left click at x, y): WINDOW: the window under the point
        public bool AssignAt(int kind, int i, int x, int y, bool window, out string why)
        {
            lock (this) {
                PadEntry e = Entry(kind, i);
                why = "";
                if (window) {
                    WinInfo w = Win.AtPoint(x, y);
                    if (w == null) {
                        why = "no window under the pointer";
                        return false;
                    }
                    Pick.SetWindow(e, w, x, y);
                } else {
                    e.Window = false;
                    e.X = x;
                    e.Y = y;
                }
                e.Set = true;
                ThumbAt(kind, i, x, y);
                SaveKind(kind);
                if (Online) {
                    if (kind == Proto.TK_FX) {
                        FxResult(i, Proto.FX_SAVE, true, 0);       // (the SMK: "P5 K3 SAVED")
                        SendFxMap();
                    } else {
                        Result(i, Proto.PAD_SAVE, true, 0);
                        SendMap();
                    }
                }
                return true;
            }
        }
        void SaveKind(int kind)
        {
            if (kind == Proto.TK_FX) SaveFx();
            else SaveIni();
        }
        // a coordinate typed / nudged / a window picked in the inspector: kept now (the SMK only needs the flags)
        public void EditSpot(int kind, int i, Action<PadEntry> edit)
        {
            lock (this) {
                PadEntry e = Entry(kind, i);
                edit(e);
                SaveKind(kind);
                if (Online) {
                    if (kind == Proto.TK_FX) SendFxMap();
                    else SendMap();
                }
            }
        }
        // the spot removed (Delete); its title stays (a title stays until it is typed again)
        public void ClearSpot(int kind, int i)
        {
            EditSpot(kind, i, delegate(PadEntry e) { e.Set = false; });
            try { File.Delete(ThumbPath(kind, i)); } catch (Exception) { }
        }
        // where Test moves the pointer (nothing restored, focused or clicked); why: AM_VH_WHY_*
        public byte TestPoint(int kind, int i, out int x, out int y)
        {
            lock (this) {
                PadEntry e = Entry(kind, i);
                x = e.X;
                y = e.Y;
                if (!e.Set)
                    return Proto.WHY_NOT_SET;
                if (!e.Window)
                    return Proto.WHY_NONE;
                WinInfo w = Pick.Find(e, Win.All(), Win.Foreground());
                if (w == null || w.Minimized)
                    return Proto.WHY_NO_WINDOW;
                return Pick.Target(e, w, out x, out y) ? Proto.WHY_NONE : Proto.WHY_OUTSIDE;
            }
        }
        // a WINDOW entry's window, found now (the inspector's "found" line)
        public WinInfo FindWindow(PadEntry e)
        {
            return e.Window ? Pick.Find(e, Win.All(), Win.Foreground()) : null;
        }
        // a tile dragged onto another (same kind): moved (swapped) or copied, its title and picture too
        public bool MoveSlot(int kind, int from, int to, bool copy)
        {
            if (from == to)
                return false;
            lock (this) {
                PadEntry a = Entry(kind, from), b = Entry(kind, to);
                PadEntry n = Clone(a);
                if (copy) {
                    Put(kind, to, n);
                } else {
                    Put(kind, to, n);
                    Put(kind, from, Clone(b));
                }
                string pa = ThumbPath(kind, from), pb = ThumbPath(kind, to), tmp = pb + ".tmp";
                try {
                    if (File.Exists(tmp)) File.Delete(tmp);
                    if (!copy && File.Exists(pb)) File.Move(pb, tmp);
                    else if (File.Exists(pb)) File.Delete(pb);
                    if (File.Exists(pa)) File.Copy(pa, pb, true);
                    if (!copy) {
                        if (File.Exists(pa)) File.Delete(pa);
                        if (File.Exists(tmp)) File.Move(tmp, pa);
                    }
                } catch (Exception) {
                }
                SaveKind(kind);
                SyncAll();
                return true;
            }
        }
        static PadEntry Clone(PadEntry a)
        {
            PadEntry n = new PadEntry();
            n.Set = a.Set; n.Window = a.Window; n.X = a.X; n.Y = a.Y; n.DX = a.DX; n.DY = a.DY;
            n.Exe = a.Exe; n.Title = a.Title; n.Class = a.Class; n.Action = a.Action; n.Name = a.Name;
            return n;
        }
        void Put(int kind, int i, PadEntry e)
        {
            if (kind == Proto.TK_FX) F.Slot[i] = e;
            else P.Pad[i] = e;
        }
        // the edits staged in the editor (Save and send): a title, a behaviour / action, a mode; null / -1: as it is
        public class Edit { public int Kind, Index, Beh = -1, Mode = -1; public string Title; }
        // applied, kept in both ini, sent (now, or on connect); the mode changes that could not be done: returned
        public List<string> ApplyEdits(List<Edit> edits, string[] pageNames)
        {
            List<string> bad = new List<string>();
            lock (this) {
                foreach (Edit d in edits) {
                    PadEntry e = Entry(d.Kind, d.Index);
                    if (d.Title != null)
                        e.Name = Titles.Clean(d.Title);
                    if (d.Beh >= 0)
                        e.Action = (PadAction)(d.Beh & 3);
                    if (d.Mode >= 0 && e.Window != (d.Mode == 1)) {
                        if (!e.Set)
                            e.Window = d.Mode == 1;
                        else if (!Pick.Convert(e, d.Mode == 1, Win))
                            bad.Add((d.Kind == Proto.TK_FX ? "P" + (d.Index / 8 + 1) + " K" + (d.Index % 8 + 1) : "PAD " + (d.Index + 1)) +
                                    ": " + (d.Mode == 1 ? "no window at the spot" : "its window is not open") + " (mode not changed)");
                    }
                }
                for (int p = 0; pageNames != null && p < 16; p++)
                    if (pageNames[p] != null)
                        F.PageName[p] = Titles.Clean(pageNames[p]);
                SaveFx();
                P.PendingTitles = 1;
                P.PendingSync = 1;
                SaveIni();
                if (Online) {
                    FlushSync();
                    FlushTitles();
                }
            }
            return bad;
        }
        void SyncAll()
        {
            P.PendingSync = 1;
            P.PendingTitles = 1;
            SaveIni();
            if (Online) {
                FlushSync();
                FlushTitles();
            }
        }
        public static byte[] Behs(byte seq, FxPages f)             // FX_BEHS: 2 bits per slot, 4 slots a byte
        {
            byte[] m = Proto.Msg(Proto.FX_BEHS, seq);
            for (int s = 0; s < 128; s++)
                m[2 + s / 4] |= (byte)(((int)f.Slot[s].Action & 3) << (2 * (s % 4)));
            return m;
        }
        public static byte[] Acts(byte seq, Pads p)
        {
            byte[] m = Proto.Msg(Proto.PAD_ACTS, seq);
            for (int i = 0; i < 16; i++)
                m[2 + i] = p.Pad[i].ActByte();
            return m;
        }
        // the editor's behaviours and actions to the SMK (before the maps: the SMK then has nothing to push back)
        public bool FlushSync()
        {
            lock (this) {
                if (P.PendingSync == 0 || !Online)
                    return false;
                Send(Behs(seq++, F));
                Send(Acts(seq++, P));
                SendMap();
                SendFxMap();
                syncedLink = true;
                P.PendingSync = 0;
                SaveIni();
                return true;
            }
        }
        // FX_BEHS_UP (link-up): the SMK's behaviours taken, unless this link already sent the editor's
        void BehsUp(byte[] m)
        {
            if (syncedLink)
                return;
            bool ch = false;
            for (int s = 0; s < 128; s++) {
                PadAction a = (PadAction)((m[2 + s / 4] >> (2 * (s % 4))) & 3);
                if (F.Slot[s].Action != a) {
                    F.Slot[s].Action = a;
                    ch = true;
                }
            }
            if (ch) {
                SaveFx();
                if (Changed != null)
                    Changed();
            }
        }

        // ---- titles: typed here (the window's "Edit titles"), sent to the SMK, which keeps and shows them ----
        public string GetTitle(int kind, int i)
        {
            return kind == Proto.TK_FX ? F.Slot[i].Name : kind == Proto.TK_PAD ? P.Pad[i].Name : F.PageName[i];
        }
        void PutTitle(int kind, int i, string s)
        {
            if (kind == Proto.TK_FX) F.Slot[i].Name = s;
            else if (kind == Proto.TK_PAD) P.Pad[i].Name = s;
            else F.PageName[i] = s;
        }
        // the editor's Save: the titles kept in both ini, sent exactly (an empty one clears it on the SMK)
        public void SetTitles(string[] fx, string[] pads, string[] pages)
        {
            lock (this) {
                for (int i = 0; i < 128 && fx != null; i++) PutTitle(Proto.TK_FX, i, Titles.Clean(fx[i]));
                for (int i = 0; i < 16 && pads != null; i++) PutTitle(Proto.TK_PAD, i, Titles.Clean(pads[i]));
                for (int i = 0; i < 16 && pages != null; i++) PutTitle(Proto.TK_PAGE, i, Titles.Clean(pages[i]));
                SaveFx();
                P.PendingTitles = 1;
                SaveIni();
            }
        }
        // all titles to the SMK, 3 per report; exact: every one (an empty one clears); else the set ones (a merge)
        void SendTitles(bool exact)
        {
            int[] count = { 128, 16, 16 };
            for (int k = 0; k < 3; k++)
                for (int first = 0; first < count[k]; first += 3) {
                    int n = Math.Min(3, count[k] - first);
                    bool any = false;
                    byte[] m = Proto.Msg(Proto.TITLES, seq++, (byte)(k | (exact ? Proto.EXACT : 0)), (byte)first, (byte)n);
                    for (int j = 0; j < n; j++) {
                        byte[] t = Encoding.ASCII.GetBytes(GetTitle(k, first + j));
                        Array.Copy(t, 0, m, 5 + 16 * j, Math.Min(t.Length, Titles.MAX));
                        any |= t.Length > 0;
                    }
                    if (exact || any)
                        Send(m);
                }
        }
        // typed titles told (exactly) when the SMK is there; kept pending while it is not
        public bool FlushTitles()
        {
            lock (this) {
                if (P.PendingTitles == 0 || !Online)
                    return false;
                SendTitles(true);
                P.PendingTitles = 0;
                SaveIni();
                return true;
            }
        }
        // on connect: pending ones exactly, else a merge (the SMK keeps titles this helper has none for)
        void ConnectTitles()
        {
            if (P.PendingTitles != 0)
                FlushTitles();
            else
                SendTitles(false);
        }
        // TITLES_UP: the SMK's titles; taken where this helper has none (a reinstalled helper gets them back)
        void TitlesUp(byte[] m)
        {
            int k = m[2] & 0x7F, first = m[3], n = Math.Min(3, (int)m[4]);
            int[] count = { 128, 16, 16 };
            bool got = false;
            if (k > 2)
                return;
            for (int j = 0; j < n && first + j < count[k]; j++) {
                int e = 5 + 16 * j, l = 0;
                while (l < Titles.MAX && m[e + l] != 0)
                    l++;
                string s = Titles.Clean(Encoding.ASCII.GetString(m, e, l));
                if (s.Length > 0 && GetTitle(k, first + j).Length == 0) {
                    PutTitle(k, first + j, s);
                    got = true;
                }
            }
            if (got) {
                SaveFx();
                SaveIni();
                if (Changed != null)
                    Changed();
            }
        }
        // the pending reset told: RESET, then both maps (empty where reset); kept pending while the SMK is not there
        public bool FlushReset()
        {
            lock (this) {
                if (P.PendingReset == 0 || !Online)
                    return false;
                Send(Proto.Msg(Proto.RESET, seq++, (byte)P.PendingReset));
                SendMap();
                SendFxMap();
                P.PendingReset = 0;
                SaveIni();
                return true;
            }
        }
        void FxResult(int slot, byte cmd, bool ok, byte why)
        {
            Send(Proto.Msg(Proto.FX_RESULT, seq++, (byte)slot, cmd, (byte)(ok ? 1 : 0), why));
        }
        void SaveIni()
        {
            try {
                P.Save();
            } catch (Exception) {
            }
        }
        void SaveFx()
        {
            try {
                F.Save();
            } catch (Exception) {
            }
        }

        // the pointer position saved into e (WINDOW: relative to the window there); why 0 = saved
        byte SaveAt(PadEntry e, bool win)
        {
            int x, y;
            Ptr.Get(out x, out y);
            if (win) {
                WinInfo w = Pick.SaveWindow(Win.Foreground(), Win.AtPoint(x, y));
                if (w == null)
                    return Proto.WHY_NO_WINDOW;
                Pick.SetWindow(e, w, x, y);
            } else {
                e.Window = false;
                e.X = x;
                e.Y = y;
            }
            e.Set = true;
            return Proto.WHY_NONE;
        }

        void SnapEnd()
        {
            if (!snapping)
                return;
            snapping = false;
            if (snapLeft)
                Ptr.Input(Native.LEFTUP, 0, 0, 0);
            snapLeft = false;
            Ptr.Set(snapX, snapY);
        }

        void DoAction(PadAction a)
        {
            if (a == PadAction.Click || a == PadAction.DoubleClick) {
                Ptr.Input(Native.LEFTDOWN, 0, 0, 0);
                Ptr.Input(Native.LEFTUP, 0, 0, 0);
            }
            if (a == PadAction.DoubleClick) {
                Ptr.Input(Native.LEFTDOWN, 0, 0, 0);
                Ptr.Input(Native.LEFTUP, 0, 0, 0);
            }
            if (a == PadAction.RightClick) {
                Ptr.Input(Native.RIGHTDOWN, 0, 0, 0);
                Ptr.Input(Native.RIGHTUP, 0, 0, 0);
            }
        }

        // a pad pressed: its screen point (WINDOW: the window found, restored, brought forward); why 0 = go
        public byte PadTarget(PadEntry e, out int x, out int y)
        {
            x = e.X;
            y = e.Y;
            if (!e.Set)
                return Proto.WHY_NOT_SET;
            if (!e.Window)
                return Proto.WHY_NONE;
            WinInfo w = Pick.Find(e, Win.All(), Win.Foreground());
            if (w == null)
                return Proto.WHY_NO_WINDOW;
            if (w.Minimized) {
                Win.Restore(w);
                Thread.Sleep(150);                                 // (the restore animation)
            }
            if (P.FocusOnPress) {
                Win.Focus(w);
                Thread.Sleep(30);
            }
            WinInfo r = Win.Refresh(w);
            if (r == null || r.Minimized)
                return Proto.WHY_NO_WINDOW;
            return Pick.Target(e, r, out x, out y) ? Proto.WHY_NONE : Proto.WHY_OUTSIDE;
        }

        public void Handle(byte[] m)
        {
            int pad = m[2] & 15;
            switch (m[0]) {
            case Proto.SNAP_BEGIN:
                SnapEnd();                                         // (one still open: ended first)
                Ptr.Get(out snapX, out snapY);
                if (P.Clipboard && Clip != null)
                    Clip(snapX + "," + snapY);
                Ptr.Input(Native.LEFTDOWN, 0, 0, 0);
                snapping = snapLeft = true;
                snapLastMs = Environment.TickCount;
                Send(Proto.Msg(Proto.SNAP_ACK, seq++, 1));
                break;
            case Proto.MOVE: {
                int dx, dy;
                Proto.Move(m, out dx, out dy);
                if (snapping)
                    Ptr.Input(Native.MOVE, dx, dy, 0);
                snapLastMs = Environment.TickCount;
                break;
            }
            case Proto.WHEEL: {                                    // an FX knob's scroll: v (+ up), h (+ right) notches
                int v, h;
                Proto.Move(m, out v, out h);
                if (snapping && v != 0)
                    Ptr.Input(Native.WHEEL, 0, 0, v * 120);
                if (snapping && h != 0)
                    Ptr.Input(Native.HWHEEL, 0, 0, h * 120);
                snapLastMs = Environment.TickCount;
                break;
            }
            case Proto.SNAP_END:
                SnapEnd();
                break;
            case Proto.FX_BEGIN: {                                 // an FX knob turned: the pointer to the slot's saved
                int slot = m[2] & 127, beh = m[3] & 3, x, y;       // spot; a drag: LEFT down there; SNAP_END: back to it
                PadEntry e = F.Slot[slot];
                SnapEnd();
                byte why = PadTarget(e, out x, out y);
                if (why != Proto.WHY_NONE) {
                    FxResult(slot, Proto.FX_BEGIN, false, why);
                    break;
                }
                snapX = x;                                     // (the end: the saved spot, not where the pointer was)
                snapY = y;
                Ptr.Set(x, y);
                snapLeft = beh == (int)FxBeh.SnapV || beh == (int)FxBeh.SnapH;
                if (snapLeft)
                    Ptr.Input(Native.LEFTDOWN, 0, 0, 0);
                snapping = true;
                snapLastMs = Environment.TickCount;
                if ((int)e.Action != beh) {
                    e.Action = (PadAction)beh;
                    SaveFx();
                }
                FxResult(slot, Proto.FX_BEGIN, true, 0);
                break;
            }
            case Proto.FX_SAVE: {
                int slot = m[2] & 127;
                PadEntry e = F.Slot[slot];
                byte why = SaveAt(e, (m[3] & Proto.WIN) != 0);
                if (why == Proto.WHY_NONE) {
                    e.Action = (PadAction)(m[3] & 3);
                    SaveFx();
                    Thumb(Proto.TK_FX, slot);
                }
                FxResult(slot, Proto.FX_SAVE, why == Proto.WHY_NONE, why);
                SendFxMap();
                break;
            }
            case Proto.FX_BEH: {
                PadEntry e = F.Slot[m[2] & 127];
                e.Action = (PadAction)(m[3] & 3);
                if (e.Set || e.Name.Length > 0)
                    SaveFx();
                break;
            }
            case Proto.FX_CLEAR: {
                int slot = m[2] & 127;
                bool was = F.Slot[slot].Set;
                F.Slot[slot].Set = false;
                SaveFx();
                FxResult(slot, Proto.FX_CLEAR, was, was ? (byte)0 : Proto.WHY_NOT_SET);
                SendFxMap();
                break;
            }
            case Proto.PAD_GO: {
                PadEntry e = P.Pad[pad];
                int x, y;
                byte why = PadTarget(e, out x, out y);
                if (why != Proto.WHY_NONE) {
                    Result(pad, Proto.PAD_GO, false, why);
                    break;
                }
                Ptr.Set(x, y);
                DoAction((PadAction)(m[3] & 3));
                Result(pad, Proto.PAD_GO, true, 0);
                break;
            }
            case Proto.PAD_SAVE: {
                PadEntry e = P.Pad[pad];
                byte why = SaveAt(e, (m[3] & Proto.WIN) != 0);
                if (why != Proto.WHY_NONE) {
                    Result(pad, Proto.PAD_SAVE, false, why);
                    break;
                }
                e.Action = (PadAction)(m[3] & 3);
                SaveIni();
                Thumb(Proto.TK_PAD, pad);
                Result(pad, Proto.PAD_SAVE, true, 0);
                SendMap();
                break;
            }
            case Proto.PAD_ACTION: {
                PadEntry e = P.Pad[pad];
                bool win = (m[3] & Proto.WIN) != 0;
                e.Action = (PadAction)(m[3] & 3);
                if (!e.Set) {
                    e.Window = win;
                    break;
                }
                if (e.Window != win && !Pick.Convert(e, win, Win)) {
                    SaveIni();                                     // (the action kept; the mode: resave the pad)
                    Result(pad, Proto.PAD_ACTION, false, Proto.WHY_RESAVE);
                    break;
                }
                SaveIni();
                break;
            }
            case Proto.PAD_CLEAR: {
                bool was = P.Pad[pad].Set;
                P.Pad[pad].Set = false;
                SaveIni();
                Result(pad, Proto.PAD_CLEAR, was, was ? (byte)0 : Proto.WHY_NOT_SET);
                SendMap();
                break;
            }
            case Proto.VOL_GET:
            case Proto.VOL_SET:
            case Proto.VOL_STEP: {
                int which = m[2] == Proto.VOL_IN ? Proto.VOL_IN : Proto.VOL_OUT, lv;
                if (m[0] == Proto.VOL_SET)
                    lv = Vol.Set(which, m[3]);
                else if (m[0] == Proto.VOL_STEP) {
                    lv = Vol.Get(which);
                    if (lv >= 0)
                        lv = Vol.Set(which, Vol.Step(lv, (sbyte)m[3]));
                } else
                    lv = Vol.Get(which);
                SendVol(which, lv);
                break;
            }
            case Proto.SELECT_UP:                          // (stage 2p: 5 a PATCH pad, 6 a knob, 7 a page; 16-bit index)
                if (SmkSelected != null && m[2] <= Proto.TK_FADER)
                    SmkSelected(m[2], m[3]);
                else if (SmkSelected != null && ((m[2] >= PP.SK_PAD && m[2] <= PP.SK_PAGE) || m[2] == PP.SK_FADER))
                    SmkSelected(m[2], m[3] | m[4] << 8);
                else if (SmkSelected != null && m[2] == PP.SK_SHOWN)   // (the page the SMK shows: page | sub << 8)
                    SmkSelected(m[2], m[3] | m[4] << 8);
                break;
            case Proto.CTRL_UP:
                CtrlUp(m);
                break;
            case Proto.GLOBAL_UP:
                GlobalUp(m);
                break;
            case Proto.KEYBED_UP:
                KeybedUp(m);
                break;
            case Modes.UP:                                 // (v13) MODES / ZONES / CALIBRATE (DeckModes.cs)
                ModesUp(m);
                break;
            case Screen2.UP:                               // the SMK SCREEN window's pictures (ScreenForm.cs)
                ScreenUp(m);
                break;
            case Proto.KEYS_UP:
                KeysUp(m);
                break;
            case Proto.VALUES_UP:
                ValuesUp(m);
                break;
            case Proto.FX_BEHS_UP:
                BehsUp(m);
                break;
            case Proto.TITLES_UP:
                TitlesUp(m);
                break;
            case PP.PADS_UP:
            case PP.KNOBS_UP:
            case PP.SEQ_UP:
            case PP.INFO_UP:
            case PP.RUN:
            case PP.STITLES_UP:
            case PP.SPOT_UP:
            case PP.KSAVE_UP:
            case PP.FADERS_UP:                             // (faders: PatchPages.cs, PatchFaders.cs)
            case PP.FMOVE_UP:
            case PP.FGET_UP:
            case PP.BEND_UP:
                PatchIn(m);
                break;
            case V2.ENV:                                   // V2: the plugin action transport (V2Link.cs)
                V2In(m);
                break;
            case Proto.HELLO:
                FlushReset();                              // (a reset made while the SMK was away)
                ConnectTitles();
                SendVol(Proto.VOL_OUT, Vol.Get(Proto.VOL_OUT));
                SendVol(Proto.VOL_IN, Vol.Get(Proto.VOL_IN));
                SendMap();
                SendFxMap();
                V2Hello();                                 // (V2: CAPABILITY_SYNC; an older SMK drops it)
                break;
            }
        }

        void SetStatus(string s, bool c)
        {
            Status = s;
            Connected = c;
            if (Changed != null)
                Changed();
        }

        // the link thread: find the SMK, read its reports, ping every second; again after it goes
        public void Run()
        {
            while (run) {
                string path = null;
                try {
                    path = Native.FindDevice();
                } catch (Exception) {
                }
                if (path == null) {
                    SetStatus("SMK-37 NOT FOUND (ARBI MIDI, MOUSE MODE BUILD)", false);
                    Thread.Sleep(1000);
                    continue;
                }
                Link l = Link.Open(path);
                if (l == null) {
                    SetStatus("SMK-37 FOUND, CAN NOT OPEN IT", false);
                    Thread.Sleep(1000);
                    continue;
                }
                link = l;
                SetStatus("CONNECTED TO THE SMK-37", true);
                Program.Log("linked to the SMK-37");
                int lastPing = 0;
                try {
                    Send(Proto.Msg(Proto.PING, seq++, Proto.VERSION));
                    FlushReset();
                    ConnectTitles();
                    syncedLink = false;
                    FlushSync();
                    MidiSeen = false;
                    Md = null;                                 // (v13: MODES_UP again for this link)
                    awaiting.Clear();
                    Send(Proto.Msg(Proto.CTRL_GET, seq++, 15));    // (stage 2j: the knobs, faders, globals; v13: + MODES)
                    PatchLinkUp();                             // (stage 2p: the PATCH pages as the SMK has them)
                    V2Hello();                                 // (V2: not only at the SMK's HELLO: it says that only when
                                                               // nothing talked to it for 2.5 s, e.g. not after a quick restart)
                    SendMap();
                    SendFxMap();
                    SendVol(Proto.VOL_OUT, Vol.Get(Proto.VOL_OUT));
                    SendVol(Proto.VOL_IN, Vol.Get(Proto.VOL_IN));
                    lastPing = Environment.TickCount;
                    while (run) {
                        byte[] m = l.Read(100);
                        if (P.PendingSync != 0)
                            FlushSync();                           // (the editor's Save and send, just now)
                        if (P.PendingTitles != 0)
                            FlushTitles();                         // (titles typed just now)
                        if (P.PendingReset != 0)
                            FlushReset();                          // (Reset all saved coordinates, just now)
                        if (m != null)
                            lock (this) Handle(m);                 // (not while the window resets)
                        if (Environment.TickCount - lastPing >= 1000) {
                            l.Write(Proto.Msg(Proto.PING, seq++, Proto.VERSION));
                            lastPing = Environment.TickCount;
                            lock (this) V2Retry();                 // (V2: CAPABILITY_SYNC lost after HELLO: again)
                            if (++healTick % 5 == 0) PatchHeal();  // (the PATCH pages the SMK lacks: again)
                            for (int w = 0; w < 2; w++) {
                                int o = Vol.Get(w);
                                if (o != last[w])
                                    SendVol(w, o);             // (changed outside: the SMK picks the fader up again)
                            }
                        }
                        if (snapping && Environment.TickCount - snapLastMs > 3000)
                            SnapEnd();                             // (the SMK went quiet in a snap)
                    }
                } catch (IOException) {
                } catch (Exception e) {
                    Program.Log("link error " + e);         // (a bug: logged, the link opened again)
                }
                SnapEnd();
                link = null;
                l.Dispose();
                SetStatus("SMK-37 DISCONNECTED", false);
                Program.Log("the SMK-37 link closed");
                Thread.Sleep(500);
            }
        }
        public void Stop()
        {
            run = false;
        }
    }

    // ---- shortcuts (.lnk) with the AppUserModelID: the installer's Start Menu / Desktop ones, Start with Windows ----
    static class Shortcut
    {
        public const string AUMID = "ARBI.SMKCtrlDeck";
        [ComImport, Guid("00021401-0000-0000-C000-000000000046")] class CShellLink { }
        [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("000214F9-0000-0000-C000-000000000046")]
        interface IShellLinkW
        {
            void GetPath([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder f, int n, IntPtr fd, int flags);
            void GetIDList(out IntPtr p);
            void SetIDList(IntPtr p);
            void GetDescription([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder s, int n);
            void SetDescription([MarshalAs(UnmanagedType.LPWStr)] string s);
            void GetWorkingDirectory([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder s, int n);
            void SetWorkingDirectory([MarshalAs(UnmanagedType.LPWStr)] string s);
            void GetArguments([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder s, int n);
            void SetArguments([MarshalAs(UnmanagedType.LPWStr)] string s);
            void GetHotkey(out short k);
            void SetHotkey(short k);
            void GetShowCmd(out int c);
            void SetShowCmd(int c);
            void GetIconLocation([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder s, int n, out int i);
            void SetIconLocation([MarshalAs(UnmanagedType.LPWStr)] string s, int i);
            void SetRelativePath([MarshalAs(UnmanagedType.LPWStr)] string s, int r);
            void Resolve(IntPtr h, int flags);
            void SetPath([MarshalAs(UnmanagedType.LPWStr)] string s);
        }
        [StructLayout(LayoutKind.Sequential, Pack = 4)] struct PropKey { public Guid Fmt; public uint Pid; }
        [StructLayout(LayoutKind.Explicit)] struct PropVar
        {
            [FieldOffset(0)] public ushort Vt;
            [FieldOffset(8)] public IntPtr Ptr;
            [FieldOffset(16)] public IntPtr Pad;
        }
        [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99")]
        interface IPropertyStore
        {
            void GetCount(out uint n);
            void GetAt(uint i, out PropKey k);
            void GetValue(ref PropKey k, out PropVar v);
            void SetValue(ref PropKey k, ref PropVar v);
            void Commit();
        }
        [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
        public static extern int SetCurrentProcessExplicitAppUserModelID(string id);
        [DllImport("ole32.dll")] static extern int PropVariantClear(ref PropVar v);

        // a .lnk at path to this exe (args), the AppUserModelID set (the taskbar groups it with the running helper)
        public static void Make(string path, string args)
        {
            string exe = Application.ExecutablePath;
            IShellLinkW l = (IShellLinkW)new CShellLink();
            l.SetPath(exe);
            l.SetArguments(args ?? "");
            l.SetWorkingDirectory(Path.GetDirectoryName(exe));
            l.SetDescription("SMK CTRL Deck: the PC side of the SMK-37 (Mouse Mode, FX and PATCH pages, knobs, ports)");
            l.SetIconLocation(IconPath(), 0);
            PropKey k = new PropKey();
            k.Fmt = new Guid("9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3");
            k.Pid = 5;                                             // PKEY_AppUserModel_ID
            PropVar v = new PropVar();
            v.Vt = 31;                                             // VT_LPWSTR
            v.Ptr = Marshal.StringToCoTaskMemUni(AUMID);
            IPropertyStore ps = (IPropertyStore)l;
            ps.SetValue(ref k, ref v);
            ps.Commit();
            PropVariantClear(ref v);
            string dir = Path.GetDirectoryName(path);
            if (dir.Length > 0 && !Directory.Exists(dir))
                Directory.CreateDirectory(dir);
            ((System.Runtime.InteropServices.ComTypes.IPersistFile)l).Save(path, true);
            Marshal.ReleaseComObject(l);
        }
        // the AppUserModelID a .lnk carries ("" none)
        public static string ReadId(string path)
        {
            IShellLinkW l = (IShellLinkW)new CShellLink();
            ((System.Runtime.InteropServices.ComTypes.IPersistFile)l).Load(path, 0);
            PropKey k = new PropKey();
            k.Fmt = new Guid("9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3");
            k.Pid = 5;
            PropVar v;
            ((IPropertyStore)l).GetValue(ref k, out v);
            string s = v.Vt == 31 ? Marshal.PtrToStringUni(v.Ptr) : "";
            PropVariantClear(ref v);
            Marshal.ReleaseComObject(l);
            return s;
        }
        // the icon file the shortcuts and the taskbar use (a new name: Explorer's cache holds nothing old for it)
        public const string ICON_FILE = "ARBI Mouse Helper 2h.ico";
        public static string IconPath()
        {
            string p = Path.Combine(Path.GetDirectoryName(Application.ExecutablePath), ICON_FILE);
            try {
                if (!File.Exists(p))
                    File.WriteAllBytes(p, Art.Ico(Art.SIZES, -1));
            } catch (Exception) {
            }
            return File.Exists(p) ? p : Application.ExecutablePath;
        }
        [DllImport("shell32.dll")]
        static extern int SHGetPropertyStoreForWindow(IntPtr h, ref Guid iid, [MarshalAs(UnmanagedType.Interface)] out IPropertyStore ps);
        static void SetStr(IPropertyStore ps, uint pid, string s)
        {
            PropKey k = new PropKey();
            k.Fmt = new Guid("9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3");
            k.Pid = pid;
            PropVar v = new PropVar();
            v.Vt = 31;
            v.Ptr = Marshal.StringToCoTaskMemUni(s);
            ps.SetValue(ref k, ref v);
            PropVariantClear(ref v);
        }
        // a window's taskbar button: this app (AUMID), its icon and relaunch command (pinned from the running button)
        public static void SetWindow(IntPtr hwnd)
        {
            try {
                Guid iid = new Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99");
                IPropertyStore ps;
                if (SHGetPropertyStoreForWindow(hwnd, ref iid, out ps) != 0 || ps == null)
                    return;
                SetStr(ps, 5, AUMID);                              // PKEY_AppUserModel_ID
                SetStr(ps, 2, "\"" + Application.ExecutablePath + "\"");   // .._RelaunchCommand
                SetStr(ps, 3, IconPath() + ",0");                  // .._RelaunchIconResource
                SetStr(ps, 4, "SMK CTRL Deck");                // .._RelaunchDisplayNameResource
                ps.Commit();
                Marshal.ReleaseComObject(ps);
            } catch (Exception) {
            }
        }
        // Windows 11: the tray icon kept out of the overflow (its NotifyIconSettings entry: IsPromoted 1)
        public static int PromoteTray()
        {
            int n = 0;
            try {
                using (Microsoft.Win32.RegistryKey k = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(@"Control Panel\NotifyIconSettings")) {
                    if (k == null)
                        return 0;
                    foreach (string sub in k.GetSubKeyNames())
                        using (Microsoft.Win32.RegistryKey e = k.OpenSubKey(sub, true)) {
                            string p = e == null ? null : e.GetValue("ExecutablePath") as string;
                            if (p == null || !p.EndsWith("\\SMKCtrlDeck.exe", StringComparison.OrdinalIgnoreCase) ||
                                p.IndexOf("SMK CTRL Deck", StringComparison.OrdinalIgnoreCase) < 0)
                                continue;
                            object v = e.GetValue("IsPromoted");
                            if (!(v is int) || (int)v != 1)
                                e.SetValue("IsPromoted", 1, Microsoft.Win32.RegistryValueKind.DWord);
                            n++;
                        }
                }
            } catch (Exception) {
            }
            return n;
        }
        public static string StartupLink()
        {
            return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Startup), "SMK CTRL Deck.lnk");
        }
    }

    // ---- the editor's Ctrl + left click: a low-level mouse hook, only while a control is selected (armed) ----
    class ClickHook : IDisposable
    {
        public const int PASS = 0, SWALLOW = 1, CAPTURE = 2;
        const int WH_MOUSE_LL = 14, WM_LBUTTONDOWN = 0x201, WM_LBUTTONUP = 0x202, VK_CONTROL = 0x11;
        [StructLayout(LayoutKind.Sequential)] struct MSLL { public int X, Y; public uint Data, Flags, Time; public IntPtr Extra; }
        delegate IntPtr Proc(int code, IntPtr w, IntPtr l);
        [DllImport("user32.dll")] static extern IntPtr SetWindowsHookEx(int id, Proc p, IntPtr mod, uint thread);
        [DllImport("user32.dll")] static extern bool UnhookWindowsHookEx(IntPtr h);
        [DllImport("user32.dll")] static extern IntPtr CallNextHookEx(IntPtr h, int code, IntPtr w, IntPtr l);
        [DllImport("user32.dll")] public static extern short GetAsyncKeyState(int vk);
        [DllImport("kernel32.dll")] static extern IntPtr GetModuleHandle(string m);
        IntPtr h;
        Proc proc;
        bool swallowUp;
        public Func<bool> Armed;                                   // a control selected, the editor open
        public Func<int, int, bool> OverSelf;                      // the point is on the editor itself (a normal click)
        public Action<int, int> Capture;                           // Ctrl + left click at x, y (the UI thread)
        public static bool CtrlDown() { return GetAsyncKeyState(VK_CONTROL) < 0; }
        // the decision (the tests): a Ctrl + left press away from the editor while armed: swallowed and captured, its
        // release swallowed too (the plugin / DAW sees neither)
        public static int Decide(bool armed, bool ctrl, bool down, bool up, bool overSelf, ref bool swallowUp)
        {
            if (up && swallowUp) {
                swallowUp = false;
                return SWALLOW;
            }
            if (down && armed && ctrl && !overSelf) {
                swallowUp = true;
                return CAPTURE;
            }
            return PASS;
        }
        public void Install()
        {
            if (h != IntPtr.Zero)
                return;
            proc = Hook;
            h = SetWindowsHookEx(WH_MOUSE_LL, proc, GetModuleHandle(null), 0);
        }
        IntPtr Hook(int code, IntPtr w, IntPtr l)
        {
            if (code >= 0) {
                int msg = w.ToInt32();
                if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP) {
                    MSLL s = (MSLL)Marshal.PtrToStructure(l, typeof(MSLL));
                    bool down = msg == WM_LBUTTONDOWN;
                    int r = Decide(down && Armed != null && Armed(), down && CtrlDown(), down, !down,
                                   down && OverSelf != null && OverSelf(s.X, s.Y), ref swallowUp);
                    if (r == CAPTURE && Capture != null)
                        Capture(s.X, s.Y);
                    if (r != PASS)
                        return (IntPtr)1;
                }
            }
            return CallNextHookEx(h, code, w, l);
        }
        public void Dispose()
        {
            if (h != IntPtr.Zero)
                UnhookWindowsHookEx(h);
            h = IntPtr.Zero;
        }
    }

    // ---- the actions library: every action ARBI MIDI has; those the editor can put on a control (dragged) ----
    // an action in the editor's library. Type: FX (an FX knob's behaviour), PAD (a mouse pad's action), MODE (a MIDI CTRL
    // knob's mode / format: Value mode | format << 4), STEP (Value 1 FIXED), CC (a fader); the rest listed with why not
    // yet (KEY, TEXT, MULTI: planned, run by the SMK itself). Kinds: the controls it can go on.
    class LibAction
    {
        public string Group, Name, Why, Type;
        public int Kind = -1, Value;                               // Kind: the first control kind it goes on (-1: none)
        public int[] Kinds = new int[0];
        public LibAction(string g, string n, int kind, int v, string why)
        {
            Group = g; Name = n; Kind = kind; Value = v; Why = why;
            Type = kind == Proto.TK_FX ? "FX" : kind == Proto.TK_PAD ? "PAD" : "-";
            if (kind >= 0) Kinds = new int[] { kind };
        }
        static LibAction Midi(string n, string type, int v, params int[] kinds)
        {
            LibAction a = new LibAction("MIDI CTRL (knobs, faders)", n, kinds[0], v, null);
            a.Type = type;
            a.Kinds = kinds;
            return a;
        }
        public static readonly string[] FX_NAMES = { "DRAG SNAP ↕", "DRAG SNAP ↔", "SCROLL ↕", "SCROLL ↔" };
        public static readonly string[] PAD_NAMES = { "HOVER", "CLICK", "RIGHT CLICK", "DOUBLE CLICK" };
        const string NOT_SMK = "not an SMK knob job yet (the SMK's knobs send CCs: ABSOLUTE, RELATIVE, CW / CCW)";
        const string MM = "Mouse Mode knobs K1-K8 have fixed jobs (set the speed on the GLOBAL tab)";
        const string SYS = "fader 4 (Mouse Mode) is the system volume; its INPUT setting is on the SMK's GLOBAL page";
        const string PLANNED = "planned: the SMK will send keys, text and multi-actions itself (a later build)";
        public static List<LibAction> All()
        {
            List<LibAction> l = new List<LibAction>();
            for (int i = 0; i < 4; i++) l.Add(new LibAction("FX PAGE KNOB (pointer)", FX_NAMES[i], Proto.TK_FX, i, null));
            for (int i = 0; i < 4; i++) l.Add(new LibAction("MOUSE PAD (pointer)", PAD_NAMES[i], Proto.TK_PAD, i, null));
            l.Add(Midi("CC ABSOLUTE", "MODE", MidiCtl.ABS, Proto.TK_KNOB, Proto.TK_FADER));
            l.Add(Midi("CC RELATIVE: SIGNED BIT", "MODE", MidiCtl.REL | 0 << 4, Proto.TK_KNOB));
            l.Add(Midi("CC RELATIVE: BIN OFFSET", "MODE", MidiCtl.REL | 1 << 4, Proto.TK_KNOB));
            l.Add(Midi("CC RELATIVE: 2'S COMPLEMENT", "MODE", MidiCtl.REL | 2 << 4, Proto.TK_KNOB));
            l.Add(Midi("CW / CCW (two CCs)", "MODE", MidiCtl.CW, Proto.TK_KNOB));
            l.Add(Midi("STEP: DYNAMIC (accelerated)", "STEP", 0, Proto.TK_KNOB));
            l.Add(Midi("STEP: FIXED (1 per detent)", "STEP", 1, Proto.TK_KNOB));
            foreach (string s in new string[] { "PROGRAM CHANGE", "NOTE" })
                l.Add(new LibAction("MIDI CTRL (knobs, faders)", s, -1, 0, NOT_SMK));
            foreach (string s in new string[] { "SNAP ↔", "SNAP ↕", "DRAG ↔", "DRAG ↕", "MOVE ↔", "MOVE ↕",
                                                "SCROLL ↔", "SCROLL ↕" })
                l.Add(new LibAction("MOUSE MODE KNOBS (fixed)", s, -1, 0, MM));
            l.Add(new LibAction("SYSTEM", "SYSTEM VOLUME (fader 4)", -1, 0, SYS));
            l.Add(new LibAction("SYSTEM", "INPUT VOLUME (fader 4)", -1, 0, SYS));
            foreach (string s in new string[] { "KEY SHORTCUT (Ctrl / Alt / Shift / Win + key)", "TEXT STRING",
                                                "MULTI-ACTION (MIDI + mouse + keys)" }) {
                LibAction a = new LibAction("KEYS + MULTI-ACTIONS (planned)", s, -1, 0, PLANNED);
                a.Type = s.StartsWith("KEY") ? "KEY" : s.StartsWith("TEXT") ? "TEXT" : "MULTI";
                l.Add(a);
            }
            return l;
        }
        public string Where()
        {
            return Type == "FX" ? "an FX page knob" : Type == "PAD" ? "a mouse pad" :
                   Array.IndexOf(Kinds, (int)Proto.TK_FADER) >= 0 ? "a MIDI CTRL knob or fader" : "a MIDI CTRL knob (KNOBS + FADERS)";
        }
        // null: it can go on this control; else why not
        public string Check(int kind)
        {
            if (Why != null)
                return Why;
            if (Array.IndexOf(Kinds, kind) < 0)
                return "drop it on " + Where();
            return null;
        }
    }

    // ---- the editor (Stream Deck like): the SMK's controls as keys (left), the inspector and the actions (right) ----
    partial class EditorForm : Form
    {
        public const int TAB_FX = 0, TAB_PADS = 1, TAB_MIDI = 2, TAB_GLOBAL = 3, TAB_KEYS = 4;
        static readonly Color BG = Color.FromArgb(18, 18, 21), PANEL = Color.FromArgb(28, 28, 33), KEY = Color.FromArgb(34, 34, 40),
                              LINE = Color.FromArgb(60, 60, 68), TXT = Color.FromArgb(230, 230, 235), DIM = Color.FromArgb(130, 130, 140),
                              SEL = Color.FromArgb(255, 210, 0), DROP = Color.FromArgb(0, 200, 255);
        Helper h;
        public int Tab, Page, SelKind = -1, SelIndex = -1, KBank, FBank;
        // MIDI CTRL (stage 2j): the edits not sent yet (g: 0..31 knobs, 32..47 faders; the globals)
        Dictionary<int, byte[]> stagedCtl = new Dictionary<int, byte[]>();
        byte[] stagedGlob;
        Panel inspM, gp;
        Label mhead, mnote, lmfmt, lmstep, lcw, lccw, lmmode, lmcc, gnote;
        TextBox mtitle;
        ComboBox mmode, mfmt, mstep, gcurve, gscroll, gpmode, gfmode, gfb;
        NumericUpDown mcc, mcwcc, mcwval, mccwcc, mccwval, grel, mch;
        ComboBox[] gport = new ComboBox[MidiCtl.SRC];
        NumericUpDown[] gsch = new NumericUpDown[4];
        Label gpnote;
        CheckBox ginvy;
        ComboBox[] bmode = new ComboBox[4], bfmt = new ComboBox[4], bstep = new ComboBox[4];
        Button tabMidi, tabGlob;
        public static int G(int kind, int i) { return kind == Proto.TK_KNOB ? i & 31 : 32 + (i & 15); }
        public bool MidiSel() { return SelIndex >= 0 && (SelKind == Proto.TK_KNOB || SelKind == Proto.TK_FADER); }
        public byte[] EffCtl(int g)
        {
            byte[] c;
            return stagedCtl.TryGetValue(g, out c) ? c : h.M.C[g];
        }
        public bool CtlStaged(int g) { return stagedCtl.ContainsKey(g); }
        byte[] StagedCtl(int g, bool make)
        {
            byte[] c;
            if (stagedCtl.TryGetValue(g, out c) || !make)
                return c;
            c = (byte[])h.M.C[g].Clone();
            stagedCtl[g] = c;
            return c;
        }
        byte[] EffGlob() { return stagedGlob ?? h.M.G; }
        Dictionary<int, Helper.Edit> staged = new Dictionary<int, Helper.Edit>();
        string[] pageNames = new string[16];
        Deck deck;
        Panel insp;
        Label head, info, found, status, dirty, hint;
        TextBox title, pageName, exe, wtitle, wclass;
        ComboBox beh, mode;
        NumericUpDown nx, ny;
        Label lx, ly, lwin;
        Button pickWin, test, clear, save, revert, tabFx, tabPads, screenToggle;
        CheckBox auto;
        TreeView lib;
        ClickHook hook = new ClickHook();
        Form tip;
        Label tipText;
        ScreenForm screenForm;
        bool screenFollow;
        System.Windows.Forms.Timer tick = new System.Windows.Forms.Timer();
        bool loading, pickingWindow;
        public bool NoHook;                                        // (--editor-shot: no hook, no timer)
        Dictionary<string, Image> thumbs = new Dictionary<string, Image>();
        Dictionary<string, DateTime> thumbTime = new Dictionary<string, DateTime>();

        static int Key(int kind, int i) { return kind * 1000 + i; }
        Helper.Edit Staged(int kind, int i, bool make)
        {
            Helper.Edit e;
            if (staged.TryGetValue(Key(kind, i), out e) || !make)
                return e;
            e = new Helper.Edit();
            e.Kind = kind;
            e.Index = i;
            staged[Key(kind, i)] = e;
            return e;
        }
        public string EffTitle(int kind, int i)
        {
            Helper.Edit e = Staged(kind, i, false);
            return e != null && e.Title != null ? Titles.Clean(e.Title) : h.Entry(kind, i).Name;
        }
        public int EffBeh(int kind, int i)
        {
            Helper.Edit e = Staged(kind, i, false);
            return e != null && e.Beh >= 0 ? e.Beh : (int)h.Entry(kind, i).Action;
        }
        public bool EffWin(int kind, int i)
        {
            Helper.Edit e = Staged(kind, i, false);
            return e != null && e.Mode >= 0 ? e.Mode == 1 : h.Entry(kind, i).Window;
        }
        public string EffPage(int p) { return pageNames[p] != null ? Titles.Clean(pageNames[p]) : h.F.PageName[p]; }
        public bool IsStaged(int kind, int i) { return Staged(kind, i, false) != null; }
        public bool Dirty
        {
            get {
                if (staged.Count > 0 || stagedCtl.Count > 0 || stagedGlob != null || stagedKb != null || ppDirty || stagedMd != null)
                    return true;
                foreach (string s in pageNames) if (s != null) return true;
                return false;
            }
        }
        public Image Thumb(int kind, int i)
        {
            string p = h.ThumbPath(kind, i);
            DateTime t;
            try {
                if (!File.Exists(p)) return null;
                t = File.GetLastWriteTimeUtc(p);
            } catch (Exception) {
                return null;
            }
            Image img;
            DateTime old;
            if (thumbs.TryGetValue(p, out img) && thumbTime.TryGetValue(p, out old) && old == t)
                return img;
            try {
                using (MemoryStream ms = new MemoryStream(File.ReadAllBytes(p)))
                    img = new Bitmap(Image.FromStream(ms));
            } catch (Exception) {
                return null;
            }
            thumbs[p] = img;
            thumbTime[p] = t;
            return img;
        }

        static Label L(Control parent, string s, int x, int y, int w, Color c, float size, bool bold)
        {
            Label l = new Label();
            l.Text = s;
            l.ForeColor = c;
            l.BackColor = Color.Transparent;
            l.Font = new Font("Segoe UI", size, bold ? FontStyle.Bold : FontStyle.Regular);
            l.SetBounds(x, y, w, (int)(size * 2.1f) + 4);
            parent.Controls.Add(l);
            return l;
        }
        static Button B(Control parent, string s, int x, int y, int w, int hgt, EventHandler click)
        {
            Button b = new Button();
            b.Text = s;
            b.FlatStyle = FlatStyle.Flat;
            b.FlatAppearance.BorderColor = LINE;
            b.BackColor = KEY;
            b.ForeColor = TXT;
            b.Font = new Font("Segoe UI", 9f, FontStyle.Bold);
            b.SetBounds(x, y, w, hgt);
            b.Click += click;
            parent.Controls.Add(b);
            return b;
        }
        static TextBox T(Control parent, int x, int y, int w)
        {
            TextBox t = new TextBox();
            t.BackColor = KEY;
            t.ForeColor = TXT;
            t.BorderStyle = BorderStyle.FixedSingle;
            t.Font = new Font("Segoe UI", 10f);
            t.SetBounds(x, y, w, 24);
            parent.Controls.Add(t);
            return t;
        }
        static TextBox TitleBox(Control parent, int x, int y, int w)
        {
            TextBox t = T(parent, x, y, w);
            t.MaxLength = Titles.MAX;
            t.CharacterCasing = CharacterCasing.Upper;
            t.KeyPress += delegate(object s, KeyPressEventArgs e) {
                char c = char.ToUpperInvariant(e.KeyChar);
                if (!char.IsControl(c) && Titles.ALLOWED.IndexOf(c) < 0)
                    e.Handled = true;
            };
            return t;
        }
        static ComboBox C(Control parent, int x, int y, int w)
        {
            ComboBox c = new ComboBox();
            c.DropDownStyle = ComboBoxStyle.DropDownList;
            c.FlatStyle = FlatStyle.Flat;
            c.BackColor = KEY;
            c.ForeColor = TXT;
            c.Font = new Font("Segoe UI", 10f);
            c.DrawMode = DrawMode.OwnerDrawFixed;              // (dark on every Windows theme; Tag Color[]: a swatch)
            c.ItemHeight = 18;
            c.DrawItem += DarkItem;
            c.SetBounds(x, y, w, 24);
            parent.Controls.Add(c);
            return c;
        }
        public static void DarkItemShot(ComboBox c, DrawItemEventArgs e) { DarkItem(c, e); }
        static void DarkItem(object sender, DrawItemEventArgs e)
        {
            ComboBox c = (ComboBox)sender;
            bool edit = (e.State & DrawItemState.ComboBoxEdit) != 0, hot = (e.State & DrawItemState.Selected) != 0 && !edit;
            using (SolidBrush b = new SolidBrush(hot ? Color.FromArgb(150, 20, 26) : KEY)) e.Graphics.FillRectangle(b, e.Bounds);
            if (e.Index < 0) return;
            int x = e.Bounds.X + 4;
            string[] icons = c.Tag as string[];
            if (icons != null && e.Index < icons.Length) {           // (an action dropdown: its monochrome icon)
                DeckIcons.Draw(e.Graphics, icons[e.Index], new RectangleF(x, e.Bounds.Y + 1, e.Bounds.Height - 2, e.Bounds.Height - 2),
                               c.Enabled ? Color.White : DIM, 1.4f);
                x += e.Bounds.Height + 4;
            }
            Color[] sw = c.Tag as Color[];
            if (sw != null && e.Index > 0 && e.Index - 1 < sw.Length) {
                using (SolidBrush b = new SolidBrush(sw[e.Index - 1])) e.Graphics.FillRectangle(b, x, e.Bounds.Y + 3, 14, e.Bounds.Height - 6);
                x += 20;
            }
            TextRenderer.DrawText(e.Graphics, c.Items[e.Index].ToString(), c.Font, new Rectangle(x, e.Bounds.Y, e.Bounds.Right - x, e.Bounds.Height),
                                  c.Enabled ? TXT : DIM, TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
        }
        static NumericUpDown N(Control parent, int x, int y, int w)
        {
            NumericUpDown n = new NumericUpDown();
            n.Minimum = -32768;
            n.Maximum = 32767;
            n.BackColor = KEY;
            n.ForeColor = TXT;
            n.BorderStyle = BorderStyle.FixedSingle;
            n.Font = new Font("Segoe UI", 10f);
            n.SetBounds(x, y, w, 24);
            parent.Controls.Add(n);
            return n;
        }

        public EditorForm(Helper helper)
        {
            h = helper;
            Text = APP;
            BackColor = BG;
            ForeColor = TXT;
            Font = new Font("Segoe UI", 9f);
            ClientSize = new Size(1240, 760);
            MinimumSize = new Size(1100, 700);
            StartPosition = FormStartPosition.CenterScreen;
            KeyPreview = true;
            try { Icon = Art.AppIcon(); } catch (Exception) { }
            HandleCreated += delegate { Shortcut.SetWindow(Handle); };

            tabFx = B(this, "FX PAGES", 16, 12, 130, 32, delegate { SetTab(TAB_FX); });
            tabPads = B(this, "MOUSE PADS", 152, 12, 130, 32, delegate { SetTab(TAB_PADS); });
            tabMidi = B(this, "KNOBS + FADERS", 288, 12, 140, 32, delegate { SetTab(TAB_MIDI); });
            tabGlob = B(this, "GLOBAL", 434, 12, 100, 32, delegate { SetTab(TAB_GLOBAL); });
            tabKeys = B(this, "KEYBED", 540, 12, 100, 32, delegate { SetTab(TAB_KEYS); });
            status = L(this, "", 652, 18, 300, DIM, 9f, false);
            info = L(this, "", 860, 18, 360, DIM, 9f, true);
            info.TextAlign = ContentAlignment.TopRight;
            info.Anchor = AnchorStyles.Top | AnchorStyles.Right;

            deck = new Deck(this);
            deck.SetBounds(16, 56, 780, 640);
            deck.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Bottom;
            Controls.Add(deck);

            insp = new Panel();
            insp.BackColor = PANEL;
            insp.SetBounds(808, 56, 416, 400);
            insp.Anchor = AnchorStyles.Top | AnchorStyles.Right;
            Controls.Add(insp);
            BuildInspector();
            inspM = new Panel();
            inspM.BackColor = PANEL;
            inspM.SetBounds(808, 56, 416, 400);
            inspM.Anchor = AnchorStyles.Top | AnchorStyles.Right;
            Controls.Add(inspM);
            BuildMidiInspector();
            gp = new Panel();
            gp.BackColor = PANEL;
            gp.SetBounds(16, 56, 780, 690);
            gp.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Bottom;
            Controls.Add(gp);
            BuildGlobal();
            BuildKeybed();
            BuildPatch();                                          // (stage 2p: PatchEditor.cs)
            BuildGlobalSections();                                 // (SMK CTRL Deck: DeckTabs.cs)
            BuildPorts();
            LayoutTabs();                                          // (Arbi's order, DeckTabs.cs)
            info.Left = 1000;
            info.Width = 224;

            Label ll = L(this, "ACTIONS  (drag onto a key)", 808, 462, 416, DIM, 9f, true);
            ll.Anchor = AnchorStyles.Top | AnchorStyles.Right;
            lib = new TreeView();
            lib.BackColor = PANEL;
            lib.ForeColor = TXT;
            lib.BorderStyle = BorderStyle.None;
            lib.Font = new Font("Segoe UI", 9.5f);
            lib.ShowLines = false;
            lib.FullRowSelect = true;
            lib.ItemHeight = 22;
            lib.SetBounds(808, 484, 416, 212);
            lib.Anchor = AnchorStyles.Top | AnchorStyles.Right | AnchorStyles.Bottom;
            FillLib(TAB_FX);
            lib.ItemDrag += delegate(object s, ItemDragEventArgs e) {
                TreeNode n = e.Item as TreeNode;
                if (n != null && n.Tag is LibAction)
                    lib.DoDragDrop(n.Tag, DragDropEffects.Copy);
            };
            lib.AfterSelect += delegate(object s, TreeViewEventArgs e) {
                LibAction a = e.Node.Tag as LibAction;
                if (a != null)
                    status.Text = a.Why ?? "Drag it onto " + a.Where() + ".";
            };
            Controls.Add(lib);
            ThinScroll.Attach(lib);                                // (the Stream Deck's thin bar: ThinScroll.cs)


            screenToggle = B(this, "SMK SCREEN", 16, 708, 120, 34, delegate { ToggleScreenForm(); });
            screenToggle.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            dirty = L(this, "", 150, 712, 300, SEL, 10f, true);
            dirty.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            hint = L(this, "", 320, 714, 500, DIM, 9f, false);
            hint.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;

            auto = new CheckBox();
            auto.Text = "Auto-send";
            auto.ForeColor = TXT;
            auto.SetBounds(830, 712, 100, 28);
            auto.Anchor = AnchorStyles.Bottom | AnchorStyles.Right;
            auto.Checked = h.P.AutoSend;
            auto.CheckedChanged += delegate { h.P.AutoSend = auto.Checked; h.SaveSettings(); if (auto.Checked) SaveSend(); };
            Controls.Add(auto);
            revert = B(this, "Revert", 936, 708, 80, 34, delegate {
                staged.Clear();
                pageNames = new string[16];
                stagedCtl.Clear();
                stagedGlob = null;
                stagedKb = null;
                PatchRevert();
                Refill();
            });
            revert.Anchor = AnchorStyles.Bottom | AnchorStyles.Right;
            save = B(this, "Save and send to SMK", 1024, 708, 200, 34, delegate { SaveSend(); });
            save.Anchor = AnchorStyles.Bottom | AnchorStyles.Right;
            save.BackColor = Color.FromArgb(150, 20, 26);
            BuildProfiles();                                       // (SMK CTRL Deck: Profiles.cs)

            hook.Armed = delegate {
                return Visible && WindowState != FormWindowState.Minimized &&
                       ((SelIndex >= 0 && (SelKind == Proto.TK_FX || SelKind == Proto.TK_PAD)) ||
                        (picking && Tab == TAB_PATCH));             // (a PATCH point being picked: PatchEditor.cs)
            };
            hook.OverSelf = delegate(int x, int y) {
                foreach (Form f in Application.OpenForms)
                    if (f.Visible && f != tip && f.Bounds.Contains(x, y))
                        return true;
                return false;
            };
            hook.Capture = delegate(int x, int y) { BeginInvoke((MethodInvoker)delegate { Captured(x, y); }); };

            tip = new TipForm();
            tipText = new Label();
            tipText.AutoSize = true;
            tipText.ForeColor = Color.Black;
            tipText.Font = new Font("Segoe UI", 9f, FontStyle.Bold);
            tipText.Location = new Point(6, 4);
            tip.Controls.Add(tipText);

            tick.Interval = 60;
            tick.Tick += delegate { Tick(); };

            h.SmkSelected = delegate(int kind, int i) {
                try {
                    BeginInvoke((MethodInvoker)delegate { FromSmk(kind, i); });
                } catch (Exception) {
                }
            };
            h.KeysChanged = delegate {
                try {
                    if (IsHandleCreated) BeginInvoke((MethodInvoker)delegate { if (Tab == TAB_KEYS) { kbox.Invalidate(); cbox.Invalidate(); } });
                } catch (Exception) {
                }
            };
            h.ValsChanged = delegate {
                try {
                    if (IsHandleCreated) BeginInvoke((MethodInvoker)delegate { if (Tab == TAB_MIDI) deck.Invalidate(); });
                } catch (Exception) {
                }
            };
            h.MidiChanged = delegate {
                try {
                    if (IsHandleCreated) BeginInvoke((MethodInvoker)delegate { if (Tab >= TAB_MIDI) Refill(); else deck.Invalidate(); });
                } catch (Exception) {
                }
            };
            Shown += delegate {
                if (NoHook) return;
                hook.Install();
                tick.Start();
                h.Select(Proto.SEL_NONE, 0);
                h.AskMidi();
            };
            FormClosed += delegate {
                tick.Stop();
                hook.Dispose();
                tip.Close();
                h.SmkSelected = null;
                h.MidiChanged = null;
                h.KeysChanged = null;
                h.ValsChanged = null;
                h.Select(Proto.SEL_CLOSED, 0);
            };
            KeyDown += delegate(object s, KeyEventArgs e) {
                if (ActiveControl is TextBox || ActiveControl is NumericUpDown)
                    return;
                if (e.KeyCode == Keys.Escape) { SelectKey(-1, -1, true); e.Handled = true; }
                else if (e.KeyCode == Keys.Delete && SelIndex >= 0 && (SelKind == Proto.TK_FX || SelKind == Proto.TK_PAD)) {
                    h.ClearSpot(SelKind, SelIndex);
                    status.Text = "Spot cleared (the title stays).";
                    Refill();
                    e.Handled = true;
                }
            };
            SetTab(TAB_PATCH);                                     // (the first tab)
            ClientSize = new Size(1288, 760);                      // (faders) wider: the PATCH faders beside the grid (built at 1240:
            MinimumSize = new Size(Width, 700);                    //  what is anchored right moves with it; the Stream Deck way: 1288)

        }
        void BuildInspector()
        {
            head = L(insp, "Select a key", 14, 10, 390, TXT, 13f, true);
            L(insp, "TITLE  (up to 15: A-Z 0-9 space - + / . #)", 14, 46, 390, DIM, 8.5f, false);
            title = TitleBox(insp, 14, 66, 250);
            title.TextChanged += delegate {
                if (loading || SelIndex < 0) return;
                if (SelKind == Proto.TK_PAGE) pageNames[SelIndex] = title.Text;
                else Staged(SelKind, SelIndex, true).Title = title.Text;
                Changed();
            };
            L(insp, "PAGE NAME", 276, 46, 130, DIM, 8.5f, false);
            pageName = TitleBox(insp, 276, 66, 126);
            pageName.TextChanged += delegate { if (!loading) { pageNames[Page] = pageName.Text; Changed(); } };
            L(insp, "BEHAVIOUR / ACTION", 14, 98, 190, DIM, 8.5f, false);
            beh = C(insp, 14, 118, 190);
            beh.SelectedIndexChanged += delegate {
                if (loading || SelIndex < 0 || SelKind == Proto.TK_PAGE) return;
                Staged(SelKind, SelIndex, true).Beh = beh.SelectedIndex;
                Changed();
            };
            L(insp, "MODE", 214, 98, 190, DIM, 8.5f, false);
            mode = C(insp, 214, 118, 188);
            mode.Items.AddRange(new object[] { "ABSOLUTE (screen)", "WINDOW (relative)" });
            mode.SelectedIndexChanged += delegate {
                if (loading || SelIndex < 0 || SelKind == Proto.TK_PAGE) return;
                Staged(SelKind, SelIndex, true).Mode = mode.SelectedIndex;
                Changed();
            };
            lx = L(insp, "X", 14, 152, 90, DIM, 8.5f, false);
            nx = N(insp, 14, 172, 90);
            ly = L(insp, "Y", 112, 152, 90, DIM, 8.5f, false);
            ny = N(insp, 112, 172, 90);
            nx.ValueChanged += delegate { Coord(true, (int)nx.Value); };
            ny.ValueChanged += delegate { Coord(false, (int)ny.Value); };
            // the nudge pad: 1 px (Shift: 10), the pointer shown there
            B(insp, "▲", 254, 150, 34, 26, delegate { Nudge(0, -1); });
            B(insp, "◀", 218, 176, 34, 26, delegate { Nudge(-1, 0); });
            test = B(insp, "TEST", 254, 176, 34, 26, delegate { Test(); });
            test.Font = new Font("Segoe UI", 6.5f, FontStyle.Bold);
            B(insp, "▶", 290, 176, 34, 26, delegate { Nudge(1, 0); });
            B(insp, "▼", 254, 202, 34, 26, delegate { Nudge(0, 1); });
            clear = B(insp, "Clear spot", 332, 150, 70, 52, delegate {
                if (SelIndex < 0 || SelKind == Proto.TK_PAGE) return;
                h.ClearSpot(SelKind, SelIndex);
                status.Text = "Spot cleared (the title stays).";
                Refill();
            });
            lwin = L(insp, "WINDOW  (program / title / class)", 14, 234, 390, DIM, 8.5f, false);
            exe = T(insp, 14, 254, 120);
            wtitle = T(insp, 140, 254, 160);
            wclass = T(insp, 306, 254, 96);
            EventHandler win = delegate {
                if (loading || SelIndex < 0 || SelKind == Proto.TK_PAGE) return;
                string a = exe.Text.Trim(), b = wtitle.Text, c = wclass.Text.Trim();
                h.EditSpot(SelKind, SelIndex, delegate(PadEntry e) { e.Exe = a; e.Title = b; e.Class = c; });
                Refill();
            };
            exe.Leave += win; wtitle.Leave += win; wclass.Leave += win;
            pickWin = B(insp, "Pick window (Ctrl+click it)", 14, 284, 200, 28, delegate {
                pickingWindow = !pickingWindow;
                Refill();
            });
            found = L(insp, "", 220, 290, 186, DIM, 8.5f, false);
            info2 = L(insp, "", 14, 322, 390, DIM, 8.5f, false);
            info2.Height = 70;
        }
        Label info2;

        static NumericUpDown N127(Control parent, int x, int y, int w)
        {
            NumericUpDown n = N(parent, x, y, w);
            n.Minimum = 0;
            n.Maximum = 127;
            return n;
        }
        void BuildMidiInspector()
        {
            mhead = L(inspM, "Select a knob or fader", 14, 10, 390, TXT, 13f, true);
            L(inspM, "TITLE  (up to 8: A-Z 0-9 space; blank: \"CC20\")", 14, 46, 390, DIM, 8.5f, false);
            mtitle = T(inspM, 14, 66, 190);
            mtitle.MaxLength = 8;
            mtitle.CharacterCasing = CharacterCasing.Upper;
            mtitle.KeyPress += delegate(object s, KeyPressEventArgs e) {
                char c = char.ToUpperInvariant(e.KeyChar);
                if (!char.IsControl(c) && !((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' '))
                    e.Handled = true;
            };
            lmmode = L(inspM, "MODE", 14, 98, 190, DIM, 8.5f, false);
            mmode = C(inspM, 14, 118, 190);
            mmode.Items.AddRange(MidiCtl.MODES);
            lmcc = L(inspM, "CC", 214, 98, 90, DIM, 8.5f, false);
            mcc = N127(inspM, 214, 118, 90);
            L(inspM, "CHANNEL", 312, 98, 90, DIM, 8.5f, false);
            mch = N(inspM, 312, 118, 90);
            mch.Minimum = 1;
            mch.Maximum = 16;
            lmfmt = L(inspM, "RELATIVE FORMAT", 14, 152, 190, DIM, 8.5f, false);
            mfmt = C(inspM, 14, 172, 190);
            mfmt.Items.AddRange(MidiCtl.FMTS);
            lmstep = L(inspM, "STEP", 214, 152, 190, DIM, 8.5f, false);
            mstep = C(inspM, 214, 172, 188);
            mstep.Items.AddRange(new object[] { "DYNAMIC (accelerated)", "FIXED (1 per detent)" });
            lcw = L(inspM, "CW (right): CC / VALUE", 14, 206, 190, DIM, 8.5f, false);
            mcwcc = N127(inspM, 14, 226, 90);
            mcwval = N127(inspM, 112, 226, 90);
            lccw = L(inspM, "CCW (left): CC / VALUE", 214, 206, 190, DIM, 8.5f, false);
            mccwcc = N127(inspM, 214, 226, 90);
            mccwval = N127(inspM, 312, 226, 90);
            lmshow = L(inspM, "SHOW ON THE SMK  (its knob card)", 14, 262, 390, DIM, 8.5f, false);
            mshow = C(inspM, 14, 282, 288);
            mshow.Items.AddRange(new object[] { "FULL CARD", "TITLE ONLY", "ONE KNOB (no CW / CCW lines)" });
            mshow.SelectedIndexChanged += delegate { MidiFromUi(); };
            mnote = L(inspM, "", 14, 316, 390, DIM, 8.5f, false);
            mnote.Height = 80;
            EventHandler ch = delegate { MidiFromUi(); };
            mtitle.TextChanged += ch;
            mmode.SelectedIndexChanged += ch;
            mfmt.SelectedIndexChanged += ch;
            mstep.SelectedIndexChanged += ch;
            foreach (NumericUpDown n in new NumericUpDown[] { mcc, mcwcc, mcwval, mccwcc, mccwval, mch })
                n.ValueChanged += ch;
        }
        // the inspector's fields: the selected control's staged record
        void MidiFromUi()
        {
            if (loading || !MidiSel()) return;
            int g = G(SelKind, SelIndex);
            if (!h.M.Known[g]) return;
            byte[] c = (byte[])EffCtl(g).Clone();
            c[0] = (byte)mcc.Value;
            c[3] = (byte)((int)(mch.Value - 1) << 4);
            if (SelKind == Proto.TK_KNOB) {
                c[1] = (byte)Math.Max(0, mmode.SelectedIndex);
                c[2] = (byte)Math.Max(0, mfmt.SelectedIndex);
                c[3] |= (byte)Math.Max(0, mstep.SelectedIndex);
                int sh = Math.Max(0, mshow.SelectedIndex);
                if (sh == MidiCtl.SHOW_KNOB && c[1] != MidiCtl.CW) sh = MidiCtl.SHOW_FULL;   // (one knob: a CW / CCW knob's)
                c[3] |= (byte)((h.M.KnobShow ? sh : MidiCtl.Show(EffCtl(g))) << 1);
                c[4] = (byte)mcwcc.Value;
                c[5] = (byte)mcwval.Value;
                c[6] = (byte)mccwcc.Value;
                c[7] = (byte)mccwval.Value;
            }
            MidiCtl.SetTitle(c, mtitle.Text);
            if (MidiCtl.Same(c, h.M.C[g])) stagedCtl.Remove(g);
            else stagedCtl[g] = c;
            Changed();
        }
        void RefillMidi()
        {
            bool sel = MidiSel(), knob = SelKind == Proto.TK_KNOB;
            int g = sel ? G(SelKind, SelIndex) : -1;
            bool known = sel && h.M.Known[g];
            byte[] c = sel ? EffCtl(g) : new byte[16];
            mhead.Text = sel ? (knob ? "KNOB " : "FADER ") + MidiCtl.Name(g) + (MidiCtl.Title(c).Length > 0 ? "   " + MidiCtl.Title(c) : "")
                             : "Select a knob or fader";
            mhead.ForeColor = sel ? Deck.MidiColor(SelKind, SelIndex) : TXT;
            int mode = c[1] % 3;
            mtitle.Enabled = mcc.Enabled = mch.Enabled = known;
            mch.Value = MidiCtl.Ch(c) + 1;
            string t = known ? MidiCtl.Title(c) : "";
            if (mtitle.Text != t) mtitle.Text = t;
            mcc.Value = c[0] & 127;
            foreach (Control x in new Control[] { lmmode, mmode, lmfmt, mfmt, lmstep, mstep, lcw, mcwcc, mcwval, lccw, mccwcc, mccwval, lmshow, mshow })
                x.Visible = !sel || knob;
            mshow.Enabled = known && knob && h.M.KnobShow;
            mshow.SelectedIndex = known && knob ? Math.Min(2, MidiCtl.Show(c)) : -1;
            lmshow.Text = "SHOW ON THE SMK  (its knob card)" + (known && knob && !h.M.KnobShow ? ": flash stage 2r" : "");
            mmode.Enabled = known && knob;
            mmode.SelectedIndex = known && knob ? mode : -1;
            lmcc.Text = knob && mode == MidiCtl.CW ? "CC (ABS / REL)" : "CC";
            mcc.Enabled = known && !(knob && mode == MidiCtl.CW);
            mfmt.Enabled = known && knob && mode == MidiCtl.REL;
            mfmt.SelectedIndex = known && knob ? c[2] % 3 : -1;
            mstep.Enabled = known && knob && mode != MidiCtl.CW;
            mstep.SelectedIndex = known && knob ? MidiCtl.Step(c) : -1;
            mcwcc.Enabled = mcwval.Enabled = mccwcc.Enabled = mccwval.Enabled = known && knob && mode == MidiCtl.CW;
            mcwcc.Value = c[4] & 127; mcwval.Value = c[5] & 127; mccwcc.Value = c[6] & 127; mccwval.Value = c[7] & 127;
            if (!sel) {
                mnote.Text = "Click a knob (K1-K8) or a fader (F1-F4): the SMK shows its bank and frames it. Turn a knob or move a fader " +
                             "on the SMK: it is selected here.\nDrag a MIDI action from the library onto a knob; drag a knob onto another " +
                             "to move it (Ctrl: copy).";
            } else if (!known) {
                mnote.Text = !h.Online ? "Connect the SMK: the knobs and faders are kept on it; the editor reads them." :
                             h.MidiSeen ? "Not read yet." : "The SMK has not sent its knobs: flash the ARBI MIDI stage 2j firmware.";
            } else {
                mnote.Text = "Sends: " + MidiCtl.Does(c, knob) + (knob && mode != MidiCtl.CW ? (MidiCtl.Step(c) != 0 ? ", 1 per detent" : ", accelerated") : "") +
                             (knob && mode == MidiCtl.ABS ? "\nThe value 0..127 is kept on the SMK." : "") +
                             (knob && mode == MidiCtl.REL ? "\nEach detent sends a step (" + MidiCtl.FMTS[c[2] % 3] + ")." : "") +
                             (CtlStaged(g) ? "\n● changed: Save and send to SMK (it saves it)." : "") +
                             "\nThe SMK refuses a title wider than its card (about 6 wide letters).";
            }
        }
        void BuildGlobal()
        {
            L(gp, "GLOBAL   (the SMK's GLOBAL page: GLOBE tapped)", 16, 12, 700, TXT, 14f, true);
            L(gp, "MIDI CTRL KNOBS: A BANK'S 8 KNOBS AT ONCE", 16, 58, 700, DIM, 9f, true);
            L(gp, "MODE", 100, 82, 180, DIM, 8.5f, false);
            L(gp, "RELATIVE FORMAT", 290, 82, 160, DIM, 8.5f, false);
            L(gp, "STEP", 460, 82, 160, DIM, 8.5f, false);
            for (int b = 0; b < 4; b++) {
                int bb = b;
                L(gp, "BANK " + (char)('A' + b), 16, 106 + b * 36, 80, TXT, 10f, true);
                bmode[b] = C(gp, 100, 104 + b * 36, 180);
                bmode[b].Items.AddRange(new object[] { "ABSOLUTE", "RELATIVE", "CW / CCW", "MIXED" });
                bfmt[b] = C(gp, 290, 104 + b * 36, 160);
                bfmt[b].Items.AddRange(new object[] { "SIGNED BIT", "BIN OFFSET", "2'S COMP", "MIXED" });
                bstep[b] = C(gp, 460, 104 + b * 36, 160);
                bstep[b].Items.AddRange(new object[] { "DYNAMIC", "FIXED", "MIXED" });
                bmode[b].SelectedIndexChanged += delegate { BankSet(bb, 1, bmode[bb].SelectedIndex, 3); };
                bfmt[b].SelectedIndexChanged += delegate { BankSet(bb, 2, bfmt[bb].SelectedIndex, 3); };
                bstep[b].SelectedIndexChanged += delegate { BankSet(bb, 3, bstep[bb].SelectedIndex, 2); };
            }
            L(gp, "MOUSE MODE", 16, 262, 700, DIM, 9f, true);
            L(gp, "POINTER SPEED", 16, 292, 170, TXT, 9.5f, false);
            gcurve = C(gp, 200, 290, 160);
            gcurve.Items.AddRange(new object[] { "FINE", "NORMAL", "FAST" });
            L(gp, "BUTTON RELEASE (ms)", 16, 328, 170, TXT, 9.5f, false);
            grel = N(gp, 200, 326, 100);
            grel.Minimum = 100;
            grel.Maximum = 500;
            grel.Increment = 10;
            L(gp, "SCROLL SPEED", 16, 364, 170, TXT, 9.5f, false);
            gscroll = C(gp, 200, 362, 160);
            gscroll.Items.AddRange(new object[] { "SLOW", "NORMAL", "FAST" });
            ginvy = new CheckBox();
            ginvy.Text = "INVERT Y (pointer)";
            ginvy.ForeColor = TXT;
            ginvy.SetBounds(400, 290, 220, 26);
            gp.Controls.Add(ginvy);
            L(gp, "DAW FEEDBACK", 400, 328, 150, TXT, 9.5f, false);
            gfb = C(gp, 560, 326, 160);
            gfb.Items.AddRange(new object[] { "ON", "PALETTE", "OFF" });
            L(gp, "MIDI CTRL: what the DAW sends back lights the pads (off / dim / bright, or a colour by value) and sets the knobs / faders.", 400, 358, 360, DIM, 8.5f, false).Height = 36;
            L(gp, "NEW PAD SAVE MODE", 16, 400, 170, TXT, 9.5f, false);
            gpmode = C(gp, 200, 398, 160);
            gpmode.Items.AddRange(new object[] { "ABSOLUTE", "WINDOW" });
            L(gp, "NEW FX SAVE MODE", 16, 436, 170, TXT, 9.5f, false);
            gfmode = C(gp, 200, 434, 160);
            gfmode.Items.AddRange(new object[] { "ABSOLUTE", "WINDOW" });
            ldped = L(gp, "DAW PEDAL", 400, 400, 156, TXT, 9.5f, false);   // (stage 2s) the sustain pedal
            gdped = C(gp, 560, 398, 160);
            gdped.Items.AddRange(MidiCtl.DPED);
            L(gp, "DAW PEDAL MODE", 400, 436, 156, TXT, 9.5f, false);
            gdpmode = C(gp, 560, 434, 160);
            gdpmode.Items.AddRange(MidiCtl.DPMODE);
            gdped.SelectedIndexChanged += delegate { GlobFromUi(); };
            gdpmode.SelectedIndexChanged += delegate { GlobFromUi(); };
            L(gp, "MIDI CTRL PORTS AND CHANNELS   (ARBI MACKIE stays DAW MODE's)", 16, 466, 740, DIM, 9f, true);
            for (int i = 0; i < MidiCtl.SRC; i++) {
                L(gp, MidiCtl.SOURCES[i], 16 + i * 108, 488, 104, TXT, 8.5f, false);
                gport[i] = C(gp, 16 + i * 108, 506, 100);
                gport[i].Items.AddRange(MidiCtl.PORTS);
                gport[i].SelectedIndexChanged += delegate { GlobFromUi(); };
            }
            L(gp, "CH: KEYBED tab", 16, 540, 104, DIM, 8.5f, false);
            for (int i = 0; i < 4; i++) {
                int x = 16 + (i < 3 ? i + 1 : 6) * 108;
                gsch[i] = N(gp, x, 538, 100);
                gsch[i].Minimum = 1;
                gsch[i].Maximum = 16;
                gsch[i].ValueChanged += delegate { GlobFromUi(); };
            }
            L(gp, "CH: each knob", 16 + 4 * 108, 540, 100, DIM, 8.5f, false);
            L(gp, "CH: each fader", 16 + 5 * 108, 540, 100, DIM, 8.5f, false);
            gpnote = L(gp, "", 16, 568, 740, DIM, 8.5f, false);
            gpnote.Height = 18;
            gnote = L(gp, "", 16, 592, 740, DIM, 9f, false);
            gnote.Height = 80;
            EventHandler gch = delegate { GlobFromUi(); };
            gcurve.SelectedIndexChanged += gch;
            gscroll.SelectedIndexChanged += gch;
            gpmode.SelectedIndexChanged += gch;
            gfmode.SelectedIndexChanged += gch;
            gfb.SelectedIndexChanged += gch;
            grel.ValueChanged += gch;
            ginvy.CheckedChanged += gch;
        }
        // a bank shortcut: field f (1 mode, 2 format, 3 step) of the bank's 8 knobs; v = mixed: nothing
        void BankSet(int b, int f, int v, int mixed)
        {
            if (loading || v < 0 || v >= mixed) return;
            for (int k = 0; k < 8; k++) {
                int g = b * 8 + k;
                if (!h.M.Known[g]) continue;
                byte[] c = (byte[])EffCtl(g).Clone();
                c[f] = (byte)(f == 3 ? (c[3] & 0xF6) | v : v);   // (the step: the channel and SHOW kept)
                if (f == 1 && v == MidiCtl.CW && c[4] == 0 && c[6] == 0) { c[4] = c[6] = c[0]; c[5] = 127; c[7] = 0; }
                if (MidiCtl.Same(c, h.M.C[g])) stagedCtl.Remove(g);
                else stagedCtl[g] = c;
            }
            Changed();
        }
        void GlobFromUi()
        {
            if (loading || !h.M.GKnown) return;
            byte[] g = { (byte)Math.Max(0, gcurve.SelectedIndex), (byte)(grel.Value / 10), (byte)Math.Max(0, gscroll.SelectedIndex),
                         (byte)(ginvy.Checked ? 1 : 0), (byte)(gpmode.SelectedIndex == 1 ? 0x80 : 0), (byte)(gfmode.SelectedIndex == 1 ? 0x80 : 0),
                         (byte)Math.Max(0, gfb.SelectedIndex), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
            if (h.M.HasPorts) {                                  // (stage 2q; an older SMK: [7] 0, nothing sent)
                g[7] = h.M.G[7];                                 // (its level: 1 ports, 2 SHOW, 3 the DAW pedal)
                if (h.M.DawPedal) {
                    g[19] = (byte)Math.Max(0, gdped.SelectedIndex);
                    g[20] = (byte)Math.Max(0, gdpmode.SelectedIndex);
                }
                for (int i = 0; i < MidiCtl.SRC; i++) g[8 + i] = (byte)Math.Max(0, gport[i].SelectedIndex);
                for (int i = 0; i < 4; i++) g[15 + i] = (byte)(gsch[i].Value - 1);
            }
            stagedGlob = MidiCtl.Same(g, h.M.G) ? null : g;
            Changed();
        }
        void RefillGlob()
        {
            for (int b = 0; b < 4; b++) {
                int[] f = { 1, 2, 3 };
                ComboBox[] cb = { bmode[b], bfmt[b], bstep[b] };
                bool any = false;
                for (int q = 0; q < 3; q++) {
                    int v = -1;
                    bool mixed = false;
                    for (int k = 0; k < 8; k++) {
                        int g = b * 8 + k;
                        if (!h.M.Known[g]) continue;
                        any = true;
                        int x = EffCtl(g)[f[q]] & (f[q] == 3 ? 1 : 0xFF);
                        if (v < 0) v = x;
                        else if (v != x) mixed = true;
                    }
                    cb[q].Enabled = any;
                    cb[q].SelectedIndex = v < 0 ? -1 : mixed ? cb[q].Items.Count - 1 : Math.Min(v, cb[q].Items.Count - 2);
                }
            }
            bool gk = h.M.GKnown;
            byte[] gl = EffGlob();
            foreach (Control x in new Control[] { gcurve, grel, gscroll, ginvy, gpmode, gfmode, gfb })
                x.Enabled = gk;
            gcurve.SelectedIndex = gk ? gl[0] % 3 : -1;
            grel.Value = Math.Max(100, Math.Min(500, gl[1] * 10));
            gscroll.SelectedIndex = gk ? gl[2] % 3 : -1;
            ginvy.Checked = gl[3] != 0;
            gpmode.SelectedIndex = gk ? (gl[4] != 0 ? 1 : 0) : -1;
            gfmode.SelectedIndex = gk ? (gl[5] != 0 ? 1 : 0) : -1;
            gfb.SelectedIndex = gk ? (gl.Length > 6 ? gl[6] % 3 : 0) : -1;
            bool hp = gk && gl.Length >= MidiCtl.GN && gl[7] >= 1, dp = gk && gl.Length >= MidiCtl.GN && gl[7] >= 3;
            gdped.Enabled = gdpmode.Enabled = dp;
            gdped.SelectedIndex = dp ? gl[19] % MidiCtl.DPED.Length : -1;
            gdpmode.SelectedIndex = dp ? gl[20] % 2 : -1;
            ldped.Text = "DAW PEDAL";
            for (int i = 0; i < MidiCtl.SRC; i++) {
                gport[i].Enabled = hp;
                gport[i].SelectedIndex = hp ? gl[8 + i] % 3 : -1;
            }
            for (int i = 0; i < 4; i++) {
                gsch[i].Enabled = hp;
                gsch[i].Value = hp ? (gl[15 + i] & 15) + 1 : (i == 3 ? 10 : 1);
            }
            gpnote.Text = !gk ? "" : hp ? "BOTH: sent on ARBI MIDI and on ARBI KEYS. The DAW's feedback is taken from either port."
                                       : "The SMK has not sent its ports: flash the ARBI MIDI stage 2q firmware.";
            gnote.Text = (gk ? "" : (h.Online && !h.MidiSeen ? "The SMK has not sent its settings: flash the ARBI MIDI stage 2j firmware.\n"
                                                             : "Connect the SMK: these settings are kept on it.\n")) +
                         "A bank's MODE / FORMAT / STEP sets all 8 of its knobs (MIXED: they differ; pick one to set them all). " +
                         "Single knobs: the KNOBS + FADERS tab.\n\nDAW PEDAL: what the sustain pedal does in DAW MODE (TAP: each press; " +
                         "MOMENTARY: held on, let go off; OFF: CC 64 as in the other modes)" + (gk && !dp ? ": flash the stage 2s firmware." : ".") +
                         "\n\nSaved on the SMK with Save and send to SMK" +
                         (stagedGlob != null ? "  (● changed)." : ".");
            RefillModes();                                     // (v13: MODES + ZONES, CALIBRATE: DeckModes.cs)
        }

        // ---- the KEYBED tab (stage 2k): scale, mode, channel, transpose; the 37 keys (click: its override); the curves ----
        Button tabKeys;
        Panel kpan, cpan;
        KeysBox kbox;
        CurveBox cbox;
        ComboBox kroot, kscale, kmode, kotype, kocv, cpreset, kchfrom;
        NumericUpDown kch, ktrans, konum, cfixed;
        Label klabel, kmodetip, kohead, koplays, knote, chead, cnote, xnote;
        ComboBox xchord, xtype, xfeel, xinv, xvoice, xarpon, xarp, xrate, xoct, xlatch, xrpton, xrrate;
        NumericUpDown xstrum, xgate, xbpm, xrgate;
        Button cKeys, cPads;
        KeyBed stagedKb;
        public int KSel = -1, CurveC;
        public KeyBed EffKb() { return stagedKb ?? h.K; }
        KeyBed StageKb()
        {
            if (stagedKb == null) stagedKb = h.K.Clone();
            return stagedKb;
        }
        void KbEdited()
        {
            if (stagedKb != null && stagedKb.SameS(h.K) && stagedKb.SameX(h.K) && stagedKb.SameOv(h.K, 0) && stagedKb.SameOv(h.K, 1))
                stagedKb = null;
            Changed();
        }
        void BuildKeybed()
        {
            kpan = new Panel();
            kpan.BackColor = PANEL;
            kpan.SetBounds(16, 56, 780, 640);
            kpan.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Bottom;
            Controls.Add(kpan);
            L(kpan, "KEYBED", 16, 12, 120, TXT, 14f, true);
            klabel = L(kpan, "", 140, 17, 600, SEL, 11f, true);
            L(kpan, "ROOT", 16, 54, 80, DIM, 8.5f, true);
            L(kpan, "SCALE", 104, 54, 170, DIM, 8.5f, true);
            L(kpan, "MODE", 290, 54, 110, DIM, 8.5f, true);
            L(kpan, "CHANNEL", 410, 54, 80, DIM, 8.5f, true);
            L(kpan, "TRANSPOSE", 498, 54, 90, DIM, 8.5f, true);
            kroot = C(kpan, 16, 74, 80);
            kroot.Items.AddRange(KeyBed.NOTES);
            kscale = C(kpan, 104, 74, 178);
            kscale.Items.AddRange(KeyBed.SCALES);
            kmode = C(kpan, 290, 74, 110);
            kmode.Items.AddRange(KeyBed.MODES);
            kch = N(kpan, 410, 74, 80);
            kch.Minimum = 1; kch.Maximum = 16;
            ktrans = N(kpan, 498, 74, 90);
            ktrans.Minimum = -24; ktrans.Maximum = 24;
            L(kpan, "CHANNEL FROM", 596, 54, 168, DIM, 8.5f, true);    // (v13) the SMK on the fly, or this app alone
            kchfrom = C(kpan, 596, 74, 168);
            kchfrom.Items.AddRange(KeyBed.CHMODES);
            kmodetip = L(kpan, "", 16, 106, 740, DIM, 9f, false);
            EventHandler set = delegate {
                if (loading) return;
                KeyBed k = StageKb();
                k.S[0] = (byte)Math.Max(0, kroot.SelectedIndex);
                k.S[1] = (byte)Math.Max(0, kscale.SelectedIndex);
                k.S[2] = (byte)Math.Max(0, kmode.SelectedIndex);
                k.S[3] = (byte)(kch.Value - 1);
                k.S[4] = (byte)(ktrans.Value + 24);
                k.ChMode = Math.Max(0, kchfrom.SelectedIndex);
                KbEdited();
            };
            kroot.SelectedIndexChanged += set;
            kscale.SelectedIndexChanged += set;
            kmode.SelectedIndexChanged += set;
            kch.ValueChanged += set;
            ktrans.ValueChanged += set;
            kchfrom.SelectedIndexChanged += set;

            kbox = new KeysBox(this);
            kbox.SetBounds(16, 136, 748, 190);
            kpan.Controls.Add(kbox);

            kohead = L(kpan, "", 16, 342, 740, TXT, 11f, true);
            L(kpan, "THIS KEY PLAYS", 16, 376, 200, DIM, 8.5f, true);
            L(kpan, "NOTE / CC", 290, 376, 100, DIM, 8.5f, true);
            L(kpan, "CC VALUE", 410, 376, 160, DIM, 8.5f, true);
            kotype = C(kpan, 16, 396, 260);
            kotype.Items.AddRange(KeyBed.KINDS);
            konum = N(kpan, 290, 396, 100);
            konum.Minimum = 0; konum.Maximum = 127;
            kocv = C(kpan, 410, 396, 220);
            kocv.Items.AddRange(new string[] { "THE VELOCITY (0 at release)", "127 (0 at release)" });
            koplays = L(kpan, "", 16, 432, 740, DIM, 9f, false);
            EventHandler oset = delegate {
                if (loading || KSel < 0) return;
                KeyBed k = StageKb();
                k.Ov[KSel][0] = (byte)Math.Max(0, kotype.SelectedIndex);
                k.Ov[KSel][1] = (byte)konum.Value;
                k.Ov[KSel][2] = (byte)(k.Ov[KSel][0] == KeyBed.KO_CC ? Math.Max(0, kocv.SelectedIndex) : 0);
                if (k.Ov[KSel][0] == KeyBed.KO_SCALE || k.Ov[KSel][0] == KeyBed.KO_OFF) k.Ov[KSel][1] = 0;
                KbEdited();
            };
            kotype.SelectedIndexChanged += delegate {
                if (!loading && KSel >= 0 && kotype.SelectedIndex == KeyBed.KO_NOTE && EffKb().Ov[KSel][0] != KeyBed.KO_NOTE) {
                    int kind;
                    int n = EffKb().Out(KSel, out kind);           // (NOTE: starting from what it plays now)
                    loading = true;
                    konum.Value = n < 0 ? KeyBed.BASE + KSel : n;
                    loading = false;
                }
                oset(null, null);
            };
            konum.ValueChanged += oset;
            kocv.SelectedIndexChanged += oset;
            knote = L(kpan, "", 16, 612, 748, DIM, 8.5f, false);   // (moved under the curve: it covered the NOTE REPEAT row)
            knote.Height = 28;

            cpan = new Panel();
            cpan.BackColor = PANEL;
            cpan.SetBounds(808, 56, 416, 400);
            cpan.Anchor = AnchorStyles.Top | AnchorStyles.Right;
            Controls.Add(cpan);
            chead = L(cpan, "VELOCITY CURVE", 16, 12, 210, SEL, 11f, true);
            cKeys = B(cpan, "KEYS", 230, 10, 80, 28, delegate { CurveC = 0; Refill(); });
            cPads = B(cpan, "PADS", 316, 10, 80, 28, delegate { CurveC = 1; Refill(); });
            L(cpan, "PRESET", 16, 46, 120, DIM, 8.5f, true);
            L(cpan, "FIXED VALUE", 200, 46, 120, DIM, 8.5f, true);
            cpreset = C(cpan, 16, 64, 170);
            cpreset.Items.AddRange(KeyBed.CURVES);
            cfixed = N(cpan, 200, 64, 90);
            cfixed.Minimum = 1; cfixed.Maximum = 127;
            EventHandler cset = delegate {
                if (loading) return;
                KeyBed k = StageKb();
                int o = 5 + 6 * CurveC, p = Math.Max(0, cpreset.SelectedIndex);
                if (p == KeyBed.VC_CUSTOM && k.S[o] != KeyBed.VC_CUSTOM) {   // (CUSTOM from the curve shown)
                    byte[] q = KeyBed.Points(k.S, CurveC);
                    Array.Copy(q, 0, k.S, o + 2, 4);
                }
                k.S[o] = (byte)p;
                k.S[o + 1] = (byte)cfixed.Value;
                KbEdited();
            };
            cpreset.SelectedIndexChanged += cset;
            cfixed.ValueChanged += cset;
            cbox = new CurveBox(this);
            cbox.SetBounds(16, 100, 384, 250);
            cpan.Controls.Add(cbox);
            cnote = L(cpan, "", 16, 356, 390, DIM, 8.5f, false);
            cpan.Height = 640;
            knote.Parent = cpan;
            knote.SetBounds(16, 420, 390, 120);
            cnote.Height = 40;

            // stage 2o: the SMK's play buttons (CHORD, ARP, NOTE REPEAT; SCALE is the scale above), sent with the keybed
            int[] ry = { 462, 516, 570 };
            string[][] xl = { new string[] { "CHORD", "TYPE", "FEEL", "INVERSION", "VOICING", "STRUM MS" },
                              new string[] { "ARP", "PATTERN", "RATE", "GATE %", "OCTAVES", "LATCH" },
                              new string[] { "NOTE REPEAT", "RATE", "GATE %", "BPM (no DAW clock)", "", "" } };
            for (int r = 0; r < 3; r++)
                for (int i = 0; i < 6; i++)
                    if (xl[r][i] != "") L(kpan, xl[r][i], 16 + 124 * i, ry[r], 150, i == 0 ? SEL : DIM, 8.5f, true);
            string[] onoff = { "OFF", "ON" };
            xchord = C(kpan, 16, ry[0] + 18, 110); xchord.Items.AddRange(onoff);
            xtype = C(kpan, 140, ry[0] + 18, 116); xtype.Items.AddRange(KeyBed.CTYPES); xtype.DropDownWidth = 200;
            xfeel = C(kpan, 264, ry[0] + 18, 116); xfeel.Items.AddRange(KeyBed.FEELS); xfeel.DropDownWidth = 180;
            xinv = C(kpan, 388, ry[0] + 18, 116); xinv.Items.AddRange(new string[] { "ROOT", "1ST", "2ND", "3RD" });
            xvoice = C(kpan, 512, ry[0] + 18, 116); xvoice.Items.AddRange(KeyBed.VOICINGS);
            xstrum = N(kpan, 636, ry[0] + 18, 116); xstrum.Minimum = 5; xstrum.Maximum = 100; xstrum.Increment = 5;
            xarpon = C(kpan, 16, ry[1] + 18, 110); xarpon.Items.AddRange(onoff);
            xarp = C(kpan, 140, ry[1] + 18, 116); xarp.Items.AddRange(KeyBed.ARPS);
            xrate = C(kpan, 264, ry[1] + 18, 116); xrate.Items.AddRange(KeyBed.RATES);
            xgate = N(kpan, 388, ry[1] + 18, 116); xgate.Minimum = 10; xgate.Maximum = 100; xgate.Increment = 5;
            xoct = C(kpan, 512, ry[1] + 18, 116); xoct.Items.AddRange(new string[] { "1", "2", "3", "4" });
            xlatch = C(kpan, 636, ry[1] + 18, 116); xlatch.Items.AddRange(onoff);
            xrpton = C(kpan, 16, ry[2] + 18, 110); xrpton.Items.AddRange(onoff);
            xrrate = C(kpan, 140, ry[2] + 18, 116); xrrate.Items.AddRange(KeyBed.RATES);
            xrgate = N(kpan, 264, ry[2] + 18, 116); xrgate.Minimum = 10; xrgate.Maximum = 100; xrgate.Increment = 5;
            xbpm = N(kpan, 388, ry[2] + 18, 116); xbpm.Minimum = 40; xbpm.Maximum = 240;
            xnote = L(kpan, "", 512, ry[2] + 14, 250, DIM, 8f, false);
            xnote.Height = 40;
            EventHandler xset = delegate {
                if (loading) return;
                KeyBed k = StageKb();
                k.X[0] = (byte)((xchord.SelectedIndex == 1 ? KeyBed.XO_CHORD : 0) | (xarpon.SelectedIndex == 1 ? KeyBed.XO_ARP : 0) |
                                (xrpton.SelectedIndex == 1 ? KeyBed.XO_RPT : 0));
                k.X[1] = (byte)Math.Max(0, xtype.SelectedIndex);
                k.X[2] = (byte)Math.Max(0, xfeel.SelectedIndex);
                k.X[3] = (byte)Math.Max(0, xinv.SelectedIndex);
                k.X[4] = (byte)Math.Max(0, xvoice.SelectedIndex);
                k.X[5] = (byte)xstrum.Value;
                k.X[6] = (byte)Math.Max(0, xarp.SelectedIndex);
                k.X[7] = (byte)Math.Max(0, xrate.SelectedIndex);
                k.X[8] = (byte)xgate.Value;
                k.X[9] = (byte)(Math.Max(0, xoct.SelectedIndex) + 1);
                k.X[10] = (byte)Math.Max(0, xlatch.SelectedIndex);
                k.X[11] = (byte)xbpm.Value;
                k.X[12] = (byte)Math.Max(0, xrrate.SelectedIndex);
                k.X[13] = (byte)xrgate.Value;
                if (k.Scale != KeyBed.CHROM) k.X[14] = (byte)k.Scale;   // (the scale SCALE's tap brings back)
                KbEdited();
            };
            foreach (ComboBox cb in new ComboBox[] { xchord, xtype, xfeel, xinv, xvoice, xarpon, xarp, xrate, xoct, xlatch, xrpton, xrrate })
                cb.SelectedIndexChanged += xset;
            foreach (NumericUpDown nu in new NumericUpDown[] { xstrum, xgate, xbpm, xrgate }) nu.ValueChanged += xset;
        }
        // a curve point dragged (CurveBox): CUSTOM from then on
        public void CurvePoint(int i, int y)
        {
            KeyBed k = StageKb();
            int o = 5 + 6 * CurveC;
            if (k.S[o] != KeyBed.VC_CUSTOM) {
                byte[] q = KeyBed.Points(k.S, CurveC);
                Array.Copy(q, 0, k.S, o + 2, 4);
                k.S[o] = KeyBed.VC_CUSTOM;
            }
            k.S[o + 2 + i] = (byte)Math.Max(1, Math.Min(127, y));
            dirty.Text = "● Unsent changes";
            loading = true;
            RefillKeys();                                        // (Auto-send: sent when the drag ends)
            loading = false;
        }
        public void CurveDone() { KbEdited(); }
        public void KeyClicked(int k)
        {
            KSel = k;
            Refill();
        }
        void RefillKeys()
        {
            KeyBed k = EffKb();
            bool known = h.K.Known;
            klabel.Text = k.Label() + (k.XLabel() != "" ? "   " + k.XLabel() : "") + (stagedKb != null ? "   ● changed" : "");
            xchord.SelectedIndex = (k.X[0] & KeyBed.XO_CHORD) != 0 ? 1 : 0;
            xarpon.SelectedIndex = (k.X[0] & KeyBed.XO_ARP) != 0 ? 1 : 0;
            xrpton.SelectedIndex = (k.X[0] & KeyBed.XO_RPT) != 0 ? 1 : 0;
            xtype.SelectedIndex = k.X[1] % KeyBed.CTYPES.Length;
            xfeel.SelectedIndex = k.X[2] % KeyBed.FEELS.Length;
            xinv.SelectedIndex = k.X[3] & 3;
            xvoice.SelectedIndex = k.X[4] % KeyBed.VOICINGS.Length;
            xstrum.Value = Math.Max(5, Math.Min(100, (int)k.X[5]));
            xarp.SelectedIndex = k.X[6] % KeyBed.ARPS.Length;
            xrate.SelectedIndex = k.X[7] % KeyBed.RATES.Length;
            xgate.Value = Math.Max(10, Math.Min(100, (int)k.X[8]));
            xoct.SelectedIndex = Math.Max(1, Math.Min(4, (int)k.X[9])) - 1;
            xlatch.SelectedIndex = k.X[10] & 1;
            xbpm.Value = Math.Max(40, Math.Min(240, (int)k.X[11]));
            xrrate.SelectedIndex = k.X[12] % KeyBed.RATES.Length;
            xrgate.Value = Math.Max(10, Math.Min(100, (int)k.X[13]));
            xnote.Text = !h.XKnown && h.K.Known ? "This SMK firmware has no play buttons: flash stage 2o or later."
                       : "On the SMK: tap ARP / NOTE REPEAT / SCALE / CHORD = on / off, hold = its page. Arp wins over repeat.";
            kroot.SelectedIndex = k.Root % 12;
            kscale.SelectedIndex = k.Scale % KeyBed.SCALES.Length;
            kmode.SelectedIndex = k.Mode % 3;
            kch.Value = k.Ch + 1;
            ktrans.Value = Math.Max(-24, Math.Min(24, k.Trans));
            kchfrom.SelectedIndex = k.ChMode & 1;
            kchfrom.Enabled = h.K.ChModeKnown || !h.K.Known;          // (an older SMK: it has no choice, always the SMK)
            kmode.Enabled = k.Scale != KeyBed.CHROM;
            kmodetip.Text = (k.Scale == KeyBed.CHROM ? "CHROMATIC: every key plays its own note (the scale is off)."
                                                    : KeyBed.MODES[k.Mode % 3] + ": " + KeyBed.MODE_TIP[k.Mode % 3] + ".") +
                            (k.ChMode == KeyBed.CHM_HOST ? "   CHANNEL: set here only (the SMK's GLOBE + keys refused)."
                                                         : "   CHANNEL: here, or on the SMK: GLOBE + keys 48-63 (ch 1-16).");
            bool sel = KSel >= 0 && KSel < KeyBed.KEYS;
            byte[] ov = k.Ov[sel ? KSel : 0];
            kotype.Enabled = sel;
            konum.Enabled = sel && (ov[0] == KeyBed.KO_NOTE || ov[0] == KeyBed.KO_CC);
            kocv.Enabled = sel && ov[0] == KeyBed.KO_CC;
            if (sel) {
                kohead.Text = "KEY " + (KSel + 1) + "   (" + KeyBed.NoteName(KeyBed.BASE + KSel) + " at OCT 0)";
                kotype.SelectedIndex = ov[0] % 4;
                konum.Value = ov[1];
                kocv.SelectedIndex = ov[2] & 1;
                koplays.Text = "Plays " + k.Plays(KSel) +
                               (ov[0] == KeyBed.KO_SCALE ? " (by the scale; the SMK's OCT- / OCT+ move it)" :
                                ov[0] == KeyBed.KO_NOTE ? " on channel " + (k.Ch + 1) + ", whatever the octave" :
                                ov[0] == KeyBed.KO_CC ? " on channel " + (k.Ch + 1) + " (for MIDI Remote: a key as a button)" : ": nothing.");
            } else {
                kohead.Text = "Click a key";
                kotype.SelectedIndex = -1;
                kocv.SelectedIndex = -1;
                koplays.Text = "";
            }
            knote.Text = (known ? "" : h.Online ? "The SMK has not sent its keybed: flash the ARBI MIDI stage 2k firmware.\n"
                                                : "Connect the SMK: the keybed lives on it (shown: as last seen).\n") +
                         "Grey keys are off the scale (SNAP: they play the nearest note; MUTE: silent); a blue bar marks the root; " +
                         "purple keys have their own note / CC. Each key shows what it plays at OCT 0. On the SMK: the GLOBAL page's " +
                         "KEY ROOT / SCALE / MODE / CURVE rows, or SCALE held.";
            int o5 = 5 + 6 * CurveC;
            chead.Text = CurveC == 0 ? "KEY VELOCITY CURVE" : "PAD VELOCITY CURVE";
            cKeys.BackColor = CurveC == 0 ? Color.FromArgb(150, 20, 26) : KEY;
            cPads.BackColor = CurveC == 1 ? Color.FromArgb(150, 20, 26) : KEY;
            cpreset.SelectedIndex = k.S[o5] % 5;
            cfixed.Value = Math.Max(1, Math.Min(127, (int)k.S[o5 + 1]));
            cfixed.Enabled = k.S[o5] == KeyBed.VC_FIXED;
            cnote.Text = "Drag a point (it becomes CUSTOM). Green dot: the last " + (CurveC == 0 ? "key" : "pad") +
                         " played, in -> out. SMK: GLOBAL > " + (CurveC == 0 ? "KEY" : "PAD") + " CURVE, SEQ REC.";
            kbox.Invalidate();
            cbox.Invalidate();
        }

        // the 37 keys: what each plays, in-scale / off-scale, the root, the keys sounding on the SMK, the key picked
        class KeysBox : Control
        {
            EditorForm ed;
            public KeysBox(EditorForm e)
            {
                ed = e;
                DoubleBuffered = true;
                BackColor = PANEL;
            }
            static readonly int[] WHITE_OF = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
            static readonly bool[] BLACK = { false, true, false, true, false, false, true, false, true, false, true, false };
            public Rectangle KeyRect(int k)
            {
                int ww = Width / 22, wh = Height - 4, s = k % 12, o = k / 12;
                if (!BLACK[s]) return new Rectangle(ww * (WHITE_OF[s] + 7 * o), 0, ww - 2, wh);
                int bw = ww * 2 / 3;
                return new Rectangle(ww * (WHITE_OF[s] + 1 + 7 * o) - bw / 2 - 1, 0, bw, wh * 60 / 100);
            }
            int Hit(Point p)
            {
                for (int k = 0; k < KeyBed.KEYS; k++) if (BLACK[k % 12] && KeyRect(k).Contains(p)) return k;
                for (int k = 0; k < KeyBed.KEYS; k++) if (!BLACK[k % 12] && KeyRect(k).Contains(p)) return k;
                return -1;
            }
            protected override void OnMouseDown(MouseEventArgs e)
            {
                int k = Hit(e.Location);
                if (k >= 0) ed.KeyClicked(k);
            }
            protected override void OnPaint(PaintEventArgs e)
            {
                Graphics g = e.Graphics;
                g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
                KeyBed kb = ed.EffKb();
                long live = ed.h.Online ? ed.h.LiveMask : 0;
                using (Font f = new Font("Segoe UI", 7.5f, FontStyle.Bold))
                using (StringFormat c = new StringFormat()) {
                    c.Alignment = StringAlignment.Center;
                    for (int pass = 0; pass < 2; pass++)
                        for (int k = 0; k < KeyBed.KEYS; k++) {
                            bool black = BLACK[k % 12];
                            if (black != (pass == 1)) continue;
                            Rectangle r = KeyRect(k);
                            int kind;
                            int n = kb.Out(k, out kind);
                            bool off = kb.OffScale(k), on = ((live >> k) & 1) != 0, own = kind == KeyBed.KO_NOTE || kind == KeyBed.KO_CC;
                            bool root = n >= 0 && kind != KeyBed.KO_CC && kb.Scale != KeyBed.CHROM && n % 12 == kb.Root;
                            Color fill = on ? Color.FromArgb(255, 120, 0)
                                       : own ? (black ? Color.FromArgb(80, 40, 120) : Color.FromArgb(200, 170, 255))
                                       : black ? (off ? Color.FromArgb(75, 75, 82) : Color.FromArgb(14, 14, 16))
                                       : (off ? Color.FromArgb(120, 120, 126) : Color.FromArgb(236, 236, 240));
                            using (SolidBrush b = new SolidBrush(fill)) g.FillRectangle(b, r);
                            g.DrawRectangle(Pens.Black, r);
                            if (root)
                                using (SolidBrush b = new SolidBrush(Color.FromArgb(0, 170, 255))) g.FillRectangle(b, r.X + 2, r.Bottom - 8, r.Width - 4, 6);
                            using (SolidBrush b = new SolidBrush(black ? Color.White : Color.FromArgb(30, 30, 30)))
                                g.DrawString(kb.Plays(k).Replace("=127", ""), f, b, new RectangleF(r.X - 6, r.Bottom - (black ? 24 : 30), r.Width + 12, 14), c);
                            if (k == ed.KSel)
                                using (Pen p = new Pen(SEL, 3)) g.DrawRectangle(p, r.X + 1, r.Y + 1, r.Width - 3, r.Height - 3);
                        }
                }
            }
        }
        // a velocity curve: the curve (the SMK's maths), its 4 points (drag: CUSTOM), the last velocity (in -> out)
        class CurveBox : Control
        {
            EditorForm ed;
            int drag = -1;
            public CurveBox(EditorForm e)
            {
                ed = e;
                DoubleBuffered = true;
                BackColor = Color.FromArgb(22, 22, 26);
            }
            Rectangle Plot() { return new Rectangle(34, 10, Width - 48, Height - 40); }
            PointF At(int vin, int vout)
            {
                Rectangle p = Plot();
                return new PointF(p.X + (vin - 1) * (p.Width - 1) / 126f, p.Bottom - 1 - (vout - 1) * (p.Height - 1) / 126f);
            }
            static readonly int[] XS = { 1, 43, 85, 127 };
            protected override void OnMouseDown(MouseEventArgs e)
            {
                byte[] s = ed.EffKb().S;
                if (s[5 + 6 * ed.CurveC] == KeyBed.VC_FIXED) return;
                byte[] q = KeyBed.Points(s, ed.CurveC);
                for (int i = 0; i < 4; i++) {
                    PointF p = At(XS[i], q[i]);
                    if (Math.Abs(p.X - e.X) < 14 && Math.Abs(p.Y - e.Y) < 14) { drag = i; Capture = true; return; }
                }
            }
            protected override void OnMouseMove(MouseEventArgs e)
            {
                if (drag < 0) return;
                Rectangle p = Plot();
                int v = 1 + (int)Math.Round((p.Bottom - 1 - e.Y) * 126.0 / (p.Height - 1));
                ed.CurvePoint(drag, v);
            }
            protected override void OnMouseUp(MouseEventArgs e)
            {
                if (drag < 0) return;
                drag = -1;
                Capture = false;
                ed.CurveDone();
            }
            protected override void OnPaint(PaintEventArgs e)
            {
                Graphics g = e.Graphics;
                g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
                byte[] s = ed.EffKb().S;
                int c = ed.CurveC;
                Rectangle pr = Plot();
                using (Pen ln = new Pen(LINE)) {
                    g.DrawRectangle(ln, pr);
                    ln.DashStyle = System.Drawing.Drawing2D.DashStyle.Dot;
                    g.DrawLine(ln, At(1, 1), At(127, 127));
                }
                using (Font f = new Font("Segoe UI", 8f))
                using (SolidBrush d = new SolidBrush(DIM)) {
                    g.DrawString("127", f, d, 4, pr.Y - 2);
                    g.DrawString("1", f, d, 18, pr.Bottom - 14);
                    g.DrawString("velocity in  ->", f, d, pr.X + pr.Width / 2 - 40, pr.Bottom + 4);
                }
                PointF[] pts = new PointF[127];
                for (int v = 1; v <= 127; v++) pts[v - 1] = At(v, KeyBed.Eval(s, c, v));
                using (Pen cp = new Pen(SEL, 2.5f)) g.DrawLines(cp, pts);
                if (s[5 + 6 * c] != KeyBed.VC_FIXED && s[5 + 6 * c] != KeyBed.VC_LINEAR) {
                    byte[] q = KeyBed.Points(s, c);
                    Color[] col = { Color.FromArgb(230, 40, 40), Color.FromArgb(255, 140, 0), Color.FromArgb(40, 200, 80), Color.FromArgb(0, 150, 255) };
                    for (int i = 0; i < 4; i++) {
                        PointF p = At(XS[i], q[i]);
                        using (SolidBrush b = new SolidBrush(col[i])) g.FillRectangle(b, p.X - 6, p.Y - 6, 12, 12);
                        g.DrawRectangle(Pens.White, p.X - 6, p.Y - 6, 12, 12);
                    }
                }
                Helper h = ed.h;
                if (h.LiveHits != 0 && h.LiveSrc == c && (h.Online || ed.NoHook)) {
                    PointF p = At(h.LiveVin, h.LiveVout);
                    using (SolidBrush b = new SolidBrush(Color.FromArgb(40, 230, 80))) g.FillEllipse(b, p.X - 7, p.Y - 7, 14, 14);
                    using (Font f = new Font("Segoe UI", 9f, FontStyle.Bold))
                    using (SolidBrush w = new SolidBrush(TXT))
                        g.DrawString("IN " + h.LiveVin + "  ->  OUT " + h.LiveVout, f, w, pr.X + 8, pr.Y + 6);
                }
            }
        }

        // the actions library: only what drags onto this tab's controls
        int libTab = -1;
        void FillLib(int tab)
        {
            if (tab == libTab) return;
            libTab = tab;
            lib.BeginUpdate();
            lib.Nodes.Clear();
            Dictionary<string, TreeNode> groups = new Dictionary<string, TreeNode>();
            foreach (LibAction a in LibAction.All()) {
                bool fits = false;
                foreach (int k in a.Kinds)
                    if (tab == TAB_FX ? k == Proto.TK_FX : tab == TAB_PADS ? k == Proto.TK_PAD : k == Proto.TK_KNOB || k == Proto.TK_FADER)
                        fits = true;
                if (!fits) continue;
                TreeNode g;
                if (!groups.TryGetValue(a.Group, out g)) {
                    g = lib.Nodes.Add(a.Group);
                    g.ForeColor = DIM;
                    groups[a.Group] = g;
                }
                TreeNode n = g.Nodes.Add(a.Name);
                n.Tag = a;
                if (a.Why != null)
                    n.ForeColor = DIM;
            }
            lib.ExpandAll();
            if (lib.Nodes.Count > 0) lib.Nodes[0].EnsureVisible();
            lib.EndUpdate();
        }
        public void SetTab(int t)
        {
            Tab = t;
            tabFx.BackColor = t == TAB_FX ? Color.FromArgb(150, 20, 26) : KEY;
            tabPads.BackColor = t == TAB_PADS ? Color.FromArgb(150, 20, 26) : KEY;
            tabMidi.BackColor = t == TAB_MIDI ? Color.FromArgb(150, 20, 26) : KEY;
            tabGlob.BackColor = t == TAB_GLOBAL ? Color.FromArgb(150, 20, 26) : KEY;
            tabKeys.BackColor = t == TAB_KEYS ? Color.FromArgb(150, 20, 26) : KEY;
            tabPatch.BackColor = t == TAB_PATCH ? Color.FromArgb(150, 20, 26) : KEY;
            tabPorts.BackColor = t == TAB_PORTS ? Color.FromArgb(150, 20, 26) : KEY;
            if (SelKind == Proto.TK_FX && t != TAB_FX || SelKind == Proto.TK_PAD && t != TAB_PADS ||
                (SelKind == Proto.TK_KNOB || SelKind == Proto.TK_FADER) && t != TAB_MIDI)
                SelectKey(-1, -1, true);
            Refill();
        }
        // the knob / fader bank shown in the editor
        public void ShowBank(bool fader, int b)
        {
            if (fader) FBank = b & 3;
            else KBank = b & 3;
            if (fader && SelKind == Proto.TK_FADER && SelIndex / 4 != FBank || !fader && SelKind == Proto.TK_KNOB && SelIndex / 8 != KBank)
                SelectKey(-1, -1, true);
            Refill();
        }
        public void ShowPage(int p, bool tell)
        {
            Page = p & 15;
            if (SelKind == Proto.TK_FX)
                SelectKey(-1, -1, false);
            if (tell)
                h.Select(Proto.TK_PAGE, Page);
            Refill();
        }
        // a key selected here (tell: the SMK frames it too)
        public void SelectKey(int kind, int i, bool tell)
        {
            if (kind == Proto.TK_KNOB) KBank = (i / 8) & 3;
            if (kind == Proto.TK_FADER) FBank = (i / 4) & 3;
            SelKind = kind;
            SelIndex = i;
            pickingWindow = false;
            if (tell)
                h.Select(kind < 0 ? Proto.SEL_NONE : kind, Math.Max(0, i));
            Refill();
        }
        // a control used on the SMK: shown and selected here (not told back)
        void FromSmk(int kind, int i)
        {
            if (kind == Proto.TK_FX) {
                if (Tab != TAB_FX) SetTab(TAB_FX);
                Page = i / 8;
                SelectKey(Proto.TK_FX, i, false);
            } else if (kind == Proto.TK_PAD) {
                if (Tab != TAB_PADS) SetTab(TAB_PADS);
                SelectKey(Proto.TK_PAD, i, false);
            } else if (kind == Proto.TK_PAGE) {
                if (Tab != TAB_FX) SetTab(TAB_FX);
                ShowPage(i, false);
            } else if (kind == Proto.TK_KNOB || kind == Proto.TK_FADER) {
                if (Tab != TAB_MIDI) SetTab(TAB_MIDI);
                SelectKey(kind, i, false);
            } else if (kind >= PP.SK_PAD && kind <= PP.SK_PAGE) {
                PatchFromSmk(kind, i);                         // (stage 2p)
                return;
            } else if (kind == PP.SK_SHOWN) {
                PageFromSmk(i & 0xFF, i >> 8);
                return;
            }
            status.Text = "From the SMK: " + KeyName(kind, i);
        }
        // the SMK's pages (am_personality.c AM_PG_*): 0 KNOBS, 1 FADERS, 2 GLOBAL, 3 a control's CONFIG, 4 MOUSE, 5 its
        // PADS, 6 FX, 7 KEYS, 8 PATCH; the tab that shows each (-1: none)
        public static readonly string[] SMK_PAGES = { "KNOBS", "FADERS", "GLOBAL", "CONFIG", "MOUSE", "MOUSE PADS", "FX", "KEYS", "PATCH" };
        public static int TabForSmkPage(int pg)
        {
            switch (pg) {
            case 0: case 1: case 3: return TAB_MIDI;
            case 2: return TAB_GLOBAL;
            case 4: case 5: return TAB_PADS;
            case 6: return TAB_FX;
            case 7: return TAB_KEYS;
            case 8: return TAB_PATCH;
            default: return -1;
            }
        }
        // SELECT_UP 8: the page the SMK shows: the same tab, and its bank, FX page or PATCH page
        void PageFromSmk(int pg, int sub)
        {
            int t = TabForSmkPage(pg);
            if (t < 0) return;
            if (Tab != t) SetTab(t);
            if (pg == 0 || pg == 1) ShowBank(pg == 1, sub);
            else if (pg == 6) ShowPage(sub, false);
            else if (pg == 8) PShowPage(sub);
            status.Text = "SMK: " + SMK_PAGES[pg] + (pg == 0 || pg == 1 ? " BANK " + (char)('A' + (sub & 3)) :
                                                     pg == 6 || pg == 8 ? " " + ((sub & 15) + 1) : "");
        }
        public static string KeyName(int kind, int i)
        {
            if (kind == Proto.TK_KNOB || kind == Proto.TK_FADER) return MidiCtl.Name(G(kind, i));
            return kind == Proto.TK_FX ? "P" + (i / 8 + 1) + " K" + (i % 8 + 1) : kind == Proto.TK_PAD ? "PAD " + (i + 1) : "FX PAGE " + (i + 1);
        }
        void Changed()
        {
            if (auto.Checked)
                SaveSend();
            else
                Refill();
        }
        public void SaveSend()
        {
            List<Helper.Edit> l = new List<Helper.Edit>(staged.Values);
            if (l.Count == 0 && !Dirty) {
                Refill();
                return;
            }
            bool names = false;
            foreach (string pn in pageNames) if (pn != null) names = true;
            string msg = "";
            if (l.Count > 0 || names) {
                List<string> bad = h.ApplyEdits(l, pageNames);
                staged.Clear();
                pageNames = new string[16];
                msg = bad.Count > 0 ? string.Join("; ", bad.ToArray()) :
                      h.Online ? "Saved and sent to the SMK." : "Saved; sent when the SMK connects.";
            }
            if (stagedKb != null) {                             // (the keybed: kept on the SMK; sent only to it)
                if (!h.Online) {
                    msg += (msg.Length > 0 ? "  " : "") + "Keybed changes wait: connect the SMK.";
                } else if (!h.KbSeen) {
                    msg += (msg.Length > 0 ? "  " : "") + "The SMK did not send its keybed: flash the stage 2k firmware first.";
                } else {
                    h.SendKeybed(stagedKb);
                    stagedKb = null;
                    msg += (msg.Length > 0 ? "  " : "") + "Keybed sent to the SMK (it saves it).";
                }
            }
            if (stagedCtl.Count > 0 || stagedGlob != null) {   // (MIDI CTRL: kept on the SMK; sent only to it)
                if (!h.Online) {
                    msg += (msg.Length > 0 ? "  " : "") + "Knob / fader / GLOBAL changes wait: connect the SMK.";
                } else if (!h.MidiSeen) {
                    msg += (msg.Length > 0 ? "  " : "") + "The SMK did not send its knobs: flash the stage 2j firmware first.";
                } else {
                    int n = stagedCtl.Count;
                    h.SendCtrls(stagedCtl);
                    if (stagedGlob != null) h.SendGlobal(stagedGlob);
                    stagedCtl.Clear();
                    stagedGlob = null;
                    msg += (msg.Length > 0 ? "  " : "") + "Sent to the SMK: " + (n > 0 ? n + (n == 1 ? " control" : " controls") : "") +
                           " (it saves them).";
                }
            }
            string pm = PatchSave();                           // (stage 2p: the PATCH pages)
            if (pm.Length > 0) msg += (msg.Length > 0 ? "  " : "") + pm;
            string mm = ModesSave();                           // (v13: MODES + ZONES, CALIBRATE)
            if (mm.Length > 0) msg += (msg.Length > 0 ? "  " : "") + mm;
            status.Text = msg;
            Refill();
        }
        // a typed coordinate: kept now (an empty key: it becomes an ABSOLUTE spot)
        void Coord(bool isX, int v)
        {
            if (loading || SelIndex < 0 || SelKind == Proto.TK_PAGE) return;
            h.EditSpot(SelKind, SelIndex, delegate(PadEntry e) {
                if (e.Window) { if (isX) e.DX = v; else e.DY = v; }
                else { if (isX) e.X = v; else e.Y = v; e.Set = true; }
                if (e.Window) e.Set = e.Exe.Length > 0;
            });
            deck.Invalidate();
            InfoLines();
        }
        void Nudge(int dx, int dy)
        {
            if (SelIndex < 0 || SelKind == Proto.TK_PAGE) return;
            int s = (ModifierKeys & Keys.Shift) != 0 ? 10 : 1;
            h.EditSpot(SelKind, SelIndex, delegate(PadEntry e) {
                if (e.Window) { e.DX += dx * s; e.DY += dy * s; }
                else { e.X += dx * s; e.Y += dy * s; }
            });
            Refill();
            Test();
        }
        void Test()
        {
            if (SelIndex < 0 || SelKind == Proto.TK_PAGE) return;
            int x, y;
            byte why = h.TestPoint(SelKind, SelIndex, out x, out y);
            if (why == Proto.WHY_NONE) {
                h.Ptr.Set(x, y);
                status.Text = "The pointer is on the spot (" + x + ", " + y + "); nothing clicked.";
            } else {
                status.Text = why == Proto.WHY_NOT_SET ? "No spot saved yet." : why == Proto.WHY_NO_WINDOW ?
                              "Its window is not open (or minimised)." : "The spot is outside its window now.";
            }
        }
        // Ctrl + left click away from the editor: the spot for the selected key (or its window: Pick window)
        void Captured(int x, int y)
        {
            if (picking && Tab == TAB_PATCH) {                     // (a PATCH point: PatchEditor.cs PPicked)
                PPicked(x, y);
                return;
            }
            if (SelIndex < 0 || SelKind == Proto.TK_PAGE) return;
            if (pickingWindow) {
                WinInfo w = h.Win.AtPoint(x, y);
                pickingWindow = false;
                if (w == null) {
                    status.Text = "No window there.";
                } else {
                    h.EditSpot(SelKind, SelIndex, delegate(PadEntry e) { e.Exe = w.Exe; e.Title = w.Title; e.Class = w.Class; });
                    status.Text = "Window: " + w.Title;
                }
                Refill();
                return;
            }
            string why;
            if (h.AssignAt(SelKind, SelIndex, x, y, EffWin(SelKind, SelIndex), out why)) {
                Helper.Edit e = Staged(SelKind, SelIndex, false);
                if (e != null) e.Mode = -1;                        // (the mode: as saved now)
                status.Text = KeyName(SelKind, SelIndex) + " saved at " + x + ", " + y + ".";
            } else {
                status.Text = KeyName(SelKind, SelIndex) + " not saved: " + why + ".";
            }
            Refill();
        }
        // an action dropped on a key: null done, else why not
        public string Drop(LibAction a, int kind, int i)
        {
            string why = a.Check(kind);
            if (why != null)
                return why;
            if (kind == Proto.TK_KNOB || kind == Proto.TK_FADER) {
                int g = G(kind, i);
                if (!h.M.Known[g])
                    return "the SMK has not sent this control yet (connect it; stage 2j firmware)";
                SelectKey(kind, i, true);
                if (kind == Proto.TK_FADER) {
                    status.Text = KeyName(kind, i) + ": a fader always sends its CC (0..127).";
                    return null;
                }
                byte[] c = (byte[])EffCtl(g).Clone();
                if (a.Type == "MODE") {
                    c[1] = (byte)(a.Value & 3);
                    if (c[1] == MidiCtl.REL) c[2] = (byte)(a.Value >> 4);
                    if (c[1] == MidiCtl.CW && c[4] == 0 && c[6] == 0) { c[4] = c[6] = c[0]; c[5] = 127; c[7] = 0; }
                } else if (a.Type == "STEP") {
                    c[3] = (byte)((c[3] & 0xF6) | (a.Value & 1));
                }
                if (MidiCtl.Same(c, h.M.C[g])) stagedCtl.Remove(g);
                else stagedCtl[g] = c;
                Changed();
                status.Text = KeyName(kind, i) + ": " + a.Name + (auto.Checked ? "" : " (Save and send to SMK)");
                return null;
            }
            Staged(kind, i, true).Beh = a.Value;
            SelectKey(kind, i, true);
            Changed();
            status.Text = KeyName(kind, i) + ": " + a.Name + (auto.Checked ? "" : " (Save and send to SMK)");
            return null;
        }
        public string DropKey(int kind, int from, int to, bool copy)
        {
            if (kind == Proto.TK_KNOB || kind == Proto.TK_FADER) {   // (MIDI CTRL: the records, titles too; staged)
                int gf = G(kind, from), gt = G(kind, to);
                if (!h.M.Known[gf] || !h.M.Known[gt])
                    return "the SMK has not sent these controls yet (connect it)";
                byte[] a = (byte[])EffCtl(gf).Clone(), b = (byte[])EffCtl(gt).Clone();
                stagedCtl[gt] = a;
                if (!copy) stagedCtl[gf] = b;
                if (MidiCtl.Same(stagedCtl[gt], h.M.C[gt])) stagedCtl.Remove(gt);
                if (!copy && MidiCtl.Same(stagedCtl[gf], h.M.C[gf])) stagedCtl.Remove(gf);
                SelectKey(kind, to, true);
                Changed();
                status.Text = KeyName(kind, from) + (copy ? " copied to " : " swapped with ") + KeyName(kind, to) +
                              (auto.Checked ? "." : " (Save and send to SMK).");
                return null;
            }
            if (IsStaged(kind, from) || IsStaged(kind, to))
                return "save first (unsent changes on these keys)";
            h.MoveSlot(kind, from, to, copy);
            SelectKey(kind, to, true);
            status.Text = KeyName(kind, from) + (copy ? " copied to " : " moved to ") + KeyName(kind, to) + ".";
            return null;
        }

        void Tick()
        {
            bool show = hook.Armed() && ClickHook.CtrlDown();
            Point p = Cursor.Position;
            if (show && hook.OverSelf(p.X, p.Y))
                show = false;
            if (show) {
                tipText.Text = (pickingWindow ? "Click: the window for " : "Click: save the spot for ") + KeyName(SelKind, SelIndex);
                tip.Size = new Size(tipText.PreferredWidth + 12, 26);
                tip.Location = new Point(p.X + 18, p.Y + 20);
                if (!tip.Visible) tip.Show();
            } else if (tip.Visible) {
                tip.Hide();
            }
            lock (h) {
                if (h.Refused.Count > 0) {
                    status.Text = "The SMK kept " + string.Join(", ", h.Refused.ToArray()) + " as it was (a title wider than its card?).";
                    h.Refused.Clear();
                    Refill();
                }
            }
            info.Text = h.Online ? "● SMK-37 LINKED" : "○ SMK-37 NOT LINKED";
            info.ForeColor = h.Online ? Color.FromArgb(40, 210, 80) : DIM;
            if (Environment.TickCount % 600 < 60) {
                deck.Invalidate();                                 // (the SMK's saves: shown)
                if (Tab == TAB_GLOBAL) RefillHelperSec();
                if (Tab == TAB_PORTS) RefillPorts();
            }
        }

        // everything shown again from the model + the staged edits
        public void Refill()
        {
            ppan.Visible = Tab == TAB_PATCH;                       // (stage 2p)
            portPan.Visible = Tab == TAB_PORTS;
            bool drag = Tab == TAB_FX || Tab == TAB_PADS || Tab == TAB_MIDI;   // (the actions library: where dragging works)
            lib.Visible = drag;
            if (drag) FillLib(Tab);
            foreach (Control c in Controls) if (c is Label && c.Text.StartsWith("ACTIONS")) c.Visible = drag;
            if (Tab == TAB_PORTS) {
                insp.Visible = inspM.Visible = gp.Visible = kpan.Visible = cpan.Visible = deck.Visible = false;
                RefillPorts();
                dirty.Text = Dirty ? "● Unsent changes" : "";
                hint.Text = "The PORTS live on this PC: nothing here is sent to the SMK.";
                return;
            }
            if (Tab == TAB_GLOBAL) RefillHelperSec();
            if (Tab == TAB_PATCH) {
                insp.Visible = inspM.Visible = gp.Visible = kpan.Visible = cpan.Visible = deck.Visible = false;
                RefillPatch();
                dirty.Text = Dirty ? "● Unsent changes" : "";
                hint.Text = "Click a knob or a pad; use one on the SMK: selected here.";
                return;
            }
            insp.Visible = Tab == TAB_FX || Tab == TAB_PADS;
            inspM.Visible = Tab == TAB_MIDI;
            gp.Visible = Tab == TAB_GLOBAL;
            kpan.Visible = cpan.Visible = Tab == TAB_KEYS;
            deck.Visible = Tab != TAB_GLOBAL && Tab != TAB_KEYS;
            if (Tab == TAB_KEYS) {
                loading = true;
                RefillKeys();
                loading = false;
                dirty.Text = Dirty ? "● Unsent changes" : "";
                hint.Text = "Click a key to give it its own note, a CC or OFF. Keys the SMK plays light up here.";
                return;
            }
            if (Tab == TAB_MIDI || Tab == TAB_GLOBAL) {
                loading = true;
                if (Tab == TAB_MIDI) RefillMidi();
                else RefillGlob();
                loading = false;
                dirty.Text = Dirty ? "● Unsent changes" : "";
                hint.Text = Tab == TAB_MIDI ? "Select a knob or fader (the SMK shows it); turn one on the SMK: selected here."
                                            : "These settings live on the SMK: Save and send to SMK.";
                deck.Invalidate();
                return;
            }
            loading = true;
            bool sel = SelIndex >= 0 && (SelKind == Proto.TK_FX || SelKind == Proto.TK_PAD);
            PadEntry e = sel ? h.Entry(SelKind, SelIndex) : null;
            head.Text = sel ? KeyName(SelKind, SelIndex) + (SelKind == Proto.TK_FX && EffPage(Page).Length > 0 ? "   " + EffPage(Page) : "")
                            : Tab == TAB_FX ? "FX PAGE " + (Page + 1) + ": select a knob" : "Select a pad";
            head.ForeColor = sel ? Titles.PadColor(SelKind == Proto.TK_FX ? Page : SelIndex, true) : TXT;
            title.Enabled = beh.Enabled = mode.Enabled = sel;
            title.Text = sel ? EffTitle(SelKind, SelIndex) : "";
            pageName.Enabled = Tab == TAB_FX;
            pageName.Text = Tab == TAB_FX ? EffPage(Page) : "";
            pageName.ForeColor = Titles.PadColor(Page, true);
            beh.Items.Clear();
            beh.Items.AddRange(SelKind == Proto.TK_PAD ? LibAction.PAD_NAMES : LibAction.FX_NAMES);
            beh.SelectedIndex = sel ? EffBeh(SelKind, SelIndex) & 3 : -1;
            mode.SelectedIndex = sel ? (EffWin(SelKind, SelIndex) ? 1 : 0) : -1;
            bool win = sel && e.Window;
            lx.Text = win ? "DX" : "X";
            ly.Text = win ? "DY" : "Y";
            nx.Enabled = ny.Enabled = test.Enabled = clear.Enabled = sel;
            nx.Value = sel ? Math.Max(nx.Minimum, Math.Min(nx.Maximum, win ? e.DX : e.X)) : 0;
            ny.Value = sel ? Math.Max(ny.Minimum, Math.Min(ny.Maximum, win ? e.DY : e.Y)) : 0;
            exe.Enabled = wtitle.Enabled = wclass.Enabled = pickWin.Enabled = win;
            lwin.ForeColor = win ? DIM : LINE;
            exe.Text = win ? e.Exe : "";
            wtitle.Text = win ? e.Title : "";
            wclass.Text = win ? e.Class : "";
            pickWin.Text = pickingWindow ? "Ctrl+click the window... (again: cancel)" : "Pick window (Ctrl+click it)";
            pickWin.ForeColor = pickingWindow ? SEL : TXT;
            if (win) {
                WinInfo w = h.FindWindow(e);
                found.Text = w == null ? "○ window not open now" : "● found: " + w.Title;
                found.ForeColor = w == null ? DIM : Color.FromArgb(40, 210, 80);
            } else {
                found.Text = "";
            }
            loading = false;
            InfoLines();
            dirty.Text = Dirty ? "● Unsent changes" : "";
            hint.Text = sel ? "Ctrl + left-click anywhere: save the spot for " + KeyName(SelKind, SelIndex) + ".  Esc: deselect.  Delete: clear."
                            : "Select a key, then Ctrl + left-click the spot on screen.";
            deck.Invalidate();
        }
        void InfoLines()
        {
            if (SelIndex < 0 || (SelKind != Proto.TK_FX && SelKind != Proto.TK_PAD)) {
                info2.Text = "";
                return;
            }
            PadEntry e = h.Entry(SelKind, SelIndex);
            info2.Text = !e.Set ? "No spot saved. Ctrl + left-click on screen, or type X / Y." :
                         e.Window ? "Saved: " + e.DX + ", " + e.DY + " from the top-left of " + e.Exe + "\n\"" + e.Title + "\"" :
                                    "Saved: " + e.X + ", " + e.Y + " on the screen";
            if (IsStaged(SelKind, SelIndex))
                info2.Text += "\n● title / behaviour / mode changed: Save and send to SMK";
        }
        public Helper Model { get { return h; } }
        public static void Shot(Helper h, int tab, int page, int kind, int idx, string png)   // --editor-shot
        {
            if (tab == TAB_PATCH) {
                PatchShot(h, page, kind, idx, -1, png);
                return;
            }
            using (EditorForm f = new EditorForm(h)) {
                f.NoHook = true;
                f.SetTab(tab);
                f.Page = page;
                if (tab == TAB_GLOBAL) {
                    if ((page & 3) >= 2 && h.Md == null) {     // (v13 sections: a sample SMK's, OMNI 1-4 with zones)
                        h.Md = new byte[Modes.N];
                        h.Md[0] = 1; h.Md[1] = 1; h.Md[3] = 12; h.Md[4] = 4; h.Md[7] = 8; h.Md[8] = 0xF7; h.Md[9] = 0xFF;
                        h.Md[26] = 63; h.Md[11] = 64; h.Md[42] = 2; h.Md[6] = 1;
                        h.Md[44] = 100; h.Md[46] = 0; h.Md[47] = 2; h.Md[48] = 0x84; h.Md[49] = 3;
                    }
                    f.ShowSec(page & 3);
                    f.Refill();
                } else if (tab == TAB_PORTS) {
                    f.SelectPort(page % 3);
                } else if (tab == TAB_KEYS) {
                    f.KSel = idx;
                    f.CurveC = page & 1;
                    f.Refill();
                } else {
                    f.SelectKey(kind, idx, false);
                }
                f.Show();
                f.tick.Stop();
                Application.DoEvents();
                using (Bitmap b = new Bitmap(f.Width, f.Height)) {
                    f.DrawToBitmap(b, new Rectangle(0, 0, f.Width, f.Height));
                    b.Save(png, System.Drawing.Imaging.ImageFormat.Png);
                }
                f.hook.Dispose();
            }
        }

        void ToggleScreenForm()
        {
            if (screenForm == null || screenForm.IsDisposed)
            {
                screenForm = new ScreenForm(h);                // (ScreenForm.cs: the SMK's own screen, live)
                screenForm.StartPosition = FormStartPosition.Manual;
                screenForm.Owner2 = this;                      // (stuck to the Deck's right edge; 1x)
                screenForm.Location = new Point(this.Right + 6, this.Top);
                if (!screenFollow) {
                    screenFollow = true;
                    LocationChanged += delegate { if (screenForm != null && !screenForm.IsDisposed) screenForm.Follow(); };
                    SizeChanged += delegate { if (screenForm != null && !screenForm.IsDisposed) screenForm.Follow(); };
                }
                screenForm.FormClosed += delegate {
                    screenForm = null;
                    screenToggle.Text = "SMK SCREEN";
                    screenToggle.BackColor = KEY;
                };
                screenForm.Show();
                screenToggle.Text = "SMK SCREEN ON";
                screenToggle.BackColor = Color.FromArgb(60, 100, 60);
            }
            else
            {
                ScreenForm sf = screenForm;
                screenForm = null;
                sf.Close();                                    // (its FormClosed: the button back)
                sf.Dispose();
                screenToggle.Text = "SMK SCREEN";
                screenToggle.BackColor = KEY;
            }
        }

    }

    // the pointer's tooltip: shown without taking the focus
    class TipForm : Form
    {
        public TipForm()
        {
            FormBorderStyle = FormBorderStyle.None;
            ShowInTaskbar = false;
            TopMost = true;
            BackColor = Color.FromArgb(255, 210, 0);
            StartPosition = FormStartPosition.Manual;
        }
        protected override bool ShowWithoutActivation { get { return true; } }
        protected override CreateParams CreateParams
        {
            get {
                CreateParams p = base.CreateParams;
                p.ExStyle |= 0x08000000 | 0x80 | 0x20;             // WS_EX_NOACTIVATE | TOOLWINDOW | TRANSPARENT
                return p;
            }
        }
    }
    // the deck: the SMK's controls as keys. FX PAGES: the page's 8 knobs (2 x 4, as the SMK's cards) and the 16 pads
    // (the pages); MOUSE PADS: the 16 pads (2 x 8) and the Mouse Mode knobs (fixed, shown). A key shows what is saved:
    // the picture around the spot, the title (the page's / pad's colour), the behaviour, W, the coordinate.
    class Deck : Control
    {
        EditorForm ed;
        int dropKind = -1, dropIndex = -1, downKind = -1, downIndex = -1;
        Point downAt;
        public Deck(EditorForm f)
        {
            ed = f;
            DoubleBuffered = true;
            AllowDrop = true;
            BackColor = Color.FromArgb(18, 18, 21);
        }
        // (SMK CTRL Deck: the PATCH PAGES layout) a list on the left (0..170), the SMK's controls as tiles (184..784)
        public const int LX = 184;
        // FX PAGES keeps the earlier style (Arbi's choice): 4 x 2 big knob keys, the 16 pages as pads under them
        public Rectangle KnobRect(int k) { return new Rectangle(8 + (k % 4) * 190, 40 + (k / 4) * 160, 178, 150); }
        public Rectangle PageRect(int p) { return new Rectangle(8 + (p % 8) * 95, 382 + (p / 8) * 84, 87, 76); }
        public Rectangle PadRect(int p) { return new Rectangle(LX + (p % 8) * 74, 134 + (p / 8) * 160, 70, 154); }
        public Rectangle MouseKnobRect(int k) { return new Rectangle(LX + k * 74, 22, 70, 86); }
        public Rectangle MouseFaderRect(int f) { return new Rectangle(LX + f * 152, 474, 144, 44); }
        public Rectangle PadListRect(int p) { return new Rectangle(0, 20 + 32 * p, 170, 30); }
        // MIDI CTRL: the knob bank (8 knobs, 2 x 4 as the SMK), the fader bank (4), their bank pickers A-D
        public const int BANK_K = 10, BANK_F = 11;
        public Rectangle MKnobRect(int k) { return new Rectangle(LX + (k % 4) * 152, 40 + (k / 4) * 150, 144, 142); }
        public Rectangle FaderRect(int f) { return new Rectangle(LX + f * 152, 364, 144, 200); }
        public Rectangle BankRect(int b, bool fader) { return new Rectangle(0, (fader ? 196 : 20) + 32 * b, 170, 30); }
        static readonly Color[] COL = { Color.FromArgb(235, 50, 50), Color.FromArgb(255, 140, 0), Color.FromArgb(40, 200, 80),
                                        Color.FromArgb(30, 160, 255) };
        public static Color MidiColor(int kind, int i) { return COL[(kind == Proto.TK_KNOB ? i % 8 : i % 4) % 4]; }
        // the key at a point: kind (TK_FX, TK_PAD, TK_PAGE) and index; false: none
        public bool Hit(Point pt, out int kind, out int i)
        {
            kind = i = -1;
            if (ed.Tab == EditorForm.TAB_FX) {
                for (int k = 0; k < 8; k++) if (KnobRect(k).Contains(pt)) { kind = Proto.TK_FX; i = ed.Page * 8 + k; return true; }
                for (int p = 0; p < 16; p++) if (PageRect(p).Contains(pt)) { kind = Proto.TK_PAGE; i = p; return true; }
            } else if (ed.Tab == EditorForm.TAB_MIDI) {
                for (int b = 0; b < 4; b++) {
                    if (BankRect(b, false).Contains(pt)) { kind = BANK_K; i = b; return true; }
                    if (BankRect(b, true).Contains(pt)) { kind = BANK_F; i = b; return true; }
                }
                for (int k = 0; k < 8; k++) if (MKnobRect(k).Contains(pt)) { kind = Proto.TK_KNOB; i = ed.KBank * 8 + k; return true; }
                for (int f = 0; f < 4; f++) if (FaderRect(f).Contains(pt)) { kind = Proto.TK_FADER; i = ed.FBank * 4 + f; return true; }
            } else if (ed.Tab == EditorForm.TAB_PADS) {
                for (int p = 0; p < 16; p++)
                    if (PadRect(p).Contains(pt) || PadListRect(p).Contains(pt)) { kind = Proto.TK_PAD; i = p; return true; }
            }
            return false;
        }
        static GraphicsPath Round(Rectangle r, int rad)
        {
            GraphicsPath p = new GraphicsPath();
            int d = rad * 2;
            p.AddArc(r.X, r.Y, d, d, 180, 90);
            p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
            p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
            p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
            p.CloseFigure();
            return p;
        }
        protected override void OnPaint(PaintEventArgs pe)
        {
            Graphics g = pe.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.ClearTypeGridFit;
            Helper h = ed.Model;
            using (Font big = new Font("Segoe UI", 16f, FontStyle.Bold), mid = new Font("Segoe UI", 11f, FontStyle.Bold),
                   sm = new Font("Segoe UI", 8f, FontStyle.Bold), tiny = new Font("Segoe UI", 7.5f)) {
                Color dimc = Color.FromArgb(130, 130, 140), txc = Color.FromArgb(230, 230, 235);
                if (ed.Tab == EditorForm.TAB_FX) {
                    Color pc = Titles.PadColor(ed.Page, true);
                    string name = ed.EffPage(ed.Page);
                    using (SolidBrush b = new SolidBrush(pc))
                        g.DrawString("FX PAGE " + (ed.Page + 1) + (name.Length > 0 ? "   " + name : ""), big, b, 6, 4);
                    for (int k = 0; k < 8; k++)
                        DrawKey(g, KnobRect(k), Proto.TK_FX, ed.Page * 8 + k, "K" + (k + 1), pc, big, mid, sm, tiny);
                    g.DrawString("PADS: THE 16 FX PAGES (click one)", sm, new SolidBrush(dimc), 8, 362);
                    for (int p = 0; p < 16; p++) {
                        Rectangle r = PageRect(p);
                        bool on = p == ed.Page;
                        Color c = Titles.PadColor(p, false);
                        using (GraphicsPath path = Round(r, 8)) {
                            using (SolidBrush b = new SolidBrush(on ? c : Color.FromArgb(34, 34, 40)))
                                g.FillPath(b, path);
                            using (Pen pen = new Pen(on ? Color.White : (dropKind == Proto.TK_PAGE && dropIndex == p ? Color.Cyan : c), on ? 3 : 2))
                                g.DrawPath(pen, path);
                        }
                        int used = 0;
                        for (int k = 0; k < 8; k++) if (h.F.Slot[p * 8 + k].Set) used++;
                        Brush tb = new SolidBrush(on ? Color.Black : Titles.PadColor(p, true));
                        g.DrawString((p + 1).ToString(), mid, tb, r.X + 6, r.Y + 4);
                        g.DrawString(ed.EffPage(p), sm, tb, new RectangleF(r.X + 4, r.Y + 28, r.Width - 8, 30));
                        g.DrawString(used + "/8", tiny, tb, r.Right - 30, r.Y + 6);
                    }
                    TextRenderer.DrawText(g, "Ctrl + click on the screen sets the selected knob's spot; drag an action from the library onto a knob.",
                                          tiny, new Rectangle(8, 556, 760, 20), dimc);
                } else if (ed.Tab == EditorForm.TAB_MIDI) {
                    TextRenderer.DrawText(g, "KNOB BANKS", sm, new Point(0, 2), dimc);
                    TextRenderer.DrawText(g, "FADER BANKS", sm, new Point(0, 178), dimc);
                    for (int b = 0; b < 4; b++) {
                        DrawBank(g, BankRect(b, false), b, ed.KBank == b, dropKind == BANK_K && dropIndex == b, mid);
                        DrawBank(g, BankRect(b, true), b, ed.FBank == b, dropKind == BANK_F && dropIndex == b, mid);
                    }
                    TextRenderer.DrawText(g, "KNOBS  ·  BANK " + (char)('A' + ed.KBank), mid, new Point(LX, 0), txc);
                    TextRenderer.DrawText(g, "FADERS  ·  BANK " + (char)('A' + ed.FBank), mid, new Point(LX, 338), txc);
                    if (h.Online && !h.MidiSeen) {                 // (an SMK whose firmware has no MIDI CTRL editing)
                        Rectangle bn = new Rectangle(LX + 250, 0, 350, 34);
                        using (SolidBrush br = new SolidBrush(Color.FromArgb(150, 20, 26))) g.FillRectangle(br, bn);
                        TextRenderer.DrawText(g, "This SMK did not send its knobs: flash the ARBI MIDI firmware (stage 2j or later).", tiny, bn,
                                              Color.White, TextFormatFlags.WordBreak | TextFormatFlags.VerticalCenter | TextFormatFlags.HorizontalCenter);
                    }
                    for (int k = 0; k < 8; k++)
                        DrawMidiKey(g, MKnobRect(k), Proto.TK_KNOB, ed.KBank * 8 + k, big, mid, sm, tiny);
                    for (int f = 0; f < 4; f++)
                        DrawMidiKey(g, FaderRect(f), Proto.TK_FADER, ed.FBank * 4 + f, big, mid, sm, tiny);
                    TextRenderer.DrawText(g, "Drag a MIDI action onto a knob; drag a knob onto a knob to swap them (Ctrl: copy). The SMK keeps these.",
                                          tiny, new Rectangle(LX, 572, 600, 30), dimc, TextFormatFlags.WordBreak);
                } else {
                    TextRenderer.DrawText(g, "MOUSE PADS", sm, new Point(0, 2), dimc);
                    for (int p = 0; p < 16; p++) {
                        PadEntry pe2 = h.Entry(Proto.TK_PAD, p);
                        string t = ed.EffTitle(Proto.TK_PAD, p);
                        ListRow(g, PadListRect(p), (p + 1).ToString(), t.Length > 0 ? t : pe2.Set ? "(set)" : "",
                                pe2.Set ? LibAction.PAD_NAMES[ed.EffBeh(Proto.TK_PAD, p) & 3] : "", Titles.PadColor(p, false),
                                ed.SelKind == Proto.TK_PAD && ed.SelIndex == p, false, pe2.Set || t.Length > 0, mid, sm);
                    }
                    TextRenderer.DrawText(g, "KNOBS  (MOUSE MODE, fixed)", sm, new Point(LX, 2), dimc);
                    string[] kn = { "SNAP", "SNAP", "DRAG", "DRAG", "MOVE", "MOVE", "SCROLL", "SCROLL" };
                    for (int k = 0; k < 8; k++)
                        FixedTile(g, MouseKnobRect(k), "K" + (k + 1), kn[k], k % 2 == 0 ? "\u2194  H" : "\u2195  V", true, Deck.MidiColor(Proto.TK_KNOB, k), mid, sm, tiny);
                    TextRenderer.DrawText(g, "PADS  (a pad takes the pointer to its spot, then does its action)", sm, new Point(LX, 116), dimc);
                    for (int p = 0; p < 16; p++)
                        DrawKey(g, PadRect(p), Proto.TK_PAD, p, (p + 1).ToString(), Titles.PadColor(p, true), mid, mid, sm, tiny);
                    TextRenderer.DrawText(g, "FADERS  (MOUSE MODE, fixed)", sm, new Point(LX, 456), dimc);
                    string[] fn = { "-", "-", "INPUT VOL", "SYSTEM VOL" };
                    for (int f = 0; f < 4; f++)
                        FixedTile(g, MouseFaderRect(f), "F" + (f + 1), fn[f], f >= 2 ? (f == 2 ? "microphone level" : "output level") : "",
                                  f >= 2, Deck.MidiColor(Proto.TK_FADER, f), mid, sm, tiny);
                }
            }
        }
        // a row of the left list (a page, a pad): its number, name, a note on the right; the one shown red
        static void ListRow(Graphics g, Rectangle r, string num, string name, string right, Color c, bool on, bool drop, bool used, Font mid, Font sm)
        {
            using (SolidBrush b = new SolidBrush(on ? Color.FromArgb(150, 20, 26) : Color.FromArgb(34, 34, 40))) g.FillRectangle(b, r);
            using (Pen pen = new Pen(drop ? Color.Cyan : Color.FromArgb(60, 60, 68), drop ? 2 : 1)) g.DrawRectangle(pen, r.X, r.Y, r.Width - 1, r.Height - 1);
            using (SolidBrush b = new SolidBrush(c)) g.FillRectangle(b, r.X + 4, r.Y + 8, 4, r.Height - 16);
            Color tc = on || used ? Color.FromArgb(235, 235, 240) : Color.FromArgb(130, 130, 140);
            TextRenderer.DrawText(g, num, sm, new Rectangle(r.X + 12, r.Y, 24, r.Height), tc, TextFormatFlags.VerticalCenter);
            TextRenderer.DrawText(g, name, sm, new Rectangle(r.X + 36, r.Y, r.Width - 80, r.Height), tc,
                                  TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
            TextRenderer.DrawText(g, right, sm, new Rectangle(r.Right - 66, r.Y, 62, r.Height), on ? tc : Color.FromArgb(130, 130, 140),
                                  TextFormatFlags.VerticalCenter | TextFormatFlags.Right | TextFormatFlags.EndEllipsis);
        }
        // a control the Mouse Mode fixes (shown, not edited): the PATCH tiles' look, dimmed when it does nothing
        static void FixedTile(Graphics g, Rectangle r, string label, string title, string does, bool on, Color c, Font mid, Font sm, Font tiny)
        {
            using (SolidBrush b = new SolidBrush(on ? Color.FromArgb(55, c) : Color.FromArgb(34, 34, 40))) g.FillRectangle(b, r);
            if (on) using (SolidBrush b = new SolidBrush(c)) g.FillRectangle(b, r.X, r.Y, r.Width, 4);
            using (Pen pen = new Pen(Color.FromArgb(60, 60, 68))) g.DrawRectangle(pen, r.X, r.Y, r.Width - 1, r.Height - 1);
            Color dim = Color.FromArgb(130, 130, 140);
            TextRenderer.DrawText(g, label, tiny, new Point(r.X + 3, r.Y + 6), dim);
            bool wide = r.Width > r.Height * 2;
            Rectangle tr = wide ? new Rectangle(r.X + 26, r.Y + 4, r.Width - 30, 20) : new Rectangle(r.X, r.Y + 28, r.Width, 22);
            TextRenderer.DrawText(g, title, mid, tr, on ? Color.White : dim, (wide ? 0 : TextFormatFlags.HorizontalCenter) | TextFormatFlags.EndEllipsis);
            Rectangle dr = wide ? new Rectangle(r.X + 26, r.Y + 24, r.Width - 30, 16) : new Rectangle(r.X, r.Y + 54, r.Width, 18);
            TextRenderer.DrawText(g, does, sm, dr, on ? Color.FromArgb(235, 235, 240) : dim, (wide ? 0 : TextFormatFlags.HorizontalCenter));
        }
        void DrawBank(Graphics g, Rectangle r, int b, bool on, bool drop, Font f)
        {
            using (Font sm = new Font("Segoe UI", 8f, FontStyle.Bold))
                ListRow(g, r, ((char)('A' + b)).ToString(), "BANK " + (char)('A' + b), "", Color.FromArgb(90, 90, 100), on, drop, true, f, sm);
        }
        // a MIDI CTRL knob / fader: its title (or CC number) large in its column's colour, what it sends
        void DrawMidiKey(Graphics g, Rectangle r, int kind, int i, Font big, Font mid, Font sm, Font tiny)
        {
            Helper h = ed.Model;
            int gi = EditorForm.G(kind, i);
            bool known = h.M.Known[gi], knob = kind == Proto.TK_KNOB;
            byte[] c = ed.EffCtl(gi);
            bool sel = ed.SelKind == kind && ed.SelIndex == i, drop = dropKind == kind && dropIndex == i;
            Color col = MidiColor(kind, i);
            using (GraphicsPath path = Round(r, 10)) {
                using (SolidBrush b = new SolidBrush(Color.FromArgb(34, 34, 40)))
                    g.FillPath(b, path);
                using (Pen pen = new Pen(sel ? Color.FromArgb(255, 210, 0) : drop ? Color.Cyan : Color.FromArgb(70, 70, 80), sel || drop ? 4 : 1.5f))
                    g.DrawPath(pen, path);
            }
            Brush dim = new SolidBrush(Color.FromArgb(150, 150, 160)), white = new SolidBrush(Color.FromArgb(235, 235, 240));
            g.DrawString((knob ? "K" + (i % 8 + 1) : "F" + (i % 4 + 1)), sm, white, r.X + 7, r.Y + 6);
            if (ed.CtlStaged(gi))
                g.FillEllipse(new SolidBrush(Color.FromArgb(255, 150, 0)), r.Right - 20, r.Y + 8, 10, 10);
            StringFormat ce = new StringFormat();
            ce.Alignment = StringAlignment.Center;
            if (!known) {
                g.DrawString("--", big, dim, new RectangleF(r.X, r.Y + r.Height / 2 - 22, r.Width, 30), ce);
                g.DrawString("connect the SMK", tiny, dim, new RectangleF(r.X, r.Bottom - 22, r.Width, 16), ce);
                return;
            }
            int mode = c[1] % 3, show = knob ? MidiCtl.Show(c) : 0;
            string t = MidiCtl.Title(c), main = t.Length > 0 ? t : "CC" + (knob && mode == MidiCtl.CW ? c[4] : c[0]);
            if (knob && show == MidiCtl.SHOW_TITLE) {             // (stage 2r) TITLE ONLY: as the SMK draws it
                using (SolidBrush b = new SolidBrush(col))
                    g.DrawString(main, main.Length > 6 ? mid : big, b, new RectangleF(r.X + 2, r.Y + r.Height / 2 - 18, r.Width - 4, 34), ce);
                g.DrawString("TITLE ONLY", tiny, dim, new RectangleF(r.X + 2, r.Bottom - 18, r.Width - 4, 14), ce);
                return;
            }
            if (knob && show == MidiCtl.SHOW_KNOB && mode == MidiCtl.CW) {   // ONE KNOB: an endless knob, no CW / CCW lines
                Rectangle a1 = new Rectangle(r.X + r.Width / 2 - 23, r.Y + 22, 46, 46);
                using (Pen p0 = new Pen(Color.FromArgb(60, 60, 68), 6), p1 = new Pen(col, 6)) {
                    g.DrawArc(p0, a1, 135, 270);
                    g.DrawArc(p1, a1, 250, 40);
                }
                using (SolidBrush b = new SolidBrush(t.Length > 0 ? col : Color.FromArgb(235, 235, 240)))
                    g.DrawString(main, t.Length > 6 ? mid : big, b, new RectangleF(r.X + 2, r.Y + 70, r.Width - 4, 30), ce);
                g.DrawString("ONE KNOB  ▶ CC" + c[4] + "  ◀ CC" + c[6], tiny, dim, new RectangleF(r.X + 2, r.Bottom - 22, r.Width - 4, 14), ce);
                return;
            }
            if (knob) {                                            // (an arc, as the SMK's knob cards)
                Rectangle a = new Rectangle(r.X + r.Width / 2 - 23, r.Y + 22, 46, 46);
                int kv = h.Val(gi);                               // (the value the SMK has: played or set by the DAW)
                using (Pen p0 = new Pen(Color.FromArgb(60, 60, 68), 6), p1 = new Pen(col, 6)) {
                    g.DrawArc(p0, a, 135, 270);
                    if (mode == MidiCtl.ABS && kv >= 0) { if (kv > 0) g.DrawArc(p1, a, 135, 270f * kv / 127f); }
                    else if (mode == MidiCtl.ABS) g.DrawArc(p1, a, 135, 135);
                    else if (mode == MidiCtl.REL) g.DrawArc(p1, a, 250, 40);
                    else { g.DrawArc(p1, a, 135, 30); g.DrawArc(p1, a, 375, 30); }
                }
                using (SolidBrush b = new SolidBrush(t.Length > 0 ? col : Color.FromArgb(235, 235, 240)))
                    g.DrawString(main, t.Length > 6 ? mid : big, b, new RectangleF(r.X + 2, r.Y + 70, r.Width - 4, 30), ce);
                if (mode == MidiCtl.CW) {                          // (two lines: they fit the tile)
                    string ch = MidiCtl.Ch(c) != 0 ? "  CH " + (MidiCtl.Ch(c) + 1) : "";
                    g.DrawString("\u25B6 CC" + c[4] + " = " + c[5] + ch, sm, white, new RectangleF(r.X + 2, r.Bottom - 38, r.Width - 4, 16), ce);
                    g.DrawString("\u25C0 CC" + c[6] + " = " + c[7], sm, white, new RectangleF(r.X + 2, r.Bottom - 22, r.Width - 4, 16), ce);
                } else
                    g.DrawString(MidiCtl.Does(c, true), sm, white, new RectangleF(r.X + 2, r.Bottom - 36, r.Width - 4, 16), ce);
                if (mode != MidiCtl.CW)
                    g.DrawString(MidiCtl.Step(c) != 0 ? "STEP FIXED" : "STEP DYNAMIC", tiny, dim, new RectangleF(r.X + 2, r.Bottom - 18, r.Width - 4, 14), ce);
                if (mode == MidiCtl.ABS && kv >= 0)
                    g.DrawString(kv.ToString(), tiny, white, new RectangleF(r.X + r.Width / 2 - 20, r.Y + 38, 40, 14), ce);
            } else {
                using (SolidBrush b = new SolidBrush(t.Length > 0 ? col : Color.FromArgb(235, 235, 240)))
                    g.DrawString(main, t.Length > 6 ? mid : big, b, new RectangleF(r.X + 2, r.Y + 30, r.Width - 4, 30), ce);
                Rectangle tr = new Rectangle(r.X + r.Width / 2 - 4, r.Y + 72, 8, 86);
                g.FillRectangle(new SolidBrush(Color.FromArgb(10, 10, 12)), tr);
                int fv = h.Val(gi);                               // (the fader's value: played or set by the DAW)
                int fy = fv < 0 ? tr.Bottom - 4 : tr.Bottom - 4 - (tr.Height - 4) * fv / 127;
                g.FillRectangle(new SolidBrush(col), tr.X - 10, fy, 28, 4);
                if (fv >= 0)
                    g.DrawString(fv.ToString(), tiny, white, tr.Right + 14, fy - 6);
                g.DrawString(MidiCtl.Does(c, false), sm, white, new RectangleF(r.X + 2, r.Bottom - 30, r.Width - 4, 16), ce);
            }
        }
        void DrawKey(Graphics g, Rectangle r, int kind, int i, string label, Color pc, Font big, Font mid, Font sm, Font tiny)
        {
            Helper h = ed.Model;
            PadEntry e = h.Entry(kind, i);
            string t = ed.EffTitle(kind, i);
            bool sel = ed.SelKind == kind && ed.SelIndex == i, set = e.Set, drop = dropKind == kind && dropIndex == i;
            using (GraphicsPath path = Round(r, 10)) {
                using (SolidBrush b = new SolidBrush(Color.FromArgb(34, 34, 40)))
                    g.FillPath(b, path);
                Image img = set ? ed.Thumb(kind, i) : null;
                if (img != null) {
                    Region old = g.Clip;
                    g.SetClip(path);
                    Rectangle ir = new Rectangle(r.X, r.Y, r.Width, r.Height * 55 / 100);
                    g.DrawImage(img, ir);
                    using (LinearGradientBrush fade = new LinearGradientBrush(new Rectangle(ir.X, ir.Y, ir.Width, ir.Height + 1),
                                                                               Color.FromArgb(40, 0, 0, 0), Color.FromArgb(230, 34, 34, 40), 90f))
                        g.FillRectangle(fade, ir);
                    g.Clip = old;
                }
                if (!set && t.Length == 0) {
                    using (Pen dash = new Pen(Color.FromArgb(70, 70, 80), 1.5f)) {
                        dash.DashStyle = DashStyle.Dash;
                        g.DrawPath(dash, path);
                    }
                }
                using (Pen pen = new Pen(sel ? Color.FromArgb(255, 210, 0) : drop ? Color.Cyan : set ? Color.FromArgb(70, 70, 80) : Color.Transparent,
                                         sel || drop ? 4 : 1.5f))
                    g.DrawPath(pen, path);
            }
            Brush dim = new SolidBrush(Color.FromArgb(150, 150, 160)), white = new SolidBrush(Color.FromArgb(235, 235, 240));
            g.DrawString(label, sm, set || t.Length > 0 ? white : dim, r.X + 7, r.Y + 6);
            if (set && e.Window) {
                Rectangle w = new Rectangle(r.Right - 22, r.Y + 6, 16, 15);
                g.FillRectangle(new SolidBrush(Color.FromArgb(255, 210, 0)), w);
                g.DrawString("W", sm, Brushes.Black, w.X + 1, w.Y);
            }
            if (ed.IsStaged(kind, i))
                g.FillEllipse(new SolidBrush(Color.FromArgb(255, 150, 0)), r.Right - (set && e.Window ? 38 : 20), r.Y + 8, 10, 10);
            StringFormat c = new StringFormat();
            c.Alignment = StringAlignment.Center;
            int beh = ed.EffBeh(kind, i) & 3;
            string bn = kind == Proto.TK_FX ? LibAction.FX_NAMES[beh] : LibAction.PAD_NAMES[beh];
            if (t.Length > 0) {
                Font f = t.Length > 9 && r.Width < 120 ? sm : t.Length > 11 ? mid : big;
                using (SolidBrush b = new SolidBrush(pc))
                    g.DrawString(t, f, b, new RectangleF(r.X + 4, r.Y + r.Height * 45 / 100, r.Width - 8, 50), c);
            } else if (!set) {
                g.DrawString("empty", sm, dim, new RectangleF(r.X, r.Y + r.Height / 2 - 8, r.Width, 20), c);
            }
            if (set || t.Length > 0)
                g.DrawString(bn, sm, set ? white : dim, new RectangleF(r.X + 2, r.Bottom - 38, r.Width - 4, 18), c);
            if (set)
                g.DrawString(e.Window ? e.DX + ", " + e.DY + "  " + Path.GetFileNameWithoutExtension(e.Exe) : e.X + ", " + e.Y, tiny, dim,
                             new RectangleF(r.X + 2, r.Bottom - 20, r.Width - 4, 16), c);
        }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            Focus();
            int kind, i;
            if (!Hit(e.Location, out kind, out i)) {
                ed.SelectKey(-1, -1, true);
                return;
            }
            if (kind == Proto.TK_PAGE) {
                ed.ShowPage(i, true);
                return;
            }
            if (kind == BANK_K || kind == BANK_F) {
                ed.ShowBank(kind == BANK_F, i);
                return;
            }
            ed.SelectKey(kind, i, true);
            downKind = kind;
            downIndex = i;
            downAt = e.Location;
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            if (e.Button == MouseButtons.Left && downIndex >= 0 &&
                (Math.Abs(e.X - downAt.X) > 6 || Math.Abs(e.Y - downAt.Y) > 6)) {
                int[] k = { downKind, downIndex };
                downIndex = -1;
                DoDragDrop(k, DragDropEffects.Move | DragDropEffects.Copy);
            }
        }
        protected override void OnMouseUp(MouseEventArgs e) { base.OnMouseUp(e); downIndex = -1; }
        protected override void OnDragOver(DragEventArgs e)
        {
            base.OnDragOver(e);
            int kind, i;
            Point p = PointToClient(new Point(e.X, e.Y));
            bool hit = Hit(p, out kind, out i);
            e.Effect = DragDropEffects.None;
            LibAction a = e.Data.GetData(typeof(LibAction)) as LibAction;
            int[] key = e.Data.GetData(typeof(int[])) as int[];
            if (hit && a != null && a.Check(kind) == null)
                e.Effect = DragDropEffects.Copy;
            else if (hit && key != null && key[0] == kind && key[1] != i)
                e.Effect = (e.KeyState & 8) != 0 ? DragDropEffects.Copy : DragDropEffects.Move;   // (Ctrl: copy)
            if (dropKind != (hit ? kind : -1) || dropIndex != (hit ? i : -1)) {
                dropKind = hit ? kind : -1;
                dropIndex = hit ? i : -1;
                Invalidate();
            }
        }
        protected override void OnDragLeave(EventArgs e)
        {
            base.OnDragLeave(e);
            dropKind = dropIndex = -1;
            Invalidate();
        }
        protected override void OnDragDrop(DragEventArgs e)
        {
            base.OnDragDrop(e);
            dropKind = dropIndex = -1;
            int kind, i;
            Point p = PointToClient(new Point(e.X, e.Y));
            string why = null;
            if (!Hit(p, out kind, out i)) {
                Invalidate();
                return;
            }
            LibAction a = e.Data.GetData(typeof(LibAction)) as LibAction;
            int[] key = e.Data.GetData(typeof(int[])) as int[];
            if (a != null)
                why = ed.Drop(a, kind, i);
            else if (key != null)
                why = key[0] != kind ? "a knob goes on a knob, a pad on a pad" : ed.DropKey(kind, key[1], i, (e.KeyState & 8) != 0);
            if (why != null)
                MessageBox.Show(this, "Not there: " + why + ".", EditorForm.APP, MessageBoxButtons.OK, MessageBoxIcon.Information);
            Invalidate();
        }
    }

    // ---- "Edit titles": the FX pages (a page name + 8 knob slots, laid out as the SMK's 2 x 4 cards) and the 16
    // pads; a preview of each as the SMK draws it (lines of 5, the page's / pad's colour). Save: kept + sent. ----
    class TitleEditor : Form
    {
        Helper h;
        string[] fx = new string[128], pads = new string[16], pages = new string[16];
        int page;
        ComboBox pick = new ComboBox();
        TextBox pageName = new TextBox();
        TextBox[] knob = new TextBox[8], pad = new TextBox[16];
        Label[] info = new Label[8];
        Panel[] kprev = new Panel[8], pprev = new Panel[16];
        bool loading;
        static readonly string[] BEH = { "SNAP UD", "SNAP LR", "SCRL UD", "SCRL LR" };

        static void Filter(object s, KeyPressEventArgs e)        // only what the SMK can show
        {
            char c = char.ToUpperInvariant(e.KeyChar);
            if (!char.IsControl(c) && Titles.ALLOWED.IndexOf(c) < 0)
                e.Handled = true;
        }
        static TextBox Box()
        {
            TextBox t = new TextBox();
            t.MaxLength = Titles.MAX;
            t.CharacterCasing = CharacterCasing.Upper;
            t.KeyPress += Filter;
            return t;
        }
        // a preview card: dark, the title's lines centred in colour, the small line under them
        static void DrawPreview(Graphics g, Rectangle r, string title, Color col, string small)
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
            using (SolidBrush bg = new SolidBrush(Color.FromArgb(28, 28, 32)))
                g.FillRectangle(bg, r);
            List<string> ln = Titles.Wrap(Titles.Clean(title));
            float fs = ln.Count <= 2 ? 12f : 9.5f;
            using (Font f = new Font("Segoe UI", fs, FontStyle.Bold, GraphicsUnit.Point))
            using (Font sf = new Font("Segoe UI", 7.5f, FontStyle.Bold, GraphicsUnit.Point))
            using (SolidBrush tb = new SolidBrush(col)) {
                StringFormat c = new StringFormat();
                c.Alignment = StringAlignment.Center;
                float lh = f.GetHeight(g), y = r.Top + 4 + (ln.Count == 1 ? lh * 0.5f : 0);
                foreach (string s in ln) {
                    g.DrawString(s, f, tb, new RectangleF(r.Left, y, r.Width, lh), c);
                    y += lh * 0.92f;
                }
                if (ln.Count == 0)
                    g.DrawString("-", f, Brushes.Gray, new RectangleF(r.Left, r.Top + 4 + lh * 0.5f, r.Width, lh), c);
                g.DrawString(small, sf, Brushes.Gainsboro, new RectangleF(r.Left, r.Bottom - sf.GetHeight(g) - 3,
                                                                          r.Width, sf.GetHeight(g) + 2), c);
            }
        }

        public TitleEditor(Helper helper)
        {
            h = helper;
            for (int i = 0; i < 128; i++) fx[i] = h.GetTitle(Proto.TK_FX, i);
            for (int i = 0; i < 16; i++) pads[i] = h.GetTitle(Proto.TK_PAD, i);
            for (int i = 0; i < 16; i++) pages[i] = h.GetTitle(Proto.TK_PAGE, i);
            Text = EditorForm.APP + " - Edit titles";
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = MinimizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(600, 470);
            TabControl tabs = new TabControl();
            tabs.SetBounds(8, 8, 584, 410);
            TabPage tf = new TabPage("FX pages"), tp = new TabPage("Pads");
            tabs.TabPages.Add(tf);
            tabs.TabPages.Add(tp);
            Controls.Add(tabs);

            Label pl = new Label();
            pl.Text = "Page (pad)";
            pl.SetBounds(10, 14, 70, 20);
            tf.Controls.Add(pl);
            for (int p = 1; p <= 16; p++)
                pick.Items.Add("Page " + p);
            pick.DropDownStyle = ComboBoxStyle.DropDownList;
            pick.SetBounds(82, 10, 90, 22);
            pick.SelectedIndexChanged += delegate { Store(); page = pick.SelectedIndex; ShowPage(page); };
            tf.Controls.Add(pick);
            Label nl = new Label();
            nl.Text = "Page name";
            nl.SetBounds(190, 14, 70, 20);
            tf.Controls.Add(nl);
            pageName = Box();
            pageName.SetBounds(262, 10, 160, 22);
            pageName.TextChanged += delegate { if (!loading) pages[page] = pageName.Text; };
            tf.Controls.Add(pageName);
            Label hint = new Label();
            hint.Text = "Up to 15: A-Z 0-9 space - + / . #   The SMK shows lines of 5.";
            hint.SetBounds(10, 40, 560, 18);
            hint.ForeColor = Color.DimGray;
            tf.Controls.Add(hint);
            for (int k = 0; k < 8; k++) {
                int x = 10 + (k % 4) * 140, y = 62 + (k / 4) * 160, kk = k;
                info[k] = new Label();
                info[k].SetBounds(x, y, 132, 18);
                tf.Controls.Add(info[k]);
                knob[k] = Box();
                knob[k].SetBounds(x, y + 20, 132, 22);
                knob[k].TextChanged += delegate { if (!loading) { fx[page * 8 + kk] = knob[kk].Text; kprev[kk].Invalidate(); } };
                tf.Controls.Add(knob[k]);
                kprev[k] = new Panel();
                kprev[k].SetBounds(x + 26, y + 48, 80, 104);
                kprev[k].Paint += delegate(object s, PaintEventArgs e) {
                    PadEntry en = h.F.Slot[page * 8 + kk];
                    DrawPreview(e.Graphics, ((Panel)s).ClientRectangle, knob[kk].Text, Titles.PadColor(page, true),
                                en.Set ? BEH[(int)en.Action & 3] : "-");
                };
                tf.Controls.Add(kprev[k]);
            }
            for (int i = 0; i < 16; i++) {
                int x = 10 + (i % 4) * 140, y = 10 + (i / 4) * 92, ii = i;
                Label l = new Label();
                l.Text = "Pad " + (i + 1) + (h.P.Pad[i].Set ? "" : "  (no spot)");
                l.SetBounds(x, y, 132, 18);
                tp.Controls.Add(l);
                pad[i] = Box();
                pad[i].SetBounds(x, y + 20, 80, 22);
                pad[i].Text = pads[i];
                pad[i].TextChanged += delegate { pads[ii] = pad[ii].Text; pprev[ii].Invalidate(); };
                tp.Controls.Add(pad[i]);
                pprev[i] = new Panel();
                pprev[i].SetBounds(x + 84, y + 20, 48, 64);
                pprev[i].Paint += delegate(object s, PaintEventArgs e) {
                    DrawPreview(e.Graphics, ((Panel)s).ClientRectangle, pad[ii].Text, Titles.PadColor(ii, true), "");
                };
                tp.Controls.Add(pprev[i]);
            }
            Button ok = new Button(), cancel = new Button();
            ok.Text = "Save and send to the SMK";
            ok.SetBounds(330, 428, 170, 32);
            ok.Click += delegate {
                Store();
                h.SetTitles(fx, pads, pages);
                DialogResult = DialogResult.OK;
                Close();
            };
            cancel.Text = "Cancel";
            cancel.SetBounds(508, 428, 84, 32);
            cancel.Click += delegate { Close(); };
            CancelButton = cancel;
            Controls.Add(ok);
            Controls.Add(cancel);
            Label keep = new Label();
            keep.Text = "A title stays until you type another one.";
            keep.SetBounds(10, 436, 300, 20);
            keep.ForeColor = Color.DimGray;
            Controls.Add(keep);
            pick.SelectedIndex = 0;
        }
        void Store()
        {
            for (int k = 0; k < 8; k++)
                fx[page * 8 + k] = knob[k].Text;
            pages[page] = pageName.Text;
        }
        void ShowPage(int p)
        {
            loading = true;
            pageName.Text = pages[p];
            pageName.BackColor = Color.FromArgb(28, 28, 32);
            pageName.ForeColor = Titles.PadColor(p, true);
            for (int k = 0; k < 8; k++) {
                PadEntry e = h.F.Slot[p * 8 + k];
                info[k].Text = "K" + (k + 1) + "   " + (e.Set ? BEH[(int)e.Action & 3] + (e.Window ? "  W" : "") : "no spot");
                knob[k].Text = fx[p * 8 + k];
                kprev[k].Invalidate();
            }
            loading = false;
        }
        public void Page(int p) { pick.SelectedIndex = p; }
        public static void Shot(Helper h, int p, string png)        // --titles-shot
        {
            using (TitleEditor f = new TitleEditor(h)) {
                f.Page(p);
                f.Show();
                Application.DoEvents();
                using (Bitmap b = new Bitmap(f.Width, f.Height)) {
                    f.DrawToBitmap(b, new Rectangle(0, 0, f.Width, f.Height));
                    b.Save(png, System.Drawing.Imaging.ImageFormat.Png);
                }
            }
        }
    }

    // ---- "Reset all saved coordinates": Pads only / FX pages only / Everything / Cancel ----
    static class ResetAsk
    {
        public static int Ask(IWin32Window owner) { bool c; return Ask(owner, out c); }
        public static int Ask(IWin32Window owner, out bool clearTitles)   // Helper.RESET_* or 0 (Cancel)
        {
            using (Form f = new Form()) {
                f.Text = "Reset all saved coordinates";
                f.FormBorderStyle = FormBorderStyle.FixedDialog;
                f.MinimizeBox = f.MaximizeBox = false;
                f.StartPosition = FormStartPosition.CenterScreen;
                f.ShowInTaskbar = owner == null;
                f.TopMost = owner == null;
                f.ClientSize = new Size(470, 146);
                CheckBox ct = new CheckBox();
                ct.Text = "Also clear their titles (else the titles are kept)";
                ct.SetBounds(12, 114, 446, 22);
                f.Controls.Add(ct);
                Label t = new Label();
                t.Text = "Delete all 16 pad spots and all FX page knob spots? A backup is kept.\r\n" +
                         "(Documents\\SMK37_Mouse\\backup; pad actions and modes go back to their defaults)";
                t.SetBounds(12, 12, 446, 44);
                f.Controls.Add(t);
                string[] n = { "Pads only", "FX pages only", "Everything", "Cancel" };
                int[] r = { Helper.RESET_PADS, Helper.RESET_FX, Helper.RESET_ALL, 0 };
                int pick = 0;
                for (int i = 0; i < 4; i++) {
                    Button b = new Button();
                    b.Text = n[i];
                    b.SetBounds(12 + i * 114, 72, 106, 32);
                    int v = r[i];
                    b.Click += delegate { pick = v; f.Close(); };
                    f.Controls.Add(b);
                    if (v == 0)
                        f.CancelButton = b;
                }
                f.ShowDialog(owner);
                clearTitles = ct.Checked;
                return pick;
            }
        }
    }

    // ---- the icon: a black rounded square, the ARBI red ring, a white mouse; the link state as a small dot ----
    static class Art
    {
        public static readonly int[] SIZES = { 16, 20, 24, 32, 40, 48, 64, 256 };
        static GraphicsPath Round(float x, float y, float w, float h, float r)
        {
            GraphicsPath p = new GraphicsPath();
            float d = r * 2;
            p.AddArc(x, y, d, d, 180, 90);
            p.AddArc(x + w - d, y, d, d, 270, 90);
            p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
            p.AddArc(x, y + h - d, d, d, 90, 90);
            p.CloseFigure();
            return p;
        }
        // state: -1 the app icon (no dot), 0 not linked (grey dot), 1 linked (green dot)
        public static Bitmap Draw(int s, int state)
        {
            Bitmap b = new Bitmap(s, s, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
            using (Graphics g = Graphics.FromImage(b)) {
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;     // (whole-number edges: on whole pixels)
                g.Clear(Color.Transparent);
                using (GraphicsPath bg = Round(0, 0, s, s, s * 0.22f))
                    g.FillPath(new SolidBrush(Color.FromArgb(20, 20, 22)), bg);
                float rw = Math.Max(1.25f, s * 0.085f), m = s * 0.1f + rw / 2;
                if (s <= 24) { rw = 2; m = s <= 20 ? 2 : 3; }               // (16..24 px: a 2 px ring on whole pixels)
                using (Pen ring = new Pen(Color.FromArgb(232, 28, 36), rw))
                    g.DrawEllipse(ring, m, m, s - 2 * m, s - 2 * m);
                // the mouse: a white body, the two buttons split by a dark line, a dark wheel slot
                float mw = (float)Math.Round(s * 0.34f), mh = (float)Math.Round(s * 0.48f);
                if (s <= 16) { mw = 6; mh = 8; } else if (s <= 24) { mw = 8; mh = 11; }
                float mx = (float)Math.Round((s - mw) / 2), my = (float)Math.Round((s - mh) / 2);
                using (GraphicsPath body = Round(mx, my, mw, mh, mw * 0.48f))
                    g.FillPath(Brushes.White, body);
                float lw = Math.Max(1f, s / 24f);
                using (Pen cut = new Pen(Color.FromArgb(20, 20, 22), lw)) {
                    float by = (float)Math.Round(my + mh * 0.42f) + (lw < 1.5f ? 0.5f : 0f);   // (1 px lines: mid-pixel)
                    float vx = (float)Math.Floor(s / 2f) + (lw < 1.5f && s % 2 == 0 ? -0.5f : 0f);
                    g.DrawLine(cut, mx, by, mx + mw, by);                 // the buttons' edge
                    g.DrawLine(cut, vx, my, vx, by);                      // between the buttons
                }
                if (state >= 0) {
                    float dd = Math.Max(6f, (float)Math.Round(s * 0.42f)), dx = s - dd, dy = s - dd;
                    g.FillEllipse(new SolidBrush(Color.FromArgb(20, 20, 22)), dx - 1, dy - 1, dd + 1, dd + 1);
                    g.FillEllipse(new SolidBrush(state > 0 ? Color.FromArgb(40, 210, 80) : Color.FromArgb(140, 140, 140)),
                                  dx, dy, dd - 1, dd - 1);
                }
            }
            return b;
        }
        // the overlay on the taskbar button: just the dot
        public static Bitmap Dot(int s, bool linked)
        {
            Bitmap b = new Bitmap(s, s, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
            using (Graphics g = Graphics.FromImage(b)) {
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.Clear(Color.Transparent);
                g.FillEllipse(new SolidBrush(Color.FromArgb(20, 20, 22)), 0, 0, s - 1, s - 1);
                g.FillEllipse(new SolidBrush(linked ? Color.FromArgb(40, 210, 80) : Color.FromArgb(140, 140, 140)),
                              1.5f, 1.5f, s - 4, s - 4);
            }
            return b;
        }
        // a .ico: 32-bit DIB images (256: PNG), every size of sizes
        public static byte[] Ico(int[] sizes, int state)
        {
            List<byte[]> img = new List<byte[]>();
            foreach (int s in sizes) {
                using (Bitmap b = Draw(s, state)) {
                    MemoryStream ms = new MemoryStream();
                    if (s >= 256) {
                        b.Save(ms, System.Drawing.Imaging.ImageFormat.Png);
                    } else {
                        BinaryWriter w = new BinaryWriter(ms);
                        int mask = (s + 31) / 32 * 4;
                        w.Write(40); w.Write(s); w.Write(s * 2); w.Write((short)1); w.Write((short)32);
                        w.Write(0); w.Write(s * s * 4 + mask * s); w.Write(0); w.Write(0); w.Write(0); w.Write(0);
                        for (int y = s - 1; y >= 0; y--)                    // bottom-up BGRA
                            for (int x = 0; x < s; x++) {
                                Color c = b.GetPixel(x, y);
                                w.Write(c.B); w.Write(c.G); w.Write(c.R); w.Write(c.A);
                            }
                        w.Write(new byte[mask * s]);                       // (the AND mask: alpha does it)
                        w.Flush();
                    }
                    img.Add(ms.ToArray());
                }
            }
            MemoryStream o = new MemoryStream();
            BinaryWriter h = new BinaryWriter(o);
            h.Write((short)0); h.Write((short)1); h.Write((short)img.Count);
            int off = 6 + 16 * img.Count;
            for (int i = 0; i < img.Count; i++) {
                int s = sizes[i];
                h.Write((byte)(s >= 256 ? 0 : s)); h.Write((byte)(s >= 256 ? 0 : s)); h.Write((byte)0); h.Write((byte)0);
                h.Write((short)1); h.Write((short)32); h.Write(img[i].Length); h.Write(off);
                off += img[i].Length;
            }
            foreach (byte[] d in img)
                h.Write(d);
            h.Flush();
            return o.ToArray();
        }
        public static Icon IconOf(int state, int size)
        {
            return new Icon(new MemoryStream(Ico(SIZES, state)), size, size);
        }
        public static Icon AppIcon() { return new Icon(new MemoryStream(Ico(SIZES, -1))); }
        public static Icon DotIcon(bool linked)
        {
            using (Bitmap b = Dot(16, linked))
                return Icon.FromHandle(b.GetHicon());
        }
    }

    // the taskbar button's overlay (the link dot): ITaskbarList3.SetOverlayIcon
    static class Taskbar
    {
        [ComImport, Guid("56FDF344-FD6D-11d0-958A-006097C9A090")] class CTaskbarList { }
        [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("ea1afb91-9e28-4b86-90e9-9e9f8a5eefaf")]
        interface ITaskbarList3
        {
            void HrInit();
            void AddTab(IntPtr h);
            void DeleteTab(IntPtr h);
            void ActivateTab(IntPtr h);
            void SetActiveAlt(IntPtr h);
            void MarkFullscreenWindow(IntPtr h, [MarshalAs(UnmanagedType.Bool)] bool f);
            void SetProgressValue(IntPtr h, ulong done, ulong total);
            void SetProgressState(IntPtr h, int flags);
            void RegisterTab(IntPtr tab, IntPtr main);
            void UnregisterTab(IntPtr tab);
            void SetTabOrder(IntPtr tab, IntPtr before);
            void SetTabActive(IntPtr tab, IntPtr main, uint r);
            void ThumbBarAddButtons(IntPtr h, uint n, IntPtr b);
            void ThumbBarUpdateButtons(IntPtr h, uint n, IntPtr b);
            void ThumbBarSetImageList(IntPtr h, IntPtr l);
            void SetOverlayIcon(IntPtr h, IntPtr icon, [MarshalAs(UnmanagedType.LPWStr)] string desc);
        }
        static ITaskbarList3 tb;
        public static void Overlay(IntPtr hwnd, Icon i, string desc)
        {
            try {
                if (tb == null) {
                    tb = (ITaskbarList3)new CTaskbarList();
                    tb.HrInit();
                }
                tb.SetOverlayIcon(hwnd, i == null ? IntPtr.Zero : i.Handle, desc);
            } catch (Exception) {
            }
        }
    }
    class HelperForm : Form
    {
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int RegisterWindowMessage(string s);
        static readonly int TBC = RegisterWindowMessage("TaskbarButtonCreated");
        public Action ButtonCreated;                               // (the overlay set again: Explorer restarted, ...)
        protected override void OnHandleCreated(EventArgs e)
        {
            base.OnHandleCreated(e);
            Shortcut.SetWindow(Handle);                            // (the taskbar button: our icon, pinnable)
        }
        protected override void WndProc(ref Message m)
        {
            if (m.Msg == TBC && ButtonCreated != null)
                ButtonCreated();
            base.WndProc(ref m);
        }
    }

    // ---- the window (its own taskbar button) and the tray icon ----
    class Tray : ApplicationContext
    {
        public const string SHOW_EVENT = "ArbiMouseHelper.ShowWindow";
        NotifyIcon icon = new NotifyIcon();
        Helper helper;
        HelperForm win = new HelperForm();
        Label lStatus = new Label(), lVer = new Label(), lPads = new Label(), lFx = new Label(), lPend = new Label();
        CheckBox cClip = new CheckBox(), cFocus = new CheckBox(), cStart = new CheckBox();
        MenuItem status = new MenuItem("..."), clip, focus;
        Icon on, off, dotOn, dotOff;
        Thread th;
        bool quitting;

        void SaveSettings()
        {
            try {
                helper.P.Save();
            } catch (Exception) {
            }
        }
        Label Add(Label l, int y, bool bold)
        {
            l.SetBounds(14, y, 400, 20);
            if (bold)
                l.Font = new Font(win.Font, FontStyle.Bold);
            win.Controls.Add(l);
            return l;
        }
        Button AddButton(string t, int x, int y, int w, EventHandler h)
        {
            Button b = new Button();
            b.Text = t;
            b.SetBounds(x, y, w, 30);
            b.Click += h;
            win.Controls.Add(b);
            return b;
        }

        public Tray() : this(true) { }
        public Tray(bool live)                                     // (live false: --window-shot, no link, no tray icon)
        {
            Pads p = new Pads(Pads.DefaultPath());
            try {
                p.Load();
            } catch (Exception) {
            }
            helper = new Helper(p);
            DeckPlugin.Install(helper);                             // (V2: the Deck's own plugin actions)
            helper.ProfileInit();                                   // (Profiles.cs: OPEN / NEXT / PREVIOUS PROFILE)
            try {
                helper.F.Load();
            } catch (Exception) {
            }
            int si = SystemInformation.SmallIconSize.Width;      // (the tray: this DPI's size, drawn sharp)
            on = Art.IconOf(1, si);
            off = Art.IconOf(0, si);
            dotOn = Art.DotIcon(true);
            dotOff = Art.DotIcon(false);

            // the window: starts minimised to the taskbar; X minimises it (Exit quits)
            win.Text = EditorForm.APP;
            win.ShowInTaskbar = false;                             // (SMK CTRL Deck: the editor is the window; this one stays hidden)
            win.FormBorderStyle = FormBorderStyle.FixedSingle;
            win.MaximizeBox = false;
            win.ClientSize = new Size(430, 336);
            win.StartPosition = FormStartPosition.CenterScreen;
            win.Icon = Art.AppIcon();                              // (all sizes: title bar, taskbar, Alt+Tab)
            win.ButtonCreated = delegate { Show(); };
            Add(lStatus, 12, true);
            Add(lVer, 34, false).Text = "Helper version " + Proto.VERSION + " (protocol)   " +
                                         Path.GetDirectoryName(helper.P.Path);
            Add(lPads, 56, false);
            Add(lFx, 78, false);
            Add(lPend, 100, false).ForeColor = Color.FromArgb(200, 120, 0);
            cClip.Text = "Snap: copy X,Y to the clipboard";
            cClip.SetBounds(14, 126, 400, 22);
            cClip.Checked = p.Clipboard;
            cClip.CheckedChanged += delegate { SetClip(cClip.Checked); };
            cFocus.Text = "Window pads / FX knobs: bring the window to the front";
            cFocus.SetBounds(14, 150, 400, 22);
            cFocus.Checked = p.FocusOnPress;
            cFocus.CheckedChanged += delegate { SetFocus(cFocus.Checked); };
            cStart.Text = "Start with Windows";
            cStart.SetBounds(14, 174, 400, 22);
            cStart.Checked = File.Exists(Shortcut.StartupLink());
            cStart.CheckedChanged += delegate { SetStartup(cStart.Checked); };
            win.Controls.Add(cClip);
            win.Controls.Add(cFocus);
            win.Controls.Add(cStart);
            AddButton("Open pads folder", 14, 210, 130, delegate { OpenFolder(); });
            AddButton("Reset all saved coordinates...", 150, 210, 190, delegate { Reset(win); });
            AddButton("Exit", 346, 210, 70, delegate { Quit(); });
            AddButton("Open editor...", 14, 246, 130, delegate { OpenEditor(); });
            Label hint = new Label();
            hint.Text = "Closing this window keeps the helper running (taskbar and tray). Exit stops it.";
            hint.SetBounds(14, 288, 410, 36);
            hint.ForeColor = Color.Gray;
            win.Controls.Add(hint);
            win.FormClosing += delegate(object s, FormClosingEventArgs e) {
                if (!quitting && e.CloseReason == CloseReason.UserClosing) {
                    e.Cancel = true;
                    win.WindowState = FormWindowState.Minimized;
                }
            };
            IntPtr wh = win.Handle;                                // (its handle: BeginInvoke from the link thread; never shown)

            helper.Clip = delegate(string s) {
                win.BeginInvoke((MethodInvoker)delegate {
                    try {
                        Clipboard.SetText(s);
                    } catch (Exception) {
                    }
                });
            };
            helper.Changed = delegate {
                try {
                    win.BeginInvoke((MethodInvoker)Show);
                } catch (Exception) {
                }
            };

            // the tray menu: the same
            status.Enabled = false;
            clip = new MenuItem("Snap: copy X,Y to the clipboard", delegate { SetClip(!helper.P.Clipboard); });
            clip.Checked = p.Clipboard;
            focus = new MenuItem("Window pads / FX knobs: bring the window to the front",
                                 delegate { SetFocus(!helper.P.FocusOnPress); });
            focus.Checked = p.FocusOnPress;
            MenuItem open = new MenuItem("Open " + EditorForm.APP, delegate { OpenEditor(); });
            open.DefaultItem = true;
            icon.ContextMenu = new ContextMenu(new MenuItem[] {
                status, open, new MenuItem("-"), clip, focus,
                new MenuItem("Open the pads folder", delegate { OpenFolder(); }),
                new MenuItem("Reset all saved coordinates...", delegate { Reset(null); }),
                new MenuItem("-"),
                new MenuItem("Exit", delegate { Quit(); }),
            });
            icon.DoubleClick += delegate { ShowWindow(); };
            icon.Visible = live;
            Show();
            if (!live)
                return;

            // a second start: this window shown
            th = new Thread(delegate() {
                try {
                    using (EventWaitHandle ev = new EventWaitHandle(false, EventResetMode.AutoReset, SHOW_EVENT)) {
                        while (!quitting)
                            if (ev.WaitOne(500))
                                win.BeginInvoke((MethodInvoker)ShowWindow);
                    }
                } catch (Exception) {
                }
            });
            th.IsBackground = true;
            th.Start();
            helper.Grab = Helper.ScreenGrab;                       // (the editor's keys: a picture of each saved spot)
            ThreadPool.QueueUserWorkItem(delegate {                // (Windows 11: the tray icon kept visible)
                Thread.Sleep(3000);
                Program.Log("tray icon promoted: " + Shortcut.PromoteTray());
            });
            try {
                icon.ShowBalloonTip(4000, EditorForm.APP, "Running. Double-click the tray icon: the editor.", ToolTipIcon.Info);
            } catch (Exception) {
            }
            Thread lt = new Thread(helper.Run);
            lt.IsBackground = true;
            lt.Start();
            relay = new Relay();                                   // (PORTS: off unless Arbi switched it on)
            relay.Set(EditorForm.RelaySaved(helper));
            fm1 = new Fm1Link();                                   // (FM1 REMOTE: by itself, unless switched off in PORTS)
            fm1.Set(EditorForm.Fm1Saved(helper));
            OpenEditor(true);                                      // (starts minimised to the taskbar, as the small window did)
        }
        Relay relay;
        Fm1Link fm1;
        public void Shot(string png)                               // --window-shot: GLOBAL > HELPER (the small window's place)
        {
            OpenEditor();
            editor.NoHook = true;
            editor.SetTab(EditorForm.TAB_GLOBAL);
            editor.ShowSec(1);
            Application.DoEvents();
            using (Bitmap b = new Bitmap(editor.Width, editor.Height)) {
                editor.DrawToBitmap(b, new Rectangle(0, 0, editor.Width, editor.Height));
                b.Save(png, System.Drawing.Imaging.ImageFormat.Png);
            }
            Quit();
        }
        void SetClip(bool v)
        {
            helper.P.Clipboard = v;
            clip.Checked = v;
            if (cClip.Checked != v)
                cClip.Checked = v;
            SaveSettings();
        }
        void SetFocus(bool v)
        {
            helper.P.FocusOnPress = v;
            focus.Checked = v;
            if (cFocus.Checked != v)
                cFocus.Checked = v;
            SaveSettings();
        }
        void SetStartup(bool v)
        {
            try {
                string l = Shortcut.StartupLink();
                if (v)
                    Shortcut.Make(l, "");
                else if (File.Exists(l))
                    File.Delete(l);
            } catch (Exception ex) {
                MessageBox.Show(editor != null ? (IWin32Window)editor : win, "Start with Windows: " + ex.Message, EditorForm.APP);
            }
            cStart.Checked = File.Exists(Shortcut.StartupLink());
        }
        void OpenFolder()
        {
            string d = Path.GetDirectoryName(helper.P.Path);
            if (!Directory.Exists(d))
                Directory.CreateDirectory(d);
            System.Diagnostics.Process.Start("explorer.exe", "\"" + d + "\"");
        }
        void Reset(IWin32Window owner)
        {
            bool clearTitles;
            int what = ResetAsk.Ask(owner, out clearTitles);
            if (what == 0)
                return;
            string d;
            try {
                d = helper.ResetAll(what, clearTitles);
            } catch (Exception ex) {
                MessageBox.Show(owner, "Not reset: " + ex.Message, EditorForm.APP);
                return;
            }
            Show();
            MessageBox.Show(owner, (what == Helper.RESET_ALL ? "All pad and FX page spots" : what == Helper.RESET_PADS ?
                                    "All pad spots" : "All FX page knob spots") + " deleted.\r\nBackup: " + d + "\r\n" +
                                   (helper.Online ? "The SMK-37 is told now." : "The SMK-37 is told when it connects."),
                            EditorForm.APP);
        }
        EditorForm editor;
        void OpenEditor() { OpenEditor(false); }
        void OpenEditor(bool minimised)
        {
            if (editor == null || editor.IsDisposed) {
                editor = new EditorForm(helper);
                editor.FormClosed += delegate { editor = null; };
                editor.OnClip = SetClip;
                editor.OnFocus = SetFocus;
                editor.OnStartup = SetStartup;
                editor.StartupOn = delegate { return File.Exists(Shortcut.StartupLink()); };
                editor.OnFolder = OpenFolder;
                editor.OnReset = delegate { Reset(editor); };
                editor.OnExit = Quit;
                editor.Rel = relay;
                editor.Fm1 = fm1;
                editor.Shown += delegate { Show(); };
                if (minimised)
                    editor.WindowState = FormWindowState.Minimized;
            }
            editor.Show();
            if (minimised)
                return;
            if (editor.WindowState == FormWindowState.Minimized)
                editor.WindowState = FormWindowState.Normal;
            editor.Activate();
        }
        void EditTitles(IWin32Window owner)
        {
            using (TitleEditor f = new TitleEditor(helper))
                f.ShowDialog(owner);
            Show();
        }
        void ShowWindow() { OpenEditor(); }                        // (SMK CTRL Deck: the editor is the window)
        void Show()
        {
            string s = helper.Status;
            status.Text = s;
            icon.Icon = helper.Connected ? on : off;
            if (editor != null && !editor.IsDisposed && editor.IsHandleCreated) {
                Taskbar.Overlay(editor.Handle, helper.Connected ? dotOn : dotOff,     // the taskbar button: a green / grey dot
                                helper.Connected ? "SMK-37 linked" : "SMK-37 not linked");
                editor.Text = EditorForm.APP + (helper.Connected ? " - SMK-37 linked" : " - not linked");
            }
            string t = EditorForm.APP + ": " + s;
            icon.Text = t.Length > 63 ? t.Substring(0, 63) : t;
            lStatus.Text = s;
            lStatus.ForeColor = helper.Connected ? Color.FromArgb(20, 140, 50) : Color.DimGray;
            lPads.Text = "Pads saved: " + helper.PadCount() + " of 16";
            lFx.Text = "FX page knob spots saved: " + helper.FxCount() + " of 128 (16 pages x 8)";
            lPend.Text = helper.P.PendingReset != 0 ? "A reset waits for the SMK-37 to connect." : "";
        }
        void Quit()
        {
            quitting = true;
            Program.Log("Exit chosen");
            helper.Stop();
            if (relay != null) relay.Dispose();
            if (fm1 != null) fm1.Dispose();
            icon.Visible = false;
            if (editor != null && !editor.IsDisposed) editor.Close();
            win.Close();
            ExitThread();
        }
    }

    // ---- the tests: a fake desktop ----
    class FakeWindows : IWindows
    {
        public List<WinInfo> L = new List<WinInfo>();
        public WinInfo Fg;
        public int Focused, Restored;
        public WinInfo Foreground() { return Fg; }
        public WinInfo AtPoint(int x, int y)
        {
            foreach (WinInfo w in L)
                if (!w.Minimized && w.Contains(x, y))
                    return w;
            return null;
        }
        public List<WinInfo> All() { return new List<WinInfo>(L); }
        public WinInfo Refresh(WinInfo w) { return L.Contains(w) ? w : null; }
        public void Restore(WinInfo w) { w.Minimized = false; Restored++; }
        public void Focus(WinInfo w) { Fg = w; Focused++; }
        public static WinInfo W(int h, string exe, string title, string cls, int l, int t, int r, int b)
        {
            WinInfo w = new WinInfo();
            w.H = new IntPtr(h);
            w.Exe = exe; w.Title = title; w.Class = cls;
            w.L = l; w.T = t; w.R = r; w.B = b;
            return w;
        }
    }

    class FakePointer : IPointer
    {
        public int X = 500, Y = 400;
        public List<string> Log = new List<string>();
        public void Get(out int x, out int y) { x = X; y = Y; Log.Add("get"); }
        public void Set(int x, int y) { X = x; Y = y; Log.Add("set " + x + "," + y); }
        public void Input(uint flags, int dx, int dy, int data)
        {
            if (flags == Native.MOVE) { X += dx; Y += dy; Log.Add("move " + dx + "," + dy); }
            else if (flags == Native.LEFTDOWN) Log.Add("down");
            else if (flags == Native.LEFTUP) Log.Add("up");
            else if (flags == Native.WHEEL) Log.Add("wheel " + data);
            else if (flags == Native.HWHEEL) Log.Add("hwheel " + data);
            else Log.Add("input " + flags);
        }
        public string Take() { string s = string.Join("; ", Log.ToArray()); Log.Clear(); return s; }
    }

    static class Program
    {
        static int fails;
        static void Check(bool ok, string what)
        {
            Console.WriteLine((ok ? "PASS  " : "FAIL  ") + what);
            if (!ok)
                fails++;
        }

        static int SelfTest()
        {
            fails = 0;
            string dir = Path.Combine(Path.GetTempPath(), "arbi-mouse-helper-selftest-" + Environment.TickCount);
            string ini = Path.Combine(dir, "SMK37_Mouse", "pads.ini");
            try {
                // the ini: both modes
                Pads a = new Pads(ini);
                a.Clipboard = false;
                a.FocusOnPress = false;
                a.Pad[0].Set = true; a.Pad[0].X = -1280; a.Pad[0].Y = 200; a.Pad[0].Action = PadAction.Click;
                a.Pad[15].Set = true; a.Pad[15].X = 3000; a.Pad[15].Y = 1500; a.Pad[15].Action = PadAction.DoubleClick;
                a.Pad[5].Action = PadAction.RightClick;            // (no position: not written)
                PadEntry w0 = a.Pad[7];
                w0.Set = true; w0.Window = true; w0.DX = 412; w0.DY = 96; w0.Exe = "Ableton Live 12 Suite.exe";
                w0.Title = "Serum/Serum (Inst 1)"; w0.Class = "AbletonVstPlugClass"; w0.Action = PadAction.RightClick;
                a.Save();
                Check(File.Exists(ini), "pads.ini written, its folder made");
                Pads b = new Pads(ini);
                b.Load();
                Check(!b.Clipboard && !b.FocusOnPress, "Settings Clipboard=0 FocusOnPress=0 read back");
                Check(b.Pad[0].Set && !b.Pad[0].Window && b.Pad[0].X == -1280 && b.Pad[0].Y == 200 &&
                      b.Pad[0].Action == PadAction.Click, "Pad1 ABSOLUTE X -1280 (a monitor on the left) Y 200 CLICK");
                PadEntry w1 = b.Pad[7];
                Check(w1.Set && w1.Window && w1.DX == 412 && w1.DY == 96 && w1.Exe == w0.Exe && w1.Title == w0.Title &&
                      w1.Class == w0.Class && w1.Action == PadAction.RightClick, "Pad8 WINDOW: DX DY Exe Title Class read back");
                Check(b.Pad[15].Set && b.Pad[15].Action == PadAction.DoubleClick, "Pad16 DOUBLE_CLICK");
                Check(!b.Pad[5].Set && b.Mask() == 0x8081, "only the pads with a position (mask 0x8081)");
                b.Pad[0].X = 10; b.Save();                         // a pad replaced only when re-saved
                Pads c = new Pads(ini);
                c.Load();
                Check(c.Pad[0].X == 10 && c.Pad[15].X == 3000 && c.Pad[7].DX == 412, "re-saving one pad keeps the others");
                File.WriteAllText(ini, "; an ini from the first helper (no Mode)\r\n[Pad2]\r\nX = 5\r\nY=6\r\naction = right click\r\n" +
                                       "[Pad3]\r\nX=1\r\n[Pad4]\r\nMode=WINDOW\r\nDX=3\r\nDY=4\r\n[Junk]\r\nX=9\r\n");
                c.Load();
                Check(c.Pad[1].Set && !c.Pad[1].Window && c.Pad[1].X == 5 && c.Pad[1].Action == PadAction.RightClick &&
                      c.Clipboard && c.FocusOnPress, "an old entry (no Mode): ABSOLUTE; settings default on");
                Check(!c.Pad[2].Set && !c.Pad[3].Set && c.Mask() == 0x0002,
                      "no Y: not set; a WINDOW entry without Exe: not set; unknown sections ignored");

                // the protocol
                byte[] map = Proto.Map(7, b);
                Check(map[0] == 0x80 && map[1] == 7 && map[2] == 0x81 && map[3] == 0x80 && map[4] == 1 && map[19] == 3 &&
                      map[11] == (0x80 | 2) && map[9] == 0 && map.Length == 64, "MAP report: mask LE, 16 actions, WINDOW bit");
                byte[] mv = new byte[64];
                mv[0] = Proto.MOVE; mv[2] = 0xFF; mv[3] = 0xFF; mv[4] = 0x03; mv[5] = 0x00;
                int dx, dy;
                Proto.Move(mv, out dx, out dy);
                Check(dx == -1 && dy == 3, "MOVE report: int16 LE, negative");
                mv[2] = 0x01; mv[3] = 0x80; mv[4] = 0xFF; mv[5] = 0x7F;
                Proto.Move(mv, out dx, out dy);
                Check(dx == -32767 && dy == 32767, "MOVE report: the limits");
                byte[] r = Proto.Msg(Proto.PAD_RESULT, 9, 4, Proto.PAD_GO, 0, Proto.WHY_NO_WINDOW);
                Check(r[0] == 0x91 && r[2] == 4 && r[3] == 0x20 && r[4] == 0 && r[5] == 2, "PAD_RESULT report with its reason");
                Check(Pads.ParseAction("2") == PadAction.RightClick && Pads.ParseAction("bogus") == PadAction.Hover,
                      "actions by number; unknown: HOVER");
                Check(Marshal.SizeOf(typeof(Native.INPUT)) == (IntPtr.Size == 8 ? 40 : 28), "SendInput INPUT size");

                // the FX pages: fxpages.ini both modes; a knob turned: remember, go, press, drag, release, back
                {
                    string fxi = Path.Combine(dir, "SMK37_Mouse", "fxpages.ini");
                    FxPages fa = new FxPages(fxi);
                    fa.Slot[0].Set = true; fa.Slot[0].X = -300; fa.Slot[0].Y = 250; fa.Slot[0].Action = (PadAction)FxBeh.SnapH;
                    PadEntry fw = fa.Slot[127];
                    fw.Set = true; fw.Window = true; fw.DX = 40; fw.DY = 60; fw.Exe = "Live.exe"; fw.Title = "Serum/Serum (Inst 1)";
                    fw.Class = "AbletonVstPlugClass"; fw.Action = (PadAction)FxBeh.ScrollV;
                    fa.Save();
                    FxPages fb = new FxPages(fxi);
                    fb.Load();
                    Check(fb.Slot[0].Set && !fb.Slot[0].Window && fb.Slot[0].X == -300 && (int)fb.Slot[0].Action == 1 &&
                          File.ReadAllText(fxi).Contains("[Page1_K1]") && File.ReadAllText(fxi).Contains("Behaviour=DRAG_SNAP_H"),
                          "fxpages.ini: [Page1_K1] ABSOLUTE, DRAG_SNAP_H read back");
                    Check(fb.Slot[127].Set && fb.Slot[127].Window && fb.Slot[127].DX == 40 && fb.Slot[127].Exe == "Live.exe" &&
                          (int)fb.Slot[127].Action == 2 && File.ReadAllText(fxi).Contains("[Page16_K8]"),
                          "fxpages.ini: [Page16_K8] WINDOW, SCROLL_V read back");
                    Check(fb.Mask(0, false) == 1 && fb.Mask(15, false) == 0x80 && fb.Mask(15, true) == 0x80 && fb.Mask(0, true) == 0,
                          "FX map: set / WINDOW masks per page");
                    byte[] fm = Proto.FxMap(1, fb);
                    Check(fm[0] == 0x83 && fm[2] == 1 && fm[17] == 0x80 && fm[18] == 0 && fm[33] == 0x80, "FX_MAP report");
                    Check(FxPages.ParseBeh("scroll h") == 3 && FxPages.ParseBeh("x") == 0, "behaviour names; unknown: DRAG_SNAP_V");

                    FakeWindows fwn = new FakeWindows();
                    WinInfo sw = FakeWindows.W(9, "Live.exe", "Serum/Serum (Inst 1)", "AbletonVstPlugClass", 1000, 200, 1800, 800);
                    fwn.L.Add(sw);
                    fwn.Fg = sw;
                    FakePointer fp = new FakePointer();
                    List<byte[]> out1 = new List<byte[]>();
                    Helper hx = new Helper(new Pads(Path.Combine(dir, "p2.ini")), fb);
                    hx.Win = fwn; hx.Ptr = fp; hx.P.FocusOnPress = false;
                    hx.Sent = delegate(byte[] b2) { out1.Add(b2); };
                    hx.Handle(Proto.Msg(Proto.FX_BEGIN, 0, 0, (byte)FxBeh.SnapH));
                    hx.Handle(Proto.Msg(Proto.MOVE, 0, 5, 0, 0, 0));
                    hx.Handle(Proto.Msg(Proto.MOVE, 0, 3, 0, 0, 0));
                    hx.Handle(Proto.Msg(Proto.SNAP_END, 0));
                    string lg = fp.Take();
                    Check(lg == "set -300,250; down; move 5,0; move 3,0; up; set -300,250",
                          "FX drag snap: go, press, drag, release, snap to the saved spot (" + lg + ")");
                    Check(out1.Count == 1 && out1[0][0] == Proto.FX_RESULT && out1[0][2] == 0 && out1[0][4] == 1, "FX_BEGIN acked");
                    hx.Handle(Proto.Msg(Proto.FX_BEGIN, 0, 127, (byte)FxBeh.ScrollV));
                    hx.Handle(Proto.Msg(Proto.WHEEL, 0, 2, 0, 0, 0));
                    hx.Handle(Proto.Msg(Proto.WHEEL, 0, 0, 0, 0xFF, 0xFF));
                    hx.Handle(Proto.Msg(Proto.SNAP_END, 0));
                    lg = fp.Take();
                    Check(lg == "set 1040,260; wheel 240; hwheel -120; set 1040,260",
                          "FX scroll in a WINDOW slot: no button, the wheels, stays on the spot (" + lg + ")");
                    sw.L += 100; sw.R += 100; sw.T += 50; sw.B += 50;   // (the window moved: the spot moves with it)
                    hx.Handle(Proto.Msg(Proto.FX_BEGIN, 0, 127, (byte)FxBeh.SnapV));
                    hx.Handle(Proto.Msg(Proto.MOVE, 0, 0, 0, 0xFE, 0xFF));
                    hx.Handle(Proto.Msg(Proto.SNAP_END, 0));
                    lg = fp.Take();
                    Check(lg == "set 1140,310; down; move 0,-2; up; set 1140,310",
                          "FX drag in a moved window: from and back to the window's top-left + offset (" + lg + ")");
                    out1.Clear();
                    hx.Handle(Proto.Msg(Proto.FX_BEGIN, 0, 5, 0));
                    Check(fp.Take() == "" && out1.Count == 1 && out1[0][4] == 0 && out1[0][5] == Proto.WHY_NOT_SET,
                          "FX slot not set: nothing done, NOT SET");
                    fwn.L.Clear();
                    out1.Clear();
                    hx.Handle(Proto.Msg(Proto.FX_BEGIN, 0, 127, 0));
                    Check(fp.Take() == "" && out1[0][5] == Proto.WHY_NO_WINDOW, "FX WINDOW slot, window gone: WINDOW NOT FOUND");
                    fwn.L.Add(sw);
                    out1.Clear();
                    fp.X = 1100; fp.Y = 300;                       // (the window at 1100,250 now: moved above)
                    hx.Handle(Proto.Msg(Proto.FX_SAVE, 0, 9, (byte)(Proto.WIN | 2)));
                    Check(fb.Slot[9].Set && fb.Slot[9].Window && fb.Slot[9].DX == 0 && fb.Slot[9].DY == 50 &&
                          (int)fb.Slot[9].Action == 2 && out1.Count == 2 && out1[0][0] == Proto.FX_RESULT && out1[0][4] == 1 &&
                          out1[1][0] == Proto.FX_MAP && out1[1][3] == 0x02 && out1[1][19] == 0x02,
                          "FX_SAVE page 2 K2 WINDOW: saved, result, map");
                    hx.Handle(Proto.Msg(Proto.FX_BEH, 0, 9, 3));
                    Check((int)fb.Slot[9].Action == 3, "FX_BEH: the behaviour kept in the ini");
                    out1.Clear();
                    hx.Handle(Proto.Msg(Proto.FX_CLEAR, 0, 9));
                    Check(!fb.Slot[9].Set && out1[0][4] == 1 && out1[1][0] == Proto.FX_MAP && out1[1][3] == 0, "FX_CLEAR");
                    fp.Take();
                    hx.Handle(Proto.Msg(Proto.MOVE, 0, 5, 0, 0, 0));
                    Check(fp.Take() == "", "a stray MOVE outside a snap: ignored");
                }

                // the volume: the SMK's percent <-> Windows' scalar, steps clamped
                Check(Vol.ToScalar(42) == 0.42f && Vol.ToScalar(-5) == 0f && Vol.ToScalar(130) == 1f, "volume: percent -> scalar, clamped");
                Check(Vol.FromScalar(0.426f) == 43 && Vol.FromScalar(0.004f) == 0 && Vol.FromScalar(1.5f) == 100, "volume: scalar -> percent");
                Check(Vol.Step(99, 5) == 100 && Vol.Step(1, -3) == 0 && Vol.Step(50, -1) == 49, "volume: relative steps clamped 0..100");
                {
                    int o = Vol.Get(Proto.VOL_OUT), i = Vol.Get(Proto.VOL_IN);   // (read only: nothing changed)
                    Check(o >= -1 && o <= 100 && i >= -1 && i <= 100, "Core Audio read: output " + o + "%, input " +
                          (i < 0 ? "none" : i + "%") + " (nothing set)");
                }
                byte[] vm = Proto.Msg(Proto.VOL, 3, Proto.VOL_IN, 63);
                Check(vm[0] == 0x82 && vm[2] == 1 && vm[3] == 63, "VOL report");

                // finding the window again
                FakeWindows f = new FakeWindows();
                WinInfo daw = FakeWindows.W(1, "Live.exe", "My Song - Ableton Live", "Ableton Live Window Class", -1920, 0, 0, 1080);
                WinInfo s1 = FakeWindows.W(2, "Live.exe", "Serum/Serum (Inst 1)", "AbletonVstPlugClass", 100, 100, 900, 700);
                WinInfo s2 = FakeWindows.W(3, "Live.exe", "Serum/Serum (Inst 2)", "AbletonVstPlugClass", 200, 150, 1000, 750);
                WinInfo pro = FakeWindows.W(4, "Live.exe", "Pro-Q 3 (EQ)", "AbletonVstPlugClass", 50, 60, 650, 460);
                WinInfo note = FakeWindows.W(5, "notepad.exe", "Serum/Serum (Inst 1)", "Notepad", 0, 0, 500, 500);
                f.L.AddRange(new WinInfo[] { note, s2, s1, pro, daw });
                f.Fg = daw;
                PadEntry e = new PadEntry();
                e.Set = true; e.Window = true; e.Exe = "live.exe"; e.Title = "Serum/Serum (Inst 1)"; e.Class = "AbletonVstPlugClass";
                Check(Pick.Find(e, f.All(), f.Fg) == s1, "1) same exe (any case) + exact title (not notepad's)");
                e.Title = "Serum/Serum (Inst 7)";
                Check(Pick.TitleBase(e.Title) == "Serum/Serum", "the title start: before ' ('");
                f.Fg = s2;
                Check(Pick.Find(e, f.All(), f.Fg) == s2, "2) same exe + class + title start: the one in front first");
                e.Title = "Pro-Q 3 (Master)";
                Check(Pick.Find(e, f.All(), daw) == pro, "2) a plugin moved to another track: found by its title start");
                e.Title = "Renamed"; e.Class = "Ableton Live Window Class";
                Check(Pick.Find(e, f.All(), null) == daw, "3) same exe + class, the only one: found");
                e.Class = "AbletonVstPlugClass";
                Check(Pick.Find(e, f.All(), null) == null, "3) same exe + class but three of them: not guessed");
                e.Exe = "Bitwig.exe"; e.Title = "Serum/Serum (Inst 1)";
                Check(Pick.Find(e, f.All(), null) == null, "another program: not found");

                // offsets: saved in a window, the window moves (to a monitor on the left / above), the same spot
                PadEntry p = new PadEntry();
                p.Set = true;
                Pick.SetWindow(p, s1, 512, 300);
                Check(p.DX == 412 && p.DY == 200 && p.Exe == "Live.exe", "saved: the offset from the frame's top-left");
                int x, y;
                s1.L = -1700; s1.T = -900; s1.R = -900; s1.B = -300;
                Check(Pick.Target(p, s1, out x, out y) && x == -1288 && y == -700, "moved to x -1700 y -900: the target follows");
                s1.R = s1.L + 300;
                Check(!Pick.Target(p, s1, out x, out y), "resized smaller than the offset: OUTSIDE WINDOW");
                s1.R = s1.L + 413;
                Check(Pick.Target(p, s1, out x, out y), "one pixel inside: still in");
                // 150 %: physical pixels both ways (per-monitor DPI aware), the offset scales with the window
                s1.L = 3840; s1.T = 0; s1.R = 3840 + 1200; s1.B = 900;
                Check(Pick.Target(p, s1, out x, out y) && x == 4252 && y == 200, "a 4K monitor on the right: physical pixels");

                // the helper: a minimised window restored and brought forward; not found: no click
                Helper h = new Helper(new Pads(Path.Combine(dir, "x.ini")));
                h.Win = f;
                s1.L = 100; s1.T = 100; s1.R = 900; s1.B = 700;
                s1.Minimized = true;
                f.Fg = daw;
                PadEntry q = new PadEntry();
                q.Set = true; q.Window = true; q.DX = 10; q.DY = 20; q.Exe = "Live.exe"; q.Title = s1.Title; q.Class = s1.Class;
                Check(h.PadTarget(q, out x, out y) == Proto.WHY_NONE && x == 110 && y == 120 && f.Restored == 1 &&
                      f.Fg == s1 && !s1.Minimized, "pressed: minimised window restored, focused, target = top-left + offset");
                h.P.FocusOnPress = false;
                f.Fg = daw;
                Check(h.PadTarget(q, out x, out y) == Proto.WHY_NONE && f.Fg == daw, "FOCUS ON PRESS off: not brought forward");
                q.Exe = "gone.exe";
                Check(h.PadTarget(q, out x, out y) == Proto.WHY_NO_WINDOW, "the window gone: WINDOW NOT FOUND");
                q.Exe = "Live.exe"; q.DX = 5000;
                Check(h.PadTarget(q, out x, out y) == Proto.WHY_OUTSIDE, "the window smaller now: OUTSIDE WINDOW");
                q.Set = false;
                Check(h.PadTarget(q, out x, out y) == Proto.WHY_NOT_SET, "no position: NOT SET");

                // a mode change on a saved pad: converted on the same spot, or "resave"
                PadEntry k = new PadEntry();
                k.Set = true; k.X = 700; k.Y = 400;              // (inside Serum 2 and 1; Serum 2 on top)
                Check(Pick.Convert(k, true, f) && k.Window && k.DX == 500 && k.DY == 250 && k.Title == s2.Title,
                      "ABSOLUTE -> WINDOW: the window at that point (the top one), offset kept");
                s2.L += 50; s2.T += 50; s2.R += 50; s2.B += 50;
                Check(Pick.Convert(k, false, f) && !k.Window && k.X == 750 && k.Y == 450,
                      "WINDOW -> ABSOLUTE: from where the window is now");
                k.X = 5000; k.Y = 5000;
                Check(!Pick.Convert(k, true, f) && !k.Window, "ABSOLUTE -> WINDOW on empty desktop: RESAVE");
                k.Window = true; k.Exe = "gone.exe";
                Check(!Pick.Convert(k, false, f) && k.Window, "WINDOW -> ABSOLUTE, the window gone: RESAVE");
                Check(Pick.SaveWindow(daw, s1) == s1 && Pick.SaveWindow(daw, null) == daw,
                      "saving: the window under the pointer (a floating editor) before the one in front");
                // Reset all saved coordinates: a backup first, the ini cleared, the SMK told now or on connect
                {
                    string rd = Path.Combine(dir, "reset", "SMK37_Mouse");
                    Pads rp = new Pads(Path.Combine(rd, "pads.ini"));
                    rp.Pad[2].Set = true; rp.Pad[2].X = 10; rp.Pad[2].Y = 20; rp.Pad[2].Action = PadAction.Click;
                    rp.Save();
                    FxPages rf = new FxPages(Path.Combine(rd, "fxpages.ini"));
                    rf.Slot[34].Set = true; rf.Slot[34].Window = true; rf.Slot[34].Exe = "daw.exe"; rf.Slot[34].DX = 5;
                    rf.Save();
                    Helper rh = new Helper(rp, rf);
                    List<byte[]> rs = new List<byte[]>();
                    rh.Sent = delegate(byte[] m) { rs.Add(m); };
                    string bk = rh.ResetAll(Helper.RESET_FX);      // FX only, the SMK away
                    Check(File.Exists(Path.Combine(bk, "pads.ini")) && File.Exists(Path.Combine(bk, "fxpages.ini")) &&
                          bk.StartsWith(Path.Combine(rd, "backup")), "reset: both ini backed up in backup/<time>");
                    FxPages rf2 = new FxPages(rf.Path);
                    rf2.Load();
                    Pads rp2 = new Pads(rp.Path);
                    rp2.Load();
                    Check(!rf2.Slot[34].Set && rp2.Pad[2].Set && rp2.PendingReset == Helper.RESET_FX && rs.Count == 0,
                          "reset FX only: fxpages.ini empty, pads kept, pending (kept in pads.ini), nothing sent");
                    FxPages bf = new FxPages(Path.Combine(bk, "fxpages.ini"));
                    bf.Load();
                    Check(bf.Slot[34].Set && bf.Slot[34].Exe == "daw.exe", "reset: the backup holds the old FX slot");
                    Check(!rh.FlushReset() && rs.Count == 0, "reset: not told while the SMK is away");
                    rh.ResetAll(Helper.RESET_PADS);
                    rh.ForceOnline = true;                         // (the SMK connects)
                    Check(rh.FlushReset() && rs.Count == 3 && rs[0][0] == Proto.RESET && rs[0][2] == 3 &&
                          rs[1][0] == Proto.MAP && rs[1][2] == 0 && rs[1][3] == 0 && rs[1][6] == 0 &&
                          rs[2][0] == Proto.FX_MAP && rs[2][2 + 4] == 0,
                          "reset pending (FX, then pads): told on connect as RESET 3, then both maps empty");
                    rp2.Load();
                    Check(!rp2.Pad[2].Set && rp2.PendingReset == 0 && rh.PadCount() == 0 && rh.FxCount() == 0,
                          "reset told: pads.ini empty, nothing pending");
                    rs.Clear();
                    rh.ResetAll(Helper.RESET_ALL);
                    rh.Handle(Proto.Msg(Proto.HELLO, 1));          // (HELLO also tells it first)
                    Check(rs.Count >= 3 && rs[0][0] == Proto.RESET && rs[0][2] == 3, "reset: HELLO tells a pending one first");
                    // titles: cleaned, wrapped as the SMK does, kept in the ini, kept until typed again, sent
                    Check(Titles.Clean("cutoff!") == "CUTOFF" && Titles.Clean("abcdefghijklmnopqrst") == "ABCDEFGHIJKLMNO" &&
                          Titles.Clean("  lo cut  ") == "LO CUT" && Titles.Clean("a_b") == "AB", "titles cleaned: upper, allowed, 15");
                    Check(string.Join("|", Titles.Wrap("FILTER").ToArray()) == "FILTE|R" &&
                          string.Join("|", Titles.Wrap("SERUM").ToArray()) == "SERUM" &&
                          string.Join("|", Titles.Wrap("LO CUT").ToArray()) == "LO|CUT" &&
                          string.Join("|", Titles.Wrap("AB CD EF").ToArray()) == "AB CD|EF" &&
                          string.Join("|", Titles.Wrap("REVERB SEND").ToArray()) == "REVER|B|SEND" &&
                          string.Join("|", Titles.Wrap("ABCDEFGHIJKLMNO").ToArray()) == "ABCDE|FGHIJ|KLMNO" &&
                          Titles.Wrap("").Count == 0, "titles in lines of 5 (as the SMK)");
                    Check(Titles.PadColor(8, true) != Titles.PadColor(8, false) && Titles.PadColor(0, true) == Titles.PadColor(0, false),
                          "title colours: a dark pad colour lightened for text");
                    rs.Clear();
                    rh.ForceOnline = false;
                    string[] tf = new string[128], tpd = new string[16], tpg = new string[16];
                    tf[34] = "cutoff"; tf[35] = "reverb send"; tpd[2] = "kick"; tpg[4] = "serum";
                    rh.F.Slot[34].Set = true; rh.F.Slot[34].X = 7; rh.F.Slot[34].Y = 8;
                    rh.SetTitles(tf, tpd, tpg);
                    FxPages tq = new FxPages(rf.Path);
                    tq.Load();
                    Pads tpp = new Pads(rp.Path);
                    tpp.Load();
                    Check(tq.Slot[34].Name == "CUTOFF" && tq.Slot[34].Set && tq.Slot[35].Name == "REVERB SEND" && !tq.Slot[35].Set &&
                          tq.PageName[4] == "SERUM" && tpp.Pad[2].Name == "KICK" && tpp.PendingTitles == 1 && rs.Count == 0,
                          "titles kept in the ini (a slot without a spot too), pending while the SMK is away");
                    rh.ForceOnline = true;
                    Check(rh.FlushTitles() && rs.Count == 43 + 6 + 6 && rs[0][0] == Proto.TITLES && rs[0][2] == (Proto.EXACT | Proto.TK_FX) &&
                          Encoding.ASCII.GetString(rs[11], 5 + 16, 6) == "CUTOFF" && rs[11][3] == 33,
                          "titles told exactly on connect: 3 per report, every one (empty ones clear)");
                    rs.Clear();
                    rh.Handle(Proto.Msg(Proto.HELLO, 1));
                    int merges = 0;
                    foreach (byte[] qq in rs) if (qq[0] == Proto.TITLES) { merges++; Check(qq[2] < 0x80, "a merge on HELLO: not exact"); }
                    Check(merges == 3, "on connect: only the reports with a title (a merge): " + merges);
                    FakePointer tfp = new FakePointer();
                    tfp.X = 10; tfp.Y = 20;
                    rh.Ptr = tfp;
                    rh.Handle(Proto.Msg(Proto.FX_SAVE, 0, 34, 1));
                    rh.Handle(Proto.Msg(Proto.FX_BEH, 0, 34, 2));
                    rh.Handle(Proto.Msg(Proto.FX_CLEAR, 0, 34));
                    rh.Handle(Proto.Msg(Proto.PAD_CLEAR, 0, 2));
                    rh.ResetAll(Helper.RESET_ALL);
                    tq.Load();
                    tpp.Load();
                    Check(tq.Slot[34].Name == "CUTOFF" && tq.PageName[4] == "SERUM" && tpp.Pad[2].Name == "KICK" && !tq.Slot[34].Set,
                          "a title stays: spot saved again, behaviour, spot cleared, pad cleared, reset all");
                    // the SMK's titles taken where this helper has none (a reinstalled helper)
                    byte[] up = Proto.Msg(Proto.TITLES_UP, 1, Proto.TK_FX, 34, 2);
                    Array.Copy(Encoding.ASCII.GetBytes("OTHER"), 0, up, 5, 5);
                    Array.Copy(Encoding.ASCII.GetBytes("BACK"), 0, up, 21, 4);
                    rh.F.Slot[35].Name = "";
                    rh.Handle(up);
                    tq.Load();
                    Check(tq.Slot[34].Name == "CUTOFF" && tq.Slot[35].Name == "BACK", "TITLES_UP: taken only where none here");
                    rh.ResetAll(Helper.RESET_ALL, true);
                    tq.Load();
                    tpp.Load();
                    Check(tq.Slot[34].Name == "" && tq.PageName[4] == "" && tpp.Pad[2].Name == "" && tpp.PendingTitles == 1,
                          "reset with \"clear titles\": cleared, told exactly");
                    // the editor: the Ctrl + click hook's decision, a spot set from here, typed / nudged coordinates,
                    // a window picked, Test's point, copy / swap, the staged edits sent, selection both ways
                    {
                        bool su = false;
                        Check(ClickHook.Decide(false, true, true, false, false, ref su) == ClickHook.PASS && !su &&
                              ClickHook.Decide(true, false, true, false, false, ref su) == ClickHook.PASS &&
                              ClickHook.Decide(true, true, true, false, true, ref su) == ClickHook.PASS && !su,
                              "hook: not armed / no Ctrl / on the editor itself: the click goes through");
                        Check(ClickHook.Decide(true, true, true, false, false, ref su) == ClickHook.CAPTURE && su &&
                              ClickHook.Decide(true, true, false, true, false, ref su) == ClickHook.SWALLOW && !su &&
                              ClickHook.Decide(true, true, false, true, false, ref su) == ClickHook.PASS,
                              "hook: Ctrl + left click away from the editor: captured, its release swallowed (once)");
                        FakeWindows ew = new FakeWindows();
                        WinInfo cub = FakeWindows.W(31, "Cubase 16.exe", "Audio 01: Ins. 2 - DrumChain", "SteinbergWindowClass", 300, 100, 1100, 700);
                        ew.L.Add(cub);
                        ew.Fg = cub;
                        FakePointer ep = new FakePointer();
                        rh.Win = ew;
                        rh.Ptr = ep;
                        rh.ForceOnline = true;
                        int grabs = 0;
                        rh.Grab = delegate(int gx, int gy) { grabs++; return new Bitmap(120, 80); };
                        rs.Clear();
                        string why;
                        Check(rh.AssignAt(Proto.TK_FX, 42, 407, 754, true, out why) == false && why.Length > 0 && rs.Count == 0,
                              "assign WINDOW where no window is: refused");
                        Check(rh.AssignAt(Proto.TK_FX, 42, 407, 754 - 100, true, out why) && rh.F.Slot[42].Window &&
                              rh.F.Slot[42].DX == 107 && rh.F.Slot[42].DY == 554 && rh.F.Slot[42].Exe == "Cubase 16.exe" &&
                              grabs == 1 && File.Exists(rh.ThumbPath(Proto.TK_FX, 42)),
                              "Ctrl + click: the slot's spot in its window, a picture of it kept");
                        Check(rs.Count == 2 && rs[0][0] == Proto.FX_RESULT && rs[0][2] == 42 && rs[0][4] == 1 && rs[1][0] == Proto.FX_MAP &&
                              (rs[1][2 + 5] & 4) != 0 && (rs[1][18 + 5] & 4) != 0, "the SMK told: SAVED, the FX map (set, WINDOW)");
                        FxPages rq = new FxPages(rf.Path);
                        rq.Load();
                        Check(rq.Slot[42].Set && rq.Slot[42].DX == 107 && rq.Slot[42].Exe == "Cubase 16.exe", "kept in fxpages.ini");
                        int tx, ty;
                        Check(rh.TestPoint(Proto.TK_FX, 42, out tx, out ty) == Proto.WHY_NONE && tx == 407 && ty == 654,
                              "Test: the spot's screen point from its window");
                        rh.EditSpot(Proto.TK_FX, 42, delegate(PadEntry pe) { pe.DX += 10; pe.DY -= 1; });
                        rq.Load();
                        Check(rh.TestPoint(Proto.TK_FX, 42, out tx, out ty) == Proto.WHY_NONE && tx == 417 && ty == 653 &&
                              rq.Slot[42].DX == 117 && rq.Slot[42].DY == 553, "nudged / typed DX DY: kept, Test follows");
                        WinInfo other = FakeWindows.W(32, "Serum.exe", "Serum", "PlugWin", 1200, 100, 1900, 700);
                        ew.L.Add(other);
                        rh.EditSpot(Proto.TK_FX, 42, delegate(PadEntry pe) { pe.Exe = other.Exe; pe.Title = other.Title; pe.Class = other.Class; });
                        Check(rh.FindWindow(rh.F.Slot[42]) == other && rh.TestPoint(Proto.TK_FX, 42, out tx, out ty) == Proto.WHY_NONE &&
                              tx == 1317 && ty == 653, "another window picked: the same offset in it");
                        ew.L.Remove(other);
                        Check(rh.TestPoint(Proto.TK_FX, 42, out tx, out ty) == Proto.WHY_NO_WINDOW, "its window closed: Test says so");
                        Check(rh.AssignAt(Proto.TK_PAD, 4, 50, 60, false, out why) && !rh.P.Pad[4].Window && rh.P.Pad[4].X == 50 &&
                              rh.TestPoint(Proto.TK_PAD, 4, out tx, out ty) == Proto.WHY_NONE && tx == 50 && ty == 60,
                              "a pad's ABSOLUTE spot from here");
                        // copy, swap: the spot, its title and its picture go along
                        rh.F.Slot[40].Name = "VERB";
                        rh.AssignAt(Proto.TK_FX, 40, 500, 300, false, out why);
                        rs.Clear();
                        rh.MoveSlot(Proto.TK_FX, 40, 47, true);
                        Check(rh.F.Slot[47].Set && rh.F.Slot[47].X == 500 && rh.F.Slot[47].Name == "VERB" && rh.F.Slot[40].Set &&
                              File.Exists(rh.ThumbPath(Proto.TK_FX, 47)) && rh.F.Slot[47] != rh.F.Slot[40], "Ctrl-drag: copied");
                        Check(rs.Count > 0 && rs[0][0] == Proto.FX_BEHS, "a copy: the SMK told (behaviours, maps, titles)");
                        rh.MoveSlot(Proto.TK_FX, 40, 41, false);
                        Check(!rh.F.Slot[40].Set && rh.F.Slot[40].Name == "" && rh.F.Slot[41].X == 500 && rh.F.Slot[41].Name == "VERB" &&
                              !File.Exists(rh.ThumbPath(Proto.TK_FX, 40)) && File.Exists(rh.ThumbPath(Proto.TK_FX, 41)),
                              "drag: moved (swapped with the empty one)");
                        rh.ClearSpot(Proto.TK_FX, 41);
                        Check(!rh.F.Slot[41].Set && rh.F.Slot[41].Name == "VERB" && !File.Exists(rh.ThumbPath(Proto.TK_FX, 41)),
                              "Delete: the spot gone, the title kept");
                        // the actions library: only what fits
                        LibAction lfx = null, lpad = null, lcc = null;
                        foreach (LibAction la in LibAction.All()) {
                            if (la.Kind == Proto.TK_FX && la.Value == 2) lfx = la;
                            if (la.Kind == Proto.TK_PAD && la.Value == 3) lpad = la;
                            if (la.Name == "CC ABSOLUTE") lcc = la;
                        }
                        Check(lfx.Check(Proto.TK_FX) == null && lfx.Check(Proto.TK_PAD) != null && lpad.Check(Proto.TK_PAD) == null &&
                              lpad.Check(Proto.TK_FX) != null && lcc.Check(Proto.TK_FX) != null && LibAction.All().Count == 30,
                              "actions: a knob behaviour on a knob, a pad action on a pad; the rest: why not");
                        // staged edits sent together: behaviours, actions, then the maps (the SMK has nothing to push back)
                        List<Helper.Edit> ed = new List<Helper.Edit>();
                        Helper.Edit d1 = new Helper.Edit(); d1.Kind = Proto.TK_FX; d1.Index = 42; d1.Beh = 3; d1.Title = "pan"; ed.Add(d1);
                        Helper.Edit d2 = new Helper.Edit(); d2.Kind = Proto.TK_PAD; d2.Index = 4; d2.Beh = 2; d2.Mode = 1; ed.Add(d2);
                        rs.Clear();
                        List<string> bad = rh.ApplyEdits(ed, null);
                        Check(bad.Count == 1 && rh.P.Pad[4].Action == PadAction.RightClick && !rh.P.Pad[4].Window,
                              "a mode change with no window at the spot: refused, the rest done");
                        Check(rs.Count >= 4 && rs[0][0] == Proto.FX_BEHS && ((rs[0][2 + 10] >> 4) & 3) == 3 && rs[1][0] == Proto.PAD_ACTS &&
                              rs[1][2 + 4] == 2 && rs[2][0] == Proto.MAP && rs[3][0] == Proto.FX_MAP && rh.F.Slot[42].Name == "PAN",
                              "Save and send: FX_BEHS, PAD_ACTS, MAP, FX_MAP, the titles");
                        rq.Load();
                        Check(rq.Slot[42].Action == PadAction.DoubleClick && rq.Slot[42].Name == "PAN", "kept in the ini");
                        // the SMK's behaviours at link-up: taken, unless this link already sent the editor's
                        byte[] bu = Proto.Msg(Proto.FX_BEHS_UP, 1);
                        rh.Handle(bu);
                        Check(rh.F.Slot[42].Action == PadAction.DoubleClick, "FX_BEHS_UP after our Save and send: ignored");
                        rh.ForceOnline = false;
                        rh.Run0ForTests();
                        rh.Handle(bu);
                        Check(rh.F.Slot[42].Action == PadAction.Hover, "FX_BEHS_UP on a new link: the SMK's taken");
                        // selection both ways
                        int sk = -1, si = -1;
                        rh.SmkSelected = delegate(int qk, int qi) { sk = qk; si = qi; };
                        rh.Handle(Proto.Msg(Proto.SELECT_UP, 1, 0, 42));
                        Check(sk == 0 && si == 42, "SELECT_UP: the editor told which control was used");
                        rh.SmkSelected = null;
                        rh.ForceOnline = true;
                        rs.Clear();
                        rh.Select(Proto.TK_FX, 42);
                        rh.Select(Proto.SEL_CLOSED, 0);
                        Check(rs.Count == 2 && rs[0][0] == Proto.SELECT && rs[0][2] == 0 && rs[0][3] == 42 && rs[1][2] == Proto.SEL_CLOSED,
                              "SELECT: the editor's selection, its closing");
                        // MIDI CTRL (stage 2j): the SMK's knobs / faders / globals read and kept, sent, refused ones told
                        rh.ForceOnline = false;
                        byte[] cu = Proto.Msg(Proto.CTRL_UP, 1, 2,
                                              10, 74, 1, 1, 1, 20, 127, 21, 0, (byte)'C', (byte)'U', (byte)'T', 0, 0, 0, 0, 0,
                                              37, 11, 0, 0, 0, 0, 0, 0, 0, (byte)'E', (byte)'X', (byte)'P', (byte)'R', 0, 0, 0, 0);
                        rh.Handle(cu);
                        Check(rh.MidiSeen && rh.M.Known[10] && rh.M.C[10][0] == 74 && rh.M.C[10][2] == 1 && MidiCtl.Title(rh.M.C[10]) == "CUT" &&
                              rh.M.Known[37] && rh.M.C[37][0] == 11 && !rh.M.Known[0] && MidiCtl.Name(10) == "B K3" && MidiCtl.Name(37) == "B F2",
                              "CTRL_UP: the SMK's knob / fader records kept");
                        MidiCtl mc = new MidiCtl(rh.M.IniPath);
                        Check(mc.Known[10] && mc.C[10][4] == 20 && MidiCtl.Title(mc.C[37]) == "EXPR" && !mc.Known[11], "kept in midi.ini");
                        rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0));
                        Check(rh.M.G.Length == MidiCtl.GN && rh.M.G[6] == 0 && !rh.M.HasPorts, "GLOBAL_UP: FEEDBACK ON, no ports from a 2k SMK");
                        rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0, 1));
                        Check(rh.M.G[6] == 1 && new MidiCtl(rh.M.IniPath).G[6] == 1, "GLOBAL_UP: FEEDBACK PALETTE kept");
                        {
                            byte[] vu = new byte[50];
                            vu[2 + 2] = 101; vu[2 + 33] = 103;
                            for (int vq = 0; vq < 16; vq++) if (vq != 1) vu[2 + 32 + vq] = 0xFF;
                            int vc = 0;
                            rh.ValsChanged = delegate { vc++; };
                            Check(rh.Val(2) == -1, "VALUES_UP: none before");
                            rh.Handle(Proto.Msg(Proto.VALUES_UP, 1, new List<byte>(vu).GetRange(2, 48).ToArray()));
                            Check(vc == 1 && rh.Val(2) == 101 && rh.Val(33) == 103 && rh.Val(32) == -1 && rh.Val(0) == 0, "VALUES_UP: the knob / fader values");
                            rh.ValsChanged = null;
                        }
                        rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0, 0));
                        Check(rh.M.GKnown && rh.M.G[1] == 30 && new MidiCtl(rh.M.IniPath).G[4] == 0x80, "GLOBAL_UP: the globals kept");
                        Dictionary<int, byte[]> dc = new Dictionary<int, byte[]>();
                        for (int mq = 10; mq < 14; mq++) {
                            byte[] mcl = (byte[])rh.M.C[10].Clone();
                            MidiCtl.SetTitle(mcl, mq == 10 ? "wide-wwwwwwwwww" : "k" + mq);
                            dc[mq] = mcl;
                        }
                        rs.Clear();
                        Check(!rh.SendCtrls(dc), "CTRL: not sent while the SMK is away");
                        rh.ForceOnline = true;
                        rh.SendCtrls(dc);
                        Check(rs.Count == 2 && rs[0][0] == Proto.CTRL && rs[0][2] == 3 && rs[0][3] == 10 && rs[0][4] == 74 && rs[0][3 + 17] == 11 &&
                              rs[1][2] == 1 && rs[1][3] == 13 && MidiCtl.Title(dc[10]) == "WIDEWWWW" &&
                              (char)rs[0][3 + 17 + 9] == 'K' && (char)rs[0][3 + 17 + 10] == '1',
                              "CTRL: 3 controls per report, titles cleaned to 8 (A-Z 0-9 space)");
                        rh.Handle(cu);                                   // (the SMK kept B K3 as it was)
                        Check(rh.Refused.Count == 1 && rh.Refused[0] == "B K3", "a control the SMK did not take: told");
                        rh.Refused.Clear();
                        rs.Clear();
                        rh.SendGlobal(new byte[] { 0, 10, 2, 0, 0, 0x80 });
                        Check(rs.Count == 1 && rs[0][0] == Proto.GLOBAL && rs[0][2] == 0 && rs[0][3] == 10 && rs[0][7] == 0x80, "GLOBAL sent");
                        {   // (stage 2q) the ports and channels: kept from GLOBAL_UP ([9] 1), sent back; a control's channel
                            rh.ForceOnline = false;
                            rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0, 0, 1, 2, 1, 1, 1, 0, 0, 2, 0, 0, 6, 9));
                            rh.Refused.Clear();                          // (the 6-byte GLOBAL above: not what came)
                            MidiCtl mp = new MidiCtl(rh.M.IniPath);
                            Check(rh.M.HasPorts && rh.M.G[8] == 2 && rh.M.G[9] == 1 && rh.M.G[13] == 0 && rh.M.G[17] == 6 && rh.M.G[18] == 9 &&
                                  mp.HasPorts && mp.G[17] == 6, "GLOBAL_UP: the ports and channels kept (ini too)");
                            byte[] cc = (byte[])rh.M.C[10].Clone();
                            cc[3] = (byte)(1 | 5 << 4);
                            Check(MidiCtl.Ch(cc) == 5 && MidiCtl.Step(cc) == 1 && MidiCtl.Does(cc, true).EndsWith("CH 6") &&
                                  MidiCtl.Does(rh.M.C[37], false) == "CC 11  0..127", "a control's channel (bits 4..7 of the step byte)");
                            rh.ForceOnline = true;
                            rs.Clear();
                            rh.SendGlobal(rh.M.G);
                            Check(rs.Count == 1 && rs[0][9] == 1 && rs[0][10] == 2 && rs[0][19] == 6 && rs[0][20] == 9, "GLOBAL: the ports sent");
                            rs.Clear();
                            rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0, 0, 1, 2, 1, 1, 1, 0, 0, 2, 0, 0, 6, 9));
                            Check(rh.Refused.Count == 0, "GLOBAL: the same back, nothing refused");
                            rh.Refused.Clear();
                        }
                        {   // (stage 2s) the DAW pedal: [7] 3, [19] [20]; a 2r SMK's [7] 2 keeps its ports
                            rh.ForceOnline = false;
                            rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0, 0, 2, 2, 1, 1, 1, 0, 0, 2, 0, 0, 6, 9, 5, 1));
                            Check(rh.M.HasPorts && rh.M.KnobShow && !rh.M.DawPedal && rh.M.G[8] == 2 && rh.M.G[19] == 0,
                                  "2s: a 2r SMK ([7] 2): ports and SHOW kept, no DAW pedal");
                            rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0, 0, 3, 2, 1, 1, 1, 0, 0, 2, 0, 0, 6, 9, 5, 1));
                            MidiCtl md = new MidiCtl(rh.M.IniPath);
                            Check(rh.M.DawPedal && rh.M.G[19] == 5 && rh.M.G[20] == 1 && md.DawPedal && md.G[19] == 5 &&
                                  MidiCtl.DPED[5] == "CYCLE", "2s: the DAW pedal CYCLE, MOMENTARY kept (ini too)");
                            rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0, 0, 3, 2, 1, 1, 1, 0, 0, 2, 0, 0, 6, 9, 40, 1));
                            Check(rh.M.G[19] == 40 && MidiCtl.DPED[40] == "MCU RIGHT" && MidiCtl.DPED[44] == "MCU F1" &&
                                  MidiCtl.DPED.Length == 52, "v13: DAW PEDAL past DROP: a Mackie button (11 + AM_MKF_*)");
                            rh.Handle(Proto.Msg(Proto.GLOBAL_UP, 1, 2, 30, 0, 1, 0x80, 0, 0, 3, 2, 1, 1, 1, 0, 0, 2, 0, 0, 6, 9, 60, 1));
                            Check(rh.M.G[19] == 0 && rh.M.G[20] == 0, "2s: a DAW pedal out of range read as OFF");
                            rh.ForceOnline = true;
                            rs.Clear();
                            byte[] g2 = (byte[])rh.M.G.Clone();
                            g2[19] = 1;
                            rh.SendGlobal(g2);
                            Check(rs.Count == 1 && rs[0][9] == 3 && rs[0][21] == 1 && rs[0][22] == 0, "2s: GLOBAL sends the DAW pedal");
                            rh.Refused.Clear();
                            rs.Clear();
                        }
                        int mk = -1, mi = -1;
                        rh.SmkSelected = delegate(int qk, int qi) { mk = qk; mi = qi; };
                        rh.Handle(Proto.Msg(Proto.SELECT_UP, 1, Proto.TK_KNOB, 13));
                        Check(mk == Proto.TK_KNOB && mi == 13, "SELECT_UP kind 3: a knob turned on the SMK, selected in the editor");
                        rh.SmkSelected = null;
                        LibAction lbin = null, lkey = null, labs = null, lstep = null;
                        foreach (LibAction la in LibAction.All()) {
                            if (la.Name == "CC RELATIVE: BIN OFFSET") lbin = la;
                            if (la.Type == "KEY") lkey = la;
                            if (la.Name == "CC ABSOLUTE") labs = la;
                            if (la.Type == "STEP" && la.Value == 1) lstep = la;
                        }
                        Check(lbin.Check(Proto.TK_KNOB) == null && lbin.Check(Proto.TK_FADER) != null && lbin.Check(Proto.TK_FX) != null &&
                              labs.Check(Proto.TK_FADER) == null && lstep.Check(Proto.TK_KNOB) == null && lbin.Value == (1 | 1 << 4) &&
                              lkey.Check(Proto.TK_KNOB) != null && lkey.Check(Proto.TK_PAD) != null,
                              "actions: MIDI modes on a knob (ABSOLUTE on a fader too); keys / multi-actions: planned");
                        // the keybed (stage 2k): the same notes / curves as the SMK, KEYBED_UP kept, KEYBED sent, refused told, KEYS_UP
                        {
                            KeyBed kb = new KeyBed(null);
                            kb.S[1] = 1;                                  // C MAJOR SNAP
                            int kk;
                            Check(kb.Out(1, out kk) == 48 && kb.Out(3, out kk) == 50 && kb.Out(6, out kk) == 53 && kb.OffScale(1) &&
                                  !kb.OffScale(2), "keybed: C MAJOR SNAP (the lower on a tie)");
                            kb.S[2] = KeyBed.MAP;
                            Check(kb.Out(7, out kk) == 60 && kb.Out(36, out kk) == 110 && kb.ScaleNote(12, 108) == -1 &&
                                  kb.ScaleNote(11, 108) == 127, "keybed: MAP, nothing past 127");
                            kb.S[2] = KeyBed.MUTE;
                            kb.Ov[5][0] = KeyBed.KO_CC; kb.Ov[5][1] = 20; kb.Ov[5][2] = 1;
                            Check(kb.Out(1, out kk) == -1 && kb.Plays(5) == "CC20=127" && kb.Plays(0) == "C3", "keybed: MUTE, a key as a CC");
                            byte[] sv = { 0, 0, 0, 0, 24, KeyBed.VC_SOFT, 100, 1, 43, 85, 127, KeyBed.VC_CUSTOM, 90, 1, 127, 127, 127 };
                            Check(KeyBed.Eval(sv, 0, 64) > 64 && KeyBed.Eval(sv, 1, 43) == 127 && KeyBed.Eval(sv, 1, 1) == 1 &&
                                  KeyBed.Valid(sv), "velocity curves as the SMK's");
                        }
                        rh.ForceOnline = false;
                        rh.KbSeen = false;
                        {
                            byte[] u0 = Proto.Msg(Proto.KEYBED_UP, 1, 0, 2, 5, 0, 3, 24 + 5, KeyBed.VC_HARD, 100, 1, 43, 85, 127,
                                                  KeyBed.VC_FIXED, 77, 1, 43, 85, 127);
                            rh.Handle(u0);
                            byte[] u2 = Proto.Msg(Proto.KEYBED_UP, 1, 2, 19, 18);
                            u2[5 + 3] = KeyBed.KO_NOTE; u2[6 + 3] = 72;       // key 21: note 72
                            rh.Handle(u2);
                            Check(rh.KbSeen && rh.K.Known && rh.K.Root == 2 && rh.K.Scale == 5 && rh.K.Ch == 3 && rh.K.Trans == 5 &&
                                  rh.K.Ov[20][0] == KeyBed.KO_NOTE && rh.K.Ov[20][1] == 72 && rh.K.Label() == "D DORIAN  SNAP",
                                  "KEYBED_UP: the SMK's keybed kept");
                            KeyBed kr = new KeyBed(rh.K.IniPath);
                            Check(kr.Known && kr.S[5] == KeyBed.VC_HARD && kr.S[12] == 77 && kr.Ov[20][1] == 72, "kept in keybed.ini");
                            KeyBed ks = rh.K.Clone();
                            ks.S[1] = 1;
                            ks.Ov[2][0] = KeyBed.KO_OFF;
                            rs.Clear();
                            Check(!rh.SendKeybed(ks), "KEYBED: not sent while the SMK is away");
                            rh.ForceOnline = true;
                            rh.SendKeybed(ks);
                            Check(rs.Count == 2 && rs[0][0] == Proto.KEYBED && rs[0][2] == 0 && rs[0][4] == 1 && rs[0][7] == 29 &&
                                  rs[1][2] == 1 && rs[1][3] == 0 && rs[1][4] == 19 && rs[1][5 + 6] == KeyBed.KO_OFF,
                                  "KEYBED: only the parts changed (settings, keys 1-19)");
                            Check(rs[0][20] == 0x80 && !rh.K.ChModeKnown && rh.K.ChMode == KeyBed.CHM_SMK,
                                  "KEYBED: CHANNEL FROM SMK sent (0x80); an older SMK's KEYBED_UP: not known");
                            {                                              // (stage 2o) the play buttons, part 3
                                KeyBed kx = rh.K.Clone();
                                kx.S = (byte[])rh.K.S.Clone();
                                kx.X[0] = KeyBed.XO_CHORD | KeyBed.XO_RPT;
                                kx.X[1] = 8;
                                kx.X[12] = 5;
                                int before = rs.Count;
                                rh.SendKeybed(kx);
                                byte[] x3 = rs[rs.Count - 1];
                                Check(rs.Count == before + 1 && x3[0] == Proto.KEYBED && x3[2] == 3 && x3[3] == 5 && x3[4] == 8 &&
                                      x3[3 + 12] == 5, "KEYBED part 3: the play buttons sent (15 bytes)");
                                byte[] u3 = Proto.Msg(Proto.KEYBED_UP, 1, 3, 5, 8, 0, 0, 0, 25, 1, 2, 50, 1, 0, 99, 5, 50, 5);
                                rh.Handle(u3);
                                Check(rh.XKnown && rh.K.X[0] == 5 && rh.K.X[6] == 1 && rh.K.X[11] == 99 && rh.K.X[14] == 5 &&
                                      rh.K.XLabel() == "CHORD MAJ7 BLOCK  ·  REPEAT 1/8T" && rh.Refused.Count == 1,
                                      "KEYBED_UP part 3: kept (CHORD + REPEAT); what differs from what was sent: told");
                                rh.Refused.Clear();
                                KeyBed kr3 = new KeyBed(rh.K.IniPath);
                                Check(kr3.X[11] == 99 && kr3.X[0] == 5, "the play buttons kept in keybed.ini");
                                rs.Clear();
                            }
                            rh.Handle(u0);                                // (the SMK kept MINOR? no: DORIAN, as it was)
                            Check(rh.Refused.Count == 1 && rh.Refused[0] == "KEYBED settings", "keybed settings the SMK did not take: told");
                            rh.Refused.Clear();
                            {                                              // (v13) CHANNEL FROM HOST: sent, kept as the SMK says
                                KeyBed kcm = rh.K.Clone();
                                kcm.ChMode = KeyBed.CHM_HOST;
                                int before = rs.Count;
                                rh.SendKeybed(kcm);
                                Check(rs.Count == before + 1 && rs[rs.Count - 1][2] == 0 && rs[rs.Count - 1][20] == 0x81,
                                      "KEYBED: CHANNEL FROM HOST alone sends the settings (0x81)");
                                byte[] uc = Proto.Msg(Proto.KEYBED_UP, 1, 0, 2, 5, 0, 3, 24 + 5, KeyBed.VC_HARD, 100, 1, 43, 85, 127,
                                                      KeyBed.VC_FIXED, 77, 1, 43, 85, 127, 0x81);
                                rh.Handle(uc);
                                Check(rh.K.ChModeKnown && rh.K.ChMode == KeyBed.CHM_HOST && rh.K.SameS(kcm) && rh.Refused.Count == 0 &&
                                      new KeyBed(rh.K.IniPath).ChMode == KeyBed.CHM_HOST, "KEYBED_UP: CHANNEL FROM kept (ini too)");
                                rh.Handle(Proto.Msg(Proto.KEYBED_UP, 1, 0, 2, 5, 0, 3, 24 + 5, KeyBed.VC_HARD, 100, 1, 43, 85, 127,
                                                    KeyBed.VC_FIXED, 77, 1, 43, 85, 127, 0x80));
                                Check(rh.K.ChMode == KeyBed.CHM_SMK && KeyBed.ARPS.Length == 7 && KeyBed.ARPS[5] == "UP DOWN INCL",
                                      "KEYBED_UP: back to the SMK; the arp's 7 patterns as the SMK's");
                                rh.Refused.Clear();
                                rs.Clear();
                            }
                            {                                              // (v13) MODES / MODES_UP: OMNI, SPLIT, zones, wheels
                                byte[] mu = new byte[Modes.N];
                                mu[0] = 1; mu[1] = 2; mu[3] = 12; mu[4] = 5; mu[7] = 10; mu[8] = 0xFF; mu[9] = 0xFF;
                                mu[26] = 63; mu[11] = 64; mu[42] = 2; mu[6] = 3; mu[44] = 100; mu[46] = 0; mu[47] = 2;
                                rh.Handle(Proto.Msg(Modes.UP, 1, mu));
                                Check(rh.Md != null && rh.Md[1] == 2 && Modes.Lo(rh.Md, 0) == 1 && Modes.Hi(rh.Md, 0) == 64 &&
                                      Modes.Lo(rh.Md, 1) == 65 && Modes.Sc(rh.Md, 1) && Modes.On(rh.Md, 15) && Modes.W(rh.Md, 0) == 100 &&
                                      Modes.W(rh.Md, 1) == 512 && Modes.KeyName(12) == "C4", "MODES_UP: the SMK's OMNI, zones, wheels kept");
                                byte[] mbad = (byte[])mu.Clone();
                                mbad[2] = 1;                               // (OMNI and SPLIT both: not valid, ignored)
                                rh.Handle(Proto.Msg(Modes.UP, 1, mbad));
                                Check(rh.Md[2] == 0, "MODES_UP: OMNI with SPLIT ignored");
                                rs.Clear();
                                byte[] ms = (byte[])rh.Md.Clone();
                                ms[1] = 0; ms[2] = 2; ms[6] = 2;           // SPLIT 4 CH; bend back to AUTOMATIC
                                Check(rh.SendModes(ms) && rs.Count == 1 && rs[0][0] == Modes.SET && rs[0][3] == 0 && rs[0][4] == 2 &&
                                      rs[0][8] == 2 && rs[0][2 + 26] == 63, "MODES: sent (the measured wheels not)");
                                ms[44] = 0;                                // (as the SMK answers: what was sent, kept)
                                ms[46] = 0; ms[47] = 2;
                                rh.Handle(Proto.Msg(Modes.UP, 1, ms));
                                Check(rh.Refused.Count == 0 && rh.Md[2] == 2, "MODES_UP: as sent, nothing refused");
                                rs.Clear();
                            }
                            {                                              // SMK SCREEN: SCREEN_UP pieces put together, decoded
                                byte[] rect = { 0xF0, 0x7D, (byte)'B', (byte)'S', 2, 10, 0, 20, 0, 3, 0, 2, 0,
                                                0x70 | (0xF800 >> 14), (0xF800 >> 7) & 127, 0xF800 & 127,   // red
                                                0x41,                                   // 2 more: 3 red
                                                0x70, 0, 31,                            // blue
                                                0x40,                                   // 1 more
                                                (byte)Screen2.Hash(0xF800),             // red from the cache
                                                0xF7 };
                                byte[] p1 = new byte[3 + 10], p2 = new byte[3 + rect.Length - 10];
                                p1[0] = 1; p1[1] = 10; Array.Copy(rect, 0, p1, 2, 10);
                                p2[0] = 2; p2[1] = (byte)(rect.Length - 10); Array.Copy(rect, 10, p2, 2, rect.Length - 10);
                                int fr = rh.ScrFrames;
                                rh.Handle(Proto.Msg(Screen2.UP, 1, p1));
                                rh.Handle(Proto.Msg(Screen2.UP, 1, p2));
                                rh.Handle(Proto.Msg(Screen2.UP, 1, 3, 6, 0xF0, 0x7D, (byte)'B', (byte)'S', 3, 0xF7));
                                Check(rh.Scr[20 * 240 + 10] == 0xF800 && rh.Scr[20 * 240 + 12] == 0xF800 && rh.Scr[21 * 240 + 10] == 0x001F &&
                                      rh.Scr[21 * 240 + 11] == 0x001F && rh.Scr[21 * 240 + 12] == 0xF800 && rh.ScrBad == 0 &&
                                      rh.ScrFrames == fr + 1, "SMK SCREEN: a RECT in 2 pieces drawn, SYNC counted");
                                rs.Clear();
                                rh.SendScreenHello(true);
                                Check(rs.Count == 1 && rs[0][0] == Screen2.HELLO && rs[0][2] == 1, "SMK SCREEN: the hello");
                                rs.Clear();
                            }
                            {                                              // (v13) the PATCH pages' pedal: slot 16 of a page
                                PatchBook pbk = new PatchBook(null);
                                pbk.Pad[3, PP.PED].T = PP.PK_CC; pbk.Pad[3, PP.PED].A = 20; pbk.Pad[3, PP.PED].B = 127;
                                PatchBook.Compiled pc = pbk.Compile();
                                PatchBook pb2 = new PatchBook(null);
                                pb2.Deser(pbk.Ser().Split('\n'));
                                Check(pc.Pads[3].Length == 17 * 12 && pc.Pads[3][192] == PP.PK_CC && pc.Pads[3][194] == 20 &&
                                      pb2.Pad[3, PP.PED].T == PP.PK_CC && pb2.Pad[3, PP.PED].A == 20 && pbk.PageUsed(3) &&
                                      pbk.Clone().Pad[3, PP.PED].A == 20, "PATCH pedal: compiled as slot 16, kept in patch.ini");
                            }
                            rh.Refused.Clear();
                            int kc = 0;
                            rh.KeysChanged = delegate { kc++; };
                            rh.Handle(Proto.Msg(Proto.KEYS_UP, 1, 0x08, 0, 0, 0, 0x10, 64, 80, 0, 9));
                            Check(kc == 1 && rh.LiveMask == (0x08L | 1L << 36) && rh.LiveVin == 64 && rh.LiveVout == 80 && rh.LiveSrc == 0 &&
                                  rh.LiveHits == 9, "KEYS_UP: the keys sounding, the velocity in / out");
                            rh.KeysChanged = null;
                        }
                        rh.ForceOnline = false;
                        rh.Grab = null;
                    }
                    {   // ---- stage 2p: the PATCH pages (PatchPages.cs) ----
                        string pip = Path.Combine(dir, "patch.ini");
                        PatchBook pb = new PatchBook(pip);
                        Check(!pb.HasFile && !pb.Any(), "PATCH: no patch.ini, nothing set");
                        PPad a0 = pb.Pad[0, 0]; a0.T = PP.PK_CC; a0.A = 20; a0.B = 127; a0.Ch = 2; a0.Port = 1; a0.Title = "VOL UP";
                        PPad a1 = pb.Pad[0, 1]; a1.T = PP.PK_KEY; a1.A = 1; a1.B = 0x06; a1.Title = "COPY";
                        PPad a2 = pb.Pad[0, 2]; a2.T = PP.PK_TEXT; a2.Text = "Hello\n";
                        PPad a3 = pb.Pad[1, 5]; a3.T = PP.PK_MULTI; a3.Col = 3;
                        PStep st = new PStep(); st.Op = PP.SO_TYPE; st.S = "the quick brown fox jumps over"; a3.Steps.Add(st);
                        st = new PStep(); st.Op = PP.SO_MOVE; st.A = 100; st.B = 32767; a3.Steps.Add(st);
                        st = new PStep(); st.Op = PP.SO_CLICK; st.A = 2; st.B = 0; a3.Steps.Add(st);
                        st = new PStep(); st.Op = PP.SO_DELAY; st.A = 250; a3.Steps.Add(st);
                        st = new PStep(); st.Op = PP.SO_APP; st.S = @"C:\Windows\notepad.exe"; a3.Steps.Add(st);
                        PPad a4 = pb.Pad[2, 0]; a4.T = PP.PK_APP; a4.App = @"C:\Windows\explorer.exe";
                        PKnob k0 = pb.Knob[0, 3]; k0.T = PP.KT_CWKEY; k0.A = 0; k0.B = 0x4F; k0.C = 1; k0.D = 0x50; k0.Title = "SCRUB";
                        pb.PageName[0] = "EDIT";
                        pb.Save();
                        PatchBook pb2 = new PatchBook(pip);
                        Check(pb2.HasFile && pb2.Ser() == pb.Ser() && pb2.Pad[0, 0].Title == "VOL UP" && pb2.Pad[1, 5].Steps.Count == 5 &&
                              pb2.Pad[1, 5].Steps[4].S == @"C:\Windows\notepad.exe", "PATCH: patch.ini kept and read back the same");
                        PatchBook.Compiled cp = pb.Compile();
                        Check(cp.Error == null && cp.Pads[0][0] == PP.PK_CC && cp.Pads[0][1] == (2 | 1 << 4) && cp.Pads[0][2] == 20 &&
                              cp.Pads[0][12] == PP.PK_KEY && cp.Pads[0][14] == 1 && cp.Pads[0][15] == 6, "PATCH: pads compiled (CC ch 3 ARBI KEYS, CTRL+C)");
                        int ts = cp.Pads[0][24 + 2], ms = cp.Pads[1][12 * 5 + 2];
                        Check(cp.Pads[0][24] == PP.PK_TEXT && cp.Pool[ts][0] == PP.SO_CHAR && cp.Pool[ts][1] == 'H' && cp.Pool[ts][16] == '\n' &&
                              cp.Pool[ts][18] == 0, "PATCH: a key string: one CHAR a character, then the end");
                        // 30 + 2 + 1 + 1 + 1 = 35 steps: 15 + NEXT, 15 + NEXT, 5
                        Check(cp.Pool[ms][45] == PP.SO_NEXT && cp.Pool[ms][46] == ms + 1 && cp.Pool[ms + 1][45] == PP.SO_NEXT &&
                              cp.Pool[ms + 2][0] == PP.SO_MOVEX && cp.Pool[ms + 2][3] == PP.SO_MOVEY && cp.Pool[ms + 2][4] == 0xFF &&
                              cp.Pool[ms + 2][5] == 0x7F && cp.Pool[ms + 2][6] == PP.SO_CLICK && cp.Pool[ms + 2][12] == PP.SO_APP &&
                              cp.StepApps.Count == 1 && cp.SeqsUsed == 4, "PATCH: a long multi-action chained (NEXT), MOVE = X + Y, the app listed");
                        Check(cp.Knobs[0][21] == PP.KT_CWKEY && cp.Knobs[0][24] == 0x4F && cp.Knobs[0][26] == 0x50 &&
                              cp.Titles[0] == 'V' && cp.Titles[(0 * 24 + 16 + 3) * 8] == 'S', "PATCH: a CW / CCW hotkey knob; the slot titles");
                        List<PStep> back = PatchBook.Decode(cp.Pool, ms);
                        Check(back.Count == 5 && back[0].Op == PP.SO_TYPE && back[0].S == "the quick brown fox jumps over" &&
                              back[1].Op == PP.SO_MOVE && back[1].A == 100 && back[1].B == 32767 && back[3].A == 250,
                              "PATCH: the SMK's steps read back as typed (a new PC adopts them)");
                        PatchBook ad = new PatchBook(null);
                        ad.Adopt(cp.Pads, cp.Knobs, cp.Pool, cp.Titles);
                        Check(ad.Pad[0, 2].Text == "Hello\n" && ad.Pad[0, 0].Title == "VOL UP" && ad.Knob[0, 3].D == 0x50 &&
                              ad.Pad[1, 5].Steps.Count == 5 && ad.Pad[1, 5].Col == 3, "PATCH: adopted from the SMK's bytes");
                        {   // CLICK + DRAG, ENTER after a key string, copy and paste, the shortcut box (a book of their own)
                            PatchBook nb = new PatchBook(null);
                            PPad dg = nb.Pad[3, 0]; dg.T = PP.PK_DRAG; dg.A = 1; dg.X = 1000; dg.Y = 2000; dg.X2 = 9000; dg.Y2 = 6000;
                            PPad en = nb.Pad[3, 1]; en.T = PP.PK_TEXT; en.Text = "ok"; en.Enter = true;
                            PatchBook.Compiled cd = nb.Compile();
                            int dsq = cd.Pads[3][2], esq = cd.Pads[3][12 + 2];
                            List<PStep> dst = PatchBook.Decode(cd.Pool, dsq);
                            PStep dl = null;
                            foreach (PStep s in dst) if (s.Op == PP.SO_MOVE) dl = s;
                            Check(cd.Error == null && cd.Pads[3][0] == PP.PK_DRAG && cd.Pool[dsq][0] == PP.SO_MOVEX &&
                                  (cd.Pool[dsq][1] | cd.Pool[dsq][2] << 8) == 1000 && cd.Pool[dsq][9] == PP.SO_BTNDN && cd.Pool[dsq][10] == 1 &&
                                  dst[dst.Count - 1].Op == PP.SO_BTNUP && dl != null && dl.A == 9000 && dl.B == 6000,
                                  "PATCH: CLICK + DRAG: to the start, LEFT down, moved, up at the target");
                            Check(cd.Pool[esq][0] == PP.SO_CHAR && cd.Pool[esq][3] == PP.SO_CHAR && cd.Pool[esq][6] == PP.SO_KEY &&
                                  cd.Pool[esq][7] == 0 && cd.Pool[esq][8] == 0x28 && cd.Pool[esq][9] == PP.SO_END,
                                  "PATCH: a key string with ENTER at the end");
                            PatchBook na = new PatchBook(null);
                            na.Adopt(cd.Pads, cd.Knobs, cd.Pool, cd.Titles);
                            PatchBook nr = new PatchBook(null);
                            nr.Deser(nb.Ser().Split('\n'));
                            Check(na.Pad[3, 0].T == PP.PK_DRAG && na.Pad[3, 0].X == 1000 && na.Pad[3, 0].Y == 2000 && na.Pad[3, 0].X2 == 9000 &&
                                  na.Pad[3, 0].Y2 == 6000 && na.Pad[3, 0].A == 1 && na.Pad[3, 1].Enter && na.Pad[3, 1].Text == "ok" &&
                                  nr.Pad[3, 0].X2 == 9000 && nr.Pad[3, 0].Y2 == 6000 && nr.Pad[3, 1].Enter && nr.Ser() == nb.Ser(),
                                  "PATCH: the drag and ENTER kept in patch.ini and adopted from the SMK");
                            PPad cpy = PatchBook.CopyOf(pb.Pad[1, 5], 5);
                            cpy.Steps.Clear();
                            PPad own = PatchBook.CopyOf(pb.Pad[0, 0], 0);
                            PKnob kc = PatchBook.CopyOf(pb.Knob[0, 3], 0);
                            Check(pb.Pad[1, 5].Steps.Count == 5 && cpy.Col == 3 && own.Col == 1 && own.Title == "VOL UP" && own.A == 20 &&
                                  kc.Col == 1 && kc.T == PP.KT_CWKEY && kc.D == 0x50 && PatchBook.CopyOf(new PPad(), 4).Col == 0,
                                  "PATCH: a copy is its own (steps cloned), ITS OWN colour kept as it looks");
                            bool known = true;
                            foreach (Keys kk in new Keys[] { Keys.C, Keys.D0, Keys.F5, Keys.F24, Keys.Return, Keys.OemQuestion, Keys.Delete,
                                                             Keys.Left, Keys.VolumeUp, Keys.Add, Keys.NumPad7 })
                                known &= PP.KeyIndex(KeyCatch.Usage(kk)) >= 0;
                            Check(known && KeyCatch.Usage(Keys.C) == 0x06 && KeyCatch.Usage(Keys.F5) == 0x3E && KeyCatch.Usage(Keys.D0) == 0x27 &&
                                  KeyCatch.Usage(Keys.ControlKey) == 0 && KeyCatch.Usage(Keys.LWin) == 0,
                                  "PATCH: the shortcut box: the PC's keys as the SMK's (a modifier alone: none)");
                            // a knob's big view (bits 6 / 7 of its cp); a TYPE TEXT step with ENTER after it
                            PatchBook vb = new PatchBook(null);
                            PKnob ve = vb.Knob[0, 0]; ve.T = PP.KT_CWKEY; ve.B = 0x4F; ve.D = 0x50; ve.View = 1; ve.Ch = 2;
                            PKnob va = vb.Knob[0, 1]; va.T = PP.KT_CC; va.A = 7; va.View = 2;
                            PPad tm = vb.Pad[0, 0]; tm.T = PP.PK_MULTI;
                            PStep ts1 = new PStep(); ts1.Op = PP.SO_TYPE; ts1.S = "ab"; ts1.B = 1; tm.Steps.Add(ts1);
                            PStep ts2 = new PStep(); ts2.Op = PP.SO_TYPE; ts2.S = "c"; tm.Steps.Add(ts2);
                            PatchBook.Compiled vc = vb.Compile();
                            int vsq = vc.Pads[0][2];
                            PatchBook vr = new PatchBook(null);
                            vr.Adopt(vc.Pads, vc.Knobs, vc.Pool, vc.Titles);
                            PatchBook vd = new PatchBook(null);
                            vd.Deser(vb.Ser().Split('\n'));
                            Check(vc.Knobs[0][1] == (2 | 0x40) && vc.Knobs[0][8] == 0x80 && vr.Knob[0, 0].View == 1 && vr.Knob[0, 0].Ch == 2 &&
                                  vr.Knob[0, 1].View == 2 && vd.Knob[0, 0].View == 1 && vd.Knob[0, 1].View == 2,
                                  "PATCH: a knob's big view (ENCODER / ARROWS) sent, adopted, kept");
                            Check(vc.Pool[vsq][6] == PP.SO_KEY && vc.Pool[vsq][8] == 0x28 && vc.Pool[vsq][9] == PP.SO_CHAR &&
                                  vr.Pad[0, 0].Steps.Count == 2 && vr.Pad[0, 0].Steps[0].B == 1 && vr.Pad[0, 0].Steps[1].B == 0 &&
                                  vd.Pad[0, 0].Steps[0].B == 1, "PATCH: a TYPE TEXT step with ENTER after it");
                            // SYSEX: the hex (F0 / F7 added), a pad on BOTH ports, a multi-action step; read back
                            string sw;
                            List<byte> sx = PP.SysEx("7e 7f 06 01", out sw), sbad = PP.SysEx("F0 7E 80 F7", out sw);
                            PatchBook xb = new PatchBook(null);
                            PPad xp = xb.Pad[1, 2]; xp.T = PP.PK_SYSEX; xp.Port = 2; xp.Text = "F0 7E 7F 06 01 F7";
                            PPad xm = xb.Pad[1, 3]; xm.T = PP.PK_MULTI;
                            PStep xs = new PStep(); xs.Op = PP.SO_SYSEX; xs.S = "F0 43 10 4C 00 00 7E 00 F7"; xm.Steps.Add(xs);
                            PStep xd = new PStep(); xd.Op = PP.SO_DELAY; xd.A = 50; xm.Steps.Add(xd);
                            PatchBook.Compiled xc = xb.Compile();
                            int xq = xc.Pads[1][24 + 2];
                            PatchBook xa = new PatchBook(null);
                            xa.Adopt(xc.Pads, xc.Knobs, xc.Pool, xc.Titles);
                            Check(sx != null && PP.Hex(sx) == "F0 7E 7F 06 01 F7" && sbad == null && sw.Contains("80") &&
                                  xc.Pads[1][24] == PP.PK_SYSEX && (xc.Pads[1][25] >> 4) == 2 && xc.Pool[xq][0] == PP.SO_SX &&
                                  xc.Pool[xq][1] == 0xF0 && xc.Pool[xq][2] == 0x7E && xc.Pool[xq][7] == 0x01 && xc.Pool[xq][8] == 0xF7 &&
                                  xc.Pool[xq][9] == PP.SO_END,
                                  "PATCH: a SYSEX pad: its bytes two a step, on its port");
                            Check(xa.Pad[1, 2].T == PP.PK_SYSEX && xa.Pad[1, 2].Text == "F0 7E 7F 06 01 F7" && xa.Pad[1, 2].Port == 2 &&
                                  xa.Pad[1, 3].Steps.Count == 2 && xa.Pad[1, 3].Steps[0].Op == PP.SO_SYSEX &&
                                  xa.Pad[1, 3].Steps[0].S == "F0 43 10 4C 00 00 7E 00 F7" && xa.Pad[1, 3].Steps[1].A == 50,
                                  "PATCH: SYSEX pads and steps adopted from the SMK's bytes");
                            // window points: a MOVE pad, a CLICK at a point, a drag (start and target), a step's MOVE
                            FakeWindows spw = new FakeWindows();
                            WinInfo srm = FakeWindows.W(41, "Serum.exe", "Serum (Inst 1)", "VSTGUI", 200, 150, 900, 650);
                            spw.L.Add(srm);
                            spw.Fg = srm;
                            PatchBook wb = new PatchBook(null);
                            PSpot sp1 = PSpot.In(srm, 320, 190), sp2 = PSpot.In(srm, 600, 400);
                            PPad wm = wb.Pad[2, 0]; wm.T = PP.PK_MOVE; wm.W = sp1;
                            PPad wc = wb.Pad[2, 1]; wc.T = PP.PK_RIGHT; wc.AtPoint = true; wc.W = sp2;
                            PPad wd = wb.Pad[2, 2]; wd.T = PP.PK_DRAG; wd.A = 1; wd.W = sp1; wd.W2 = sp2;
                            PPad wx = wb.Pad[2, 3]; wx.T = PP.PK_MULTI;
                            PStep wst = new PStep(); wst.Op = PP.SO_MOVE; wst.W = sp2; wx.Steps.Add(wst);
                            PatchBook.Compiled wcmp = wb.Compile();
                            int q0 = wcmp.Pads[2][2], q1 = wcmp.Pads[2][14], q2 = wcmp.Pads[2][26], q3 = wcmp.Pads[2][38];
                            Check(wcmp.Error == null && wcmp.Spots.Count == 5 && (wcmp.Pads[2][1] & 0x40) != 0 &&
                                  wcmp.Pool[q0][0] == PP.SO_SPOT && wcmp.Pool[q0][1] == 0 && wcmp.Pool[q0][3] == PP.SO_END &&
                                  (wcmp.Pads[2][13] & 0x40) != 0 && wcmp.Pool[q1][3] == PP.SO_BTNDN && wcmp.Pool[q1][4] == 2 &&
                                  wcmp.Pool[q2][0] == PP.SO_SPOT && wcmp.Pool[q2][9] == PP.SO_DELAY && wcmp.Pool[q2][12] == PP.SO_SPOT &&
                                  wcmp.Pool[q2][14] == 1 && wcmp.Pool[q3][0] == PP.SO_SPOT && wcmp.Pool[q3][1] == 4,
                                  "PATCH: window points compiled as SPOT steps (a drag's target glided)");
                            PatchBook wr = new PatchBook(null);
                            wr.Deser(wb.Ser().Split('\n'));
                            Check(wr.Pad[2, 0].W != null && wr.Pad[2, 0].W.DX == 120 && wr.Pad[2, 0].W.DY == 40 &&
                                  wr.Pad[2, 0].W.Title == "Serum (Inst 1)" && wr.Pad[2, 2].W2.DX == 400 &&
                                  wr.Pad[2, 3].Steps[0].W.Exe == "Serum.exe" && wr.Ser() == wb.Ser(),
                                  "PATCH: window points kept in patch.ini");
                            // the SMK asks where spot 1 is (run 2): Serum moved to 500, 300: the point moved with it
                            IWindows ow = rh.Win;
                            bool oo = rh.ForceOnline;
                            rh.Win = spw;
                            rh.ForceOnline = true;
                            rh.SpotsForTests(wb);
                            srm.L = 500; srm.T = 300; srm.R = 1200; srm.B = 800;
                            rs.Clear();
                            rh.FeedForTests(Proto.Msg(PP.SPOT_UP, 1, 1, 2));
                            int ex, ey;
                            PP.Norm(500 + 400, 300 + 250, out ex, out ey);
                            byte[] sa = rs.Count > 0 ? rs[rs.Count - 1] : new byte[8];
                            bool spotOk = sa[0] == PP.SPOT_AT && sa[2] == 2 && sa[3] == 1 && (sa[4] | sa[5] << 8) == ex && (sa[6] | sa[7] << 8) == ey;
                            spw.L.Clear();
                            spw.Fg = null;
                            rs.Clear();
                            rh.FeedForTests(Proto.Msg(PP.SPOT_UP, 1, 1, 2));
                            byte[] sn = rs.Count > 0 ? rs[rs.Count - 1] : new byte[8];
                            Check(spotOk && sn[0] == PP.SPOT_AT && sn[3] == 0, "PATCH: the SMK asks where a window spot is: there now, or not found");
                            // drag knobs: MOUSE DRAG (no spot), CLICK DRAG at a screen point, CLICK DRAG SNAP in a window
                            PatchBook kb = new PatchBook(null);
                            PKnob km = kb.Knob[0, 0]; km.T = PP.KT_MDRAG; km.A = 1; km.B = 6; km.D = 2;
                            PKnob kc2 = kb.Knob[0, 1]; kc2.T = PP.KT_CDRAG; kc2.B = 3; kc2.D = 1; kc2.X = 1000; kc2.Y = 2000; kc2.WinMode = false;
                            PKnob ks = kb.Knob[0, 2]; ks.T = PP.KT_CSNAP; ks.B = 2; ks.D = 4; ks.W = PSpot.In(srm, 640, 380);
                            PKnob kn = kb.Knob[0, 3]; kn.T = PP.KT_CDRAG; kn.B = 2; kn.D = 1;
                            PatchBook.Compiled kcmp = kb.Compile();
                            byte[] kby = kcmp.Knobs[0];
                            Check(kby[0] == PP.KT_MDRAG && kby[2] == 1 && kby[3] == 6 && kby[4] == 0xFF && kby[5] == 2 &&
                                  kby[7] == PP.KT_CDRAG && kby[11] == 0 && kby[12] == 1 && kby[14] == PP.KT_CSNAP && kby[18] == 1 && kby[19] == 4 &&
                                  kby[21] == PP.KT_CDRAG && kby[25] == 0xFF && kcmp.Spots.Count == 2 && kcmp.Spots[0].Screen &&
                                  kcmp.Spots[0].NX == 1000 && kcmp.Spots[1].Title == "Serum (Inst 1)",
                                  "PATCH: drag knobs compiled (axis, speed, spot, button; no spot: 0xFF)");
                            spw.L.Add(srm);
                            spw.Fg = srm;
                            rh.SpotsForTests(kb);
                            rs.Clear();
                            rh.FeedForTests(Proto.Msg(PP.SPOT_UP, 1, 0, 0x81));   // (knob 2's screen spot)
                            byte[] ka = rs.Count > 0 ? rs[rs.Count - 1] : new byte[8];
                            Check(ka[0] == PP.SPOT_AT && ka[2] == 0x81 && ka[3] == 1 && (ka[4] | ka[5] << 8) == 1000 && (ka[6] | ka[7] << 8) == 2000,
                                  "PATCH: a drag knob's screen spot answered as it is");
                            // SEQ REC + K4 on the SMK: the pointer (in Serum) saved as K4's spot, kept, sent
                            rh.ForceOnline = false;                        // (offline: the save is kept, nothing pushed)
                            FakePointer kp = new FakePointer();
                            IPointer op = rh.Ptr;
                            PatchBook opb = rh.PB;
                            rh.Ptr = kp;
                            kp.X = 700; kp.Y = 500;
                            rh.PB = kb;
                            int kSaved = -1;
                            rh.KnobSaved = delegate(int pg, int kn2, PKnob kc3) { kSaved = pg * 8 + kn2; };
                            rh.FeedForTests(Proto.Msg(PP.KSAVE_UP, 1, 0, 3));
                            Check(kSaved == 3 && kb.Knob[0, 3].W != null && kb.Knob[0, 3].W.DX == 200 && kb.Knob[0, 3].W.DY == 200 &&
                                  kb.Knob[0, 3].HasSpot, "PATCH: SEQ REC + a drag knob on the SMK: the pointer saved as its spot (in its window)");
                            rh.KnobSaved = null;
                            rh.PB = opb;
                            rh.Ptr = op;
                            rh.Win = ow;
                            rh.ForceOnline = oo;
                        }
                        // the link: the SMK's (empty) pages come up; the master copy goes down, only what differs
                        rh.PB = pb;
                        rh.ForceOnline = true;
                        rh.NoLaunch = true;
                        rs.Clear();
                        rh.Handle(Proto.Msg(PP.INFO_UP, 1, 0, 1, 0, 0, 0, 0, 0, 1));
                        for (int ppg = 0; ppg < 16; ppg++) {
                            for (int pbk = 0; pbk < 4; pbk++) { byte[] u = Proto.Msg(PP.PADS_UP, 1, (byte)ppg, (byte)(4 * pbk), 4); rh.Handle(u); }
                            rh.Handle(Proto.Msg(PP.KNOBS_UP, 1, (byte)ppg));
                        }
                        Check(rs.Count == 0, "PATCH: nothing sent until the SMK's pages are all up");
                        for (int psq = 0; psq < 64; psq++) rh.Handle(Proto.Msg(PP.SEQ_UP, 1, (byte)psq));
                        int pads = 0, knobs = 0, seqs = 0, tts = 0, names = 0;
                        foreach (byte[] m in rs) {
                            if (m[0] == PP.PADS) pads++;
                            if (m[0] == PP.KNOBS) knobs++;
                            if (m[0] == PP.SEQ) seqs++;
                            if (m[0] == PP.STITLES) tts++;
                            if (m[0] == Proto.TITLES && m[2] == (PP.TK_PPAGE | Proto.EXACT)) names++;
                        }
                        Check(pads == 3 && knobs == 1 && seqs == 4 && tts == 55 && names == 6 && rh.PPSeen && rh.PPTitlesOk,
                              "PATCH: link-up: 3 pad blocks, 1 knob page, 4 sequences, the titles (CRC differs), the names");
                        byte[] pm = rs.Find(delegate(byte[] m) { return m[0] == PP.PADS && m[2] == 0; });
                        Check(pm != null && pm[3] == 0 && pm[4] == 4 && pm[5] == PP.PK_CC && pm[5 + 12] == PP.PK_KEY, "PATCH: PADS page, first, n, 4 x 12");
                        // the SMK echoes what it keeps: the same; nothing more to send
                        rs.Clear();
                        Check(rh.PushPatch(false) > 0, "PATCH: a push before the echoes: all again");
                        PatchBook.Compiled cc = pb.Compile();
                        for (int ppg = 0; ppg < 16; ppg++) {
                            for (int pbk = 0; pbk < 4; pbk++) {
                                byte[] u = Proto.Msg(PP.PADS_UP, 1, (byte)ppg, (byte)(4 * pbk), 4);
                                Array.Copy(cc.Pads[ppg], 48 * pbk, u, 5, 48);
                                rh.Handle(u);
                            }
                            byte[] kk = Proto.Msg(PP.KNOBS_UP, 1, (byte)ppg);
                            Array.Copy(cc.Knobs[ppg], 0, kk, 3, 56);
                            rh.Handle(kk);
                        }
                        for (int psq = 0; psq < 64; psq++) { byte[] u = Proto.Msg(PP.SEQ_UP, 1, (byte)psq); Array.Copy(cc.Pool[psq], 0, u, 3, 48); rh.Handle(u); }
                        uint crc = PP.Crc32(cc.Titles);
                        rh.Handle(Proto.Msg(PP.INFO_UP, 1, 0, 1, (byte)crc, (byte)(crc >> 8), (byte)(crc >> 16), (byte)(crc >> 24), 1, 1));
                        rs.Clear();
                        Check(rh.PushPatch(false) == 6 && rs.Count == 6, "PATCH: the SMK has it all: only the page names again");
                        // the SMK opens an app: the pad's, a step's
                        rh.Handle(Proto.Msg(PP.RUN, 1, 2, 0, 0));
                        Check(rh.LastRun == @"C:\Windows\explorer.exe", "PATCH: RUN: the pad's app");
                        rh.Handle(Proto.Msg(PP.RUN, 1, 0xFF, 0xFF, 0));
                        Check(rh.LastRun == @"C:\Windows\notepad.exe", "PATCH: RUN: a step's app");
                        int sk = -1, si = -1;
                        rh.SmkSelected = delegate(int kind, int i) { sk = kind; si = i; };
                        rh.Handle(Proto.Msg(Proto.SELECT_UP, 1, PP.SK_PAD, 21));
                        Check(sk == PP.SK_PAD && si == 21, "PATCH: SELECT_UP a PATCH pad (page 2 pad 6)");
                        rh.Handle(Proto.Msg(Proto.SELECT_UP, 1, PP.SK_SHOWN, 8, 3));
                        Check(sk == PP.SK_SHOWN && si == (8 | 3 << 8), "SELECT_UP 8: the page the SMK shows (PATCH 4)");
                        rh.Handle(Proto.Msg(Proto.SELECT_UP, 1, PP.SK_FADER, 9));
                        Check(sk == PP.SK_FADER && si == 9, "SELECT_UP 9: a PATCH fader (page 3 fader 2)");
                        {   // (faders) the PATCH faders and bend: kept, compiled, pushed; SYSTEM VOLUME set and watched; DRAG SNAP; MUTE
                            PatchBook fb = new PatchBook(Path.Combine(dir, "fpatch.ini"));
                            PFader f1 = fb.Fader[2, 1];
                            f1.T = PP.FT_CC; f1.Ch = 2; f1.A = 11; f1.B = 10; f1.C = 100; f1.Title = "FILTER"; f1.Col = 5;
                            PFader f2 = fb.Fader[PP.ALL, 0];
                            f2.T = PP.FT_VOL; f2.A = PP.FV_APP; f2.App = "chrome";
                            fb.Fader[PP.ALL, 3].T = PP.FT_VOL;             // (MASTER)
                            fb.Bend[2].T = PP.BT_JOG; fb.Bend[2].UpMods = 1; fb.Bend[2].UpKey = 0x1D; fb.Bend[2].DnKey = 0x1C; fb.Bend[2].Speed = 3;
                            fb.Bend[PP.ALL].T = PP.BT_DRAG; fb.Bend[PP.ALL].Speed = 5; fb.Bend[PP.ALL].Btn = 2;
                            PatchBook fr = new PatchBook(Path.Combine(dir, "fpatch2.ini"));
                            fr.Deser(fb.Ser().Split(new[] { "\r\n", "\n" }, StringSplitOptions.None));
                            PFader g1 = fr.Fader[2, 1], g2 = fr.Fader[PP.ALL, 0];
                            Check(g1.T == PP.FT_CC && g1.Ch == 2 && g1.A == 11 && g1.B == 10 && g1.C == 100 && g1.Title == "FILTER" && g1.Col == 5 &&
                                  g2.T == PP.FT_VOL && g2.A == PP.FV_APP && g2.App == "chrome" && fr.Bend[2].T == PP.BT_JOG && fr.Bend[2].UpMods == 1 &&
                                  fr.Bend[2].UpKey == 0x1D && fr.Bend[2].DnKey == 0x1C && fr.Bend[2].Speed == 3 && fr.Bend[PP.ALL].T == PP.BT_DRAG &&
                                  fr.Bend[PP.ALL].Btn == 2 && fr.Bend[PP.ALL].Speed == 5 && fr.PageUsed(2) && !fr.PageUsed(3),
                                  "FADERS: patch.ini keeps the faders, the bend, ALL PAGES'");
                            bool fa;
                            Check(fr.FaderOn(2, 1, out fa) == g1 && !fa && fr.FaderOn(2, 0, out fa) == g2 && fa && !fr.FaderOn(2, 2, out fa).Used &&
                                  fr.BendOn(2, out fa).T == PP.BT_JOG && !fa && fr.BendOn(7, out fa).T == PP.BT_DRAG && fa,
                                  "FADERS: a page's own wins, else ALL PAGES'");
                            PatchBook.Compiled fc = fr.Compile();
                            byte[] fs2 = fc.Faders[2], sa = fc.Faders[PP.ALL];
                            Check(fs2[7] == PP.FT_CC && fs2[8] == 2 && fs2[9] == 11 && fs2[10] == 10 && fs2[11] == 100 && fs2[13] == 5 &&
                                  fs2[28 + 6] == 'F' && fs2[28 + 11] == 'R' && fs2[52] == PP.BT_JOG && fs2[53] == 1 && fs2[54] == 0x1D && fs2[56] == 0x1C &&
                                  fs2[57] == 3 && sa[0] == PP.FT_VOL && sa[2] == PP.FV_APP && sa[28] == 'C' && sa[33] == 'E' && sa[21] == PP.FT_VOL &&
                                  sa[23] == PP.FV_MASTER && sa[52] == PP.BT_DRAG && sa[53] == 5 && sa[54] == 2,
                                  "FADERS: the bytes the SMK keeps (slot, title: the app's when none, bend)");
                            // the SMK sends its (empty) sets: what differs goes down
                            PatchBook opb2 = rh.PB;
                            rh.PB = fr;
                            for (int s = 0; s < PP.FSETS; s++) rh.Handle(Proto.Msg(PP.FADERS_UP, 1, (byte)s));
                            rs.Clear();
                            rh.PushPatch(false);
                            List<byte[]> fm = rs.FindAll(delegate(byte[] m) { return m[0] == PP.FADERS; });
                            Check(rh.PFadSeen && fm.Count == 2 && fm[0][2] == 2 && fm[1][2] == PP.ALL && fm[0][3 + 7] == PP.FT_CC,
                                  "FADERS: link-up: the 2 sets that differ go down");
                            {
                                byte[] u = Proto.Msg(PP.FADERS_UP, 1, 2);
                                Array.Copy(fs2, 0, u, 3, PP.FREC);
                                rh.Handle(u);
                                u = Proto.Msg(PP.FADERS_UP, 1, PP.ALL);
                                Array.Copy(sa, 0, u, 3, PP.FREC);
                                rh.Handle(u);
                            }
                            rs.Clear();
                            rh.PushPatch(false);
                            Check(rs.FindAll(delegate(byte[] m) { return m[0] == PP.FADERS; }).Count == 0, "FADERS: echoed: nothing more");
                            // SYSTEM VOLUME: the SMK's fader sets the level; the page's levels watched, sent when they change
                            FakeAudio fx = new FakeAudio();
                            IAudioLevels oau = rh.Audio;
                            rh.Audio = fx;
                            rh.Handle(Proto.Msg(PP.FMOVE_UP, 1, PP.ALL, 0, 127));
                            rh.Handle(Proto.Msg(PP.FMOVE_UP, 1, PP.ALL, 3, 64));
                            rh.Handle(Proto.Msg(PP.FMOVE_UP, 1, 2, 1, 64));   // (a CC fader: the SMK sends it itself)
                            Check(fx.Take() == "set app:chrome 100; set MASTER 50", "FADERS: FMOVE_UP: APP (chrome) 100 %, MASTER 50 %; a CC fader not");
                            fx.Lv["MASTER"] = 25; fx.Lv["app:chrome"] = 80;
                            rs.Clear();
                            rh.Handle(Proto.Msg(PP.FGET_UP, 1, 5));
                            List<byte[]> fv = rs.FindAll(delegate(byte[] m) { return m[0] == PP.FVAL; });
                            Check(fv.Count == 2 && fv[0][2] == PP.ALL && fv[0][3] == 0 && fv[0][4] == 102 && fv[1][3] == 3 && fv[1][4] == 32,
                                  "FADERS: FGET_UP page 6: ALL PAGES' levels down (80 % = 102, 25 % = 32)");
                            rs.Clear();
                            Check(rh.FaderPoll() == 0 && rs.Count == 0, "FADERS: unchanged: nothing sent");
                            fx.Lv["MASTER"] = 75;
                            Check(rh.FaderPoll() == 1 && rs.Count == 1 && rs[0][3] == 3 && rs[0][4] == 95, "FADERS: changed in Windows: sent (75 % = 95)");
                            rh.Handle(Proto.Msg(PP.FGET_UP, 1, 0xFF));
                            fx.Lv["MASTER"] = 10;
                            Check(rh.FaderPoll() == 0, "FADERS: FGET_UP none: not watched");
                            // MUTE pads (OPEN APP sys:mute:..)
                            fr.Pad[4, 0].T = PP.PK_APP; fr.Pad[4, 0].App = Helper.MUTE + "master";
                            fr.Pad[4, 1].T = PP.PK_APP; fr.Pad[4, 1].App = Helper.MUTE + "app:Spotify.exe";
                            rh.Handle(Proto.Msg(PP.RUN, 1, 4, 0, 0));
                            rh.Handle(Proto.Msg(PP.RUN, 1, 4, 1, 0));

                            Check(fx.Take() == "mute MASTER; mute app:spotify.exe" && Helper.MuteName(Helper.MUTE + "app:Spotify.exe") == "MUTE SPOTIFY",
                                  "FADERS: MUTE pads: MASTER, an app");
                            rh.Audio = oau;
                            // the bend's MOUSE DRAG SNAP (ALL PAGES': right button, speed 5)
                            FakePointer bp = new FakePointer();
                            IPointer obp = rh.Ptr;
                            rh.Ptr = bp;
                            rh.NoBendTimer = true;
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0x00, 0x20, 0));   // (+8192: full up)
                            Check(bp.Take() == "get; input " + Native.RIGHTDOWN && rh.BendDragging, "BEND: DRAG: off the centre: the button down where it is");
                            rh.BendTick(); rh.BendTick();
                            string fmv = bp.Take();
                            Check(fmv.StartsWith("move 0,-") && bp.Y < 400, "BEND: DRAG: bent up: the pointer up (" + fmv + ")");
                            int y1 = bp.Y;
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0x00, 0xF4, 0));   // (-3072: down, slower)
                            rh.BendTick();
                            Check(bp.Y > y1 && bp.Y - y1 < 400 - y1, "BEND: DRAG: bent down: down, slower");
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0, 0, 0));
                            bp.Take();
                            rh.BendTick();
                            Check(bp.Take() == "" && rh.BendDragging, "BEND: DRAG: at the centre: held for 300 ms");
                            rh.BendCentreForTests();
                            rh.BendTick();
                            Check(bp.Take() == "input " + Native.RIGHTUP + "; set 500,400" && !rh.BendDragging,
                                  "BEND: DRAG: 300 ms at the centre: the button up, the pointer back where it started");
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0x00, 0x10, 0));
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0, 0, 1));
                            Check(bp.Take() == "get; input " + Native.RIGHTDOWN + "; input " + Native.RIGHTUP + "; set 500,400",
                                  "BEND: DRAG: the page left (now): up and back at once");
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, 2, 0x00, 0x10, 0));   // (page 3's bend is a JOG: the SMK's)
                            Check(bp.Take() == "" && !rh.BendDragging, "BEND: not a DRAG: nothing");
                            {   // the rate: 1 px steps just past the dead zone, rising smoothly with the bend, the speed only at the top
                                double r0 = Helper.BendRate(500, 5), r1 = Helper.BendRate(2000, 5), r2 = Helper.BendRate(5000, 5),
                                       r3 = Helper.BendRate(8192, 5), s16 = Helper.BendRate(500, 16);
                                Check(r0 < 0.25 && r0 >= 0.2 && r1 > r0 && r2 > r1 && r3 > r2 && Math.Abs(r3 - 5 / 8.0 * 11.5) < 0.01 && s16 < 0.3,
                                      "BEND: DRAG speed: 0.2 px a tick past the dead zone (1 px steps), up to speed / 8 x 11.5 (" +
                                      r0.ToString("0.00") + " " + r1.ToString("0.00") + " " + r2.ToString("0.00") + " " + r3.ToString("0.00") + ")");
                            }
                            // DRAG left / right, not snapped back: bent up: right; at the centre: up at once, the pointer left there

                            fr.Bend[PP.ALL].Axis = 1; fr.Bend[PP.ALL].NoSnap = true; fr.Bend[PP.ALL].Btn = 1;
                            bp.X = 500; bp.Y = 400;
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0x00, 0x20, 0));
                            rh.BendTick();
                            string hmv = bp.Take();
                            Check(hmv.StartsWith("get; down; move ") && bp.X > 500 && bp.Y == 400, "BEND: DRAG left / right: bent up: right (" + hmv + ")");
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0, 0, 0));
                            int hx = bp.X;
                            Check(bp.Take() == "up" && !rh.BendDragging && bp.X == hx, "BEND: DRAG, no snap back: at the centre: up at once, left there");
                            // MOVE only (no button), up / down: bent down: down, no button; not snapped back
                            fr.Bend[PP.ALL].Axis = 0; fr.Bend[PP.ALL].Btn = 0;
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0x00, 0xE0, 0));   // (-8192)
                            rh.BendTick();
                            int my = bp.Y;
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0, 0, 0));
                            string mmv = bp.Take();
                            Check(mmv.StartsWith("get; move 0,") && !mmv.Contains("down") && !mmv.Contains("up") && my > 400 && bp.Y == my,
                                  "BEND: MOVE only: no button, bent down: down, left there (" + mmv + ")");
                            // MOVE, snapped back
                            fr.Bend[PP.ALL].NoSnap = false;
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0x00, 0x20, 0));
                            rh.BendTick();
                            rh.Handle(Proto.Msg(PP.BEND_UP, 1, PP.ALL, 0, 0, 0));
                            rh.BendCentreForTests();
                            rh.BendTick();
                            Check(bp.Take().EndsWith("set " + hx + "," + my) && !rh.BendDragging, "BEND: MOVE, snap back: the pointer back after 300 ms");
                            PatchBook fr2 = new PatchBook(Path.Combine(dir, "fpatch3.ini"));
                            fr.Bend[PP.ALL].NoSnap = true; fr.Bend[PP.ALL].Axis = 1;
                            fr2.Deser(fr.Ser().Split(new[] { "\r\n", "\n" }, StringSplitOptions.None));
                            byte[] bb = fr2.Compile().Faders[PP.ALL];
                            Check(fr2.Bend[PP.ALL].Btn == 0 && fr2.Bend[PP.ALL].NoSnap && fr2.Bend[PP.ALL].Axis == 1 &&
                                  bb[52] == PP.BT_DRAG && bb[54] == 0 && bb[55] == 1 && bb[56] == 1 && fr2.Bend[PP.ALL].DragName() == "MOVE H",
                                  "BEND: MOVE left / right, no snap: kept, the SMK's bytes (button 0, c 1, d 1)");

                            rh.NoBendTimer = false;
                            rh.Ptr = obp;
                            rh.PB = opb2;
                        }

                        {   // the PATCH tab's knob, as the SMK's: an endless one lit round its pointer at the start (lower left: 145 degrees),
                            // the track black, the gap at the bottom the card, the cap grey metal
                            Bitmap kb = SmkKnob.Make(25, 0, true, SmkKnob.COL[0], Color.FromArgb(40, 40, 40));
                            int n = kb.Width, c0 = n / 2;
                            Color start = kb.GetPixel(c0 - 18, c0 + 12), top = kb.GetPixel(c0, c0 - 22), gap = kb.GetPixel(c0, c0 + 22),
                                  cap = kb.GetPixel(c0 - 5, c0 - 5);
                            Check(start.R > 200 && start.G < 80 && top.R < 20 && top.G < 20 && gap.R == 40 && gap.G == 40 &&
                                  Math.Abs(cap.R - cap.G) < 4 && cap.R > 100, "PATCH: the knob drawn as the SMK's (arc, track, gap, metal cap)");
                        }
                        {   // V2 (V2Link.cs) against a simulated SMK: CAPABILITY_SYNC at HELLO, DISCOVER: REGISTER (the ids), the
                            // handle kept from RESULT, TRIGGER runs the action and answers RESULT; an unknown handle: UNAVAILABLE;
                            // another version: dropped; HELLO again: the handles gone until registered again
                            List<byte[]> v2s = new List<byte[]>();
                            Action<byte[]> was = rh.Sent;
                            rh.Sent = delegate(byte[] b2) { if (b2[0] == V2.ENV) v2s.Add(b2); };
                            int ran = 0;
                            V2Trigger got = null;
                            V2Action va = rh.V2Add("com.arbi.test", "ping", delegate(V2Trigger t) { ran++; got = t; return V2.SUCCESS; });
                            Check(v2s.Count == 0 && !rh.V2On, "V2: nothing sent before the SMK speaks V2");
                            rh.Handle(Proto.Msg(Proto.HELLO, 1));
                            Check(v2s.Count == 1 && v2s[0][2] == V2.VER && v2s[0][3] == V2.CAPS && v2s[0][4] == 6 && v2s[0][5] == 2 &&
                                  v2s[0][7] == (byte)V2.CAPS_DECK, "V2: CAPABILITY_SYNC at the SMK's HELLO");
                            v2s.Clear();
                            rh.V2Retry();
                            Check(v2s.Count == 1 && v2s[0][3] == V2.CAPS, "V2: no answer yet: CAPABILITY_SYNC again (the ping)");
                            v2s.Clear();
                            rh.Handle(V2.Msg(1, V2.CAPS, 2, 0, 7, 0, 16, 59));
                            int v2n = v2s.Count;
                            rh.V2Retry();
                            Check(v2s.Count == v2n, "V2: answered: not asked again");
                            rh.Handle(V2.Msg(2, V2.DISCOVER));
                            string rid = v2s.Count == 1 ? Encoding.ASCII.GetString(v2s[0], 6, v2s[0][4] - 1) : "";
                            Check(rh.V2On && rh.V2SmkCaps == 7 && rh.V2Slots == 16 && v2s.Count == 1 && v2s[0][3] == V2.REGISTER &&
                                  v2s[0][5] == 0 && rid == "com.arbi.test\0ping\0", "V2: DISCOVER: REGISTER com.arbi.test / ping");
                            rh.Handle(V2.Msg(3, V2.RESULT, 0, V2.SUCCESS, 5));
                            Check(va.Handle == 5, "V2: the handle from the SMK's RESULT");
                            v2s.Clear();
                            rh.Handle(V2.Msg(4, V2.TRIGGER, 9, 5, V2.T_TURN, 0xFD, 0xFF, 6, 2, 1));
                            Check(ran == 1 && got != null && got.Type == V2.T_TURN && got.Value == -3 && got.Kind == 6 && got.Page == 2 &&
                                  got.Index == 1 && v2s.Count == 1 && v2s[0][3] == V2.RESULT && v2s[0][5] == 9 &&
                                  v2s[0][6] == V2.SUCCESS && v2s[0][7] == 5, "V2: TRIGGER runs the action, RESULT back");
                            v2s.Clear();
                            rh.Handle(V2.Msg(5, V2.TRIGGER, 10, 7, V2.T_PRESS, 1, 0, 5, 0, 0));
                            Check(ran == 1 && v2s.Count == 1 && v2s[0][6] == V2.UNAVAILABLE, "V2: an unknown handle: UNAVAILABLE");
                            byte[] v3 = V2.Msg(6, V2.TRIGGER, 11, 5, V2.T_PRESS, 1, 0, 5, 0, 0);
                            v3[2] = 3;
                            int bad0 = rh.V2Bad;
                            v2s.Clear();
                            rh.Handle(v3);
                            Check(ran == 1 && v2s.Count == 0 && rh.V2Bad == bad0 + 1, "V2: another version: dropped");
                            rh.V2Feedback(va, "TRACK 4");
                            Check(v2s.Count == 1 && v2s[0][3] == V2.FEEDBACK && v2s[0][5] == 5 && v2s[0][6] == V2.F_TEXT &&
                                  Encoding.ASCII.GetString(v2s[0], 7, 7) == "TRACK 4", "V2: FEEDBACK text");
                            rh.Handle(Proto.Msg(Proto.HELLO, 7));
                            Check(!rh.V2On && va.Handle == -1, "V2: HELLO again: handles gone until registered again");
                            rh.Sent = was;
                        }
                        {   // PLUGIN ACTION pads / knobs: the slots compiled (the same identity one slot), none without V2; the
                            // identity kept in patch.ini; the Deck's own plugin (com.arbi.deck): the volume turned, its text back
                            PatchBook ab = new PatchBook(null);
                            PPad ap = ab.Pad[0, 3]; ap.T = PP.PK_ACTION; ap.Plugin = DeckPlugin.ID; ap.Action = "volume";
                            PKnob ak = ab.Knob[0, 1]; ak.T = PP.KT_ACTION; ak.Plugin = DeckPlugin.ID; ak.Action = "volume";
                            PPad ap2 = ab.Pad[1, 0]; ap2.T = PP.PK_ACTION; ap2.Plugin = DeckPlugin.ID; ap2.Action = "media.next";
                            PPad ap3 = ab.Pad[1, 1]; ap3.T = PP.PK_ACTION;                           // (none chosen: left out)
                            PatchBook.Compiled ac = ab.Compile(), an = ab.Compile(false);
                            Check(ac.Pads[0][36] == PP.PK_ACTION && ac.Pads[0][38] == 0 && ac.Knobs[0][7] == PP.KT_ACTION && ac.Knobs[0][9] == 0 &&
                                  ac.Pads[1][0] == PP.PK_ACTION && ac.Pads[1][2] == 1 && ac.Pads[1][12] == 0 && ac.Acts[1, 1] == "media.next" &&
                                  ac.Acts[2, 0] == null && Encoding.ASCII.GetString(ac.ActBytes, 0, 13) == DeckPlugin.ID &&
                                  ac.ActBytes[28] == (byte)'v' && ac.Error == null, "PLUGIN ACTION: slots compiled (one per identity)");
                            Check(an.Pads[0][36] == 0 && an.Knobs[0][7] == 0 && an.Acts[0, 0] == null, "PLUGIN ACTION: left out for an SMK without V2");
                            PatchBook ab2 = new PatchBook(null);
                            ab2.Deser(ab.Ser().Split('\n'));
                            Check(ab2.Pad[0, 3].T == PP.PK_ACTION && ab2.Pad[0, 3].Action == "volume" && ab2.Knob[0, 1].Plugin == DeckPlugin.ID &&
                                  ab2.Pad[1, 1].Plugin == "", "PLUGIN ACTION: the identity kept in patch.ini");
                            List<byte[]> ds = new List<byte[]>();
                            Action<byte[]> was2 = rh.Sent;
                            rh.Sent = delegate(byte[] b3) { if (b3[0] == V2.ENV) ds.Add(b3); };
                            int vol = 50, keys = 0;
                            Action<byte> dkKey = DeckPlugin.Key;
                            Func<int> g0 = DeckPlugin.VolGet;
                            Func<int, int> s0 = DeckPlugin.VolSet;
                            DeckPlugin.Key = delegate(byte vk) { keys++; };
                            DeckPlugin.VolGet = delegate { return vol; };
                            DeckPlugin.VolSet = delegate(int pct) { vol = pct; return vol; };
                            DeckPlugin.Install(rh);
                            V2Action dv = rh.V2Actions.Find(va2 => va2.Plugin == DeckPlugin.ID && va2.Action == "volume");
                            rh.Handle(Proto.Msg(Proto.HELLO, 1));
                            rh.Handle(V2.Msg(1, V2.CAPS, 2, 0, 7, 0, 16, 59));
                            ds.Clear();
                            rh.Handle(V2.Msg(2, V2.DISCOVER));
                            int regs = 0;
                            foreach (byte[] rg in ds) if (rg[3] == V2.REGISTER) regs++;
                            rh.Handle(V2.Msg(3, V2.RESULT, (byte)rh.V2Actions.IndexOf(dv), V2.SUCCESS, 9));
                            ds.Clear();
                            rh.Handle(V2.Msg(4, V2.TRIGGER, 20, 9, V2.T_TURN, 3, 0, 6, 0, 1));
                            Check(regs == 5 && dv != null && dv.Handle == 9 && vol == 56 && ds.Count == 2 && ds[0][3] == V2.FEEDBACK &&
                                  Encoding.ASCII.GetString(ds[0], 7, ds[0][4] - 2) == "VOL 56%" && ds[1][3] == V2.RESULT && ds[1][6] == V2.SUCCESS,
                                  "com.arbi.deck: volume turned +3 (6 %), \"VOL 56%\" on the SMK");
                            rh.Handle(V2.Msg(5, V2.TRIGGER, 21, 9, V2.T_PRESS, 100, 0, 5, 0, 3));
                            Check(keys == 1, "com.arbi.deck: volume pressed: mute");
                            DeckPlugin.Key = dkKey;
                            DeckPlugin.VolGet = g0;
                            DeckPlugin.VolSet = s0;
                            rh.Sent = was2;
                        }
                        Check(EditorForm.TabForSmkPage(0) == EditorForm.TAB_MIDI && EditorForm.TabForSmkPage(1) == EditorForm.TAB_MIDI &&
                              EditorForm.TabForSmkPage(2) == EditorForm.TAB_GLOBAL && EditorForm.TabForSmkPage(4) == EditorForm.TAB_PADS &&
                              EditorForm.TabForSmkPage(5) == EditorForm.TAB_PADS && EditorForm.TabForSmkPage(6) == EditorForm.TAB_FX &&
                              EditorForm.TabForSmkPage(7) == EditorForm.TAB_KEYS && EditorForm.TabForSmkPage(8) == EditorForm.TAB_PATCH &&
                              EditorForm.TabForSmkPage(9) == -1, "SELECT_UP 8: each SMK page's tab");
                        rh.SmkSelected = null;
                        rh.ForceOnline = false;
                        Check(PP.UsKey('A') == (0x04 | 0x200) && PP.UsKey('a') == 0x04 && PP.UsKey('!') == (0x1E | 0x200) && PP.UsKey('\n') == 0x28,
                              "PATCH: the US layout");
                        Check(PP.Combo(3, 0x06) == "CTRL+SHIFT+C" && PP.Combo(0, 0x3A) == "F1", "PATCH: shortcut names");
                    }
                    {   // ---- SMK CTRL Deck: the PORTS tab (PortRelay.cs) ----
                        List<Route> prs = Ports.Routes();
                        bool none = true, pairs = prs.Count == 6;
                        foreach (Route pr in prs) {
                            if (Ports.Refuse(pr) != null) none = false;
                            if (pr.From.StartsWith("MidiKeys") || pr.To.StartsWith("MidiKeys")) none = false;
                        }
                        pairs = pairs && prs[0].From == "ARBI MIDI" && prs[0].To == "ArbiMidi_OUT" && prs[1].From == "ArbiMidi_IN" && prs[1].To == "ARBI MIDI" &&
                                prs[4].From == "ARBI MACKIE" && prs[4].To == "Mackie2Daw" && prs[5].From == "Daw2Mackie" && prs[5].To == "ARBI MACKIE";
                        Check(none && pairs, "PORTS: 6 routes, SMK <-> its loopbacks, none refused, no MidiKeys");
                        Check(Ports.Refuse(new Route(0, false, "ArbiMidi_OUT", "ARBI MIDI")) != null &&
                              Ports.Refuse(new Route(0, true, "ARBI MIDI", "arbi midi ")) != null &&
                              Ports.Refuse(new Route(1, true, "ARBI KEYS", "MidiKeys_OUT")) != null,
                              "PORTS: a loop, the DAW's side and MidiKeys refused");
                        Check(Ports.Match("ARBI MIDI", "SMK-37 ARBI MIDI") && Ports.Match("ARBI MIDI", "arbi midi") &&
                              !Ports.Match("ARBI MIDI", "ArbiMidi_OUT") &&
                              Ports.Match("ArbiMidi_OUT", " arbimidi_out ") && Ports.Match("ArbiMidi_OUT", "ArbiMidi_OUT (2)") &&
                              !Ports.Match("ArbiMidi_OUT", "ArbiMidi_OUTX") && !Ports.Match("Mackie2Daw", "Daw2Mackie"),
                              "PORTS: names matched (SMK: contains; loopback: exact)");
                        Check(Ports.Match("ARBI MIDI", "ARBI MIDI") && !Ports.Match("ARBI MIDI", "MIDIIN2 (ARBI MIDI)") &&
                              Ports.Match("ARBI KEYS", "MIDIIN2 (ARBI MIDI)") && Ports.Match("ARBI KEYS", "MIDIOUT2 (ARBI MIDI)") &&
                              Ports.Match("ARBI MACKIE", "MIDIIN3 (ARBI MIDI)") && !Ports.Match("ARBI MACKIE", "MIDIIN2 (ARBI MIDI)") &&
                              Ports.SmkPort("MIDIIN4 (ARBI MIDI)") == -1 && Ports.SmkPort("Mackie2Daw") == -1 && Ports.Match("ARBI KEYS", "SMK ARBI KEYS"),
                              "PORTS: Windows' names for the SMK's 3 ports (ARBI MIDI, MIDIIN2 / MIDIIN3 (ARBI MIDI))");
                        List<string> have = Ports.LoopbackNames("{ \"name\": \"Mackie2Daw\", \"x\": 1 }, { \"name\" : \"Daw2Mackie\" }, \"name\":\"MidiKeys_IN\"");
                        List<string> miss = Ports.Missing(have, new List<string> { "ArbiMidi_IN" });
                        Check(have.Count == 3 && miss.Count == 3 && miss[0] == "ArbiMidi_OUT" && miss[1] == "ArbiKeys_OUT" && miss[2] == "ArbiKeys_IN",
                              "PORTS: the missing loopbacks (list + MIDI devices)");
                        {   // stage 2r: SHOW in [3] bits 1..2 (step bit 0, channel 4..7 kept)
                            byte[] kc = new byte[16];
                            kc[3] = (byte)(1 | MidiCtl.SHOW_KNOB << 1 | 6 << 4);
                            Check(MidiCtl.Show(kc) == MidiCtl.SHOW_KNOB && MidiCtl.Step(kc) == 1 && MidiCtl.Ch(kc) == 6,
                                  "2r: SHOW, STEP and CHANNEL share byte 3");
                        }
                        {   // the FM-1 link (Fm1Link.cs): what passes
                            Fm1Filter ff = new Fm1Filter();
                            byte[] keep = { 0xF0, 0x7D, 0x46, 0x4C, 0x54, 1, 2, 0xF7 };
                            byte[] face = new byte[165];
                            Array.Copy(keep, face, 5);
                            face[5] = 7;
                            face[164] = 0xF7;
                            byte[] state = (byte[])face.Clone();
                            state[5] = 5;
                            byte[] other = { 0xF0, 0x7D, 0x46, 0x4C, 0x01, 1, 2, 0xF7 };
                            Check(!ff.Passes(false, face, 0) && !ff.Passes(true, other, 0) && !ff.Passes(true, state, 0) && !ff.Active,
                                  "FM-1 LINK: nothing to the SMK outside FM1 REMOTE, no other SysEx to the FM-1");
                            Check(ff.Passes(true, keep, 1000) && ff.Active && ff.Passes(false, face, 1010) && !ff.Passes(false, state, 1010) &&
                                  ff.Passes(true, Fm1Filter.LET_GO, 1020), "FM-1 LINK: FM1 REMOTE: the presses go, the screen comes back");
                            ff.Tick(4000);
                            bool still = ff.Active;
                            ff.Tick(5000);
                            Check(still && !ff.Active, "FM-1 LINK: the SMK silent: over");
                            ff.Passes(true, keep, 6000);
                            Check(ff.Passes(true, Fm1Filter.STREAM_OFF, 6010) && !ff.Active && !ff.Passes(false, face, 6020), "FM-1 LINK: FM1 REMOTE left");
                            Fm1Filter fn = new Fm1Filter();
                            bool quiet = !fn.PassesShort(0x643C90) && !fn.PassesShort(0x003C80);
                            fn.Passes(true, keep, 0);
                            bool notes = fn.PassesShort(0x643C90) && fn.PassesShort(0x643E91) && fn.PassesShort(0x7F40B0) && fn.PassesShort(0x4000E2) &&
                                         fn.PassesShort(0x0005C0) && !fn.PassesShort(0xF8);
                            fn.Passes(true, Fm1Filter.STREAM_OFF, 10);
                            bool off = fn.PassesShort(0x003C80) && !fn.PassesShort(0x003C80) && !fn.PassesShort(0x643C90);
                            List<uint> rel = fn.Releases();
                            Check(quiet && notes && off && rel.Count == 2 && rel[0] == 0x3E81 && rel[1] == 0x40B0 && fn.Releases().Count == 0,
                                  "FM-1 LINK: keys, wheels, pedal, program in FM1 REMOTE only; nothing left sounding");
                            Check(Fm1Link.IsFm1("ARBI MPE 1") && !Fm1Link.IsFm1("ARBI MIDI") && !Fm1Link.IsFm1("MIDIIN2 (ARBI MPE 1)") && Ports.SmkPort("ARBI MPE 1") == -1,
                                  "FM-1 LINK: the FM-1's port name");
                            string pini = EditorForm.PortsText("; x\r\nrelay=1\r\n", "fm1", false);
                            Check(pini.Contains("relay=1") && pini.Contains("fm1=0") && EditorForm.PortsText(pini, "relay", false).Contains("fm1=0"),
                                  "FM-1 LINK: its setting and the relay's both kept");
                        }
                        Check(EditorForm.APP == "SMK CTRL Deck" && Shortcut.StartupLink().EndsWith("SMK CTRL Deck.lnk"), "SMK CTRL Deck: the name");
                    }
                    {                                              // PROFILES (Profiles.cs): folders, migrate, live, export / import
                        string pd = Path.Combine(dir, "prof");
                        Directory.CreateDirectory(Path.Combine(pd, "thumbs"));
                        File.WriteAllText(Path.Combine(pd, "patch.ini"), "; patch\r\nX=1\r\n");
                        File.WriteAllText(Path.Combine(pd, "midi.ini"), "; midi\r\n");
                        File.WriteAllBytes(Path.Combine(pd, "thumbs", "fx_p1_k1.png"), new byte[] { 1, 2, 3, 0, 255 });
                        File.WriteAllText(Path.Combine(pd, "ports.ini"), "relay=1\r\n");
                        Directory.CreateDirectory(SmkProfile.Folder(pd));
                        File.WriteAllText(Path.Combine(SmkProfile.Folder(pd), "Old Set.smkProfile"),
                                          "SMKPROFILE 1\r\nname=Old Set\r\nid=0badc0de\r\nfile patch.ini " + Convert.ToBase64String(Encoding.ASCII.GetBytes("Y=2")) + "\r\n");
                        string defId = SmkProfile.Migrate(pd);
                        List<ProfInfo> pl = SmkProfile.List(pd);
                        ProfInfo pdef = SmkProfile.Find(pd, defId), pold = pl.Find(pa => pa.Name == "Old Set");
                        Check(pl.Count == 2 && pdef != null && pdef.Name == "Default" && File.Exists(Path.Combine(pdef.Dir, "thumbs", "fx_p1_k1.png")) &&
                              !File.Exists(Path.Combine(pdef.Dir, "ports.ini")) && pold != null && pold.Id == "0badc0de" &&
                              File.ReadAllText(Path.Combine(pold.Dir, "patch.ini")) == "Y=2" &&
                              File.Exists(Path.Combine(SmkProfile.Folder(pd), "Old Set.smkProfile")) && SmkProfile.Migrate(pd) == null,
                              "PROFILE: first start: the setup as Default, .smkProfile files imported (kept), PORTS left out");
                        File.WriteAllText(Path.Combine(pd, "patch.ini"), "; patch\r\nX=3\r\n");
                        File.Delete(Path.Combine(pd, "thumbs", "fx_p1_k1.png"));
                        bool mch = SmkProfile.Mirror(pd, pdef.Dir);
                        Check(mch && File.ReadAllText(Path.Combine(pdef.Dir, "patch.ini")).Contains("X=3") &&
                              !File.Exists(Path.Combine(pdef.Dir, "thumbs", "fx_p1_k1.png")) && !SmkProfile.Mirror(pd, pdef.Dir),
                              "PROFILE: edited live (the working files into the active profile; nothing more when the same)");
                        string pf = Path.Combine(dir, "x", "Nuendo Mix" + SmkProfile.EXT);
                        int pn = SmkProfile.Export(pdef, pf);
                        Dictionary<string, string> pi = new Dictionary<string, string>();
                        Dictionary<string, byte[]> pr = SmkProfile.Read(pf, pi);
                        ProfInfo pimp = SmkProfile.Import(pd, pf);
                        Check(pn == 2 && pr.Count == 2 && pi["id"] == pdef.Id && pimp.Name == "Default 2" && pimp.Id != pdef.Id &&
                              File.ReadAllText(Path.Combine(pimp.Dir, "patch.ini")).Contains("X=3"),
                              "PROFILE: EXPORT / IMPORT .smkProfile (an id in use: a new one; the name made free)");
                        File.WriteAllText(Path.Combine(pd, "bad.smkprofile"), "SMKPROFILE 1\r\nfile ..\\x.ini QUJD\r\nfile ports.ini QUJD\r\nfile midi.ini QUJD\r\n");
                        Dictionary<string, byte[]> bad = SmkProfile.Read(Path.Combine(pd, "bad.smkprofile"), null);
                        Check(bad.Count == 1 && bad.ContainsKey("midi.ini") && SmkProfile.IsProfile("a.SMKPROFILE"),
                              "PROFILE: only the Deck's own files taken; the extension matched in any case");
                        string oid = pimp.Id;
                        SmkProfile.Rename(pd, pimp, "Live Set");
                        Check(SmkProfile.Find(pd, oid) != null && SmkProfile.Find(pd, oid).Name == "Live Set" && Directory.Exists(Path.Combine(SmkProfile.Folder(pd), "Live Set")),
                              "PROFILE: RENAME keeps the id (OPEN PROFILE keys still open it)");
                        string pbk3 = SmkProfile.DailyBackup(pd);
                        Check(pbk3 != null && File.Exists(Path.Combine(pbk3, "Live Set" + SmkProfile.EXT)) && SmkProfile.DailyBackup(pd) == null,
                              "PROFILE: the daily backup (once a day)");
                        Pads pp = new Pads(Path.Combine(pd, "pads.ini"));
                        Helper ph = new Helper(pp);
                        ph.ProfileInit();
                        string opened = null;
                        ph.ProfileOpen = delegate(string px) { opened = px; };
                        V2Action po = ph.V2Actions.Find(pa => pa.Action == "p:" + oid);
                        V2Action pnx = ph.V2Actions.Find(pa => pa.Action == "profile.next");
                        po.Run(new V2Trigger { Type = V2.T_PRESS });
                        Check(opened == oid && ph.ProfileId == defId, "PROFILE: OPEN PROFILE (p:<id>) opens it; the active one kept in profile.ini");
                        opened = null;
                        pnx.Run(new V2Trigger { Type = V2.T_PRESS });
                        List<ProfInfo> pl2 = SmkProfile.List(pd);
                        Check(opened == pl2[(pl2.FindIndex(pa => pa.Id == defId) + 1) % pl2.Count].Id, "PROFILE: NEXT PROFILE opens the next");
                        string del = SmkProfile.Delete(pd, SmkProfile.Find(pd, oid));
                        Check(Directory.Exists(del) && File.Exists(Path.Combine(del, SmkProfile.INFO)) && SmkProfile.Find(pd, oid) == null,
                              "PROFILE: DELETE moves it to backup\\deleted-profiles");
                    }
                    {                                              // COMPANION (Companion.cs): A by HTTP, B as a Satellite surface
                        List<string> got = new List<string>();
                        System.Net.Sockets.TcpListener hs = new System.Net.Sockets.TcpListener(System.Net.IPAddress.Loopback, 0);
                        hs.Start();
                        System.Threading.Thread ht = new System.Threading.Thread(delegate() {
                            try {
                                while (true) {
                                    using (System.Net.Sockets.TcpClient hc = hs.AcceptTcpClient()) {
                                        StreamReader hrd = new StreamReader(hc.GetStream());
                                        string rl = hrd.ReadLine();
                                        while (true) { string hl = hrd.ReadLine(); if (string.IsNullOrEmpty(hl)) break; }
                                        lock (got) got.Add(rl);
                                        byte[] ok = Encoding.ASCII.GetBytes("HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                                        hc.GetStream().Write(ok, 0, ok.Length);
                                    }
                                }
                            } catch (Exception) {
                            }
                        }) { IsBackground = true };
                        ht.Start();
                        string ch0 = Companion.Host; int cp0 = Companion.Port;
                        Companion.Host = "127.0.0.1";
                        Companion.Port = ((System.Net.IPEndPoint)hs.LocalEndpoint).Port;
                        Companion.Sync = true;
                        Helper chh = new Helper(new Pads(Path.Combine(dir, "cpads.ini")));
                        V2Action cpr = chh.CompanionEnsure("press/1/0/2"), cho = chh.CompanionEnsure("hold/2/1/3"), cro = chh.CompanionEnsure("rotate/1/2/0"),
                                 cva = chh.CompanionEnsure("var/level"), ctx = chh.CompanionEnsure("var/cue=intro%20A");
                        cpr.Run(new V2Trigger { Type = V2.T_PRESS }); cpr.Run(new V2Trigger { Type = V2.T_RELEASE });
                        cho.Run(new V2Trigger { Type = V2.T_PRESS }); cho.Run(new V2Trigger { Type = V2.T_RELEASE });
                        cro.Run(new V2Trigger { Type = V2.T_TURN, Value = 2 }); cro.Run(new V2Trigger { Type = V2.T_TURN, Value = -1 });
                        cva.Run(new V2Trigger { Type = V2.T_TURN, Value = 5 }); cva.Run(new V2Trigger { Type = V2.T_TURN, Value = 200 });
                        ctx.Run(new V2Trigger { Type = V2.T_PRESS });
                        bool appRan = Companion.RunApp("companion:down/3/0/1");
                        string[] want = { "POST /api/location/1/0/2/press HTTP/1.1", "POST /api/location/2/1/3/down HTTP/1.1", "POST /api/location/2/1/3/up HTTP/1.1",
                                          "POST /api/location/1/2/0/rotate-right HTTP/1.1", "POST /api/location/1/2/0/rotate-right HTTP/1.1",
                                          "POST /api/location/1/2/0/rotate-left HTTP/1.1", "POST /api/custom-variable/level/value?value=5 HTTP/1.1",
                                          "POST /api/custom-variable/level/value?value=127 HTTP/1.1", "POST /api/custom-variable/cue/value?value=intro%20A HTTP/1.1",
                                          "POST /api/location/3/0/1/down HTTP/1.1" };
                        string gotAll; lock (got) gotAll = string.Join("|", got.ToArray());
                        Check(gotAll == string.Join("|", want) && appRan, "COMPANION A: PRESS, HOLD (down / up), ROTATE (one a detent), SET VARIABLE (a knob 0-127, a text), a multi-action step (companion:<spec>) [" + gotAll + "]");
                        Check(Companion.Spec(0, 1, 0, 2, null, null) == "press/1/0/2" && Companion.Spec(4, 0, 0, 0, "cue", "a b") == "var/cue=a%20b" &&
                              Companion.Spec(3, 0, 0, 0, "a-name-much-too-long-for-it", null) == null && Companion.Spec(3, 0, 0, 0, " ", null) == null &&
                              EditorForm.CompanionActionName("co.hold/2/1/3") == "COMPANION HOLD: page 2, row 1, column 3",
                              "COMPANION A: the settings as the action's id (27 characters at most); the inspector's words");
                        Companion.Sync = false;                    // the Deck's own way: queued, sent one at a time, in order
                        lock (got) got.Clear();
                        for (int qk = 0; qk < 20; qk++) { cho.Run(new V2Trigger { Type = V2.T_PRESS }); cho.Run(new V2Trigger { Type = V2.T_RELEASE }); }
                        for (int qk = 0; qk < 100; qk++) { lock (got) if (got.Count >= 40) break; System.Threading.Thread.Sleep(50); }
                        string ord; lock (got) ord = string.Join("|", got.ToArray());
                        StringBuilder ordWant = new StringBuilder();
                        for (int qk = 0; qk < 20; qk++) ordWant.Append((qk > 0 ? "|" : "") + "POST /api/location/2/1/3/down HTTP/1.1|POST /api/location/2/1/3/up HTTP/1.1");
                        Check(ord == ordWant.ToString(), "COMPANION A: requests sent in order (20 quick HOLD taps: each down before its up)");
                        Check(Companion.Meaning("http://h/api/location/1/0/0/press", "204").Contains("no button") &&
                              Companion.Meaning("http://h/api/custom-variable/x/value?value=1", "404").Contains("no such custom variable"),
                              "COMPANION A: the log says what Companion's answer means (204: no button there; 404: no such variable)");
                        hs.Stop();
                        Companion.Host = ch0; Companion.Port = cp0;

                        // B: a fake Companion Satellite server
                        System.Net.Sockets.TcpListener ss = new System.Net.Sockets.TcpListener(System.Net.IPAddress.Loopback, 0);
                        ss.Start();
                        int sport = ((System.Net.IPEndPoint)ss.LocalEndpoint).Port;
                        List<string> sin = new List<string>();
                        System.Threading.AutoResetEvent sev = new System.Threading.AutoResetEvent(false);
                        System.Net.Sockets.TcpClient sc = null;
                        StreamWriter sw = null;
                        int accepted = 0;
                        System.Threading.Thread st = new System.Threading.Thread(delegate() {
                            try {
                                while (true) {
                                    System.Net.Sockets.TcpClient scc = ss.AcceptTcpClient();
                                    accepted++;
                                    sc = scc;
                                    sw = new StreamWriter(scc.GetStream()) { AutoFlush = true, NewLine = "\n" };
                                    sw.WriteLine("BEGIN CompanionVersion=4.3.0 ApiVersion=1.10.0");
                                    StreamReader srd = new StreamReader(scc.GetStream());
                                    string l;
                                    try {
                                        while ((l = srd.ReadLine()) != null) {
                                            if (l.StartsWith("PING")) continue;
                                            lock (sin) sin.Add(l);
                                            sev.Set();
                                        }
                                    } catch (Exception) {
                                    }
                                }
                            } catch (Exception) {
                            }
                        }) { IsBackground = true };
                        st.Start();
                        Func<string, bool> waitFor = delegate(string pre) {
                            for (int w = 0; w < 60; w++) {
                                lock (sin) if (sin.Exists(sx => sx.StartsWith(pre))) return true;
                                sev.WaitOne(100);
                            }
                            return false;
                        };
                        CompanionSat sat = new CompanionSat("127.0.0.1", sport);
                        sat.Waits = new int[] { 300, 900 };
                        int kIdx = -1, kBlank = 0; Color kCol = Color.Empty; string kTxt = null;
                        System.Threading.AutoResetEvent kev = new System.Threading.AutoResetEvent(false);
                        sat.KeyState = delegate(int ki, Color kc, string kt, bool pr) { if (kt.Length > 0) { kIdx = ki; kCol = kc; kTxt = kt; kev.Set(); } else kBlank++; };
                        sat.Start();
                        bool added = waitFor("ADD-DEVICE ");
                        string addl; lock (sin) addl = sin.Find(sx => sx.StartsWith("ADD-DEVICE "));
                        Dictionary<string, string> aa = CompanionSat.Args(addl ?? "");
                        string man = aa.ContainsKey("LAYOUT_MANIFEST") ? Encoding.UTF8.GetString(Convert.FromBase64String(aa["LAYOUT_MANIFEST"])) : "";
                        Check(added && aa.ContainsKey("DEVICEID") && man.Contains("\"1/0\":{\"row\":1,\"column\":0}") && man.Contains("\"2/7\":{\"row\":2,\"column\":7}") &&
                              man.Contains("\"enc/7\":{\"row\":0,\"column\":7,\"stylePreset\":\"encoder\"}") && man.Contains("\"default\""),
                              "COMPANION B: ADD-DEVICE with a LAYOUT_MANIFEST: 16 pads as buttons, 8 knobs as encoders");
                        sw.WriteLine("ADD-DEVICE OK");
                        sw.WriteLine("KEY-STATE DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"1/2\" COLOR=#ff8000 TEXT=" + Convert.ToBase64String(Encoding.UTF8.GetBytes("REC")) + " PRESSED=false");
                        Check(kev.WaitOne(3000) && kIdx == 2 && kCol.R == 255 && kCol.G == 128 && kTxt == "REC", "COMPANION B: KEY-STATE: the pad's text and colour");
                        sw.WriteLine("KEY-STATE DEVICEID=\"" + CompanionSat.DEV + "\" CONTROLID=\"enc/0\" LOCATION=\"3/0/0\" PRESSED=0 TYPE=\"PAGENUM\" COLOR=\"#000000\" TEXT=\"\"");
                        bool pn = kev.WaitOne(3000) && kIdx == 16 && kTxt == "PAGE 3";
                        sw.WriteLine("KEY-STATE DEVICEID=\"" + CompanionSat.DEV + "\" CONTROLID=\"1/0\" LOCATION=\"3/1/0\" PRESSED=0 TYPE=\"PAGEUP\" COLOR=\"#000000\" TEXT=\"\"");
                        Check(pn && kev.WaitOne(3000) && kIdx == 0 && kTxt == "PAGE UP", "COMPANION B: Companion's page buttons (no text, a TYPE) shown as PAGE UP / PAGE n");
                        {   // (C_COMP) an SMK with COMPANION pads / knobs: sat.k<n> on pad n compiled as COMP (no slot);
                            // CONTROL from the SMK to Companion; each KEY-STATE as a LOOK; the sat actions not registered
                            Helper ch = new Helper(rp, rf);
                            List<byte[]> cs = new List<byte[]>();
                            ch.Sent = delegate(byte[] b4) { lock (cs) if (b4[0] == V2.ENV) cs.Add(b4); };
                            ch.SatActions();
                            ch.Handle(Proto.Msg(Proto.HELLO, 1));
                            ch.Handle(V2.Msg(1, V2.CAPS, 2, 0, 15, 0, 16, 59));
                            lock (cs) cs.Clear();
                            ch.Handle(V2.Msg(2, V2.DISCOVER));
                            int sregs = 0;
                            lock (cs) foreach (byte[] rg in cs) if (rg[3] == V2.REGISTER && Encoding.ASCII.GetString(rg, 5, rg[4]).Contains("sat.")) sregs++;
                            PatchBook cb = new PatchBook(null);
                            for (int ci = 0; ci < 16; ci++) { PPad cd2 = cb.Pad[2, ci]; cd2.T = PP.PK_ACTION; cd2.Plugin = DeckPlugin.ID; cd2.Action = "sat.k" + ci; }
                            for (int ci = 0; ci < 8; ci++) { PKnob ck2 = cb.Knob[2, ci]; ck2.T = PP.KT_ACTION; ck2.Plugin = DeckPlugin.ID; ck2.Action = "sat.e" + ci; }
                            PPad cx = cb.Pad[0, 0]; cx.T = PP.PK_ACTION; cx.Plugin = DeckPlugin.ID; cx.Action = "volume";
                            PatchBook.Compiled cc1 = cb.Compile(true, true), cc0 = cb.Compile(true, false);
                            Check(ch.V2Comp && sregs == 2 && cc1.Pads[2][0] == PP.PK_COMP && cc1.Pads[2][12 * 15] == PP.PK_COMP && cc1.Knobs[2][7 * 7] == PP.KT_COMP &&
                                  cc1.Acts[0, 1] == "volume" && cc1.Acts[1, 0] == null && cc1.Error == null && cc0.Error != null,
                                  "COMPANION page: 16 pads + 8 knobs as COMPANION controls, no plugin slot or handle (only sat.pgup / pgdn registered: " + sregs + ")");
                            ch.Sat = sat;
                            lock (sin) sin.Clear();
                            ch.Handle(V2.Msg(3, V2.CONTROL, V2.T_PRESS, 90, 0, 5, 2, 9));
                            ch.Handle(V2.Msg(4, V2.CONTROL, V2.T_RELEASE, 0, 0, 5, 2, 9));
                            ch.Handle(V2.Msg(5, V2.CONTROL, V2.T_TURN, 0xFF, 0xFF, 6, 2, 7));
                            ch.Handle(V2.Msg(6, V2.CONTROL, V2.T_PRESS, 1, 0, 7, 2, 0));
                            bool cok = waitFor("CHANGE-PAGE");
                            string call; lock (sin) call = string.Join("|", sin.ToArray());
                            Check(cok && call == "KEY-PRESS DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"2/1\" PRESSED=true|KEY-PRESS DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"2/1\" PRESSED=false|" +
                                  "KEY-ROTATE DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"enc/7\" DIRECTION=-1|CHANGE-PAGE DEVICEID=" + CompanionSat.DEV + " DIRECTION=1",
                                  "COMPANION page: the SMK's CONTROL (pad down / up, a detent, >) to Companion [" + call + "]");
                            lock (cs) cs.Clear();
                            System.Reflection.MethodInfo sk = typeof(Helper).GetMethod("SatKey", System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
                            sk.Invoke(ch, new object[] { 3, Color.FromArgb(255, 128, 0), "Rec\\nArm now please", false });
                            byte[] lk = null;
                            lock (cs) lk = cs.Find(lx => lx[3] == V2.LOOK);
                            Check(lk != null && lk[5] == 3 && lk[6] == 255 && lk[7] == 128 && lk[8] == 0 && lk[9] == 0 &&
                                  Encoding.ASCII.GetString(lk, 10, lk[4] - 5) == "REC ARM NOW",
                                  "COMPANION page: KEY-STATE as a LOOK (pad 4: orange, \"REC ARM NOW\", 12 characters at most)");
                            lock (cs) cs.Clear();
                            ch.Handle(V2.Msg(7, V2.CAPS, 2, 0, 15, 0, 16, 59));
                            int looks; lock (cs) looks = cs.FindAll(lx => lx[3] == V2.LOOK).Count;
                            Check(looks >= 1, "COMPANION page: the looks sent again when the SMK's link comes up (" + looks + ")");
                            {   // the PATCH pages healed: the SMK's (reported) pads differ from the master copy (sent before V2, or a
                                // report lost): PatchHeal sends them again; the same: nothing; 3 tries without agreement: left
                                Helper hh = new Helper(new Pads(Path.Combine(dir, "heal.ini")));
                                hh.ForceOnline = true;
                                hh.PB = cb;
                                List<byte[]> hsl = new List<byte[]>();
                                hh.Sent = delegate(byte[] b5) { if (b5[0] == PP.PADS) hsl.Add(b5); };
                                System.Reflection.BindingFlags hbf = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
                                Check(hh.PatchHeal() == -1, "PATCH heal: nothing before the first push");
                                hh.Handle(Proto.Msg(Proto.HELLO, 1));
                                hh.Handle(V2.Msg(1, V2.CAPS, 2, 0, 15, 0, 16, 59));
                                typeof(Helper).GetField("pushed", hbf).SetValue(hh, true);
                                bool[] pb = (bool[])typeof(Helper).GetField("padBlk", hbf).GetValue(hh);
                                bool[] kp = (bool[])typeof(Helper).GetField("knobPg", hbf).GetValue(hh);
                                for (int hi = 0; hi < pb.Length; hi++) pb[hi] = true;
                                for (int hi = 0; hi < kp.Length; hi++) kp[hi] = true;
                                hsl.Clear();
                                int hn = hh.PatchHeal();
                                bool p3 = hsl.Exists(hx => hx[2] == 2 && hx[5] == PP.PK_COMP);
                                Check(hn > 0 && p3, "PATCH heal: the SMK's PATCH 3 empty, the master's COMPANION: sent again (" + hn + ")");
                                byte[][] sp = (byte[][])typeof(Helper).GetField("smkPads", hbf).GetValue(hh);
                                byte[][] sk2 = (byte[][])typeof(Helper).GetField("smkKnobs", hbf).GetValue(hh);
                                PatchBook.Compiled hc = cb.Compile(true, true);
                                for (int hp = 0; hp < PP.PAGES; hp++) { Array.Copy(hc.Pads[hp], sp[hp], 16 * 12); Array.Copy(hc.Knobs[hp], sk2[hp], 56); }
                                hsl.Clear();
                                Check(hh.PatchHeal() == 0 && hsl.Count == 0, "PATCH heal: the SMK the same as the master: nothing sent");
                                sp[2][0] = 0;
                                hh.PatchHeal(); hh.PatchHeal(); hh.PatchHeal();
                                Check(hh.PatchHeal() == -1, "PATCH heal: 3 tries the SMK did not take: left");
                            }
                            ch.Handle(V2.Msg(8, V2.CAPS, 2, 0, 7, 0, 16, 59));
                            lock (cs) cs.Clear();
                            sk.Invoke(ch, new object[] { 3, Color.Red, "X", false });
                            lock (cs) looks = cs.FindAll(lx => lx[3] == V2.LOOK).Count;
                            Check(!ch.V2Comp && looks == 0 && cb.Compile(true, ch.V2Comp).Pads[2][0] == PP.PK_ACTION,
                                  "COMPANION page: an SMK without COMPANION controls: plugin actions, no LOOK");
                            ch.Sat = null;
                            lock (sin) sin.Clear();
                        }
                        sat.Press(9, true); sat.Press(9, false); sat.Rotate(16, 2); sat.Rotate(23, -1); sat.Page(1);
                        sw.WriteLine("PING abc");
                        bool keys = waitFor("CHANGE-PAGE") && waitFor("PONG abc");
                        string sall; lock (sin) sall = string.Join("|", sin.FindAll(sx => !sx.StartsWith("ADD-DEVICE")).ToArray());
                        Check(keys && sall.Contains("KEY-PRESS DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"2/1\" PRESSED=true|KEY-PRESS DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"2/1\" PRESSED=false|" +
                                                     "KEY-ROTATE DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"enc/0\" DIRECTION=1|KEY-ROTATE DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"enc/0\" DIRECTION=1|" +
                                                     "KEY-ROTATE DEVICEID=" + CompanionSat.DEV + " CONTROLID=\"enc/7\" DIRECTION=-1|CHANGE-PAGE DEVICEID=" + CompanionSat.DEV + " DIRECTION=1"),
                              "COMPANION B: KEY-PRESS on a pad's down / up, KEY-ROTATE a detent, CHANGE-PAGE, PONG to a PING [" + sall + "]");
                        lock (sin) sin.Clear();
                        sc.Close();                                // Companion gone: the Deck tries again, and adds the SMK again
                        bool again = waitFor("ADD-DEVICE ");
                        Check(again && accepted >= 2 && sat.Connects >= 2, "COMPANION B: reconnects (with a wait) and adds the SMK again");
                        Check(kBlank >= 24, "COMPANION B: Companion gone: its buttons' looks cleared from the SMK");
                        lock (sin) sin.Clear();
                        sc.Close();                                // gone again: the wait starts at the first again (not the next)
                        bool again2 = waitFor("ADD-DEVICE ");
                        Check(again2 && sat.Connects >= 3 && sat.Wait == 300, "COMPANION B: after a good connection the next wait is the first again (" + sat.Wait + " ms)");
                        sat.Stop();
                        ss.Stop();
                    }
                    string lnk = Path.Combine(dir, "t.lnk");
                    Shortcut.Make(lnk, "");
                    Check(File.Exists(lnk) && Shortcut.ReadId(lnk) == Shortcut.AUMID,
                          "a shortcut with the AppUserModelID " + Shortcut.AUMID);
                }
            } catch (Exception ex) {
                Check(false, "exception: " + ex.Message);
            } finally {
                try {
                    Directory.Delete(dir, true);
                } catch (Exception) {
                }
            }
            Console.WriteLine(fails == 0 ? "SELFTEST PASS" : "SELFTEST FAIL (" + fails + ")");
            return fails == 0 ? 0 : 1;
        }

        // a real window: saved in, moved, found again with the real Windows calls; the pointer is not touched
        static int DemoWindow()
        {
            fails = 0;
            Form fm = new Form();
            fm.Text = "ARBI Mouse Helper demo window";
            fm.StartPosition = FormStartPosition.Manual;
            fm.Location = new Point(200, 200);
            fm.Size = new Size(420, 300);
            fm.ShowInTaskbar = false;
            fm.Show();
            Application.DoEvents();
            Thread.Sleep(300);
            Application.DoEvents();
            try {
                Desktop d = new Desktop();
                WinInfo w = Desktop.Info(fm.Handle);
                Check(w != null && w.Title == fm.Text && w.Exe.ToLowerInvariant() == "arbimousehelper.exe",
                      "the demo window read: title, exe " + (w == null ? "" : w.Exe) + ", class " + (w == null ? "" : w.Class));
                PadEntry e = new PadEntry();
                e.Set = true;
                Pick.SetWindow(e, w, w.L + 120, w.T + 80);
                Check(e.DX == 120 && e.DY == 80, "a WINDOW point saved at offset 120, 80 (frame " + w.L + "," + w.T + ")");
                WinInfo at = d.AtPoint(w.L + 120, w.T + 80);
                Check(at != null && at.H == fm.Handle, "the window at that point is the demo window");
                fm.Location = new Point(700, 380);
                Application.DoEvents();
                Thread.Sleep(300);
                Application.DoEvents();
                WinInfo f = Pick.Find(e, d.All(), d.Foreground());
                int x, y;
                Check(f != null && f.H == fm.Handle, "moved: found again among " + d.All().Count + " windows");
                Check(f != null && Pick.Target(e, f, out x, out y) && x == f.L + 120 && y == f.T + 80 && f.L != w.L,
                      "the target moved with it (" + (f == null ? "" : f.L + 120 + "," + (f.T + 80)) + ")");
                fm.WindowState = FormWindowState.Minimized;
                Application.DoEvents();
                Thread.Sleep(300);
                f = Pick.Find(e, d.All(), d.Foreground());
                Check(f != null && f.Minimized, "minimised: still found (it is restored when pressed)");
                d.Restore(f);
                Thread.Sleep(400);
                Application.DoEvents();
                f = d.Refresh(f);
                Check(f != null && !f.Minimized && Pick.Target(e, f, out x, out y), "restored: the target inside it again");
            } catch (Exception ex) {
                Check(false, "exception: " + ex.Message);
            } finally {
                fm.Close();
            }
            Console.WriteLine(fails == 0 ? "DEMO WINDOW PASS" : "DEMO WINDOW FAIL (" + fails + ")");
            return fails == 0 ? 0 : 1;
        }

        public static bool NoLog;                                  // (--selftest: its simulated SMKs not in the real log)
        [STAThread]
        // a crash written to Documents\SMK37_Mouse\helper.log (and told once) instead of the helper just vanishing
        public static void Log(string s)
        {
            if (NoLog) return;
            try {
                string d = Path.GetDirectoryName(Pads.DefaultPath());
                Directory.CreateDirectory(d);
                File.AppendAllText(Path.Combine(d, "helper.log"), DateTime.Now.ToString("s") + "  " + s + Environment.NewLine);
            } catch (Exception) {
            }
        }
        static void Crash(object e, bool tell)
        {
            Log("CRASH " + e);
            if (tell)
                try {
                    MessageBox.Show("SMK CTRL Deck stopped on an error. Details are in Documents / SMK37_Mouse / helper.log.\n\n" +
                                    (e is Exception ? ((Exception)e).Message : "" + e), EditorForm.APP,
                                    MessageBoxButtons.OK, MessageBoxIcon.Error);
                } catch (Exception) {
                }
        }
        [STAThread]                                                // (OLE: drag and drop, the clipboard)
        static int Main(string[] args)
        {
            AppDomain.CurrentDomain.UnhandledException += delegate(object s, UnhandledExceptionEventArgs e) { Crash(e.ExceptionObject, true); };
            Application.SetUnhandledExceptionMode(UnhandledExceptionMode.CatchException);
            Application.ThreadException += delegate(object s, System.Threading.ThreadExceptionEventArgs e) { Crash(e.Exception, true); };
            DeckTheme.Start();                                     // (dark grey title bars: DeckTheme.cs)
            Native.DpiAware();                                     // coordinates in physical pixels
            if (args.Length > 0 && (args[0] == "--selftest" || args[0] == "--find" || args[0] == "--demo-window")) {
                Native.AttachConsole(-1);                          // (a window program: print to the console it came from)
                Console.WriteLine();
                if (args[0] == "--selftest") {
                    NoLog = true;
                    return SelfTest();
                }
                if (args[0] == "--demo-window")
                    return DemoWindow();
                string p = Native.FindDevice();
                Console.WriteLine(p != null ? "FOUND " + p : "NOT FOUND: no ARBI MIDI helper interface (VID 1209 PID 0001, page FF00)");
                return p != null ? 0 : 1;
            }
            if (args.Length >= 2 && args[0] == "--fm1-link") {      // the FM-1 link alone, N seconds, its state printed
                Native.AttachConsole(-1);
                Fm1Link fl = new Fm1Link();
                fl.Set(true);
                string was = "";
                for (int t = 0; t < int.Parse(args[1]) * 10; t++) {
                    Thread.Sleep(100);
                    if (fl.State != was) Console.WriteLine((t / 10.0).ToString("0.0") + " s  " + (was = fl.State));
                }
                fl.Dispose();
                Console.WriteLine("passed: " + fl.ToFm1 + " to the FM-1, " + fl.ToSmk + " to the SMK-37");
                return fl.ToSmk > 0 ? 0 : 1;
            }
            if (args.Length >= 2 && args[0] == "--make-icon") {     // the app icon (.ico, all sizes) [+ PNG previews in a folder]
                File.WriteAllBytes(args[1], Art.Ico(Art.SIZES, -1));
                if (args.Length > 2) {
                    Directory.CreateDirectory(args[2]);
                    foreach (int s in new int[] { 16, 24, 32, 48, 256 })
                        using (Bitmap b = Art.Draw(s, -1)) b.Save(Path.Combine(args[2], "icon_" + s + ".png"));
                    foreach (int s in new int[] { 16, 24, 32 })
                        for (int st = 0; st < 2; st++)
                            using (Bitmap b = Art.Draw(s, st))
                                b.Save(Path.Combine(args[2], "tray_" + (st > 0 ? "linked_" : "not_linked_") + s + ".png"));
                }
                return 0;
            }
            if (args.Length >= 2 && args[0] == "--window-shot") {   // the window drawn to a .png (no link, no tray icon)
                Application.EnableVisualStyles();
                new Tray(false).Shot(args[1]);
                return 0;
            }
            if (args.Length >= 3 && args[0] == "--editor-shot") {   // the editor drawn: <dir with pads.ini> <png> [tab page kind index]
                Application.EnableVisualStyles();
                Pads ep = new Pads(Path.Combine(args[1], "pads.ini"));
                ep.Load();
                Helper eh = new Helper(ep);
                DeckPlugin.Install(eh);                            // (as the Deck: its plugin actions listed)
                eh.F.Load();
                int[] a = { 0, 1, 0, 2 };
                for (int i = 3; i < args.Length && i < 7; i++) a[i - 3] = int.Parse(args[i]);
                EditorForm.Shot(eh, a[0], a[1] - 1, a[2], a[3] < 0 ? -1 : a[3], args[2]);
                return 0;
            }
            if (args.Length >= 3 && args[0] == "--profile-new") {   // <dir> <name>: the dir's setup as a new profile
                ProfInfo np = SmkProfile.Create(args[1], args[2], args[1]);
                Console.WriteLine(np.Dir + " " + np.Id);
                return 0;
            }
            if (args.Length >= 3 && args[0] == "--companion-shot") { // <png> <spec | settings>: the Companion dialog drawn
                Application.EnableVisualStyles();
                CompanionAsk.Shot(args[1], args[2] == "settings" ? null : args[2], args[2] == "settings");
                return 0;
            }
            if (args.Length >= 2 && args[0] == "--icons-shot") {     // <png>: the PAD and KNOB action dropdowns, opened, drawn
                DeckIcons.Shot(args[1]);
                return 0;
            }
            if (args.Length >= 5 && args[0] == "--name-shot") {     // <png> <title> <name> <ok>: the name dialog drawn
                Application.EnableVisualStyles();
                NameAsk.Shot(args[1], args[2], args[3], args[4]);
                return 0;
            }
            if (args.Length >= 3 && args[0] == "--titles-shot") {   // the title editor drawn: <dir with pads.ini> <png>
                Application.EnableVisualStyles();
                Pads tp = new Pads(Path.Combine(args[1], "pads.ini"));
                tp.Load();
                Helper th = new Helper(tp);
                th.F.Load();
                TitleEditor.Shot(th, args.Length > 3 ? int.Parse(args[3]) - 1 : 0, args[2]);
                return 0;
            }
            if (args.Length >= 2 && args[0] == "--shortcut") {    // the installer: a .lnk to this exe with the AUMID
                try {
                    Shortcut.Make(args[1], args.Length > 2 ? args[2] : "");
                    return 0;
                } catch (Exception) {
                    return 1;
                }
            }
            try {
                Shortcut.SetCurrentProcessExplicitAppUserModelID(Shortcut.AUMID);   // (the taskbar: one button, pinnable)
            } catch (Exception) {
            }
            bool first;
            using (Mutex m = new Mutex(true, "ArbiMouseHelper.SingleInstance", out first)) {
                if (!first) {                                      // (already running: its window shown)
                    try {
                        using (EventWaitHandle ev = EventWaitHandle.OpenExisting(Tray.SHOW_EVENT))
                            ev.Set();
                    } catch (Exception) {
                    }
                    return 0;
                }
                Application.EnableVisualStyles();
                Log("start " + Application.ExecutablePath);
                Application.Run(new Tray());
                Log("exit");
            }
            return 0;
        }
    }
}
