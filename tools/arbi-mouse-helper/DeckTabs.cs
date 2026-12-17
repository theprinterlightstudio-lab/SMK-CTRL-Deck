// SPDX-License-Identifier: GPL-3.0-only
// SMK CTRL Deck: the GLOBAL tab's sections (SMK SETTINGS, HELPER: what the small window had) and the PORTS tab
// (PortRelay.cs). The PATCH PAGES layout: a list on the left, the content in the middle, notes / actions on the right.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    partial class EditorForm
    {
        public const int TAB_PORTS = 6;
        ComboBox gdped, gdpmode;                                  // (stage 2s) GLOBAL: DAW MODE's pedal
        Label ldped;
        ComboBox mshow;                                           // (stage 2r) the MIDI inspector's SHOW
        Label lmshow;
        public const string APP = "SMK CTRL Deck";
        // the tray's own actions (null: --editor-shot, no tray)
        public Action<bool> OnClip, OnFocus, OnStartup;
        public Action OnFolder, OnReset, OnExit;
        public Func<bool> StartupOn;

        Panel gsmk, ghelp, gright;
        Button[] gsec = new Button[4];                            // SMK SETTINGS, HELPER, (v13) MODES + ZONES, CALIBRATE
        public int GSec;
        Label hStatus, hVer, hPads, hFx, hPend;
        CheckBox hClip, hFocus, hStart;

        static Button ListButton(Control parent, string s, int y, EventHandler click)
        {
            Button b = B(parent, s, 0, y, 170, 30, click);
            b.TextAlign = ContentAlignment.MiddleLeft;
            b.Padding = new Padding(8, 0, 0, 0);
            return b;
        }
        static CheckBox Check(Control parent, string s, int x, int y, int w)
        {
            CheckBox c = new CheckBox();
            c.Text = s;
            c.ForeColor = TXT;
            c.Font = new Font("Segoe UI", 9.5f);
            c.SetBounds(x, y, w, 24);
            parent.Controls.Add(c);
            return c;
        }

        // GLOBAL: the SMK's settings (built by BuildGlobal) moved into a section; HELPER beside it
        void BuildGlobalSections()
        {
            gp.BackColor = BG;
            gp.SetBounds(16, 56, 1208, 640);
            gp.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Bottom | AnchorStyles.Right;
            gsmk = new Panel();
            gsmk.BackColor = PANEL;
            gsmk.SetBounds(184, 0, 780, 640);
            Control[] was = new Control[gp.Controls.Count];
            gp.Controls.CopyTo(was, 0);
            foreach (Control c in was) gsmk.Controls.Add(c);
            gp.Controls.Add(gsmk);
            gright = new Panel();
            gright.BackColor = PANEL;
            gright.SetBounds(976, 0, 232, 640);
            gp.Controls.Add(gright);
            L(gright, "NOTES", 12, 12, 200, DIM, 8.5f, true);
            gnote.Parent = gright;
            gnote.SetBounds(12, 36, 210, 400);
            gpnote.Parent = gright;
            gpnote.SetBounds(12, 440, 210, 120);

            L(gp, "SECTIONS", 0, 0, 170, DIM, 8.5f, true);
            gsec[0] = ListButton(gp, "SMK SETTINGS", 20, delegate { ShowSec(0); });
            gsec[1] = ListButton(gp, "HELPER  (this PC)", 52, delegate { ShowSec(1); });

            ghelp = new Panel();
            ghelp.BackColor = PANEL;
            ghelp.SetBounds(184, 0, 780, 640);
            gp.Controls.Add(ghelp);
            L(ghelp, "HELPER   (" + APP + " on this PC)", 16, 12, 700, TXT, 14f, true);
            hStatus = L(ghelp, "", 16, 58, 700, TXT, 11f, true);
            hVer = L(ghelp, "", 16, 86, 740, DIM, 9f, false);
            hPads = L(ghelp, "", 16, 112, 700, TXT, 9.5f, false);
            hFx = L(ghelp, "", 16, 136, 700, TXT, 9.5f, false);
            hPend = L(ghelp, "", 16, 160, 700, Color.FromArgb(255, 150, 0), 9.5f, false);
            L(ghelp, "MOUSE PADS AND FX KNOBS", 16, 198, 700, DIM, 9f, true);
            hClip = Check(ghelp, "Snap: copy X,Y to the clipboard", 16, 222, 600);
            hFocus = Check(ghelp, "Window pads / FX knobs: bring the window to the front", 16, 250, 600);
            L(ghelp, "WINDOWS", 16, 294, 700, DIM, 9f, true);
            hStart = Check(ghelp, "Start with Windows", 16, 318, 600);
            B(ghelp, "Open the pads folder", 16, 362, 190, 32, delegate { if (OnFolder != null) OnFolder(); });
            B(ghelp, "Reset all saved coordinates...", 214, 362, 230, 32, delegate { if (OnReset != null) OnReset(); });
            Button ex = B(ghelp, "Exit " + APP, 452, 362, 170, 32, delegate { if (OnExit != null) OnExit(); });
            ex.BackColor = Color.FromArgb(90, 20, 24);
            L(ghelp, "Closing this window keeps " + APP + " running in the tray (double-click the tray icon: this window again).\n" +
                     "Exit stops it: the SMK's Mouse Mode and PATCH keys / apps need it running.", 16, 412, 740, DIM, 9f, false).Height = 44;
            hClip.CheckedChanged += delegate {
                if (loading) return;
                if (OnClip != null) OnClip(hClip.Checked); else h.P.Clipboard = hClip.Checked;
            };
            hFocus.CheckedChanged += delegate {
                if (loading) return;
                if (OnFocus != null) OnFocus(hFocus.Checked); else h.P.FocusOnPress = hFocus.Checked;
            };
            hStart.CheckedChanged += delegate {
                if (loading) return;
                if (OnStartup != null) OnStartup(hStart.Checked);
            };
            BuildModesSections();                                  // (v13: DeckModes.cs)
            ShowSec(0);
        }
        public void ShowSec(int s)
        {
            GSec = s;
            for (int i = 0; i < gsec.Length; i++) gsec[i].BackColor = i == s ? Color.FromArgb(150, 20, 26) : KEY;
            gsmk.Visible = s == 0;
            ghelp.Visible = s == 1;
            gright.Visible = s == 0;
            if (gmodes != null) gmodes.Visible = s == 2;
            if (gcal != null) gcal.Visible = s == 3;
            if (s >= 2) {
                bool was = loading;
                loading = true;
                RefillModes();
                loading = was;
            }
            RefillHelperSec();
        }
        public void RefillHelperSec()
        {
            if (ghelp == null || GSec != 1) return;
            bool was = loading;
            loading = true;
            hStatus.Text = h.Status;
            hStatus.ForeColor = h.Connected ? Color.FromArgb(40, 210, 80) : DIM;
            hVer.Text = "Protocol " + Proto.VERSION + "   ·   saved in " + Path.GetDirectoryName(h.P.Path);
            hPads.Text = "Mouse pads saved: " + h.PadCount() + " of 16";
            hFx.Text = "FX page knob spots saved: " + h.FxCount() + " of 128 (16 pages x 8)";
            hPend.Text = h.P.PendingReset != 0 ? "A reset waits for the SMK-37 to connect." : "";
            hClip.Checked = h.P.Clipboard;
            hFocus.Checked = h.P.FocusOnPress;
            hStart.Checked = StartupOn != null && StartupOn();
            hStart.Enabled = OnStartup != null;
            loading = was;
        }

        // ---- PORTS ----
        Button tabPorts;
        Panel portPan, prt;
        Button[] pportRow = new Button[3];
        int PortSel;
        PortGrid pgridP;
        CheckBox relayOn, fm1On;
        Label pmsg, pinfoHead, pinfo, fm1State;
        public Relay Rel;                                         // (the tray's; null: --editor-shot)
        public Fm1Link Fm1;                                       // (the tray's; null: --editor-shot)
        List<string> loopNames = new List<string>(), devIns = new List<string>(), devOuts = new List<string>();
        string loopErr = "";
        bool portsRead;

        // the tabs in Arbi's order: PATCH PAGES, MOUSE PADS, KNOBS + FADERS, FX PAGES, KEYBED, GLOBAL, PORTS; the status
        // line after them
        void LayoutTabs()
        {
            Button[] t = { tabPatch, tabPads, tabMidi, tabFx, tabKeys, tabGlob, tabPorts };
            int[] w = { 120, 116, 136, 104, 92, 92, 84 };
            int x = 16;
            for (int i = 0; i < t.Length; i++) {
                t[i].SetBounds(x, 12, w[i], 32);
                x += w[i] + 6;
            }
            status.Left = x + 4;
            status.Width = 994 - status.Left;
        }
        void BuildPorts()
        {
            tabPorts = B(this, "PORTS", 772, 12, 100, 32, delegate { SetTab(TAB_PORTS); });
            status.Left = 884;
            status.Width = 110;
            status.AutoEllipsis = true;
            portPan = new Panel();
            portPan.BackColor = BG;
            portPan.SetBounds(16, 56, 1208, 640);
            portPan.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Bottom | AnchorStyles.Right;
            portPan.Visible = false;
            Controls.Add(portPan);
            L(portPan, "SMK USB PORTS", 0, 0, 170, DIM, 8.5f, true);
            for (int p = 0; p < 3; p++) {
                int pp = p;
                pportRow[p] = ListButton(portPan, Ports.SMK[p], 20 + 32 * p, delegate { PortSel = pp; RefillPorts(); });
            }
            L(portPan, "WINDOWS MIDI SERVICES", 0, 130, 170, DIM, 8.5f, true);
            B(portPan, "Read the ports again", 0, 150, 170, 30, delegate { ReadPorts(); RefillPorts(); });
            L(portPan, "PORTS  ·  the SMK's USB ports and the loopbacks a DAW opens", 184, 0, 600, TXT, 9f, true);
            pgridP = new PortGrid(this);
            pgridP.SetBounds(184, 22, 600, 470);
            portPan.Controls.Add(pgridP);
            pmsg = L(portPan, "", 184, 500, 600, DIM, 9f, false);
            pmsg.Height = 130;

            prt = new Panel();
            prt.BackColor = PANEL;
            prt.SetBounds(792, 0, 416, 640);
            portPan.Controls.Add(prt);
            pinfoHead = L(prt, "", 16, 14, 390, TXT, 13f, true);
            pinfo = L(prt, "", 16, 48, 390, TXT, 9.5f, false);
            pinfo.Height = 150;
            L(prt, "CREATE", 16, 210, 390, DIM, 8.5f, true);
            Button mk = B(prt, "Create missing ports...", 16, 232, 230, 34, delegate { CreateMissing(); });
            mk.BackColor = Color.FromArgb(150, 20, 26);
            L(prt, "Makes only the loopbacks this list shows as missing (midi.exe basic-loopback create, saved). " +
                   "Nothing is removed or renamed; MidiKeys_IN / MidiKeys_OUT and your other ports are not touched.",
              16, 272, 390, DIM, 8.5f, false).Height = 48;
            L(prt, "RELAY", 16, 334, 390, DIM, 8.5f, true);
            relayOn = Check(prt, "Relay on  (off by default; saved)", 16, 356, 380);
            relayOn.CheckedChanged += delegate {
                if (loading) return;
                SaveRelay(relayOn.Checked);
                if (Rel != null) Rel.Set(relayOn.Checked);
                RefillPorts();
            };
            L(prt, "While on, this helper copies each SMK port to its loopback and back, as it comes (SysEx too: the MCU / HUI " +
                   "handshake and LCD). A missing port is tried again (3 s, doubling up to 30 s).\n\n" +
                   "In a DAW pick either the ARBI USB ports or the loopbacks, not both (input would arrive twice). " +
                   "The USB ports always work without this relay.", 16, 388, 390, DIM, 8.5f, false).Height = 130;
            L(prt, "FM-1 LINK  ·  FM1 REMOTE", 16, 528, 390, DIM, 8.5f, true);
            fm1On = Check(prt, "Link the SMK-37 and the FM-1 automatically", 16, 548, 380);
            fm1On.CheckedChanged += delegate {
                if (loading) return;
                SavePort("fm1", fm1On.Checked);
                if (Fm1 != null) Fm1.Set(fm1On.Checked);
                ShowFm1();
            };
            fm1State = L(prt, "", 16, 578, 390, TXT, 9.5f, false);
            fm1State.Height = 50;
            System.Windows.Forms.Timer ft = new System.Windows.Forms.Timer();
            ft.Interval = 500;
            ft.Tick += delegate { if (portPan.Visible) ShowFm1(); };
            ft.Start();
            Disposed += delegate { ft.Dispose(); };
        }
        public static string RelayFile(Helper h) { return Path.Combine(Path.GetDirectoryName(h.P.Path), "ports.ini"); }
        public static bool RelaySaved(Helper h)
        {
            try { return File.Exists(RelayFile(h)) && File.ReadAllText(RelayFile(h)).Contains("relay=1"); } catch (Exception) { return false; }
        }
        void SaveRelay(bool v) { SavePort("relay", v); }
        // ports.ini with one setting changed, the others kept
        public static string PortsText(string was, string key, bool v)
        {
            string t = "; SMK CTRL Deck: the PORTS tab\r\n";
            foreach (string l in (was ?? "").Replace("\r", "").Split('\n'))
                if (l.Length > 0 && l[0] != ';' && !l.StartsWith(key + "=")) t += l + "\r\n";
            return t + key + "=" + (v ? 1 : 0) + "\r\n";
        }
        void SavePort(string key, bool v)
        {
            string f = RelayFile(h);
            try { File.WriteAllText(f, PortsText(File.Exists(f) ? File.ReadAllText(f) : "", key, v)); } catch (Exception) { }
        }
        // the FM-1 link: on unless switched off; without Windows MIDI Services a port opens for one program only, so there
        // it is off until switched on (it would keep the SMK's port from a DAW)
        public static bool Fm1Saved(Helper h)
        {
            try {
                string t = File.Exists(RelayFile(h)) ? File.ReadAllText(RelayFile(h)) : "";
                return t.Contains("fm1=1") || (!t.Contains("fm1=0") && Ports.MidiExe() != null);
            } catch (Exception) { return false; }
        }
        void ShowFm1()
        {
            string s = Fm1 == null ? "-" : Fm1.State + (Fm1.ToFm1 > 0 ? "\n" + Fm1.ToFm1 + " messages to the FM-1, " + Fm1.ToSmk + " back" : "");
            if (fm1State.Text != s) fm1State.Text = s;
        }
        void ReadPorts()
        {
            portsRead = true;
            try { devIns = Mm.Ins(); devOuts = Mm.Outs(); } catch (Exception) { devIns = new List<string>(); devOuts = new List<string>(); }
            string exe = Ports.MidiExe();
            loopErr = "";
            loopNames = new List<string>();
            if (exe == null) { loopErr = "midi.exe (Windows MIDI Services) not found: loopbacks read from the MIDI device list only."; return; }
            try {
                int code;
                loopNames = Ports.LoopbackNames(Ports.Run(exe, "basic-loopback list", out code));
            } catch (Exception e) { loopErr = "midi.exe: " + e.Message; }
        }
        public bool LoopThere(string name)
        {
            foreach (string n in loopNames) if (Ports.Match(name, n)) return true;
            foreach (string n in devIns) if (Ports.Match(name, n)) return true;
            return false;
        }
        public bool SmkThere(int p, bool input)
        {
            foreach (string n in input ? devIns : devOuts) if (Ports.Match(Ports.SMK[p], n)) return true;
            return false;
        }
        public Route RouteOf(int p, bool fromSmk)
        {
            List<Route> rs = Rel != null ? Rel.Routes : shownRoutes;
            foreach (Route r in rs) if (r.Pair == p && r.FromSmk == fromSmk) return r;
            return null;
        }
        List<Route> shownRoutes = Ports.Routes();
        void CreateMissing()
        {
            ReadPorts();
            List<string> miss = new List<string>();
            foreach (string l in Ports.LOOPS) if (!LoopThere(l)) miss.Add(l);
            string exe = Ports.MidiExe();
            if (miss.Count == 0) {
                MessageBox.Show(this, "All 6 loopbacks are there: nothing to create.", APP);
                RefillPorts();
                return;
            }
            if (exe == null) {
                MessageBox.Show(this, "midi.exe (Windows MIDI Services) was not found, so nothing was created.", APP);
                return;
            }
            if (MessageBox.Show(this, "Create these Windows MIDI Services basic loopbacks (saved, kept after a restart)?\r\n\r\n  " +
                                      string.Join("\r\n  ", miss.ToArray()) + "\r\n\r\nNothing else is changed.",
                                APP, MessageBoxButtons.OKCancel, MessageBoxIcon.Question) != DialogResult.OK)
                return;
            List<string> res = new List<string>();
            foreach (string n in miss) {
                int code;
                string o;
                try { o = Ports.Run(exe, "basic-loopback create -n " + n + " -s", out code); } catch (Exception e) { o = e.Message; code = -1; }
                res.Add(n + ": " + (code == 0 ? "created" : "not created (" + o.Trim().Replace("\r", "").Replace("\n", " ") + ")"));
                Program.Log("ports: " + n + " " + code + " " + o.Trim());
            }
            ReadPorts();
            pmsg.Text = string.Join("\n", res.ToArray());
            RefillPorts();
        }
        void RefillPorts()
        {
            if (!portsRead) ReadPorts();
            for (int p = 0; p < 3; p++) pportRow[p].BackColor = p == PortSel ? Color.FromArgb(150, 20, 26) : KEY;
            bool was = loading;
            loading = true;
            relayOn.Checked = Rel != null ? Rel.On : RelaySaved(h);
            relayOn.Enabled = Rel != null;
            fm1On.Checked = Fm1 != null ? Fm1.On : Fm1Saved(h);
            fm1On.Enabled = Fm1 != null;
            ShowFm1();
            loading = was;
            int s = PortSel;
            pinfoHead.Text = Ports.SMK[s];
            Route a = RouteOf(s, true), b = RouteOf(s, false);
            pinfo.Text = "SMK USB port: " + (SmkThere(s, true) ? "present" : "(UNAVAILABLE) not connected") + "\n" +
                         Ports.SMK[s] + " → " + Ports.TO_DAW[s] + ": loopback " + (LoopThere(Ports.TO_DAW[s]) ? "there" : "MISSING") + "\n" +
                         Ports.FROM_DAW[s] + " → " + Ports.SMK[s] + ": loopback " + (LoopThere(Ports.FROM_DAW[s]) ? "there" : "MISSING") + "\n\n" +
                         "Relay: " + (a == null ? "-" : a.State + ", " + a.Count + " msgs") + " / " + (b == null ? "-" : b.State + ", " + b.Count + " msgs") +
                         (s == 2 ? "\n\nDAW MODE only: MCU or HUI (GLOBE + FADER BANK)." : "");
            if (pmsg.Text.Length == 0 || loopErr.Length > 0) pmsg.Text = loopErr;
            pgridP.Invalidate();
        }
    }

    // the 3 SMK ports as rows: [SMK port] → [loopback the DAW reads]   [loopback the DAW writes] → [SMK port]
    class PortGrid : Control
    {
        EditorForm f;
        public PortGrid(EditorForm f)
        {
            this.f = f;
            DoubleBuffered = true;
            BackColor = Color.FromArgb(18, 18, 21);
        }
        static void Tile(Graphics g, Rectangle r, string top, string name, string state, bool ok, Color c, bool sel)
        {
            using (SolidBrush b = new SolidBrush(ok ? Color.FromArgb(55, c) : Color.FromArgb(34, 34, 40))) g.FillRectangle(b, r);
            using (SolidBrush b = new SolidBrush(ok ? c : Color.FromArgb(70, 70, 80))) g.FillRectangle(b, r.X, r.Y, r.Width, 4);
            using (Pen p = new Pen(sel ? Color.FromArgb(255, 210, 0) : Color.FromArgb(60, 60, 68), sel ? 2 : 1))
                g.DrawRectangle(p, r.X, r.Y, r.Width - 1, r.Height - 1);
            using (Font t = new Font("Segoe UI", 7.5f, FontStyle.Bold), n = new Font("Segoe UI", 11f, FontStyle.Bold), s = new Font("Segoe UI", 8f)) {
                TextRenderer.DrawText(g, top, t, new Point(r.X + 6, r.Y + 8), Color.FromArgb(130, 130, 140));
                TextRenderer.DrawText(g, name, n, new Rectangle(r.X, r.Y + 26, r.Width, 24), ok ? Color.White : Color.FromArgb(150, 150, 160),
                                      TextFormatFlags.HorizontalCenter | TextFormatFlags.EndEllipsis);
                TextRenderer.DrawText(g, state, s, new Rectangle(r.X + 2, r.Y + 52, r.Width - 4, 30), ok ? Color.FromArgb(235, 235, 240) : Color.FromArgb(255, 150, 0),
                                      TextFormatFlags.HorizontalCenter | TextFormatFlags.WordBreak);
            }
        }
        static void Arrow(Graphics g, int x, int y, Color c, string n)
        {
            using (Pen p = new Pen(c, 2)) {
                p.EndCap = System.Drawing.Drawing2D.LineCap.ArrowAnchor;
                g.DrawLine(p, x, y, x + 52, y);
            }
            using (Font s = new Font("Segoe UI", 7f))
                TextRenderer.DrawText(g, n, s, new Rectangle(x - 6, y + 4, 64, 14), Color.FromArgb(130, 130, 140), TextFormatFlags.HorizontalCenter);
        }
        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
            Color[] pc = { Color.FromArgb(235, 50, 50), Color.FromArgb(40, 200, 80), Color.FromArgb(40, 150, 255) };
            for (int p = 0; p < 3; p++) {
                int y = p * 156;
                bool sel = p == f.PortSelPublic;
                using (Font t = new Font("Segoe UI", 8f, FontStyle.Bold))
                    TextRenderer.DrawText(g, Ports.SMK[p] + (p == 0 ? "  (knobs, faders, pads)" : p == 1 ? "  (keybed, wheels, pedal)" : "  (DAW MODE: MCU / HUI)"),
                                          t, new Point(0, y), Color.FromArgb(130, 130, 140));
                Route a = f.RouteOf(p, true), b = f.RouteOf(p, false);
                bool smkIn = f.SmkThere(p, true), smkOut = f.SmkThere(p, false);
                bool lo = f.LoopThere(Ports.TO_DAW[p]), li = f.LoopThere(Ports.FROM_DAW[p]);
                Tile(g, new Rectangle(0, y + 18, 120, 86), "SMK → PC", Ports.SMK[p], smkIn ? "USB port present" : "(UNAVAILABLE)", smkIn, pc[p], sel);
                Arrow(g, 126, y + 60, a != null && a.State == "relaying" ? pc[p] : Color.FromArgb(70, 70, 80), a != null ? a.Count + "" : "");
                Tile(g, new Rectangle(184, y + 18, 120, 86), "DAW READS", Ports.TO_DAW[p], lo ? "loopback there" : "missing", lo, pc[p], sel);
                Tile(g, new Rectangle(330, y + 18, 120, 86), "DAW WRITES", Ports.FROM_DAW[p], li ? "loopback there" : "missing", li, pc[p], sel);
                Arrow(g, 456, y + 60, b != null && b.State == "relaying" ? pc[p] : Color.FromArgb(70, 70, 80), b != null ? b.Count + "" : "");
                Tile(g, new Rectangle(514, y + 18, 86, 86), "PC → SMK", Ports.SMK[p].Replace("ARBI ", ""), smkOut ? "present" : "(UNAVAIL.)", smkOut, pc[p], sel);
                using (Font s = new Font("Segoe UI", 8f))
                    TextRenderer.DrawText(g, "relay: " + (a == null ? "off" : a.State) + "   ·   back: " + (b == null ? "off" : b.State), s,
                                          new Rectangle(0, y + 110, 600, 34), Color.FromArgb(150, 150, 160), TextFormatFlags.WordBreak | TextFormatFlags.EndEllipsis);
            }
        }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            int p = e.Y / 156;
            if (p >= 0 && p < 3) f.SelectPort(p);
        }
    }

    partial class EditorForm
    {
        public int PortSelPublic { get { return PortSel; } }
        public void SelectPort(int p) { PortSel = p; RefillPorts(); }
    }
}
