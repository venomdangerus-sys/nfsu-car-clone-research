using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Nikki.Core;
using Nikki.Support.Underground1;

// Extends BuildMustangGeometry.cs's already-proven splice (which pulled in
// only the two stock-engine solids from the SENTRA donor geometry) to also
// pull in the WHEEL, HEADLIGHT and FRONT_BUMPER solids that the MUSTANG
// DBModelPart table references but that were never copied into Mustang's
// own GEOMETRY.BIN. Those three categories are what the user's screenshots
// and in-game test showed missing (headlight/grille area a black void, no
// default wheel/bumper), confirmed to be SENTRA_KIT00_* clones via the
// Nikki/Binary mainkeys dictionary. Per the user: clone them into Mustang's
// own file so Mustang is a standalone, independent car -- never touch or
// replace Sentra's own files.
internal static class CloneMustangDonorParts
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
        bool stockBodyOk = false;
        foreach (var entry in entries)
        {
            foreach (var chunk in Chunks(entry.Data, 8, entry.Length))
            {
                if (chunk.Id != TextureReferences) continue;
                if (chunk.Size % 8 != 0)
                    throw new InvalidDataException($"Invalid texture reference table for mesh {entry.Key:X8}.");
                for (int offset = chunk.Offset + 8; offset < chunk.Offset + 8 + chunk.Size; offset += 8)
                {
                    uint reference = Word(entry.Data, offset);
                    // A prior run (e.g. the original engine-only merge) may
                    // already have rebound this exact entry's SentraSkin
                    // reference to MustangSkin; that is success too, not a
                    // fresh rebind, so it must not be reported as a failure.
                    if (entry.Key == StockBody && reference == MustangSkin) stockBodyOk = true;
                    if (reference != SentraSkin) continue;
                    Buffer.BlockCopy(replacement, 0, entry.Data, offset, 4);
                    count++;
                    if (entry.Key == StockBody) stockBodyOk = true;
                }
            }
        }
        if (!stockBodyOk)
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
            throw new ArgumentException("Expected GlobalB.lzc, current live Mustang geometry, Sentra geometry and distinct output.");
        var db = new Datamap();
        db.Load(new Options(args[0]));
        var parts = db.DBModelParts.Single(p => p.CollectionName == "MUSTANG").ModelCarParts;
        var original = ReadGeometry(args[1]);
        var donor = ReadGeometry(args[2]);

        string[] wantedGroups = { "WHEEL", "HEADLIGHT", "FRONT_BUMPER" };
        var wanted = parts.Where(part => wantedGroups.Contains(
            part.GetType().GetProperty("CarPartGroupID").GetValue(part).ToString()));
        var wantedKeys = new HashSet<uint>(wanted.SelectMany(part => new[] { "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" }
            .Select(field => LodKey(part, field))).Where(key => key != 0));

        var missing = wantedKeys.Where(k => !original.Entries.ContainsKey(k) && !donor.Entries.ContainsKey(k)).ToArray();
        if (missing.Length > 0)
            throw new InvalidDataException("Not present in either geometry file: " + string.Join(",", missing.Select(k => k.ToString("X8"))));
        var toAdd = wantedKeys.Where(k => !original.Entries.ContainsKey(k) && donor.Entries.ContainsKey(k)).ToArray();

        var selected = original.Entries.Values.Concat(toAdd.Select(k => donor.Entries[k]))
            .OrderBy(e => e.Key).ToArray();
        int skinReferences = RebindBodySkin(selected);
        WriteGeometry(args[3], original, selected);
        var rebuilt = ReadGeometry(args[3]);
        if (rebuilt.Entries.Count != selected.Length ||
            selected.Any(e => !rebuilt.Entries[e.Key].Data.SequenceEqual(e.Data)))
            throw new InvalidDataException("Geometry verification failed.");

        Console.WriteLine($"WantedGroups: {string.Join(",", wantedGroups)}");
        Console.WriteLine($"WantedKeys: {wantedKeys.Count}, already present: {wantedKeys.Count(original.Entries.ContainsKey)}, added from donor: {toAdd.Length}");
        foreach (var k in toAdd.OrderBy(k => k)) Console.WriteLine($"ADDED {k:X8} ({donor.Entries[k].Length} bytes)");
        Console.WriteLine($"Rebound {skinReferences} mesh textures from SENTRA_SKIN1 to MUSTANG_SKIN1.");
        Console.WriteLine($"Total packaged meshes: {original.Entries.Count} original + {selected.Length - original.Entries.Count} added.");
        Console.WriteLine($"VERIFIED round-trip OK, entries={rebuilt.Entries.Count}");
    }
}
