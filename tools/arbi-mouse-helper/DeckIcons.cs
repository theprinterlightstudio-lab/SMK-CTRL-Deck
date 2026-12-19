// SMK CTRL Deck: monochrome line icons for the action types (our own drawings, Stream Deck style: white lines on the
// dark key). Each icon is drawn on a 24 x 24 grid and scaled to the rectangle it is given; no font, no image files.
//   DeckIcons.Draw(g, id, rect, colour)   id: DeckIcons.Pad(t) / Knob(t) / the group and PROFILES ids below
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    public static class DeckIcons
    {
        // the action dropdowns' icons, in PP.PK_NAMES / PP.KT_NAMES order
        public static readonly string[] PAD_IDS = { "none", "cc", "note", "move", "click", "right", "middle", "key", "text",
                                                    "app", "multi", "drag", "sysex", "plugin" };
        public static readonly string[] KNOB_IDS = { "none", "knob", "mouse", "cwmidi", "cwkey", "mdrag", "cdrag", "csnap", "plugin" };
        // the ACTIONS list's groups (PatchEditor PGROUPS order)
        public static readonly string[] GROUP_IDS = { "midi", "click", "key", "text", "app", "multi", "plugin", "profile", "companion",
                                                      "volume", "cc" };   // (faders) SYSTEM, FADERS + BEND


        // the two ACTION dropdowns as they open (the dropdown's own owner-draw: EditorForm.DarkItem), for a screenshot
        public static void Shot(string png)
        {
            using (ComboBox pc = new ComboBox(), kc = new ComboBox()) {
                pc.Items.AddRange(PP.PK_NAMES); pc.Tag = PAD_IDS; pc.Font = new Font("Segoe UI", 10f);
                kc.Items.AddRange(PP.KT_NAMES); kc.Tag = KNOB_IDS; kc.Font = pc.Font;
                int ih = 24, w = 230;
                using (Bitmap bm = new Bitmap(2 * w + 36, 26 + PP.PK_NAMES.Length * ih + 12))
                using (Graphics g = Graphics.FromImage(bm)) {
                    g.Clear(Color.FromArgb(24, 24, 26));
                    ComboBox[] cs = { pc, kc };
                    string[] hd = { "PAD ACTION", "KNOB ACTION" };
                    for (int k = 0; k < 2; k++) {
                        int x0 = 12 + k * (w + 12);
                        TextRenderer.DrawText(g, hd[k], new Font("Segoe UI", 8f, FontStyle.Bold), new Point(x0, 6), Color.FromArgb(150, 150, 156));
                        for (int i = 0; i < cs[k].Items.Count; i++) {
                            Rectangle r = new Rectangle(x0, 26 + i * ih, w, ih);
                            EditorForm.DarkItemShot(cs[k], new DrawItemEventArgs(g, cs[k].Font, r, i, i == 4 ? DrawItemState.Selected : DrawItemState.None));
                        }
                        using (Pen pe = new Pen(Color.FromArgb(70, 70, 74))) g.DrawRectangle(pe, x0, 26, w - 1, cs[k].Items.Count * ih - 1);
                    }
                    bm.Save(png, System.Drawing.Imaging.ImageFormat.Png);
                }
            }
        }
        public static string Pad(int t) { return t >= 0 && t < PAD_IDS.Length ? PAD_IDS[t] : "none"; }
        public static string Knob(int t) { return t >= 0 && t < KNOB_IDS.Length ? KNOB_IDS[t] : "none"; }
        public static string Of(int kind, int t) { return kind == 0 ? Pad(t) : Knob(t); }
        // a Deck plugin action's own icon (PROFILES), null: the type's
        public static string OfAction(string plugin, string action)
        {
            if (plugin != DeckPlugin.ID || action == null) return null;
            if (action == "profile.next") return "next";
            if (action == "profile.prev") return "prev";
            if (action.StartsWith(Companion.PRE) || action.StartsWith(Companion.APP)) return "companion";
            if (action.StartsWith("sat.")) return "satellite";
            return action.StartsWith("p:") ? "profile" : null;
        }

        public static void Draw(Graphics g, string id, RectangleF r, Color c, float stroke = 1.7f)
        {
            GraphicsState st = g.Save();
            g.SmoothingMode = SmoothingMode.AntiAlias;
            float s = Math.Min(r.Width, r.Height) / 24f;
            g.TranslateTransform(r.X + (r.Width - 24f * s) / 2f, r.Y + (r.Height - 24f * s) / 2f);
            g.ScaleTransform(s, s);
            using (Pen p = new Pen(c, stroke / Math.Max(s, 0.5f) * Math.Min(1.25f, Math.Max(0.8f, s))) { StartCap = LineCap.Round, EndCap = LineCap.Round, LineJoin = LineJoin.Round })
            using (SolidBrush b = new SolidBrush(c))
                Paint(g, id ?? "none", p, b);
            g.Restore(st);
        }

        static GraphicsPath RR(float x, float y, float w, float h, float rad)
        {
            GraphicsPath p = new GraphicsPath();
            float d = rad * 2;
            p.AddArc(x, y, d, d, 180, 90);
            p.AddArc(x + w - d, y, d, d, 270, 90);
            p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
            p.AddArc(x, y + h - d, d, d, 90, 90);
            p.CloseFigure();
            return p;
        }
        static void Box(Graphics g, Pen p, float x, float y, float w, float h, float rad) { using (GraphicsPath q = RR(x, y, w, h, rad)) g.DrawPath(p, q); }
        static void Head(Graphics g, Pen p, float x, float y, float dx, float dy)    // an arrow head at x,y pointing dx,dy
        {
            float l = (float)Math.Sqrt(dx * dx + dy * dy);
            dx /= l; dy /= l;
            g.DrawLines(p, new[] { new PointF(x - 3.5f * dx + 3f * dy, y - 3.5f * dy - 3f * dx), new PointF(x, y),
                                   new PointF(x - 3.5f * dx - 3f * dy, y - 3.5f * dy + 3f * dx) });
        }
        static void Arrow(Graphics g, Pen p, float x0, float y0, float x1, float y1) { g.DrawLine(p, x0, y0, x1, y1); Head(g, p, x1, y1, x1 - x0, y1 - y0); }
        static void Pointer(Graphics g, Pen p, float x, float y, float k)            // the mouse pointer, tip at x,y
        {
            PointF[] a = { new PointF(0, 0), new PointF(0, 15), new PointF(4, 11.5f), new PointF(6.8f, 17.5f), new PointF(9, 16.5f),
                           new PointF(6.3f, 10.5f), new PointF(11, 10.5f) };
            for (int i = 0; i < a.Length; i++) a[i] = new PointF(x + a[i].X * k, y + a[i].Y * k);
            g.DrawPolygon(p, a);
        }
        static void Mouse(Graphics g, Pen p, Brush b, int which)                  // 0 left 1 right 2 middle -1 none
        {
            Box(g, p, 6.5f, 2.5f, 11, 19, 5.5f);
            g.DrawLine(p, 12, 2.8f, 12, 9.5f);
            g.DrawLine(p, 6.8f, 9.5f, 17.2f, 9.5f);
            if (which == 0) using (GraphicsPath q = new GraphicsPath()) { q.AddArc(7.5f, 3.5f, 9, 9, 180, 90); q.AddLine(12, 3.5f, 12, 8.5f); q.AddLine(12, 8.5f, 7.5f, 8.5f); q.CloseFigure(); g.FillPath(b, q); }
            if (which == 1) using (GraphicsPath q = new GraphicsPath()) { q.AddArc(7.5f, 3.5f, 9, 9, 270, 90); q.AddLine(16.5f, 8.5f, 12, 8.5f); q.AddLine(12, 8.5f, 12, 3.5f); q.CloseFigure(); g.FillPath(b, q); }
            if (which == 2) g.FillRectangle(b, 11, 4.5f, 2, 4);
        }
        static void Note(Graphics g, Pen p, Brush b, float x, float y, float k)     // an eighth note, its head at x,y
        {
            g.FillEllipse(b, x - 3.2f * k, y - 2.3f * k, 6.4f * k, 4.6f * k);
            g.DrawLine(p, x + 2.8f * k, y, x + 2.8f * k, y - 13 * k);
            g.DrawBezier(p, x + 2.8f * k, y - 13 * k, x + 4 * k, y - 9 * k, x + 8 * k, y - 9 * k, x + 7 * k, y - 5 * k);
        }
        static void Cross(Graphics g, Pen p, float cx, float cy, float rr)        // four-way arrows
        {
            Arrow(g, p, cx, cy, cx - rr, cy); Arrow(g, p, cx, cy, cx + rr, cy);
            Arrow(g, p, cx, cy, cx, cy - rr); Arrow(g, p, cx, cy, cx, cy + rr);
        }
        static void Turn(Graphics g, Pen p)                                       // a knob turned both ways
        {
            g.DrawArc(p, 3, 3, 18, 18, 200, 140);
            Head(g, p, 20.2f, 8.6f, 0.6f, 1f);
            Head(g, p, 3.8f, 8.6f, -0.6f, 1f);
        }
        static void Cards(Graphics g, Pen p)                                      // a profile: a stack of decks
        {
            Box(g, p, 3, 7, 15, 13, 2.5f);
            g.DrawLines(p, new[] { new PointF(6, 4), new PointF(21, 4), new PointF(21, 16) });
            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 3; j++)
                    g.DrawRectangle(p, 5.5f + j * 4, 10f + i * 4.5f, 2.2f, 2.2f);
        }

        static void Paint(Graphics g, string id, Pen p, Brush b)
        {
            switch (id) {
            case "none":
                g.DrawEllipse(p, 4, 4, 16, 16);
                g.DrawLine(p, 6.5f, 17.5f, 17.5f, 6.5f);
                break;
            case "volume":                                // (faders) a speaker and its waves
            case "mute":                                  // .. crossed out
                g.DrawPolygon(p, new[] { new PointF(3, 9), new PointF(7, 9), new PointF(12, 4.5f), new PointF(12, 19.5f), new PointF(7, 15), new PointF(3, 15) });
                if (id == "mute") { g.DrawLine(p, 15, 9, 21, 15); g.DrawLine(p, 21, 9, 15, 15); }
                else { g.DrawArc(p, 9, 8, 7, 8, -55, 110); g.DrawArc(p, 8, 4.5f, 12, 15, -55, 110); }
                break;
            case "bend":                                  // (faders) the wheel and its travel
                Box(g, p, 8, 3, 8, 18, 3);
                g.DrawLine(p, 9.5f, 12, 14.5f, 12);
                Arrow(g, p, 20, 12, 20, 4); Arrow(g, p, 20, 12, 20, 20);
                break;
            case "cc":                                    // two faders
                g.DrawLine(p, 8, 3, 8, 21); g.DrawLine(p, 16, 3, 16, 21);
                g.FillRectangle(b, 5, 13, 6, 3.5f); g.FillRectangle(b, 13, 6, 6, 3.5f);
                break;
            case "note":
                Note(g, p, b, 9, 18, 1.05f);
                break;
            case "midi":                                  // the 5-pin DIN socket
                g.DrawEllipse(p, 2.5f, 2.5f, 19, 19);
                foreach (PointF q in new[] { new PointF(6.5f, 12), new PointF(17.5f, 12), new PointF(8.2f, 7.8f), new PointF(15.8f, 7.8f), new PointF(12, 6.2f) })
                    g.FillEllipse(b, q.X - 1.3f, q.Y - 1.3f, 2.6f, 2.6f);
                g.DrawLine(p, 10, 18, 14, 18);
                break;
            case "sysex":                                 // < F0 .. F7 >
                g.DrawLines(p, new[] { new PointF(8, 5), new PointF(3, 12), new PointF(8, 19) });
                g.DrawLines(p, new[] { new PointF(16, 5), new PointF(21, 12), new PointF(16, 19) });
                for (int i = 0; i < 3; i++) g.FillEllipse(b, 8.8f + i * 2.6f, 11, 1.8f, 1.8f);
                break;
            case "move":
                Pointer(g, p, 6, 3, 1.05f);
                break;
            case "click": Mouse(g, p, b, 0); break;
            case "right": Mouse(g, p, b, 1); break;
            case "middle": Mouse(g, p, b, 2); break;
            case "drag":                                  // the pointer, dragging
                Pointer(g, p, 3, 3, 0.75f);
                Arrow(g, p, 12, 15, 21, 15);
                Arrow(g, p, 15, 12, 15, 21);
                break;
            case "key":                                   // a key cap with its shortcut
                Box(g, p, 3, 4, 18, 16, 3);
                Box(g, p, 6, 7, 12, 8, 1.5f);
                g.DrawLine(p, 9, 18, 15, 18);
                break;
            case "text":                                  // T and the cursor
                g.DrawLine(p, 4, 5, 15, 5); g.DrawLine(p, 9.5f, 5, 9.5f, 19);
                g.DrawLine(p, 19, 8, 19, 20); g.DrawLine(p, 17, 8, 21, 8); g.DrawLine(p, 17, 20, 21, 20);
                break;
            case "app":                                   // a window, opened
                Box(g, p, 3, 4, 18, 16, 2.5f);
                g.DrawLine(p, 3.5f, 8.5f, 20.5f, 8.5f);
                Arrow(g, p, 9, 17, 15, 11.5f);
                break;
            case "multi":                                 // layered actions
                Box(g, p, 8, 3, 13, 13, 2.5f);
                g.DrawLines(p, new[] { new PointF(5.5f, 6.5f), new PointF(5.5f, 18.5f), new PointF(17.5f, 18.5f) });
                g.DrawLines(p, new[] { new PointF(3, 9), new PointF(3, 21), new PointF(15, 21) });
                break;
            case "plugin":                                // a plug
                Box(g, p, 6.5f, 8.5f, 11, 7.5f, 2);
                g.DrawLine(p, 10, 3.5f, 10, 8.5f); g.DrawLine(p, 14, 3.5f, 14, 8.5f);
                g.DrawLine(p, 12, 16, 12, 20.5f);
                break;
            case "knob":                                  // a dial and its line
                g.DrawEllipse(p, 4, 4, 16, 16);
                g.DrawLine(p, 12, 12, 12, 6.5f);
                break;
            case "mouse":                                 // the pointer moved left / right
                Arrow(g, p, 12, 12, 3, 12); Arrow(g, p, 12, 12, 21, 12);
                g.DrawLine(p, 12, 8, 12, 16);
                break;
            case "cwmidi":
                Turn(g, p);
                Note(g, p, b, 10.5f, 19, 0.6f);
                break;
            case "cwkey":
                Turn(g, p);
                Box(g, p, 7.5f, 12, 9, 7.5f, 1.5f);
                break;
            case "mdrag":
                Cross(g, p, 12, 12, 8.5f);
                break;
            case "cdrag":
                Mouse(g, p, b, 0);
                break;
            case "csnap":                                 // dragged to a grid
                Cross(g, p, 12, 12, 8.5f);
                for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) g.FillEllipse(b, 5.2f + j * 12, 5.2f + i * 12, 1.8f, 1.8f);
                break;
            case "profile":
                Cards(g, p);
                break;
            case "companion":                             // a grid of buttons, one pressed
                for (int i = 0; i < 3; i++)
                    for (int j = 0; j < 3; j++) {
                        if (i == 1 && j == 1) g.FillRectangle(b, 9.3f, 9.3f, 5.4f, 5.4f);
                        else Box(g, p, 3.3f + j * 6.3f, 3.3f + i * 6.3f, 4.8f, 4.8f, 1f);
                    }
                break;
            case "satellite":                             // a surface sending out
                Box(g, p, 3, 11, 13, 10, 2);
                g.DrawArc(p, 11, 1, 12, 12, 270, 90);
                g.DrawArc(p, 14, 4, 6, 6, 270, 90);
                g.FillEllipse(b, 6, 14, 2.4f, 2.4f); g.FillEllipse(b, 10.5f, 14, 2.4f, 2.4f);
                break;
            case "next":
            case "prev":
                Box(g, p, 3, 6, 13, 13, 2.5f);
                if (id == "next") Arrow(g, p, 12, 12.5f, 21.5f, 12.5f);
                else Arrow(g, p, 21.5f, 12.5f, 12, 12.5f);
                break;
            default:
                g.DrawEllipse(p, 7, 7, 10, 10);
                break;
            }
        }
    }
}
