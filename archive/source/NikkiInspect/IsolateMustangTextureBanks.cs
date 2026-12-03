using System;
using System.Linq;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;
using Nikki.Core;
using Nikki.Support.Underground1;
using Nikki.Support.Underground1.Class;
class Isolate {
 const uint Table=0x80134001,Header=0x00134002,Hashes=0x00134003,Offsets=0x00134004,TextureRefs=0x00134012;
 static uint Word(byte[] b,int o)=>BitConverter.ToUInt32(b,o);
 static uint Hash(string s){uint h=0xFFFFFFFF;foreach(char c in s)h=unchecked(h*33+c);return h;}
 static string Sha(byte[] b){using(var h=SHA256.Create())return BitConverter.ToString(h.ComputeHash(b)).Replace("-","");}
 static void Assert(bool v,string m){if(!v)throw new Exception(m);}
 static IEnumerable<(uint Id,int Offset,int Size)> Chunks(byte[] b,int first,int end){for(int o=first;o<end;){Assert(end-o>=8,"truncated chunk");int size=checked((int)Word(b,o+4));Assert(size>=0 && size<=end-o-8,"invalid chunk size");yield return(Word(b,o),o,size);o+=8+size;}}
 static void Main(string[] a){
  // current TEXTURES.BIN, current GEOMETRY.BIN, original SENTRA TEXTURES.BIN, output textures, output geometry
  var oldTex=File.ReadAllBytes(a[0]);var oldGeo=File.ReadAllBytes(a[1]);
  Assert(Sha(oldTex)=="F817E0C80E60FF813A1C0BE0853EF1A2C3C9C32476F7D700A5B054BB767A6814","unexpected texture input");
  Assert(Sha(oldGeo)=="DD14FB5A535E2745D78203E64C6656B4BE31DE867B957929D77DDCEF156CEE93","unexpected geometry input");
  Assert(oldTex.Length==0x180D00 && Word(oldTex,0xBB400)==0xB3300000,"unexpected TPK layout");
  var source=new Datamap();source.Load(new Options(a[2]));var bank=source.TPKBlocks.Single();
  uint[] keys={0x28224106,0x3B486026,0x501CC00A,0x542388DD,0x6F949B03,0x8BEDEA1C,0x8F012570,0x95485F05,0x9B364B51,0xA35D3C12,0xA4C32C79,0xA76B7132,0xB3A09713,0xCEA2609F,0xDD707569};
  var byKey=bank.Textures.ToDictionary(t=>t.BinKey);
  var owned=new Datamap();owned.Load(new Options(a[0]));
  var oldOwned=new HashSet<uint>(owned.TPKBlocks.Take(2).SelectMany(b=>b.Textures).Select(t=>t.BinKey));
  Assert(keys.All(k=>byKey.ContainsKey(k) && !oldOwned.Contains(k)),"unexpected source or owner keys");
  var aliases=new List<Texture>();var map=new Dictionary<uint,uint>();var dds=new Dictionary<uint,byte[]>();
  int index=0;
  foreach(uint oldKey in keys){
   var donor=byKey[oldKey];string name=$"MUSTANG_EXT_{index++:D2}";uint newKey=Hash(name);
   Assert(!oldOwned.Contains(newKey) && !map.Values.Contains(newKey),"alias collision");
   string scratch=Path.Combine(Path.GetDirectoryName(a[3]),"mustang-ext-source.dds");
   byte[] pixels=donor.GetDDSArray(false);File.WriteAllBytes(scratch,pixels);
   Texture alias;try{alias=new Texture(name,scratch,bank);}finally{File.Delete(scratch);}
   alias.AlphaBlendType=donor.AlphaBlendType;alias.AlphaUsageType=donor.AlphaUsageType;
   foreach(string field in new[]{"CompressionValue1","Flags","RenderingOrder"}){var p=alias.GetType().GetProperty(field);p.SetValue(alias,p.GetValue(donor));}
   aliases.Add(alias);map[oldKey]=newKey;dds[newKey]=pixels;
   Console.WriteLine($"REMAP {oldKey:X8}->{newKey:X8} {donor.CollectionName}->{name} {donor.Width}x{donor.Height}");
  }
  var list=(IList)bank.Textures;list.Clear();foreach(var t in aliases.OrderBy(t=>t.BinKey))list.Add(t);
  bank.GetType().GetProperty("CollectionName").SetValue(bank,"MUSTANG_EXTRAS");
  byte[] extra;using(var ms=new MemoryStream())using(var writer=new BinaryWriter(ms)){bank.Assemble(writer);extra=ms.ToArray();}
  var newTex=new byte[0xBB400+extra.Length];Buffer.BlockCopy(oldTex,0,newTex,0,0xBB400);Buffer.BlockCopy(extra,0,newTex,0xBB400,extra.Length);File.WriteAllBytes(a[3],newTex);
  var check=new Datamap();check.Load(new Options(a[3]));
  Assert(check.TPKBlocks.Count==3 && check.TPKBlocks[2].CollectionName=="MUSTANG_EXTRAS" && check.TPKBlocks[2].Textures.Count==15,"bad output TPK");
  var all=check.TPKBlocks.SelectMany(b=>b.Textures).ToArray();Assert(all.Select(t=>t.BinKey).Distinct().Count()==all.Length,"duplicate output keys");
  foreach(var t in check.TPKBlocks[2].Textures){Assert(dds.ContainsKey(t.BinKey) && t.Width>0 && t.Height>0 && t.Data.Length>0,"bad texture: "+t.CollectionName); Console.WriteLine($"CHECK_TEX {t.BinKey:X8} {t.CollectionName} {t.Width}x{t.Height} bytes={t.Data.Length} ddsSame={t.GetDDSArray(false).SequenceEqual(dds[t.BinKey])}");}
  Assert(oldTex.Take(0xBB400).SequenceEqual(newTex.Take(0xBB400)),"first banks changed");
  var newGeo=(byte[])oldGeo.Clone();int n=0;var children=Chunks(newGeo,8,checked((int)Word(newGeo,4)+8)).ToArray();var table=children.Single(c=>c.Id==Table);var parts=Chunks(newGeo,table.Offset+8,table.Offset+8+table.Size).ToArray();var header=parts.Single(c=>c.Id==Header);var offsets=parts.Single(c=>c.Id==Offsets);int count=checked((int)Word(newGeo,header.Offset+20));
  for(int i=0;i<count;i++){int row=offsets.Offset+8+20*i;int meshOffset=checked((int)Word(newGeo,row+4));int meshLength=checked((int)Word(newGeo,row+8));foreach(var chunk in Chunks(newGeo,meshOffset+8,meshOffset+meshLength)){if(chunk.Id!=TextureRefs)continue;for(int pos=chunk.Offset+8;pos<chunk.Offset+8+chunk.Size;pos+=8){uint k=Word(newGeo,pos);if(map.TryGetValue(k,out uint target)){BitConverter.GetBytes(target).CopyTo(newGeo,pos);n++;}}}}
  Assert(n==38,"expected 38 geometry refs, got "+n);File.WriteAllBytes(a[4],newGeo);
  Console.WriteLine($"ISOLATED oldTex={Sha(oldTex)} newTex={Sha(newTex)} oldGeo={Sha(oldGeo)} newGeo={Sha(newGeo)} refs={n} textures={all.Length}");
 }
}