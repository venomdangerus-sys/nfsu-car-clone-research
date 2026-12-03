using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Nikki.Core;
using Nikki.Support.Underground1;

// Reuses the exact chunk-reading logic already proven in BuildMustangGeometry.cs
// (same constants/offsets) to list every real mesh key actually stored in a
// GEOMETRY.BIN, then diff against a DBModelParts collection's expected LOD keys.
internal static class CheckGT500GeometryKeys
{
    private const uint Geometry = 0x80134000;
    private const uint Table = 0x80134001;
    private const uint Header = 0x00134002;
    private const uint Hashes = 0x00134003;
    private const uint Offsets = 0x00134004;
    private const uint Terminator = 0x80134008;
    private const uint Mesh = 0x80134010;

    private static uint Word(byte[] data, int offset) => BitConverter.ToUInt32(data, offset);

    private static IEnumerable<(uint Id, int Offset, int Size)> Chunks(byte[] data, int first, int end)
    {
        for (int offset = first; offset < end;)
        {
            if (end - offset < 8) throw new InvalidDataException("Truncated geometry chunk header.");
            int size = checked((int)Word(data, offset + 4));
            if (size > end - offset - 8) throw new InvalidDataException($"Invalid chunk length at {offset:X8}.");
            yield return (Word(data, offset), offset, size);
            offset += 8 + size;
        }
    }

    private static List<uint> ReadKeys(string path)
    {
        byte[] data = File.ReadAllBytes(path);
        if (data.Length < 8 || Word(data, 0) != Geometry || Word(data, 4) > data.Length - 8)
            throw new InvalidDataException($"Invalid geometry container: {path}");
        int containerEnd = checked((int)Word(data, 4) + 8);
        var children = Chunks(data, 8, containerEnd).ToArray();
        var table = children.Single(c => c.Id == Table);
        var contents = Chunks(data, table.Offset + 8, table.Offset + 8 + table.Size).ToArray();
        var header = contents.Single(c => c.Id == Header);
        var hashes = contents.Single(c => c.Id == Hashes);
        var offsets = contents.Single(c => c.Id == Offsets);
        int count = checked((int)Word(data, header.Offset + 20));
        Console.WriteLine($"HEADER count={count} hashesSize={hashes.Size} offsetsSize={offsets.Size} expectedHashesSize={8*count} expectedOffsetsSize={20*count}");
        var keys = new List<uint>();
        for (int i = 0; i < count; i++)
        {
            int h = hashes.Offset + 8 + 8 * i;
            uint key = Word(data, h);
            keys.Add(key);
        }
        return keys;
    }

    private static void Main(string[] args)
    {
        // args: GlobalB.lzc, GEOMETRY.BIN, collectionName
        var keys = ReadKeys(args[1]);
        Console.WriteLine($"GEOMETRY.BIN real stored mesh keys: {keys.Count}");
        var keySet = new HashSet<uint>(keys);

        var db = new Datamap();
        db.Load(new Options(args[0]));
        var coll = db.DBModelParts.FirstOrDefault(x => x.CollectionName.Equals(args[2], StringComparison.OrdinalIgnoreCase));
        if (coll == null) { Console.WriteLine("Collection not found: " + args[2]); return; }

        int total = 0, missing = 0;
        foreach (var part in coll.ModelCarParts)
        {
            var t = part.GetType();
            foreach (var lod in new[] { "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" })
            {
                object v = null;
                try { v = t.GetProperty(lod)?.GetValue(part); } catch { }
                if (v == null) continue;
                var s = v.ToString();
                if (!s.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ||
                    !uint.TryParse(s.Substring(2), System.Globalization.NumberStyles.HexNumber, null, out var hv) || hv == 0) continue;
                total++;
                if (!keySet.Contains(hv)) { missing++; Console.WriteLine($"MISSING|{part.PartName}|{lod}|0x{hv:X8}"); }
            }
        }
        Console.WriteLine($"RESULT {args[2]}: total LOD refs checked={total} missing in GEOMETRY.BIN={missing}");
    }
}
