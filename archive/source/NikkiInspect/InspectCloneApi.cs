using System;
using System.Linq;
using System.Reflection;

internal static class InspectCloneApi
{
    private static void Main(string[] args)
    {
        var assembly = Assembly.LoadFrom(@"C:\Games\NFS Addon\Binary\Binary_v2.8.3\Nikki.dll");
        foreach (var typeName in new[] {
            "Nikki.Support.Underground1.CarTypeInfoManager",
            "Nikki.Support.Underground1.DBModelPartManager",
            "Nikki.Support.Underground1.Class.CarTypeInfoManager",
            "Nikki.Support.Underground1.Class.DBModelPartManager" })
        {
            var type = assembly.GetTypes().FirstOrDefault(t => t.FullName == typeName);
            if (type == null) { Console.WriteLine("TYPE NOT FOUND: " + typeName); continue; }
            Console.WriteLine("TYPE " + type.FullName + " BASE=" + type.BaseType?.FullName);
            for (var bt = type; bt != null && bt != typeof(object); bt = bt.BaseType)
                foreach (var m in bt.GetMethods(BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly))
                    Console.WriteLine("  [" + bt.Name + "] " + m.ReturnType.Name + " " + m.Name + "(" + string.Join(",", m.GetParameters().Select(x => x.ParameterType.Name + " " + x.Name)) + ")");
        }
        // find the actual manager type names via the Datamap properties' return types
        var dm = assembly.GetTypes().First(t => t.FullName == "Nikki.Support.Underground1.Datamap");
        var ctiProp = dm.GetProperty("CarTypeInfos");
        var dbmProp = dm.GetProperty("DBModelParts");
        Console.WriteLine("REAL CarTypeInfos manager type: " + ctiProp.PropertyType.FullName);
        Console.WriteLine("REAL DBModelParts manager type: " + dbmProp.PropertyType.FullName);
        foreach (var realType in new[] { ctiProp.PropertyType, dbmProp.PropertyType })
        {
            Console.WriteLine("---- " + realType.FullName + " ----");
            for (var bt = realType; bt != null && bt != typeof(object); bt = bt.BaseType)
                foreach (var m in bt.GetMethods(BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly))
                    Console.WriteLine("  [" + bt.Name + "] " + m.ReturnType.Name + " " + m.Name + "(" + string.Join(",", m.GetParameters().Select(x => x.ParameterType.Name + " " + x.Name)) + ")");
        }
    }
}
