// ARBI Mouse Helper, stage 2p: the editor's PATCH PAGES tab (PatchPages.cs: the model, the link). Built with
// ArbiMouseHelper.cs (build-helper.bat).
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    // the pages on the left, the SMK's 8 knobs and 16 pads in the middle, what the selected one does on the right. Edits
    // are staged (ppWork) until "Save and send to SMK".
    partial class EditorForm
    {
        public const int TAB_PATCH = 5;
        static readonly Color[] PAD_RGB = {
            Color.FromArgb(255, 40, 40), Color.FromArgb(255, 120, 0), Color.FromArgb(255, 200, 0), Color.FromArgb(200, 255, 0),
            Color.FromArgb(60, 255, 40), Color.FromArgb(0, 255, 140), Color.FromArgb(0, 230, 230), Color.FromArgb(0, 150, 255),
            Color.FromArgb(40, 60, 255), Color.FromArgb(140, 40, 255), Color.FromArgb(220, 0, 255), Color.FromArgb(255, 0, 160),
            Color.FromArgb(255, 110, 110), Color.FromArgb(255, 190, 120), Color.FromArgb(150, 255, 190), Color.FromArgb(170, 190, 255) };
        Button tabPatch;
        Panel ppan, pinsp;
        PatchGrid pgrid;
        Button[] ppages = new Button[PP.PAGES];
        TextBox ppname;
        Label ppsmk, pptop, pphead, ppdoes;
        PatchBook ppWork;
        bool ppDirty;
        public int PPage, PSelKind = 0, PSelIdx = -1;              // PSelKind 0 a pad, 1 a knob
        TextBox ptitle, ptext, papp, psS;
        ComboBox pplug;                                            // (V2) PLUGIN ACTION: which (plugin / action)
        Label lplug, pplugst;
        ComboBox pact, pcol, pport, pkey, paxis, pkey2, pskey, psop, psbtn, psmode;
        NumericUpDown pch, pa, pb, pc, px, py, pd, psA, psB;
        CheckBox ptoggle, ppoint;
        CheckBox[] pmods = new CheckBox[4], pmods2 = new CheckBox[4], psmods = new CheckBox[4];
        Label ltitle, la, lb, lc, ld, plx, ply, lkey, lkey2, lsA, lsB, lpick, lsteps, lport, lch, laxis, lapp, ltext, lcol, lact;
        Button ppick, pbrowse, psadd, psdel, psup, psdn, pspick, psbrowse;
        ListBox psteps;
        int stepY;
        int pickWhat;                                              // 0 the pad's point (a drag's start), 1 a step's, 2 a drag's target
        bool picking;                                              // Pick pressed: the next Ctrl + click (away from here) is it
        ComboBox pwin, pswin;                                      // POSITION: WINDOW / SCREEN (the pad's, the step's)
        ComboBox pkaxis, pkbtn, pkwin;                             // a drag knob's axis, button, position mode
        Label lkaxis, lkbtn, lkwin;
        Button pkpick;
        Label lpwin, lswin;
        CheckBox penter, psenter;                                  // ENTER after a key string / a TYPE TEXT step
        ComboBox pdbtn, pview;
        Label lview, lsx, psxinfo;
        TextBox psx;                                               // SYSEX: the hex
        NumericUpDown px2, py2;
        Label plx2, ply2, ldbtn;
        Button ppick2;
        Dictionary<ComboBox, KeyCatch> catchers = new Dictionary<ComboBox, KeyCatch>();
        PPad clipPad;                                              // copied (CopyOf): pasted onto a pad / a knob
        PKnob clipKnob;

        void BuildPatch()
        {
            tabPatch = B(this, "PATCH PAGES", 646, 12, 120, 32, delegate { SetTab(TAB_PATCH); });
            status.Left = 776;
            status.Width = 220;
            ppan = new Panel();
            ppan.BackColor = BG;
            ppan.SetBounds(16, 56, 1208, 640);
            ppan.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Bottom | AnchorStyles.Right;
            Controls.Add(ppan);
            ppan.Visible = false;
            // (the Stream Deck way) the pages narrow on the left; the grid, the faders and under them the inspector in the
            // middle; the actions to drag (and what the SMK says) on the right
            L(ppan, "PAGES", 0, 0, PGW, DIM, 8.5f, true);
            for (int p = 0; p < PP.PAGES; p++) {
                int pp = p;
                ppages[p] = B(ppan, "", 0, 20 + 32 * p, PGW, 30, delegate { PShowPage(pp); });
                ppages[p].TextAlign = ContentAlignment.MiddleLeft;
            }
            L(ppan, "PAGE NAME (header)", 0, 548, PGW, DIM, 8.5f, false);
            ppname = TitleBox(ppan, 0, 568, PGW);
            ppname.TextChanged += delegate {
                if (loading) return;
                PW().PageName[PPage] = Titles.Clean(ppname.Text);
                pptop.Text = PTop();
                PDirty();
            };
            pptop = L(ppan, "", PMX, 0, 600, TXT, 9f, true);
            pgrid = new PatchGrid(this);
            pgrid.SetBounds(PMX, 22, 600, PatchGrid.CardStyle != 0 ? 270 : 350);
            ppan.Controls.Add(pgrid);
            ppsmk = L(ppan, "", 0, 0, 100, DIM, 8.5f, false);     // (what the SMK says: in the actions pane, BuildPatchActions)
            Label help = L(ppan, "On the SMK (MIDI CTRL): PATCH opens these pages; tapped there: the next page with something.\n" +
                                 "PATCH held: the page map on the pads; + a pad: that page; + < >: the page before / after.\n" +
                                 "< > on a page: before / after; KNOB / FADER BANK: back to the knobs / faders.\n" +
                                 "Keys and clicks go to the window in front (US keyboard layout); a point is on the main screen.\n" +
                                 "OPEN APP: this helper opens it.",
                           PMX, 470, 600, DIM, 8.5f, false);
            help.Height = 90;
            help.Visible = false;
            int by = PatchGrid.CardStyle != 0 ? 300 : 380;
            ppedal = B(ppan, "SUSTAIN PEDAL", PMX + 156, by, 216, 26, delegate { PSelect(0, PP.PED); });   // (v13)
            Button cmp = null;
            cmp = B(ppan, "COMPANION  ▾", PMX + 608, by, PMW - 608, 26, delegate { CompanionMenu(cmp); });   // (Companion.cs)
            ppedal.TextAlign = ContentAlignment.MiddleLeft;
            Button hb = B(ppan, "?  HOW IT WORKS", PMX, by, 150, 26, null);
            help.Top = by + 34;
            help.Height = 120;
            BuildPatchActions();
            hb.Click += delegate {
                help.Visible = !help.Visible;
                if (help.Visible) help.BringToFront();
                hb.Text = (help.Visible ? "×  " : "?  ") + "HOW IT WORKS";
            };

            pinsp = new Panel();                                   // (under the grid: two columns, PWrapInsp)
            pinsp.BackColor = PANEL;
            pinsp.SetBounds(PMX, by + 34, PMW, 640 - by - 34);     // (as wide as the grid and the faders above it)
            pinsp.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Bottom;
            pinsp.AutoScroll = true;
            pinsp.Resize += delegate { if (pinsp.Size != wrapSize) PWrapInsp(); };
            ppan.Controls.Add(pinsp);
            ThinScroll.Attach(pinsp);                              // (the Stream Deck's thin bar: ThinScroll.cs)
            BuildFaders(by);                                       // (faders: PatchFaderEditor.cs) the faders, the bend
            pphead = L(pinsp, "Select a pad or a knob", 14, 10, 390, TXT, 13f, true);
            ppdoes = L(pinsp, "", 14, 38, 390, DIM, 9f, false);
            ltitle = L(pinsp, "TITLE  (8: A-Z 0-9 space)", 14, 62, 160, DIM, 8.5f, false);
            ptitle = T(pinsp, 14, 82, 150);
            ptitle.MaxLength = 8;
            ptitle.CharacterCasing = CharacterCasing.Upper;
            ptitle.TextChanged += delegate {
                if (!loading) PSet(delegate(PPad d) { d.Title = PP.CleanTitle(ptitle.Text); }, delegate(PKnob k) { k.Title = PP.CleanTitle(ptitle.Text); });
            };
            lcol = L(pinsp, "COLOUR", 180, 62, 100, DIM, 8.5f, false);
            pcol = C(pinsp, 180, 82, 130);
            pcol.Items.Add("ITS OWN");
            for (int i = 1; i <= 16; i++) pcol.Items.Add("COLOUR " + i);
            pcol.Tag = PAD_RGB;
            pcol.SelectedIndexChanged += delegate {
                if (!loading) PSet(delegate(PPad d) { d.Col = pcol.SelectedIndex; }, delegate(PKnob k) { k.Col = pcol.SelectedIndex; });
            };
            lact = L(pinsp, "ACTION", 14, 114, 100, DIM, 8.5f, false);
            pact = C(pinsp, 14, 134, 200);
            pact.MaxDropDownItems = 12;
            pact.SelectedIndexChanged += delegate {
                if (loading || PSelIdx < 0) return;
                int t = pact.SelectedIndex;
                PSet(delegate(PPad d) { if (d.T != t) PDefaults(d, t); }, delegate(PKnob k) { if (k.T != t) KDefaults(k, t); });
                PRefillInsp();
            };
            lport = L(pinsp, "PORT", 0, 0, 120, DIM, 8.5f, false);
            pport = C(pinsp, 0, 0, 120);
            pport.Items.AddRange(PP.PORTS);
            pport.SelectedIndexChanged += delegate {
                if (!loading) PSet(delegate(PPad d) { d.Port = pport.SelectedIndex; }, delegate(PKnob k) { k.Port = pport.SelectedIndex; });
            };
            lch = L(pinsp, "CHANNEL", 0, 0, 80, DIM, 8.5f, false);
            pch = N(pinsp, 0, 0, 70);
            pch.Minimum = 1;
            pch.Maximum = 16;
            pch.ValueChanged += delegate {
                if (!loading) PSet(delegate(PPad d) { d.Ch = (int)pch.Value - 1; }, delegate(PKnob k) { k.Ch = (int)pch.Value - 1; });
            };
            la = L(pinsp, "", 0, 0, 100, DIM, 8.5f, false); pa = N(pinsp, 0, 0, 80);
            lb = L(pinsp, "", 0, 0, 130, DIM, 8.5f, false); pb = N(pinsp, 0, 0, 80);
            lc = L(pinsp, "", 0, 0, 100, DIM, 8.5f, false); pc = N(pinsp, 0, 0, 80);
            ld = L(pinsp, "", 0, 0, 100, DIM, 8.5f, false); pd = N(pinsp, 0, 0, 80);
            EventHandler abcd = delegate {
                if (loading) return;
                PSet(delegate(PPad d) { d.A = (int)pa.Value; d.B = (int)pb.Value; d.C = (int)pc.Value; },
                     delegate(PKnob k) {
                         if (k.T == PP.KT_CC) k.A = (int)pa.Value;
                         else if (k.T == PP.KT_MOUSE || PP.KDrag(k.T)) k.B = (int)pb.Value;
                         else if (k.T == PP.KT_CWMIDI) { k.A = (int)pa.Value; k.B = (int)pb.Value; k.C = (int)pc.Value; k.D = (int)pd.Value; }
                     });
            };
            pa.ValueChanged += abcd;
            pb.ValueChanged += abcd;
            pc.ValueChanged += abcd;
            pd.ValueChanged += abcd;
            ptoggle = Chk(pinsp, "TOGGLE  (a press: on, the next: off)");
            ptoggle.CheckedChanged += delegate { if (!loading) PSet(delegate(PPad d) { d.Toggle = ptoggle.Checked; }, null); };
            laxis = L(pinsp, "MOVES", 0, 0, 140, DIM, 8.5f, false);
            paxis = C(pinsp, 0, 0, 140);
            paxis.Items.AddRange(PP.AXES);
            paxis.SelectedIndexChanged += delegate { if (!loading) PSet(null, delegate(PKnob k) { k.A = paxis.SelectedIndex; }); };
            lkaxis = L(pinsp, "AXIS  (CW: right / up)", 0, 0, 140, DIM, 8.5f, false);
            pkaxis = C(pinsp, 0, 0, 110);
            pkaxis.Items.AddRange(PP.DAXES);
            pkaxis.SelectedIndexChanged += delegate { if (!loading) PSet(null, delegate(PKnob k) { k.A = Math.Max(0, pkaxis.SelectedIndex); }); };
            lkbtn = L(pinsp, "BUTTON", 0, 0, 100, DIM, 8.5f, false);
            pkbtn = C(pinsp, 0, 0, 110);
            pkbtn.Items.AddRange(PP.BUTTONS);
            pkbtn.SelectedIndexChanged += delegate { if (!loading) PSet(null, delegate(PKnob k) { k.D = 1 << Math.Max(0, pkbtn.SelectedIndex); }); };
            lkwin = L(pinsp, "POSITION OF ITS SPOT", 0, 0, 240, DIM, 8.5f, false);
            pkwin = C(pinsp, 0, 0, 240);
            pkwin.Items.AddRange(PP.POSMODES);
            pkwin.SelectedIndexChanged += delegate {
                if (loading) return;
                PSet(null, delegate(PKnob k) { k.WinMode = pkwin.SelectedIndex == 0; if (!k.WinMode) k.W = null; });
                PRefillInsp();
            };
            pkpick = B(pinsp, "Pick its spot: Ctrl+click", 0, 0, 200, 28, delegate { StartPick(3); });
            plx = L(pinsp, "X  (0..32767)", 0, 0, 100, DIM, 8.5f, false); px = N(pinsp, 0, 0, 90);
            ply = L(pinsp, "Y  (0..32767)", 0, 0, 100, DIM, 8.5f, false); py = N(pinsp, 0, 0, 90);
            px.Minimum = py.Minimum = 0;
            px.Maximum = py.Maximum = 32767;
            EventHandler xy = delegate { if (!loading) PSet(delegate(PPad d) { d.X = (int)px.Value; d.Y = (int)py.Value; d.W = null; }, null); };
            px.ValueChanged += xy;
            py.ValueChanged += xy;
            ppick = B(pinsp, "Pick: Ctrl+click it", 0, 0, 170, 28, delegate { StartPick(0); });
            lpwin = L(pinsp, "POSITION OF A CTRL+CLICK", 0, 0, 390, DIM, 8.5f, false);
            pwin = C(pinsp, 0, 0, 240);
            pwin.Items.AddRange(PP.POSMODES);
            pwin.SelectedIndexChanged += delegate {
                if (loading) return;
                PSet(delegate(PPad d) { d.WinMode = pwin.SelectedIndex == 0; if (!d.WinMode) { d.W = null; d.W2 = null; } }, null);
                PRefillInsp();
            };
            plx2 = L(pinsp, "TARGET X", 0, 0, 100, DIM, 8.5f, false); px2 = N(pinsp, 0, 0, 90);
            ply2 = L(pinsp, "TARGET Y", 0, 0, 100, DIM, 8.5f, false); py2 = N(pinsp, 0, 0, 90);
            px2.Minimum = py2.Minimum = 0;
            px2.Maximum = py2.Maximum = 32767;
            EventHandler xy2 = delegate { if (!loading) PSet(delegate(PPad d) { d.X2 = (int)px2.Value; d.Y2 = (int)py2.Value; d.W2 = null; }, null); };
            px2.ValueChanged += xy2;
            py2.ValueChanged += xy2;
            ppick2 = B(pinsp, "Pick target: Ctrl+click", 0, 0, 170, 28, delegate { StartPick(2); });
            ldbtn = L(pinsp, "BUTTON", 0, 0, 100, DIM, 8.5f, false);
            pdbtn = C(pinsp, 0, 0, 110);
            pdbtn.Items.AddRange(PP.BUTTONS);
            pdbtn.SelectedIndexChanged += delegate { if (!loading) PSet(delegate(PPad d) { d.A = 1 << Math.Max(0, pdbtn.SelectedIndex); }, null); };
            lview = L(pinsp, "BIG VIEW ON THE SMK WHILE TURNED", 0, 0, 300, DIM, 8.5f, false);
            pview = C(pinsp, 0, 0, 200);
            pview.Items.AddRange(PP.VIEWS);
            pview.SelectedIndexChanged += delegate { if (!loading) PSet(null, delegate(PKnob k) { k.View = Math.Max(0, pview.SelectedIndex); }); };
            lpick = L(pinsp, "", 0, 0, 380, SEL, 9f, true);
            ppoint = Chk(pinsp, "AT ITS POINT  (else where the pointer is)");
            ppoint.CheckedChanged += delegate { if (!loading) { PSet(delegate(PPad d) { d.AtPoint = ppoint.Checked; }, null); PRefillInsp(); } };
            lkey = L(pinsp, "SHORTCUT", 0, 0, 300, DIM, 8.5f, false);
            pkey = KeyCombo(pinsp, pmods);
            lkey2 = L(pinsp, "CCW SHORTCUT", 0, 0, 300, DIM, 8.5f, false);
            pkey2 = KeyCombo(pinsp, pmods2);
            EventHandler keys = delegate {
                if (loading) return;
                PSet(delegate(PPad d) { d.A = Mods(pmods); d.B = KeyOf(pkey); },
                     delegate(PKnob k) { k.A = Mods(pmods); k.B = KeyOf(pkey); k.C = Mods(pmods2); k.D = KeyOf(pkey2); });
            };
            pkey.SelectedIndexChanged += keys;
            pkey2.SelectedIndexChanged += keys;
            foreach (CheckBox cb in pmods) cb.CheckedChanged += keys;
            foreach (CheckBox cb in pmods2) cb.CheckedChanged += keys;
            Catch(pinsp, pkey, pmods, keys);
            Catch(pinsp, pkey2, pmods2, keys);
            ltext = L(pinsp, "TEXT  (typed with the US layout; Enter: a new line)", 0, 0, 390, DIM, 8.5f, false);
            ptext = T(pinsp, 0, 0, 388);
            ptext.Multiline = true;
            ptext.AcceptsReturn = true;
            ptext.ScrollBars = ScrollBars.None;                    // (no wide Windows bar: a key string is short, the caret scrolls it)
            ptext.TextChanged += delegate { if (!loading) PSet(delegate(PPad d) { d.Text = ptext.Text.Replace("\r\n", "\n"); }, null); };
            penter = Chk(pinsp, "PRESS ENTER AT THE END");
            penter.CheckedChanged += delegate { if (!loading) PSet(delegate(PPad d) { d.Enter = penter.Checked; }, null); };
            lapp = L(pinsp, "APP, FILE, FOLDER OR WEB ADDRESS", 0, 0, 390, DIM, 8.5f, false);
            papp = T(pinsp, 0, 0, 300);
            papp.TextChanged += delegate { if (!loading) PSet(delegate(PPad d) { d.App = papp.Text.Trim(); }, null); };
            pbrowse = B(pinsp, "Browse", 0, 0, 80, 26, delegate { Browse(papp); });
            lplug = L(pinsp, "PLUGIN ACTION  (plugin / action)", 0, 0, 390, DIM, 8.5f, false);
            pplug = C(pinsp, 0, 0, 388);
            pplug.SelectedIndexChanged += delegate {
                if (loading || pplug.SelectedIndex < 0) return;
                string[] id = ((string)pplug.SelectedItem).Split(new string[] { " / " }, StringSplitOptions.None);
                if (id.Length != 2) return;
                PSet(delegate(PPad d) { d.Plugin = id[0]; d.Action = id[1]; }, delegate(PKnob k) { k.Plugin = id[0]; k.Action = id[1]; });
                pplugst.Text = PlugState(id[0], id[1]);
            };
            pplugst = L(pinsp, "", 0, 0, 390, DIM, 8.5f, false);
            lsteps = L(pinsp, "STEPS  (in order; 64 x 16 for all the pages)", 0, 0, 390, DIM, 8.5f, false);
            psteps = new ListBox();
            psteps.BackColor = KEY;
            psteps.ForeColor = TXT;
            psteps.BorderStyle = BorderStyle.FixedSingle;
            psteps.Font = new Font("Segoe UI", 10.5f);
            psteps.ItemHeight = 22;
            psteps.IntegralHeight = false;
            pinsp.Controls.Add(psteps);
            ThinScroll.Attach(psteps);
            psteps.SelectedIndexChanged += delegate { if (!loading) PRefillStep(); };
            psadd = B(pinsp, "+ Step", 0, 0, 70, 26, delegate { StepEdit(0); });
            psdel = B(pinsp, "Remove", 0, 0, 70, 26, delegate { StepEdit(1); });
            psup = B(pinsp, "Up", 0, 0, 50, 26, delegate { StepEdit(2); });
            psdn = B(pinsp, "Down", 0, 0, 56, 26, delegate { StepEdit(3); });
            psop = C(pinsp, 0, 0, 170);
            psop.Items.AddRange(PP.STEP_NAMES);
            psop.MaxDropDownItems = 12;
            psop.SelectedIndexChanged += delegate {
                if (loading) return;
                StepSet(delegate(PStep s) {
                    int op = PP.STEP_OPS[Math.Max(0, psop.SelectedIndex)];
                    if (s.Op == op) return;
                    s.Op = op;
                    s.A = op == PP.SO_DELAY ? 100 : op == PP.SO_CLICK ? 1 : op == PP.SO_WHEEL ? 1 : op == PP.SO_CC ? 20 :
                          op == PP.SO_NOTE ? 60 : op == PP.SO_MOVE ? 16384 : 0;
                    s.B = op == PP.SO_CC ? 127 : op == PP.SO_NOTE ? 100 : op == PP.SO_MOVE ? 16384 : 0;
                    s.S = "";
                });
                PRefillStep();
            };
            lsA = L(pinsp, "", 0, 0, 120, DIM, 8.5f, false); psA = N(pinsp, 0, 0, 90);
            lsB = L(pinsp, "", 0, 0, 140, DIM, 8.5f, false); psB = N(pinsp, 0, 0, 90);
            EventHandler sab = delegate {
                if (!loading) StepSet(delegate(PStep s) { s.A = (int)psA.Value; s.B = (int)psB.Value; if (s.Op == PP.SO_MOVE) s.W = null; });
            };
            psA.ValueChanged += sab;
            psB.ValueChanged += sab;
            pskey = KeyCombo(pinsp, psmods);
            EventHandler skeys = delegate { if (!loading) StepSet(delegate(PStep s) { s.A = Mods(psmods); s.B = KeyOf(pskey); }); };
            pskey.SelectedIndexChanged += skeys;
            foreach (CheckBox cb in psmods) cb.CheckedChanged += skeys;
            Catch(pinsp, pskey, psmods, skeys);
            psbtn = C(pinsp, 0, 0, 110);
            psbtn.Items.AddRange(PP.BUTTONS);
            psmode = C(pinsp, 0, 0, 90);
            psmode.Items.AddRange(PP.CLICK_MODES);
            EventHandler sclick = delegate {
                if (!loading) StepSet(delegate(PStep s) { s.A = 1 << Math.Max(0, psbtn.SelectedIndex); s.B = Math.Max(0, psmode.SelectedIndex); });
            };
            psbtn.SelectedIndexChanged += sclick;
            psmode.SelectedIndexChanged += sclick;
            psS = T(pinsp, 0, 0, 300);
            psS.TextChanged += delegate {
                if (loading) return;
                StepSet(delegate(PStep s) { s.S = psS.Text; });
                PStep cs = SelStep();
                if (cs != null && cs.Op == PP.SO_SYSEX) lpick.Text = SxInfo(psS.Text);
            };
            lsx = L(pinsp, "SYSEX  (hex: F0 .. F7; F0 / F7 added when missing; at most " + PP.SX_MAX + " bytes)", 0, 0, 390, DIM, 8.5f, false);
            psx = T(pinsp, 0, 0, 388);
            psxinfo = L(pinsp, "", 0, 0, 388, SEL, 9f, false);
            psx.TextChanged += delegate {
                if (loading) return;
                PSet(delegate(PPad d) { d.Text = psx.Text.Trim(); }, null);
                psxinfo.Text = SxInfo(psx.Text);
            };
            psenter = Chk(pinsp, "PRESS ENTER AFTER IT");
            psenter.CheckedChanged += delegate { if (!loading) StepSet(delegate(PStep s) { if (s.Op == PP.SO_TYPE) s.B = psenter.Checked ? 1 : 0; }); };
            pspick = B(pinsp, "Pick: Ctrl+click it", 0, 0, 170, 26, delegate { StartPick(1); });
            lswin = L(pinsp, "POSITION OF A CTRL+CLICK", 0, 0, 240, DIM, 8.5f, false);
            pswin = C(pinsp, 0, 0, 240);
            pswin.Items.AddRange(PP.POSMODES);
            pswin.SelectedIndexChanged += delegate {
                if (loading) return;
                StepSet(delegate(PStep st) { st.WinMode = pswin.SelectedIndex == 0; if (!st.WinMode) st.W = null; });
                PRefillStep();
            };
            psbrowse = B(pinsp, "Browse", 0, 0, 80, 26, delegate { Browse(psS); });
            h.PatchChanged = delegate {
                try {
                    if (IsHandleCreated) BeginInvoke((MethodInvoker)delegate { if (Tab == TAB_PATCH) PSmkText(); });
                } catch (Exception) {
                }
            };
            h.KnobSaved = delegate(int pg, int kn, PKnob kc) {    // SEQ REC + a drag knob on the SMK: the staged copy too
                try {
                    if (!IsHandleCreated) return;
                    BeginInvoke((MethodInvoker)delegate {
                        if (ppWork != null) {
                            PKnob w = ppWork.Knob[pg, kn];
                            w.X = kc.X; w.Y = kc.Y; w.W = PSpot.Copy(kc.W);
                        }
                        if (Tab == TAB_PATCH) RefillPatch();
                        status.Text = "PATCH " + (pg + 1) + " K" + (kn + 1) + ": its spot saved from the SMK";
                    });
                } catch (Exception) {
                }
            };
            FormClosed += delegate { h.PatchChanged = null; h.KnobSaved = null; picking = false; };
        }
        static CheckBox Chk(Control parent, string s)
        {
            CheckBox c = new CheckBox();
            c.Text = s;
            c.ForeColor = TXT;
            c.Font = new Font("Segoe UI", 9f);
            c.SetBounds(0, 0, 330, 24);
            parent.Controls.Add(c);
            return c;
        }
        ComboBox KeyCombo(Control parent, CheckBox[] mods)
        {
            string[] mn = { "CTRL", "SHIFT", "ALT", "WIN" };
            for (int i = 0; i < 4; i++) mods[i] = Chk(parent, mn[i]);
            ComboBox c = C(parent, 0, 0, 110);
            c.Items.Add("(no key)");
            foreach (KeyValuePair<string, int> k in PP.KEYS) c.Items.Add(k.Key);
            c.MaxDropDownItems = 20;
            return c;
        }
        static int Mods(CheckBox[] m) { int v = 0; for (int i = 0; i < 4; i++) if (m[i].Checked) v |= 1 << i; return v; }
        static int KeyOf(ComboBox c) { return c.SelectedIndex <= 0 ? 0 : PP.KEYS[c.SelectedIndex - 1].Value; }
        void ShowKey(CheckBox[] m, ComboBox c, int mods, int key)
        {
            for (int i = 0; i < 4; i++) m[i].Checked = (((mods | mods >> 4) >> i) & 1) != 0;
            c.SelectedIndex = PP.KeyIndex(key) + 1;
            KeyCatch k;
            if (catchers.TryGetValue(c, out k)) k.Show(mods, key);
        }
        // the CTRL SHIFT ALT WIN boxes and the key; under them the box that takes the shortcut from the keyboard (28 px)
        void PlaceKey(CheckBox[] m, ComboBox c, int x, int y)
        {
            for (int i = 0; i < 4; i++) {
                m[i].SetBounds(x + 64 * i, y, 62, 24);
                m[i].Visible = true;
            }
            c.SetBounds(x + 262, y, 120, 24);
            c.Visible = true;
            KeyCatch k;
            if (catchers.TryGetValue(c, out k)) {
                k.SetBounds(x, y + 28, 382, 24);
                k.Visible = true;
            }
        }
        // a KeyCatch for a shortcut's controls: a combination pressed there is shown in them, then apply (once)
        void Catch(Control parent, ComboBox c, CheckBox[] m, EventHandler apply)
        {
            KeyCatch k = new KeyCatch();
            k.BackColor = KEY;
            k.ForeColor = TXT;
            k.Font = new Font("Segoe UI", 9f);
            k.Visible = false;
            k.Got = delegate(int mods, int key) {
                bool was = loading;
                loading = true;
                for (int i = 0; i < 4; i++) m[i].Checked = ((mods >> i) & 1) != 0;
                c.SelectedIndex = PP.KeyIndex(key) + 1;
                loading = was;
                apply(c, EventArgs.Empty);
            };
            parent.Controls.Add(k);
            catchers[c] = k;
        }
        void Browse(TextBox t)
        {
            using (OpenFileDialog d = new OpenFileDialog()) {
                d.Filter = "Programs and shortcuts|*.exe;*.lnk;*.bat;*.cmd|All files|*.*";
                if (d.ShowDialog(this) == DialogResult.OK) t.Text = d.FileName;
            }
        }

        // ---- the staged copy ----
        PatchBook PW()
        {
            if (ppWork == null) ppWork = h.PB.Clone();
            return ppWork;
        }
        public bool PatchDirty { get { return ppDirty; } }
        void PDirty()
        {
            ppDirty = true;
            pgrid.Invalidate();
            PPagesText();
            PSmkText();
            dirty.Text = "● Unsent changes";
            if (auto.Checked) SaveSend();
        }
        void PSet(Action<PPad> pad, Action<PKnob> knob)
        {
            if (PSelIdx < 0 || PSelKind >= 2) return;              // (faders: FSet)
            if (PSelKind == 0) { if (pad != null) pad(PW().Pad[PPage, PSelIdx]); }
            else if (knob != null) knob(PW().Knob[PPage, PSelIdx]);
            ppdoes.Text = PDoes();
            PDirty();
        }
        // (V2) a PLUGIN ACTION's state: chosen, in this Deck, on the SMK
        string PlugState(string plugin, string action)
        {
            if (plugin.Length == 0) return "Choose the action this " + (PSelKind == 0 ? "pad" : "knob") + " triggers.";
            V2Action a = h.V2Actions.Find(x => x.Plugin == plugin && x.Action == action && x.Run != null);
            if (a == null) return "This Deck has no such plugin action: the SMK says PLUGIN NOT THERE.";
            if (!h.Online) return "SMK not connected: kept here, sent when it connects.";
            if (!h.V2On) return "The SMK's firmware has no V2: kept here, sent once it has.";
            return a.Handle >= 0 ? "Ready on the SMK (handle " + a.Handle + ")." : "The SMK has not registered it yet.";
        }
        static void PDefaults(PPad d, int t)
        {
            d.T = t;
            d.A = t == PP.PK_CC ? 20 : t == PP.PK_NOTE ? 60 : 0;
            d.B = t == PP.PK_CC ? 127 : 0;
            d.C = 0;
            d.Toggle = false;
            if (t == PP.PK_MOVE || t == PP.PK_CLICK || t == PP.PK_RIGHT || t == PP.PK_MIDDLE || t == PP.PK_DRAG) {
                if (d.X == 0) d.X = 16384;
                if (d.Y == 0) d.Y = 16384;
            }
            if (t == PP.PK_SYSEX && d.Text.Length == 0) d.Text = "F0 7E 7F 06 01 F7";   // (an Identity Request: a start)
            if (t == PP.PK_DRAG) {                                 // (LEFT; the target a little right of the start)
                d.A = 1;
                if (d.X2 == 0 && d.Y2 == 0) { d.X2 = Math.Min(32767, d.X + 4096); d.Y2 = d.Y; }
            }
            if (t == PP.PK_MULTI && d.Steps.Count == 0) {
                PStep s = new PStep();
                s.Op = PP.SO_KEY;
                s.A = 1;
                s.B = 0x06;                                        // (CTRL+C: a start)
                d.Steps.Add(s);
            }
        }
        static void KDefaults(PKnob k, int t)
        {
            k.T = t;
            k.A = t == PP.KT_CC || t == PP.KT_CWMIDI ? 20 : 0;
            k.B = t == PP.KT_MOUSE ? 4 : t == PP.KT_CWMIDI ? 1 : 0;
            k.C = t == PP.KT_CWMIDI ? 20 : 0;
            k.D = t == PP.KT_CWMIDI ? 127 : 0;
            if (t == PP.KT_CWKEY) { k.B = 0x4F; k.D = 0x50; }   // (RIGHT / LEFT)
            if (PP.KDrag(t)) { k.A = 0; k.B = 4; k.C = 0; k.D = 1; }   // (L R, speed 4, LEFT)
        }
        string PDoes()
        {
            if (PSelIdx < 0) return "";
            if (PSelKind >= 2) return FDoes();                     // (faders)
            string s = PSelKind == 0 ? PW().Pad[PPage, PSelIdx].Describe() : PW().Knob[PPage, PSelIdx].Describe();
            string ac = PSelKind == 0 ? PW().Pad[PPage, PSelIdx].Action : PW().Knob[PPage, PSelIdx].Action;
            string pn = ProfileActionName(ac);                     // (Profiles.cs: "p:<id>" as the profile's name)
            if (pn != null) return pn;
            return s.Length > 0 ? s : "Nothing set";
        }
        string PTop()
        {
            string n = PW().PageName[PPage];
            return "PATCH " + (PPage + 1) + (n.Length > 0 ? "  ·  " + n : "") + "        click a knob or a pad";
        }
        public void PShowPage(int p)
        {
            PPage = p & 15;
            PSelIdx = -1;
            RefillPatch();
        }
        public void PSelect(int kind, int i)
        {
            PSelKind = kind;
            PSelIdx = i;
            RefillPatch();
        }
        void PPagesText()
        {
            for (int p = 0; p < PP.PAGES; p++) {
                string n = PW().PageName[p];
                ppages[p].Text = "  " + (p + 1) + "     " + (n.Length > 0 ? n : PW().PageUsed(p) ? "(set)" : "");
                ppages[p].BackColor = p == PPage ? Color.FromArgb(150, 20, 26) : KEY;
                ppages[p].ForeColor = PW().PageUsed(p) || p == PPage ? TXT : DIM;
            }
        }
        Button ppedal;                                             // (v13) the page's sustain pedal slot
        int ppdoesH;
        void PPedText()
        {
            if (ppedal == null) return;
            PPad d = PW().Pad[PPage, PP.PED];
            ppedal.Text = "SUSTAIN PEDAL:  " + (d.Used ? PP.PK_NAMES[Math.Min(d.T, PP.PK_NAMES.Length - 1)] : "CC 64 (not set)");
            ppedal.BackColor = PSelKind == 0 && PSelIdx == PP.PED ? Color.FromArgb(150, 20, 26) : KEY;
            ppedal.ForeColor = d.Used ? TXT : DIM;
            FBendText();                                           // (faders) the bend slot, the fader tiles
        }
        void PSmkText()
        {
            string s;
            if (!h.Online) s = "SMK not connected: changes are kept here and sent when it connects.";
            else if (!h.PPSeen) s = "The SMK did not answer: flash the stage 2p firmware for the PATCH pages.";
            else s = "SMK: " + (h.PPOnPatch ? "showing PATCH " + (h.PPPage + 1) : "PATCH " + (h.PPPage + 1) + " (not shown now)") +
                     "\nSlot titles " + (h.PPTitlesOk ? "kept" : "lost: sent again with the next save");
            PatchBook.Compiled c = PW().Compile(true, h.V2Comp || !h.Online);   // (COMPANION pads: no plugin slots)
            s += "\nSequences used (key strings, multi-actions): " + c.SeqsUsed + " of 64";
            if (c.Error != null) s += "\n" + c.Error;
            else if (h.LastRun.Length > 0) s += "\nLast app opened from the SMK: " + h.LastRun;
            ppsmk.Text = s;
            ppsmk.ForeColor = c.Error != null ? SEL : DIM;
        }
        void RefillPatch()
        {
            bool was = loading;
            loading = true;
            PPagesText();
            ppname.Text = PW().PageName[PPage];
            pptop.Text = PTop();
            PPedText();
            PSmkText();
            PRefillInsp();
            pgrid.Invalidate();
            loading = was;
        }
        void PRefillInsp()
        {
            pinsp.AutoScrollPosition = Point.Empty;
            PRefillInsp0();
            PWrapInsp();
        }
        void PRefillInsp0()
        {
            bool was = loading;
            loading = true;
            bool pad = PSelKind == 0;
            foreach (Control c in pinsp.Controls) c.Visible = false;
            pphead.Visible = ppdoes.Visible = true;
            if (PSelKind >= 2 && PSelIdx >= 0) {                   // (faders) a fader, the bend: their own panel
                FRefill();
                loading = was;
                return;
            }
            if (PSelIdx < 0) {
                pphead.Text = "Select a pad or a knob";
                ppdoes.Text = "Click one in the middle, or use it on the SMK (a PATCH page shown).";
                loading = was;
                return;
            }
            PPad d = pad ? PW().Pad[PPage, PSelIdx] : null;
            PKnob k = pad ? null : PW().Knob[PPage, PSelIdx];
            bool ped = pad && PSelIdx == PP.PED;                   // (v13) the page's sustain pedal
            pphead.Text = "PATCH " + (PPage + 1) + "  ·  " + (ped ? "SUSTAIN PEDAL" : pad ? "PAD " + (PSelIdx + 1) : "KNOB " + (PSelIdx + 1));
            ppdoes.Text = PDoes() + (ped ? (h.Online && h.PPSeen && !h.PPedSeen ? "\nThis SMK firmware has no PATCH pedal: flash v13."
                                                                                 : "\nOn this page the jack's pedal does it (none set: CC 64 as anywhere).") : "");
            if (ppdoesH == 0) ppdoesH = ppdoes.Height;
            ppdoes.Height = ped ? 60 : ppdoesH;                    // (the pedal: two lines; no title row under it)
            foreach (Control c in new Control[] { ltitle, ptitle, lcol, pcol, lact, pact }) c.Visible = !ped || (c != ltitle && c != ptitle && c != lcol && c != pcol);
            ptitle.Text = pad ? d.Title : k.Title;
            pcol.SelectedIndex = Math.Min(16, pad ? d.Col : k.Col);
            pact.Items.Clear();
            pact.Items.AddRange(pad ? PP.PK_NAMES : PP.KT_NAMES);
            pact.Tag = pad ? DeckIcons.PAD_IDS : DeckIcons.KNOB_IDS;      // (DarkItem: a line icon before each)
            int t = pad ? d.T : k.T;
            pact.SelectedIndex = Math.Min(t, pact.Items.Count - 1);
            int y = 172;
            bool midi = pad ? (t == PP.PK_CC || t == PP.PK_NOTE) : (t == PP.KT_CC || t == PP.KT_CWMIDI);
            if (midi) {
                Place(lport, pport, 14, y);
                Place(lch, pch, 150, y);
                pport.SelectedIndex = Math.Min(2, pad ? d.Port : k.Port);
                pch.Value = (pad ? d.Ch : k.Ch) + 1;
                y += 52;
            }
            if (pad && midi) {
                bool cc = t == PP.PK_CC;
                la.Text = cc ? "CC" : "NOTE";
                lb.Text = cc ? "PRESSED" : "VELOCITY  (0: as hit)";
                lc.Text = "LET GO";
                Num(pa, 0, 127, d.A);
                Num(pb, 0, 127, d.B);
                Num(pc, 0, 127, d.C);
                Place(la, pa, 14, y);
                Place(lb, pb, 120, y);
                if (cc) Place(lc, pc, 260, y);
                y += 52;
                ptoggle.SetBounds(14, y, 330, 24);
                ptoggle.Visible = true;
                ptoggle.Checked = d.Toggle;
                y += 30;
            } else if (!pad && t == PP.KT_CC) {
                la.Text = "CC";
                Num(pa, 0, 127, k.A);
                Place(la, pa, 14, y);
                y += 52;
            } else if (!pad && t == PP.KT_CWMIDI) {
                la.Text = "CW CC"; lb.Text = "CW VALUE"; lc.Text = "CCW CC"; ld.Text = "CCW VALUE";
                Num(pa, 0, 127, k.A); Num(pb, 0, 127, k.B); Num(pc, 0, 127, k.C); Num(pd, 0, 127, k.D);
                Place(la, pa, 14, y); Place(lb, pb, 120, y);
                y += 52;
                Place(lc, pc, 14, y); Place(ld, pd, 120, y);
                y += 52;
            } else if (!pad && t == PP.KT_MOUSE) {
                Place(laxis, paxis, 14, y);
                paxis.SelectedIndex = k.A % 4;
                lb.Text = "SPEED  (1..16)";
                Num(pb, 1, 16, Math.Max(1, k.B));
                Place(lb, pb, 180, y);
                y += 52;
            } else if (!pad && PP.KDrag(t)) {                     // axis, speed, button; CLICK DRAGs: the spot
                Place(lkaxis, pkaxis, 14, y);
                pkaxis.SelectedIndex = k.A & 1;
                lb.Text = "SPEED  (1..16)";
                Num(pb, 1, 16, Math.Max(1, k.B));
                Place(lb, pb, 160, y);
                Place(lkbtn, pkbtn, 270, y);
                pkbtn.SelectedIndex = (k.D & 2) != 0 ? 1 : (k.D & 4) != 0 ? 2 : 0;
                y += 52;
                if (t != PP.KT_MDRAG) {
                    Place(lkwin, pkwin, 14, y);
                    pkwin.SelectedIndex = k.WinMode ? 0 : 1;
                    y += 52;
                    pkpick.SetBounds(14, y, 200, 28);
                    pkpick.Visible = true;
                    y += 34;
                    lpick.SetBounds(14, y, 390, 36);
                    lpick.Visible = true;
                    if (!picking)
                        lpick.Text = (k.HasSpot ? "SPOT " + PointText(k.W, k.X, k.Y) : "NO SPOT YET") +
                                     "\nor on the SMK: SEQ REC held + turn this knob";
                    y += 40;
                }
            } else if (!pad && t == PP.KT_CWKEY) {
                lkey.Text = "CW SHORTCUT  (a detent: tapped)";
                lkey.SetBounds(14, y, 300, 20);
                lkey.Visible = true;
                PlaceKey(pmods, pkey, 14, y + 20);
                ShowKey(pmods, pkey, k.A, k.B);
                y += 84;
                lkey2.SetBounds(14, y, 300, 20);
                lkey2.Visible = true;
                PlaceKey(pmods2, pkey2, 14, y + 20);
                ShowKey(pmods2, pkey2, k.C, k.D);
                y += 84;
            }
            if (!pad && t != PP.KT_NONE) {                         // (every knob kind: encoder or arrows on the SMK)
                Place(lview, pview, 14, y);
                pview.SelectedIndex = Math.Min(2, Math.Max(0, k.View));
                y += 52;
            }
            if (pad && (t == PP.PK_MOVE || t == PP.PK_CLICK || t == PP.PK_RIGHT || t == PP.PK_MIDDLE)) {
                if (t != PP.PK_MOVE) {
                    ppoint.SetBounds(14, y, 330, 24);
                    ppoint.Visible = true;
                    ppoint.Checked = d.AtPoint;
                    y += 30;
                }
                if (t == PP.PK_MOVE || d.AtPoint) {
                    Place(lpwin, pwin, 14, y);
                    pwin.SelectedIndex = d.WinMode ? 0 : 1;
                    y += 52;
                    plx.Text = "X  (0..32767)";                   // (CLICK + DRAG names them START)
                    ply.Text = "Y  (0..32767)";
                    ppick.Text = "Pick: Ctrl+click it";
                    Place(plx, px, 14, y);
                    Place(ply, py, 120, y);
                    px.Value = Math.Min(32767, Math.Max(0, d.X));
                    py.Value = Math.Min(32767, Math.Max(0, d.Y));
                    ppick.SetBounds(226, y + 18, 170, 28);
                    ppick.Visible = true;
                    y += 52;
                    lpick.SetBounds(14, y, 380, 20);
                    lpick.Visible = true;
                    if (!picking) lpick.Text = PointText(d.W, d.X, d.Y);
                    y += 24;
                }
            }
            if (pad && t == PP.PK_KEY) {
                lkey.Text = "SHORTCUT  (held while the pad is)";
                lkey.SetBounds(14, y, 300, 20);
                lkey.Visible = true;
                PlaceKey(pmods, pkey, 14, y + 20);
                ShowKey(pmods, pkey, d.A, d.B);
                y += 86;
            }
            if (pad && t == PP.PK_TEXT) {
                ltext.SetBounds(14, y, 390, 20);
                ltext.Visible = true;
                ptext.SetBounds(14, y + 20, 388, 110);
                ptext.Visible = true;
                ptext.Text = d.Text.Replace("\n", "\r\n");
                y += 136;
                penter.SetBounds(14, y, 330, 24);
                penter.Visible = true;
                penter.Checked = d.Enter;
                y += 30;
            }
            if (pad && t == PP.PK_DRAG) {                         // the button, the start (X Y), the target (X2 Y2)
                Place(ldbtn, pdbtn, 14, y);
                pdbtn.SelectedIndex = (d.A & 2) != 0 ? 1 : (d.A & 4) != 0 ? 2 : 0;
                y += 52;
                Place(lpwin, pwin, 14, y);
                pwin.SelectedIndex = d.WinMode ? 0 : 1;
                y += 52;
                plx.Text = "START X";
                ply.Text = "START Y";
                Place(plx, px, 14, y);
                Place(ply, py, 120, y);
                px.Value = Math.Min(32767, Math.Max(0, d.X));
                py.Value = Math.Min(32767, Math.Max(0, d.Y));
                ppick.Text = "Pick start: Ctrl+click";
                ppick.SetBounds(226, y + 18, 170, 28);
                ppick.Visible = true;
                y += 52;
                Place(plx2, px2, 14, y);
                Place(ply2, py2, 120, y);
                px2.Value = Math.Min(32767, Math.Max(0, d.X2));
                py2.Value = Math.Min(32767, Math.Max(0, d.Y2));
                ppick2.SetBounds(226, y + 18, 170, 28);
                ppick2.Visible = true;
                y += 52;
                lpick.SetBounds(14, y, 380, 36);
                lpick.Visible = true;
                if (!picking) lpick.Text = "START " + PointText(d.W, d.X, d.Y) + "\nTARGET " + PointText(d.W2, d.X2, d.Y2);
                y += 40;
            }
            if (pad && t == PP.PK_SYSEX) {                        // the port, the hex, what it makes of it
                Place(lport, pport, 14, y);
                pport.SelectedIndex = Math.Min(2, d.Port);
                y += 52;
                lsx.SetBounds(14, y, 390, 20);
                lsx.Visible = true;
                psx.SetBounds(14, y + 20, 388, 24);
                psx.Visible = true;
                psx.Text = d.Text;
                psxinfo.SetBounds(14, y + 50, 388, 20);
                psxinfo.Visible = true;
                psxinfo.Text = SxInfo(d.Text);
                y += 76;
            }
            if (pad ? t == PP.PK_ACTION : t == PP.KT_ACTION) {   // (V2) the Deck's plugin actions; the one set
                string pl = pad ? d.Plugin : k.Plugin, ac = pad ? d.Action : k.Action;
                lplug.SetBounds(14, y, 390, 20);
                lplug.Visible = true;
                pplug.SetBounds(14, y + 20, 388, 24);
                pplug.Visible = true;
                pplug.Items.Clear();
                foreach (V2Action a in h.V2Actions)
                    if (a.Run != null) pplug.Items.Add(a.Plugin + " / " + a.Action);
                pplugst.Tag = ProfileActionName(ac);
                string cur = pl + " / " + ac;
                if (pl.Length > 0 && !pplug.Items.Contains(cur)) pplug.Items.Add(cur);
                pplug.SelectedIndex = pl.Length > 0 ? pplug.Items.IndexOf(cur) : -1;
                pplugst.SetBounds(14, y + 50, 390, 36);
                pplugst.Visible = true;
                pplugst.Text = (pplugst.Tag != null ? pplugst.Tag + ".  " : "") + PlugState(pl, ac);
                y += 90;
            }
            if (pad && t == PP.PK_APP) {
                lapp.SetBounds(14, y, 390, 20);
                lapp.Visible = true;
                papp.SetBounds(14, y + 20, 300, 24);
                papp.Visible = true;
                papp.Text = d.App;
                pbrowse.SetBounds(320, y + 19, 80, 26);
                pbrowse.Visible = true;
                y += 52;
            }
            if (pad && t == PP.PK_MULTI) {
                Place(lport, pport, 14, y);                       // (its MIDI steps' port: CC, NOTE, SYSEX)
                pport.SelectedIndex = Math.Min(2, d.Port);
                y += 52;
                lsteps.SetBounds(14, y, 390, 20);
                lsteps.Visible = true;
                psteps.SetBounds(14, y + 20, 388, 136);              // (6 steps seen: beside them the step, PWrapInsp)
                psteps.Visible = true;
                int si = psteps.SelectedIndex;
                psteps.Items.Clear();
                for (int i = 0; i < d.Steps.Count; i++) psteps.Items.Add((i + 1) + ".  " + d.Steps[i].Describe());
                psteps.SelectedIndex = d.Steps.Count == 0 ? -1 : Math.Min(Math.Max(si, 0), d.Steps.Count - 1);
                y += 162;
                psadd.SetBounds(14, y, 70, 26);
                psdel.SetBounds(88, y, 70, 26);
                psup.SetBounds(162, y, 50, 26);
                psdn.SetBounds(216, y, 56, 26);
                psadd.Visible = psdel.Visible = psup.Visible = psdn.Visible = true;
                stepY = y + 36;
                loading = was;
                PRefillStep();
                return;
            }
            loading = was;
        }
        static void Place(Control l, Control c, int x, int y)
        {
            l.SetBounds(x, y, Math.Max(c.Width + 20, 100), 20);
            l.Visible = true;
            c.Location = new Point(x, y + 20);
            c.Visible = true;
        }
        static void Num(NumericUpDown n, int lo, int hi, int v)
        {
            n.Minimum = Math.Min(n.Minimum, lo);
            n.Maximum = Math.Max(n.Maximum, hi);
            n.Value = Math.Max(lo, Math.Min(hi, v));
            n.Minimum = lo;
            n.Maximum = hi;
        }
        PStep SelStep()
        {
            if (PSelIdx < 0 || PSelKind != 0) return null;
            PPad d = PW().Pad[PPage, PSelIdx];
            int i = psteps.SelectedIndex;
            return d.T == PP.PK_MULTI && i >= 0 && i < d.Steps.Count ? d.Steps[i] : null;
        }
        void StepSet(Action<PStep> f)
        {
            PStep s = SelStep();
            if (s == null) return;
            f(s);
            int i = psteps.SelectedIndex;
            bool was = loading;
            loading = true;
            psteps.Items[i] = (i + 1) + ".  " + s.Describe();
            loading = was;
            ppdoes.Text = PDoes();
            PDirty();
        }
        void StepEdit(int what)
        {
            if (PSelIdx < 0 || PSelKind != 0) return;
            List<PStep> l = PW().Pad[PPage, PSelIdx].Steps;
            int i = psteps.SelectedIndex;
            if (what == 0) {
                PStep s = new PStep();
                s.Op = PP.SO_DELAY;
                s.A = 100;
                l.Insert(i + 1, s);
                i++;
            } else if (what == 1 && i >= 0) {
                l.RemoveAt(i);
                i = Math.Min(i, l.Count - 1);
            } else if (what == 2 && i > 0) {
                PStep s = l[i]; l[i] = l[i - 1]; l[i - 1] = s; i--;
            } else if (what == 3 && i >= 0 && i < l.Count - 1) {
                PStep s = l[i]; l[i] = l[i + 1]; l[i + 1] = s; i++;
            } else
                return;
            loading = true;
            psteps.Items.Clear();
            for (int k = 0; k < l.Count; k++) psteps.Items.Add((k + 1) + ".  " + l[k].Describe());
            psteps.SelectedIndex = i;
            loading = false;
            ppdoes.Text = PDoes();
            PDirty();
            PRefillStep();
        }
        void PRefillStep0()
        {
            bool was = loading;
            loading = true;
            foreach (Control c in new Control[] { psop, lsA, psA, lsB, psB, pskey, catchers[pskey], psbtn, psmode, psS, pspick,
                                                  psbrowse, lpick, psenter, pswin, lswin })
                c.Visible = false;
            foreach (CheckBox cb in psmods) cb.Visible = false;
            PStep s = SelStep();
            if (s == null) { loading = was; return; }
            int y = stepY;
            psop.SetBounds(14, y, 170, 24);
            psop.Visible = true;
            psop.SelectedIndex = Math.Max(0, Array.IndexOf(PP.STEP_OPS, s.Op));
            y += 32;
            switch (s.Op) {
            case PP.SO_KEY:
            case PP.SO_DOWN:
                PlaceKey(psmods, pskey, 14, y);
                ShowKey(psmods, pskey, s.A, s.B);
                break;
            case PP.SO_TYPE:
                psS.SetBounds(14, y, 388, 24);
                psS.Visible = true;
                psS.Text = s.S;
                psenter.SetBounds(14, y + 30, 330, 24);
                psenter.Visible = true;
                psenter.Checked = s.B == 1;
                break;
            case PP.SO_SYSEX:                                      // (the pad's port)
                psS.SetBounds(14, y, 388, 24);
                psS.Visible = true;
                psS.Text = s.S;
                lpick.SetBounds(14, y + 30, 380, 20);
                lpick.Visible = true;
                lpick.Text = SxInfo(s.S);
                break;
            case PP.SO_APP:
                psS.SetBounds(14, y, 300, 24);
                psS.Visible = true;
                psS.Text = s.S;
                psbrowse.SetBounds(320, y - 1, 80, 26);
                psbrowse.Visible = true;
                break;
            case PP.SO_DELAY:
                lsA.Text = "MILLISECONDS";
                Num(psA, 0, 600000, s.A);
                Place(lsA, psA, 14, y);
                break;
            case PP.SO_CC:
            case PP.SO_NOTE:
                lsA.Text = s.Op == PP.SO_CC ? "CC" : "NOTE";
                lsB.Text = s.Op == PP.SO_CC ? "VALUE" : "VELOCITY  (0: off)";
                Num(psA, 0, 127, s.A);
                Num(psB, 0, 127, s.B);
                Place(lsA, psA, 14, y);
                Place(lsB, psB, 120, y);
                break;
            case PP.SO_CLICK:
                psbtn.SetBounds(14, y, 110, 24);
                psbtn.Visible = true;
                psbtn.SelectedIndex = (s.A & 2) != 0 ? 1 : (s.A & 4) != 0 ? 2 : 0;
                psmode.SetBounds(130, y, 90, 24);
                psmode.Visible = true;
                psmode.SelectedIndex = s.B % 3;
                break;
            case PP.SO_MOVE:
                Place(lswin, pswin, 14, y);
                pswin.SelectedIndex = s.WinMode ? 0 : 1;
                y += 52;
                lsA.Text = "X  (0..32767)";
                lsB.Text = "Y  (0..32767)";
                Num(psA, 0, 32767, s.A);
                Num(psB, 0, 32767, s.B);
                Place(lsA, psA, 14, y);
                Place(lsB, psB, 120, y);
                pspick.SetBounds(226, y + 18, 170, 26);
                pspick.Visible = true;
                lpick.SetBounds(14, y + 50, 380, 20);
                lpick.Visible = true;
                if (!picking) lpick.Text = PointText(s.W, s.A, s.B);
                break;
            case PP.SO_WHEEL:
                lsA.Text = "UP + / DOWN -";
                lsB.Text = "RIGHT + / LEFT -";
                Num(psA, -127, 127, s.A);
                Num(psB, -127, 127, s.B);
                Place(lsA, psA, 14, y);
                Place(lsB, psB, 140, y);
                break;
            }
            loading = was;
        }
        // a point in words: WINDOW in "Serum" +120,+44, or SCREEN 16384, 8192
        static string PointText(PSpot w, int x, int y) { return w != null ? "WINDOW " + w.Describe() : "SCREEN " + x + ", " + y; }
        // Pick pressed: the next Ctrl + left click away from this window is the point (what: 0 the pad's point / a drag's
        // start, 1 the step's, 2 a drag's target); Pick again: cancelled
        void StartPick(int what)
        {
            if (picking && pickWhat == what) {
                picking = false;
                lpick.Text = "Pick cancelled.";
                return;
            }
            picking = true;
            pickWhat = what;
            lpick.Text = "Now Ctrl+click the " + (what == 2 ? "target" : what == 3 ? "spot" : "point") + " (Pick again: cancel)";
            status.Text = lpick.Text;
        }
        // the Ctrl + click (ClickHook, x y in pixels): a screen point (0..32767), and in WINDOW mode its window and offset
        void PPicked(int x, int y)
        {
            int nx, ny;
            picking = false;
            PP.Norm(x, y, out nx, out ny);
            PStep st = SelStep();
            if (pickWhat == 3) {                                   // a drag knob's spot
                PSet(null, delegate(PKnob k) { Helper.KnobPoint(k, x, y, h.Win); });
                PRefillInsp();
                status.Text = "Picked " + x + ", " + y + " for its spot";
                return;
            }
            bool win = pickWhat == 1 ? st != null && st.WinMode : PSelIdx >= 0 && PSelKind == 0 && PW().Pad[PPage, PSelIdx].WinMode;
            PSpot sp = null;
            string where = "on the screen";
            if (win) {
                WinInfo w = Pick.SaveWindow(h.Win.Foreground(), h.Win.AtPoint(x, y));
                if (w != null) {
                    sp = PSpot.In(w, x, y);
                    where = "in " + w.Title;
                } else
                    where = "on the screen (no window there)";
            }
            if (pickWhat == 1) {
                StepSet(delegate(PStep s) { s.A = nx; s.B = ny; s.W = sp; });
                PRefillStep();
            } else if (pickWhat == 2) {
                PSet(delegate(PPad d) { d.X2 = nx; d.Y2 = ny; d.W2 = sp; }, null);
                PRefillInsp();
            } else {
                PSet(delegate(PPad d) { d.X = nx; d.Y = ny; d.W = sp; }, null);
                PRefillInsp();
            }
            status.Text = "Picked " + x + ", " + y + " " + where;
        }
        // ---- copy and paste, a drag (PatchGrid): a pad onto a pad, a knob onto a knob, on this page or another ----
        static string SxInfo(string hex)                           // "6 bytes: F0 7E 7F 06 01 F7", or why not
        {
            string why;
            List<byte> b = PP.SysEx(hex, out why);
            return b == null ? "Not sent: " + why : b.Count + " bytes: " + PP.Hex(b);
        }
        bool PCanPaste(int kind) { return kind == 0 ? clipPad != null : clipKnob != null; }
        static string PName(int kind, int i) { return kind == 3 ? "PITCH BEND" : (kind == 0 ? "PAD " : kind == 2 ? "FADER " : "KNOB ") + (i + 1); }
        void PCopy(int kind, int i)
        {
            if (i < 0 || kind >= 2) return;
            if (kind == 0) clipPad = PatchBook.CopyOf(PW().Pad[PPage, i], i);
            else clipKnob = PatchBook.CopyOf(PW().Knob[PPage, i], PPage);
            status.Text = "Copied PATCH " + (PPage + 1) + " " + PName(kind, i) + ": right-click another, Paste (Ctrl+V)";
        }
        void PPaste(int kind, int i)
        {
            if (i < 0 || kind >= 2 || !PCanPaste(kind)) return;
            if (kind == 0) PW().Pad[PPage, i] = clipPad.Clone();
            else PW().Knob[PPage, i] = clipKnob.Clone();
            PEdited(kind, i, "Pasted onto ");
        }
        void PClear(int kind, int i)
        {
            if (i < 0) return;
            if (kind >= 2) { FClear(kind, i); return; }            // (faders)
            if (kind == 0) PW().Pad[PPage, i] = new PPad();
            else PW().Knob[PPage, i] = new PKnob();
            PEdited(kind, i, "Cleared ");
        }
        // a drag from one slot onto another: copied (Ctrl held) or the two swapped
        void PDrop(int kind, int from, int to, bool copy)
        {
            if (from == to || from < 0 || to < 0) return;
            PatchBook b = PW();
            if (kind == 0) {
                PPad a = PatchBook.CopyOf(b.Pad[PPage, from], from), c = PatchBook.CopyOf(b.Pad[PPage, to], to);
                b.Pad[PPage, to] = a;
                if (!copy) b.Pad[PPage, from] = c;
            } else {
                PKnob a = PatchBook.CopyOf(b.Knob[PPage, from], PPage), c = PatchBook.CopyOf(b.Knob[PPage, to], PPage);
                b.Knob[PPage, to] = a;
                if (!copy) b.Knob[PPage, from] = c;
            }
            PEdited(kind, to, copy ? PName(kind, from) + " copied to " : PName(kind, from) + " swapped with ");
        }
        void PEdited(int kind, int i, string what)
        {
            PSelKind = kind;
            PSelIdx = i;
            RefillPatch();
            PDirty();
            status.Text = what + PName(kind, i);
        }

        // a PATCH pad / knob / page used on the SMK
        void PatchFromSmk(int kind, int i)
        {
            if (Tab != TAB_PATCH) SetTab(TAB_PATCH);
            if (kind == PP.SK_PAD) {
                PPage = (i / 16) & 15;
                PSelect(0, i % 16);
                pgrid.Flash(0, i % 16);
                status.Text = "From the SMK: PATCH " + (PPage + 1) + " PAD " + (i % 16 + 1);
            } else if (kind == PP.SK_FADER) {                      // (faders)
                PPage = (i / 4) & 15;
                PSelect(2, i % 4);
                fcol.Flash(i % 4);
                status.Text = "From the SMK: PATCH " + (PPage + 1) + " FADER " + (i % 4 + 1);
            } else if (kind == PP.SK_KNOB) {
                PPage = (i / 8) & 15;
                PSelect(1, i % 8);
                pgrid.Flash(1, i % 8);
                status.Text = "From the SMK: PATCH " + (PPage + 1) + " KNOB " + (i % 8 + 1);
            } else {
                PShowPage(i);
                status.Text = "From the SMK: PATCH " + (PPage + 1);
            }
        }
        // Save and send: the staged pages become the master copy, the SMK gets what differs
        string PatchSave()
        {
            if (!ppDirty || ppWork == null) {                     // (no edit: the master copy sent again, whole)
                if (!h.Online || !h.PPSeen) return "";
                int na = h.PushPatch(true);
                return na > 0 ? "PATCH pages sent again (" + na + " reports)." : "";
            }
            PatchBook.Compiled c = ppWork.Compile();
            lock (h) {
                h.PB = ppWork;
                h.PB.Save();
            }
            ppWork = null;
            ppDirty = false;
            string m = c.Error != null ? c.Error + "  " : "";
            if (!h.Online) return m + "PATCH pages saved; sent when the SMK connects.";
            if (!h.PPSeen) return m + "PATCH pages saved; the SMK has none yet (flash the stage 2p firmware).";
            int n = h.PushPatch(false);
            return m + "PATCH pages saved and sent (" + n + (n == 1 ? " report" : " reports") + "; the SMK saves them).";
        }
        void PatchRevert()
        {
            ppWork = null;
            ppDirty = false;
        }
        // ---- the PATCH actions library (the Stream Deck look): a search box, the kinds as groups (MIDI, MOUSE, KEYBOARD,
        // TEXT, APP, MULTI-ACTION, PLUGINS / DAW), each action with its icon; dragged onto a key or dial (or double-clicked
        // with one selected) it becomes that key's action, its settings in the inspector ----
        Panel apan;
        TextBox asearch;
        TreeView atree;
        static readonly string[,] PGROUPS = { { "MIDI", "\uEC4F" }, { "MOUSE", "\uE962" }, { "KEYBOARD", "\uE765" }, { "TEXT", "\uE8D2" },
                                              { "APP", "\uE8A7" }, { "MULTI-ACTION", "\uE8FD" }, { "PLUGINS / DAW", "\uEA86" },
                                              { "PROFILES", "\uE8B7" }, { "COMPANION", "\uE968" },
                                              { "SYSTEM", "\uE767" }, { "FADERS + BEND", "\uE9E9" } };   // (faders)
        static readonly Color[] PGROUP_COL = { Color.FromArgb(0, 190, 255), Color.FromArgb(255, 150, 0), Color.FromArgb(160, 120, 255),
                                               Color.FromArgb(60, 220, 120), Color.FromArgb(255, 210, 0), Color.FromArgb(255, 80, 160),
                                               Color.FromArgb(255, 70, 70), Color.FromArgb(120, 220, 255), Color.FromArgb(255, 255, 255),
                                               Color.FromArgb(0, 230, 200), Color.FromArgb(200, 200, 255) };
        static int PGroupOf(int kind, int t)
        {
            if (kind == 0)
                switch (t) {
                case PP.PK_CC: case PP.PK_NOTE: case PP.PK_SYSEX: return 0;
                case PP.PK_KEY: return 2;
                case PP.PK_TEXT: return 3;
                case PP.PK_APP: return 4;
                case PP.PK_MULTI: return 5;
                case PP.PK_ACTION: return 6;
                default: return 1;
                }
            return t == PP.KT_CC || t == PP.KT_CWMIDI ? 0 : t == PP.KT_CWKEY ? 2 : t == PP.KT_ACTION ? 6 : 1;
        }
        void BuildPatchActions()
        {
            apan = new Panel();                                    // (the right pane, the Stream Deck way)
            apan.BackColor = Color.FromArgb(30, 30, 32);
            apan.SetBounds(PMX + PMW + 14, 0, ppan.Width - PMX - PMW - 14, 640);   // (one gutter from the middle; it takes a wider window)
            apan.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;

            ppan.Controls.Add(apan);
            L(apan, "ACTIONS", 12, 10, 90, TXT, 10f, true);
            Label ah = L(apan, "Drag one onto a pad, a knob, a fader or the pitch bend (or double-click it with one selected).", 12, 32, apan.Width - 24, DIM, 8.5f, false);
            ah.Height = 32;
            ah.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            asearch = T(apan, 12, 68, apan.Width - 24);
            asearch.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            ppsmk.Parent = apan;                                   // (what the SMK says: at the foot of the pane)
            ppsmk.SetBounds(12, 640 - 98, apan.Width - 24, 92);
            ppsmk.Anchor = AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right;
            asearch.Font = new Font("Segoe UI", 10f);
            SendMessage(asearch.Handle, 0x1501, (IntPtr)1, "\u2315  Search");   // (EM_SETCUEBANNER)
            asearch.TextChanged += delegate { FillPatchActions(); };
            atree = new TreeView();
            atree.BackColor = apan.BackColor;
            atree.ForeColor = TXT;
            atree.BorderStyle = BorderStyle.None;
            atree.Font = new Font("Segoe UI", 9.5f, FontStyle.Bold);
            atree.ShowLines = false;
            atree.ShowPlusMinus = false;
            atree.ShowRootLines = false;
            atree.FullRowSelect = true;
            atree.HideSelection = false;
            atree.ItemHeight = 26;
            atree.Indent = 4;
            atree.DrawMode = TreeViewDrawMode.OwnerDrawAll;
            atree.SetBounds(6, 98, apan.Width - 12, 640 - 98 - 106);

            atree.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Bottom | AnchorStyles.Right;
            apan.Controls.Add(atree);
            ThinScroll.Attach(atree);
            atree.DrawNode += ADrawNode;
            atree.NodeMouseClick += delegate(object s, TreeNodeMouseClickEventArgs e) {
                if (e.Node.Level == 0 && e.Button == MouseButtons.Left) { if (e.Node.IsExpanded) e.Node.Collapse(); else e.Node.Expand(); }
            };
            atree.ItemDrag += delegate(object s, ItemDragEventArgs e) {
                TreeNode n = e.Item as TreeNode;
                if (n != null && n.Tag is PAction) atree.DoDragDrop(n.Tag, DragDropEffects.Copy);
            };
            atree.NodeMouseDoubleClick += delegate(object s, TreeNodeMouseClickEventArgs e) {
                PAction a = e.Node.Tag as PAction;
                if (a == null) return;
                if (PSelIdx >= 0 && PSelKind == a.Kind && PSelIdx < (a.Kind == 0 ? 16 : a.Kind == 2 ? 4 : a.Kind == 3 ? 1 : 8)) PApply(PSelKind, PSelIdx, a);
                else status.Text = "Select a " + KindName(a.Kind) + " first, or drag it onto one.";
            };
            atree.AfterSelect += delegate(object s, TreeViewEventArgs e) {
                PAction a = e.Node.Tag as PAction;
                if (a != null) status.Text = a.Name + ": drag it onto a " + KindName(a.Kind) + ".";
            };
            asearch.Text = Environment.GetEnvironmentVariable("SMK_DECK_ASEARCH") ?? "";   // (--editor-shot)
            FillPatchActions();
        }
        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern IntPtr SendMessage(IntPtr h, int msg, IntPtr w, string l);
        void FillPatchActions()
        {
            string q = asearch.Text.Trim().ToUpperInvariant();
            List<string> open = new List<string>();
            foreach (TreeNode n in atree.Nodes) if (n.IsExpanded) open.Add(n.Text);
            bool first = atree.Nodes.Count == 0;
            atree.BeginUpdate();
            atree.Nodes.Clear();
            for (int gi = 0; gi < PGROUPS.GetLength(0); gi++) {
                TreeNode g = new TreeNode(PGROUPS[gi, 0]);
                g.Tag = gi;
                for (int k = 0; k < 2; k++)
                    for (int t = 1; t <= (k == 0 ? PP.PK_LAST : PP.KT_LAST); t++) {
                        if (PGroupOf(k, t) != gi) continue;
                        string name = k == 0 ? PP.PK_NAMES[t] : PP.KT_NAMES[t];
                        if (q.Length > 0 && name.IndexOf(q, StringComparison.Ordinal) < 0 && PGROUPS[gi, 0].IndexOf(q, StringComparison.Ordinal) < 0) continue;
                        TreeNode n = g.Nodes.Add(name);
                        n.Tag = new PAction(k, t, name);
                    }
                if (PGROUPS[gi, 0] == "PROFILES") {                  // (Profiles.cs: the Deck's plugin actions)
                    List<string[]> pa = new List<string[]>();
                    foreach (ProfInfo f in SmkProfile.List(DataDir))
                        pa.Add(new string[] { "OPEN PROFILE: " + f.Name.ToUpperInvariant(), SmkProfile.ActionId(f.Id) });
                    pa.Add(new string[] { "NEXT PROFILE", "profile.next" });
                    pa.Add(new string[] { "PREVIOUS PROFILE", "profile.prev" });
                    for (int k = 0; k < 2; k++)
                        foreach (string[] x in pa) {
                            if (q.Length > 0 && x[0].IndexOf(q, StringComparison.Ordinal) < 0 && "PROFILES".IndexOf(q, StringComparison.Ordinal) < 0) continue;
                            TreeNode n = g.Nodes.Add(x[0]);
                            n.Tag = new PAction(k, k == 0 ? PP.PK_ACTION : PP.KT_ACTION, x[0]) { Group = gi, Act = x[1] };
                        }
                }
                if (PGROUPS[gi, 0] == "COMPANION") {                 // (Companion.cs: a button there, by HTTP; its settings asked)
                    string[,] ca = { { "COMPANION BUTTON (PRESS)", "0", "0" }, { "COMPANION BUTTON (HOLD)", "0", "1" },
                                     { "COMPANION TEXT VARIABLE", "0", "4" }, { "COMPANION ROTATE", "1", "2" },
                                     { "COMPANION VARIABLE (0-127)", "1", "3" }, { "COMPANION BUTTON (PRESS)", "1", "0" } };
                    for (int x = 0; x < ca.GetLength(0); x++) {
                        if (q.Length > 0 && ca[x, 0].IndexOf(q, StringComparison.Ordinal) < 0 && "COMPANION".IndexOf(q, StringComparison.Ordinal) < 0) continue;
                        int k = ca[x, 1] == "1" ? 1 : 0;
                        TreeNode n = g.Nodes.Add(ca[x, 0]);
                        n.Tag = new PAction(k, k == 0 ? PP.PK_ACTION : PP.KT_ACTION, ca[x, 0]) { Group = gi, Act = Companion.APP + ca[x, 2] };
                    }
                }
                FActions(g, gi, q);                                // (faders: PatchFaderEditor.cs) SYSTEM, FADERS + BEND
                if (g.Nodes.Count == 0) continue;
                atree.Nodes.Add(g);
                if (q.Length > 0 || (first ? gi <= 1 : open.Contains(g.Text))) g.Expand();
            }
            atree.EndUpdate();
        }
        void ADrawNode(object sender, DrawTreeNodeEventArgs e)
        {
            Graphics g = e.Graphics;
            Rectangle r = new Rectangle(0, e.Bounds.Y, atree.ClientSize.Width, e.Bounds.Height);

            if (r.Height <= 0) return;
            bool sel = (e.State & TreeNodeStates.Selected) != 0;
            using (SolidBrush bg = new SolidBrush(sel ? Color.FromArgb(52, 52, 58) : atree.BackColor)) g.FillRectangle(bg, r);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using (Font ic = new Font("Segoe MDL2 Assets", 10f), chev = new Font("Segoe MDL2 Assets", 7f),
                        gf = new Font("Segoe UI", 10f, FontStyle.Bold), itf = new Font("Segoe UI", 9.5f), tag = new Font("Segoe UI", 7.5f, FontStyle.Bold)) {
                TextFormatFlags vc = TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix;
                if (e.Node.Level == 0) {
                    int gi = (int)e.Node.Tag;
                    TextRenderer.DrawText(g, e.Node.IsExpanded ? "\uE70D" : "\uE76C", chev, new Rectangle(r.X + 8, r.Y, 14, r.Height), DIM, vc);
                    DeckIcons.Draw(g, DeckIcons.GROUP_IDS[gi], new RectangleF(r.X + 27, r.Y + (r.Height - 18) / 2f, 18, 18), Color.FromArgb(225, 225, 228), 1.5f);
                    TextRenderer.DrawText(g, e.Node.Text, gf, new Rectangle(r.X + 50, r.Y, r.Width - 60, r.Height), TXT, vc);
                } else {
                    PAction a = (PAction)e.Node.Tag;
                    int gi = a.Group >= 0 ? a.Group : PGroupOf(a.Kind, a.T);
                    Rectangle box = new Rectangle(r.X + 34, r.Y + 3, 20, 20);
                    using (GraphicsPath bp = PatchGrid.Rounded(box, 5f))
                    using (SolidBrush kb = new SolidBrush(PatchGrid.KEYC)) g.FillPath(kb, bp);
                    DeckIcons.Draw(g, (a.Act != null ? DeckIcons.OfAction(DeckPlugin.ID, a.Act) : null) ?? DeckIcons.Of(a.Kind, a.T),
                                   new RectangleF(box.X + 2, box.Y + 2, 16, 16), Color.White, 1.4f);
                    TextRenderer.DrawText(g, a.Name, itf, new Rectangle(r.X + 62, r.Y, r.Width - 140, r.Height), TXT, vc);
                    TextRenderer.DrawText(g, a.Kind == 0 ? "PAD" : a.Kind == 1 ? "KNOB" : a.Kind == 2 ? "FADER" : "BEND", tag,
                                          new Rectangle(r.Right - 70, r.Y, 60, r.Height), DIM, vc | TextFormatFlags.Right);
                }
            }
        }
        // an action from the library onto pad / knob i: selected, its action set (the inspector's ACTION does the rest)
        public void PApply(int kind, int i, PAction a)
        {
            int t = a.T;
            if (kind >= 2 || a.App != null) { FApply(kind, i, a); return; }   // (faders: a fader, the bend, a MUTE pad)
            if (a.Act != null && a.Act.StartsWith(Companion.APP)) {  // (a COMPANION item: its settings first)
                PSelect(kind, i);
                string co = CompanionPick(kind, a.Act);
                if (co == null) return;
                a = new PAction(a.Kind, a.T, a.Name) { Group = a.Group, Act = co };
            }
            PSelect(kind, i);
            if (t >= 0 && t < pact.Items.Count && pact.SelectedIndex != t) pact.SelectedIndex = t;
            if (a.Act != null) {                                    // (a PROFILES action: the Deck's plugin action set too)
                string pl = DeckPlugin.ID, ac = a.Act;
                PSet(delegate(PPad d) { d.Plugin = pl; d.Action = ac; }, delegate(PKnob k) { k.Plugin = pl; k.Action = ac; });
                PRefillInsp();
            }
            pgrid.Invalidate();
            status.Text = PName(kind, i) + ": " + (kind == 0 ? PP.PK_NAMES[t] : PP.KT_NAMES[t]) + " (set it up on the right)";
        }
        public static void PatchShot(Helper h, int page, int kind, int idx, int step, string png)   // (--editor-shot 5 ...)
        {
            using (EditorForm f = new EditorForm(h)) {
                f.NoHook = true;
                f.SetTab(TAB_PATCH);
                f.PPage = page & 15;
                f.PSelect(kind, idx);
                if (step >= 0 && f.psteps.Items.Count > step) f.psteps.SelectedIndex = step;
                f.Show();
                DeckTheme.Apply(f);

                f.tick.Stop();
                string lp = Environment.GetEnvironmentVariable("SMK_DECK_PROFILE_LOAD");   // (a profile loaded first: timed)
                if (!string.IsNullOrEmpty(lp)) {
                    ProfInfo lpi = SmkProfile.List(f.DataDir).Find(x => x.Name == lp);
                    if (lpi != null) f.ProfileSwitch(lpi.Id, false);
                }
                Application.DoEvents();
                using (Bitmap b = new Bitmap(f.Width, f.Height)) {
                    f.DrawToBitmap(b, new Rectangle(0, 0, f.Width, f.Height));
                    b.Save(png, System.Drawing.Imaging.ImageFormat.Png);
                }
                f.hook.Dispose();
            }
        }

        // the SMK's face: 8 knobs over 16 pads (1-8, 9-16), as the PATCH page has them
        // A click selects; right-click: Copy, Paste, Clear (Ctrl+C, Ctrl+V, Del while the grid has the focus); a drag onto
        // another of its kind swaps the two, with Ctrl held copies.
        class PatchGrid : Control
        {
            EditorForm f;
            int downKind = -1, downIdx = -1, dropIdx = -1;         // the left button down on a slot; the slot it is over
            bool dragging;
            public PatchGrid(EditorForm form)
            {
                f = form;
                DoubleBuffered = true;
                BackColor = BG;
                AllowDrop = CardStyle != 0;                        // (an action from the library: PatchActions)
                SetStyle(ControlStyles.Selectable, true);
                TabStop = true;
            }
            static int Hit(Point p, out int kind)
            {
                for (int k = 0; k < 2; k++)
                    for (int i = 0; i < (k == 0 ? 16 : 8); i++)
                        if (Cell(k, i).Contains(p)) { kind = k; return i; }
                kind = -1;
                return -1;
            }
            void Menu(int k, int i, Point at)
            {
                PatchBook b = f.PW();
                bool used = k == 0 ? b.Pad[f.PPage, i].Used : b.Knob[f.PPage, i].Used;
                string n = PName(k, i);
                ContextMenuStrip m = new ContextMenuStrip();
                ToolStripMenuItem c = new ToolStripMenuItem("Copy " + n, null, delegate { f.PCopy(k, i); });
                c.ShortcutKeyDisplayString = "Ctrl+C";
                c.Enabled = used;
                ToolStripMenuItem p = new ToolStripMenuItem("Paste onto " + n, null, delegate { f.PPaste(k, i); });
                p.ShortcutKeyDisplayString = "Ctrl+V";
                p.Enabled = f.PCanPaste(k);
                ToolStripMenuItem x = new ToolStripMenuItem("Clear " + n, null, delegate { f.PClear(k, i); });
                x.ShortcutKeyDisplayString = "Del";
                x.Enabled = used;
                m.Items.AddRange(new ToolStripItem[] { c, p, new ToolStripSeparator(), x });
                m.Closed += delegate { BeginInvoke((MethodInvoker)delegate { m.Dispose(); }); };
                m.Show(this, at);
            }
            protected override void OnKeyDown(KeyEventArgs e)
            {
                if (f.PSelIdx >= 0) {
                    if (e.Control && e.KeyCode == Keys.C) { f.PCopy(f.PSelKind, f.PSelIdx); e.Handled = true; }
                    else if (e.Control && e.KeyCode == Keys.V) { f.PPaste(f.PSelKind, f.PSelIdx); e.Handled = true; }
                    else if (e.KeyCode == Keys.Delete) { f.PClear(f.PSelKind, f.PSelIdx); e.Handled = true; }
                }
                base.OnKeyDown(e);
            }
            protected override void OnMouseMove(MouseEventArgs e)
            {
                int hk, hi = Hit(e.Location, out hk);
                if (CardStyle != 0 && (hk != hovKind || hi != hovIdx)) { hovKind = hk; hovIdx = hi; Invalidate(); }
                if (downIdx < 0 || (e.Button & MouseButtons.Left) == 0) return;
                int k, i = Hit(e.Location, out k);
                int over = k == downKind && i != downIdx ? i : -1;
                if (over >= 0) dragging = true;
                if (!dragging) return;
                Cursor = over >= 0 ? Cursors.Hand : Cursors.No;
                if (over != dropIdx) {
                    dropIdx = over;
                    f.status.Text = over < 0 ? "Drop it on another " + (downKind == 0 ? "pad" : "knob") :
                                    PName(downKind, downIdx) + ((ModifierKeys & Keys.Control) != 0 ? " copied to " : " swapped with ") +
                                    PName(downKind, over) + "  (Ctrl: copy)";
                    Invalidate();
                }
            }
            protected override void OnMouseLeave(EventArgs e)
            {
                if (hovIdx >= 0) { hovKind = hovIdx = -1; Invalidate(); }
                base.OnMouseLeave(e);
            }
            protected override void OnMouseUp(MouseEventArgs e)
            {
                if (e.Button == MouseButtons.Left && dragging && dropIdx >= 0)
                    f.PDrop(downKind, downIdx, dropIdx, (ModifierKeys & Keys.Control) != 0);
                downKind = downIdx = dropIdx = -1;
                dragging = false;
                Cursor = Cursors.Default;
                Invalidate();
            }
            static Rectangle Cell(int kind, int i)
            {
                if (CardStyle != 0)                              // (Stream Deck: the dials row, then 2 rows of 8 keys)
                    return kind == 1 ? new Rectangle(i * 74 + 4, 20, 66, 82) : new Rectangle((i % 8) * 74 + 4, 124 + (i / 8) * 74, 66, 66);
                const int w = 70, g = 4;
                return kind == 1 ? new Rectangle(i * (w + g), 16, w, 104)
                                 : new Rectangle((i % 8) * (w + g), 146 + (i / 8) * 102, w, 98);
            }
            protected override void OnMouseDown(MouseEventArgs e)
            {
                Focus();
                int k, i = Hit(e.Location, out k);
                if (i < 0) return;
                f.PSelect(k, i);
                if (e.Button == MouseButtons.Left) {
                    downKind = k;
                    downIdx = i;
                    dropIdx = -1;
                    dragging = false;
                } else if (e.Button == MouseButtons.Right)
                    Menu(k, i, e.Location);
            }
            protected override void OnPaint(PaintEventArgs e)
            {
                if (CardStyle != 0) { PaintCards(e.Graphics); return; }
                Graphics g = e.Graphics;
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.Clear(BG);
                PatchBook b = f.PW();
                using (Font big = new Font("Segoe UI", 9.5f, FontStyle.Bold), small = new Font("Segoe UI", 7.5f),
                            lab = new Font("Segoe UI", 7.5f, FontStyle.Bold), tinyF = new Font("Segoe UI", 6.5f)) {
                    TextRenderer.DrawText(g, "KNOBS", lab, new Point(0, 0), DIM);
                    TextRenderer.DrawText(g, "PADS", lab, new Point(0, 130), DIM);
                    for (int k = 0; k < 2; k++)
                        for (int i = 0; i < (k == 0 ? 16 : 8); i++) {
                            Rectangle r = Cell(k, i);
                            bool sel = f.PSelKind == k && f.PSelIdx == i;
                            string title, does;
                            int col, t;
                            if (k == 0) { PPad d = b.Pad[f.PPage, i]; title = d.Title; does = d.Describe(); col = d.Col; t = d.T; }
                            else { PKnob q = b.Knob[f.PPage, i]; title = q.Title; does = q.Tile(); col = q.Col; t = q.T; }
                            Color c = col > 0 ? PAD_RGB[col - 1] : k == 0 ? PAD_RGB[i] : PAD_RGB[f.PPage & 15];
                            using (SolidBrush br = new SolidBrush(t != 0 ? Color.FromArgb(70, c) : KEY)) g.FillRectangle(br, r);
                            if (k == 1) {                                  // the SMK's metal knob (SmkKnob): a CC at its start,
                                Color cell = t != 0 ? Color.FromArgb(BG.R + (c.R - BG.R) * 70 / 255, BG.G + (c.G - BG.G) * 70 / 255,
                                                                     BG.B + (c.B - BG.B) * 70 / 255) : KEY;   // the rest endless
                                Bitmap kb = SmkKnob.Get(19, 0, t != PP.KT_CC, t != 0 ? SmkKnob.COL[i & 3] : SmkKnob.DIM, cell);
                                g.DrawImage(kb, r.X + r.Width / 2 - kb.Width / 2, r.Y + 25 - kb.Height / 2, kb.Width, kb.Height);
                            } else if (t != 0) {
                                using (SolidBrush br = new SolidBrush(c)) g.FillRectangle(br, r.X, r.Y, r.Width, 5);
                            }
                            TextRenderer.DrawText(g, (k == 0 ? "P" : "K") + (i + 1), lab, new Point(r.X + 3, r.Y + 6), DIM);
                            Rectangle tr = new Rectangle(r.X + 1, k == 1 ? r.Y + 46 : r.Y + 24, r.Width - 2, 20);
                            TextRenderer.DrawText(g, title.Length > 0 ? title : t != 0 ? "" : "-", big, tr, title.Length > 0 ? Color.White : DIM,
                                                  TextFormatFlags.HorizontalCenter | TextFormatFlags.EndEllipsis);
                            Rectangle dr = new Rectangle(r.X + 1, k == 1 ? r.Y + 66 : r.Y + 46, r.Width - 2, k == 1 ? 36 : 48);
                            TextFormatFlags ff = TextFormatFlags.HorizontalCenter | TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix;
                            Font df = small;
                            if (TextRenderer.MeasureText(g, does, small, new Size(dr.Width, 1000), ff).Height > dr.Height ||
                                TextRenderer.MeasureText(g, does.Split('\n')[0], small).Width > dr.Width) df = tinyF;
                            TextRenderer.DrawText(g, does, df, dr, t != 0 ? TXT : DIM, ff | TextFormatFlags.EndEllipsis);
                            using (Pen p = new Pen(sel ? SEL : LINE, sel ? 3 : 1)) g.DrawRectangle(p, r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2);
                            if (dragging && k == downKind && i == dropIdx)   // (where a drag would land)
                                using (Pen p = new Pen(Color.White, 2)) {
                                    p.DashStyle = DashStyle.Dash;
                                    g.DrawRectangle(p, r.X + 4, r.Y + 4, r.Width - 8, r.Height - 8);
                                }
                        }
                }
            }

            // ---- the Stream Deck look (SMK_DECK_CARDS=0: the classic tiles): dark rounded keys, the action's icon in the
            // key's colour, the title under it, a colour bar on the top edge; the knobs as round dials. Selected: a yellow
            // ring; under the mouse: a lighter edge; used on the SMK: a white flash. (SMK_DECK_HOVER / SMK_DECK_FLASH =
            // "kind,index": --editor-shot)
            public static readonly int CardStyle = Style();
            static int Style()
            {
                string v = (Environment.GetEnvironmentVariable("SMK_DECK_CARDS") ?? "1").Trim().ToUpperInvariant();
                return v == "0" || v == "CLASSIC" ? 0 : 1;
            }
            int hovKind = -1, hovIdx = -1, flashKind = -1, flashIdx = -1;
            Timer flashT;
            static void EnvPick(string name, ref int k, ref int i)
            {
                string v = Environment.GetEnvironmentVariable(name);
                int a, c;
                if (v == null) return;
                string[] p = v.Split(',');
                if (p.Length == 2 && int.TryParse(p[0], out a) && int.TryParse(p[1], out c)) { k = a; i = c; }
            }
            public void Flash(int kind, int i)                        // a pad / knob used on the SMK: lit for 250 ms
            {
                if (CardStyle == 0) return;
                flashKind = kind;
                flashIdx = i;
                if (flashT == null) {
                    flashT = new Timer();
                    flashT.Interval = 250;
                    flashT.Tick += delegate { flashT.Stop(); flashKind = flashIdx = -1; Invalidate(); };
                }
                flashT.Stop();
                flashT.Start();
                Invalidate();
            }
            public static GraphicsPath Rounded(RectangleF r, float rad)
            {
                GraphicsPath p = new GraphicsPath();
                float d = Math.Min(rad * 2, Math.Min(r.Width, r.Height));
                p.AddArc(r.X, r.Y, d, d, 180, 90);
                p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
                p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
                p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
                p.CloseFigure();
                return p;
            }
            public static readonly Color KEYC = Color.FromArgb(43, 43, 43), KEYEDGE = Color.FromArgb(64, 64, 66), YEL = Color.FromArgb(255, 210, 0);
            // the action's kind as a line-art glyph (Segoe MDL2 Assets)
            public static string Glyph(int kind, int t)
            {
                if (kind == 0)
                    switch (t) {
                    case PP.PK_CC: case PP.PK_NOTE: case PP.PK_SYSEX: return "";
                    case PP.PK_MOVE: case PP.PK_CLICK: case PP.PK_RIGHT: case PP.PK_MIDDLE: case PP.PK_DRAG: return "";
                    case PP.PK_KEY: return "";
                    case PP.PK_TEXT: return "";
                    case PP.PK_APP: return "";
                    case PP.PK_MULTI: return "";
                    case PP.PK_ACTION: return "";
                    }
                else
                    switch (t) {
                    case PP.KT_CC: case PP.KT_CWMIDI: return "";
                    case PP.KT_CWKEY: return "";
                    case PP.KT_ACTION: return "";
                    case 0: return "";
                    default: return "";
                    }
                return "";
            }
            // (pads text) black on a light colour, white on a dark one (luminance 0.299 R + 0.587 G + 0.114 B, as on the SMK)
            public static Color Contrast(Color c) { return (299 * c.R + 587 * c.G + 114 * c.B) / 1000 >= 110 ? Color.Black : Color.White; }
            void Label(Graphics g, string t, RectangleF r, Color c, float size)
            {

                Font f = new Font("Segoe UI", size, FontStyle.Bold);
                while (size > 7f && g.MeasureString(t, f).Width > r.Width) { f.Dispose(); size -= 0.5f; f = new Font("Segoe UI", size, FontStyle.Bold); }
                using (StringFormat sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center,
                                                            Trimming = StringTrimming.EllipsisCharacter, FormatFlags = StringFormatFlags.NoWrap })
                using (SolidBrush b = new SolidBrush(c)) g.DrawString(t, f, b, r, sf);
                f.Dispose();
            }
            void PaintCards(Graphics g)
            {
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                g.Clear(BG);
                int hk = hovKind, hi = hovIdx, fk = flashKind, fi = flashIdx;
                EnvPick("SMK_DECK_HOVER", ref hk, ref hi);
                EnvPick("SMK_DECK_FLASH", ref fk, ref fi);
                PatchBook b = f.PW();
                using (Font lab = new Font("Segoe UI", 7.5f, FontStyle.Bold), icon = new Font("Segoe MDL2 Assets", 19f),
                            kicon = new Font("Segoe MDL2 Assets", 8f)) {
                    TextRenderer.DrawText(g, "KNOBS", lab, new Point(0, 0), DIM);
                    TextRenderer.DrawText(g, "PADS", lab, new Point(0, 108), DIM);
                    for (int k = 0; k < 2; k++)
                        for (int i = 0; i < (k == 0 ? 16 : 8); i++) {
                            string title;
                            int col, t;
                            if (k == 0) { PPad d = b.Pad[f.PPage, i]; title = d.Title; col = d.Col; t = d.T; }
                            else { PKnob q = b.Knob[f.PPage, i]; title = q.Title; col = q.Col; t = q.T; }
                            if (title.Length == 0 && t != 0) title = k == 0 ? PP.PK_NAMES[Math.Min(t, PP.PK_LAST)] : PP.KT_NAMES[Math.Min(t, PP.KT_LAST)];
                            Color c = col > 0 ? PAD_RGB[col - 1] : k == 0 ? PAD_RGB[i] : PAD_RGB[f.PPage & 15];
                            bool sel = f.PSelKind == k && f.PSelIdx == i, hov = hk == k && hi == i,
                                 lit = (fk == k && fi == i) || (downKind == k && downIdx == i && !dragging), used = t != 0;
                            Rectangle cell = Cell(k, i);
                            if (k == 0) {                                 // a key
                                RectangleF r = new RectangleF(cell.X + 0.5f, cell.Y + 0.5f, cell.Width - 1, cell.Height - 1);
                                using (GraphicsPath path = Rounded(r, 10f)) {
                                    using (SolidBrush br = new SolidBrush(sel ? Color.FromArgb(58, 54, 30) : hov ? Color.FromArgb(52, 52, 54) : KEYC)) g.FillPath(br, path);
                                    if (used) {                           // the colour bar on the top edge
                                        Region old = g.Clip;
                                        g.SetClip(path, CombineMode.Intersect);
                                        using (SolidBrush cb = new SolidBrush(c)) g.FillRectangle(cb, r.X, r.Y, r.Width, 4);
                                        g.Clip = old;
                                    }
                                    using (Pen pe = new Pen(sel ? YEL : hov ? Color.FromArgb(120, 120, 126) : KEYEDGE, sel ? 3f : 1f)) g.DrawPath(pe, path);
                                    if (lit) using (SolidBrush fb = new SolidBrush(Color.FromArgb(120, 255, 255, 255))) g.FillPath(fb, path);
                                }
                                if (!used) continue;
                                PPad pd = b.Pad[f.PPage, i];             // (Stream Deck: the action's white line icon)
                                string ic = t == PP.PK_ACTION ? DeckIcons.OfAction(pd.Plugin, pd.Action) : null;
                                if (t == PP.PK_APP && pd.App.StartsWith(Helper.MUTE)) ic = "mute";   // (faders) a MUTE pad
                                DeckIcons.Draw(g, ic ?? DeckIcons.Pad(t), new RectangleF(cell.X + cell.Width / 2f - 12, cell.Y + 8, 24, 24), Color.White, 2f);
                                // (pads text) the title on a band of the pad's colour, bold and taller, black or white by its brightness
                                RectangleF band = new RectangleF(r.X, cell.Y + 36, r.Width, r.Bottom - (cell.Y + 36));
                                using (GraphicsPath path = Rounded(r, 10f)) {
                                    Region old = g.Clip;
                                    g.SetClip(path, CombineMode.Intersect);
                                    using (SolidBrush cb = new SolidBrush(c)) g.FillRectangle(cb, band);
                                    g.Clip = old;
                                    if (sel) using (Pen pe = new Pen(YEL, 3f)) g.DrawPath(pe, path);
                                }
                                Label(g, title, new RectangleF(band.X + 3, band.Y, band.Width - 6, band.Height), Contrast(c), 11f);
                            } else {                                      // a dial
                                float d = 58f, cx = cell.X + cell.Width / 2f, cy = cell.Y + 30f;
                                RectangleF rr = new RectangleF(cx - d / 2, cy - d / 2, d, d);
                                using (SolidBrush br = new SolidBrush(hov ? Color.FromArgb(52, 52, 54) : KEYC)) g.FillEllipse(br, rr);
                                Bitmap kb = SmkKnob.Get(22, 0, t != PP.KT_CC, used ? SmkKnob.COL[i & 3] : SmkKnob.DIM, hov ? Color.FromArgb(52, 52, 54) : KEYC);
                                using (GraphicsPath dial = new GraphicsPath()) {
                                    dial.AddEllipse(cx - kb.Width / 2f + 1, cy - kb.Height / 2f + 1, kb.Width - 2, kb.Height - 2);
                                    Region old = g.Clip;
                                    g.SetClip(dial, CombineMode.Intersect);
                                    g.DrawImage(kb, cx - kb.Width / 2f, cy - kb.Height / 2f, kb.Width, kb.Height);
                                    g.Clip = old;
                                }
                                using (Pen pe = new Pen(sel ? YEL : hov ? Color.FromArgb(120, 120, 126) : KEYEDGE, sel ? 3f : 1f)) g.DrawEllipse(pe, rr);
                                if (lit) using (SolidBrush fb = new SolidBrush(Color.FromArgb(120, 255, 255, 255))) g.FillEllipse(fb, rr);
                                if (used) {
                                    Label(g, title, new RectangleF(cell.X - 2, cell.Y + 62, cell.Width + 4, 18), sel ? YEL : Color.White, 9.5f);
                                }
                            }
                        }
                    if (dragging && dropIdx >= 0)                         // (where a drag would land)
                        using (Pen pe = new Pen(Color.White, 2)) {
                            pe.DashStyle = DashStyle.Dash;
                            Rectangle dc = Cell(downKind, dropIdx);
                            if (downKind == 1) g.DrawEllipse(pe, dc.X + 6, dc.Y + 4, dc.Width - 12, 52);
                            else using (GraphicsPath dp = Rounded(new RectangleF(dc.X + 4, dc.Y + 4, dc.Width - 8, dc.Height - 8), 7f)) g.DrawPath(pe, dp);
                        }
                    if (libOver >= 0)                                     // (an action from the library over a key)
                        using (Pen pe = new Pen(DROPC, 3)) {
                            Rectangle dc = Cell(libKind, libOver);
                            if (libKind == 1) g.DrawEllipse(pe, dc.X + 4, dc.Y + 1, dc.Width - 8, 58);
                            else using (GraphicsPath dp = Rounded(new RectangleF(dc.X, dc.Y, dc.Width, dc.Height), 10f)) g.DrawPath(pe, dp);
                        }
                }
            }
            // ---- an action from the library (PatchActions) dropped on a key / dial: it gets that action ----
            static readonly Color DROPC = Color.FromArgb(0, 200, 255);
            int libKind = -1, libOver = -1;
            protected override void OnDragOver(DragEventArgs e)
            {
                PAction a = e.Data.GetData(typeof(PAction)) as PAction;
                int k, i = Hit(PointToClient(new Point(e.X, e.Y)), out k);
                bool ok = a != null && i >= 0 && k == a.Kind;
                e.Effect = ok ? DragDropEffects.Copy : DragDropEffects.None;
                if ((ok ? i : -1) != libOver) { libOver = ok ? i : -1; libKind = k; Invalidate(); }
            }
            protected override void OnDragLeave(EventArgs e) { libOver = -1; Invalidate(); base.OnDragLeave(e); }
            protected override void OnDragDrop(DragEventArgs e)
            {
                PAction a = e.Data.GetData(typeof(PAction)) as PAction;
                int k, i = Hit(PointToClient(new Point(e.X, e.Y)), out k);
                libOver = -1;
                if (a != null && i >= 0 && k == a.Kind) f.PApply(k, i, a);
                Invalidate();
            }
        }
    }

    // a PATCH action in the library (EditorForm.FillPatchActions): its control kind (0 pad, 1 knob), its type (PK_* / KT_*)
    class PAction
    {
        public int Kind, T, Group = -1;                             // (Group: its library group when not by its type)
        public string Name, Act;                                    // (Act: a com.arbi.deck action, PROFILES)
        public string App;                                          // (faders) a MUTE pad's app (sys:mute:..)
        public int Sub;                                             // (faders) a SYSTEM VOLUME fader's FV_*

        public PAction(int kind, int t, string name) { Kind = kind; T = t; Name = name; }
    }

    // a box that takes a shortcut from the PC's keyboard: click it, press the combination (CTRL SHIFT ALT WIN + a key).
    // Every key goes to it while it has the focus (Tab, Enter, Esc, Alt + a key too); Got(mods, usage): the editor's bits
    // (1 CTRL, 2 SHIFT, 4 ALT, 8 WIN) and the HID usage, as PP.KEYS has them. Windows keeps some WIN combinations itself.
    class KeyCatch : TextBox
    {
        public const string HINT = "or click here and press the shortcut";
        public Action<int, int> Got;
        [DllImport("user32.dll")]
        static extern short GetKeyState(int vk);
        public KeyCatch()
        {
            ReadOnly = true;
            ShortcutsEnabled = false;
            Cursor = Cursors.Hand;
            Text = HINT;
        }
        public void Show(int mods, int key) { Text = key != 0 ? PP.Combo(mods, key) + "   (click to change)" : HINT; }
        protected override void OnEnter(EventArgs e) { Text = "press the shortcut now..."; base.OnEnter(e); }
        protected override void OnLeave(EventArgs e) { if (Text.EndsWith("...")) Text = HINT; base.OnLeave(e); }
        protected override bool ProcessCmdKey(ref Message m, Keys k)
        {
            if (m.Msg != 0x100 && m.Msg != 0x104)                  // (WM_KEYDOWN, WM_SYSKEYDOWN)
                return base.ProcessCmdKey(ref m, k);
            int mods = ((k & Keys.Control) != 0 ? 1 : 0) | ((k & Keys.Shift) != 0 ? 2 : 0) | ((k & Keys.Alt) != 0 ? 4 : 0) |
                       (GetKeyState(0x5B) < 0 || GetKeyState(0x5C) < 0 ? 8 : 0);
            int u = Usage(k & Keys.KeyCode);
            if (u == 0) {                                          // a modifier alone (or a key the SMK has not): wait
                Text = (mods != 0 ? PP.Combo(mods, 0) + " + " : "") + "...";
                return true;
            }
            Text = PP.Combo(mods, u);
            if (Got != null) Got(mods, u);
            return true;
        }
        // a Windows key code's HID usage (0: none, or a modifier)
        public static int Usage(Keys c)
        {
            if (c >= Keys.A && c <= Keys.Z) return 0x04 + (c - Keys.A);
            if (c >= Keys.D1 && c <= Keys.D9) return 0x1E + (c - Keys.D1);
            if (c >= Keys.NumPad1 && c <= Keys.NumPad9) return 0x1E + (c - Keys.NumPad1);   // (as the top row: PP.KEYS has no keypad digits)
            if (c == Keys.D0 || c == Keys.NumPad0) return 0x27;
            if (c >= Keys.F1 && c <= Keys.F12) return 0x3A + (c - Keys.F1);
            if (c >= Keys.F13 && c <= Keys.F24) return 0x68 + (c - Keys.F13);
            switch (c) {
            case Keys.Return: return 0x28;
            case Keys.Escape: return 0x29;
            case Keys.Back: return 0x2A;
            case Keys.Tab: return 0x2B;
            case Keys.Space: return 0x2C;
            case Keys.OemMinus: return 0x2D;
            case Keys.Oemplus: return 0x2E;
            case Keys.OemOpenBrackets: return 0x2F;
            case Keys.OemCloseBrackets: return 0x30;
            case Keys.OemPipe: case Keys.OemBackslash: return 0x31;
            case Keys.OemSemicolon: return 0x33;
            case Keys.OemQuotes: return 0x34;
            case Keys.Oemtilde: return 0x35;
            case Keys.Oemcomma: return 0x36;
            case Keys.OemPeriod: return 0x37;
            case Keys.OemQuestion: return 0x38;
            case Keys.PrintScreen: return 0x46;
            case Keys.Scroll: return 0x47;
            case Keys.Pause: return 0x48;
            case Keys.Insert: return 0x49;
            case Keys.Home: return 0x4A;
            case Keys.PageUp: return 0x4B;
            case Keys.Delete: return 0x4C;
            case Keys.End: return 0x4D;
            case Keys.PageDown: return 0x4E;
            case Keys.Right: return 0x4F;
            case Keys.Left: return 0x50;
            case Keys.Down: return 0x51;
            case Keys.Up: return 0x52;
            case Keys.Apps: return 0x65;
            case Keys.Divide: return 0x54;
            case Keys.Multiply: return 0x55;
            case Keys.Subtract: return 0x56;
            case Keys.Add: return 0x57;
            case Keys.VolumeMute: return 0x7F;
            case Keys.VolumeUp: return 0x80;
            case Keys.VolumeDown: return 0x81;
            }
            return 0;
        }
    }
}

namespace ArbiMouseHelper
{
    // the SMK's BANNER metal knob (firmware/arbi_midi/am_knob.c draw_knob_banner: the 270 degree arc in the knob's colour,
    // the track black, the ridged skirt lit from above, the brushed cap with its cross-shaped sheen, the dark pointer),
    // the same maths per pixel at any size: the PATCH tab's knobs look as on the SMK. Kept once drawn (Get)
    static class SmkKnob
    {
        // the arcs' colours (am_knob.c BK_COL): K1 / K5 red, K2 / K6 orange, K3 / K7 green, K4 / K8 blue; an empty knob grey
        public static readonly Color[] COL = { Color.FromArgb(255, 30, 30), Color.FromArgb(255, 150, 0), Color.FromArgb(40, 230, 80),
                                               Color.FromArgb(0, 180, 255) };
        public static readonly Color DIM = Color.FromArgb(110, 110, 116);
        static readonly Dictionary<string, Bitmap> made = new Dictionary<string, Bitmap>();
        static double Cov(double edge, double d, double s)       // how much of a pixel at d (1/16 SMK px) is inside edge
        {
            double v = (edge - d) * s / 16 + 0.5;
            return v < 0 ? 0 : v > 1 ? 1 : v;
        }
        static Color Mix(Color a, Color b, double k)
        {
            return Color.FromArgb((int)(a.R + (b.R - a.R) * k + 0.5), (int)(a.G + (b.G - a.G) * k + 0.5), (int)(a.B + (b.B - a.B) * k + 0.5));
        }
        public static Bitmap Get(double rOut, int ratio, bool endless, Color kc, Color bg)
        {
            string key = rOut + "/" + ratio + "/" + endless + "/" + kc.ToArgb() + "/" + bg.ToArgb();
            Bitmap b;
            if (!made.TryGetValue(key, out b)) made[key] = b = Make(rOut, ratio, endless, kc, bg);
            return b;
        }
        // rOut: the arc's outer radius in px (the SMK's: 25); ratio 0..1000 the value (-1: none; nothing lit at 0);
        // endless: the arc lit only round the pointer (+-20 degrees), the pointer the needle
        public static Bitmap Make(double rOut, int ratio, bool endless, Color kc, Color bg)
        {
            int n = (int)Math.Ceiling(2 * rOut) + 4;
            double c0 = n / 2.0, s = rOut / 25.0;
            int r0 = ratio < 0 ? 0 : Math.Min(ratio, 1000);
            int fill = ratio <= 0 ? -1 : r0 * 4320 / 1000;             // the arc's lit part, degrees x 16
            if (fill >= 0 && fill < 64) fill = 64;                     // (above 0: 4 degrees at least)
            double pa = 135 + r0 * 270 / 1000.0, pc = (pa - 135) * 16;    // the pointer, degrees (135: the lower left)
            double pux = Math.Cos(pa * Math.PI / 180), puy = Math.Sin(pa * Math.PI / 180);
            Bitmap bm = new Bitmap(n, n);
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++) {
                    double dx = (x + 0.5 - c0) / s * 16, dy = (y + 0.5 - c0) / s * 16, d2 = dx * dx + dy * dy, d = Math.Sqrt(d2);
                    Color px = bg;
                    double a = Math.Atan2(dy, dx) * 180 / Math.PI * 16;   // clockwise from +x (y down), degrees x 16
                    if (a < 0) a += 5760;
                    double k = Cov(400, d, s) - Cov(304, d, s);           // the arc's ring: 25 .. 19 px
                    if (k > 0) {
                        double pos = (a - 2160 + 5760) % 5760;            // from its start, 135 degrees
                        if (pos <= 4320)
                            px = Mix(px, (endless ? pos >= pc - 320 && pos <= pc + 320 : pos <= fill) ? kc : Color.Black, k);
                    }
                    double m = Cov(288, d, s);                            // the knob: 18 px, its cap 12.5
                    if (m > 0) {
                        double g, lit = d > 0 ? -dy * 64 / d : 0;
                        if (d > 200) {                                    // the skirt: ridges, lit from above
                            g = 52 + lit * 30 / 64 + ((((int)(a * 48 / 5760)) & 1) != 0 ? (lit > 0 ? 18 : 6) : 0);
                            if (d > 288 - 24) g = g * 6 / 10;
                        } else {                                          // the cap: brushed, the cross-shaped sheen
                            double q = d2 > 0 ? 2 * dx * dy / (d2 / 64 + 1) : 0;
                            g = 150 + 70 * (q * q / 64) / 64 - 25 * d / 200;
                            if (d > 200 - 16) g = g * 3 / 4 + (dy < 0 ? 40 : 0);
                        }
                        g = g < 0 ? 0 : g > 245 ? 245 : g;
                        double pd = Math.Abs(dx * puy - dy * pux), along = dx * pux + dy * puy;   // the pointer
                        if (along > 288 * 0.15 && along < 288 * 0.8 && pd < 29)
                            g = g * (pd < 13 ? 0 : pd - 13) / 16 + (pd < 13 ? 10 : 10 * (29 - pd) / 16);
                        px = Mix(px, Color.FromArgb((int)g, (int)g, Math.Min(255, (int)g + 6)), m);
                    }
                    bm.SetPixel(x, y, px);
                }
            return bm;
        }
    }
}
