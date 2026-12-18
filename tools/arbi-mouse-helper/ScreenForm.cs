// SPDX-License-Identifier: GPL-3.0-only
// SMK SCREEN: the SMK's 240 x 240 screen, live, in a window of its own. The SMK codes what it draws as the MPE fork's
// Big Screen (version 2) messages (firmware/src/bigscreen.c) and sends them over the helper link (am_screen.c):
//   PC -> SMK  SCREEN (0x98) flags        a hello every second while this window is open (flags 1: all of it again)
//   SMK -> PC  SCREEN_UP (0x45) f n d[n]  a piece of a message (f bit 0 first, bit 1 last): F0 7D 'B' 'S' ..  F7
//              INFO 01, RECT 02 x y w rows (14-bit, low 7 bits first) codes.., SYNC 03 (all that changed is out)
// A RECT's pixels in rows, as codes: 00iiiiii a colour of the message's cache, 010nnnnn the last colour 1..32 times
// more, 0110nnnn b 33..2080 times, 011100hh b b a colour (16 bits, then cached); each message starts with an empty
// cache and the colour 0. No hello for 3 s (the window closed, the Deck gone): the SMK stops.

using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    static class Screen2
    {
        public const byte HELLO = 0x98, UP = 0x45;
        public const int W = 240, H = 240;
        public static int Hash(int c) { return ((c >> 11) * 3 + ((c >> 5) & 63) * 5 + (c & 31) * 7) & 63; }
    }

    partial class Helper
    {
        // the SMK's screen as its messages drew it (RGB565); ScrFrames: SYNCs seen (a whole picture each)
        public readonly ushort[] Scr = new ushort[Screen2.W * Screen2.H];
        public volatile int ScrFrames, ScrRects, ScrBad;
        public volatile bool ScrInfo;
        byte[] scrMsg = new byte[512];
        int scrN;
        public bool SendScreenHello(bool all)
        {
            lock (this) {
                if (!Online) return false;
                Send(Proto.Msg(Screen2.HELLO, seq++, (byte)(all ? 1 : 0)));
                return true;
            }
        }
        void ScreenUp(byte[] m)
        {
            int f = m[2], n = m[3];
            if ((f & 1) != 0) scrN = 0;
            if (n > 60 || scrN + n > scrMsg.Length) { scrN = 0; ScrBad++; return; }
            Array.Copy(m, 4, scrMsg, scrN, n);
            scrN += n;
            if ((f & 2) == 0) return;
            ScreenMsg(scrMsg, scrN);
            scrN = 0;
        }
        public void ScreenMsg(byte[] b, int n)
        {
            if (n < 6 || b[0] != 0xF0 || b[1] != 0x7D || b[2] != (byte)'B' || b[3] != (byte)'S' || b[n - 1] != 0xF7) { ScrBad++; return; }
            if (b[4] == 1) { ScrInfo = true; return; }
            if (b[4] == 3) { ScrFrames++; return; }
            if (b[4] != 2 || n < 14) { ScrBad++; return; }
            int x = b[5] | b[6] << 7, y = b[7] | b[8] << 7, w = b[9] | b[10] << 7, rows = b[11] | b[12] << 7;
            int[] cache = new int[64];
            int prev = 0, p = 0, k = 13, all = w * rows;
            lock (Scr) {
                while (k < n - 1) {
                    int c = b[k++], run = 1;
                    if (c < 0x40) prev = cache[c];
                    else if (c < 0x60) run = (c & 31) + 1;
                    else if (c < 0x70) run = 33 + ((c & 15) << 7 | b[k++]);
                    else if (k + 1 < n) { prev = (c & 3) << 14 | b[k] << 7 | b[k + 1]; k += 2; cache[Screen2.Hash(prev)] = prev; }
                    for (int i = 0; i < run && p < all; i++, p++) {
                        int px = x + p % w, py = y + p / w;
                        if (px < Screen2.W && py < Screen2.H) Scr[py * Screen2.W + px] = (ushort)prev;
                    }
                }
            }
            if (p != all) ScrBad++;
            ScrRects++;
        }
    }

    // the window: 1x (240 x 240) by default, 1x / 2x / 3x or any size (drag its edge; whole steps, sharp pixels), stuck
    // to the Deck's right edge (it moves with it) unless dragged away. Paused (no hello: the SMK stops sending after 3 s)
    // while it or the Deck is minimised or hidden; back: all of it again.
    class ScreenForm : Form
    {
        readonly Helper h;
        Panel screen;
        Label status;
        Bitmap bmp;
        Timer timer;
        Button[] zb = new Button[3];
        int shown = -1, helloMs = int.MinValue / 2;
        bool first = true;
        public bool Stuck = true;                                  // (moves with the Deck's window)
        public Form Owner2;
        const int BAR = 30;

        class Pix : Panel
        {
            public Pix() { DoubleBuffered = true; }
        }
        public ScreenForm(Helper helper)
        {
            h = helper;
            Text = "SMK Screen";
            FormBorderStyle = FormBorderStyle.SizableToolWindow;
            ShowIcon = false;
            StartPosition = FormStartPosition.Manual;
            BackColor = Color.FromArgb(20, 20, 20);
            MinimumSize = new Size(140, 180);

            screen = new Pix();
            screen.BackColor = Color.Black;
            screen.Paint += delegate(object s, PaintEventArgs e) {
                Rectangle r = Fit();
                e.Graphics.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
                e.Graphics.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half;
                e.Graphics.DrawImage(bmp, r);
            };
            screen.Resize += delegate { screen.Invalidate(); };
            Controls.Add(screen);

            for (int z = 0; z < 3; z++) {
                int zz = z + 1;
                Button b = new Button();
                b.Text = zz + "x";
                b.FlatStyle = FlatStyle.Flat;
                b.FlatAppearance.BorderColor = Color.FromArgb(70, 70, 78);
                b.ForeColor = Color.FromArgb(230, 230, 235);
                b.Font = new Font("Segoe UI", 8f, FontStyle.Bold);
                b.Click += delegate { Zoom(zz); };
                Controls.Add(b);
                zb[z] = b;
            }
            status = new Label();
            status.Text = "Waiting for the SMK...";
            status.ForeColor = Color.FromArgb(150, 150, 150);
            status.Font = new Font("Segoe UI", 8f);
            status.AutoEllipsis = true;
            Controls.Add(status);

            bmp = new Bitmap(Screen2.W, Screen2.H, PixelFormat.Format32bppRgb);
            Zoom(1);
            timer = new Timer();
            timer.Interval = 15;                                   // (a change shown within 15 ms of coming)
            timer.Tick += delegate { Tick(); };
            timer.Start();
            Tick();
        }
        // the picture: the biggest whole step that fits, centred
        Rectangle Fit()
        {
            int k = Math.Max(1, Math.Min(screen.Width / Screen2.W, screen.Height / Screen2.H));
            int w = Screen2.W * k, hh = Screen2.H * k;
            if (screen.Width < Screen2.W || screen.Height < Screen2.H) {   // (smaller than 1x: scaled down)
                int m = Math.Min(screen.Width, screen.Height);
                w = hh = m;
            }
            return new Rectangle((screen.Width - w) / 2, (screen.Height - hh) / 2, w, hh);
        }
        public void Zoom(int k)
        {
            ClientSize = new Size(Screen2.W * k, Screen2.H * k + BAR);
            for (int z = 0; z < 3; z++) zb[z].BackColor = z + 1 == k ? Color.FromArgb(150, 20, 26) : Color.FromArgb(34, 34, 40);
        }
        protected override void OnLayout(LayoutEventArgs e)
        {
            base.OnLayout(e);
            if (screen == null || status == null || zb[2] == null) return;
            int w = ClientSize.Width, hh = ClientSize.Height;
            screen.SetBounds(0, 0, w, Math.Max(1, hh - BAR));
            for (int z = 0; z < 3; z++) zb[z].SetBounds(4 + z * 34, hh - BAR + 4, 30, 22);
            status.SetBounds(108, hh - BAR + 7, Math.Max(10, w - 112), 18);
        }
        bool moving;
        protected override void OnMove(EventArgs e)
        {
            base.OnMove(e);
            if (!moving && Owner2 != null && Visible && Location != new Point(Owner2.Right + 6, Owner2.Top))
                Stuck = false;                                     // (dragged away by hand: it stays there)
        }
        // the Deck moved or resized: follow it (stuck)
        public void Follow()
        {
            if (!Stuck || Owner2 == null || Owner2.WindowState == FormWindowState.Minimized) return;
            moving = true;
            Location = new Point(Owner2.Right + 6, Owner2.Top);
            moving = false;
        }
        bool Paused()
        {
            return !Visible || WindowState == FormWindowState.Minimized ||
                   (Owner2 != null && (!Owner2.Visible || Owner2.WindowState == FormWindowState.Minimized));
        }

        void Tick()
        {
            int now = Environment.TickCount;
            if (Paused()) {                                        // (no hello: the SMK stops; back: all of it again)
                first = true;
                status.Text = "Paused (hidden)";
                return;
            }
            if (now - helloMs >= 1000 || first) {                  // the hello: the SMK keeps sending while it comes
                helloMs = now;
                if (h.SendScreenHello(first)) first = false;
                else first = true;                                 // (the SMK away: all of it again once it is back)
            }
            int f = h.ScrFrames;
            if (f != shown) {
                shown = f;
                Render();
            }
            status.Text = !h.Online ? "SMK not connected" : !h.ScrInfo ? "Waiting for the SMK..." : "Live · " + f;
        }

        void Render()
        {
            BitmapData bd = bmp.LockBits(new Rectangle(0, 0, Screen2.W, Screen2.H), ImageLockMode.WriteOnly, PixelFormat.Format32bppRgb);
            int[] row = new int[Screen2.W];
            lock (h.Scr) {
                for (int y = 0; y < Screen2.H; y++) {
                    for (int x = 0; x < Screen2.W; x++) {
                        int c = h.Scr[y * Screen2.W + x];
                        int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
                        row[x] = (r | r >> 5) << 16 | (g | g >> 6) << 8 | (b | b >> 5);
                    }
                    System.Runtime.InteropServices.Marshal.Copy(row, 0, bd.Scan0 + y * bd.Stride, Screen2.W);
                }
            }
            bmp.UnlockBits(bd);
            screen.Invalidate();
        }
        // (--screen-shot <picture> <png> <zoom>: the window drawn with a picture of the SMK's screen)
        public static void Shot(Helper h, string pic, string png, int zoom)
        {
            using (Bitmap src = new Bitmap(pic))
                for (int y = 0; y < Screen2.H; y++)
                    for (int x = 0; x < Screen2.W; x++) {
                        Color c = src.GetPixel(x * src.Width / Screen2.W, y * src.Height / Screen2.H);
                        h.Scr[y * Screen2.W + x] = (ushort)((c.R >> 3) << 11 | (c.G >> 2) << 5 | c.B >> 3);
                    }
            h.ScrInfo = true;
            h.ScrFrames = 1;
            using (ScreenForm f = new ScreenForm(h)) {
                f.Location = new Point(-3000, -3000);
                f.Zoom(zoom);
                f.Show();
                f.timer.Stop();
                f.Render();
                f.status.Text = "Live · 1";
                Application.DoEvents();
                using (Bitmap b = new Bitmap(f.Width, f.Height)) {
                    f.DrawToBitmap(b, new Rectangle(0, 0, f.Width, f.Height));
                    b.Save(png, ImageFormat.Png);
                }
            }
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing) {
                timer.Stop();
                timer.Dispose();
                bmp.Dispose();
            }
            base.Dispose(disposing);
        }
    }
}
