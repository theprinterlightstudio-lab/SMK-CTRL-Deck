// SPDX-License-Identifier: GPL-3.0-only
// SMK CTRL Deck: Bitfocus Companion.
//  A. COMPANION BUTTON: a Deck plugin action (com.arbi.deck / co.<spec>) that drives a Companion button over its HTTP
//     remote control (companion.free user guide 5.1, "HTTP Remote control"; POST, no body):
//       /api/location/<page>/<row>/<column>/press | down | up | rotate-left | rotate-right
//       /api/custom-variable/<name>/value?value=<value>
//     spec:  press/P/R/C   hold/P/R/C (down on press, up on release)   rotate/P/R/C (a knob: one rotate a detent; pressed:
//            press)   down/P/R/C, up/P/R/C   var/NAME (a knob: 0-127, its turns)   var/NAME=TEXT (a press: the text,
//            %20 a space)
//     A multi-action step: OPEN APP with "companion:<spec>" (PatchPages RunApp hands it here; no firmware change).
//  B. The SMK as a Companion Satellite surface (Satellite API, TCP 16622, one line a message): ADD-DEVICE with a
//     LAYOUT_MANIFEST (8 knobs "enc/0".."enc/7" in row 0, 16 pads "1/0".."2/7"); KEY-STATE's TEXT and COLOR shown on the
//     pad's card and LED through the V2 feedback of the page's actions sat.k0..sat.k15 / sat.e0..sat.e7 (made by "Make
//     this a Companion page"); KEY-PRESS / KEY-ROTATE back; sat.pgup / sat.pgdn: CHANGE-PAGE. PING every 2 s; reconnects
//     with a growing wait (1 2 4 8 16 30 s).
//     An SMK with COMPANION pads / knobs (V2 C_COMP): sat.k<n> on pad n / sat.e<n> on knob n compiled as those (no plugin
//     action slot); the SMK sends CONTROL (a pad down / up, a detent, < > on the page: Companion's pages), the Deck sends
//     each button's LOOK (its text, its colour on the card and the pad's LED).
// Settings: companion.ini in the Deck's folder (host, port, satellite, satport). Built with ArbiMouseHelper.cs.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;

namespace ArbiMouseHelper
{
    static class Companion
    {
        public static string Host = "127.0.0.1";
        public static int Port = 8000, SatPort = 16622;
        public static bool SatOn;
        public static string Dir;
        public static bool Sync;                                   // (the tests: each request done before the call returns)
        public static readonly List<string> Log = new List<string>();   // the last requests and how they went
        public const string PRE = "co.", APP = "companion:";
        public static readonly string[] MODES = { "PRESS", "HOLD", "ROTATE", "SET VARIABLE (knob 0-127)", "SET VARIABLE (text)" };
        static readonly string[] MODE_IDS = { "press", "hold", "rotate", "var", "var" };

        public static void Load(string dir)
        {
            Dir = dir;
            try {
                string f = Path.Combine(dir, "companion.ini");
                if (!File.Exists(f)) return;
                foreach (string l in File.ReadAllLines(f)) {
                    int e = l.IndexOf('=');
                    if (e < 0) continue;
                    string k = l.Substring(0, e).Trim().ToLowerInvariant(), v = l.Substring(e + 1).Trim();
                    int n;
                    if (k == "host" && v.Length > 0) Host = v;
                    else if (k == "port" && int.TryParse(v, out n) && n > 0 && n < 65536) Port = n;
                    else if (k == "satport" && int.TryParse(v, out n) && n > 0 && n < 65536) SatPort = n;
                    else if (k == "satellite") SatOn = v == "1";
                }
            } catch (Exception) {
            }
        }
        public static void Save()
        {
            if (Dir == null) return;
            try {
                File.WriteAllText(Path.Combine(Dir, "companion.ini"), "; SMK CTRL Deck: Bitfocus Companion\r\nhost=" + Host + "\r\nport=" + Port +
                                  "\r\nsatellite=" + (SatOn ? 1 : 0) + "\r\nsatport=" + SatPort + "\r\n");
            } catch (Exception) {
            }
        }

        // a spec from the editor's fields; null: not valid (a V2 id: 27 characters at most, no spaces)
        public static string Spec(int mode, int page, int row, int col, string name, string text)
        {
            string s;
            if (mode <= 2) s = MODE_IDS[mode] + "/" + page + "/" + row + "/" + col;
            else {
                name = (name ?? "").Trim();
                if (name.Length == 0) return null;
                s = "var/" + name + (mode == 4 ? "=" + Uri.EscapeDataString(text ?? "") : "");
            }
            return V2.IdOk(PRE + s) ? s : null;
        }
        public static bool Parse(string spec, out string mode, out string loc, out string name, out string text)
        {
            mode = loc = name = text = null;
            if (string.IsNullOrEmpty(spec)) return false;
            int sl = spec.IndexOf('/');
            if (sl <= 0) return false;
            mode = spec.Substring(0, sl);
            string rest = spec.Substring(sl + 1);
            if (mode == "var") {
                int eq = rest.IndexOf('=');
                name = eq < 0 ? rest : rest.Substring(0, eq);
                if (eq >= 0) text = Uri.UnescapeDataString(rest.Substring(eq + 1));
                return name.Length > 0;
            }
            string[] p = rest.Split('/');
            int a, b, c;
            if (p.Length != 3 || !int.TryParse(p[0], out a) || !int.TryParse(p[1], out b) || !int.TryParse(p[2], out c) || a < 0 || b < 0 || c < 0)
                return false;
            loc = a + "/" + b + "/" + c;
            return mode == "press" || mode == "hold" || mode == "rotate" || mode == "down" || mode == "up";
        }
        public static string Describe(string spec)
        {
            string m, l, n, t;
            if (!Parse(spec, out m, out l, out n, out t)) return null;
            if (m == "var") return "COMPANION: " + n + (t != null ? " = \"" + t + "\"" : " = the knob (0-127)");
            string[] p = l.Split('/');
            return "COMPANION " + m.ToUpperInvariant() + ": page " + p[0] + ", row " + p[1] + ", column " + p[2];
        }

        // sent one at a time, in order (a HOLD's down before its up, a knob's detents as turned), on one thread of its own
        static readonly Queue<string> queue = new Queue<string>();
        static Thread pump;
        public const int QUEUE_MAX = 512;                           // (Companion away: the oldest dropped)
        public static void Post(string path)
        {
            string url = "http://" + Host + ":" + Port + path;
            if (Sync) { Do(url); return; }
            lock (queue) {
                if (queue.Count >= QUEUE_MAX) queue.Dequeue();
                queue.Enqueue(url);
                if (pump == null) {
                    pump = new Thread(Pump) { IsBackground = true, Name = "Companion HTTP" };
                    pump.Start();
                }
                Monitor.Pulse(queue);
            }
        }
        static void Pump()
        {
            while (true) {
                string url;
                lock (queue) {
                    while (queue.Count == 0) Monitor.Wait(queue);
                    url = queue.Dequeue();
                }
                Do(url);
            }
        }
        // what an answer means (the log's words)
        public static string Meaning(string url, string code)
        {
            if (code == "204") return "204 (no button at that place in Companion)";
            if (code == "404" && url.Contains("/api/custom-variable/")) return "404 (no such custom variable: add it in Companion's Variables first)";
            if (code == "ConnectFailure") return "ConnectFailure (Companion not running, or another host / web port)";
            return code;
        }
        static void Do(string url)
        {
            string r;
            try {
                HttpWebRequest q = (HttpWebRequest)WebRequest.Create(url);
                q.Method = "POST";
                q.ContentLength = 0;
                q.Timeout = 2000;
                q.Proxy = null;
                using (HttpWebResponse rs = (HttpWebResponse)q.GetResponse()) r = ((int)rs.StatusCode).ToString();
            } catch (WebException e) {
                HttpWebResponse rs = e.Response as HttpWebResponse;
                r = rs != null ? ((int)rs.StatusCode).ToString() : e.Status.ToString();
            } catch (Exception e) {
                r = e.Message;
            }
            lock (Log) {
                Log.Add("POST " + url + " -> " + Meaning(url, r));
                if (Log.Count > 50) Log.RemoveAt(0);
            }
        }

        // a trigger of the action co.<spec> (or an OPEN APP step's, as a press): what goes to Companion; fb: the SMK's
        // card text, null none. acc: the knob value a SET VARIABLE keeps
        public static byte Trigger(string spec, byte type, short value, int[] acc, out string fb)
        {
            string m, l, n, t;
            fb = null;
            if (!Parse(spec, out m, out l, out n, out t)) return V2.INVALID;
            string at = "/api/location/" + l + "/";
            switch (m) {
            case "press":
                if (type == V2.T_PRESS) Post(at + "press");
                break;
            case "down":
            case "up":
                if (type == V2.T_PRESS) Post(at + m);
                break;
            case "hold":
                if (type == V2.T_PRESS) Post(at + "down");
                else if (type == V2.T_RELEASE) Post(at + "up");
                break;
            case "rotate":
                if (type == V2.T_PRESS) Post(at + "press");
                else if (type == V2.T_TURN)
                    for (int i = 0; i < Math.Min(16, Math.Abs((int)value)); i++) Post(at + (value < 0 ? "rotate-left" : "rotate-right"));
                break;
            case "var": {
                string v = null;
                if (t != null) {
                    if (type == V2.T_PRESS) v = t;
                } else if (type == V2.T_TURN && acc != null) {
                    acc[0] = Math.Max(0, Math.Min(127, acc[0] + value));
                    v = acc[0].ToString();
                }
                if (v != null) {
                    Post("/api/custom-variable/" + Uri.EscapeDataString(n) + "/value?value=" + Uri.EscapeDataString(v));
                    fb = (n.Length > 10 ? n.Substring(0, 10) : n) + " " + (v.Length > 5 ? v.Substring(0, 5) : v);
                }
                break;
            }
            }
            return V2.SUCCESS;
        }
        public static bool RunApp(string app)                       // OPEN APP "companion:<spec>": true, done here
        {
            if (app == null || !app.StartsWith(APP, StringComparison.OrdinalIgnoreCase)) return false;
            string fb;
            Trigger(app.Substring(APP.Length).Trim(), V2.T_PRESS, 0, null, out fb);
            return true;
        }
    }

    // B. the Satellite connection (its own thread; Helper gets KEY-STATE through KeyState)
    class CompanionSat
    {
        public const string DEV = "SMK37-CTRL";
        public Action<int, Color, string, bool> KeyState;            // 0..15 a pad, 16..23 a knob; colour, text, pressed
        public volatile string Status = "off";
        public int Connects, Wait;                                  // (the tests) connections made; the last wait (ms)
        public int[] Waits = { 1000, 2000, 4000, 8000, 16000, 30000 };
        readonly string host;
        readonly int port;
        volatile bool run;
        Thread th;
        TcpClient cl;
        StreamWriter w;
        readonly object wl = new object();

        public CompanionSat(string host, int port) { this.host = host; this.port = port; }
        public static string Cid(int i) { return i < 16 ? (1 + i / 8) + "/" + (i % 8) : "enc/" + (i - 16); }
        public static int Idx(string cid)
        {
            int n;
            if (cid.StartsWith("enc/") && int.TryParse(cid.Substring(4), out n) && n >= 0 && n < 8) return 16 + n;
            string[] p = cid.Split('/');
            int r, c;
            if (p.Length == 2 && int.TryParse(p[0], out r) && int.TryParse(p[1], out c) && r >= 1 && r <= 2 && c >= 0 && c < 8) return (r - 1) * 8 + c;
            return -1;
        }
        public static string Manifest()
        {
            StringBuilder s = new StringBuilder("{\"stylePresets\":{\"default\":{\"colors\":\"hex\",\"text\":true},\"encoder\":{\"colors\":\"hex\",\"text\":true}},\"controls\":{");
            for (int i = 0; i < 24; i++) {
                string id = Cid(i);
                s.Append((i > 0 ? "," : "") + "\"" + id + "\":{\"row\":" + (i < 16 ? 1 + i / 8 : 0) + ",\"column\":" + (i < 16 ? i % 8 : i - 16) +
                         (i >= 16 ? ",\"stylePreset\":\"encoder\"" : "") + "}");
            }
            return s.Append("}}").ToString();
        }

        public void Start()
        {
            if (run) return;
            run = true;
            th = new Thread(Loop) { IsBackground = true, Name = "Companion Satellite" };
            th.Start();
        }
        public void Stop()
        {
            run = false;
            Line("QUIT");
            try { if (cl != null) cl.Close(); } catch (Exception) { }
            Status = "off";
        }
        bool Line(string s)
        {
            lock (wl) {
                if (w == null) return false;
                try {
                    w.Write(s + "\n");
                    w.Flush();
                    return true;
                } catch (Exception) {
                    return false;
                }
            }
        }
        public bool Press(int i, bool down) { return Line("KEY-PRESS DEVICEID=" + DEV + " CONTROLID=\"" + Cid(i) + "\" PRESSED=" + (down ? "true" : "false")); }
        public bool Rotate(int i, int d)
        {
            bool ok = true;
            for (int k = 0; k < Math.Min(16, Math.Abs(d)); k++)
                ok &= Line("KEY-ROTATE DEVICEID=" + DEV + " CONTROLID=\"" + Cid(i) + "\" DIRECTION=" + (d < 0 ? -1 : 1));
            return ok;
        }
        public bool Page(int dir) { return Line("CHANGE-PAGE DEVICEID=" + DEV + " DIRECTION=" + (dir > 0 ? 1 : 0)); }

        void Loop()
        {
            int fail = 0;
            while (run) {
                try {
                    Status = "connecting to " + host + ":" + port;
                    TcpClient c = new TcpClient();
                    IAsyncResult ar = c.BeginConnect(host, port, null, null);
                    if (!ar.AsyncWaitHandle.WaitOne(3000) || !c.Connected) { c.Close(); throw new IOException("no answer"); }
                    c.EndConnect(ar);
                    cl = c;
                    NetworkStream ns = c.GetStream();
                    lock (wl) w = new StreamWriter(ns, new UTF8Encoding(false));
                    Connects++;
                    fail = 0;                                       // (a good connection: the next wait starts at 1 s again)
                    Session(new StreamReader(ns, Encoding.UTF8));
                } catch (Exception) {
                }
                lock (wl) w = null;
                try { if (cl != null) cl.Close(); } catch (Exception) { }
                if (KeyState != null && Connects > 0)                // (no Companion: its buttons' last looks not left on the SMK)
                    for (int i = 0; i < 24; i++) KeyState(i, Color.Black, "", false);
                if (!run) break;
                Wait = Waits[Math.Min(fail++, Waits.Length - 1)];
                Status = "not connected: trying again in " + Wait / 1000 + " s";
                for (int t = 0; t < Wait && run; t += 50) Thread.Sleep(50);
            }
        }
        void Session(StreamReader r)
        {
            DateTime ping = DateTime.UtcNow;
            cl.ReceiveTimeout = 500;
            while (run) {
                string l;
                try {
                    l = r.ReadLine();
                } catch (IOException) {
                    if (!cl.Connected) return;
                    l = "";                                         // (a timeout: time to ping)
                }
                if (l == null) return;                              // (Companion closed it)
                if ((DateTime.UtcNow - ping).TotalMilliseconds >= 2000) {
                    ping = DateTime.UtcNow;
                    if (!Line("PING smk")) return;
                }
                l = l.Trim();
                if (l.Length == 0) continue;
                string cmd = l.Split(' ')[0];
                Dictionary<string, string> a = Args(l);
                switch (cmd) {
                case "BEGIN":
                    Status = "connected (Companion " + (a.ContainsKey("CompanionVersion") ? a["CompanionVersion"] : "?") + ")";
                    Line("ADD-DEVICE DEVICEID=" + DEV + " PRODUCT_NAME=\"SMK-37 CTRL Deck\" SERIAL=\"smk37:ctrl-deck\" CAN_CHANGE_PAGE=true LAYOUT_MANIFEST=" +
                         Convert.ToBase64String(Encoding.UTF8.GetBytes(Manifest())));
                    break;
                case "PING":
                    Line("PONG" + l.Substring(4));
                    break;
                case "ADD-DEVICE":
                    if (l.Contains("ERROR")) Status = "Companion refused the SMK: " + l;
                    break;
                case "KEY-STATE": {
                    string id;
                    int i = a.TryGetValue("CONTROLID", out id) ? Idx(id) : a.TryGetValue("KEY", out id) ? Idx(id) : -1;
                    if (i < 0 || KeyState == null) break;
                    string tx = "", col;
                    if (a.TryGetValue("TEXT", out id)) {
                        try { tx = Encoding.UTF8.GetString(Convert.FromBase64String(id)); } catch (Exception) { }
                    }
                    string ty;
                    if (tx.Length == 0 && a.TryGetValue("TYPE", out ty)) tx = PageText(ty, a.TryGetValue("LOCATION", out id) ? id : null);
                    Color cc = Color.Black;
                    if (a.TryGetValue("COLOR", out col)) cc = ColorOf(col);
                    string pr;
                    KeyState(i, cc, tx, a.TryGetValue("PRESSED", out pr) && (pr == "1" || pr == "true"));
                    break;
                }
                case "KEYS-CLEAR":
                    if (KeyState != null) for (int i = 0; i < 24; i++) KeyState(i, Color.Black, "", false);
                    break;
                }
            }
        }
        // Companion's page buttons come with no text, only their TYPE: their words on the SMK
        public static string PageText(string type, string location)
        {
            if (type == "PAGEUP") return "PAGE UP";
            if (type == "PAGEDOWN") return "PAGE DOWN";
            if (type == "PAGENUM") {
                string pg = location != null && location.IndexOf('/') > 0 ? location.Substring(0, location.IndexOf('/')) : "";
                return ("PAGE " + pg).Trim();
            }
            return "";
        }
        public static Color ColorOf(string s)
        {
            try {
                s = s.Trim();
                if (s.StartsWith("#") && s.Length == 7) return Color.FromArgb(Convert.ToInt32(s.Substring(1, 2), 16), Convert.ToInt32(s.Substring(3, 2), 16), Convert.ToInt32(s.Substring(5, 2), 16));
                if (s.StartsWith("rgb(")) {
                    string[] p = s.Substring(4).TrimEnd(')').Split(',');
                    return Color.FromArgb(int.Parse(p[0].Trim()), int.Parse(p[1].Trim()), int.Parse(p[2].Trim()));
                }
            } catch (Exception) {
            }
            return Color.Black;
        }
        public static Dictionary<string, string> Args(string l)             // NAME=value NAME="a value"
        {
            Dictionary<string, string> d = new Dictionary<string, string>();
            int i = l.IndexOf(' ');
            while (i >= 0 && i < l.Length) {
                while (i < l.Length && l[i] == ' ') i++;
                int e = l.IndexOf('=', i);
                if (e < 0) break;
                string k = l.Substring(i, e - i);
                string v;
                if (e + 1 < l.Length && l[e + 1] == '"') {
                    int q = l.IndexOf('"', e + 2);
                    if (q < 0) q = l.Length;
                    v = l.Substring(e + 2, q - e - 2);
                    i = q + 1;
                } else {
                    int sp = l.IndexOf(' ', e);
                    if (sp < 0) sp = l.Length;
                    v = l.Substring(e + 1, sp - e - 1);
                    i = sp;
                }
                d[k] = v;
            }
            return d;
        }
    }

    partial class Helper
    {
        public CompanionSat Sat;
        public readonly Color[] SatColor = new Color[24];
        public readonly string[] SatText = new string[24];

        // every co.<spec> action the PATCH pages use: registered (so the SMK can run it and the editor list it)
        public void CompanionScan()
        {
            if (PB == null) return;
            for (int p = 0; p < PP.PAGES; p++) {
                for (int i = 0; i <= PP.PED; i++) CompanionScanOne(PB.Pad[p, i].Plugin, PB.Pad[p, i].Action);
                for (int i = 0; i < PP.KNOBS_N; i++) CompanionScanOne(PB.Knob[p, i].Plugin, PB.Knob[p, i].Action);
            }
        }
        void CompanionScanOne(string pl, string ac)
        {
            if (pl == DeckPlugin.ID && ac != null && ac.StartsWith(Companion.PRE)) CompanionEnsure(ac.Substring(Companion.PRE.Length));
        }
        public V2Action CompanionEnsure(string spec)
        {
            string id = Companion.PRE + spec;
            if (!V2.IdOk(id)) return null;
            V2Action a = V2Actions.Find(x => x.Plugin == DeckPlugin.ID && x.Action == id && x.Run != null);
            if (a != null) return a;
            int[] acc = { 0 };
            a = V2Add(DeckPlugin.ID, id, delegate(V2Trigger t) {
                string fb;
                byte r = Companion.Trigger(spec, t.Type, t.Value, acc, out fb);
                if (fb != null) V2Feedback(a, fb);
                return r;
            });
            return a;
        }

        // B: the Satellite's actions, and the connection on / off (companion.ini satellite=1)
        public void SatActions()
        {
            for (int i = 0; i < 24; i++) {
                int k = i;
                V2Add(DeckPlugin.ID, i < 16 ? "sat.k" + i : "sat.e" + (i - 16), delegate(V2Trigger t) {
                    CompanionSat s = Sat;
                    if (s == null) return V2.UNAVAILABLE;
                    bool ok = t.Type == V2.T_PRESS ? s.Press(k, true) : t.Type == V2.T_RELEASE ? s.Press(k, false)
                              : t.Type == V2.T_TURN ? s.Rotate(k, t.Value) : true;
                    return ok ? V2.SUCCESS : V2.UNAVAILABLE;
                });
            }
            V2Add(DeckPlugin.ID, "sat.pgup", delegate(V2Trigger t) { return SatPage(t, 1); });
            V2Add(DeckPlugin.ID, "sat.pgdn", delegate(V2Trigger t) { return SatPage(t, -1); });
        }
        byte SatPage(V2Trigger t, int dir)
        {
            CompanionSat s = Sat;
            if (s == null) return V2.UNAVAILABLE;
            if (t.Type == V2.T_TURN) dir = t.Value > 0 ? 1 : -1;
            else if (t.Type != V2.T_PRESS) return V2.SUCCESS;
            return s.Page(dir) ? V2.SUCCESS : V2.UNAVAILABLE;
        }
        // (C_COMP) every button's look again (the SMK's link came up: it has none)
        void SatLooks()
        {
            if (!V2Comp || Sat == null) return;
            for (int i = 0; i < 24; i++) if (SatText[i] != null) V2Look(i, SatColor[i], SatPressed[i], SatText[i]);
        }
        // (C_COMP) a COMPANION pad / knob used on the SMK: to Companion (kind 5 a pad, 6 a knob, 7 < >: its pages)
        void SatControl(byte type, short value, byte kind, byte idx)
        {
            CompanionSat s = Sat;
            if (s == null) return;
            if (kind == 5 && idx < 16 && (type == V2.T_PRESS || type == V2.T_RELEASE)) s.Press(idx, type == V2.T_PRESS);
            else if (kind == 6 && idx < 8 && type == V2.T_TURN) s.Rotate(16 + idx, value);
            else if (kind == 7 && type == V2.T_PRESS && value != 0) s.Page(value > 0 ? 1 : -1);
            else V2Bad++;
        }
        public void SatStart()
        {
            SatStop();
            if (!Companion.SatOn) return;
            CompanionSat s = new CompanionSat(Companion.Host, Companion.SatPort);
            s.KeyState = SatKey;
            Sat = s;
            s.Start();
        }
        public void SatStop()
        {
            CompanionSat s = Sat;
            Sat = null;
            if (s != null) s.Stop();
        }
        // a Companion button's look: its text on the SMK card (V2 text feedback), its LED on unless black. (The SMK's
        // pad LEDs take a colour only from the PATCH page itself: a live colour needs a new V2 feedback, F_RGB)
        readonly bool[] SatPressed = new bool[24];
        void SatKey(int i, Color c, string text, bool pressed)
        {
            SatColor[i] = c;
            SatText[i] = text;
            SatPressed[i] = pressed;
            lock (this) V2Look(i, c, pressed, text);
            string id = i < 16 ? "sat.k" + i : "sat.e" + (i - 16);
            lock (this) {
                V2Action a = V2Actions.Find(x => x.Plugin == DeckPlugin.ID && x.Action == id && x.Run != null);
                if (a == null) return;
                string t = (text ?? "").Replace("\n", " ").Replace("\\n", " ").Trim().ToUpperInvariant();
                V2Feedback(a, t.Length > 0 ? t : " ");
                V2Led(a, c.R + c.G + c.B > 40 || pressed);
            }
        }
    }
}

namespace ArbiMouseHelper
{
    using System.Windows.Forms;

    // the COMPANION BUTTON's settings (one dialog for a pad or a knob); the host and port are the Deck's (companion.ini)
    class CompanionAsk : Form
    {
        static readonly Color BG = Color.FromArgb(24, 24, 27), PANEL = Color.FromArgb(34, 34, 40), TXT = Color.FromArgb(230, 230, 235),
                              DIM = Color.FromArgb(130, 130, 140), ACC = Color.FromArgb(150, 20, 26);
        public string Result;                                   // the spec, null: cancelled
        ComboBox mode;
        NumericUpDown pg, row, col, port, sport;
        TextBox var, text, host;
        CheckBox sat;
        Label err;
        Label L(string s, int x, int y, int w) { Label l = new Label { Text = s, ForeColor = DIM, Font = new Font("Segoe UI", 8f, FontStyle.Bold) }; l.SetBounds(x, y, w, 16); Controls.Add(l); return l; }
        NumericUpDown N(int x, int y, int w, int lo, int hi, int v)
        {
            NumericUpDown n = new NumericUpDown { Minimum = lo, Maximum = hi, Value = Math.Max(lo, Math.Min(hi, v)), BackColor = PANEL, ForeColor = TXT, BorderStyle = BorderStyle.FixedSingle };
            n.SetBounds(x, y, w, 26);
            Controls.Add(n);
            return n;
        }
        TextBox T(int x, int y, int w, string v)
        {
            TextBox t = new TextBox { Text = v ?? "", BackColor = PANEL, ForeColor = TXT, BorderStyle = BorderStyle.FixedSingle };
            t.SetBounds(x, y, w, 26);
            Controls.Add(t);
            return t;
        }
        Button Btn(string s, int x, int y, int w, Color c)
        {
            Button b = new Button { Text = s, FlatStyle = FlatStyle.Flat, BackColor = c, ForeColor = Color.White, Font = new Font("Segoe UI", 9.5f, FontStyle.Bold) };
            b.FlatAppearance.BorderColor = Color.FromArgb(70, 70, 76);
            b.SetBounds(x, y, w, 32);
            Controls.Add(b);
            return b;
        }
        // settingsOnly: the Deck's Companion settings alone (host, ports, the Satellite)
        public CompanionAsk(string spec, int defMode, bool settingsOnly)
        {
            Text = settingsOnly ? "Companion settings" : "Companion button";
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MinimizeBox = MaximizeBox = false;
            StartPosition = FormStartPosition.CenterParent;
            ShowInTaskbar = false;
            BackColor = BG;
            ForeColor = TXT;
            Font = new Font("Segoe UI", 9.5f);
            ClientSize = new Size(460, settingsOnly ? 230 : 330);
            Label t = new Label { Text = settingsOnly ? "BITFOCUS COMPANION" : "COMPANION BUTTON", Font = new Font("Segoe UI", 12f, FontStyle.Bold) };
            t.SetBounds(16, 12, 420, 26);
            Controls.Add(t);
            int y = 48;
            if (!settingsOnly) {
                string m, l, n, x;
                bool ok = Companion.Parse(spec, out m, out l, out n, out x);
                int mi = !ok ? defMode : m == "hold" ? 1 : m == "rotate" ? 2 : m == "var" ? (x != null ? 4 : 3) : 0;
                int[] at = { 1, 0, 0 };
                if (ok && l != null) { string[] p = l.Split('/'); for (int i = 0; i < 3; i++) at[i] = int.Parse(p[i]); }
                L("WHAT IT DOES", 16, y, 200);
                mode = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, BackColor = PANEL, ForeColor = TXT, FlatStyle = FlatStyle.Flat };
                mode.Items.AddRange(Companion.MODES);
                mode.SelectedIndex = mi;
                mode.SetBounds(16, y + 18, 428, 26);
                Controls.Add(mode);
                y += 56;
                L("PAGE", 16, y, 80); L("ROW", 110, y, 80); L("COLUMN", 204, y, 80);
                pg = N(16, y + 18, 84, 1, 99, at[0]); row = N(110, y + 18, 84, 0, 99, at[1]); col = N(204, y + 18, 84, 0, 99, at[2]);
                L("its place in Companion", 298, y + 22, 150).Font = new Font("Segoe UI", 8f);
                y += 56;
                L("VARIABLE (custom)", 16, y, 200); L("TEXT", 236, y, 200);
                var = T(16, y + 18, 210, n); text = T(236, y + 18, 208, x);
                y += 56;
                mode.SelectedIndexChanged += delegate { Enable(); };
            }
            L("COMPANION HOST", 16, y, 200); L("WEB PORT", 236, y, 100); L("SATELLITE PORT", 340, y, 110);
            host = T(16, y + 18, 210, Companion.Host);
            port = N(236, y + 18, 94, 1, 65535, Companion.Port);
            sport = N(340, y + 18, 104, 1, 65535, Companion.SatPort);
            y += 52;
            if (settingsOnly) {
                sat = new CheckBox { Text = "The SMK as a Companion Satellite surface (its Companion pages)", Checked = Companion.SatOn, ForeColor = TXT };
                sat.SetBounds(16, y, 430, 24);
                Controls.Add(sat);
                y += 30;
            }
            err = L("", 16, y, 430);
            err.ForeColor = Color.FromArgb(255, 120, 120);
            Button okb = Btn("OK", 256, ClientSize.Height - 46, 92, ACC);
            Button cb = Btn("Cancel", 354, ClientSize.Height - 46, 92, PANEL);
            okb.Click += delegate {
                string s = "";
                if (!settingsOnly) {
                    s = Companion.Spec(mode.SelectedIndex, (int)pg.Value, (int)row.Value, (int)col.Value, var.Text, text.Text);
                    if (s == null) { err.Text = mode.SelectedIndex >= 3 ? "A variable name, no spaces; name and text 20 characters at most" : "Not valid"; return; }
                }
                if (host.Text.Trim().Length == 0) { err.Text = "The host (127.0.0.1: this PC)"; return; }
                Companion.Host = host.Text.Trim();
                Companion.Port = (int)port.Value;
                Companion.SatPort = (int)sport.Value;
                if (sat != null) Companion.SatOn = sat.Checked;
                Companion.Save();
                Result = s;
                Close();
            };
            cb.Click += delegate { Close(); };
            AcceptButton = okb;
            CancelButton = cb;
            if (!settingsOnly) Enable();
        }
        void Enable()
        {
            int m = mode.SelectedIndex;
            pg.Enabled = row.Enabled = col.Enabled = m <= 2;
            var.Enabled = m >= 3;
            text.Enabled = m == 4;
        }
        public static void Shot(string png, string spec, bool settings)      // (--companion-shot)
        {
            using (CompanionAsk f = new CompanionAsk(spec, 0, settings)) {
                f.StartPosition = FormStartPosition.Manual;
                f.Location = new Point(-3000, 0);
                f.Show();
                Application.DoEvents();
                using (Bitmap b = new Bitmap(f.Width, f.Height)) {
                    f.DrawToBitmap(b, new Rectangle(0, 0, f.Width, f.Height));
                    b.Save(png, System.Drawing.Imaging.ImageFormat.Png);
                }
            }
        }
    }

    partial class EditorForm
    {
        // a COMPANION item from the ACTIONS list: its settings asked; the Deck action co.<spec>, null: cancelled
        string CompanionPick(int kind, string act)
        {
            int dm = 0;
            int.TryParse(act.Substring(Companion.APP.Length), out dm);
            using (CompanionAsk a = new CompanionAsk(null, dm, false)) {
                a.ShowDialog(this);
                if (a.Result == null) return null;
                h.CompanionEnsure(a.Result);
                return Companion.PRE + a.Result;
            }
        }
        // the inspector's words for a Deck action of this file's, null: not one
        public static string CompanionActionName(string action)
        {
            if (action == null) return null;
            if (action.StartsWith(Companion.PRE)) return Companion.Describe(action.Substring(Companion.PRE.Length)) ?? "COMPANION: not valid";
            if (action.StartsWith("sat.k")) return "COMPANION SATELLITE: pad " + (int.Parse("0" + action.Substring(5)) + 1);
            if (action.StartsWith("sat.e")) return "COMPANION SATELLITE: knob " + (int.Parse("0" + action.Substring(5)) + 1);
            if (action == "sat.pgup") return "COMPANION SATELLITE: next page";
            if (action == "sat.pgdn") return "COMPANION SATELLITE: previous page";
            return null;
        }
        void CompanionMenu(Control at)
        {
            ContextMenuStrip m = new ContextMenuStrip();
            m.Items.Add("Companion settings (host, ports, Satellite)…", null, delegate {
                using (CompanionAsk a = new CompanionAsk(null, 0, true)) {
                    a.ShowDialog(this);
                    if (a.Result != null) { h.SatStart(); status.Text = Companion.SatOn ? "Companion Satellite: on (" + Companion.Host + ":" + Companion.SatPort + ")" : "Companion Satellite: off"; }
                }
            });
            m.Items.Add("Make PATCH " + (PPage + 1) + " a Companion Satellite page (its 16 pads and 8 knobs)", null, delegate { CompanionPage(); });
            m.Items.Add("Satellite: " + (h.Sat != null ? h.Sat.Status : "off"), null, null).Enabled = false;
            m.Items.Add("The last Companion requests", null, delegate {
                string s;
                lock (Companion.Log) s = Companion.Log.Count == 0 ? "None yet." : string.Join("\r\n", Companion.Log.ToArray());
                MessageBox.Show(this, s, "Companion requests");
            });
            m.Show(at, new Point(0, at.Height));
        }
        // the page as Companion's: pads 1-16 its buttons (sat.k0..15), knobs its encoders (sat.e0..7); the old page kept
        // in the undo (Revert) until it is sent
        void CompanionPage()
        {
            if (MessageBox.Show(this, "PATCH " + (PPage + 1) + "'s 16 pads and 8 knobs become Companion's buttons and encoders (the Satellite surface).\r\n" +
                                "What they do now is replaced (Revert undoes it before you send it). Go on?", "Companion page", MessageBoxButtons.OKCancel) != DialogResult.OK)
                return;
            h.SatActions();
            PatchBook b = PW();
            for (int i = 0; i < 16; i++) {
                PPad d = b.Pad[PPage, i];
                d.T = PP.PK_ACTION; d.Plugin = DeckPlugin.ID; d.Action = "sat.k" + i; d.Title = "";   // (no title: Companion's text)
            }
            for (int i = 0; i < PP.KNOBS_N; i++) {
                PKnob k = b.Knob[PPage, i];
                k.T = PP.KT_ACTION; k.Plugin = DeckPlugin.ID; k.Action = "sat.e" + i; k.Title = "";
            }
            b.PageName[PPage] = "COMPANION";
            if (!Companion.SatOn) {
                Companion.SatOn = true;
                Companion.Save();
                h.SatStart();
            }
            PDirty();
            PSelect(0, 0);
            pgrid.Invalidate();
            status.Text = "PATCH " + (PPage + 1) + " is a Companion page: send it to the SMK";
        }
    }
}
