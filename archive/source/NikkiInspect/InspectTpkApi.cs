using System;
using System.Linq;
using System.Reflection;

internal static class InspectTpkApi
{
    private static void Main(string[] args)
    {
        var assembly = Assembly.LoadFrom(@"C:\Games\NFS Addon\Binary\Binary_v2.8.3\Nikki.dll");
        foreach (var typeName in new[] {
            "Nikki.Support.Underground1.Class.TPKBlock",
            "Nikki.Support.Underground1.Class.Texture",
            "Nikki.Support.Shared.Class.TPKBlock",
            "Nikki.Support.Shared.Class.Texture" })
        {
            var type = assembly.GetTypes().FirstOrDefault(t => t.FullName == typeName);
            if (type == null) { Console.WriteLine("TYPE NOT FOUND: " + typeName); continue; }
            Console.WriteLine("TYPE " + type.FullName + " BASE=" + type.BaseType?.FullName);
            foreach (var c in type.GetConstructors(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance))
                Console.WriteLine("  CTOR(" + string.Join(",", c.GetParameters().Select(x => x.ParameterType.Name + " " + x.Name)) + ")");
            foreach (var m in type.GetMethods(BindingFlags.Public | BindingFlags.Static | BindingFlags.DeclaredOnly))
                Console.WriteLine("  STATIC-METHOD " + m.ReturnType.Name + " " + m.Name + "(" + string.Join(",", m.GetParameters().Select(x => x.ParameterType.Name + " " + x.Name)) + ")");
            foreach (var m in type.GetMethods(BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly))
                Console.WriteLine("  METHOD " + m.ReturnType.Name + " " + m.Name + "(" + string.Join(",", m.GetParameters().Select(x => x.ParameterType.Name + " " + x.Name)) + ")");
            foreach (var p in type.GetProperties(BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly))
                Console.WriteLine("  PROP " + p.PropertyType.Name + " " + p.Name);
        }

        // How are TPKBlocks normally loaded? Check Datamap.TPKBlocks manager type and any
        // "LoadTpk"/standalone file methods on it or on a dedicated loader class.
        var nsTypes = assembly.GetTypes().Where(t => t.Namespace != null && t.Namespace.Contains("Underground1")).ToArray();
        foreach (var t in nsTypes.Where(t => t.Name.IndexOf("TPK", StringComparison.OrdinalIgnoreCase) >= 0 ||
                                              t.Name.IndexOf("Texture", StringComparison.OrdinalIgnoreCase) >= 0))
        {
            Console.WriteLine("CANDIDATE TYPE: " + t.FullName);
        }
    }
}
