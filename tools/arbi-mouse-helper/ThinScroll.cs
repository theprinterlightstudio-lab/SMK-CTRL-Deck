// SMK CTRL Deck: a thin scroll bar the Stream Deck way (Arbi, 2026-12-19): a 6 px rounded grey thumb, no arrows, no track,
// over the list's own (wide, light) Windows bar, which it hides; shown while the pointer is over the list or it scrolled
// lately, faded out when idle.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    class ThinScroll : Control
    {
        [StructLayout(LayoutKind.Sequential)]
        struct SCROLLINFO { public int cbSize, fMask, nMin, nMax, nPage, nPos, nTrackPos; }
        [DllImport("user32.dll")] static extern bool GetScrollInfo(IntPtr h, int bar, ref SCROLLINFO si);
        [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, int msg, IntPtr w, IntPtr l);
        const int SB_VERT = 1, SIF_ALL = 0x17, WM_VSCROLL = 0x115, SB_THUMBTRACK = 5, SB_THUMBPOSITION = 4, SB_ENDSCROLL = 8;
        const int THUMB = 6, IDLE_MS = 1200;

        readonly Control target;                                   // the list (its own bar under this one)
        readonly Timer tick = new Timer();
        int lastPos = -1, alpha, dragY = -1, dragPos;
        bool hot;
        DateTime seen = DateTime.MinValue;

        // over the list's own bar, beside it in its parent; it follows the list where it is moved, shown, resized
        public static ThinScroll Attach(Control list)
        {
            ThinScroll s = new ThinScroll(list);
            EventHandler f = delegate { s.Follow(); };
            list.LocationChanged += f;
            list.SizeChanged += f;
            list.VisibleChanged += f;
            list.ParentChanged += f;
            s.Follow();
            return s;
        }
        ThinScroll(Control list)
        {
            target = list;
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint | ControlStyles.OptimizedDoubleBuffer, true);
            BackColor = list.BackColor;
            Cursor = Cursors.Default;
            Visible = false;
            if (Environment.GetEnvironmentVariable("SMK_DECK_SCROLLSHOW") != null) { alpha = 255; seen = DateTime.MaxValue.AddDays(-1); }   // (--editor-shot)
            tick.Interval = 40;
            tick.Tick += delegate { Poll(); };
            tick.Start();
            Disposed += delegate { tick.Dispose(); };
        }
        void Follow()                                              // (over the list's bar: right of its client area)
        {
            Control p = target.Parent;
            if (p == null) return;
            if (Parent != p) p.Controls.Add(this);
            bool can = target.Visible && Bar();
            if (can) {
                Rectangle c = p.RectangleToClient(target.RectangleToScreen(target.ClientRectangle));
                Rectangle r = new Rectangle(c.Right, c.Top, SystemInformation.VerticalScrollBarWidth, c.Height);
                if (Bounds != r) Bounds = r;
                BackColor = target.BackColor;
                BringToFront();
            }
            if (Visible != can) Visible = can;
        }
        bool Bar()                                                 // (its own bar shows: also one greyed, nothing to scroll)
        {
            return target.IsHandleCreated && target.Width - target.ClientSize.Width >= SystemInformation.VerticalScrollBarWidth;
        }
        bool Info(out SCROLLINFO si)
        {
            si = new SCROLLINFO();
            si.cbSize = Marshal.SizeOf(typeof(SCROLLINFO));
            si.fMask = SIF_ALL;
            if (!target.IsHandleCreated || !GetScrollInfo(target.Handle, SB_VERT, ref si)) return false;
            return si.nPage > 0 && si.nMax - si.nMin + 1 > si.nPage;
        }
        void Poll()
        {
            if (!target.Visible || target.Parent == null || !target.Parent.Visible) { if (Visible) Visible = false; return; }
            SCROLLINFO si;
            bool can = Info(out si);
            bool bar = Bar();
            if (bar != Visible || (bar && Parent != target.Parent)) { Follow(); if (!bar) return; }
            Point m = target.PointToClient(Cursor.Position);
            bool over = (target.ClientRectangle.Contains(m) || Bounds.Contains(Parent.PointToClient(Cursor.Position))) && Form.ActiveForm == FindForm();
            if (can && si.nPos != lastPos) { if (lastPos >= 0) seen = DateTime.Now; lastPos = si.nPos; }
            bool show = can && (over || dragY >= 0 || (DateTime.Now - seen).TotalMilliseconds < IDLE_MS);
            int a = show ? Math.Min(255, alpha + 64) : Math.Max(0, alpha - 24);
            if (a != alpha || (show && can)) { alpha = a; Invalidate(); }
        }
        Rectangle Thumb(SCROLLINFO si)
        {
            int h = ClientSize.Height - 4, range = si.nMax - si.nMin + 1;
            int th = Math.Max(24, h * si.nPage / Math.Max(1, range));
            int pos = dragY >= 0 ? dragPos : si.nPos;
            int span = Math.Max(1, range - si.nPage);
            int y = 2 + (h - th) * Math.Min(span, Math.Max(0, pos - si.nMin)) / span;
            return new Rectangle((ClientSize.Width - THUMB) / 2 + 1, y, THUMB, th);
        }
        protected override void OnPaint(PaintEventArgs e)
        {
            e.Graphics.Clear(BackColor);
            SCROLLINFO si;
            if (alpha == 0 || !Info(out si)) return;
            Rectangle r = Thumb(si);
            int g = dragY >= 0 ? 170 : hot ? 140 : 107;              // (#6b6b6b, lighter under the pointer, dragged)
            e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            using (GraphicsPath p = new GraphicsPath()) {
                int d = THUMB;
                p.AddArc(r.X, r.Y, d, d, 180, 180);
                p.AddArc(r.X, r.Bottom - d, d, d, 0, 180);
                p.CloseFigure();
                using (SolidBrush b = new SolidBrush(Color.FromArgb(alpha, g, g, g))) e.Graphics.FillPath(b, p);
            }
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            hot = true;
            SCROLLINFO si;
            if (dragY >= 0 && Info(out si)) {
                Rectangle r = Thumb(si);
                int h = ClientSize.Height - 4 - r.Height, range = si.nMax - si.nMin + 1 - si.nPage;
                int pos = si.nMin + (int)Math.Round((double)(e.Y - dragY) * range / Math.Max(1, h));
                pos = Math.Max(si.nMin, Math.Min(si.nMin + range, pos));
                if (pos != dragPos) { dragPos = pos; Scroll(pos, SB_THUMBTRACK); }
            }
            Invalidate();
        }
        protected override void OnMouseLeave(EventArgs e) { hot = false; Invalidate(); }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            SCROLLINFO si;
            if (e.Button != MouseButtons.Left || !Info(out si)) return;
            Rectangle r = Thumb(si);
            if (e.Y < r.Top || e.Y > r.Bottom) {                   // (beside the thumb: a page that way)
                int pos = si.nPos + (e.Y < r.Top ? -si.nPage : si.nPage);
                pos = Math.Max(si.nMin, Math.Min(si.nMax - si.nPage + 1, pos));
                Scroll(pos, SB_THUMBPOSITION);
                return;
            }
            dragPos = si.nPos;
            dragY = e.Y - (r.Top - 2);                             // (the pointer's y with the thumb at the top)

            Capture = true;
        }
        protected override void OnMouseUp(MouseEventArgs e)
        {
            if (dragY >= 0) { Scroll(dragPos, SB_THUMBPOSITION); SendMessage(target.Handle, WM_VSCROLL, (IntPtr)SB_ENDSCROLL, IntPtr.Zero); }
            dragY = -1;
            Capture = false;
            Invalidate();
        }
        void Scroll(int pos, int code)
        {
            ScrollableControl sc = target as ScrollableControl;
            if (sc != null) sc.AutoScrollPosition = new Point(-sc.AutoScrollPosition.X, pos);
            else SendMessage(target.Handle, WM_VSCROLL, (IntPtr)((pos << 16) | code), IntPtr.Zero);
            seen = DateTime.Now;
        }
    }
}
