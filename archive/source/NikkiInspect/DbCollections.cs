using System;
using System.Linq;
using System.Reflection;
using System.Collections;
using Nikki.Core;

internal static class DbCollections
{
    private static int Main(string[] args)
    {
        if (args.Length < 1) return 2;
        var db = new Nikki.Support.Underground1.Datamap();
        db.Load(new Options(args[0]));
        var type = db.GetType();
        foreach (var p in type.GetProperties(BindingFlags.Public | BindingFlags.Instance).OrderBy(x => x.Name))
        {
            object value;
            try { value = p.GetValue(db); } catch (Exception ex) { Console.WriteLine("PROP_ERR|" + p.Name + "|" + ex.Message); continue; }
            if (value is ICollection col)
                Console.WriteLine("COLLECTION|" + p.Name + "|count=" + col.Count);
            else if (value is IEnumerable en && !(value is string))
            {
                int c = 0;
                foreach (var _ in en) c++;
                Console.WriteLine("ENUMERABLE|" + p.Name + "|count=" + c);
            }
            else
                Console.WriteLine("SCALAR|" + p.Name + "|" + (value?.ToString() ?? "<null>"));
        }
        return 0;
    }
}
