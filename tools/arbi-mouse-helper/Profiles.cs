// SMK CTRL Deck: PROFILES, the Stream Deck way. A profile is a folder, Documents\SMK37_Mouse\Profiles\<name>\, with
// profile.txt (id, name) and everything the Deck keeps for the SMK: patch.ini (the PATCH pages, titles, page names,
// multi-actions), pads.ini (the mouse pads), fxpages.ini, midi.ini (KNOBS + FADERS, GLOBAL), keybed.ini, thumbs\. PORTS
// (the loopbacks, the relay) stay out. One profile is ACTIVE (profile.ini): the Deck works on the files in
// Documents\SMK37_Mouse as always and copies them into the active profile's folder while nothing is unsent (no SAVE:
// edited live). The SMK keeps the active profile in its flash (it runs it without the Deck).
// SWITCH (the list, OPEN PROFILE): the active one's last state kept, the other put in the editor and sent to the SMK
// ("Save and send to SMK" as usual). NEW (from the current setup), DUPLICATE, RENAME, DELETE (to backup\deleted-profiles),
// IMPORT / EXPORT .smkProfile (one file: text, "SMKPROFILE 1", key=value lines (name, id, saved, deck), then
// "file <relative path> <base64>" a file). Each day the Deck starts: every profile exported to backup\profiles-<date>.
// The first start: the current setup becomes "Default", any .smkProfile files in Profiles\ are imported (the files kept).
// OPEN PROFILE: the Deck's plugin actions (com.arbi.deck) "p:<id>" (one a profile, by its id: a rename keeps it),
// "profile.next", "profile.prev"; a PATCH key / knob with PLUGIN ACTION set to one switches profile when used on the SMK
// (the Deck running; else the SMK shows the action as unavailable). No firmware change.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Text;
using System.Windows.Forms;

namespace ArbiMouseHelper
{
    class ProfInfo
    {
        public string Dir, Id, Name;
        public override string ToString() { return Name; }
    }

    static class SmkProfile
    {
        public const string EXT = ".smkProfile", FILTER = "SMK Profile (*.smkProfile)|*.smkProfile", INFO = "profile.txt";
        public static readonly string[] FILES = { "patch.ini", "pads.ini", "fxpages.ini", "midi.ini", "keybed.ini" };
        public static string Folder(string dataDir) { return Path.Combine(dataDir, "Profiles"); }
        public static bool IsProfile(string p) { return p != null && p.EndsWith(EXT, StringComparison.OrdinalIgnoreCase); }
        public static string ActionId(string id) { return "p:" + id; }
        static readonly Random rnd = new Random();
        public static string NewId() { lock (rnd) return rnd.Next(0x10000000, int.MaxValue).ToString("x8"); }
        public static string CleanName(string n)
        {
            n = (n ?? "").Trim();
            foreach (char c in Path.GetInvalidFileNameChars()) n = n.Replace(c, '_');
            return n.Trim('.', ' ');
        }
        public static ProfInfo ReadInfo(string dir)
        {
            string f = Path.Combine(dir, INFO);
            if (!File.Exists(f)) return null;
            ProfInfo p = new ProfInfo { Dir = dir, Name = Path.GetFileName(dir) };
            foreach (string s in File.ReadAllLines(f)) {
                if (s.StartsWith("id=")) p.Id = s.Substring(3).Trim();
                if (s.StartsWith("name=")) p.Name = s.Substring(5).Trim();
            }
            if (string.IsNullOrEmpty(p.Id) || !V2.IdOk(ActionId(p.Id))) return null;
            return p;
        }
        public static void WriteInfo(ProfInfo p)
        {
            File.WriteAllText(Path.Combine(p.Dir, INFO), "; SMK CTRL Deck profile\r\nid=" + p.Id + "\r\nname=" + p.Name + "\r\n");
        }
        public static List<ProfInfo> List(string dataDir)
        {
            List<ProfInfo> l = new List<ProfInfo>();
            string d = Folder(dataDir);
            if (Directory.Exists(d))
                foreach (string f in Directory.GetDirectories(d)) {
                    ProfInfo p = ReadInfo(f);
                    if (p != null) l.Add(p);
                }
            l.Sort((a, b) => string.Compare(a.Name, b.Name, StringComparison.OrdinalIgnoreCase));
            return l;
        }
        public static ProfInfo Find(string dataDir, string id)
        {
            return id == null ? null : List(dataDir).Find(x => x.Id == id);
        }
        // a free name (and folder): "Live Set", "Live Set 2" ..
        public static string FreeName(string dataDir, string name, string except)
        {
            name = CleanName(name);
            if (name.Length == 0) name = "Profile";
            string n = name;
            for (int i = 2; ; i++) {
                string dir = Path.Combine(Folder(dataDir), n);
                bool taken = Directory.Exists(dir) && !string.Equals(dir, except, StringComparison.OrdinalIgnoreCase);
                if (!taken) return n;
                n = name + " " + i;
            }
        }
        // a new profile: fromDir's files (the working folder, or another profile's)
        public static ProfInfo Create(string dataDir, string name, string fromDir)
        {
            name = FreeName(dataDir, name, null);
            ProfInfo p = new ProfInfo { Dir = Path.Combine(Folder(dataDir), name), Id = NewId(), Name = name };
            Directory.CreateDirectory(p.Dir);
            if (fromDir != null) Mirror(fromDir, p.Dir);
            WriteInfo(p);
            return p;
        }
        public static List<string> Parts(string dir)
        {
            List<string> l = new List<string>();
            foreach (string f in FILES) if (File.Exists(Path.Combine(dir, f))) l.Add(f);
            string th = Path.Combine(dir, "thumbs");
            if (Directory.Exists(th))
                foreach (string f in Directory.GetFiles(th)) l.Add(Path.Combine("thumbs", Path.GetFileName(f)));
            return l;
        }
        static bool SameFile(string a, string b)
        {
            if (!File.Exists(b)) return false;
            FileInfo x = new FileInfo(a), y = new FileInfo(b);
            if (x.Length != y.Length) return false;
            if (x.LastWriteTimeUtc == y.LastWriteTimeUtc) return true;
            byte[] p = File.ReadAllBytes(a), q = File.ReadAllBytes(b);
            for (int i = 0; i < p.Length; i++) if (p[i] != q[i]) return false;
            return true;
        }
        // to's parts made the same as from's (only the profile's files: patch.ini .. thumbs\); true: something changed
        public static bool Mirror(string from, string to)
        {
            bool ch = false;
            List<string> src = Parts(from);
            foreach (string f in src) {
                string a = Path.Combine(from, f), b = Path.Combine(to, f);
                if (SameFile(a, b)) continue;
                Directory.CreateDirectory(Path.GetDirectoryName(b));
                File.Copy(a, b, true);
                File.SetLastWriteTimeUtc(b, File.GetLastWriteTimeUtc(a));
                ch = true;
            }
            foreach (string f in Parts(to))
                if (!src.Contains(f)) { File.Delete(Path.Combine(to, f)); ch = true; }   // (a picture gone: gone here too)
            return ch;
        }
        // EXPORT: a profile folder as one .smkProfile file
        public static int Export(ProfInfo p, string path)
        {
            StringBuilder b = new StringBuilder();
            b.Append("SMKPROFILE 1\r\n");
            b.Append("name=" + p.Name + "\r\n");
            b.Append("id=" + p.Id + "\r\n");
            b.Append("saved=" + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss") + "\r\n");
            b.Append("deck=" + EditorForm.APP + "\r\n");
            int n = 0;
            foreach (string f in Parts(p.Dir)) {
                b.Append("file " + f.Replace('\\', '/') + " " + Convert.ToBase64String(File.ReadAllBytes(Path.Combine(p.Dir, f))) + "\r\n");
                n++;
            }
            Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(path)));
            string tmp = path + ".tmp";
            File.WriteAllText(tmp, b.ToString(), Encoding.ASCII);
            if (File.Exists(path)) File.Delete(path);
            File.Move(tmp, path);
            return n;
        }
        // a .smkProfile read: its key=value lines, its files (relative path -> bytes); null: not a profile
        public static Dictionary<string, byte[]> Read(string path, Dictionary<string, string> info)
        {
            Dictionary<string, byte[]> files = new Dictionary<string, byte[]>(StringComparer.OrdinalIgnoreCase);
            string[] lines = File.ReadAllLines(path, Encoding.ASCII);
            if (lines.Length == 0 || lines[0].Trim() != "SMKPROFILE 1") return null;
            for (int i = 1; i < lines.Length; i++) {
                string s = lines[i];
                if (s.StartsWith("file ")) {
                    string[] p = s.Split(' ');
                    if (p.Length != 3) continue;
                    string rel = p[1].Replace('/', '\\');
                    if (rel.Contains("..") || Path.IsPathRooted(rel)) continue;            // (only names in the profile)
                    bool ok = Array.IndexOf(FILES, rel.ToLowerInvariant()) >= 0 ||
                              (rel.StartsWith("thumbs\\", StringComparison.OrdinalIgnoreCase) && rel.IndexOf('\\', 7) < 0);
                    if (!ok) continue;
                    try { files[rel] = Convert.FromBase64String(p[2]); } catch (FormatException) { }
                } else {
                    int e = s.IndexOf('=');
                    if (e > 0 && info != null) info[s.Substring(0, e)] = s.Substring(e + 1);
                }
            }
            return files;
        }
        // IMPORT: a .smkProfile as a new profile folder (its id kept unless a profile has it; the name made free)
        public static ProfInfo Import(string dataDir, string path)
        {
            Dictionary<string, string> info = new Dictionary<string, string>();
            Dictionary<string, byte[]> files = Read(path, info);
            if (files == null) return null;
            string name;
            if (!info.TryGetValue("name", out name) || CleanName(name).Length == 0) name = Path.GetFileNameWithoutExtension(path);
            ProfInfo p = Create(dataDir, name, null);
            string id;
            if (info.TryGetValue("id", out id) && V2.IdOk(ActionId(id)) && Find(dataDir, id) == null) p.Id = id;
            foreach (KeyValuePair<string, byte[]> kv in files) {
                string to = Path.Combine(p.Dir, kv.Key);
                Directory.CreateDirectory(Path.GetDirectoryName(to));
                File.WriteAllBytes(to, kv.Value);
            }
            WriteInfo(p);
            return p;
        }
        public static ProfInfo Rename(string dataDir, ProfInfo p, string name)
        {
            name = FreeName(dataDir, name, p.Dir);
            string to = Path.Combine(Folder(dataDir), name);
            if (!string.Equals(to, p.Dir, StringComparison.OrdinalIgnoreCase)) {
                if (string.Equals(to, p.Dir, StringComparison.OrdinalIgnoreCase)) { }
                else if (string.Equals(Path.GetFullPath(to), Path.GetFullPath(p.Dir), StringComparison.OrdinalIgnoreCase)) {
                    Directory.Move(p.Dir, p.Dir + ".rename");        // (only its case changed)
                    Directory.Move(p.Dir + ".rename", to);
                } else Directory.Move(p.Dir, to);
            }
            p.Dir = to;
            p.Name = name;
            WriteInfo(p);
            return p;
        }
        // DELETE: the folder moved to backup\deleted-profiles\<name>-<date> (nothing lost)
        public static string Delete(string dataDir, ProfInfo p)
        {
            string to = Path.Combine(dataDir, "backup", "deleted-profiles", p.Name + "-" + DateTime.Now.ToString("yyyyMMdd-HHmmss"));
            Directory.CreateDirectory(Path.GetDirectoryName(to));
            Directory.Move(p.Dir, to);
            return to;
        }
        // once a day: every profile exported to backup\profiles-<date> (null: done already today)
        public static string DailyBackup(string dataDir)
        {
            string d = Path.Combine(dataDir, "backup", "profiles-" + DateTime.Now.ToString("yyyyMMdd"));
            if (Directory.Exists(d)) return null;
            List<ProfInfo> l = List(dataDir);
            if (l.Count == 0) return null;
            Directory.CreateDirectory(d);
            foreach (ProfInfo p in l) Export(p, Path.Combine(d, p.Name + EXT));
            return d;
        }
        // the first start: the current setup as "Default" (active), any .smkProfile in Profiles\ imported; its id back
        public static string Migrate(string dataDir)
        {
            if (List(dataDir).Count > 0) return null;
            ProfInfo def = Create(dataDir, "Default", dataDir);
            string d = Folder(dataDir);
            foreach (string f in Directory.GetFiles(d))
                if (IsProfile(f)) {
                    try { Import(dataDir, f); } catch (Exception) { }
                }
            return def.Id;
        }
    }

    // the active profile, the plugin actions
    partial class Helper
    {
        public string ProfileId;                                    // the active profile (profile.ini)
        public Action<string> ProfileOpen;                          // the editor's: switch to this profile id (any thread)
        string PDir { get { return P.Path == null ? null : Path.GetDirectoryName(P.Path); } }
        public void ProfileKeep()
        {
            if (PDir == null) return;
            try {
                File.WriteAllText(Path.Combine(PDir, "profile.ini"),
                                  "; SMK CTRL Deck: the active profile (Profiles\\<name>\\profile.txt)\r\ncurrent=" + (ProfileId ?? "") + "\r\n");
            } catch (IOException) {
            }
        }
        public ProfInfo ProfileActive() { return PDir == null ? null : SmkProfile.Find(PDir, ProfileId); }
        public void ProfileInit()
        {
            if (PDir == null) return;
            try {
                string m = SmkProfile.Migrate(PDir);
                foreach (string s in File.Exists(Path.Combine(PDir, "profile.ini")) ? File.ReadAllLines(Path.Combine(PDir, "profile.ini")) : new string[0])
                    if (s.StartsWith("current=") && s.Length > 8) ProfileId = s.Substring(8).Trim();
                if (m != null) ProfileId = m;
                if (ProfileActive() == null) {
                    List<ProfInfo> l = SmkProfile.List(PDir);
                    ProfileId = l.Count > 0 ? l[0].Id : null;
                }
                ProfileKeep();
                SmkProfile.DailyBackup(PDir);
            } catch (Exception e) {
                Program.Log("profiles: " + e.Message);
            }
            ProfileActions();
            Companion.Load(PDir);                                   // (Companion.cs: its actions; the Satellite if on)
            CompanionScan();
            SatActions();
            SatStart();
        }
        // the plugin actions: next / previous, one a profile (a new one: added; a gone one: unavailable)
        public void ProfileActions()
        {
            string dir = PDir;
            if (dir == null) return;
            V2Add(DeckPlugin.ID, "profile.next", delegate(V2Trigger t) { return ProfileStep(dir, t, 1); });
            V2Add(DeckPlugin.ID, "profile.prev", delegate(V2Trigger t) { return ProfileStep(dir, t, -1); });
            foreach (ProfInfo p in SmkProfile.List(dir)) {
                string id = p.Id;
                V2Action a = null;
                a = V2Add(DeckPlugin.ID, SmkProfile.ActionId(id), delegate(V2Trigger t) {
                    if (t.Type != V2.T_PRESS) return V2.SUCCESS;
                    ProfInfo q = SmkProfile.Find(dir, id);
                    if (q == null || ProfileOpen == null) return V2.UNAVAILABLE;
                    V2Feedback(a, "LOAD " + q.Name);
                    ProfileOpen(id);
                    return V2.SUCCESS;
                });
            }
        }
        byte ProfileStep(string dir, V2Trigger t, int by)
        {
            if (t.Type != V2.T_PRESS && t.Type != V2.T_TURN) return V2.SUCCESS;
            if (t.Type == V2.T_TURN) by = t.Value > 0 ? 1 : -1;
            List<ProfInfo> l = SmkProfile.List(dir);
            if (l.Count == 0 || ProfileOpen == null) return V2.UNAVAILABLE;
            int i = l.FindIndex(x => x.Id == ProfileId);
            i = i < 0 ? (by > 0 ? 0 : l.Count - 1) : (i + by + l.Count) % l.Count;
            ProfileOpen(l[i].Id);
            return V2.SUCCESS;
        }
        // pads.ini / fxpages.ini put back from a profile: read again, sent to the SMK (now, or when it connects)
        public void ProfileReload()
        {
            lock (this) {
                try { P.Load(); } catch (Exception) { }
                try { F.Load(); } catch (Exception) { }
                P.PendingSync = 1;
                P.PendingTitles = 0xFFFF;
                SendMap();
                SendFxMap();
            }
        }
    }

    partial class EditorForm
    {
        ComboBox prof;
        bool profFilling;
        Timer profT;
        ContextMenuStrip profMenu;
        string DataDir { get { return Path.GetDirectoryName(h.P.Path); } }
        void BuildProfiles()
        {
            Label pl = L(this, "PROFILE", 148, 718, 58, DIM, 8.5f, true);
            pl.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            prof = C(this, 208, 713, 196);
            prof.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            prof.MaxDropDownItems = 20;
            prof.SelectedIndexChanged += delegate {
                if (profFilling) return;
                ProfInfo p = prof.SelectedItem as ProfInfo;
                if (p != null && p.Id != h.ProfileId) ProfileSwitch(p.Id, true);
                else ProfileFill();
            };
            Button nw = B(this, "+ NEW", 410, 711, 64, 30, delegate { ProfileNew(false); });
            nw.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            Button more = B(this, "MORE  ▾", 478, 711, 78, 30, null);
            more.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            profMenu = new ContextMenuStrip();
            profMenu.Items.Add("Duplicate", null, delegate { ProfileNew(true); });
            profMenu.Items.Add("Rename…", null, delegate { ProfileRename(); });
            profMenu.Items.Add("Delete…", null, delegate { ProfileDelete(); });
            profMenu.Items.Add(new ToolStripSeparator());
            profMenu.Items.Add("Import .smkProfile…", null, delegate { ProfileImport(); });
            profMenu.Items.Add("Export .smkProfile…", null, delegate { ProfileExport(); });
            profMenu.Items.Add(new ToolStripSeparator());
            profMenu.Items.Add("Open the Profiles folder", null, delegate {
                try { Process.Start("explorer.exe", "\"" + SmkProfile.Folder(DataDir) + "\""); } catch (Exception) { }
            });
            more.Click += delegate { profMenu.Show(more, new Point(0, -profMenu.PreferredSize.Height)); };
            dirty.SetBounds(562, 718, 150, 20);
            dirty.Font = new Font("Segoe UI", 8.5f, FontStyle.Bold);
            hint.SetBounds(716, 712, 112, 34);
            hint.Font = new Font("Segoe UI", 7.5f);
            hint.AutoEllipsis = true;
            if (h.ProfileId == null) h.ProfileInit();
            h.ProfileOpen = delegate(string id) {
                if (IsHandleCreated) BeginInvoke((MethodInvoker)delegate { ProfileSwitch(id, false); });
            };
            profT = new Timer();
            profT.Interval = 2000;                                  // (edited live: the working files into the active profile)
            profT.Tick += delegate { ProfileMirror(); };
            profT.Start();
            ProfileFill();
        }
        // the working files into the active profile's folder, while nothing is unsent (else the profile would get what
        // the SMK has not yet)
        public bool ProfileMirror()
        {
            if (Dirty) return false;
            ProfInfo p = h.ProfileActive();
            if (p == null) return false;
            try { return SmkProfile.Mirror(DataDir, p.Dir); } catch (Exception) { return false; }
        }
        // a PROFILES action's meaning ("p:<id>", profile.next / .prev); null: not one
        public string ProfileActionName(string action)
        {
            string cn = CompanionActionName(action);
            if (cn != null) return cn;
            if (action == "profile.next") return "NEXT PROFILE";
            if (action == "profile.prev") return "PREVIOUS PROFILE";
            if (action == null || !action.StartsWith("p:")) return null;
            ProfInfo p = SmkProfile.Find(DataDir, action.Substring(2));
            return "OPEN PROFILE: " + (p != null ? p.Name : "(a deleted profile)");
        }
        void ProfileFill()
        {
            profFilling = true;
            prof.Items.Clear();
            foreach (ProfInfo p in SmkProfile.List(DataDir)) {
                prof.Items.Add(p);
                if (p.Id == h.ProfileId) prof.SelectedIndex = prof.Items.Count - 1;
            }
            profFilling = false;
        }
        void ProfileChanged()
        {
            h.ProfileKeep();
            h.ProfileActions();
            ProfileFill();
            if (atree != null) FillPatchActions();
        }
        // NEW: the current setup as a new profile (it becomes the active one); DUPLICATE: the same, named "<name> copy"
        void ProfileNew(bool dup)
        {
            ProfInfo cur = h.ProfileActive();
            string n = NameAsk.Ask(this, dup ? "Duplicate profile" : "New profile",
                                   dup && cur != null ? cur.Name + " copy" : "New Profile", dup ? "DUPLICATE" : "CREATE");
            if (n == null) return;
            if (Dirty) SaveSend();
            ProfileMirror();
            try {
                ProfInfo p = SmkProfile.Create(DataDir, n, DataDir);
                h.ProfileId = p.Id;
                ProfileChanged();
                status.Text = "Profile \"" + p.Name + "\" made from the current setup; it is the active one now.";
            } catch (Exception e) {
                status.Text = "Profile not made: " + e.Message;
            }
        }
        void ProfileRename()
        {
            ProfInfo p = h.ProfileActive();
            if (p == null) return;
            string n = NameAsk.Ask(this, "Rename profile", p.Name, "RENAME");
            if (n == null) return;
            try {
                SmkProfile.Rename(DataDir, p, n);
                ProfileChanged();
                status.Text = "Renamed to \"" + p.Name + "\" (its OPEN PROFILE keys still open it).";
            } catch (Exception e) {
                status.Text = "Not renamed: " + e.Message;
            }
        }
        void ProfileDelete()
        {
            ProfInfo p = h.ProfileActive();
            List<ProfInfo> l = SmkProfile.List(DataDir);
            if (p == null) return;
            if (l.Count < 2) { status.Text = "The last profile stays (make another first)."; return; }
            if (MessageBox.Show(this, "Delete the profile \"" + p.Name + "\"?\n\nIt is moved to Documents\\SMK37_Mouse\\backup\\deleted-profiles " +
                                "(nothing lost). The next profile becomes the active one and is sent to the SMK.",
                                "Delete profile", MessageBoxButtons.OKCancel, MessageBoxIcon.Question) != DialogResult.OK) return;
            int i = l.FindIndex(x => x.Id == p.Id);
            ProfInfo next = l[(i + 1) % l.Count];
            try {
                string to = SmkProfile.Delete(DataDir, p);
                h.ProfileId = null;
                ProfileLoad(next);
                status.Text = "\"" + p.Name + "\" moved to " + to + ". " + status.Text;
            } catch (Exception e) {
                status.Text = "Not deleted: " + e.Message;
            }
        }
        void ProfileImport()
        {
            using (OpenFileDialog d = new OpenFileDialog()) {
                d.Filter = SmkProfile.FILTER + "|All files|*.*";
                if (d.ShowDialog(this) != DialogResult.OK) return;
                try {
                    ProfInfo p = SmkProfile.Import(DataDir, d.FileName);
                    if (p == null) { status.Text = "Not an SMK profile: " + Path.GetFileName(d.FileName); return; }
                    ProfileChanged();
                    if (MessageBox.Show(this, "Imported as \"" + p.Name + "\". Switch to it now (and send it to the SMK)?", "Import profile",
                                        MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes) ProfileSwitch(p.Id, false);
                } catch (Exception e) {
                    status.Text = "Not imported: " + e.Message;
                }
            }
        }
        void ProfileExport()
        {
            ProfInfo p = h.ProfileActive();
            if (p == null) return;
            if (Dirty) SaveSend();
            ProfileMirror();
            using (SaveFileDialog d = new SaveFileDialog()) {
                d.Filter = SmkProfile.FILTER;
                d.DefaultExt = "smkProfile";
                d.AddExtension = true;
                d.FileName = p.Name + SmkProfile.EXT;
                if (d.ShowDialog(this) != DialogResult.OK) return;
                try {
                    string f = SmkProfile.IsProfile(d.FileName) ? d.FileName : d.FileName + SmkProfile.EXT;
                    int n = SmkProfile.Export(p, f);
                    status.Text = "Exported \"" + p.Name + "\" (" + n + " files) to " + f;
                } catch (Exception e) {
                    status.Text = "Not exported: " + e.Message;
                }
            }
        }
        // SWITCH: the active profile's last state kept, the other one into the editor and to the SMK
        public void ProfileSwitch(string id, bool ask)
        {
            ProfInfo p = SmkProfile.Find(DataDir, id);
            if (p == null) { ProfileFill(); return; }
            if (ask && Dirty && MessageBox.Show(this, "You have unsent changes. Switch to \"" + p.Name + "\" anyway? (they are dropped)",
                                                "Switch profile", MessageBoxButtons.OKCancel, MessageBoxIcon.Question) != DialogResult.OK) {
                ProfileFill();
                return;
            }
            ProfileMirror();
            ProfileLoad(p);
        }
        // a profile into the Deck: the editor's staged copies (PATCH, MIDI CTRL, GLOBAL, keybed) and the helper's files
        // (pads, FX pages, thumbs), then Save and send; it is the active one
        public void ProfileLoad(ProfInfo pf)
        {
            Stopwatch sw = Stopwatch.StartNew();
            Dictionary<string, byte[]> files = new Dictionary<string, byte[]>(StringComparer.OrdinalIgnoreCase);
            try {
                foreach (string f in SmkProfile.Parts(pf.Dir)) files[f] = File.ReadAllBytes(Path.Combine(pf.Dir, f));
            } catch (Exception e) {
                status.Text = "Profile not read: " + e.Message;
                return;
            }
            staged.Clear();                                         // (unsent edits: replaced by the profile)
            pageNames = new string[16];
            stagedCtl.Clear();
            stagedGlob = null;
            stagedKb = null;
            PatchRevert();
            List<string> skipped = new List<string>();
            try {
                byte[] b;
                if (files.TryGetValue("patch.ini", out b)) {
                    PatchBook pb = new PatchBook(Path.Combine(pf.Dir, "patch.ini"));
                    pb.Path = h.PB.Path;
                    ppWork = pb;
                    ppDirty = true;
                }
                if (files.ContainsKey("midi.ini")) {
                    MidiCtl mc = new MidiCtl(Path.Combine(pf.Dir, "midi.ini"));
                    for (int g = 0; g < MidiCtl.N; g++)
                        if (mc.Known[g] && !MidiCtl.Same(mc.C[g], h.M.C[g])) stagedCtl[g] = (byte[])mc.C[g].Clone();
                    if (mc.GKnown && !MidiCtl.Same(mc.G, h.M.G)) stagedGlob = (byte[])mc.G.Clone();
                }
                if (files.ContainsKey("keybed.ini")) {
                    KeyBed kb = new KeyBed(Path.Combine(pf.Dir, "keybed.ini"));
                    kb.IniPath = h.K.IniPath;
                    if (kb.Known) stagedKb = kb;
                }
                bool own = false;                                   // (the helper's own: written in place, read again)
                foreach (string f in SmkProfile.Parts(DataDir))     // (pictures the profile has not: gone from the working set)
                    if (f.StartsWith("thumbs\\") && !files.ContainsKey(f)) { File.Delete(Path.Combine(DataDir, f)); own = true; }
                foreach (KeyValuePair<string, byte[]> kv in files) {
                    if (kv.Key == "patch.ini" || kv.Key == "midi.ini" || kv.Key == "keybed.ini") continue;
                    string to = Path.Combine(DataDir, kv.Key);
                    Directory.CreateDirectory(Path.GetDirectoryName(to));
                    File.WriteAllBytes(to, kv.Value);
                    own = true;
                }
                if (own) h.ProfileReload();
            } catch (Exception e) {
                skipped.Add(e.Message);
            }
            h.ProfileId = pf.Id;
            ProfileChanged();
            if (PSelIdx >= 0) PSelect(PSelKind, PSelIdx);
            SaveSend();
            sw.Stop();
            status.Text = "Profile \"" + pf.Name + "\" in " + sw.ElapsedMilliseconds + " ms. " + status.Text +
                          (skipped.Count > 0 ? "  Skipped: " + string.Join("; ", skipped.ToArray()) : "");
            Program.Log("profile " + pf.Name + " (" + pf.Id + ") switched to in " + sw.ElapsedMilliseconds + " ms");
        }
    }

    // a name asked (NEW, DUPLICATE, RENAME), in the Deck's colours
    class NameAsk : Form
    {
        static readonly Color BG = Color.FromArgb(24, 24, 27), PANEL = Color.FromArgb(34, 34, 40), TXT = Color.FromArgb(230, 230, 235),
                              DIM = Color.FromArgb(130, 130, 140), ACC = Color.FromArgb(150, 20, 26);
        TextBox name;
        public string Result;
        public NameAsk(string title, string current, string ok)
        {
            Text = title;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MinimizeBox = MaximizeBox = false;
            StartPosition = FormStartPosition.CenterParent;
            ShowInTaskbar = false;
            BackColor = BG;
            ForeColor = TXT;
            Font = new Font("Segoe UI", 9.5f);
            ClientSize = new Size(420, 150);
            Label t = new Label();
            t.Text = title.ToUpperInvariant();
            t.Font = new Font("Segoe UI", 12f, FontStyle.Bold);
            t.SetBounds(16, 12, 390, 26);
            Controls.Add(t);
            Label nl = new Label();
            nl.Text = "NAME";
            nl.ForeColor = DIM;
            nl.SetBounds(16, 54, 50, 20);
            Controls.Add(nl);
            name = new TextBox();
            name.BackColor = PANEL;
            name.ForeColor = TXT;
            name.BorderStyle = BorderStyle.FixedSingle;
            name.SetBounds(70, 50, 334, 26);
            name.Text = current ?? "";
            name.SelectAll();
            Controls.Add(name);
            Button okb = Btn(ok, 216, 100, 92, ACC);
            okb.Click += delegate {
                if (SmkProfile.CleanName(name.Text).Length == 0) { name.Focus(); return; }
                Result = SmkProfile.CleanName(name.Text);
                Close();
            };
            Button cancel = Btn("Cancel", 312, 100, 92, PANEL);
            cancel.Click += delegate { Close(); };
            AcceptButton = okb;
            CancelButton = cancel;
        }
        Button Btn(string s, int x, int y, int w, Color c)
        {
            Button b = new Button();
            b.Text = s;
            b.FlatStyle = FlatStyle.Flat;
            b.FlatAppearance.BorderColor = Color.FromArgb(70, 70, 78);
            b.BackColor = c;
            b.ForeColor = TXT;
            b.Font = new Font("Segoe UI", 9.5f, FontStyle.Bold);
            b.SetBounds(x, y, w, 32);
            Controls.Add(b);
            return b;
        }
        public static string Ask(IWin32Window owner, string title, string current, string ok)
        {
            using (NameAsk d = new NameAsk(title, current, ok)) { d.ShowDialog(owner); return d.Result; }
        }
        // (--name-shot <png> <title> <name> <ok>: drawn)
        public static void Shot(string png, string title, string current, string ok)
        {
            using (NameAsk d = new NameAsk(title, current, ok)) {
                d.StartPosition = FormStartPosition.Manual;
                d.Location = new Point(-2000, -2000);
                d.Show();
                Application.DoEvents();
                using (Bitmap b = new Bitmap(d.Width, d.Height)) {
                    d.DrawToBitmap(b, new Rectangle(0, 0, d.Width, d.Height));
                    b.Save(png, System.Drawing.Imaging.ImageFormat.Png);
                }
            }
        }
    }
}
