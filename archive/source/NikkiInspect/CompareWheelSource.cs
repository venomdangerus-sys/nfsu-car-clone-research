using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;

internal static class CompareWheelSource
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

    private static string Sha(byte[] data)
    {
        using var sha = SHA256.Create();
        byte[] hash = sha.ComputeHash(data);
        var sb = new System.Text.StringBuilder();
        foreach (byte b in hash) sb.Append(b.ToString("X2"));
        return sb.ToString();
    }

    private static void Main(string[] args)
    {
        // args: modExtractGeometry.BIN, liveSentraGeometry.BIN, liveMustangGeometry.BIN
        const uint wheelKey = 0xB42CABE7;
        var mod = ReadMeshes(args[0]);
        var sentra = ReadMeshes(args[1]);
        var mustang = ReadMeshes(args[2]);
        void Report(string label, Dictionary<uint, byte[]> d)
        {
            if (d.TryGetValue(wheelKey, out var bytes)) Console.WriteLine($"{label}: WHEEL present, {bytes.Length} bytes, sha256={Sha(bytes)}");
            else Console.WriteLine($"{label}: WHEEL key not present");
        }
        Report("MOD archive", mod);
        Report("Live SENTRA", sentra);
        Report("Live MUSTANG (current)", mustang);
    }
}
