// Denmark-installer.exe: fetches the newest release, checks every part against its checksum, unpacks it, makes shortcuts and can remove it all again.
// Needs only the .NET Framework that is part of Windows 10 and 11. No administrator rights: everything goes in the user's own folders.
// /silent /dir="..." /noshortcuts   /uninstall [/silent] [/keep]   /from="folder" takes the parts from there when they are there (for tests)
using System; using System.Collections.Generic; using System.ComponentModel; using System.Diagnostics; using System.Drawing; using System.IO; using System.IO.Compression; using System.Linq; using System.Net; using System.Reflection; using System.Security.Cryptography; using System.Text; using System.Threading; using System.Web.Script.Serialization; using System.Windows.Forms; using Microsoft.Win32;
[assembly: AssemblyTitle("Denmark installer")] [assembly: AssemblyProduct("Denmark")] [assembly: AssemblyVersion("1.0.0.0")]
class Part { public string Name, Url, Sha; public long Size; }
class Stop : Exception { public Stop(string s) : base(s) { } }
static class Setup
{
	public const string Repo = "https://github.com/madskristiansen/gta-naestved/releases/", Key = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\DenmarkNaestved", Un = "Afinstaller.exe";
	static readonly string[] Ours = { "Denmark", "Engine", "data", "Update" }, Files = { "Denmark.exe", "Update.ps1", "Update.log", "LAES MIG.txt", "LICENSES.md", "NOTICES.txt", "version.json", Un };
	public static string From = ""; public static volatile bool Cancel; static string LogF;
	public static string Default { get { return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Programs", "Denmark"); } }
	static string Opt(string[] a, string n) { var x = a.FirstOrDefault(s => s.StartsWith("/" + n + "=", StringComparison.OrdinalIgnoreCase)); return x == null ? null : x.Substring(n.Length + 2).Trim('"'); }
	static bool Has(string[] a, string n) { return a.Any(s => s.Equals("/" + n, StringComparison.OrdinalIgnoreCase)); }
	public static void Log(string s) { try { File.AppendAllText(LogF, DateTime.Now.ToString("s") + " " + s + "\r\n"); } catch { } }
	[STAThread] static int Main(string[] a)
	{
		LogF = Path.Combine(Path.GetTempPath(), "Denmark-installer.log"); ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12; ServicePointManager.DefaultConnectionLimit = 4; Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
		From = Opt(a, "from") ?? ""; bool silent = Has(a, "silent"); string me = Assembly.GetExecutingAssembly().Location;
		foreach (var o in Directory.GetFiles(Path.GetTempPath(), "Denmark-afinstaller-*.exe")) if (!o.Equals(me, StringComparison.OrdinalIgnoreCase)) try { File.Delete(o); } catch { } // the one that did an earlier removal cannot delete itself
		try
		{
			if (Has(a, "uninstall") || Path.GetFileName(me).Equals(Un, StringComparison.OrdinalIgnoreCase)) return Begone(a, me, silent);
			if (Opt(a, "remove") != null) { Remove(Opt(a, "remove"), Has(a, "keep")); if (!silent) MessageBox.Show("Denmark er afinstalleret.", "Denmark"); return 0; }
			if (silent) { Install(Opt(a, "dir") ?? Default, !Has(a, "noshortcuts"), !Has(a, "noshortcuts"), (s, f) => { }); return 0; }
			Application.Run(new Window(Opt(a, "dir"))); return 0;
		}
		catch (Exception e) { Log("FAILED " + e); if (!silent) MessageBox.Show(e.Message, "Denmark", MessageBoxButtons.OK, MessageBoxIcon.Error); return 1; }
	}
	static bool IsGame(string d) { return File.Exists(Path.Combine(d, "version.json")) && File.Exists(Path.Combine(d, @"Denmark\Binaries\Win64\Denmark.exe")); }
	static bool IsPart(string d) { return File.Exists(Path.Combine(d, ".installing")); }
	/// The folder to use: never one that holds something else.
	public static string Target(string d)
	{
		if (string.IsNullOrWhiteSpace(d)) throw new Stop("Vælg en mappe."); d = Path.GetFullPath(d.Trim()).TrimEnd('\\'); if (d.StartsWith(@"\\")) throw new Stop("Spillet skal ligge på en disk i computeren, ikke på et netværksdrev.");
		if (d.Length < 3 || Directory.Exists(d) && Directory.EnumerateFileSystemEntries(d).Any() && !IsGame(d) && !IsPart(d)) d = Path.Combine(d.EndsWith(":") ? d + "\\" : d, "Denmark");
		if (Directory.Exists(d) && Directory.EnumerateFileSystemEntries(d).Any() && !IsGame(d) && !IsPart(d)) throw new Stop("Mappen " + d + " indeholder noget andet. Vælg en tom mappe.");
		if (d.Length > 120) throw new Stop("Mappens navn er for langt. Vælg en kortere."); return d;
	}
	static void NotRunning(string d) { foreach (var p in Process.GetProcessesByName("Denmark")) { string f = null; try { f = p.MainModule.FileName; } catch { } if (f != null && f.StartsWith(d + "\\", StringComparison.OrdinalIgnoreCase)) throw new Stop("Spillet kører. Luk det først."); } }
	static HttpWebResponse Ask(string u, long at) { var r = (HttpWebRequest)WebRequest.Create(u); r.UserAgent = "denmark-installer/1.0"; r.Timeout = r.ReadWriteTimeout = 30000; if (at > 0) r.AddRange(at); return (HttpWebResponse)r.GetResponse(); }
	static T Try<T>(Func<T> f) { for (int i = 0; ; i++) try { return f(); } catch (Exception e) { if (e is Stop || i >= 5) throw e is Stop ? e : new Stop("Kunne ikke hente spillet. Tjek netforbindelsen, og prøv igen.\n\n" + e.Message); Log("again: " + e.Message); for (int k = 0; k < 10 * (i + 1); k++) { if (Cancel) throw new Stop("Afbrudt"); Thread.Sleep(200); } } }
	public static void Install(string dir, bool desk, bool menu, Action<string, double> say)
	{
		dir = Target(dir); NotRunning(dir); if (!Environment.Is64BitOperatingSystem || Environment.OSVersion.Version.Major < 6) throw new Stop("Spillet kræver 64-bit Windows 10 eller 11."); say("Finder den nyeste version...", 0);
		string txt = Try(() => { string l = Path.Combine(From, "version.json"); if (From != "") return File.ReadAllText(l, Encoding.UTF8); using (var r = Ask(Repo + "latest/download/version.json", 0)) using (var s = new StreamReader(r.GetResponseStream(), Encoding.UTF8)) return s.ReadToEnd(); });
		var j = new JavaScriptSerializer { MaxJsonLength = 1 << 26 }.Deserialize<Dictionary<string, object>>(txt); var parts = new List<Part>(); string ver = (string)j["version"];
		foreach (Dictionary<string, object> p in (System.Collections.IEnumerable)j["parts"])
		{ // only from our own releases, with plain names
			var q = new Part { Name = (string)p["name"], Url = (string)p["url"], Sha = (string)p["sha256"], Size = Convert.ToInt64(p["size"]) }; if (!q.Url.StartsWith(Repo + "download/") || q.Url.Contains("..") || q.Sha.Length != 64 || q.Name.Any(c => !(c < 128 && char.IsLetterOrDigit(c)) && c != '.' && c != '-')) throw new Stop("Udgivelsen ser forkert ud."); parts.Add(q);
		}
		long total = parts.Sum(p => p.Size), need = total * 2 + parts.Max(p => p.Size) + (300L << 20); var dr = new DriveInfo(Path.GetPathRoot(dir)); if (dr.AvailableFreeSpace < need) throw new Stop(string.Format("Der mangler plads på {0} Spillet skal bruge {1:0.0} GB, mens det bliver installeret, og der er {2:0.0} GB fri.", dr.Name, need / 1e9, dr.AvailableFreeSpace / 1e9));
		Directory.CreateDirectory(dir); File.WriteAllText(Path.Combine(dir, ".installing"), ver); string tmp = Path.Combine(dir, "Update"); Directory.CreateDirectory(tmp); Log("version " + ver + " to " + dir); long done = 0;
		foreach (var p in parts)
		{
			string f = Path.Combine(tmp, p.Name), local = From == "" ? "" : Path.Combine(From, p.Name); long before = done; var clock = Stopwatch.StartNew();
			if (local != "" && File.Exists(local)) File.Copy(local, f, true);
			for (int go = 0; ; go++)
			{ // a broken connection carries on where it stopped, also after a restart of this program
				Try(() =>
				{
					long at = File.Exists(f) ? new FileInfo(f).Length : 0; if (at == p.Size) return 0; if (at > p.Size) { File.Delete(f); at = 0; }
					using (var r = Ask(p.Url, at)) { if (at > 0 && r.StatusCode != HttpStatusCode.PartialContent) at = 0; using (var i = r.GetResponseStream()) using (var o = new FileStream(f, at > 0 ? FileMode.Append : FileMode.Create)) { var b = new byte[1 << 17]; int n; long first = at; clock.Restart(); double shown = -1; while ((n = i.Read(b, 0, b.Length)) > 0) { if (Cancel) throw new Stop("Afbrudt"); o.Write(b, 0, n); at += n; double t = clock.Elapsed.TotalSeconds; if (t - shown > .25) { shown = t; say(string.Format("Henter {0:0} af {1:0} MB{2}", (before + at) / 1e6, total / 1e6, t > 2 ? string.Format("   {0:0.0} MB/s", (at - first) / 1e6 / t) : ""), .9 * (before + at) / total); } } } }
					if (new FileInfo(f).Length < p.Size) throw new IOException("forbindelsen blev afbrudt"); return 0;
				});
				string h; using (var s = File.OpenRead(f)) using (var k = SHA256.Create()) h = BitConverter.ToString(k.ComputeHash(s)).Replace("-", ""); if (h.Equals(p.Sha, StringComparison.OrdinalIgnoreCase)) break; File.Delete(f); Log("wrong checksum " + p.Name); if (go >= 1) throw new Stop("En hentet fil er beskadiget. Prøv igen senere.");
			}
			done += p.Size;
		}
		int at2 = 0; foreach (var p in parts)
		{
			string f = Path.Combine(tmp, p.Name); using (var z = ZipFile.OpenRead(f)) foreach (var e in z.Entries)
			{
				if (Cancel) throw new Stop("Afbrudt"); string to = Path.GetFullPath(Path.Combine(dir, e.FullName)); if (!to.StartsWith(dir + "\\", StringComparison.OrdinalIgnoreCase)) throw new Stop("Udgivelsen ser forkert ud."); if (e.Name == "") continue;
				Directory.CreateDirectory(Path.GetDirectoryName(to)); e.ExtractToFile(to, true); at2++; if (at2 % 20 == 0) say("Pakker ud...", .9 + .1 * parts.IndexOf(p) / parts.Count);
			}
			File.Delete(f); Log("unpacked " + p.Name);
		}
		string un = Path.Combine(dir, Un), me = Assembly.GetExecutingAssembly().Location; if (!me.Equals(un, StringComparison.OrdinalIgnoreCase)) File.Copy(me, un, true); File.WriteAllText(Path.Combine(dir, "version.json"), txt, new UTF8Encoding(false));
		if (desk) Link(Environment.SpecialFolder.DesktopDirectory, dir); if (menu) Link(Environment.SpecialFolder.Programs, dir);
		if (desk || menu) using (var k = Registry.CurrentUser.CreateSubKey(Key)) { k.SetValue("DisplayName", "Denmark - Næstved og omegn"); k.SetValue("DisplayIcon", Path.Combine(dir, "Denmark.exe")); k.SetValue("Publisher", "Denmark"); k.SetValue("InstallLocation", dir); k.SetValue("UninstallString", "\"" + un + "\" /uninstall"); k.SetValue("QuietUninstallString", "\"" + un + "\" /uninstall /silent /keep"); k.SetValue("NoModify", 1); k.SetValue("NoRepair", 1); k.SetValue("EstimatedSize", (int)(Size(dir) >> 10), RegistryValueKind.DWord); }
		try { Directory.Delete(tmp, true); } catch { } File.Delete(Path.Combine(dir, ".installing")); Log("done"); say("Færdig", 1);
	}
	static long Size(string d) { return new DirectoryInfo(d).EnumerateFiles("*", SearchOption.AllDirectories).Sum(f => f.Length); }
	static string LinkFile(Environment.SpecialFolder w) { return Path.Combine(Environment.GetFolderPath(w), "Denmark.lnk"); }
	static dynamic Shell() { return Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell")); }
	static void Link(Environment.SpecialFolder w, string dir) { try { dynamic l = Shell().CreateShortcut(LinkFile(w)); l.TargetPath = Path.Combine(dir, "Denmark.exe"); l.Arguments = "-fullscreen"; l.WorkingDirectory = dir; l.Description = "Kør rundt i Næstved og omegn"; l.Save(); } catch (Exception e) { Log("no shortcut: " + e.Message); } }
	static void Unlink(Environment.SpecialFolder w, string dir) { try { string f = LinkFile(w); if (File.Exists(f) && ((string)Shell().CreateShortcut(f).TargetPath).StartsWith(dir + "\\", StringComparison.OrdinalIgnoreCase)) File.Delete(f); } catch (Exception e) { Log("shortcut left: " + e.Message); } }
	/// Runs from the game's folder, so a copy in the temporary folder does the work.
	static int Begone(string[] a, string me, bool silent)
	{
		string dir = Path.GetDirectoryName(me); if (!IsGame(dir)) throw new Stop("Spillet blev ikke fundet i " + dir); NotRunning(dir); bool keep = Has(a, "keep");
		if (!silent) { var r = MessageBox.Show("Denmark bliver fjernet fra computeren.\n\nVil du også slette dine indstillinger og nøglen til din plads i den fælles verden?\n\nJa: slet alt.\nNej: behold dem, til du installerer igen.", "Afinstaller Denmark", MessageBoxButtons.YesNoCancel, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2); if (r == DialogResult.Cancel) return 2; keep = r == DialogResult.No; }
		string t = Path.Combine(Path.GetTempPath(), "Denmark-afinstaller-" + Guid.NewGuid().ToString("N").Substring(0, 8) + ".exe"); File.Copy(me, t); Process.Start(new ProcessStartInfo(t, "/remove=\"" + dir + "\"" + (keep ? " /keep" : "") + (silent ? " /silent" : "")) { UseShellExecute = false, WorkingDirectory = Path.GetTempPath() }); return 0;
	}
	static void Remove(string dir, bool keep)
	{ // only what we put there; anything else in the folder stays
		dir = Path.GetFullPath(dir).TrimEnd('\\'); if (!IsGame(dir)) throw new Stop("Spillet blev ikke fundet i " + dir); NotRunning(dir); Thread.Sleep(1200); Log("remove " + dir + (keep ? ", settings kept" : ""));
		foreach (var o in Ours) { string d = Path.Combine(dir, o); if (!Directory.Exists(d)) continue; if (o == "Denmark" && keep) { foreach (var s in Directory.GetDirectories(d)) if (!Path.GetFileName(s).Equals("Saved", StringComparison.OrdinalIgnoreCase)) Kill(s); foreach (var s in Directory.GetFiles(d)) File.Delete(s); } else Kill(d); }
		foreach (var o in Files) { string f = Path.Combine(dir, o); for (int i = 0; File.Exists(f); i++) try { File.SetAttributes(f, FileAttributes.Normal); File.Delete(f); } catch { if (i > 20) throw; Thread.Sleep(300); } }
		if (keep && Directory.Exists(Path.Combine(dir, "Denmark"))) File.WriteAllText(Path.Combine(dir, ".installing"), "kept settings"); else if (!Directory.EnumerateFileSystemEntries(dir).Any()) Directory.Delete(dir);
		Unlink(Environment.SpecialFolder.DesktopDirectory, dir); Unlink(Environment.SpecialFolder.Programs, dir);
		using (var k = Registry.CurrentUser.OpenSubKey(Key)) if (k != null && !dir.Equals((k.GetValue("InstallLocation") as string ?? ""), StringComparison.OrdinalIgnoreCase)) { return; }
		Registry.CurrentUser.DeleteSubKeyTree(Key, false); Log("removed");
	}
	static void Kill(string d)
	{ // never through a link to somewhere else
		if ((File.GetAttributes(d) & FileAttributes.ReparsePoint) != 0) { Directory.Delete(d); return; } foreach (var s in Directory.GetDirectories(d)) Kill(s); foreach (var f in Directory.GetFiles(d)) { File.SetAttributes(f, FileAttributes.Normal); File.Delete(f); } for (int i = 0; ; i++) try { Directory.Delete(d); return; } catch (IOException) { if (i > 10) throw; Thread.Sleep(200); }
	}
}
class Window : Form
{
	readonly TextBox Dir = new TextBox(); readonly Button Go = new Button(), Pick = new Button(), No = new Button(); readonly CheckBox Desk = new CheckBox(), Menu_ = new CheckBox(); readonly ProgressBar Bar = new ProgressBar(); readonly Label Say = new Label(), Info = new Label(); bool Busy, Done; string At;
	/** Windows Forms leaves the window small on a magnified screen while the letters grow, so every measure is multiplied here. */
	static readonly float K = Zoom(); static float Zoom() { using (var g = Graphics.FromHwnd(IntPtr.Zero)) return g.DpiX / 96; }
	static Rectangle Z(int x, int y, int w, int h) { return new Rectangle((int)(x * K), (int)(y * K), (int)(w * K), (int)(h * K)); }
	public Window(string dir)
	{
		Text = "Installer Denmark"; AutoScaleMode = AutoScaleMode.None; ClientSize = Z(0, 0, 640, 560).Size; FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen; BackColor = Color.FromArgb(24, 28, 33); ForeColor = Color.FromArgb(236, 238, 240); Font = new Font("Segoe UI", 10); var me = Assembly.GetExecutingAssembly(); try { Icon = Icon.ExtractAssociatedIcon(me.Location); } catch { }
		var Pic = new PictureBox { Bounds = Z(0, 0, 640, 300), SizeMode = PictureBoxSizeMode.StretchImage, Image = Image.FromStream(me.GetManifestResourceStream("splash.jpg")) };
		Info.Text = "Henter ca. 850 MB og fylder ca. 1,2 GB. Kræver et grafikkort med ray tracing, fx et RTX-kort. 16 GB hukommelse anbefales. Spillet viser blod."; Info.Bounds = Z(24, 314, 592, 42); Info.ForeColor = Color.FromArgb(170, 178, 186);
		var L = new Label { Text = "Mappe", Bounds = Z(24, 364, 60, 24) }; Dir.Text = dir ?? Setup.Default; Dir.Bounds = Z(88, 361, 424, 26); Pick.Text = "Vælg..."; Pick.Bounds = Z(520, 360, 96, 28);
		Desk.Text = "Genvej på skrivebordet"; Desk.Checked = true; Desk.Bounds = Z(88, 396, 230, 26); Menu_.Text = "Genvej i startmenuen"; Menu_.Checked = true; Menu_.Bounds = Z(330, 396, 230, 26); Bar.Bounds = Z(24, 438, 592, 14); Bar.Maximum = 1000; Bar.Visible = false; Say.Bounds = Z(24, 460, 592, 24);
		Go.Text = "Installer"; Go.Bounds = Z(456, 504, 160, 38); Go.BackColor = Color.FromArgb(198, 12, 48); Go.ForeColor = Color.White; Go.FlatStyle = FlatStyle.Flat; Go.FlatAppearance.BorderSize = 0; No.Text = "Annuller"; No.Bounds = Z(330, 504, 116, 38); foreach (var b in new[] { No, Pick }) { b.FlatStyle = FlatStyle.Flat; b.FlatAppearance.BorderColor = Color.FromArgb(90, 98, 106); }
		Controls.AddRange(new Control[] { Pic, Info, L, Dir, Pick, Desk, Menu_, Bar, Say, No, Go }); AcceptButton = Go;
		Pick.Click += (s, e) => { using (var d = new FolderBrowserDialog { Description = "Hvor skal spillet ligge?" }) if (d.ShowDialog(this) == DialogResult.OK) try { Dir.Text = Setup.Target(d.SelectedPath); } catch (Stop x) { MessageBox.Show(this, x.Message, Text); } };
		No.Click += (s, e) => Close(); Go.Click += (s, e) => { if (Done) { Process.Start(new ProcessStartInfo(Path.Combine(At, "Denmark.exe"), "-fullscreen") { WorkingDirectory = At, UseShellExecute = false }); Close(); } else Begin(); };
		FormClosing += (s, e) => { if (!Busy) return; e.Cancel = true; if (MessageBox.Show(this, "Vil du stoppe? Næste gang fortsætter den, hvor den slap.", Text, MessageBoxButtons.YesNo) == DialogResult.Yes) { Setup.Cancel = true; Say.Text = "Stopper..."; No.Enabled = false; } };
	}
	void Begin()
	{
		try { At = Setup.Target(Dir.Text); } catch (Exception x) { MessageBox.Show(this, x.Message, Text); return; } Dir.Text = At; Busy = true; Setup.Cancel = false; bool d = Desk.Checked, m = Menu_.Checked; foreach (Control c in new Control[] { Dir, Pick, Desk, Menu_, Go }) c.Enabled = false; Bar.Visible = true;
		new Thread(() =>
		{
			Exception bad = null; try { Setup.Install(At, d, m, (s, f) => BeginInvoke((Action)(() => { if (!Setup.Cancel) Say.Text = s; Bar.Value = Math.Max(0, Math.Min(1000, (int)(f * 1000))); }))); } catch (Exception x) { bad = x; Setup.Log("FAILED " + x); }
			BeginInvoke((Action)(() => { Busy = false; if (bad == null) { Done = true; Go.Text = "Start spillet"; Go.Enabled = true; No.Text = "Luk"; Say.Text = "Spillet er installeret. Tryk O i spillet for at spille med de andre."; return; } if (Setup.Cancel) { Close(); return; } foreach (Control c in new Control[] { Dir, Pick, Desk, Menu_, Go, No }) c.Enabled = true; Go.Text = "Prøv igen"; Say.Text = ""; MessageBox.Show(this, bad.Message, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning); }));
		}) { IsBackground = true }.Start();
	}
}
