using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media.Imaging;
using Microsoft.Win32;

namespace Aisle
{
    internal sealed class Setup
    {
        static readonly string Home = AppDomain.CurrentDomain.BaseDirectory;
        string registration = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\AISLE 0";
        string shortcut = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "AISLE 0.lnk");
        readonly Window window;
        readonly Catalog catalog;
        readonly Manifest before;
        readonly Uri source;
        readonly int parent;
        readonly bool uninstall;
        string root;
        CancellationTokenSource transfer;
        bool finished, accepted, committing, launchOnFinish;

        T Get<T>(string name) where T : FrameworkElement { return (T)window.FindName(name); }
        TextBlock Text(string name) { return Get<TextBlock>(name); }
        Button Primary { get { return Get<Button>("Primary"); } }
        Button Secondary { get { return Get<Button>("Secondary"); } }
        TextBox Folder { get { return Get<TextBox>("Folder"); } }
        static string Version(int n) { return "v" + n.ToString("0000"); }
        static string Size(long bytes) { return (bytes / 1048576.0).ToString("0.#") + " MB"; }
        string Game { get { return Path.Combine(root, Packages.Game); } }
        string Helper { get { return Path.Combine(root, "Maintenance.exe"); } }

        public Setup(Catalog next, Manifest current, Uri address, int pid, bool removing)
        {
            catalog = next;
            before = current;
            source = address;
            parent = pid;
            uninstall = removing;
            root = Home;
            using (var stream = Packages.Embedded("Window.xaml"))
                window = (Window)XamlReader.Load(stream);
            if (before == null)
            {
                using (var stream = Packages.Embedded("Night.jpg"))
                {
                    var image = new BitmapImage();
                    image.BeginInit();
                    image.CacheOption = BitmapCacheOption.OnLoad;
                    image.StreamSource = stream;
                    image.EndInit();
                    Get<Border>("Scene").Background = new System.Windows.Media.ImageBrush(image)
                        { Stretch = System.Windows.Media.Stretch.UniformToFill };
                }
                Text("Version").Text = "Alpha Demo  /  x64  /  " + Version(catalog.version);
                Folder.TextChanged += delegate { Space(); };
                Folder.Text = @"%LOCALAPPDATA%\Programs\AISLE 0";
                Get<Button>("Browse").Click += delegate { Browse(); };
            }
            else
            {
                window.Title = uninstall ? "Uninstall AISLE 0" : "AISLE 0 Update";
                window.Width = 508;
                window.Height = 336;
                Get<Grid>("Sidebar").Visibility = Visibility.Collapsed;
                Get<StackPanel>("Destination").Visibility = Visibility.Collapsed;
                Text("Step").Text = "AISLE 0    /    " + Version(before.version);
                if (uninstall)
                {
                    Text("Heading").Text = "Uninstall AISLE 0?";
                    Text("Info").Text = "This removes the installed game and its desktop shortcut. Your saved game and settings will be kept.";
                    Primary.Content = "Uninstall";
                }
                else
                {
                    Text("Heading").Text = "Update available";
                    var bytes = catalog.Plan(before).Sum(p => p.bytes);
                    Text("Info").Text = Version(catalog.version) + " is ready to install (" + Size(bytes) +
                        ").\nUpdate now or keep playing your current version.";
                    Primary.Content = "Update";
                    Secondary.Content = "Play current version";
                }
            }
            Primary.Click += async delegate {
                if (finished) { launchOnFinish = Get<CheckBox>("StartGame").IsChecked == true; window.Close(); return; }
                if (uninstall) { RemoveGame(); return; }
                if (transfer == null) await Install();
            };
            Secondary.Click += delegate { window.Close(); };
            window.PreviewKeyDown += (s,e) => { if (e.Key == Key.Escape) window.Close(); };
            window.Closing += (s,e) => {
                if (transfer == null) return;
                e.Cancel = true;
                if (committing) return;
                transfer.Cancel();
                Secondary.IsEnabled = false;
                Text("Operation").Text = "Cancelling…";
            };
            window.Closed += delegate {
                if (accepted || launchOnFinish) Play();
            };
        }

        void Space()
        {
            var plan = catalog.Plan(null);
            long required = plan.Sum(p => p.extracted) + plan.Max(p => p.bytes) + 1048576;
            Text("Space").Text = Size(required) + " required during setup";
            try
            {
                Folder.ToolTip = Environment.ExpandEnvironmentVariables(Folder.Text);
                string drive = Path.GetPathRoot((string)Folder.ToolTip);
                if (drive != null && drive.Length >= 3 && drive[1] == ':')
                    Text("Space").Text += "    /    " + (new DriveInfo(drive).AvailableFreeSpace / 1073741824.0).ToString("0.#") + " GB free";
            }
            catch (Exception) { } // Incomplete paths are normal while editing.
        }

        void Browse()
        {
            using (var picker = new System.Windows.Forms.FolderBrowserDialog())
            {
                picker.Description = "Choose a destination. Setup creates an AISLE 0 subfolder in nonempty folders.";
                string location = Environment.ExpandEnvironmentVariables(Folder.Text);
                if (Directory.Exists(location)) picker.SelectedPath = location;
                if (picker.ShowDialog() != System.Windows.Forms.DialogResult.OK) return;
                try
                {
                    string path = picker.SelectedPath;
                    Folder.Text = Directory.EnumerateFileSystemEntries(path).Any() ? Path.Combine(path,"AISLE 0") : path;
                }
                catch (Exception ex) { Error(ex.Message); }
            }
        }

        void Error(string message)
        {
            Text("Error").Text = message;
            Text("Error").ToolTip = message;
        }

        static string UpdateSource()
        {
            // A published setup can carry its feed. Local builds resolve the catalog
            // at installation time so developer-specific paths never ship in the EXE.
            using (var feed = Packages.Embedded("updates.txt"))
            {
                if (feed != null)
                    using (var reader = new StreamReader(feed)) return reader.ReadToEnd().Trim();
            }
            var local = Path.GetFullPath(Path.Combine(Home, "..", "Actualizari", "Windows", Packages.CatalogName));
            return File.Exists(local) ? new Uri(local).AbsoluteUri : "";
        }

        void Report(string label, double fraction)
        {
            window.Dispatcher.Invoke(new Action(() => {
                committing = fraction >= .99;
                if (committing) Secondary.IsEnabled = false;
                if (!transfer.IsCancellationRequested) Text("Operation").Text = label;
                Text("Percent").Text = (int)(fraction * 100) + "%";
                Get<ProgressBar>("Bar").Value = fraction * 100;
            }));
        }

        async Task Install()
        {
            Error("");
            if (before == null)
            {
                try
                {
                    string path = Environment.ExpandEnvironmentVariables(Folder.Text.Trim());
                    if (path.Length < 3 || path[1] != ':' || path[2] != '\\')
                        throw new IOException("Enter a full folder path on a local drive.");
                    root = Path.GetFullPath(path);
                    if (Directory.Exists(root) && Directory.EnumerateFileSystemEntries(root).Any())
                        throw new IOException("Choose an empty folder to keep your existing files safe.");
                    using (var key = Registry.CurrentUser.OpenSubKey(registration))
                        if (key != null && File.Exists(Path.Combine((string)key.GetValue("InstallLocation",""), Packages.Game)))
                            throw new IOException("AISLE 0 is already installed. Uninstall it in Windows Settings before installing another copy.");
                }
                catch (Exception ex) { Error(ex.Message); return; }
            }
            transfer = new CancellationTokenSource();
            var token = transfer.Token;
            Primary.Visibility = Visibility.Collapsed;
            Secondary.Content = "Cancel";
            Get<StackPanel>("Destination").Visibility = Visibility.Collapsed;
            Get<StackPanel>("Progress").Visibility = Visibility.Visible;
            Text("Heading").Text = before == null ? "Installing AISLE 0" : "Updating AISLE 0";
            Text("Step").Text = before == null ? "SETUP    /    2 OF 3" : "AISLE 0    /    " + Version(catalog.version);
            Text("Info").Text = before == null ? root : "The game will start when the update finishes.";
            Text("Info").MaxHeight = 46;
            try
            {
                if (before != null)
                {
                    using (var process = Process.GetProcessById(parent))
                    using (var signal = EventWaitHandle.OpenExisting(@"Local\Aisle0Update-" + parent))
                    {
                        signal.Set();
                        accepted = true;
                        if (!await Task.Run(() => process.WaitForExit(10000)))
                        {
                            accepted = false;
                            throw new IOException("Close the game and try again.");
                        }
                    }
                }
                int last = -1;
                string step = null;
                Action<string,double> progress = (name, fraction) => {
                    int percent = (int)(fraction * 100);
                    if (percent == last && step == name) return;
                    last = percent;
                    step = name;
                    Report(name, fraction);
                };
                await Task.Run(() => Packages.Install(source, catalog, root, before, progress, token,
                                                      before == null ? UpdateSource() : null));
                finished = true;
                try { Register(); }
                catch (Exception ex) { Error("Game installed. Windows integration failed. " + ex.Message); }
            }
            catch (Exception ex)
            {
                if (!token.IsCancellationRequested) Error(ex.Message);
            }
            finally
            {
                transfer.Dispose();
                transfer = null;
                committing = false;
            }
            if (accepted && (finished || token.IsCancellationRequested)) { window.Close(); return; }
            Get<StackPanel>("Progress").Visibility = Visibility.Collapsed;
            Secondary.IsEnabled = true;
            if (finished)
            {
                Text("Step").Text = "SETUP    /    3 OF 3";
                Text("Heading").Text = "Installation complete";
                Text("Info").Text = "AISLE 0 was installed in " + root;
                Text("Info").MaxHeight = 100;
                Get<CheckBox>("StartGame").Visibility = Visibility.Visible;
                Primary.Content = "Finish";
                Primary.Visibility = Visibility.Visible;
                Secondary.Visibility = Visibility.Collapsed;
            }
            else if (before == null)
            {
                Text("Step").Text = "SETUP    /    1 OF 3";
                Text("Heading").Text = "Choose install location";
                Text("Info").Text = token.IsCancellationRequested ? "Installation cancelled." : "Setup could not complete the installation.";
                Get<StackPanel>("Destination").Visibility = Visibility.Visible;
                Primary.Visibility = Visibility.Visible;
            }
            else
            {
                Text("Heading").Text = "Update interrupted";
                Text("Info").Text = "You can try again next time you start AISLE 0.";
                Secondary.Content = "Play current version";
            }
        }

        void Register()
        {
            using (var key = Registry.CurrentUser.CreateSubKey(registration))
            {
                key.SetValue("DisplayName","AISLE 0");
                key.SetValue("DisplayVersion",Version(catalog.version));
                key.SetValue("DisplayIcon",Game);
                key.SetValue("InstallLocation",root);
                key.SetValue("UninstallString","\"" + Helper + "\" --uninstall");
                key.SetValue("NoModify",1);
                key.SetValue("NoRepair",1);
                if (before == null && Get<CheckBox>("Shortcut").IsChecked == true && !File.Exists(shortcut))
                {
                    dynamic shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
                    dynamic link = shell.CreateShortcut(shortcut);
                    link.TargetPath = Game;
                    link.WorkingDirectory = root;
                    link.Save();
                    key.SetValue("DesktopShortcut",shortcut);
                }
            }
        }

        void RemoveGame()
        {
            try
            {
                using (var key = Registry.CurrentUser.OpenSubKey(registration))
                {
                    if (key == null || !Path.GetFullPath((string)key.GetValue("InstallLocation","")).TrimEnd('\\')
                        .Equals(root.TrimEnd('\\'),StringComparison.OrdinalIgnoreCase))
                        throw new IOException("This folder is not the registered installation.");
                    var paths = before.files.Keys.Select(name => Packages.InstalledPath(root,name)).ToList();
                    foreach (var path in paths.Where(File.Exists))
                        using (File.Open(path,FileMode.Open,FileAccess.Read,FileShare.None)) { }
                    foreach (var path in paths) File.Delete(path);
                    foreach (var folder in paths.Select(Path.GetDirectoryName).Distinct().OrderByDescending(p => p.Length))
                    {
                        var dir = new DirectoryInfo(folder);
                        while (dir != null && dir.FullName.Length > root.TrimEnd('\\').Length &&
                               dir.Exists && !dir.EnumerateFileSystemInfos().Any())
                        {
                            dir.Delete();
                            dir = dir.Parent;
                        }
                    }
                    if ((string)key.GetValue("DesktopShortcut") == shortcut && File.Exists(shortcut))
                    {
                        dynamic shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
                        dynamic link = shell.CreateShortcut(shortcut);
                        if (String.Equals((string)link.TargetPath,Game,StringComparison.OrdinalIgnoreCase)) File.Delete(shortcut);
                    }
                }
                File.Delete(Path.Combine(root,"updates.txt"));
                File.Delete(Path.Combine(root,Packages.Version));
                Registry.CurrentUser.DeleteSubKey(registration,false);
                // Run removal from a temporary copy so the game drive can be
                // different from the system drive and no locked helper remains.
                try
                {
                    Environment.CurrentDirectory = Path.GetTempPath();
                    File.Delete(Helper);
                    if (!Directory.EnumerateFileSystemEntries(root).Any()) Directory.Delete(root);
                }
                catch (IOException) { }
                catch (UnauthorizedAccessException) { }
                Text("Heading").Text = "Uninstall complete";
                Text("Info").Text = "AISLE 0 has been removed. Your saved game and settings are still available.";
                Primary.Visibility = Visibility.Collapsed;
                Secondary.Content = "Finish";
            }
            catch (Exception ex) { Error(ex.Message); }
        }

        void Play()
        {
            try { Process.Start(new ProcessStartInfo(Game, "--after-setup") { WorkingDirectory = root, UseShellExecute = false }); }
            catch (Exception ex) { MessageBox.Show(ex.Message, "AISLE 0"); }
        }

        [STAThread]
        public static void Main(string[] args)
        {
            bool check = args.Length == 2 && args[0] == "--check";
            try
            {
                if (args.Length == 1 && args[0] == "--uninstall")
                {
                    if (!File.Exists(Path.Combine(Home,Packages.Version))) return;
                    var temp = Path.Combine(Path.GetTempPath(),"Aisle-" + Guid.NewGuid().ToString("N") + ".exe");
                    File.Copy(Path.Combine(Home,"Maintenance.exe"),temp);
                    Process.Start(new ProcessStartInfo(temp,"--remove \"" + Home.TrimEnd('\\') + "\"")
                        { WorkingDirectory = Path.GetTempPath(), UseShellExecute = false });
                    return;
                }
                bool first;
                using (var guard = new Mutex(true, @"Local\Aisle0Setup", out first))
                {
                    if (!first) return;
                    System.Net.ServicePointManager.SecurityProtocol = System.Net.SecurityProtocolType.Tls12;
                    var app = new Application();
                    Setup setup;
                    if (check)
                    {
                        int pid;
                        Uri feed;
                        if (!int.TryParse(args[1],out pid) ||
                            !Uri.TryCreate(File.ReadAllText(Path.Combine(Home,"updates.txt")).Trim(),UriKind.Absolute,out feed)
                            || (!feed.IsFile && feed.Scheme != "https")) return;
                        var current = Packages.ReadManifest(Home);
                        if (current == null) return;
                        var task = Task.Run(() => Packages.ReadCatalog(feed));
                        if (!task.Wait(3500) || task.Result.version <= current.version) return;
                        setup = new Setup(task.Result,current,feed,pid,false);
                    }
                    else if (args.Length == 2 && args[0] == "--remove")
                    {
                        var path = Path.GetFullPath(args[1]);
                        var current = Packages.ReadManifest(path);
                        if (current == null) return;
                        setup = new Setup(null,current,null,0,true);
                        setup.root = path;
                    }
                    else
                    {
                        using (var catalog = Packages.Embedded(Packages.CatalogName))
                            if (catalog == null) return;
                        setup = new Setup(Packages.ReadCatalog(null).GetAwaiter().GetResult(),null,null,0,false);
                    }
                    app.Run(setup.window);
                }
            }
            catch (Exception ex) { if (!check) MessageBox.Show(ex.Message, "AISLE 0 Setup"); }
        }
    }
}
