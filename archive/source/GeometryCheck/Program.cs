using System;
using System.IO;
using System.Text.RegularExpressions;
using Nikki.Utils;

internal static class Program
{
    private static int Main(string[] args)
    {
        if (args.Length < 1) return 2;
        if (args.Length > 1)
        {
            for (var i = 1; i < args.Length; i++) Console.WriteLine("HASH|" + args[i] + "|0x" + args[i].BinHash().ToString("X8"));
            return 0;
        }
        var bytes = File.ReadAllBytes(args[0]);
        var text = System.Text.Encoding.ASCII.GetString(bytes);
        var names = Regex.Matches(text, @"[A-Z0-9_]{5,}");
        foreach (Match m in names)
        {
            var name = m.Value;
            if (!name.StartsWith("COOPERS_", StringComparison.Ordinal)) continue;
            Console.WriteLine($"{name}|0x{name.BinHash():X8}");
        }
        return 0;
    }
}
