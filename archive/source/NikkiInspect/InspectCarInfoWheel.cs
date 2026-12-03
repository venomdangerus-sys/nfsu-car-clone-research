using System;
using System.Linq;
using System.Reflection;

internal static class InspectCarInfoWheel
{
    private static void Main(string[] args)
    {
        var assembly = Assembly.LoadFrom(@"C:\Games\NFS Addon\Binary\Binary_v2.8.3\Nikki.dll");
        foreach (var type in assembly.GetTypes().Where(t =>
            t.Name == "CarInfoWheel" || t.Name == "Camera" || t.Name == "CarTypeInfo"))
        {
            Console.WriteLine("TYPE " + type.FullName);
            foreach (var p in type.GetProperties(BindingFlags.Public | BindingFlags.Instance))
                Console.WriteLine("  PROP " + p.PropertyType.Name + " " + p.Name);
        }
    }
}
