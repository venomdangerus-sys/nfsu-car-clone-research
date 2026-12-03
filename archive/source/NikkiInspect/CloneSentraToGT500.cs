using System;
using System.Linq;
using System.Reflection;
using Nikki.Core;
using Nikki.Support.Underground1;

// Clones the SENTRA car collection (CarTypeInfo + DBModelParts) under a new
// name "GT500", so the new slot keeps Sentra's own hardpoints/DBModelPart
// keys/skeleton (the GT500 mod is a geometry+texture replacement built for
// that exact skeleton -- see README.txt) while getting its own CarTypeInfo
// entry, BinKey and list index. Does not touch the original SENTRA entry.
internal static class CloneSentraToGT500
{
    private static void Main(string[] args)
    {
        // args[0] = GlobalB.lzc path, args[1] = output path (can be same file)
        var db = new Datamap();
        db.Load(new Options(args[0]));

        const string from = "SENTRA";
        const string to = "GT500";

        if (db.CarTypeInfos.Contains(to)) { Console.WriteLine("ABORT: " + to + " already exists in CarTypeInfos"); return; }
        if (db.DBModelParts.Contains(to)) { Console.WriteLine("ABORT: " + to + " already exists in DBModelParts"); return; }

        db.CarTypeInfos.Clone(to, from);
        db.DBModelParts.Clone(to, from);

        var car = db.CarTypeInfos.Find(to);
        var parts = db.DBModelParts.Find(to);
        if (car == null) { Console.WriteLine("ABORT: clone of CarTypeInfos did not produce " + to); return; }
        if (parts == null) { Console.WriteLine("ABORT: clone of DBModelParts did not produce " + to); return; }

        car.ManufacturerName = "FORD";

        Console.WriteLine("CLONED CarTypeInfo: CollectionName=" + car.CollectionName +
            " BinKey=0x" + car.BinKey.ToString("X8") + " VltKey=0x" + car.VltKey.ToString("X8") +
            " Manufacturer=" + car.ManufacturerName + " UsageType=" + car.UsageType);
        Console.WriteLine("CLONED DBModelParts: CollectionName=" + parts.CollectionName +
            " BinKey=0x" + parts.BinKey.ToString("X8") + " parts=" + parts.ModelCarParts.Count);

        Console.WriteLine("CAR TYPES NOW: " + db.CarTypeInfos.Count);

        db.Save(new Options(args[1]));
        Console.WriteLine("SAVED to " + args[1]);
    }
}
