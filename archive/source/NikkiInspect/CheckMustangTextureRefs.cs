using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class CheckMustangTextureRefs
{
    private const uint Geometry = 0x80134000;
    private const uint Table = 0x80134001;
    private const uint Header = 0x00134002;
    private const uint Hashes = 0x00134003;
    private const uint Offsets = 0x00134004;
    private const uint Terminator = 0x80134008;
    private const uint Mesh = 0x80134010;
    private const uint TextureReferences = 0x00134012;

    private static uint Word(byte[] data, int offset) => BitConverter.ToUInt32(data, offset);

    private static IEnumerable<(uint Id, int Offset, int Size)> Chunks(byte[] data, int first, int end)
    {
        for (int offset = first; offset < end;)
        {
            if (end - offset < 8) throw new InvalidDataException("Truncated chunk header.");
            int size = checked((int)Word(data, offset + 4));
            if (size > end - offset - 8) throw new InvalidDataException($"Invalid chunk length at {offset:X8}.");
            yield return (Word(data, offset), offset, size);
            offset += 8 + size;
        }
    }

    private static Dictionary<uint, byte[]> ReadMeshes(string path)
    {
        byte[] data = File.ReadAllBytes(path);
        int containerEnd = checked((int)Word(data, 4) + 8);
        var children = Chunks(data, 8, containerEnd).ToArray();
        var table = children.Single(c => c.Id == Table);
        var contents = Chunks(data, table.Offset + 8, table.Offset + 8 + table.Size).ToArray();
        var header = contents.Single(c => c.Id == Header);
        var hashes = contents.Single(c => c.Id == Hashes);
        var offsets = contents.Single(c => c.Id == Offsets);
        int count = checked((int)Word(data, header.Offset + 20));
        var result = new Dictionary<uint, byte[]>();
        for (int i = 0; i < count; i++)
        {
            int h = hashes.Offset + 8 + 8 * i;
            int o = offsets.Offset + 8 + 20 * i;
            uint key = Word(data, h);
            int meshOffset = checked((int)Word(data, o + 4));
            int meshLength = checked((int)Word(data, o + 8));
            var buf = new byte[meshLength];
            Buffer.BlockCopy(data, meshOffset, buf, 0, meshLength);
            result[key] = buf;
        }
        return result;
    }

    private static void Main(string[] args)
    {
        // args: GlobalB.lzc, live Mustang GEOMETRY.BIN, live Mustang TEXTURES.BIN, Sentra TEXTURES.BIN
        var db = new Datamap();
        db.Load(new Options(args[0]));
        var parts = db.DBModelParts.Single(p => p.CollectionName == "MUSTANG").ModelCarParts;
        string[] wantedGroups = { "WHEEL", "HEADLIGHT", "FRONT_BUMPER" };
        uint LodKey(object part, string field)
        {
            string text = part.GetType().GetProperty(field).GetValue(part)?.ToString() ?? "";
            return text.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? Convert.ToUInt32(text.Substring(2), 16) : 0;
        }
        var wantedKeys = new HashSet<uint>(parts.Where(part => wantedGroups.Contains(
                part.GetType().GetProperty("CarPartGroupID").GetValue(part).ToString()))
            .SelectMany(part => new[] { "GeometryLodA", "GeometryLodB", "GeometryLodC", "GeometryLodD" }
                .Select(field => LodKey(part, field))).Where(key => key != 0));

        var meshes = ReadMeshes(args[1]);
        var textureKeys = new HashSet<uint>();
        foreach (var key in wantedKeys)
        {
            if (!meshes.TryGetValue(key, out var data)) { Console.WriteLine($"MESH_MISSING {key:X8}"); continue; }
            foreach (var chunk in Chunks(data, 8, data.Length))
            {
                if (chunk.Id != TextureReferences) continue;
                for (int offset = chunk.Offset + 8; offset < chunk.Offset + 8 + chunk.Size; offset += 8)
                    textureKeys.Add(Word(data, offset));
            }
        }
        Console.WriteLine($"Distinct texture keys referenced by WHEEL/HEADLIGHT/FRONT_BUMPER meshes: {textureKeys.Count}");

        var mustangTpk = new Datamap(); mustangTpk.Load(new Options(args[2]));
        var sentraTpk = new Datamap(); sentraTpk.Load(new Options(args[3]));
        var mustangHave = new HashSet<uint>(mustangTpk.TPKBlocks.SelectMany(b => b.Textures).Select(t => t.BinKey));
        var sentraHave = new Dictionary<uint, string>();
        foreach (var b in sentraTpk.TPKBlocks) foreach (var t in b.Textures) sentraHave[t.BinKey] = t.CollectionName;

        foreach (var key in textureKeys.OrderBy(k => k))
        {
            bool inMustang = mustangHave.Contains(key);
            bool inSentra = sentraHave.TryGetValue(key, out var sentraName);
            Console.WriteLine($"TEXREF {key:X8} inMustangTPK={inMustang} inSentraTPK={inSentra} sentraName={sentraName}");
        }
    }
}
