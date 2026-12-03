using System;
using System.IO;
using System.IO.Compression;
using Nikki.Support.Underground1.Class;

internal static class Program
{
    private static int Main(string[] args)
    {
        if (args.Length < 2)
        {
            Console.Error.WriteLine("Usage: COOPERS_TextureExport <TEXTURES.BIN> <output-dir>");
            return 2;
        }

        Directory.CreateDirectory(args[1]);
        var pngDir = Path.Combine(args[1], "png");
        Directory.CreateDirectory(pngDir);
        var tpk = new TPKBlock();
        using (var fs = File.OpenRead(args[0]))
        using (var br = new BinaryReader(fs))
            tpk.Disassemble(br);

        var images = new System.Collections.Generic.List<(string name, int width, int height, byte[] rgba)>();
        using (var index = new StreamWriter(Path.Combine(args[1], "texture-index.txt")))
        {
            index.WriteLine("Texture pack: " + tpk.CollectionName);
            index.WriteLine("Textures: " + tpk.Textures.Count);
            foreach (var tex in tpk.Textures)
            {
                var dds = tex.GetDDSArray(true);
                var safe = String.Join("_", tex.CollectionName.Split(Path.GetInvalidFileNameChars()));
                File.WriteAllBytes(Path.Combine(args[1], safe + ".dds"), dds);
                var decode = "png=SKIPPED";
                try
                {
                    var rgba = DecodeDds(dds, out var width, out var height);
                    WritePng(Path.Combine(pngDir, safe + ".png"), width, height, rgba);
                    images.Add((tex.CollectionName, width, height, rgba));
                    decode = "png=OK";
                }
                catch (Exception ex)
                {
                    decode = "png=UNSUPPORTED:" + ex.GetType().Name;
                }
                var row = String.Format("{0}|{1:X8}|{2}x{3}|{4}|mips={5}|dds={6}|{7}",
                    tex.CollectionName, tex.BinKey, tex.Width, tex.Height, tex.Compression, tex.Mipmaps, dds.Length, decode);
                Console.WriteLine(row);
                index.WriteLine(row);
            }
        }
        WriteContactSheet(Path.Combine(args[1], "COOPERS_textures_contact_sheet.png"), images);
        return 0;
    }

    private static byte[] DecodeDds(byte[] dds, out int width, out int height)
    {
        if (dds.Length < 128 || dds[0] != 'D' || dds[1] != 'D' || dds[2] != 'S' || dds[3] != ' ')
            throw new InvalidDataException("Nikki returned an invalid DDS header.");
        height = BitConverter.ToInt32(dds, 12);
        width = BitConverter.ToInt32(dds, 16);
        var fourcc = System.Text.Encoding.ASCII.GetString(dds, 84, 4);
        var blockBytes = fourcc == "DXT1" ? 8 : (fourcc == "DXT3" ? 16 : 0);
        if (blockBytes == 0) throw new NotSupportedException("Unsupported DDS format " + fourcc);
        var rgba = new byte[width * height * 4];
        var blocksX = (width + 3) / 4;
        var blocksY = (height + 3) / 4;
        var pos = 128;
        for (var by = 0; by < blocksY; by++)
        for (var bx = 0; bx < blocksX; bx++)
        {
            ulong alphaBits = 0;
            var colorPos = pos;
            if (fourcc == "DXT3")
            {
                alphaBits = BitConverter.ToUInt64(dds, pos);
                colorPos += 8;
            }
            var c0 = BitConverter.ToUInt16(dds, colorPos);
            var c1 = BitConverter.ToUInt16(dds, colorPos + 2);
            var indices = BitConverter.ToUInt32(dds, colorPos + 4);
            var colors = new byte[16];
            Color565(c0, colors, 0); Color565(c1, colors, 4);
            var fourColor = fourcc == "DXT3" || c0 > c1;
            for (var k = 0; k < 3; k++)
            {
                if (fourColor)
                {
                    colors[8 + k] = (byte)((2 * colors[k] + colors[4 + k]) / 3);
                    colors[12 + k] = (byte)((colors[k] + 2 * colors[4 + k]) / 3);
                }
                else colors[8 + k] = (byte)((colors[k] + colors[4 + k]) / 2);
            }
            colors[11] = 255; colors[15] = fourColor ? (byte)255 : (byte)0;
            for (var py = 0; py < 4; py++)
            for (var px = 0; px < 4; px++)
            {
                var x = bx * 4 + px; var y = by * 4 + py;
                var pixel = py * 4 + px;
                if (x >= width || y >= height) continue;
                var ci = (int)((indices >> (pixel * 2)) & 3) * 4;
                var dst = (y * width + x) * 4;
                rgba[dst] = colors[ci]; rgba[dst + 1] = colors[ci + 1]; rgba[dst + 2] = colors[ci + 2];
                rgba[dst + 3] = fourcc == "DXT3" ? (byte)(((alphaBits >> (pixel * 4)) & 15) * 17) : colors[ci + 3];
            }
            pos += blockBytes;
        }
        return rgba;
    }

    private static void Color565(ushort c, byte[] colors, int p)
    {
        var r = (c >> 11) & 31; var g = (c >> 5) & 63; var b = c & 31;
        colors[p] = (byte)((r * 255 + 15) / 31);
        colors[p + 1] = (byte)((g * 255 + 31) / 63);
        colors[p + 2] = (byte)((b * 255 + 15) / 31);
        colors[p + 3] = 255;
    }

    private static void WriteContactSheet(string path, System.Collections.Generic.List<(string name, int width, int height, byte[] rgba)> images)
    {
        const int cellW = 320, cellH = 220, cols = 3;
        var rows = (images.Count + cols - 1) / cols;
        var w = cols * cellW; var h = rows * cellH;
        var canvas = new byte[w * h * 4];
        for (var i = 0; i < canvas.Length; i += 4) { canvas[i] = 38; canvas[i + 1] = 43; canvas[i + 2] = 49; canvas[i + 3] = 255; }
        for (var n = 0; n < images.Count; n++)
        {
            var im = images[n]; var col = n % cols; var row = n / cols;
            var maxW = cellW - 16; var maxH = cellH - 44;
            var scale = Math.Min((double)maxW / im.width, (double)maxH / im.height);
            var dw = Math.Max(1, (int)(im.width * scale)); var dh = Math.Max(1, (int)(im.height * scale));
            var ox = col * cellW + (cellW - dw) / 2; var oy = row * cellH + 8 + (maxH - dh) / 2;
            for (var y = 0; y < dh; y++) for (var x = 0; x < dw; x++)
            {
                var sx = x * im.width / dw; var sy = y * im.height / dh;
                var si = (sy * im.width + sx) * 4; var di = ((oy + y) * w + ox + x) * 4;
                var a = im.rgba[si + 3] / 255.0;
                canvas[di] = (byte)(im.rgba[si] * a + 38 * (1 - a));
                canvas[di + 1] = (byte)(im.rgba[si + 1] * a + 43 * (1 - a));
                canvas[di + 2] = (byte)(im.rgba[si + 2] * a + 49 * (1 - a));
                canvas[di + 3] = 255;
            }
        }
        WritePng(path, w, h, canvas);
    }

    private static void WritePng(string path, int width, int height, byte[] rgba)
    {
        using (var raw = new MemoryStream())
        {
            for (var y = 0; y < height; y++)
            {
                raw.WriteByte(0);
                raw.Write(rgba, y * width * 4, width * 4);
            }
            raw.Position = 0;
            using (var deflated = new MemoryStream())
            {
                using (var z = new DeflateStream(deflated, CompressionLevel.Optimal, true)) raw.CopyTo(z);
                var deflateBytes = deflated.ToArray();
                var compressed = new byte[deflateBytes.Length + 6]; compressed[0] = 0x78; compressed[1] = 0x9C;
                Buffer.BlockCopy(deflateBytes, 0, compressed, 2, deflateBytes.Length);
                uint a = 1, b = 0; for (var i = 0; i < raw.Length; i++) { var v = raw.GetBuffer()[i]; a = (a + v) % 65521; b = (b + a) % 65521; }
                PutBE(compressed, compressed.Length - 4, (b << 16) | a);
                using (var fs = File.Create(path))
                {
                    fs.Write(new byte[] { 137, 80, 78, 71, 13, 10, 26, 10 }, 0, 8);
                    var ihdr = new byte[13]; PutBE(ihdr, 0, (uint)width); PutBE(ihdr, 4, (uint)height); ihdr[8] = 8; ihdr[9] = 6;
                    WriteChunk(fs, "IHDR", ihdr); WriteChunk(fs, "IDAT", compressed); WriteChunk(fs, "IEND", Array.Empty<byte>());
                }
            }
        }
    }

    private static void WriteChunk(Stream stream, string type, byte[] data)
    {
        var name = System.Text.Encoding.ASCII.GetBytes(type); var size = new byte[4]; PutBE(size, 0, (uint)data.Length); stream.Write(size, 0, 4); stream.Write(name, 0, 4); stream.Write(data, 0, data.Length);
        uint crc = 0xFFFFFFFF; foreach (var b in name) crc = CrcStep(crc, b); foreach (var b in data) crc = CrcStep(crc, b); crc ^= 0xFFFFFFFF;
        var c = new byte[4]; PutBE(c, 0, crc); stream.Write(c, 0, 4);
    }
    private static uint CrcStep(uint crc, byte b) { crc ^= b; for (var i = 0; i < 8; i++) crc = (crc & 1) != 0 ? 0xEDB88320 ^ (crc >> 1) : crc >> 1; return crc; }
    private static void PutBE(byte[] b, int offset, uint v) { b[offset] = (byte)(v >> 24); b[offset + 1] = (byte)(v >> 16); b[offset + 2] = (byte)(v >> 8); b[offset + 3] = (byte)v; }
}
