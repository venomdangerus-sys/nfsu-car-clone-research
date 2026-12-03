using System;using System.IO;using System.Linq;using System.Collections.Generic;using System.Security.Cryptography;using Nikki.Core;using Nikki.Support.Underground1;
class Validate {
 static string Sha(byte[] b){using(var h=SHA256.Create())return BitConverter.ToString(h.ComputeHash(b)).Replace("-","");}
 static int Main(string[] a){try{
 var before=new Datamap();before.Load(new Options(a[0]));var after=new Datamap();after.Load(new Options(a[1]));
 var src=before.TPKBlocks.SelectMany(b=>b.Textures).ToDictionary(t=>t.BinKey);
 var dst=after.TPKBlocks.SelectMany(b=>b.Textures).ToDictionary(t=>t.BinKey);
 if(after.TPKBlocks.Count!=1||src.Count!=148||dst.Count!=148)throw new Exception("bank/texture count mismatch");
 int n=0;foreach(var row in File.ReadAllLines(a[2]).Skip(1)){var r=row.Split('\t');uint old=Convert.ToUInt32(r[0],16),key=Convert.ToUInt32(r[3],16);var x=src[old];var y=dst[key];
 if(x.Width!=y.Width||x.Height!=y.Height||x.Mipmaps!=y.Mipmaps||x.Compression!=y.Compression||!x.Data.SequenceEqual(y.Data)||!x.GetDDSArray(false).SequenceEqual(y.GetDDSArray(false)))throw new Exception("Texture mismatch "+r[1]);
 n++;}
 Console.WriteLine("NIKKI_VALIDATED banks=1 textures="+n+" dataAndDDSIdentical=148 sha256="+Sha(File.ReadAllBytes(a[1])));return 0;
 }catch(Exception e){Console.Error.WriteLine(e);return 1;}}
}
