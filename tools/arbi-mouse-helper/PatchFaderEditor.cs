// SPDX-License-Identifier: GPL-3.0-only
// (faders) the PATCH PAGES editor's faders and pitch bend: the 4 fader tiles right of the knobs and pads (PSelKind 2),
// the PITCH BEND slot beside the SUSTAIN PEDAL (PSelKind 3), their inspector, the library's SYSTEM and FADERS + BEND
// groups (dragged onto a fader / the bend; the MUTE pads onto a pad). ALL PAGES: a fader / the bend set for every page
// that has none of its own (a page's own wins); the inspector's ALL PAGES box moves it between the page and ALL PAGES.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    partial class EditorForm
    {
        FaderCol fcol;
        Button pbend;
        Panel pfi;
        CheckBox fall;
        TextBox ftitle;
        ComboBox fact, fport, fvol, fapp, fplug, fbtn, faxis;
        CheckBox fsnap;
        NumericUpDown fch, fcc, flo, fhi, fspeed;
        KeyCatch fup, fdn;
        Button fref;
        Label lftitle, lfact, lfport, lfch, lfcc, lflo, lfhi, lfvol, lfapp, lfplug, lfspeed, lfbtn, lfaxis, lfup, lfdn, fnote;
        bool fAll;                                                 // the inspector edits ALL PAGES' slot

        static string KindName(int k) { return k == 0 ? "pad" : k == 1 ? "knob" : k == 2 ? "fader" : "pitch bend slot"; }
        static readonly Color[] FCOL = { Color.FromArgb(255, 70, 70), Color.FromArgb(255, 200, 0), Color.FromArgb(60, 220, 90), Color.FromArgb(0, 170, 255) };

        void BuildFaders(int by)
        {
            fcol = new FaderCol(this);
            fcol.SetBounds(PMX + 608, 22, PMW - 608, PatchGrid.CardStyle != 0 ? 270 : 350);

            ppan.Controls.Add(fcol);
            pbend = B(ppan, "PITCH BEND", PMX + 378, by, 222, 26, delegate { PSelect(3, 0); });

            pbend.TextAlign = ContentAlignment.MiddleLeft;
            pbend.AllowDrop = true;
            pbend.DragOver += delegate(object s, DragEventArgs e) {
                PAction a = e.Data.GetData(typeof(PAction)) as PAction;
                e.Effect = a != null && a.Kind == 3 ? DragDropEffects.Copy : DragDropEffects.None;
            };
            pbend.DragDrop += delegate(object s, DragEventArgs e) {
                PAction a = e.Data.GetData(typeof(PAction)) as PAction;
                if (a != null && a.Kind == 3) PApply(3, 0, a);
            };

            pfi = new Panel();
            pfi.BackColor = PANEL;
            pfi.SetBounds(0, 66, 416, 570);
            pinsp.Controls.Add(pfi);
            fall = Chk(pfi, "ALL PAGES  (every page without its own)");
            fall.SetBounds(14, 0, 380, 24);
            fall.CheckedChanged += delegate { if (!loading) FAllChanged(); };
            lftitle = L(pfi, "TITLE  (6: A-Z 0-9)", 14, 30, 120, DIM, 8.5f, false);
            ftitle = T(pfi, 14, 50, 110);
            ftitle.MaxLength = PP.FTN;
            ftitle.CharacterCasing = CharacterCasing.Upper;
            ftitle.TextChanged += delegate { if (!loading) FSet(delegate(PFader f) { f.Title = PP.CleanFTitle(ftitle.Text); }, null); };
            lfact = L(pfi, "ACTION", 140, 30, 120, DIM, 8.5f, false);
            fact = C(pfi, 140, 50, 262);
            fact.SelectedIndexChanged += delegate {
                if (loading) return;
                int t = fact.SelectedIndex;
                FSet(delegate(PFader f) { if (f.T != t) FDefaults(f, t); }, delegate(PBend b) { b.T = t; });
                FRefill();
            };
            lfport = L(pfi, "PORT", 14, 86, 120, DIM, 8.5f, false);
            fport = C(pfi, 14, 106, 130);
            fport.Items.AddRange(PP.PORTS);
            fport.SelectedIndexChanged += delegate { if (!loading) FSet(delegate(PFader f) { f.Port = fport.SelectedIndex; }, null); };
            lfch = L(pfi, "CH", 156, 86, 60, DIM, 8.5f, false);
            fch = N(pfi, 156, 106, 60);
            fch.ValueChanged += delegate { if (!loading) FSet(delegate(PFader f) { f.Ch = (int)fch.Value - 1; }, null); };
            lfcc = L(pfi, "CC", 228, 86, 60, DIM, 8.5f, false);
            fcc = N(pfi, 228, 106, 64);
            fcc.ValueChanged += delegate { if (!loading) FSet(delegate(PFader f) { f.A = (int)fcc.Value; }, null); };
            lflo = L(pfi, "AT THE BOTTOM", 14, 142, 110, DIM, 8.5f, false);
            flo = N(pfi, 14, 162, 64);
            flo.ValueChanged += delegate { if (!loading) FSet(delegate(PFader f) { f.B = (int)flo.Value; }, null); };
            lfhi = L(pfi, "AT THE TOP", 140, 142, 110, DIM, 8.5f, false);
            fhi = N(pfi, 140, 162, 64);
            fhi.ValueChanged += delegate { if (!loading) FSet(delegate(PFader f) { f.C = (int)fhi.Value; }, null); };
            lfvol = L(pfi, "WHAT IT SETS", 14, 86, 160, DIM, 8.5f, false);
            fvol = C(pfi, 14, 106, 260);
            fvol.Items.AddRange(PP.FV_NAMES);
            fvol.SelectedIndexChanged += delegate {
                if (loading) return;
                FSet(delegate(PFader f) { f.A = fvol.SelectedIndex; }, null);
                FRefill();
            };
            lfapp = L(pfi, "THE APP  (its exe: kept when it restarts)", 14, 142, 300, DIM, 8.5f, false);
            fapp = C(pfi, 14, 162, 230);
            fapp.DropDownStyle = ComboBoxStyle.DropDown;
            fapp.DrawMode = DrawMode.Normal;
            fapp.TextChanged += delegate { if (!loading) FSet(delegate(PFader f) { f.App = (fapp.Text ?? "").Trim(); }, null); };
            fref = B(pfi, "↻  PLAYING NOW", 252, 161, 150, 26, delegate { FApps(); fapp.DroppedDown = true; });
            lfplug = L(pfi, "PLUGIN ACTION  (its value 0..127 as SET)", 14, 86, 300, DIM, 8.5f, false);
            fplug = C(pfi, 14, 106, 388);
            fplug.SelectedIndexChanged += delegate {
                if (loading || fplug.SelectedIndex < 0) return;
                string[] id = ((string)fplug.SelectedItem).Split(new[] { " / " }, StringSplitOptions.None);
                if (id.Length == 2) FSet(delegate(PFader f) { f.Plugin = id[0]; f.Action = id[1]; }, null);
            };
            lfspeed = L(pfi, "SPEED  (1-16)", 14, 86, 100, DIM, 8.5f, false);
            fspeed = N(pfi, 14, 106, 64);
            fspeed.ValueChanged += delegate { if (!loading) FSet(null, delegate(PBend b) { b.Speed = (int)fspeed.Value; }); };
            lfbtn = L(pfi, "BUTTON", 110, 86, 100, DIM, 8.5f, false);
            fbtn = C(pfi, 110, 106, 130);
            fbtn.Items.AddRange(PP.BEND_BTNS);
            fbtn.SelectedIndexChanged += delegate {
                if (!loading) FSet(null, delegate(PBend b) { int s = fbtn.SelectedIndex; b.Btn = s == 1 ? 2 : s == 2 ? 4 : s == 3 ? 0 : 1; });
            };
            fsnap = Chk(pfi, "SNAP BACK  (after 300 ms at the centre)");
            fsnap.SetBounds(14, 142, 390, 24);
            fsnap.CheckedChanged += delegate { if (!loading) FSet(null, delegate(PBend b) { b.NoSnap = !fsnap.Checked; }); };
            lfaxis = L(pfi, "SCROLLS", 110, 86, 100, DIM, 8.5f, false);
            faxis = C(pfi, 110, 106, 160);
            faxis.Items.AddRange(new object[] { "UP / DOWN", "LEFT / RIGHT" });
            faxis.SelectedIndexChanged += delegate { if (!loading) FSet(null, delegate(PBend b) { b.Axis = faxis.SelectedIndex; }); };
            lfup = L(pfi, "BENT UP: THE SHORTCUT", 14, 142, 300, DIM, 8.5f, false);
            fup = FKey(162, delegate(int m, int k) { FSet(null, delegate(PBend b) { b.UpMods = m; b.UpKey = k; }); });
            lfdn = L(pfi, "BENT DOWN: THE SHORTCUT", 14, 198, 300, DIM, 8.5f, false);
            fdn = FKey(218, delegate(int m, int k) { FSet(null, delegate(PBend b) { b.DnMods = m; b.DnKey = k; }); });
            fnote = L(pfi, "", 14, 262, 390, DIM, 8.5f, false);
            fnote.Height = 150;
        }
        KeyCatch FKey(int y, Action<int, int> got)
        {
            KeyCatch k = new KeyCatch();
            k.BackColor = KEY;
            k.ForeColor = TXT;
            k.BorderStyle = BorderStyle.FixedSingle;
            k.Font = new Font("Segoe UI", 10f);
            k.SetBounds(14, y, 388, 24);
            k.Got = delegate(int m, int u) { if (!loading) got(m, u); };
            pfi.Controls.Add(k);
            return k;
        }
        static void FDefaults(PFader f, int t)
        {
            string title = f.Title;
            PFader d = new PFader();
            d.T = t;
            if (t == PP.FT_CC) d.A = 7;
            d.Title = title;
            d.Col = f.Col;
            f.T = d.T; f.A = d.A; f.B = d.B; f.C = d.C; f.Ch = d.Ch; f.Port = d.Port; f.App = ""; f.Plugin = ""; f.Action = "";
        }
        // the slot the inspector edits: the page's own, or ALL PAGES' (the page has none of its own, ALL PAGES has one)
        int FSetOf() { return fAll ? PP.ALL : PPage; }
        void FSet(Action<PFader> fader, Action<PBend> bend)
        {
            if (PSelIdx < 0) return;
            if (PSelKind == 2) { if (fader != null) fader(PW().Fader[FSetOf(), PSelIdx]); }
            else if (PSelKind == 3) { if (bend != null) bend(PW().Bend[FSetOf()]); }
            else return;
            ppdoes.Text = FDoes();
            PDirty();
        }
        string FDoes()
        {
            bool all;
            if (PSelKind == 2) {
                PFader f = PW().FaderOn(PPage, PSelIdx, out all);
                return f.Used ? f.Describe() + (all ? "   (ALL PAGES)" : "") : "Nothing set: the fader sends its FADER BANK CC as on the other pages.";
            }
            PBend b = PW().BendOn(PPage, out all);
            return b.Used ? b.Describe() + (all ? "   (ALL PAGES)" : "") : "Nothing set: pitch bend as on the other pages.";
        }
        void FAllChanged()
        {
            PatchBook w = PW();
            if (PSelKind == 2) {
                PFader own = w.Fader[PPage, PSelIdx];
                if (fall.Checked) { w.Fader[PP.ALL, PSelIdx] = own.Clone(); w.Fader[PPage, PSelIdx] = new PFader(); }
                else w.Fader[PPage, PSelIdx] = w.Fader[PP.ALL, PSelIdx].Clone();   // (ALL PAGES kept for the other pages)
            } else {
                if (fall.Checked) { w.Bend[PP.ALL] = w.Bend[PPage].Clone(); w.Bend[PPage] = new PBend(); }
                else w.Bend[PPage] = w.Bend[PP.ALL].Clone();
            }
            fAll = fall.Checked;
            PDirty();
            FRefill();
        }
        void FClear(int kind, int i)
        {
            PatchBook w = PW();
            bool all;
            if (kind == 2) { w.FaderOn(PPage, i, out all); w.Fader[all ? PP.ALL : PPage, i] = new PFader(); }
            else { w.BendOn(PPage, out all); w.Bend[all ? PP.ALL : PPage] = new PBend(); }
            PEdited(kind, i, all ? "Cleared (ALL PAGES) " : "Cleared ");
        }
        void FApps()
        {
            string keep = fapp.Text;
            fapp.Items.Clear();
            foreach (string a in h.Audio.Apps()) fapp.Items.Add(a);
            fapp.Text = keep;
        }
        // the panel for the fader / the bend selected
        void FRefill0()
        {
            bool was = loading;
            loading = true;
            foreach (Control c in pinsp.Controls) c.Visible = false;
            pphead.Visible = ppdoes.Visible = pfi.Visible = true;
            foreach (Control c in pfi.Controls) c.Visible = false;
            PatchBook w = PW();
            bool fad = PSelKind == 2;
            if (fad) w.FaderOn(PPage, PSelIdx, out fAll); else w.BendOn(PPage, out fAll);
            pphead.Text = "PATCH " + (PPage + 1) + "  ·  " + (fad ? "FADER " + (PSelIdx + 1) : "PITCH BEND");
            ppdoes.Text = FDoes();
            fall.Visible = true;
            fall.Checked = fAll;
            fall.Text = fAll ? "ALL PAGES  (this page has none of its own: untick to give it one)"
                             : "ALL PAGES  (tick: this becomes every page's without its own)";
            Place(lfact, fact, fad ? 140 : 14, 30);
            fact.Items.Clear();
            string note;
            if (fad) {
                PFader f = w.Fader[FSetOf(), PSelIdx];
                Place(lftitle, ftitle, 14, 30);
                ftitle.Text = f.Title;
                fact.Items.AddRange(PP.FT_NAMES);
                fact.Tag = new[] { "none", "cc", "volume", "plugin" };
                fact.SelectedIndex = Math.Min(f.T, PP.FT_LAST);
                note = "On the SMK, on this PATCH page the fader does this (not set: the FADER BANK's CC). " +
                       "Soft takeover: after a page change it takes over when it reaches the value (the strip shows PICK UP).";
                if (f.T == PP.FT_CC) {
                    Place(lfport, fport, 14, 86); Place(lfch, fch, 156, 86); Place(lfcc, fcc, 228, 86);
                    Place(lflo, flo, 14, 142); Place(lfhi, fhi, 140, 142);
                    fport.SelectedIndex = Math.Min(2, f.Port);
                    Num(fch, 1, 16, f.Ch + 1); Num(fcc, 0, 127, f.A); Num(flo, 0, 127, f.B); Num(fhi, 0, 127, f.C);
                    note += "\nThe range: the CC's value at the bottom and at the top (top below bottom: reversed).";
                } else if (f.T == PP.FT_VOL) {
                    Place(lfvol, fvol, 14, 86);
                    fvol.SelectedIndex = f.A & 3;
                    if (f.A == PP.FV_APP) {
                        Place(lfapp, fapp, 14, 142);
                        fref.Visible = true;
                        fapp.Text = f.App;
                    }
                    note += "\nThe Deck sets the Windows level (the Sound mixer's). Changed in Windows: the SMK's fader " +
                            "takes over again when it reaches it." + (f.A == PP.FV_FOCUS ? "\nFOCUSED APP: the program in front." : "");
                } else if (f.T == PP.FT_ACTION) {
                    Place(lfplug, fplug, 14, 86);
                    fplug.Items.Clear();
                    foreach (V2Action a in h.V2Actions) {
                        string id = a.Plugin + " / " + a.Action;
                        if (!fplug.Items.Contains(id)) fplug.Items.Add(id);
                    }
                    string cur = f.Plugin + " / " + f.Action;
                    if (f.Plugin.Length > 0 && !fplug.Items.Contains(cur)) fplug.Items.Add(cur);
                    fplug.SelectedItem = f.Plugin.Length > 0 ? cur : null;
                    note += "\nThe plugin gets SET with the fader's value (0..127).";
                }
            } else {
                PBend b = w.Bend[FSetOf()];
                fact.Items.AddRange(PP.BT_NAMES);
                fact.Tag = new[] { "bend", "drag", "mouse", "key" };
                fact.SelectedIndex = Math.Min(b.T, PP.BT_LAST);
                note = "On the SMK, on this PATCH page the pitch bend wheel does this (PITCH BEND: as on the other pages).";
                if (b.T != PP.BT_PITCH) { Place(lfspeed, fspeed, 14, 86); Num(fspeed, 1, 16, b.Speed); }
                if (b.T == PP.BT_DRAG) {
                    Place(lfbtn, fbtn, 94, 86);
                    fbtn.Width = 170;
                    fbtn.SelectedIndex = b.Btn == 2 ? 1 : b.Btn == 4 ? 2 : b.Btn == 0 ? 3 : 0;
                    lfaxis.Text = "DIRECTION";
                    Place(lfaxis, faxis, 276, 86);
                    faxis.Width = 126;
                    faxis.SelectedIndex = b.Axis & 1;
                    fsnap.Visible = true;
                    fsnap.Checked = !b.NoSnap;
                    note += "\nOff the centre: the button down where the pointer is (NONE: no button, the pointer only moved), " +
                            "moved up / down or left / right (bent up: up / right), faster the further it is bent. " +
                            (b.NoSnap ? "Back at the centre: the button up, the pointer left where it is."
                                      : "Back at the centre for 300 ms: the button up, the pointer back where it started.") +
                            " (The Deck does it: it needs the Deck running.)";
                } else if (b.T == PP.BT_WHEEL) {
                    lfaxis.Text = "SCROLLS";
                    Place(lfaxis, faxis, 110, 86);
                    faxis.Width = 160;
                    faxis.SelectedIndex = b.Axis & 1;
                    note += "\nThe mouse wheel turns while it is bent, faster the further it is bent (up: up / right).";
                } else if (b.T == PP.BT_JOG) {
                    lfup.Visible = fup.Visible = lfdn.Visible = fdn.Visible = true;
                    fup.Show(b.UpMods, b.UpKey);
                    fdn.Show(b.DnMods, b.DnKey);
                    note += "\nA jog wheel: the shortcut tapped while it is bent, faster the further it is bent (RIGHT / " +
                            "LEFT arrows: frame by frame in most editors).";
                }
            }
            fnote.Visible = true;
            fnote.Text = note;
            loading = was;
        }
        // an action from the library onto a fader / the bend (a MUTE pad: onto a pad)
        void FApply(int kind, int i, PAction a)
        {
            PSelect(kind, i);
            PatchBook w = PW();
            if (kind == 0) {                                       // a MUTE pad: an OPEN APP pad, its app sys:mute:..
                if (a.App == Helper.MUTE + "app:") {
                    FPickApp(delegate(string exe) {
                        PPad d = w.Pad[PPage, i];
                        PDefaults(d, PP.PK_APP);
                        d.App = Helper.MUTE + "app:" + exe;
                        d.Title = PP.CleanTitle("MUTE " + Path.GetFileNameWithoutExtension(exe)).ToUpperInvariant();
                        PEdited(0, i, a.Name + " on ");
                    });
                    return;
                }
                PPad p = w.Pad[PPage, i];
                PDefaults(p, PP.PK_APP);
                p.App = a.App;
                p.Title = PP.CleanTitle(Helper.MuteName(a.App));
                PEdited(0, i, a.Name + " on ");
                return;
            }
            if (kind == 2) {                                       // (the page's own: it wins over ALL PAGES)
                PFader f = w.Fader[PPage, i];
                FDefaults(f, a.T);
                if (a.T == PP.FT_VOL) f.A = a.Sub;
                if (a.T == PP.FT_VOL && a.Sub == PP.FV_APP) {
                    FPickApp(delegate(string exe) { w.Fader[PPage, i].App = exe; PEdited(2, i, a.Name + " (" + exe + ") on "); });
                }
            } else {
                PBend b = w.Bend[PPage];
                b.T = a.T;
                if (a.T == PP.BT_DRAG) {                           // (the library's presets: Sub 1 across, 2 no snap, 4 no button)
                    b.Axis = (a.Sub & 1) != 0 ? 1 : 0;
                    b.NoSnap = (a.Sub & 2) != 0;
                    if ((a.Sub & 4) != 0) b.Btn = 0; else if (b.Btn == 0) b.Btn = 1;
                }
            }
            PEdited(kind, i, a.Name + " on ");
        }
        // the programs playing now, as a menu at the pointer (none: said)
        void FPickApp(Action<string> got)
        {
            List<string> apps = h.Audio.Apps();
            if (apps.Count == 0) { status.Text = "Nothing is playing now: start the app's sound, then pick it in THE APP."; return; }
            ContextMenuStrip m = new ContextMenuStrip();
            foreach (string x in apps) {
                string e = x;
                m.Items.Add(e, null, delegate { got(e); });
            }
            m.Closed += delegate { BeginInvoke((MethodInvoker)delegate { m.Dispose(); }); };
            m.Show(Cursor.Position);
        }
        // the library's SYSTEM and FADERS + BEND items
        void FActions(TreeNode g, int gi, string q)
        {
            string grp = PGROUPS[gi, 0];
            List<PAction> l = new List<PAction>();
            if (grp == "SYSTEM") {
                for (int v = 0; v < 4; v++) l.Add(new PAction(2, PP.FT_VOL, PP.FV_NAMES[v]) { Group = gi, Sub = v });
                l.Add(new PAction(0, PP.PK_APP, "MUTE MASTER") { Group = gi, App = Helper.MUTE + "master" });
                l.Add(new PAction(0, PP.PK_APP, "MUTE MIC") { Group = gi, App = Helper.MUTE + "mic" });
                l.Add(new PAction(0, PP.PK_APP, "MUTE APP") { Group = gi, App = Helper.MUTE + "app:" });
                l.Add(new PAction(0, PP.PK_APP, "MUTE FOCUSED APP") { Group = gi, App = Helper.MUTE + "focus" });
            } else if (grp == "FADERS + BEND") {
                l.Add(new PAction(2, PP.FT_CC, "MIDI CC FADER") { Group = gi });
                l.Add(new PAction(2, PP.FT_ACTION, "PLUGIN ACTION FADER") { Group = gi });
                l.Add(new PAction(3, PP.BT_DRAG, "BEND: MOUSE DRAG SNAP VERTICAL") { Group = gi, Sub = 0 });
                l.Add(new PAction(3, PP.BT_DRAG, "BEND: MOUSE DRAG SNAP HORIZONTAL") { Group = gi, Sub = 1 });
                l.Add(new PAction(3, PP.BT_DRAG, "BEND: MOUSE DRAG VERTICAL") { Group = gi, Sub = 2 });
                l.Add(new PAction(3, PP.BT_DRAG, "BEND: MOUSE DRAG HORIZONTAL") { Group = gi, Sub = 3 });
                l.Add(new PAction(3, PP.BT_DRAG, "BEND: MOUSE MOVE VERTICAL") { Group = gi, Sub = 6 });
                l.Add(new PAction(3, PP.BT_DRAG, "BEND: MOUSE MOVE HORIZONTAL") { Group = gi, Sub = 7 });
                l.Add(new PAction(3, PP.BT_WHEEL, "BEND: MOUSE WHEEL") { Group = gi });
                l.Add(new PAction(3, PP.BT_JOG, "BEND: JOG WHEEL") { Group = gi });
                l.Add(new PAction(3, PP.BT_PITCH, "BEND: PITCH BEND") { Group = gi });
            }
            foreach (PAction a in l) {
                if (q.Length > 0 && a.Name.IndexOf(q, StringComparison.Ordinal) < 0 && grp.IndexOf(q, StringComparison.Ordinal) < 0 &&
                    !(q == "FADER" && a.Kind == 2) && !(q == "VOLUME" && a.Kind == 2)) continue;
                TreeNode n = g.Nodes.Add(a.Name);
                n.Tag = a;
            }
        }
        void FBendText()
        {
            if (pbend == null) return;
            bool all;
            PBend b = PW().BendOn(PPage, out all);
            pbend.Text = "PITCH BEND:  " + (b.Used ? (b.T == PP.BT_DRAG ? b.DragName() : PP.BT_NAMES[b.T].Split(' ')[0] + (b.T == PP.BT_JOG ? " JOG" : "")) +

                                                   (all ? "  (ALL)" : "") : "PITCH (not set)");
            pbend.BackColor = PSelKind == 3 ? Color.FromArgb(150, 20, 26) : KEY;
            pbend.ForeColor = b.Used ? TXT : DIM;
            if (fcol != null) fcol.Invalidate();
        }

        // the 4 faders, as vertical tiles: F1..F4, a fader cap, the name along the tile, ALL PAGES' marked
        class FaderCol : Control
        {
            EditorForm f;
            int hov = -1, flash = -1, libOver = -1;
            Timer flashT;
            public FaderCol(EditorForm form)
            {
                f = form;
                DoubleBuffered = true;
                BackColor = BG;
                AllowDrop = true;
            }
            Rectangle Cell(int i) { int cw = Math.Max(40, Width / 4); return new Rectangle(i * cw + 2, 20, cw - 4, Height - 24); }
            int Hit(Point p) { for (int i = 0; i < 4; i++) if (Cell(i).Contains(p)) return i; return -1; }
            public void Flash(int i)
            {
                flash = i;
                if (flashT == null) {
                    flashT = new Timer();
                    flashT.Interval = 250;
                    flashT.Tick += delegate { flashT.Stop(); flash = -1; Invalidate(); };
                }
                flashT.Stop();
                flashT.Start();
                Invalidate();
            }
            protected override void OnMouseMove(MouseEventArgs e)
            {
                int i = Hit(e.Location);
                if (i != hov) { hov = i; Invalidate(); }
            }
            protected override void OnMouseLeave(EventArgs e) { hov = -1; Invalidate(); base.OnMouseLeave(e); }
            protected override void OnMouseDown(MouseEventArgs e)
            {
                int i = Hit(e.Location);
                if (i < 0) return;
                f.PSelect(2, i);
                if (e.Button != MouseButtons.Right) return;
                ContextMenuStrip m = new ContextMenuStrip();
                bool all;
                PFader fd = f.PW().FaderOn(f.PPage, i, out all);
                ToolStripMenuItem x = new ToolStripMenuItem("Clear FADER " + (i + 1) + (all ? " (ALL PAGES)" : ""), null, delegate { f.FClear(2, i); });
                x.Enabled = fd.Used;
                m.Items.Add(x);
                m.Closed += delegate { BeginInvoke((MethodInvoker)delegate { m.Dispose(); }); };
                m.Show(this, e.Location);
            }
            protected override void OnDragOver(DragEventArgs e)
            {
                PAction a = e.Data.GetData(typeof(PAction)) as PAction;
                int i = Hit(PointToClient(new Point(e.X, e.Y)));
                bool ok = a != null && a.Kind == 2 && i >= 0;
                e.Effect = ok ? DragDropEffects.Copy : DragDropEffects.None;
                if ((ok ? i : -1) != libOver) { libOver = ok ? i : -1; Invalidate(); }
            }
            protected override void OnDragLeave(EventArgs e) { libOver = -1; Invalidate(); base.OnDragLeave(e); }
            protected override void OnDragDrop(DragEventArgs e)
            {
                PAction a = e.Data.GetData(typeof(PAction)) as PAction;
                int i = Hit(PointToClient(new Point(e.X, e.Y)));
                libOver = -1;
                if (a != null && a.Kind == 2 && i >= 0) f.PApply(2, i, a);
                Invalidate();
            }
            protected override void OnPaint(PaintEventArgs e)
            {
                Graphics g = e.Graphics;
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                g.Clear(BG);
                PatchBook b = f.PW();
                using (Font lab = new Font("Segoe UI", 7.5f, FontStyle.Bold), num = new Font("Segoe UI", 9f, FontStyle.Bold),
                            name = new Font("Segoe UI", 9.5f, FontStyle.Bold), tag = new Font("Segoe UI", 6.5f, FontStyle.Bold)) {
                    TextRenderer.DrawText(g, "FADERS", lab, new Point(0, 0), DIM);
                    for (int i = 0; i < 4; i++) {
                        Rectangle c = Cell(i);
                        bool all, sel = f.PSelKind == 2 && f.PSelIdx == i;
                        PFader fd = b.FaderOn(f.PPage, i, out all);
                        bool used = fd.Used;
                        Color col = fd.Col > 0 ? PAD_RGB[fd.Col - 1] : FCOL[i];
                        RectangleF r = new RectangleF(c.X + 0.5f, c.Y + 0.5f, c.Width - 1, c.Height - 1);
                        using (GraphicsPath p = PatchGrid.Rounded(r, 9f)) {
                            using (SolidBrush br = new SolidBrush(sel ? Color.FromArgb(58, 54, 30) : i == hov ? Color.FromArgb(52, 52, 54) : PatchGrid.KEYC))
                                g.FillPath(br, p);
                            if (used) {
                                Region old = g.Clip;
                                g.SetClip(p, CombineMode.Intersect);
                                using (SolidBrush cb = new SolidBrush(col)) g.FillRectangle(cb, r.X, r.Y, r.Width, 4);
                                g.Clip = old;
                            }
                            using (Pen pe = new Pen(sel ? PatchGrid.YEL : i == hov ? Color.FromArgb(120, 120, 126) : PatchGrid.KEYEDGE, sel ? 3f : 1f))
                                g.DrawPath(pe, p);
                            if (flash == i) using (SolidBrush fb = new SolidBrush(Color.FromArgb(120, 255, 255, 255))) g.FillPath(fb, p);
                            if (libOver == i) using (Pen pe = new Pen(Color.FromArgb(0, 200, 255), 3)) g.DrawPath(pe, p);
                        }
                        TextRenderer.DrawText(g, "F" + (i + 1), num, new Rectangle(c.X, c.Y + 6, c.Width, 16), used ? Color.White : DIM,
                                              TextFormatFlags.HorizontalCenter);
                        if (all && used)
                            TextRenderer.DrawText(g, "ALL", tag, new Rectangle(c.X, c.Y + 22, c.Width, 12), PatchGrid.YEL, TextFormatFlags.HorizontalCenter);
                        float tx = c.X + c.Width / 2f, t0 = c.Y + 40, t1 = c.Bottom - 12;   // the track, the cap at 2 / 3
                        using (Pen tp = new Pen(used ? Color.FromArgb(90, 90, 96) : Color.FromArgb(60, 60, 64), 3f)) g.DrawLine(tp, tx, t0, tx, t1);
                        float cy = t0 + (t1 - t0) / 3f;
                        using (SolidBrush cb = new SolidBrush(used ? col : Color.FromArgb(80, 80, 86)))
                        using (GraphicsPath cp = PatchGrid.Rounded(new RectangleF(c.X + 6, cy - 7, c.Width - 12, 14), 3f)) g.FillPath(cb, cp);
                        string n = fd.Title.Length > 0 ? fd.Title : used ? fd.Short() : "NOT SET";
                        GraphicsState st = g.Save();
                        g.TranslateTransform(tx, t1 - 4);
                        g.RotateTransform(-90f);
                        using (SolidBrush tb = new SolidBrush(used ? Color.White : DIM))
                        using (StringFormat sf = new StringFormat { LineAlignment = StringAlignment.Center, Trimming = StringTrimming.EllipsisCharacter,
                                                                    FormatFlags = StringFormatFlags.NoWrap })
                            g.DrawString(n, name, tb, new RectangleF(0, -9, (t1 - 4) - (cy + 12), 18), sf);
                        g.Restore(st);
                    }
                }
            }
        }
    }
}
