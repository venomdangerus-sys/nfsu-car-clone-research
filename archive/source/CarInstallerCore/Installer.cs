using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Security.Cryptography;
using Nikki.Support.Underground1;
using Nikki.Support.Underground1.Class;
using NikkiOptions = Nikki.Core.Options;

namespace CarInstallerCore
{
    public sealed class UsageException : Exception
    {
        public UsageException(string message) : base(message) { }
    }

    public sealed class CoverageEntry
    {
        public string Group { get; set; }
        public int Present { get; set; }
        public int Total { get; set; }
        public string Status => Present == 0 ? "MISSING" : Present == Total ? "OK" : "PARTIAL";
    }

    // A texture whose declared mip-chain length does not match the actual
    // pixel data length it carries. This exact defect (declared Mipmaps=1
    // while the data holds a full chain) made several Mustang textures
    // resolve to DEFAULTALPHA and, separately, made the game read/copy past
    // the end of a texture's buffer when some other code trusted the wrong
    // declared length -- see CarStoreAddonPrototype/MUSTANG_MIP_COUNT_2026-12-03.md.
    public sealed class TextureMipIssue
    {
        public string Bank { get; set; }
        public uint Key { get; set; }
        public string TextureName { get; set; }
        public int Width { get; set; }
        public int Height { get; set; }
        public string Compression { get; set; }
        public int DeclaredMipmaps { get; set; }
        public int DataLength { get; set; }
        /// <summary>The mip count that would actually match DataLength, or -1 if none in a sane range does.</summary>
        public int ImpliedMipmaps { get; set; }
    }

    // Everything produced by Analyze() and needed by Apply(). The Nikki
    // database/car/parts objects are kept internal so consumers (e.g. a GUI)
    // never need to reference Nikki.dll themselves -- they only see the DTOs
    // below.
    public sealed class InstallSession
    {
        public string GameRoot;
        public string GlobalBPath;
        public string Donor;
        public string Name;
        public string Manufacturer;
        public string Archive;
        public string ExtractedDir;
        public string GeometryPath;
        public string TexturesPath;
        public List<string> IgnoredExecutables = new List<string>();
        public uint BinKey;
        public string UsageType;
        public int PartCount;
        public int RealMeshCount;
        public bool IsReplace;
        public List<CoverageEntry> Coverage = new List<CoverageEntry>();
        public int TextureBankCount;
        public int TextureCount;
        public List<TextureMipIssue> TextureMipIssues = new List<TextureMipIssue>();

        internal Datamap Db;
        internal object Car;   // Nikki.Support.Underground1.Class.CarTypeInfo
        internal object Parts; // Nikki.Support.Underground1.Class.DBModelPart
    }

    public sealed class ApplyResult
    {
        public string BackupPath;
        public string InstalledFolder;
        public string Sha256BeforeSave;
    }

    public static class Installer
    {
        private const uint GeometryMagic = 0x80134000;
        private const uint TableMagic = 0x80134001;
        private const uint HeaderMagic = 0x00134002;
        private const uint HashesMagic = 0x00134003;

        public static string GlobalBPath(string gameRoot) => Path.Combine(gameRoot, "Global", "GlobalB.lzc");
        public static string CarsRoot(string gameRoot) => Path.Combine(gameRoot, "CARS");

        /// <summary>Car collection names available as a donor, for a picker UI.</summary>
        public static List<string> ListCarNames(string gameRoot, Action<string> log = null)
        {
            string globalB = GlobalBPath(gameRoot);
            if (!File.Exists(globalB)) throw new UsageException($"GlobalB.lzc not found at {globalB}");
            var db = new Datamap();
            db.Load(new NikkiOptions(globalB));
            var names = new List<string>();
            foreach (var item in db.CarTypeInfos)
            {
                var t = item.GetType();
                var name = (string)t.GetProperty("CollectionName").GetValue(item);
                names.Add(name);
            }
            names.Sort(StringComparer.OrdinalIgnoreCase);
            return names;
        }

        /// <summary>
        /// Extracts the archive, clones the donor in memory (or, if
        /// donor==name, reuses that car's own existing slot in place --
        /// "replace mode": no new CarTypeInfo/DBModelParts entry is created,
        /// so the car keeps its existing index and FE CarStore registration
        /// and is guaranteed to already appear in the Quick Race / Customize
        /// Ride picker; this is also what most car-skin archives are built
        /// for, per their own README). Measures how much of the expected
        /// mesh catalog the new GEOMETRY.BIN covers. Writes nothing to disk
        /// except the archive extraction to a temp folder. Call Apply() with
        /// the returned session to install.
        /// </summary>
        public static InstallSession Analyze(string archive, string donor, string name, string manufacturer, string gameRoot, Action<string> log = null)
        {
            log ??= _ => { };
            bool isReplace = string.Equals(donor, name, StringComparison.OrdinalIgnoreCase);
            var session = new InstallSession
            {
                GameRoot = gameRoot,
                GlobalBPath = GlobalBPath(gameRoot),
                Donor = donor,
                Name = isReplace ? donor : name,
                Manufacturer = manufacturer,
                Archive = archive,
                IsReplace = isReplace,
            };

            if (!File.Exists(session.GlobalBPath)) throw new UsageException($"GlobalB.lzc not found at {session.GlobalBPath}");
            string carsRoot = CarsRoot(gameRoot);
            if (!Directory.Exists(carsRoot)) throw new UsageException($"CARS folder not found at {carsRoot}");
            string donorFolder = Path.Combine(carsRoot, donor);
            if (!Directory.Exists(donorFolder)) throw new UsageException($"Donor car folder not found: {donorFolder}");

            session.ExtractedDir = ExtractArchive(archive, log);
            session.GeometryPath = FindFileRecursive(session.ExtractedDir, "GEOMETRY.BIN");
            session.TexturesPath = FindFileRecursive(session.ExtractedDir, "TEXTURES.BIN");
            if (session.GeometryPath == null) throw new Exception("No GEOMETRY.BIN found in the archive/folder.");
            if (session.TexturesPath == null) throw new Exception("No TEXTURES.BIN found in the archive/folder.");
            log($"Found GEOMETRY.BIN ({new FileInfo(session.GeometryPath).Length} bytes) and TEXTURES.BIN ({new FileInfo(session.TexturesPath).Length} bytes).");
            foreach (var exe in Directory.GetFiles(session.ExtractedDir, "*.exe", SearchOption.AllDirectories))
            {
                session.IgnoredExecutables.Add(exe);
                log($"NOTE: ignoring executable found in archive (not run): {exe}");
            }

            var db = new Datamap();
            db.Load(new NikkiOptions(session.GlobalBPath));
            if (!db.CarTypeInfos.Contains(donor) || !db.DBModelParts.Contains(donor))
                throw new UsageException($"Donor {donor} not found in both CarTypeInfos and DBModelParts.");

            object car, parts;
            if (isReplace)
            {
                car = db.CarTypeInfos.Find(donor);
                parts = db.DBModelParts.Find(donor);
                log($"Replace mode: installing into {donor}'s own existing slot (no new CarTypeInfo entry, same index, already FE-registered).");
            }
            else
            {
                if (db.CarTypeInfos.Contains(name) || db.DBModelParts.Contains(name))
                    throw new UsageException($"{name} already exists in GlobalB.lzc. Pick a different name.");
                db.CarTypeInfos.Clone(name, donor);
                db.DBModelParts.Clone(name, donor);
                car = db.CarTypeInfos.Find(name);
                parts = db.DBModelParts.Find(name);
            }
            var carInfo = (dynamic)car;
            var partsInfo = (dynamic)parts;
            if (!string.IsNullOrEmpty(manufacturer)) carInfo.ManufacturerName = manufacturer;

            session.Db = db;
            session.Car = car;
            session.Parts = parts;
            session.BinKey = carInfo.BinKey;
            session.Manufacturer = carInfo.ManufacturerName;
            session.UsageType = carInfo.UsageType.ToString();
            session.PartCount = partsInfo.ModelCarParts.Count;

            log($"{(isReplace ? "Replacing" : "Cloned " + donor + " ->")} {session.Name}: BinKey=0x{(uint)carInfo.BinKey:X8} Manufacturer={carInfo.ManufacturerName} UsageType={carInfo.UsageType} parts={partsInfo.ModelCarParts.Count}");

            var realKeys = new HashSet<uint>(ReadGeometryKeys(session.GeometryPath));
            session.RealMeshCount = realKeys.Count;
            session.Coverage = BuildCoverageReport(parts, realKeys);

            var (bankCount, textureCount, mipIssues) = CheckTextureMips(session.TexturesPath);
            session.TextureBankCount = bankCount;
            session.TextureCount = textureCount;
            session.TextureMipIssues = mipIssues;
            log($"New TEXTURES.BIN has {bankCount} bank(s), {textureCount} texture(s), {mipIssues.Count} with an inconsistent mip count.");

            return session;
        }

        /// <summary>Writes the backup, the modified GlobalB.lzc, and the new CARS folder. Call only after reviewing Analyze()'s coverage report.</summary>
        public static ApplyResult Apply(InstallSession session, string artifactsDir = null, bool gitCommit = false, string gitRepo = null, bool force = false, Action<string> log = null)
        {
            log ??= _ => { };
            string carsRoot = CarsRoot(session.GameRoot);
            string donorFolder = Path.Combine(carsRoot, session.Donor);
            string newFolder = Path.Combine(carsRoot, session.Name);
            if (!session.IsReplace && Directory.Exists(newFolder) && !force)
                throw new UsageException($"{newFolder} already exists. Pass force=true to overwrite.");

            string backupDir = Path.Combine(session.GameRoot, "Global", "Backups");
            Directory.CreateDirectory(backupDir);
            string stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss");
            string backupPath = Path.Combine(backupDir, $"GlobalB.before-{session.Name}-{stamp}.lzc");
            File.Copy(session.GlobalBPath, backupPath, overwrite: false);
            string hash = Sha256(session.GlobalBPath);
            log($"Backup: {backupPath} (sha256 {hash})");

            session.Db.Save(new NikkiOptions(session.GlobalBPath));
            log($"Saved {session.GlobalBPath}");

            if (session.IsReplace)
            {
                // newFolder == donorFolder here: never delete+recopy a folder
                // onto itself. Just back up the two files being overwritten,
                // then overwrite them in place.
                string origGeomBackup = Path.Combine(backupDir, $"{session.Name}.GEOMETRY.before-{stamp}.BIN");
                string origTexBackup = Path.Combine(backupDir, $"{session.Name}.TEXTURES.before-{stamp}.BIN");
                File.Copy(Path.Combine(newFolder, "GEOMETRY.BIN"), origGeomBackup, overwrite: false);
                File.Copy(Path.Combine(newFolder, "TEXTURES.BIN"), origTexBackup, overwrite: false);
                log($"Backup of original GEOMETRY.BIN/TEXTURES.BIN: {origGeomBackup}, {origTexBackup}");
            }
            else
            {
                if (Directory.Exists(newFolder)) Directory.Delete(newFolder, recursive: true);
                CopyDirectory(donorFolder, newFolder);
            }
            File.Copy(session.GeometryPath, Path.Combine(newFolder, "GEOMETRY.BIN"), overwrite: true);
            File.Copy(session.TexturesPath, Path.Combine(newFolder, "TEXTURES.BIN"), overwrite: true);
            log($"Installed into {newFolder}");

            if (artifactsDir != null)
            {
                string snapDir = Path.Combine(artifactsDir, session.Name);
                Directory.CreateDirectory(snapDir);
                File.Copy(Path.Combine(newFolder, "GEOMETRY.BIN"), Path.Combine(snapDir, "GEOMETRY.BIN"), overwrite: true);
                File.Copy(Path.Combine(newFolder, "TEXTURES.BIN"), Path.Combine(snapDir, "TEXTURES.BIN"), overwrite: true);
                string globalBBackupSnap = Path.Combine(artifactsDir, Path.GetFileName(backupPath));
                File.Copy(backupPath, globalBBackupSnap, overwrite: true);
                log($"Snapshotted install + GlobalB backup into {artifactsDir}");

                if (gitCommit)
                {
                    if (gitRepo == null) throw new UsageException("gitCommit requires gitRepo.");
                    RunGit(gitRepo, log, "add", "-A", "--", RelativeTo(gitRepo, snapDir), RelativeTo(gitRepo, globalBBackupSnap));
                    string msg = $"CarArchiveInstaller: install {session.Name} from {Path.GetFileName(session.Archive)} (donor {session.Donor})";
                    RunGit(gitRepo, log, "commit", "-m", msg);
                    log("Committed.");
                }
            }

            return new ApplyResult { BackupPath = backupPath, InstalledFolder = newFolder, Sha256BeforeSave = hash };
        }

        // ---------- archive handling ----------

        private static string ExtractArchive(string archivePath, Action<string> log)
        {
            if (Directory.Exists(archivePath))
            {
                log($"Using already-extracted folder: {archivePath}");
                return archivePath;
            }
            if (!File.Exists(archivePath)) throw new UsageException($"Archive not found: {archivePath}");

            string dest = Path.Combine(Path.GetTempPath(), "CarArchiveInstaller_" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(dest);
            string ext = Path.GetExtension(archivePath).ToLowerInvariant();

            if (ext == ".zip")
            {
                ZipFile.ExtractToDirectory(archivePath, dest);
            }
            else if (ext == ".rar")
            {
                string unrar = FindUnrar();
                var psi = new ProcessStartInfo(unrar, $"x -y \"{archivePath}\" \"{dest}\\\"")
                {
                    UseShellExecute = false,
                    RedirectStandardOutput = true,
                    RedirectStandardError = true,
                };
                using var proc = Process.Start(psi);
                string stdout = proc.StandardOutput.ReadToEnd();
                string stderr = proc.StandardError.ReadToEnd();
                proc.WaitForExit();
                if (proc.ExitCode != 0)
                    throw new Exception($"UnRAR failed (exit {proc.ExitCode}):\n{stdout}\n{stderr}");
            }
            else
            {
                throw new UsageException($"Unsupported archive extension: {ext} (expected .rar, .zip, or a folder)");
            }

            log($"Extracted archive to {dest}");
            return dest;
        }

        private static string FindUnrar()
        {
            string[] candidates = {
                @"C:\Program Files\WinRAR\UnRAR.exe",
                @"C:\Program Files (x86)\WinRAR\UnRAR.exe",
            };
            foreach (var c in candidates) if (File.Exists(c)) return c;
            throw new Exception("UnRAR.exe not found on this machine.");
        }

        private static string FindFileRecursive(string root, string name)
        {
            return Directory.EnumerateFiles(root, name, SearchOption.AllDirectories)
                .OrderBy(p => p.Length)
                .FirstOrDefault();
        }

        private static void CopyDirectory(string source, string dest)
        {
            Directory.CreateDirectory(dest);
            foreach (var file in Directory.GetFiles(source))
                File.Copy(file, Path.Combine(dest, Path.GetFileName(file)), overwrite: true);
            foreach (var dir in Directory.GetDirectories(source))
                CopyDirectory(dir, Path.Combine(dest, Path.GetFileName(dir)));
        }

        private static string Sha256(string path)
        {
            using var sha = SHA256.Create();
            using var stream = File.OpenRead(path);
            return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "");
        }

        // ---------- GEOMETRY.BIN chunk reading (proven format: see BuildMustangGeometry.cs in NikkiInspect) ----------

        private static uint Word(byte[] data, int offset) => BitConverter.ToUInt32(data, offset);

        private static IEnumerable<(uint Id, int Offset, int Size)> Chunks(byte[] data, int first, int end)
        {
            for (int offset = first; offset < end;)
            {
                if (end - offset < 8) throw new InvalidDataException("Truncated geometry chunk header.");
                int size = checked((int)Word(data, offset + 4));
                if (size > end - offset - 8) throw new InvalidDataException($"Invalid chunk length at {offset:X8}.");
                yield return (Word(data, offset), offset, size);
                offset += 8 + size;
            }
        }

        private static List<uint> ReadGeometryKeys(string path)
        {
            byte[] data = File.ReadAllBytes(path);
            if (data.Length < 8 || Word(data, 0) != GeometryMagic || Word(data, 4) > data.Length - 8)
                throw new InvalidDataException($"Not a recognized GEOMETRY.BIN container: {path}");
            int containerEnd = checked((int)Word(data, 4) + 8);
            var children = Chunks(data, 8, containerEnd).ToArray();
            var table = children.Single(c => c.Id == TableMagic);
            var contents = Chunks(data, table.Offset + 8, table.Offset + 8 + table.Size).ToArray();
            var header = contents.Single(c => c.Id == HeaderMagic);
            var hashes = contents.Single(c => c.Id == HashesMagic);
            int count = checked((int)Word(data, header.Offset + 20));
            if (hashes.Size != 8 * count)
                throw new InvalidDataException($"Inconsistent mesh table in {path}.");
            var keys = new List<uint>(count);
            for (int i = 0; i < count; i++)
                keys.Add(Word(data, hashes.Offset + 8 + 8 * i));
            return keys;
        }

        // ---------- TEXTURES.BIN mip-chain consistency (proven format: see
        // NikkiInspect/texture_meta_probe and BuildMustangMipCounts.mjs) ----------

        // DXT1 ("DXTC1") stores one 8-byte block per 4x4 pixel tile; DXT3/DXT5
        // store 16. Matches the block-size convention already verified against
        // real installed files in BuildMustangMipCounts.mjs.
        private static int BlockBytesFor(string compression) =>
            compression.IndexOf("DXTC1", StringComparison.OrdinalIgnoreCase) >= 0 ? 8 : 16;

        private static int MipChainSize(int width, int height, int blockBytes, int levels)
        {
            int size = 0;
            for (int i = 0; i < levels; i++)
            {
                size += ((width + 3) / 4) * ((height + 3) / 4) * blockBytes;
                width = Math.Max(1, width >> 1);
                height = Math.Max(1, height >> 1);
            }
            return size;
        }

        private static (int bankCount, int textureCount, List<TextureMipIssue> issues) CheckTextureMips(string texturesPath)
        {
            var map = new Datamap();
            map.Load(new NikkiOptions(texturesPath));
            var issues = new List<TextureMipIssue>();
            int bankCount = 0, textureCount = 0;
            foreach (TPKBlock bank in map.TPKBlocks)
            {
                bankCount++;
                foreach (Texture tex in bank.Textures)
                {
                    textureCount++;
                    int blockBytes = BlockBytesFor(tex.Compression.ToString());
                    int declared = tex.Mipmaps;
                    int actualLen = tex.Data.Length;
                    int expectedLen = MipChainSize(tex.Width, tex.Height, blockBytes, declared);
                    if (expectedLen == actualLen) continue;

                    int implied = -1;
                    for (int lvl = 1; lvl <= 16; lvl++)
                        if (MipChainSize(tex.Width, tex.Height, blockBytes, lvl) == actualLen) { implied = lvl; break; }

                    issues.Add(new TextureMipIssue
                    {
                        Bank = bank.CollectionName,
                        Key = tex.BinKey,
                        TextureName = tex.CollectionName,
                        Width = tex.Width,
                        Height = tex.Height,
                        Compression = tex.Compression.ToString(),
                        DeclaredMipmaps = declared,
                        DataLength = actualLen,
                        ImpliedMipmaps = implied,
                    });
                }
            }
            return (bankCount, textureCount, issues);
        }

        private static List<CoverageEntry> BuildCoverageReport(object dbModelPartCollection, HashSet<uint> realKeys)
        {
            var t = dbModelPartCollection.GetType();
            var modelCarParts = (System.Collections.IEnumerable)t.GetProperty("ModelCarParts").GetValue(dbModelPartCollection);

            var byGroup = new SortedDictionary<string, CoverageEntry>(StringComparer.Ordinal);
            foreach (var part in modelCarParts)
            {
                var pt = part.GetType();
                object Get(string name) { try { return pt.GetProperty(name)?.GetValue(part); } catch { return null; } }
                string group = Get("CarPartGroupID")?.ToString() ?? "UNKNOWN";
                if (!byGroup.ContainsKey(group)) byGroup[group] = new CoverageEntry { Group = group };
                foreach (var lod in new[] { "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" })
                {
                    var v = Get(lod);
                    if (v == null) continue;
                    string s = v.ToString();
                    if (!s.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ||
                        !uint.TryParse(s.Substring(2), System.Globalization.NumberStyles.HexNumber, null, out var hv) || hv == 0) continue;
                    var entry = byGroup[group];
                    entry.Total++;
                    if (realKeys.Contains(hv)) entry.Present++;
                }
            }
            return byGroup.Values.ToList();
        }

        // ---------- git ----------

        private static string RelativeTo(string root, string path)
        {
            var rootUri = new Uri(AppendSlash(root));
            var pathUri = new Uri(path);
            return Uri.UnescapeDataString(rootUri.MakeRelativeUri(pathUri).ToString()).Replace('/', Path.DirectorySeparatorChar);
        }

        private static string AppendSlash(string path) => path.EndsWith(Path.DirectorySeparatorChar.ToString()) ? path : path + Path.DirectorySeparatorChar;

        private static void RunGit(string repoRoot, Action<string> log, params string[] args)
        {
            var psi = new ProcessStartInfo("git", string.Join(" ", args.Select(a => a.Contains(' ') ? $"\"{a}\"" : a)))
            {
                WorkingDirectory = repoRoot,
                UseShellExecute = false,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
            };
            using var proc = Process.Start(psi);
            string stdout = proc.StandardOutput.ReadToEnd();
            string stderr = proc.StandardError.ReadToEnd();
            proc.WaitForExit();
            log(stdout);
            if (proc.ExitCode != 0) throw new Exception($"git {args[0]} failed:\n{stderr}");
        }
    }
}
