using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class ValidateMustangFullIsolation
{
    private static void Require(bool ok, string message)
    {
        if (!ok) throw new InvalidDataException(message);
    }

    private static void Main(string[] args)
    {
        Require(args.Length == 4, "usage: old Mustang TEXTURES.BIN, candidate TEXTURES.BIN, stock Sentra TEXTURES.BIN, standalone TIRE.TPK");
        var oldMap = new Datamap(); oldMap.Load(new Options(args[0]));
        var newMap = new Datamap(); newMap.Load(new Options(args[1]));
        var sentraMap = new Datamap(); sentraMap.Load(new Options(args[2]));
        var tireMap = new Datamap(); tireMap.Load(new Options(args[3]));
        Require(oldMap.TPKBlocks.Count == 3 && newMap.TPKBlocks.Count == 3 && sentraMap.TPKBlocks.Count == 1 &&
            tireMap.TPKBlocks.Count == 1 && tireMap.TPKBlocks[0].Textures.Count == 1,
            "unexpected TPK block count");
        int compared = 0;
        var keys = new HashSet<uint>();
        for (int bank = 0; bank < 3; bank++)
        {
            var before = bank == 1 ? tireMap.TPKBlocks[0].Textures : oldMap.TPKBlocks[bank].Textures;
            var after = newMap.TPKBlocks[bank].Textures;
            Require(before.Count == after.Count, "texture count changed in bank " + bank);
            for (int i = 0; i < before.Count; i++)
            {
                Require(before[i].Data.SequenceEqual(after[i].Data), "raw texture changed " + bank + ":" + i +
                    " names=" + before[i].CollectionName + "/" + after[i].CollectionName +
                    " lengths=" + before[i].Data.Length + "/" + after[i].Data.Length +
                    " first=" + BitConverter.ToString(before[i].Data.Take(16).ToArray()) + "/" +
                    BitConverter.ToString(after[i].Data.Take(16).ToArray()));
                Require(before[i].GetDDSArray(false).SequenceEqual(after[i].GetDDSArray(false)),
                    "DDS changed " + bank + ":" + i);
                Require(keys.Add(after[i].BinKey), "duplicate output key");
                compared++;
            }
        }
        var stock = new HashSet<uint>(sentraMap.TPKBlocks[0].Textures.Select(x => x.BinKey));
        Require(!keys.Overlaps(stock), "a Mustang texture key still overlaps stock Sentra");
        Require(compared == 148 && keys.Count == 148, "unexpected texture total");
        Console.WriteLine("FULL_ISOLATION_OK textures=" + compared + " keys=" + keys.Count +
            " stockSentraOverlap=0 DDS=identical");
    }
}
