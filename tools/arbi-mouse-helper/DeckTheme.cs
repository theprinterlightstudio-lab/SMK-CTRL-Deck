// SMK CTRL Deck: dark grey title bars on every Deck window and dialog (Arbi, 2026-12-19). Windows 11: the caption's own
// colour (the panels' grey) and light text; Windows 10 (1809+): the dark mode caption. Each window once, when it is open.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    static class DeckTheme
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        const int DWMWA_USE_IMMERSIVE_DARK_MODE = 20, DWMWA_USE_IMMERSIVE_DARK_MODE_OLD = 19,
                  DWMWA_CAPTION_COLOR = 35, DWMWA_TEXT_COLOR = 36;
        static readonly Color CAPTION = Color.FromArgb(28, 28, 33), TEXT = Color.FromArgb(230, 230, 235);
        static readonly HashSet<IntPtr> done = new HashSet<IntPtr>();
        static bool started;

        public static void Start()                                 // (Program.Main) every window opened from now on
        {
            if (started) return;
            started = true;
            Application.Idle += delegate { ApplyAll(); };
        }
        public static void ApplyAll()
        {
            foreach (Form f in Application.OpenForms)
                if (f.IsHandleCreated && f.FormBorderStyle != FormBorderStyle.None && !done.Contains(f.Handle)) Apply(f);
        }
        public static void Apply(Form f)
        {
            if (!f.IsHandleCreated) return;
            IntPtr h = f.Handle;
            done.Add(h);
            f.HandleDestroyed += delegate { done.Remove(h); };
            try {
                int on = 1;
                if (DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, ref on, 4) != 0)
                    DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE_OLD, ref on, 4);
                int cap = CAPTION.R | (CAPTION.G << 8) | (CAPTION.B << 16), txt = TEXT.R | (TEXT.G << 8) | (TEXT.B << 16);
                DwmSetWindowAttribute(h, DWMWA_CAPTION_COLOR, ref cap, 4);   // (Windows 11; else refused: dark mode stays)
                DwmSetWindowAttribute(h, DWMWA_TEXT_COLOR, ref txt, 4);
            } catch (DllNotFoundException) {
            } catch (EntryPointNotFoundException) {
            }
        }
    }
}
