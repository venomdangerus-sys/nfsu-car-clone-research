using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class Program
{
    private static readonly string[] Lods = { "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" };
    private static readonly string[] Scalar = { "PartName", "DebugName", "PartLabel", "BrandLabel", "CarPartGroupID", "UpgradeGroupID", "UpgradeStyle", "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" };
    private static object Read(object item, string name) => item.GetType().GetProperty(name, BindingFlags.Public | BindingFlags.Instance).GetValue(item);
    private static void Write(object item, string name, string value) => item.GetType().GetProperty(name, BindingFlags.Public | BindingFlags.Instance).SetValue(item, value);
    private static string Snapshot(object row)
    {
        var parts = (System.Collections.IEnumerable)Read(row, "ModelCarParts");
        return (string)Read(row, "CollectionName") + "|" + Read(row, "BinKey") + "|" +
            string.Join("\n", parts.Cast<object>().Select(p => string.Join("|", Scalar.Select(n => Read(p, n)?.ToString() ?? ""))));
    }
    private static HashSet<uint> References(object row)
    {
        var parts = (System.Collections.IEnumerable)Read(row, "ModelCarParts");
        return new HashSet<uint>(parts.Cast<object>().SelectMany(p => Lods.Select(n => Read(p, n)?.ToString() ?? ""))
            .Where(s => s.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
            .Select(s => Convert.ToUInt32(s.Substring(2), 16)));
    }
    private static Dictionary<uint, uint> Mapping(string file)
    {
        var map = new Dictionary<uint, uint>();
        foreach (string line in File.ReadAllLines(file))
        {
            if (line.Length == 0 || line[0] == '#') continue;
            var cells = line.Split('\t');
            if (cells.Length < 2) throw new InvalidDataException("Invalid map line: " + line);
            uint old = Convert.ToUInt32(cells[0], 16), next = Convert.ToUInt32(cells[1], 16);
            if (!map.TryAdd(old, next) || old == next) throw new InvalidDataException("Invalid duplicate or unchanged map key: " + cells[0]);
        }
        if (map.Count == 0 || map.Values.Distinct().Count() != map.Count) throw new InvalidDataException("Invalid map uniqueness.");
        return map;
    }
    private static void Main(string[] args)
    {
        if (args.Length != 3 && args.Length != 4) throw new ArgumentException("Export GlobalB output.tsv OR Patch GlobalB map.tsv output.lzc");
        var db = new Datamap(); db.Load(new Options(args[1]));
        var mustang = db.DBModelParts.Single(x => x.CollectionName == "MUSTANG");
        var oldRefs = References(mustang); var sentra=db.DBModelParts.Single(x=>x.CollectionName=="SENTRA"); var sentraNames=new HashSet<string>(sentra.ModelCarParts.Select(p=>Read(p,"PartName")?.ToString()??"")); Console.WriteLine($"PART_NAME_SHARED {mustang.ModelCarParts.Count(p=>sentraNames.Contains(Read(p,"PartName")?.ToString()??""))}/{mustang.ModelCarParts.Count}");
        if (args[0] == "Export" && args.Length == 3)
        {
            File.WriteAllLines(args[2], oldRefs.OrderBy(x => x).Select(x => x.ToString("X8")));
            Console.WriteLine($"EXPORT_OK parts={mustang.ModelCarParts.Count} refs={oldRefs.Count}");
            return;
        }
        if (args[0] != "Patch" || args.Length != 4) throw new ArgumentException("Invalid mode/arguments.");
        var map = Mapping(args[2]);
        if (!oldRefs.SetEquals(map.Keys) || mustang.ModelCarParts.Count != 144 || db.CarTypeInfos.Count != 45)
            throw new InvalidDataException("Mustang reference list or database shape changed.");
        var before = db.DBModelParts.Where(x => x.CollectionName != "MUSTANG")
            .ToDictionary(x => x.CollectionName, x => Snapshot(x));
        var mustangBefore = mustang.ModelCarParts.Select(p => string.Join("|", Scalar.Take(7).Select(n => Read(p, n)?.ToString() ?? ""))).ToArray();
        int changed = 0;
        foreach (var part in mustang.ModelCarParts)
        foreach (var field in Lods)
        {
            var text = Read(part, field)?.ToString() ?? "";
            if (!text.StartsWith("0x", StringComparison.OrdinalIgnoreCase)) continue;
            uint old = Convert.ToUInt32(text.Substring(2), 16);
            Write(part, field, "0x" + map[old].ToString("X8")); changed++;
        }
        db.Save(new Options(args[3]));
        var output = new Datamap(); output.Load(new Options(args[3]));
        var restored = output.DBModelParts.Single(x => x.CollectionName == "MUSTANG");
        if (output.CarTypeInfos.Count != db.CarTypeInfos.Count || output.DBModelParts.Count != db.DBModelParts.Count ||
            !References(restored).SetEquals(map.Values)) throw new InvalidDataException("Output database shape or Mustang references differ.");
        int i = 0;
        foreach (var part in restored.ModelCarParts)
        {
            string scalar = string.Join("|", Scalar.Take(7).Select(n => Read(part, n)?.ToString() ?? ""));
            if (scalar != mustangBefore[i++]) throw new InvalidDataException("Mustang non-geometry field changed.");
        }
        foreach (var row in output.DBModelParts.Where(x => x.CollectionName != "MUSTANG"))
            if (!before.TryGetValue(row.CollectionName, out string old) || old != Snapshot(row))
                throw new InvalidDataException("Other car row changed: " + row.CollectionName);
        Console.WriteLine($"PATCH_OK parts={restored.ModelCarParts.Count} fields={changed} uniqueRefs={map.Count} otherRows={before.Count}");
    }
}
