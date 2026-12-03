using System;
using System.Linq;
using System.Reflection;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class InspectStrBlocks
{
    private static void Main(string[] args)
    {
        var db = new Datamap();
        db.Load(new Options(args[0]));
        Console.WriteLine("STRBlocks: " + db.STRBlocks.Count);
        foreach (var block in db.STRBlocks)
        {
            var t = block.GetType();
            string name = (string)t.GetProperty("CollectionName")?.GetValue(block);
            if (name == null || name.IndexOf("SENTRA", StringComparison.OrdinalIgnoreCase) < 0 &&
                name.IndexOf(args.Length > 1 ? args[1] : "NOPE", StringComparison.OrdinalIgnoreCase) < 0) continue;
            Console.WriteLine("BLOCK " + name);
            var strings = t.GetProperty("TextCollection")?.GetValue(block) ?? t.GetProperty("Strings")?.GetValue(block);
            if (strings == null)
            {
                foreach (var p in t.GetProperties(BindingFlags.Public | BindingFlags.Instance))
                    Console.WriteLine("  PROP " + p.PropertyType.Name + " " + p.Name);
                continue;
            }
            foreach (var item in (System.Collections.IEnumerable)strings)
            {
                var it = item.GetType();
                object Get(string n) { try { return it.GetProperty(n)?.GetValue(item); } catch { return null; } }
                Console.WriteLine("  STR key=" + Get("Key") + " label=" + Get("Label") + " value=" + Get("Value") + " text=" + Get("Text"));
            }
        }
    }
}
