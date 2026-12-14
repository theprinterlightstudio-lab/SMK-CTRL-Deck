// SPDX-License-Identifier: GPL-3.0-only
// SMK Screen Preview: floating window showing live 240x240 display from SMK

using System;
using System.Drawing;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    class ScreenForm : Form
    {
        PictureBox screen;
        Bitmap screenBuffer;
        bool dataReady;
        ushort[] screenData;  // RGB565 framebuffer from SMK

        public ScreenForm()
        {
            Text = "SMK Screen";
            FormBorderStyle = FormBorderStyle.FixedToolWindow;
            ShowIcon = false;
            StartPosition = FormStartPosition.Manual;
            Size = new Size(260, 300);
            BackColor = Color.FromArgb(20, 20, 20);
            TopMost = false;

            // Screen display area
            screen = new PictureBox();
            screen.BackColor = Color.Black;
            screen.SizeMode = PictureBoxSizeMode.StretchImage;
            screen.SetBounds(5, 5, 240, 240);
            screen.BorderStyle = BorderStyle.FixedSingle;
            Controls.Add(screen);

            // Status label
            Label status = new Label();
            status.Text = "Waiting for SMK...";
            status.ForeColor = Color.FromArgb(150, 150, 150);
            status.Font = new Font("Segoe UI", 8f);
            status.SetBounds(5, 250, 240, 20);
            status.BackColor = Color.Transparent;
            Controls.Add(status);

            // Initialize framebuffer
            screenBuffer = new Bitmap(240, 240, System.Drawing.Imaging.PixelFormat.Format24bppRgb);
            screenData = new ushort[240 * 240];
            dataReady = false;
        }

        public void UpdateScreen(ushort[] rgb565Data)
        {
            if (rgb565Data == null || rgb565Data.Length != 240 * 240)
                return;

            screenData = rgb565Data;
            dataReady = true;
            RenderScreen();
        }

        void RenderScreen()
        {
            if (!dataReady || screenData == null)
                return;

            try
            {
                // Create new bitmap for fast rendering
                if (screenBuffer != null)
                    screenBuffer.Dispose();

                screenBuffer = new Bitmap(240, 240, System.Drawing.Imaging.PixelFormat.Format32bppRgb);

                // Lock for direct pixel access (much faster than SetPixel)
                var bd = screenBuffer.LockBits(
                    new System.Drawing.Rectangle(0, 0, 240, 240),
                    System.Drawing.Imaging.ImageLockMode.WriteOnly,
                    System.Drawing.Imaging.PixelFormat.Format32bppRgb);

                int stride = bd.Stride;
                byte[] pixelData = new byte[stride * 240];

                for (int y = 0; y < 240; y++)
                {
                    for (int x = 0; x < 240; x++)
                    {
                        ushort rgb565 = screenData[y * 240 + x];
                        byte r = (byte)((rgb565 >> 11) << 3);
                        byte g = (byte)(((rgb565 >> 5) & 0x3F) << 2);
                        byte b = (byte)((rgb565 & 0x1F) << 3);

                        int idx = y * stride + x * 4;
                        pixelData[idx + 0] = b;      // BGR order
                        pixelData[idx + 1] = g;
                        pixelData[idx + 2] = r;
                        pixelData[idx + 3] = 255;    // Alpha
                    }
                }

                System.Runtime.InteropServices.Marshal.Copy(pixelData, 0, bd.Scan0, pixelData.Length);
                screenBuffer.UnlockBits(bd);

                screen.Image = screenBuffer;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine("Screen render error: " + ex.Message);
            }
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing && screenBuffer != null)
                screenBuffer.Dispose();
            base.Dispose(disposing);
        }
    }
}
