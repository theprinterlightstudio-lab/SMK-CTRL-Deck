// SPDX-License-Identifier: GPL-3.0-only
// SMK CTRL Deck (v13): the SMK's GLOBAL tabs MODES / ZONES / CALIBRATE in the GLOBAL tab's sections (MODES + ZONES,
// CALIBRATE). The link: MODES (PC -> SMK) / MODES_UP (SMK -> PC), am_hid.h; CTRL_GET bit 3 asks for it.
//   [0] 1  [1] OMNI  [2] SPLIT  [3] split key  [4] swing  [5] KEYS CH FROM  [6] wheels calibrated (bits)  [7] dead band
//   [8..9] the channels on (the pads)  [10..25] LOW - 1  [26..41] 127 - HIGH  [42..43] RESCALE  [44..53] (up) the wheels
//   as measured (bend low, centre, high; mod rest, full; 16-bit LE)
using System;
using System.Drawing;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    static class Modes
    {
        public const byte SET = 0x97, UP = 0x44, N = 54;
        public static readonly string[] OMNI = { "OFF", "1-4", "5-8", "9-12", "13-16", "1-8", "9-16" };
        public static readonly string[] SPLIT = { "OFF", "SINGLE (ch 1 / 2)", "4 CH (1-4 / 5-8)" };
        public static readonly string[] CHFROM = { "SMK (on the fly)", "HOST (this app)" };
        public const int SWING_MAX = 25, DEAD_MAX = 40, DEAD_DEF = 8, KEYS = 37;
        public static int Lo(byte[] m, int c) { return 1 + m[10 + c]; }
        public static int Hi(byte[] m, int c) { return 127 - m[26 + c]; }
        public static bool On(byte[] m, int c) { return ((m[8] | m[9] << 8) >> c & 1) != 0; }
        public static bool Sc(byte[] m, int c) { return ((m[42] | m[43] << 8) >> c & 1) != 0; }
        public static int W(byte[] m, int i) { return m[44 + 2 * i] | m[45 + 2 * i] << 8; }
        public static string KeyName(int k) { return KeyBed.NoteName(KeyBed.BASE + k); }
        public static bool Valid(byte[] m)
        {
            if (m.Length != N || m[0] != 1 || m[1] >= OMNI.Length || m[2] >= SPLIT.Length || m[3] >= KEYS || m[4] > SWING_MAX ||
                m[5] > 1 || m[7] > DEAD_MAX || (m[1] != 0 && m[2] != 0)) return false;
            for (int c = 0; c < 16; c++) if (m[10 + c] + m[26 + c] > 126) return false;
            return true;
        }
    }

    partial class Helper
    {
        public byte[] Md;                                          // (v13) MODES_UP as the SMK has it; null: not sent
        byte[] awaitMd;
        public bool SendModes(byte[] md)
        {
            lock (this) {
                if (!Online || Md == null) return false;
                awaitMd = (byte[])md.Clone();
                byte[] a = new byte[Modes.N - 10];                 // (the measured wheels: the SMK's alone, not sent)
                Array.Copy(md, a, a.Length);
                Send(Proto.Msg(Modes.SET, seq++, a));
                return true;
            }
        }
        void ModesUp(byte[] m)
        {
            byte[] md = new byte[Modes.N];
            Array.Copy(m, 2, md, 0, Modes.N);
            if (!Modes.Valid(md)) return;
            if (awaitMd != null) {
                for (int i = 0; i < Modes.N - 10; i++)
                    if (awaitMd[i] != md[i]) { Refused.Add("MODES / ZONES"); break; }
                awaitMd = null;
            }
            Md = md;
            if (MidiChanged != null) MidiChanged();
        }
    }

    partial class EditorForm
    {
        Panel gmodes, gcal;
        ComboBox momni, msplit, mspkey, mchfrom;
        NumericUpDown mswing, mdead;
        CheckBox[] zon = new CheckBox[16], zsc = new CheckBox[16];
        NumericUpDown[] zlo = new NumericUpDown[16], zhi = new NumericUpDown[16];
        Label mdnote, cstat, calnote;
        Button cauto;
        byte[] stagedMd;
        byte[] EffMd() { return stagedMd ?? h.Md; }

        void BuildModesSections()
        {
            gsec[2] = ListButton(gp, "MODES + ZONES", 84, delegate { ShowSec(2); });
            gsec[3] = ListButton(gp, "CALIBRATE", 116, delegate { ShowSec(3); });

            gmodes = new Panel();
            gmodes.BackColor = PANEL;
            gmodes.SetBounds(184, 0, 780, 640);
            gp.Controls.Add(gmodes);
            L(gmodes, "MODES + ZONES   (the SMK: GLOBAL page, OCT+ to MODES / ZONES)", 16, 12, 740, TXT, 14f, true);
            L(gmodes, "OMNI", 16, 54, 150, DIM, 8.5f, true);
            L(gmodes, "SPLIT", 176, 54, 170, DIM, 8.5f, true);
            L(gmodes, "SPLIT KEY", 356, 54, 100, DIM, 8.5f, true);
            L(gmodes, "ARP SWING %", 466, 54, 100, DIM, 8.5f, true);
            L(gmodes, "KEYS CHANNEL FROM", 576, 54, 180, DIM, 8.5f, true);
            momni = C(gmodes, 16, 74, 150);
            momni.Items.AddRange(Modes.OMNI);
            msplit = C(gmodes, 176, 74, 170);
            msplit.Items.AddRange(Modes.SPLIT);
            mspkey = C(gmodes, 356, 74, 100);
            for (int k = 0; k < Modes.KEYS; k++) mspkey.Items.Add(Modes.KeyName(k));
            mswing = N(gmodes, 466, 74, 100);
            mswing.Minimum = 50; mswing.Maximum = 50 + Modes.SWING_MAX;
            mchfrom = C(gmodes, 576, 74, 180);
            mchfrom.Items.AddRange(Modes.CHFROM);
            L(gmodes, "ZONES: each channel of the layers (OMNI's group, SPLIT 4 CH's 1-8): on / off (the SMK's pads too), " +
                      "the velocities it plays (LOW..HIGH; outside: silent there), RESCALE: LOW..HIGH stretched to 1..127.",
              16, 114, 740, DIM, 8.5f, false).Height = 32;
            for (int col = 0; col < 2; col++) {
                int x = 16 + col * 380;
                L(gmodes, "CH", x, 150, 40, DIM, 8.5f, true);
                L(gmodes, "PLAYS", x + 44, 150, 60, DIM, 8.5f, true);
                L(gmodes, "VEL LOW", x + 110, 150, 80, DIM, 8.5f, true);
                L(gmodes, "VEL HIGH", x + 196, 150, 80, DIM, 8.5f, true);
                L(gmodes, "RESCALE", x + 282, 150, 80, DIM, 8.5f, true);
            }
            for (int c = 0; c < 16; c++) {
                int x = 16 + (c / 8) * 380, y = 172 + (c % 8) * 32;
                L(gmodes, (c + 1).ToString(), x, y + 4, 40, TXT, 10f, true);
                zon[c] = Check(gmodes, "", x + 56, y, 30);
                zlo[c] = N(gmodes, x + 110, y, 76);
                zlo[c].Minimum = 1; zlo[c].Maximum = 127;
                zhi[c] = N(gmodes, x + 196, y, 76);
                zhi[c].Minimum = 1; zhi[c].Maximum = 127;
                zsc[c] = Check(gmodes, "", x + 300, y, 30);
            }
            mdnote = L(gmodes, "", 16, 438, 740, DIM, 9f, false);
            mdnote.Height = 150;

            gcal = new Panel();
            gcal.BackColor = PANEL;
            gcal.SetBounds(184, 0, 780, 640);
            gp.Controls.Add(gcal);
            L(gcal, "CALIBRATE   (the SMK: GLOBAL page, OCT+ to CALIBRATE)", 16, 12, 740, TXT, 14f, true);
            L(gcal, "THE WHEELS", 16, 54, 300, DIM, 9f, true);
            cstat = L(gcal, "", 16, 78, 740, TXT, 10f, false);
            cstat.Height = 70;
            cauto = B(gcal, "Back to AUTOMATIC", 16, 152, 200, 30, delegate {
                if (loading || EffMd() == null) return;
                byte[] m = (byte[])EffMd().Clone();
                m[6] = 0;
                StageMd(m);
            });
            L(gcal, "BEND DEAD BAND  (centre steps that send 0)", 236, 158, 300, TXT, 9.5f, false);
            mdead = N(gcal, 540, 154, 80);
            mdead.Minimum = 1; mdead.Maximum = Modes.DEAD_MAX;
            calnote = L(gcal, "", 16, 200, 740, DIM, 9f, false);
            calnote.Height = 300;

            EventHandler ch = delegate { MdFromUi(); };
            momni.SelectedIndexChanged += delegate { if (!loading && momni.SelectedIndex > 0) msplit.SelectedIndex = 0; MdFromUi(); };
            msplit.SelectedIndexChanged += delegate { if (!loading && msplit.SelectedIndex > 0) momni.SelectedIndex = 0; MdFromUi(); };
            mspkey.SelectedIndexChanged += ch;
            mchfrom.SelectedIndexChanged += ch;
            mswing.ValueChanged += ch;
            mdead.ValueChanged += ch;
            for (int c = 0; c < 16; c++) {
                int cc = c;
                zon[c].CheckedChanged += ch;
                zsc[c].CheckedChanged += ch;
                zlo[c].ValueChanged += delegate { if (!loading && zlo[cc].Value > zhi[cc].Value) zhi[cc].Value = zlo[cc].Value; MdFromUi(); };
                zhi[c].ValueChanged += delegate { if (!loading && zhi[cc].Value < zlo[cc].Value) zlo[cc].Value = zhi[cc].Value; MdFromUi(); };
            }
        }
        void StageMd(byte[] m)
        {
            stagedMd = h.Md != null && MidiCtl.Same(m, h.Md) ? null : m;
            Changed();
        }
        void MdFromUi()
        {
            if (loading || EffMd() == null) return;
            byte[] m = (byte[])EffMd().Clone();
            m[1] = (byte)Math.Max(0, momni.SelectedIndex);
            m[2] = (byte)Math.Max(0, msplit.SelectedIndex);
            if (m[1] != 0) m[2] = 0;
            m[3] = (byte)Math.Max(0, mspkey.SelectedIndex);
            m[4] = (byte)(mswing.Value - 50);
            m[5] = (byte)Math.Max(0, mchfrom.SelectedIndex);
            m[7] = (byte)mdead.Value;
            int on = 0, sc = 0;
            for (int c = 0; c < 16; c++) {
                if (zon[c].Checked) on |= 1 << c;
                if (zsc[c].Checked) sc |= 1 << c;
                int lo = (int)zlo[c].Value, hi = Math.Max(lo, (int)zhi[c].Value);
                m[10 + c] = (byte)(lo - 1);
                m[26 + c] = (byte)(127 - hi);
            }
            m[8] = (byte)on; m[9] = (byte)(on >> 8);
            m[42] = (byte)sc; m[43] = (byte)(sc >> 8);
            StageMd(m);
        }
        void RefillModes()
        {
            if (gmodes == null) return;
            byte[] m = EffMd();
            bool k = m != null;
            foreach (Control c in gmodes.Controls) if (!(c is Label)) c.Enabled = k;
            cauto.Enabled = mdead.Enabled = k;
            if (k) {
                momni.SelectedIndex = m[1] % Modes.OMNI.Length;
                msplit.SelectedIndex = m[2] % Modes.SPLIT.Length;
                mspkey.SelectedIndex = m[3] % Modes.KEYS;
                mswing.Value = 50 + Math.Min((int)m[4], Modes.SWING_MAX);
                mchfrom.SelectedIndex = m[5] & 1;
                mdead.Value = Math.Max(1, Math.Min(Modes.DEAD_MAX, m[7] != 0 ? (int)m[7] : Modes.DEAD_DEF));
                for (int c = 0; c < 16; c++) {
                    zon[c].Checked = Modes.On(m, c);
                    zsc[c].Checked = Modes.Sc(m, c);
                    zlo[c].Value = Modes.Lo(m, c);
                    zhi[c].Value = Math.Max(Modes.Lo(m, c), Modes.Hi(m, c));
                }
            }
            string none = h.Online ? "This SMK firmware has no MODES / ZONES: flash v13 or later.\n\n"
                                   : "Connect the SMK: these settings live on it.\n\n";
            mdnote.Text = (k ? "" : none) +
                         "OMNI: the keys, sustain pedal, mod wheel and pitch bend play every channel of the group at once (layering); " +
                         "faders 1-4 send CC 7 volume of 4 of them (1-8 / 9-16: KNOB BANK the other 4). On the SMK: GLOBE + 72 OFF, " +
                         "73-78 the groups.\nSPLIT: GLOBE + CHORD + a key (that key and above: the upper zone; again: SINGLE > 4 CH > OFF). " +
                         "ARP and CHORD play the lower zone. OMNI and SPLIT turn each other off.\nKEYS CHANNEL FROM HOST: only this app " +
                         "sets the keys' channel (KEYBED tab); SMK: GLOBE + 48-63 too.\n\nSaved on the SMK with Save and send to SMK" +
                         (stagedMd != null ? "  (● changed)." : ".");
            if (k) {
                bool bend = (m[6] & 1) != 0, mod = (m[6] & 2) != 0;
                cstat.Text = "PITCH BEND: " + (bend ? "calibrated   low " + Modes.W(m, 0) + "   centre " + Modes.W(m, 1) + "   high " + Modes.W(m, 2)
                                                    : "automatic (its centre at power-on, its range as reached)") +
                             "\nMOD WHEEL: " + (mod ? "calibrated   rest " + Modes.W(m, 3) + "   full " + Modes.W(m, 4)
                                                   : "automatic (its range as reached)");
                cauto.Enabled = m[6] != 0;
            } else {
                cstat.Text = none.Trim();
            }
            calnote.Text = "To measure the wheels (on the SMK; they are read there): GLOBE tapped, OCT+ to CALIBRATE, WHEEL CAL row, " +
                         "both wheels at rest: SEQ REC (or turn a knob right). Move the pitch wheel fully up and down, the mod wheel " +
                         "fully up and back, then SEQ REC: kept (a wheel not moved: left as it was). Nothing is sent meanwhile.\n\n" +
                         "Back to AUTOMATIC here, or that row turned left on the SMK.\n\nVELOCITY CURVES (the keybed's spline, the " +
                         "pads'): the KEYBED tab's curves, or on the SMK the CALIBRATE tab's KEY CURVE / PAD CURVE rows, SEQ REC: K1-K4 " +
                         "move its 4 points.";
        }
        string ModesSave()
        {
            if (stagedMd == null) return "";
            if (!h.Online || h.Md == null) return "MODES / ZONES wait: connect an SMK with v13 firmware.";
            h.SendModes(stagedMd);
            stagedMd = null;
            return "MODES / ZONES sent to the SMK (it saves them).";
        }
    }
}
