using System;
using System.Collections.Generic;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class CarAudit
{
    private static int Main(string[] args)
    {
        if (args.Length != 1) return 2;
        var db = new Datamap();
        db.Load(new Options(args[0]));
        Console.WriteLine("CAR_COUNT|" + db.CarTypeInfos.Count);
        var targetTextureKeys = new HashSet<uint> {
            0xC2F3B0CD, 0xDF1EAAD8, 0x63DA674B, 0x63DA6F53, 0x5697F4AC,
            0x4DEA10F3, 0xEB169E3E, 0xC14E85F1, 0xC14E8DF9, 0x405A5992,
            0x302266AF, 0x207D2C7A, 0x08BE3CAD, 0x08BE44B5, 0x699D66CE,
            0x5B2074FF, 0x5B207500
        };
        foreach (var tpk in db.TPKBlocks)
        {
            Console.WriteLine("TPK|" + tpk.CollectionName + "|textures=" + tpk.Textures.Count + "|file=" + tpk.Filename);
            foreach (var texture in tpk.Textures)
                if (targetTextureKeys.Contains(texture.BinKey) || texture.CollectionName.IndexOf("COOP", StringComparison.OrdinalIgnoreCase) >= 0 || texture.CollectionName.IndexOf("MINI", StringComparison.OrdinalIgnoreCase) >= 0)
                    Console.WriteLine("TEXTURE|" + tpk.CollectionName + "|" + texture.CollectionName + "|0x" + texture.BinKey.ToString("X8") + "|" + texture.Width + "x" + texture.Height + "|" + texture.Compression + "|" + texture.AlphaBlendType + "|" + texture.AlphaUsageType);
        }
        for (var i = 0; i < db.CarTypeInfos.Count; i++)
        {
            var c = db.CarTypeInfos[i];
            Console.WriteLine(string.Join("|", "CAR", i, c.CollectionName, "0x" + c.BinKey.ToString("X8"),
                c.ManufacturerName, c.Unknown1, c.Unknown2, c.Unknown3, c.UsageType, c.IsSkinnable,
                c.NumAvailableSkinNumbers, c.DefaultSkinNumber, c.AerodynamicsForceX, c.AerodynamicsForceZ,
                c.WheelOuterRadius, c.WheelInnerRadiusMin, c.WheelInnerRadiusMax));
        }
        return 0;
    }

}
