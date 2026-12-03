using System;
using System.Collections;
using System.IO;
using System.Linq;
using System.Text;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class BuildMustangTire
{
    static uint Hash(string name) {
        uint value = 0xFFFFFFFF;
        foreach (char c in name) value = unchecked(value * 33 + c);
        return value;
    }

    static void Main(string[] args) {
        if (args.Length != 3) throw new ArgumentException("source TEXTURES.BIN, isolated TPK, output TEXTURES.BIN");
        if (Path.GetFullPath(args[0]) == Path.GetFullPath(args[2])) throw new ArgumentException("Output must differ from source");
        byte[] original = File.ReadAllBytes(args[0]);
        var map = new Datamap(); map.Load(new Options(args[0]));
        if (map.TPKBlocks.SelectMany(b => b.Textures).Any(t => t.BinKey == Hash("MUSTANG_TIRE")))
            throw new InvalidDataException("MUSTANG_TIRE already exists");
        var bank = map.TPKBlocks.Single(b => b.Textures.Any(t => t.CollectionName == "SENTRA_TIRE"));
        var donor = bank.Textures.Single(t => t.CollectionName == "SENTRA_TIRE");
        string dds = Path.Combine(Path.GetDirectoryName(args[1]), "mustang-tire-build.dds");
        try {
            File.WriteAllBytes(dds, donor.GetDDSArray(false));
            var alias = new Nikki.Support.Underground1.Class.Texture("MUSTANG_TIRE", dds, bank);
            alias.AlphaBlendType = donor.AlphaBlendType;
            alias.AlphaUsageType = donor.AlphaUsageType;
            foreach (string field in new[] { "CompressionValue1", "Flags", "RenderingOrder" }) {
                var property = alias.GetType().GetProperty(field);
                property.SetValue(alias, property.GetValue(donor));
            }
            ((IList)bank.Textures).Clear();
            ((IList)bank.Textures).Add(alias);
            bank.GetType().GetProperty("CollectionName").SetValue(bank, "MUSTANG_TIRE_FIX");
            Console.WriteLine($"BANK compression={bank.CompressionType} options={string.Join(",", Enum.GetNames(bank.CompressionType.GetType()))} pages={bank.TexturePages.Count} textures={bank.Textures.Count}");
            using (var writer = new BinaryWriter(File.Create(args[1]))) bank.Assemble(writer);
            byte[] extra = File.ReadAllBytes(args[1]);
            using (var output = new MemoryStream()) using (var writer = new BinaryWriter(output)) {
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
            var installed = verify.TPKBlocks.SelectMany(b => b.Textures).Single(t => t.BinKey == Hash("MUSTANG_TIRE"));
            bool dimensions = installed.Width == donor.Width && installed.Height == donor.Height;
            bool payload = installed.GetDDSArray(false).SequenceEqual(donor.GetDDSArray(false));
            bool prefix = original.SequenceEqual(File.ReadAllBytes(args[2]).Take(original.Length));
            Console.WriteLine($"VERIFY dimensions={dimensions} dds={payload} prefix={prefix} donor={donor.Width}x{donor.Height}/{donor.Data.Length}/{donor.GetDDSArray(false).Length} alias={alias.Width}x{alias.Height}/{alias.Data.Length}/{alias.GetDDSArray(false).Length} installed={installed.Width}x{installed.Height}/{installed.Data.Length}/{installed.GetDDSArray(false).Length}");
            foreach (var property in donor.GetType().GetProperties().Where(p => p.PropertyType.IsPrimitive || p.PropertyType.IsEnum || p.PropertyType == typeof(string))) {
                try { Console.WriteLine($"META {property.Name} donor={property.GetValue(donor)} alias={property.GetValue(alias)} installed={property.GetValue(installed)}"); }
                catch { }
            }
            if (!dimensions || !payload || !prefix) throw new InvalidDataException("Output verification failed");
            Console.WriteLine($"TIRE_OK name=MUSTANG_TIRE key={installed.BinKey:X8} size={installed.Width}x{installed.Height} originalBytes={original.Length} extraBytes={extra.Length}");
        } finally {
            if (File.Exists(dds)) File.Delete(dds);
        }
    }
}
