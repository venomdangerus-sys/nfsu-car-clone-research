using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class BuildMustangRawIsolatedBank
{
    private const int BankOffset = 0xBB400;
    private const string OldHash = "F817E0C80E60FF813A1C0BE0853EF1A2C3C9C32476F7D700A5B054BB767A6814";
    private const string SentraHash = "DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090";
    private const string OutputHash = "B9AFC3AC93CF2F77EA9271A573CEE8927F0E46F5E659A2B5BA79550E508E5B12";
    private static readonly Dictionary<int,string> Aliases = new Dictionary<int,string> {
      [0] = "MST_DUP_000_I0XCEFP",
      [1] = "MST_DUP_001_QB4IWKA",
      [2] = "MST_DUP_002_YRDSG76",
      [5] = "MST_DUP_005_DP1Y9RR",
      [7] = "MST_DUP_007_UND94QN",
      [10] = "MST_DUP_010_LC68XIZ",
      [13] = "MST_DUP_013_QT2YJOL",
      [15] = "MST_DUP_015_Y1NBLYY",
      [17] = "MST_DUP_017_V2BV30W",
      [20] = "MST_DUP_020_ES8CALW",
      [24] = "MST_DUP_024_SUB57RT",
      [37] = "MST_DUP_037_8FCUPT2",
      [39] = "MST_DUP_039_8QS07TN",
      [46] = "MST_DUP_046_JT64EO7",
      [70] = "MST_DUP_070_JFIKPA8",
      [77] = "MST_DUP_077_J53A75X",
      [86] = "MST_DUP_086_4ACOOQ7",
      [90] = "MST_DUP_090_GG8GLGO",
      [96] = "MST_DUP_096_L2QKPF3",
      [98] = "MST_DUP_098_EKE59HU",
      [113] = "MST_DUP_113_OI7BZ2Q",
      [114] = "MST_DUP_114_QD8F6BU",
    };
    private static uint Word(byte[] b, int o) { return BitConverter.ToUInt32(b,o); }
    private static void Put(byte[] b, int o, uint v) { BitConverter.GetBytes(v).CopyTo(b,o); }
    private static void Require(bool good, string what) { if(!good) throw new InvalidDataException(what); }
    private static uint Hash(string s) { uint h=0xFFFFFFFF; foreach(char c in s) h=unchecked(h*33+c); return h; }
    private static string Sha(byte[] b) { using(var h=SHA256.Create()) return BitConverter.ToString(h.ComputeHash(b)).Replace("-",""); }
    private static void Name(byte[] b,int o,int len,string value) {
        byte[] x=Encoding.ASCII.GetBytes(value);Require(x.Length<len,"name too long");
        Array.Clear(b,o,len);Buffer.BlockCopy(x,0,b,o,x.Length);
    }
    private static void Main(string[] args) {
        Require(args.Length==3,"usage: original Mustang TEXTURES.BIN, stock Sentra TEXTURES.BIN, output TEXTURES.BIN");
        byte[] original=File.ReadAllBytes(args[0]),sentra=File.ReadAllBytes(args[1]);
        Require(Sha(original)==OldHash && original.Length==0x180D00,"unexpected Mustang input");
        Require(Sha(sentra)==SentraHash && sentra.Length==0xC6900,"unexpected Sentra input");
        Require(Word(original,BankOffset)==0xB3300000 && Word(sentra,0)==0xB3300000,"unexpected TPK boundaries");
        byte[] prefix=new byte[BankOffset];Buffer.BlockCopy(original,0,prefix,0,prefix.Length);
        byte[] donor=(byte[])sentra.Clone();
        string mainPath=@"Global\Art\Cars\MUSTANG\MUSTANG_Textures.tpk";
        Require(Word(prefix,0xB0)==Hash("CARTEXTURES.tpk"),"unexpected Mustang resource name");
        Name(prefix,0x70,64,mainPath);Put(prefix,0xB0,Hash(mainPath));
        string extrasPath=@"Global\Art\Cars\MUSTANG\MUSTANG_Extras.tpk";
        Require(Word(donor,0x80)==Hash(@"Global\Art\Cars\SENTRA\SENTRA_Textures.tpk"),"unexpected Sentra resource name");
        Name(donor,0x40,64,extrasPath);Put(donor,0x80,Hash(extrasPath));
        var firstBankKeys=new HashSet<uint>();for(int i=0;i<27;i++)firstBankKeys.Add(Word(prefix,0xD4+i*8));
        firstBankKeys.Add(0x57589AF1); // MUSTANG_TIRE in the existing second bank
        var keys=new uint[120];for(int i=0;i<120;i++)keys[i]=Word(donor,0xA4+i*8);
        int renamed=0;
        for(int i=0;i<120;i++) {
            int dataOffset=0x46C+i*20+4;uint oldData=Word(donor,dataOffset);
            Require(oldData>=0x5800 && oldData<sentra.Length,"invalid source pixel offset");
            Put(donor,dataOffset,checked(oldData+BankOffset));
            bool duplicate=firstBankKeys.Contains(keys[i]);
            Require(duplicate==Aliases.ContainsKey(i),"duplicate index list changed: "+i);
            if(!duplicate)continue;
            string alias=Aliases[i];uint target=Hash(alias);
            uint low=i==0?0:keys[i-1],high=i==119?uint.MaxValue:keys[i+1];
            Require(target>low && target<high,"alias key is out of sort order: "+i);
            foreach(int keyOffset in new[]{0xA4+i*8,0x46C+i*20,0xDF8+i*124}) {
                Require(Word(donor,keyOffset)==keys[i],"unexpected duplicate key field");Put(donor,keyOffset,target);
            }
            Name(donor,0xDE0+i*124,24,alias);keys[i]=target;renamed++;
        }
        Require(renamed==22 && keys.SequenceEqual(keys.OrderBy(x=>x)),"key mapping invalid");
        byte[] candidate=new byte[BankOffset+donor.Length];Buffer.BlockCopy(prefix,0,candidate,0,prefix.Length);Buffer.BlockCopy(donor,0,candidate,BankOffset,donor.Length);
        Require(Sha(candidate)==OutputHash,"unexpected generated candidate hash");File.WriteAllBytes(args[2],candidate);
        var originalMap=new Datamap();originalMap.Load(new Options(args[0]));
        var sentraMap=new Datamap();sentraMap.Load(new Options(args[1]));
        var outputMap=new Datamap();outputMap.Load(new Options(args[2]));
        Require(outputMap.TPKBlocks.Count==3 && outputMap.TPKBlocks[0].CollectionName=="MUSTANG_TEXTURES" && outputMap.TPKBlocks[2].CollectionName=="MUSTANG_EXTRAS","output bank names wrong");
        int verified=0;for(int bank=0;bank<3;bank++) {
            var from=bank==2?sentraMap.TPKBlocks[0]:originalMap.TPKBlocks[bank];var to=outputMap.TPKBlocks[bank];
            Require(from.Textures.Count==to.Textures.Count,"output texture count differs");
            for(int i=0;i<to.Textures.Count;i++) {
                Require(from.Textures[i].Data.SequenceEqual(to.Textures[i].Data) && from.Textures[i].GetDDSArray(false).SequenceEqual(to.Textures[i].GetDDSArray(false)),"pixel data changed: "+bank+":"+i);
                if(bank==2 && from.Textures[i].BinKey!=to.Textures[i].BinKey)Require(Hash(to.Textures[i].CollectionName)==to.Textures[i].BinKey,"name hash differs");
                verified++;
            }
        }
        var all=outputMap.TPKBlocks.SelectMany(x=>x.Textures).Select(x=>x.BinKey).ToArray();
        Require(verified==148 && all.Distinct().Count()==148,"missing or duplicate texture keys");
        Console.WriteLine("RAW_ISOLATION_OK textures="+verified+" renamed="+renamed+" sha256="+Sha(candidate));
    }
}
