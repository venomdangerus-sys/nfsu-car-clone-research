using System;
using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;

internal static class InstallMustangFullIsolation
{
    const string Game = @"C:\Games\NFSU Graphics Menu Test";
    const string ExeHash = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
    const string OldTexture = "B9AFC3AC93CF2F77EA9271A573CEE8927F0E46F5E659A2B5BA79550E508E5B12";
    const string NewTexture = "9D43E0F73EB7C0C2BDC97DFABA7888DE582A6A6174F7DA4F8500A6B418F6CBD9";
    const string OldGeometry = "DD14FB5A535E2745D78203E64C6656B4BE31DE867B957929D77DDCEF156CEE93";
    const string NewGeometry = "5AE1300A343297FB1D7B4572B832E507DC7F820C2CE85CA9B37A514F86F751C1";

    sealed class Asset
    {
        public string Target, OldSource, NewSource, OldHash, NewHash;
        public string Current, Stage;
    }
    static string Sha(string path)
    {
        using (var sha = SHA256.Create()) using (var f = File.OpenRead(path))
            return BitConverter.ToString(sha.ComputeHash(f)).Replace("-", "");
    }
    static void Require(bool good, string message)
    {
        if (!good) throw new InvalidOperationException(message);
    }
    static void Closed()
    {
        Require(Process.GetProcessesByName("Speed").Length == 0, "Close Speed.exe before replacing assets.");
    }
    static void Replace(Asset a, string source, string expectedCurrent, string expectedNew)
    {
        Closed();
        Require(Sha(a.Target) == expectedCurrent, "Target changed: " + a.Target);
        a.Stage = Path.Combine(Path.GetDirectoryName(a.Target),
            "mustang-isolation-" + Guid.NewGuid().ToString("N") + ".stage");
        File.Copy(source, a.Stage);
        Require(Sha(a.Stage) == expectedNew, "Stage hash mismatch: " + a.Stage);
        Closed();
        Require(Sha(a.Target) == expectedCurrent, "Target changed before replacement: " + a.Target);
        File.Replace(a.Stage, a.Target, null);
        a.Stage = null;
        Require(Sha(a.Target) == expectedNew, "Installed hash mismatch: " + a.Target);
    }

    static void Main(string[] args)
    {
        Require(args.Length == 1 && (args[0] == "Check" || args[0] == "Install" || args[0] == "Rollback"),
            "usage: Check | Install | Rollback");
        string dir = Path.GetDirectoryName(typeof(InstallMustangFullIsolation).Assembly.Location);
        var assets = new[] {
            new Asset { Target=Path.Combine(Game,"CARS","MUSTANG","TEXTURES.BIN"),
                OldSource=Path.Combine(dir,"TEXTURES.raw-isolated.BIN"),
                NewSource=Path.Combine(dir,"TEXTURES.fully-isolated.BIN"),
                OldHash=OldTexture, NewHash=NewTexture },
            new Asset { Target=Path.Combine(Game,"CARS","MUSTANG","GEOMETRY.BIN"),
                OldSource=Path.Combine(dir,"GEOMETRY.with-wheel-headlight-bumper.BIN"),
                NewSource=Path.Combine(dir,"GEOMETRY.fully-isolated.BIN"),
                OldHash=OldGeometry, NewHash=NewGeometry }
        };
        Require(Sha(Path.Combine(Game,"Speed.exe")) == ExeHash, "Unexpected Speed.exe SHA-256.");
        foreach (var a in assets) {
            Require(Sha(a.OldSource)==a.OldHash && Sha(a.NewSource)==a.NewHash,
                "Unexpected source asset: " + a.Target);
            a.Current=Sha(a.Target);
            Require(a.Current==a.OldHash || a.Current==a.NewHash,
                "Unexpected installed asset: " + a.Target + " " + a.Current);
        }
        Console.WriteLine("PREFLIGHT_OK textures=" + assets[0].Current + " geometry=" + assets[1].Current);
        if (args[0] == "Check") return;
        Closed();
        bool install = args[0] == "Install";
        try {
            foreach (var a in assets) {
                string desired = install ? a.NewHash : a.OldHash;
                if (Sha(a.Target) == desired) continue;
                Replace(a, install ? a.NewSource : a.OldSource, a.Current, desired);
            }
        } catch {
            foreach (var a in assets) {
                try {
                    if (Sha(a.Target) == a.Current) continue;
                    string source = a.Current == a.OldHash ? a.OldSource : a.NewSource;
                    Replace(a, source, Sha(a.Target), a.Current);
                } catch (Exception e) {
                    Console.Error.WriteLine("RECOVERY_FAILED " + a.Target + ": " + e.Message);
                }
            }
            throw;
        } finally {
            foreach (var a in assets) if (a.Stage != null && File.Exists(a.Stage)) File.Delete(a.Stage);
        }
        Require(Sha(assets[0].Target) == (install ? NewTexture : OldTexture) &&
            Sha(assets[1].Target) == (install ? NewGeometry : OldGeometry), "Final verification failed.");
        Console.WriteLine((install ? "INSTALL_OK " : "ROLLBACK_OK ") +
            "textures=" + Sha(assets[0].Target) + " geometry=" + Sha(assets[1].Target));
    }
}
