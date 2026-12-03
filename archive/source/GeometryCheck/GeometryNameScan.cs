using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Collections.Generic;

internal static class GeometryNameScan
{
    private const uint GeometryHeader = 0x80134000;
    private const uint MeshChunk = 0x80134010;
    private const uint MeshMetaChunk = 0x00134011;

    private static uint Hash(string value)
    {
        uint hash = 0xFFFFFFFF;
        foreach (byte b in Encoding.ASCII.GetBytes(value)) hash = unchecked(hash * 33 + b);
        return hash;
    }

    private static bool IsModelName(byte[] bytes, int offset, out string name)
    {
        name = "";
        int end = offset;
        while (end < offset + 28 && end < bytes.Length && bytes[end] != 0) end++;
        if (end == offset || end > bytes.Length) return false;
        for (int i = offset; i < end; i++)
        {
            byte b = bytes[i];
            if (!((b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_')) return false;
        }
        name = Encoding.ASCII.GetString(bytes, offset, end - offset);
        return true;
    }

    private static int Main(string[] args)
    {
        if (args.Length == 0) return 2;
        string path = args[0];
        {
            byte[] bytes = File.ReadAllBytes(path);
            uint magic = bytes.Length >= 4 ? BitConverter.ToUInt32(bytes, 0) : 0;
            uint declared = bytes.Length >= 8 ? BitConverter.ToUInt32(bytes, 4) : 0;
            Console.WriteLine($"FILE|{path}|bytes={bytes.Length}|header=0x{magic:X8}|declared={declared}");
            if (magic != GeometryHeader) Console.WriteLine("WARNING|unexpected GEOMETRY header");

            var names = new Dictionary<uint, List<string>>();
            int meshCount = 0, metaCount = 0, invalidMetaCount = 0;
            for (int i = 16; i + 8 <= bytes.Length; i++)
            {
                uint id = BitConverter.ToUInt32(bytes, i);
                if (id == MeshChunk) meshCount++;
                if (id != MeshMetaChunk) continue;
                metaCount++;
                uint size = BitConverter.ToUInt32(bytes, i + 4);
                if (size < 28 || size > bytes.Length - (i + 8)) { invalidMetaCount++; continue; }
                int nameOffset = i + 8 + (int)size - 28;
                if (!IsModelName(bytes, nameOffset, out string name)) { invalidMetaCount++; continue; }
                uint hash = Hash(name);
                if (!names.TryGetValue(hash, out var list)) names[hash] = list = new List<string>();
                list.Add(name);
                Console.WriteLine($"MESHNAME|0x{hash:X8}|{name}|chunk=0x{i:X}|size={size}");
            }
            Console.WriteLine($"SUMMARY|meshIds={meshCount}|metaIds={metaCount}|validNames={names.Sum(x => x.Value.Count)}|invalidMeta={invalidMetaCount}");
            foreach (string arg in args.Skip(1))
            {
                if (!uint.TryParse(arg.Replace("0x", ""), System.Globalization.NumberStyles.HexNumber, null, out uint expected)) continue;
                Console.WriteLine(names.TryGetValue(expected, out var matches)
                    ? $"EXPECTED|0x{expected:X8}|FOUND|{string.Join(",", matches)}"
                    : $"EXPECTED|0x{expected:X8}|NOT_FOUND");
            }
        }
        return 0;
    }
}
