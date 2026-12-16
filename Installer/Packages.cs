using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net.Http;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

namespace Aisle
{
    public sealed class Manifest
    {
        public int version { get; set; }
        public int @base { get; set; }
        public Dictionary<string, string> files { get; set; }
    }

    public sealed class Package
    {
        public string name { get; set; }
        public long bytes { get; set; }
        public long extracted { get; set; }
        public string sha256 { get; set; }
    }

    public sealed class Catalog
    {
        public int version { get; set; }
        public int @base { get; set; }
        public Package full { get; set; }
        public Package patch { get; set; }

        public List<Package> Plan(Manifest installed)
        {
            var result = new List<Package>();
            if (installed != null && installed.version >= version) return result;
            if (installed == null || installed.version < @base || installed.@base != @base)
                result.Add(full);
            if (patch != null) result.Add(patch);
            return result;
        }
    }

    public static class Packages
    {
        public static Stream Embedded(string name)
        {
            return Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
        }
        public const string Game = "AISLE_0.exe";
        public const string CatalogName = "updates.json";
        public const string Version = "versiune.json";
        static readonly HttpClient Client = new HttpClient { Timeout = TimeSpan.FromSeconds(15) };

        static void Require(bool ok, string issue)
        {
            if (!ok) throw new InvalidDataException(issue);
        }

        public static string Hash(string path)
        {
            using (var stream = File.OpenRead(path))
            using (var sha = SHA256.Create())
                return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "").ToLowerInvariant();
        }

        static bool ValidHash(string hash)
        {
            return hash != null && Regex.IsMatch(hash, @"\A[a-f0-9]{64}\z");
        }

        static void ValidateResponse(HttpResponseMessage response)
        {
            response.EnsureSuccessStatusCode();
            Require(response.RequestMessage.RequestUri.Scheme == "https", "The update source must use HTTPS.");
        }

        public static async Task<Catalog> ReadCatalog(Uri source)
        {
            string json;
            if (source == null)
            {
                using (var reader = new StreamReader(Embedded(CatalogName))) json = reader.ReadToEnd();
            }
            else if (source.IsFile) json = File.ReadAllText(source.LocalPath);
            else
            {
                Require(source.Scheme == "https", "Use an HTTPS address for " + CatalogName + ".");
                using (var request = new HttpRequestMessage(HttpMethod.Get, source))
                {
                    request.Headers.CacheControl = new System.Net.Http.Headers.CacheControlHeaderValue { NoCache = true };
                    using (var response = await Client.SendAsync(request).ConfigureAwait(false))
                    {
                        ValidateResponse(response);
                        json = await response.Content.ReadAsStringAsync().ConfigureAwait(false);
                    }
                }
            }
            var catalog = new JavaScriptSerializer().Deserialize<Catalog>(json);
            Require(catalog != null && catalog.@base > 0 && catalog.version >= catalog.@base &&
                    catalog.full != null && (catalog.version > catalog.@base) == (catalog.patch != null),
                    "The update catalog is incomplete.");
            foreach (var item in catalog.Plan(null))
                Require(Regex.IsMatch(item.name ?? "", @"\AAISLE_0-[a-zA-Z0-9-]+\.zip\z") &&
                        ValidHash(item.sha256) && item.bytes > 0 && item.extracted > 0 &&
                        item.bytes <= 32L * 1024 * 1024 * 1024 && item.extracted <= 128L * 1024 * 1024 * 1024,
                        "The package details are invalid.");
            return catalog;
        }

        static void CheckName(string name)
        {
            if (name == Game || name == Version) return;
            Require(Regex.IsMatch(name, @"\A(models|skybox|shaders)/[a-zA-Z0-9_./ -]+\z") &&
                    name.Split('/').All(p => p.Length > 0 && !p.EndsWith(".") && !p.EndsWith(" ")),
                    "Unexpected game file: " + name);
        }

        public static Manifest ReadManifest(string folder)
        {
            var path = Path.Combine(folder, Version);
            if (!File.Exists(path)) return null;
            var manifest = new JavaScriptSerializer().Deserialize<Manifest>(File.ReadAllText(path));
            Require(manifest != null && manifest.@base > 0 && manifest.version >= manifest.@base &&
                    manifest.files != null && manifest.files.ContainsKey(Game) && !manifest.files.ContainsKey(Version),
                    "Invalid game version file.");
            var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var file in manifest.files)
            {
                CheckName(file.Key);
                Require(names.Add(file.Key) && ValidHash(file.Value), "Invalid game file list.");
            }
            return manifest;
        }

        static async Task Fetch(Uri source, Package item, string target, Action<long> report,
                                CancellationToken token)
        {
            var address = source == null ? null : new Uri(source, item.name);
            using (var response = source == null || source.IsFile ? null :
                await Client.GetAsync(address, HttpCompletionOption.ResponseHeadersRead, token).ConfigureAwait(false))
            {
                if (response != null) ValidateResponse(response);
                using (Stream input = source == null ? Embedded(item.name) :
                    source.IsFile ? (Stream)File.OpenRead(address.LocalPath) :
                    await response.Content.ReadAsStreamAsync().ConfigureAwait(false))
                using (var output = File.Create(target))
                using (var timeout = CancellationTokenSource.CreateLinkedTokenSource(token))
                using (timeout.Token.Register(input.Dispose))
                {
                    byte[] buffer = new byte[131072];
                    long total = 0;
                    while (true)
                    {
                        token.ThrowIfCancellationRequested();
                        timeout.CancelAfter(TimeSpan.FromSeconds(45));
                        int count = await input.ReadAsync(buffer, 0, buffer.Length, timeout.Token).ConfigureAwait(false);
                        if (count == 0) break;
                        total += count;
                        Require(total <= item.bytes, "Package size mismatch.");
                        output.Write(buffer, 0, count);
                        report(total);
                    }
                    Require(total == item.bytes, "The package is incomplete.");
                }
            }
            Require(Hash(target) == item.sha256, "The package failed verification. Check the update source.");
        }

        static void Extract(string archive, string stage, Package item, Action<long> report, CancellationToken token)
        {
            long done = 0;
            using (var zip = ZipFile.OpenRead(archive))
            {
                var entries = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                foreach (var entry in zip.Entries)
                {
                    token.ThrowIfCancellationRequested();
                    CheckName(entry.FullName);
                    Require(entries.Add(entry.FullName) && entry.Length <= item.extracted - done,
                            "Inconsistent package contents.");
                    string path = Path.Combine(stage, entry.FullName);
                    Directory.CreateDirectory(Path.GetDirectoryName(path));
                    entry.ExtractToFile(path, true);
                    done += entry.Length;
                    report(done);
                }
                Require(entries.Contains(Version) && done == item.extracted, "Incomplete package.");
            }
        }

        public static string InstalledPath(string root, string name)
        {
            string path = root;
            foreach (var part in name.Split('/'))
            {
                path = Path.Combine(path, part);
                if (File.Exists(path) || Directory.Exists(path))
                    Require((File.GetAttributes(path) & FileAttributes.ReparsePoint) == 0,
                            "Choose an installation without linked files or folders.");
            }
            return path;
        }

        // Check the final combination of existing files and staged changes before replacing anything.
        static List<string> Verify(string root, string stage, Manifest before, Manifest after,
                                   Action<long> report, CancellationToken token)
        {
            var changes = new List<string>();
            int checkedFiles = 0;
            foreach (var item in after.files)
            {
                token.ThrowIfCancellationRequested();
                string existing = InstalledPath(root, item.Key);
                string updated = Path.Combine(stage, item.Key);
                bool staged = File.Exists(updated);
                if (File.Exists(existing))
                {
                    Require(before != null && before.files.ContainsKey(item.Key),
                            "Choose an empty folder to avoid overwriting existing files.");
                    if (Hash(existing) == item.Value)
                    {
                        report(++checkedFiles);
                        continue;
                    }
                }
                Require(staged && Hash(updated) == item.Value, "Cannot verify " + item.Key + ". Install a fresh copy in an empty folder.");
                changes.Add(item.Key);
                report(++checkedFiles);
            }
            if (before != null)
                foreach (var old in before.files)
                    if (!after.files.ContainsKey(old.Key))
                    {
                        var path = InstalledPath(root, old.Key);
                        if (File.Exists(path) && Hash(path) == old.Value) changes.Add(old.Key);
                    }
            changes.Add(Version);
            return changes;
        }

        static void Commit(string root, string stage, string backup, List<string> changes)
        {
            var moved = new List<string>();
            var added = new List<string>();
            try
            {
                foreach (string name in changes)
                {
                    string target = InstalledPath(root, name);
                    string old = Path.Combine(backup, name);
                    string file = Path.Combine(stage, name);
                    if (File.Exists(target))
                    {
                        Directory.CreateDirectory(Path.GetDirectoryName(old));
                        File.Move(target, old);
                        moved.Add(name);
                    }
                    if (File.Exists(file))
                    {
                        Directory.CreateDirectory(Path.GetDirectoryName(target));
                        File.Move(file, target);
                        added.Add(name);
                    }
                }
            }
            catch
            {
                foreach (var name in added) File.Move(Path.Combine(root, name), Path.Combine(stage, name));
                foreach (var name in moved) File.Move(Path.Combine(backup, name), Path.Combine(root, name));
                throw;
            }
        }

        public static async Task Install(Uri source, Catalog catalog, string root, Manifest before,
                                         Action<string, double> progress, CancellationToken token,
                                         string updateSource = null)
        {
            var plan = catalog.Plan(before);
            if (plan.Count == 0) return;
            Directory.CreateDirectory(root);
            if (before == null)
                Require(!Directory.EnumerateFileSystemEntries(root).Any(), "Choose an empty folder for AISLE 0.");
            long needed = plan.Sum(p => p.extracted) + plan.Max(p => p.bytes);
            var drive = new DriveInfo(Path.GetPathRoot(root));
            Require(drive.AvailableFreeSpace >= needed, "There is not enough free disk space.");
            var work = Path.Combine(root, ".install-" + Guid.NewGuid().ToString("N"));
            var stage = Path.Combine(work, "new");
            var backup = Path.Combine(work, "previous");
            Directory.CreateDirectory(stage);
            bool retainBackup = false;
            try
            {
                long total = plan.Sum(p => p.bytes + p.extracted);
                long done = 0;
                foreach (var item in plan)
                {
                    var path = Path.Combine(work, item.name);
                    await Fetch(source, item, path,
                        n => progress(source == null ? "Preparing files" : source.IsFile ? "Reading update" : "Downloading update",
                                      .80 * (done + n) / total), token)
                        .ConfigureAwait(false);
                    done += item.bytes;
                    Extract(path, stage, item, n => progress("Installing files", .80 * (done + n) / total), token);
                    done += item.extracted;
                    File.Delete(path);
                }
                var after = ReadManifest(stage);
                Require(after != null && after.version == catalog.version && after.@base == catalog.@base,
                        "The package and catalog versions differ.");
                var changes = Verify(root, stage, before, after,
                    n => progress("Verifying files", .8 + .19 * n / after.files.Count), token);
                if (source == null)
                {
                    using (var helper = Embedded("Maintenance.exe"))
                    using (var target = File.Create(Path.Combine(stage, "Maintenance.exe"))) helper.CopyTo(target);
                    File.WriteAllText(Path.Combine(stage, "updates.txt"), updateSource ?? "");
                    changes.Add("Maintenance.exe");
                    changes.Add("updates.txt");
                }
                token.ThrowIfCancellationRequested();
                progress("Finishing installation", .99);
                try { Commit(root, stage, backup, changes); }
                catch
                {
                    retainBackup = Directory.Exists(backup) && Directory.EnumerateFiles(backup, "*", SearchOption.AllDirectories).Any();
                    throw;
                }
            }
            finally
            {
                if (!retainBackup)
                {
                    try { Directory.Delete(work, true); }
                    catch (IOException) { }
                    catch (UnauthorizedAccessException) { }
                }
            }
        }
    }
}
