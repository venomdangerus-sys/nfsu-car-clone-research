using System;
using System.IO;
using System.Linq;
using Nikki.Core;
using Nikki.Support.Underground1;

// Mirrors BuildMustangTire.cs's proven append technique: the 15 headlight
// textures the newly-cloned HEADLIGHT meshes reference (SENTRA_STYLE0X_*,
// SENTRA_KIT00_HEADLIGHT_*) all live in Sentra's single "SENTRA_TEXTURES"
// TPK bank, confirmed absent from Mustang's own TEXTURES.BIN. Unlike the
// tire fix, no alias/rename is needed -- the headlight meshes already
// reference these exact names/hashes, so the whole bank is copied
// verbatim and appended after Mustang's existing TEXTURES.BIN.
internal static class CloneMustangHeadlightTextures
{
    private static void Main(string[] args)
    {
        if (args.Length != 3) throw new ArgumentException("source Mustang TEXTURES.BIN, Sentra TEXTURES.BIN, output TEXTURES.BIN");
        if (Path.GetFullPath(args[0]) == Path.GetFullPath(args[2])) throw new ArgumentException("Output must differ from source");
        byte[] original = File.ReadAllBytes(args[0]);

        var sentra = new Datamap(); sentra.Load(new Options(args[1]));
        var bank = sentra.TPKBlocks.Single(b => b.CollectionName == "SENTRA_TEXTURES");

        byte[] extra;
        using (var ms = new MemoryStream())
        using (var writer = new BinaryWriter(ms))
        {
            bank.Assemble(writer);
            extra = ms.ToArray();
        }

        using (var output = new MemoryStream())
        using (var writer = new BinaryWriter(output))
        {
            writer.Write(original);
            int gap = (128 - original.Length % 128) % 128;
            if (gap < 8) gap += 128;
            writer.Write(0);
            writer.Write(gap - 8);
            writer.Write(new byte[gap - 8]);
            writer.Write(extra);
            File.WriteAllBytes(args[2], output.ToArray());
        }

        var verify = new Datamap(); verify.Load(new Options(args[2]));
        var installed = verify.TPKBlocks.SelectMany(b => b.Textures).ToList();
        int headlightCount = installed.Count(t => t.CollectionName.StartsWith("SENTRA_STYLE") || t.CollectionName.StartsWith("SENTRA_KIT00_HEADLIGHT"));
        bool prefix = original.SequenceEqual(File.ReadAllBytes(args[2]).Take(original.Length));
        if (!prefix) throw new InvalidDataException("Prefix verification failed.");
        Console.WriteLine($"Copied bank SENTRA_TEXTURES ({bank.Textures.Count} textures, {extra.Length} bytes). Headlight-named textures now present: {headlightCount}. Prefix OK. Output size={new FileInfo(args[2]).Length}");
    }
}
