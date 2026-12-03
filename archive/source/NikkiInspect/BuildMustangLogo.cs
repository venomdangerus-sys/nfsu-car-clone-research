using System;
using System.Collections;
using System.IO;
using System.Linq;
using System.Text;
using Nikki.Core;
using Nikki.Support.Underground1;

class BuildMustangLogo {
 static uint Hash(string text){uint h=0xFFFFFFFF;foreach(char c in text)h=unchecked(h*33+c);return h;}
 static void Main(string[] a){
  if(a.Length!=5)throw new ArgumentException("active FrontB, logo-source FrontB, isolated TPK, output FrontB, DDS");
  if(a.Take(2).Any(p=>Path.GetFullPath(p)==Path.GetFullPath(a[3])))throw new ArgumentException("Use a distinct output");
  var active=new Datamap();active.Load(new Options(a[0]));
  var source=new Datamap();source.Load(new Options(a[1]));
  const string name="SECONDARY_LOGO_MUSTANG";uint key=Hash(name);
  if(active.TPKBlocks.Any(b=>b.Textures.Any(t=>t.BinKey==key)))throw new InvalidDataException("Mustang logo already exists");
  var bank=source.TPKBlocks.Single(b=>b.Textures.Any(t=>t.BinKey==key));
  var oldTexture=bank.Textures.Single(t=>t.BinKey==key);
  var texture=new Nikki.Support.Underground1.Class.Texture(name,a[4],bank);
  var alphaReference=active.TPKBlocks.SelectMany(b=>b.Textures).First(t=>t.CollectionName=="SECONDARY_LOGO_CIVIC");
  texture.AlphaBlendType=alphaReference.AlphaBlendType;
  texture.AlphaUsageType=alphaReference.AlphaUsageType;
  ((IList)bank.Textures).Clear();((IList)bank.Textures).Add(texture);
  bank.GetType().GetProperty("CollectionName").SetValue(bank,"MUSTANG_LOGO");
  using(var writer=new BinaryWriter(File.Create(a[2])))bank.Assemble(writer);
  byte[] original=File.ReadAllBytes(a[0]),tpk=File.ReadAllBytes(a[2]);
  using(var buffer=new MemoryStream())using(var writer=new BinaryWriter(buffer)){
   writer.Write(original);int gap=(128-original.Length%128)%128;if(gap<8)gap+=128;
   writer.Write(0);writer.Write(gap-8);writer.Write(new byte[gap-8]);writer.Write(tpk);
   File.WriteAllBytes(a[3],buffer.ToArray());
  }
  var check=new Datamap();check.Load(new Options(a[3]));
  var result=check.TPKBlocks.Single(b=>b.CollectionName=="MUSTANG_LOGO");
  if(result.Textures.Count!=1||result.Textures[0].BinKey!=key || !result.Textures[0].Data.SequenceEqual(texture.Data) || result.Textures[0].Width!=256 || result.Textures[0].Height!=64)throw new InvalidDataException("Logo verification failed");
  byte[] all=File.ReadAllBytes(a[3]);if(!original.SequenceEqual(all.Take(original.Length)))throw new InvalidDataException("Original prefix changed");
  Console.WriteLine($"LOGO_OK key={key:X8} size={texture.Width}x{texture.Height} prefixBytes={original.Length} isolatedBytes={tpk.Length}");
 }
}
