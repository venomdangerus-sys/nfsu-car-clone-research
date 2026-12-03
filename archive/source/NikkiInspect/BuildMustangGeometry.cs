using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class BuildMustangGeometry
{
    private const uint Geometry = 0x80134000;
    private const uint Table = 0x80134001;
    private const uint Header = 0x00134002;
    private const uint Hashes = 0x00134003;
    private const uint Offsets = 0x00134004;
    private const uint Terminator = 0x80134008;
    private const uint Mesh = 0x80134010;

    private sealed class Entry
    {
        public uint Key;
        public uint HashFlags;
        public int Length;
        public byte[] Tail;
        public byte[] Data;
    }

    private sealed class Archive
    {
        public byte[] HeaderData;
        public readonly SortedDictionary<uint, Entry> Entries = new SortedDictionary<uint, Entry>();
    }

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

    private static byte[] Slice(byte[] data, int start, int length)
    {
        var result = new byte[length];
        Buffer.BlockCopy(data, start, result, 0, length);
        return result;
    }

    private static Archive ReadGeometry(string path)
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
        var meshes = children.Where(c => c.Id == Mesh).ToDictionary(c => c.Offset, c => c.Size + 8);
        if (contents.Length != 4 || contents.Single(c => c.Id == Terminator).Size != 0 ||
            meshes.Count != count || offsets.Size != 20 * count || hashes.Size != 8 * count)
            throw new InvalidDataException($"Inconsistent mesh table in {path}.");
        var archive = new Archive { HeaderData = Slice(data, header.Offset + 8, header.Size) };
        uint previousKey = 0;
        var seenOffsets = new HashSet<int>();
        for (int i = 0; i < count; i++)
        {
            int h = hashes.Offset + 8 + 8 * i;
            int o = offsets.Offset + 8 + 20 * i;
            uint key = Word(data, h);
            int meshOffset = checked((int)Word(data, o + 4));
            int meshLength = checked((int)Word(data, o + 8));
            if ((i > 0 && key <= previousKey) || key != Word(data, o) || (meshOffset & 127) != 0 ||
                !meshes.TryGetValue(meshOffset, out int actual) || actual != meshLength || !seenOffsets.Add(meshOffset))
                throw new InvalidDataException($"Invalid mesh index entry {key:X8} in {path}.");
            archive.Entries.Add(key, new Entry {
                Key = key, HashFlags = Word(data, h + 4), Length = meshLength,
                Tail = Slice(data, o + 12, 8), Data = Slice(data, meshOffset, meshLength)
            });
            previousKey = key;
        }
        return archive;
    }

    private static void WriteGeometry(string path, Archive original, IReadOnlyList<Entry> entries)
    {
        using var buffer = new MemoryStream();
        using var writer = new BinaryWriter(buffer);
        writer.Write(Geometry);
        writer.Write(0);
        writer.Write(0L);
        writer.Write(Table);
        writer.Write(8 + original.HeaderData.Length + 8 + 8 * entries.Count + 8 + 20 * entries.Count + 8);
        byte[] header = (byte[])original.HeaderData.Clone();
        Buffer.BlockCopy(BitConverter.GetBytes(entries.Count), 0, header, 12, 4);
        writer.Write(Header);
        writer.Write(header.Length);
        writer.Write(header);
        writer.Write(Hashes);
        writer.Write(8 * entries.Count);
        foreach (var entry in entries)
        {
            writer.Write(entry.Key);
            writer.Write(entry.HashFlags);
        }
        writer.Write(Offsets);
        writer.Write(20 * entries.Count);
        long indexStart = buffer.Position;
        writer.Write(new byte[20 * entries.Count]);
        writer.Write(Terminator);
        writer.Write(0);
        var positions = new List<int>();
        foreach (var entry in entries)
        {
            int gap = (int)((128 - buffer.Position % 128) % 128);
            if (gap < 8) gap += 128;
            writer.Write(0);
            writer.Write(gap - 8);
            writer.Write(new byte[gap - 8]);
            positions.Add(checked((int)buffer.Position));
            writer.Write(entry.Data);
        }
        long size = buffer.Position;
        buffer.Position = indexStart;
        for (int i = 0; i < entries.Count; i++)
        {
            writer.Write(entries[i].Key);
            writer.Write(positions[i]);
            writer.Write(entries[i].Length);
            writer.Write(entries[i].Tail);
        }
        buffer.Position = 4;
        writer.Write(checked((int)(size - 8)));
        File.WriteAllBytes(path, buffer.ToArray());
    }

    private static int RebindBodySkin(IEnumerable<Entry> entries)
    {
        const uint TextureReferences = 0x00134012;
        const uint SentraSkin = 0x11D467B1;
        const uint MustangSkin = 0x425AD463;
        const uint StockBody = 0x4954F040;
        byte[] replacement = BitConverter.GetBytes(MustangSkin);
        int count = 0;
        bool stockBodyChanged = false;
        foreach (var entry in entries)
        {
            foreach (var chunk in Chunks(entry.Data, 8, entry.Length))
            {
                if (chunk.Id != TextureReferences) continue;
                if (chunk.Size % 8 != 0)
                    throw new InvalidDataException($"Invalid texture reference table for mesh {entry.Key:X8}.");
                for (int offset = chunk.Offset + 8; offset < chunk.Offset + 8 + chunk.Size; offset += 8)
                {
                    if (Word(entry.Data, offset) != SentraSkin) continue;
                    Buffer.BlockCopy(replacement, 0, entry.Data, offset, 4);
                    count++;
                    stockBodyChanged |= entry.Key == StockBody;
                }
            }
        }
        if (!stockBodyChanged)
            throw new InvalidDataException("The expected stock Mustang body skin reference was not found.");
        return count;
    }

    private static uint LodKey(object part, string field)
    {
        string text = part.GetType().GetProperty(field).GetValue(part)?.ToString() ?? "";
        return text.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? Convert.ToUInt32(text.Substring(2), 16) : 0;
    }

    private static void Main(string[] args)
    {
        if (args.Length != 4 || args.Take(3).Any(path =>
                string.Equals(Path.GetFullPath(path), Path.GetFullPath(args[3]), StringComparison.OrdinalIgnoreCase)))
            throw new ArgumentException("Expected GlobalB.lzc, original Mustang geometry, Sentra geometry and distinct output.");
        var db = new Datamap();
        db.Load(new Options(args[0]));
        var parts = db.DBModelParts.Single(p => p.CollectionName == "MUSTANG").ModelCarParts;
        var referenced = parts.SelectMany(part => new[] { "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" }
            .Select(field => LodKey(part, field))).Where(key => key != 0).ToArray();
        var original = ReadGeometry(args[1]);
        var donor = ReadGeometry(args[2]);
        // This replacement's BODY/BASE contain the roof, bumpers, glass and
        // lights together. Adding every unresolved SENTRA solid draws a second
        // car over it. Keep the author's body solids. The donor is used above
        // for the two explicitly requested stock-engine meshes.
        var stockEngine = parts.Where(part =>
            part.GetType().GetProperty("CarPartGroupID").GetValue(part).ToString() == "ENGINE" &&
            part.GetType().GetProperty("UpgradeGroupID").GetValue(part).ToString() == "0").Single();
        var engineKeys = new HashSet<uint>(new[] { "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" }
            .Select(field => LodKey(stockEngine, field)).Where(key => key != 0));
        if (!engineKeys.SetEquals(new uint[] { 0x6FF1FF08, 0x6FF1FF09 }) || !engineKeys.All(donor.Entries.ContainsKey))
            throw new InvalidDataException("Unexpected Sentra stock engine references.");
        var selected = original.Entries.Values.Concat(donor.Entries.Values.Where(e => engineKeys.Contains(e.Key)))
            .OrderBy(e => e.Key).ToArray();
        int skinReferences = RebindBodySkin(selected);
        WriteGeometry(args[3], original, selected);
        var rebuilt = ReadGeometry(args[3]);
        if (rebuilt.Entries.Count != selected.Length ||
            selected.Any(e => !rebuilt.Entries[e.Key].Data.SequenceEqual(e.Data)))
            throw new InvalidDataException("Geometry verification failed.");
        Console.WriteLine($"Rebound {skinReferences} mesh textures from SENTRA_SKIN1 to MUSTANG_SKIN1.");
        Console.WriteLine($"Valid packaged meshes: {original.Entries.Count} original + {selected.Length - original.Entries.Count} stock-engine solids; no donor body panels.");
        Console.WriteLine($"Ignored donor-only LOD references: {referenced.Count(k => donor.Entries.ContainsKey(k) && !original.Entries.ContainsKey(k))}.");
        Console.WriteLine($"GlobalB MUSTANG: {parts.Count} parts, {referenced.Count(rebuilt.Entries.ContainsKey)}/{referenced.Length} local nonzero LOD references.");
    }
}
