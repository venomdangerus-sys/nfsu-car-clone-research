using System;
using System.Linq;
using System.Reflection;
using Nikki.Core;
using Nikki.Support.Underground1;
class P {
 static void Dump(string label, object manager){Console.WriteLine(label+" count="+manager.GetType().GetProperty("Count").GetValue(manager));int i=0;foreach(var o in (System.Collections.IEnumerable)manager){if(i++<30){Console.WriteLine("  "+o);if(i==1){Console.WriteLine("  TYPE "+o.GetType().FullName);foreach(var p in o.GetType().GetProperties(BindingFlags.Public|BindingFlags.Instance))Console.WriteLine("   "+p.Name+"="+p.GetValue(o));}}}}
 static void Main(string[] args){var db=new Datamap();db.Load(new Options(args[0]));Dump("CarTypeInfos",db.CarTypeInfos);Dump("PresetRides",db.PresetRides);Dump("FNGroups",db.FNGroups);}
}
