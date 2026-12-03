using System;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using System.Collections.Generic;
using Nikki.Core;
using Nikki.Utils;

internal static class Program
{
    private static int Main(string[] args)
    {
        var assembly = Assembly.LoadFrom(@"C:\Games\NFS Addon\Binary\Binary_v2.8.3\Nikki.dll");
        foreach (var type in assembly.GetTypes().Where(t =>
            t.FullName == "Nikki.Support.Underground1.Class.TPKBlock" ||
            t.FullName == "Nikki.Support.Underground1.Class.Texture" ||
            t.FullName == "Nikki.Support.Underground1.Datamap"))
        {
            Console.WriteLine("TYPE " + type.FullName);
            foreach (var c in type.GetConstructors(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance))
                Console.WriteLine("  CTOR(" + string.Join(",", c.GetParameters().Select(x => x.ParameterType.Name + " " + x.Name)) + ")");
            foreach (var p in type.GetProperties(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static))
                Console.WriteLine("  PROP " + p.PropertyType.Name + " " + p.Name);
            foreach (var f in type.GetFields(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static))
                Console.WriteLine("  FIELD " + f.FieldType.Name + " " + f.Name);
            foreach (var m in type.GetMethods(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly))
                Console.WriteLine("  METHOD " + m.ReturnType.Name + " " + m.Name + "(" + string.Join(",", m.GetParameters().Select(x => x.ParameterType.Name + " " + x.Name)) + ")");
        }
        if (args.Length > 0)
        {
            var db = new Nikki.Support.Underground1.Datamap();
            db.Load(new Options(args[0]));
            Console.WriteLine("DATABASE LOADED");
            Console.WriteLine("CAR TYPES: " + db.CarTypeInfos.Count);
            Console.WriteLine("CAR TYPE INDEX|COLLECTION|BINKEY|USAGETYPE|MANUFACTURER");
            for (var carIndex = 0; carIndex < db.CarTypeInfos.Count; ++carIndex)
            {
                var car = db.CarTypeInfos[carIndex];
                Console.WriteLine("CARINDEX|" + carIndex + "|" + car.CollectionName + "|0x" +
                    car.BinKey.ToString("X8") + "|" + car.UsageType + "|" + car.ManufacturerName);
                if (car.UsageType.ToString().Equals("Racer", StringComparison.OrdinalIgnoreCase))
                {
                    var parts = db.DBModelParts.FirstOrDefault(x => x.CollectionName.Equals(
                        car.CollectionName, StringComparison.OrdinalIgnoreCase));
                    Console.WriteLine("RACERPARTS|" + carIndex + "|" + car.CollectionName + "|" +
                        (parts == null ? "MISSING" : "0x" + parts.BinKey.ToString("X8") + "|" + parts.ModelCarParts.Count));
                }
            }
            foreach (var item in db.CarTypeInfos)
                if (item.CollectionName.IndexOf("COOP", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("NEON", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("MUSTANG", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("SENTRA", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("CIVIC", StringComparison.OrdinalIgnoreCase) >= 0)
                {
                    Console.WriteLine("CAR " + item.CollectionName + " " + item.BinKey.ToString("X8"));
                    var scalarProps = item.GetType().GetProperties(BindingFlags.Public | BindingFlags.Instance)
                        .Where(p => p.PropertyType.IsPrimitive || p.PropertyType.IsEnum || p.PropertyType == typeof(string));
                    foreach (var p in scalarProps)
                    {
                        try { Console.WriteLine("  CARPROP " + p.Name + "=" + (p.GetValue(item)?.ToString() ?? "<null>")); }
                        catch { }
                    }
                }
            Console.WriteLine("DB MODEL PARTS: " + db.DBModelParts.Count);
            foreach (var item in db.DBModelParts)
                if (item.CollectionName.IndexOf("COOP", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("NEON", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("STYLE", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("MUSTANG", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("GT500", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    item.CollectionName.IndexOf("SENTRA", StringComparison.OrdinalIgnoreCase) >= 0)
                {
                    Console.WriteLine("DBMODEL " + item.CollectionName + " " + item.BinKey.ToString("X8") + " parts=" + item.ModelCarParts.Count);
                    foreach (var part in item.ModelCarParts)
                    {
                        var t = part.GetType();
                        object Get(string name) { try { return t.GetProperty(name)?.GetValue(part); } catch { return null; } }
                        var groupVal = Get("CarPartGroupID");
                        Console.WriteLine("  PART|" + Get("PartName") + "|" + groupVal + "|" + (groupVal == null ? "" : Convert.ToInt32(groupVal).ToString()) + "|" + Get("GeometryLodA") + "|" + Get("GeometryLodB") + "|" + Get("GeometryLodC") + "|" + Get("GeometryLodD"));
                    }
                }
            if (args.Length > 1)
            {
                var geometryText = Encoding.ASCII.GetString(System.IO.File.ReadAllBytes(args[1]));
                var geometryHashes = new HashSet<uint>(Regex.Matches(geometryText, @"[A-Z0-9_]{5,}")
                    .Cast<Match>().Select(m => m.Value.BinHash()));
                var checkName = args.Length > 2 ? args[2] : "COOPERS";
                var coopers = db.DBModelParts.FirstOrDefault(x => x.CollectionName.Equals(checkName, StringComparison.OrdinalIgnoreCase));
                if (coopers != null)
                {
                    Console.WriteLine("GEOMETRY HASH CHECK " + checkName + " count=" + geometryHashes.Count);
                    foreach (var part in coopers.ModelCarParts)
                    {
                        var t = part.GetType();
                        foreach (var lod in new[] { "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" })
                        {
                            object v = null;
                            try { v = t.GetProperty(lod)?.GetValue(part); } catch { }
                            if (v == null) continue;
                            var s = v.ToString();
                            if (!s.StartsWith("0x", StringComparison.OrdinalIgnoreCase) || !uint.TryParse(s.Substring(2), System.Globalization.NumberStyles.HexNumber, null, out var h) || h == 0) continue;
                            if (!geometryHashes.Contains(h)) Console.WriteLine("GEOMETRY_MISSING|" + part.PartName + "|" + lod + "|0x" + h.ToString("X8"));
                        }
                    }
                }
            }
        }
        return 0;
    }
}
