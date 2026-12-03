using System;
using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;

internal static class InstallMustangRawTextureIsolation
{
    const string Game = @"C:\Games\NFSU Graphics Menu Test";
    const string ExeHash = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
    const string BeforeHash = "F817E0C80E60FF813A1C0BE0853EF1A2C3C9C32476F7D700A5B054BB767A6814";
    const string AfterHash = "B9AFC3AC93CF2F77EA9271A573CEE8927F0E46F5E659A2B5BA79550E508E5B12";
    static string Sha(string path) { using(var sha=SHA256.Create()) using(var file=File.OpenRead(path)) return BitConverter.ToString(sha.ComputeHash(file)).Replace("-",""); }
    static void Require(bool ok,string message) { if(!ok) throw new InvalidOperationException(message); }
    static void Closed() { Require(Process.GetProcessesByName("Speed").Length==0,"Close Speed.exe before installation."); }
    static void Main(string[] args) {
        Require(args.Length==1 && (args[0]=="Check" || args[0]=="Install" || args[0]=="Rollback"),"usage: Check | Install | Rollback");
        string assets=Path.GetDirectoryName(typeof(InstallMustangRawTextureIsolation).Assembly.Location);
        string before=Path.Combine(assets,"TEXTURES.with-headlight.BIN");
        string after=Path.Combine(assets,"TEXTURES.raw-isolated.BIN");
        string target=Path.Combine(Game,"CARS","MUSTANG","TEXTURES.BIN");
        Require(Sha(Path.Combine(Game,"Speed.exe"))==ExeHash,"Unexpected Speed.exe SHA-256");
        Require(Sha(before)==BeforeHash && Sha(after)==AfterHash,"Unexpected package SHA-256");
        string current=Sha(target);Require(current==BeforeHash || current==AfterHash,"Unexpected installed Mustang TEXTURES.BIN SHA-256: "+current);
        string desired=args[0]=="Rollback"?BeforeHash:AfterHash;
        if(args[0]=="Check") { Console.WriteLine("CHECK_OK current="+current+" pending="+(current==desired?0:1)); return; }
        Closed();if(current==desired){Console.WriteLine(args[0]+"_OK already installed");return;}
        string stage=Path.Combine(Path.GetDirectoryName(target),"mustang-raw-"+Guid.NewGuid().ToString("N")+".stage");
        string source=args[0]=="Rollback"?before:after;
        try {
            File.Copy(source,stage);
            Require(Sha(stage)==desired,"Stage SHA-256 mismatch");
            Closed();Require(Sha(target)==current,"Target changed before replacement");
            File.Replace(stage,target,null);
            Require(Sha(target)==desired,"Installed SHA-256 mismatch");
            Console.WriteLine(args[0].ToUpperInvariant()+"_OK "+desired);
        } catch {
            if(File.Exists(target) && Sha(target)!=current && Sha(target)!=desired) {
                string recovery=current==BeforeHash?before:after;
                File.Copy(recovery,target,true);
            }
            throw;
        } finally { if(File.Exists(stage)) File.Delete(stage); }
    }
}
