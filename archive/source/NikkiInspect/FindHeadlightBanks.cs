using System;
using System.Linq;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class FindHeadlightBanks
{
    private static void Main(string[] args)
    {
        // args: Sentra TEXTURES.BIN
        var db = new Datamap();
        db.Load(new Options(args[0]));
        var missing = new uint[] {
            0x28224106,0x3B486026,0x501CC00A,0x542388DD,0x6F949B03,0x8BEDEA1C,
            0x8F012570,0x95485F05,0x9B364B51,0xA35D3C12,0xA4C32C79,0xA76B7132,
            0xB3A09713,0xCEA2609F,0xDD707569
        };
        foreach (var bank in db.TPKBlocks)
        {
            var hit = bank.Textures.Where(t => missing.Contains(t.BinKey)).ToArray();
            if (hit.Length > 0)
                Console.WriteLine($"BANK {bank.CollectionName} file={bank.Filename} textures={bank.Textures.Count} matches={hit.Length}: " +
                    string.Join(",", hit.Select(t => t.CollectionName + "=" + t.BinKey.ToString("X8"))));
        }
        Console.WriteLine("Total banks in Sentra TEXTURES.BIN: " + db.TPKBlocks.Count);
        foreach (var bank in db.TPKBlocks)
            Console.WriteLine($"ALLBANK {bank.CollectionName} textures={bank.Textures.Count}");
    }
}
