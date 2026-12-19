// SMK CTRL Deck: the PATCH PAGES tab laid out the Stream Deck way (Arbi, 2026-12-19): the pages narrow on the left, the
// grid / the faders / the bend in the middle with the inspector UNDER them (its rows in two columns), the actions to drag
// and what the SMK says in a narrow pane on the right.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    partial class EditorForm
    {
        const int PGW = 130;                                       // the pages' width
        const int PMX = 144;                                       // the middle (grid, faders, inspector) starts (14 from the pages)
        const int PMW = 808;                                       // .. its width: the grid 600, 8, the faders 200; the inspector
        const int PAW = 290;                                       // the actions pane's width (14 from the middle)
        const int PCOL = 388;                                      // the inspector's second column: this far right


        class WrapPos { public Point Orig, Moved; }
        readonly Dictionary<Control, WrapPos> wrapPos = new Dictionary<Control, WrapPos>();

        void FRefill() { FRefill0(); PWrapInsp(); }
        void PRefillStep() { PRefillStep0(); PWrapInsp(); }

        // the inspector's rows laid out down one column (PRefillInsp0, FRefill0, PRefillStep0): those that do not fit
        // its height go to a second column beside it
        bool wrapping;
        Size wrapSize;
        void PWrapInsp()
        {
            if (pinsp == null || wrapping) return;                 // (a move inside shows a scroll bar: a resize)
            wrapping = true;
            try {
                wrapSize = pinsp.Size;
                int h = pinsp.Height - 6, w = pinsp.Width - SystemInformation.VerticalScrollBarWidth;
                if (pfi != null && Wanted(pfi)) {
                    pfi.SetBounds(0, 66, w, Math.Max(40, h - 66));
                    WrapRows(pfi, 1, h - 66);
                }
                WrapRows(pinsp, 172, h);
            } finally { wrapping = false; }
        }

        // shown when its panel is (Visible is false for all while the tab or the window is hidden: a refill then)
        static readonly System.Reflection.MethodInfo getState =
            typeof(Control).GetMethod("GetState", System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic,
                                      null, new Type[] { typeof(int) }, null);
        static bool Wanted(Control c)
        {
            if (getState == null) return c.Visible;
            try { return (bool)getState.Invoke(c, new object[] { 2 }); }   // (STATE_VISIBLE: its own Visible as set)
            catch { return c.Visible; }
        }
        void WrapRows(Control box, int minTop, int h)

        {
            List<Control> vis = new List<Control>();
            foreach (Control c in box.Controls) {
                WrapPos wp;
                if (wrapPos.TryGetValue(c, out wp)) {
                    if (c.Location == wp.Moved) c.Location = wp.Orig;   // (not placed again since: as it was)
                    wrapPos.Remove(c);
                }
                if (Wanted(c) && c != pfi && !(c is ThinScroll)) vis.Add(c);   // (a thin bar follows its list)
            }
            int maxB = 0;
            foreach (Control c in vis) maxB = Math.Max(maxB, c.Bottom);
            if (maxB <= h) return;
            // the rows in blocks: a block starts where everything above it ends at least 8 px before (a label and its
            // box, a list and its buttons, a text and its tick: one block)
            List<int> starts = new List<int>();
            foreach (Control c in vis) {
                int t = c.Top;
                if (t < minTop || starts.Contains(t)) continue;
                if (box == pinsp && psteps != null && Wanted(psteps) && t > stepY) continue;   // (the step chosen: one block)

                bool start = true;
                foreach (Control o in vis)
                    if (o.Top < t && (o.Bottom > t - 8 || o.Top > t - 24 ||                    // (a label: its box)
                                      ((o is ListBox || o is TextBox) && o.Bottom > t - 24))) {   // (a list: its buttons)
                        start = false;
                        break;
                    }

                if (start) starts.Add(t);
            }
            if (starts.Count == 0) return;
            starts.Sort();
            // each block where it fits: on down the first column, else the second, else the column less full (scrolled)
            int y1 = starts[0], y2 = box == pinsp ? 10 : 0;
            for (int i = 0; i < starts.Count; i++) {
                int top = starts[i], end = i + 1 < starts.Count ? starts[i + 1] : int.MaxValue, bot = top;
                foreach (Control c in vis) if (c.Top >= top && c.Top < end) bot = Math.Max(bot, c.Bottom);
                int bh = bot - top, dx, ny;
                if (y1 + bh <= h || (y2 + bh > h && y1 <= y2)) { dx = 0; ny = y1; y1 += bh + 8; }
                else { dx = PCOL; ny = y2; y2 += bh + 8; }
                if (dx == 0 && ny == top) continue;
                foreach (Control c in vis) {
                    if (c.Top < top || c.Top >= end) continue;
                    WrapPos wp = new WrapPos();
                    wp.Orig = c.Location;
                    c.Location = new Point(c.Left + dx, c.Top + ny - top);
                    wp.Moved = c.Location;
                    wrapPos[c] = wp;
                }
            }
        }
    }
}
