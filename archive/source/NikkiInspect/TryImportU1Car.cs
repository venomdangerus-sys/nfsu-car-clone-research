using System;
using System.IO;
using System.Linq;
using System.Reflection;
using Nikki.Core;

internal static class TryImportU1Car
{
    private static void Main(string[] args)
    {
        var assembly = Assembly.LoadFrom(@"C:\Games\NFS Addon\Binary\Binary_v2.8.3\Nikki.dll");
        var serializeType = assembly.GetTypes().FirstOrDefault(t => t.Name == "SerializeType");
        if (serializeType != null)
        {
            Console.WriteLine("SerializeType enum values:");
            foreach (var name in Enum.GetNames(serializeType)) Console.WriteLine("  " + name);
        }
        else { Console.WriteLine("SerializeType not found"); return; }

        // args: GlobalB.lzc, GT500.u1car
        var db = new Nikki.Support.Underground1.Datamap();
        db.Load(new Options(args[0]));
        int before = db.CarTypeInfos.Count;
        Console.WriteLine("CarTypeInfos before import: " + before);

        byte[] fileBytes = File.ReadAllBytes(args[1]);
        Console.WriteLine("u1car file size=" + fileBytes.Length);
        Console.WriteLine("First 64 bytes hex: " + BitConverter.ToString(fileBytes.Take(64).ToArray()));

        foreach (var typeName in Enum.GetNames(serializeType))
        {
            try
            {
                using var ms = new MemoryStream(fileBytes);
                using var br = new BinaryReader(ms);
                var value = Enum.Parse(serializeType, typeName);
                var importMethod = db.CarTypeInfos.GetType().GetMethod("Import");
                importMethod.Invoke(db.CarTypeInfos, new object[] { value, br });
                Console.WriteLine($"Import with SerializeType.{typeName}: SUCCESS, count now {db.CarTypeInfos.Count}");
                var added = db.CarTypeInfos.Skip(before).ToList();
                foreach (var car in added)
                    Console.WriteLine("  Imported car: " + car.CollectionName + " 0x" + car.BinKey.ToString("X8"));
                break;
            }
            catch (Exception ex)
            {
                Console.WriteLine($"Import with SerializeType.{typeName}: FAILED - {ex.InnerException?.Message ?? ex.Message}");
            }
        }
    }
}
