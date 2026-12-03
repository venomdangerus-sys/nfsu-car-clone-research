using System;using System.IO;using System.Linq;using System.Security.Cryptography;using Nikki.Core;using Nikki.Support.Underground1;
class BuildResidentBank {
 static string Sha(byte[] b){using(var h=SHA256.Create())return BitConverter.ToString(h.ComputeHash(b)).Replace("-","");}
 static int Main(string[] a){try{
 if(a.Length!=2)throw new Exception("Usage: input TEXTURES.BIN, output TEXTURES.BIN");
 if(Path.GetFullPath(a[0])==Path.GetFullPath(a[1]))throw new Exception("Output must differ from input");
 var input=File.ReadAllBytes(a[0]);if(Sha(input)!="90A6C79FAD808965AA7882C91E06456A8180F6ABE59316BDA4963D225064000A")throw new Exception("Input hash mismatch");
 var d=new Datamap();d.Load(new Options(a[0]));if(d.TPKBlocks.Count!=1||d.TPKBlocks[0].Textures.Count!=148)throw new Exception("Input bank count mismatch");
 var bank=d.TPKBlocks[0];var before=bank.Textures.ToDictionary(t=>t.BinKey,t=>t.GetDDSArray(false));
 var cp=bank.GetType().GetProperty("CompressionType");cp.SetValue(bank,Enum.Parse(cp.PropertyType,"RawDecompressed"));
 using(var ms=new MemoryStream())using(var bw=new BinaryWriter(ms)){bank.Assemble(bw);File.WriteAllBytes(a[1],ms.ToArray());}
 var check=new Datamap();check.Load(new Options(a[1]));if(check.TPKBlocks.Count!=1||check.TPKBlocks[0].Textures.Count!=148||check.TPKBlocks[0].CompressionType.ToString()!="RawDecompressed")throw new Exception("Output bank mismatch");
 int verified=0;foreach(var t in check.TPKBlocks[0].Textures){if(!before.ContainsKey(t.BinKey)||!before[t.BinKey].SequenceEqual(t.GetDDSArray(false)))throw new Exception("DDS mismatch "+t.CollectionName);verified++;}
 Console.WriteLine("RESIDENT_BANK_OK textures="+verified+" mode="+check.TPKBlocks[0].CompressionType+" bytes="+new FileInfo(a[1]).Length+" sha256="+Sha(File.ReadAllBytes(a[1])));return 0;
 }catch(Exception e){Console.Error.WriteLine(e);return 1;}}
}