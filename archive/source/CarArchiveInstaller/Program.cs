using System;
using CarInstallerCore;

namespace CarArchiveInstaller
{
    // Thin CLI wrapper over CarInstallerCore.Installer -- see CarArchiveInstallerGui
    // for the graphical version of the same tool. Both share the exact same
    // clone/extract/coverage-report/apply logic in CarInstallerCore.
    internal static class Program
    {
        private static int Main(string[] args)
        {
            if (args.Length > 0 && args[0] == "--scan-exe")
                return RunScanExe(args);
            if (args.Length > 0 && args[0] == "--patch-car-count")
                return RunPatchCarCount(args);

            CliArgs cli;
            try { cli = CliArgs.Parse(args); }
            catch (UsageException ex)
            {
                Console.Error.WriteLine("ERROR: " + ex.Message);
                PrintUsage();
                return 2;
            }

            try { return Run(cli); }
            catch (Exception ex)
            {
                Console.Error.WriteLine("FATAL: " + ex.Message);
                return 1;
            }
        }

        // Build-independent: finds every "resolve CarTypeInfo by model hash,
        // bounded to N cars" site in any Speed.exe (see CarCountBoundTool for
        // the exact byte shape). This is the thing that needs raising by 1
        // for each car cloned as a brand new CarTypeInfo (not --replace) to
        // actually be resolvable/selectable -- on its own this has NOT been
        // enough to make a new slot appear in Quick Race in every build
        // tried this session (there may be a second, as-yet-unidentified
        // gate specific to populating that screen's visible list), but it
        // is a necessary, safe, build-independent step and a real artifact
        // of this session's investigation, not a guess.
        private static int RunScanExe(string[] args)
        {
            if (args.Length < 2) { Console.Error.WriteLine("Usage: --scan-exe <path to Speed.exe>"); return 2; }
            var sites = CarCountBoundTool.Scan(args[1]);
            Console.WriteLine($"{args[1]}: {sites.Count} site(s) found");
            foreach (var s in sites)
                Console.WriteLine($"  VA=0x{s.VirtualAddress:X8} fileOffset=0x{s.FileOffset:X} currentBound=0x{s.CurrentBound:X2} ({s.CurrentBound})");
            return 0;
        }

        private static int RunPatchCarCount(string[] args)
        {
            if (args.Length < 4) { Console.Error.WriteLine("Usage: --patch-car-count <path to Speed.exe> <currentBound decimal> <newBound decimal>"); return 2; }
            string exePath = args[1];
            byte current = byte.Parse(args[2]);
            byte @new = byte.Parse(args[3]);
            string backupDir = System.IO.Path.Combine(System.IO.Path.GetDirectoryName(exePath), "Backups");
            int count = CarCountBoundTool.Patch(exePath, current, @new, backupDir, Console.WriteLine);
            Console.WriteLine($"Patched {count} site(s).");
            return 0;
        }

        private static void PrintUsage()
        {
            Console.Error.WriteLine(@"
CarArchiveInstaller --archive <path.rar|.zip|folder> --game-root <folder>
                     ( --donor <DONOR_NAME> --name <NEW_NAME>
                       | --replace <EXISTING_CAR_NAME> )
                     [--manufacturer <NAME>] [--apply] [--force]
                     [--artifacts-dir <folder for backup snapshots>]
                     [--git-repo <repo root>] [--git-commit]

--donor + --name clones the donor as a brand new car (new CarTypeInfo
entry, new slot) -- but a new slot beyond the game's original car count is
NOT guaranteed to appear in the Quick Race / Customize Ride picker; that
depends on a separate, hardcoded FE CarStore limit this tool does not
touch.

--replace <NAME> installs directly into that EXISTING car's own slot (its
GEOMETRY.BIN/TEXTURES.BIN are overwritten in place, backed up first; no new
database entry is created). Since the slot already exists and is already
shown by the game, this is guaranteed to appear in the picker. This is also
what most car-skin archives are built for (see their own README). The
replaced car's own look is gone until you restore it from the backup this
tool writes to Global\Backups.

Without --apply, this only extracts the archive, prepares the car in
memory, and prints a geometry/texture coverage report (what will/won't
render) -- nothing on disk is changed. Re-run with --apply once the report
looks acceptable.");
        }

        private static int Run(CliArgs cli)
        {
            Console.WriteLine($"Mode: {(cli.Apply ? "APPLY (will write files)" : "DRY RUN (report only, nothing written)")}");

            var session = Installer.Analyze(cli.Archive, cli.Donor, cli.Name, cli.Manufacturer, cli.GameRoot, Console.WriteLine);
            if (session.IsReplace)
                Console.WriteLine($"REPLACE MODE: overwriting {session.Name}'s own geometry/textures in place (original will be backed up).");

            Console.WriteLine($"New GEOMETRY.BIN really contains {session.RealMeshCount} mesh entries.");
            Console.WriteLine();
            Console.WriteLine("Geometry coverage by part category (present / expected LOD references):");
            foreach (var c in session.Coverage)
                Console.WriteLine($"  {c.Group,-24} {c.Present,4}/{c.Total,-4} {c.Status}");
            Console.WriteLine();
            Console.WriteLine("MISSING on the default (non-tuned) slot means that visible part will not");
            Console.WriteLine("render in its stock appearance; PARTIAL/MISSING elsewhere only limits what");
            Console.WriteLine("can be chosen in Customize Ride for that category.");

            Console.WriteLine();
            Console.WriteLine($"New TEXTURES.BIN: {session.TextureBankCount} bank(s), {session.TextureCount} texture(s).");
            if (session.TextureMipIssues.Count == 0)
            {
                Console.WriteLine("All textures' declared mip count matches their actual pixel data length.");
            }
            else
            {
                Console.WriteLine($"{session.TextureMipIssues.Count} texture(s) have a declared mip count that does NOT");
                Console.WriteLine("match their actual data length -- the game will likely show these as a flat");
                Console.WriteLine("color (DEFAULTALPHA) or, worse, read/copy past the end of the buffer:");
                foreach (var t in session.TextureMipIssues)
                    Console.WriteLine($"  0x{t.Key:X8} {t.TextureName,-28} {t.Width}x{t.Height} {t.Compression} declared={t.DeclaredMipmaps} dataLen={t.DataLength} impliedMipmaps={t.ImpliedMipmaps}");
            }

            if (!cli.Apply)
            {
                Console.WriteLine();
                Console.WriteLine("Dry run complete. Nothing was written. Re-run with --apply to install.");
                return 0;
            }

            var result = Installer.Apply(session, cli.ArtifactsDir, cli.GitCommit, cli.GitRepo, cli.Force, Console.WriteLine);

            Console.WriteLine();
            Console.WriteLine($"Done. {session.Name} installed (backup: {result.BackupPath}).");
            if (session.IsReplace)
            {
                Console.WriteLine("Replace mode: this car's slot already existed and was already shown by the");
                Console.WriteLine("game, so it should already appear in the Quick Race / Customize Ride picker.");
            }
            else
            {
                Console.WriteLine("Whether it appears in the Quick Race / Customize Ride picker still depends");
                Console.WriteLine("on the FE CarStore sidecar's own hardcoded index ceiling");
                Console.WriteLine("(CarStoreAddonPrototype.cpp) -- this tool does not touch that file.");
            }
            return 0;
        }
    }

    internal sealed class CliArgs
    {
        public string Archive;
        public string Donor;
        public string Name;
        public string GameRoot;
        public string Manufacturer;
        public bool Apply;
        public bool Force;
        public string ArtifactsDir;
        public string GitRepo;
        public bool GitCommit;

        public static CliArgs Parse(string[] args)
        {
            var r = new CliArgs();
            for (int i = 0; i < args.Length; i++)
            {
                string Next() => i + 1 < args.Length ? args[++i] : throw new UsageException($"Missing value for {args[i]}");
                switch (args[i])
                {
                    case "--archive": r.Archive = Next(); break;
                    case "--donor": r.Donor = Next(); break;
                    case "--name": r.Name = Next(); break;
                    case "--replace": r.Donor = r.Name = Next(); break;
                    case "--game-root": r.GameRoot = Next(); break;
                    case "--manufacturer": r.Manufacturer = Next(); break;
                    case "--apply": r.Apply = true; break;
                    case "--force": r.Force = true; break;
                    case "--artifacts-dir": r.ArtifactsDir = Next(); break;
                    case "--git-repo": r.GitRepo = Next(); break;
                    case "--git-commit": r.GitCommit = true; break;
                    default: throw new UsageException($"Unknown argument: {args[i]}");
                }
            }
            if (r.Archive == null) throw new UsageException("--archive is required.");
            if (r.Donor == null || r.Name == null) throw new UsageException("Either --donor + --name, or --replace, is required.");
            if (r.GameRoot == null) throw new UsageException("--game-root is required.");
            return r;
        }
    }
}
