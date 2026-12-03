using System;
using System.Linq;
using System.Reflection;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class InspectPresetRide
{
    private static void Main(string[] args)
    {
        var assembly = Assembly.LoadFrom(@"C:\Games\NFS Addon\Binary\Binary_v2.8.3\Nikki.dll");
        foreach (var type in assembly.GetTypes().Where(t =>
            t.FullName == "Nikki.Support.Underground1.Class.PresetRide" ||
            t.FullName == "Nikki.Support.Underground1.Framework.PresetRideManager"))
        {
            Console.WriteLine("TYPE " + type.FullName);
            foreach (var p in type.GetProperties(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static))
                Console.WriteLine("  PROP " + p.PropertyType.Name + " " + p.Name);
            foreach (var f in type.GetFields(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static))
                Console.WriteLine("  FIELD " + f.FieldType.Name + " " + f.Name);
        }

        if (args.Length < 1) return;
        var db = new Datamap();
        db.Load(new Options(args[0]));
        Console.WriteLine("PRESET_RIDES_COUNT " + db.PresetRides.Count);
        foreach (var preset in db.PresetRides)
        {
            var t = preset.GetType();
            string name = t.GetProperty("CollectionName")?.GetValue(preset)?.ToString() ?? "?";
            if (!name.Equals("XMOD_PRESET", StringComparison.OrdinalIgnoreCase)) continue;
            Console.WriteLine("PRESET " + name);
            foreach (var p in t.GetProperties(BindingFlags.Public | BindingFlags.Instance))
            {
                object value;
                try { value = p.GetValue(preset); } catch (Exception ex) { value = "<ERR:" + ex.GetType().Name + ">"; }
                if (value is System.Collections.IEnumerable en && !(value is string))
                {
                    var items = en.Cast<object>().ToList();
                    Console.WriteLine("  " + p.Name + " = [" + items.Count + " items]");
                    foreach (var item in items.Take(50))
                    {
                        if (item == null) { Console.WriteLine("    null"); continue; }
                        var it = item.GetType();
                        var scalars = it.GetProperties(BindingFlags.Public | BindingFlags.Instance)
                            .Where(pp => pp.PropertyType.IsPrimitive || pp.PropertyType.IsEnum || pp.PropertyType == typeof(string));
                        Console.WriteLine("    ITEM " + string.Join("|", scalars.Select(pp => {
                            try { return pp.Name + "=" + pp.GetValue(item); } catch { return pp.Name + "=<ERR>"; }
                        })));
                    }
                }
                else
                {
                    Console.WriteLine("  " + p.Name + " = " + value);
                }
            }
        }
    }
}
