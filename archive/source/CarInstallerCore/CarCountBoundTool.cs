using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace CarInstallerCore
{
    // Build-independent scanner/patcher for the "resolve CarTypeInfo by model
    // hash, bounded to the stock car count" routine that NFSU's Speed.exe
    // duplicates many times (the compiler inlines/re-emits this exact shape
    // per call site). Found by hand, repeatedly, across two different
    // Speed.exe builds this session (the main "NFSU Graphics Menu Test"
    // install and a second, unrelated "R.G. Mechanics" retail copy) --
    // same shape, same stride, different addresses each time. This makes
    // that discovery reusable instead of re-doing it by hand for every new
    // Speed.exe build:
    //
    //   xor eax,eax
    //   lea ecx,[<reg>+0xD0]     ; <reg> = CarTypeInfo array base, +0xD0 =
    //                            ; model-hash field (confirmed against
    //                            ; Nikki's own CarTypeInfo.BinKey throughout
    //                            ; this project)
    //   loop:
    //   cmp [ecx],edx            ; edx = the model hash being searched for
    //   je found
    //   inc eax                  ; eax = index
    //   add ecx,0xC90            ; 0xC90 = CarTypeInfo record stride
    //   cmp eax,N                ; <-- the bound this tool finds/patches
    //   jl loop
    //
    // Only the last two instructions are matched as a fixed byte anchor
    // (add ecx-or-similar,0xC90 ; cmp eax,N) since that pair is both highly
    // specific (false positives essentially require the exact same stride
    // and an adjacent 1-byte compare) and stable across builds; the
    // register used for "add" varies (seen ecx and edx), everything earlier
    // in the loop is left unconstrained.
    public sealed class CarCountBoundSite
    {
        public long FileOffset { get; set; }
        public uint VirtualAddress { get; set; }
        public byte CurrentBound { get; set; }
    }

    public static class CarCountBoundTool
    {
        // Different Speed.exe builds do NOT share the same .text file
        // offset -- confirmed this session: the main project's own
        // verify_signatures.js scripts hardcode file offset 0x1000 for VA
        // 0x401000, which is correct for that build, but a second, unrelated
        // Speed.exe used in this session has .text at file offset 0x400
        // instead (same VA 0x401000; different FileAlignment). Reading the
        // PE section table directly, rather than assuming either constant,
        // is what actually makes this tool build-independent.
        private static (long fileOffset, uint virtualAddress) FindTextSection(byte[] data)
        {
            int peOffset = BitConverter.ToInt32(data, 0x3C);
            int numberOfSections = BitConverter.ToInt16(data, peOffset + 4 + 2);
            int sizeOfOptionalHeader = BitConverter.ToInt16(data, peOffset + 4 + 16);
            int sectionTableStart = peOffset + 4 + 20 + sizeOfOptionalHeader;
            for (int s = 0; s < numberOfSections; s++)
            {
                int entry = sectionTableStart + s * 40;
                string name = System.Text.Encoding.ASCII.GetString(data, entry, 8).TrimEnd('\0');
                if (name != ".text") continue;
                uint virtualAddress = BitConverter.ToUInt32(data, entry + 12);
                uint pointerToRawData = BitConverter.ToUInt32(data, entry + 20);
                return (pointerToRawData, virtualAddress);
            }
            throw new InvalidDataException("No .text section found (not a PE32 image?).");
        }

        public static List<CarCountBoundSite> Scan(string exePath)
        {
            byte[] data = File.ReadAllBytes(exePath);
            var (textFileOffset, textVirtualAddress) = FindTextSection(data);
            var sites = new List<CarCountBoundSite>();
            // add <reg>,0xC90 ; cmp eax,N  --  <reg> opcode byte 0xC0..0xC7 (eax..edi)
            for (int i = 0; i + 9 <= data.Length; i++)
            {
                if (data[i] != 0x81) continue;
                byte modrm = data[i + 1];
                if (modrm < 0xC0 || modrm > 0xC7) continue;
                if (data[i + 2] != 0x90 || data[i + 3] != 0x0C || data[i + 4] != 0x00 || data[i + 5] != 0x00) continue;
                if (data[i + 6] != 0x83 || data[i + 7] != 0xF8) continue;
                long fileOffset = i + 8;
                sites.Add(new CarCountBoundSite
                {
                    FileOffset = fileOffset,
                    // textVirtualAddress is an RVA (PE section header convention);
                    // add the image base to get the absolute VA these builds
                    // actually load at (0x400000 for every Speed.exe seen this session).
                    VirtualAddress = (uint)(0x00400000 + textVirtualAddress + (fileOffset - textFileOffset)),
                    CurrentBound = data[fileOffset],
                });
            }
            return sites;
        }

        /// <summary>
        /// Raises every site currently at <paramref name="expectedCurrentBound"/>
        /// to <paramref name="newBound"/> (e.g. 0x23 -&gt; 0x24 to admit one more
        /// car beyond the stock 35). Verifies each site's current byte
        /// matches before writing. Returns how many sites were patched.
        /// Makes a timestamped backup of the exe next to it first.
        /// </summary>
        public static int Patch(string exePath, byte expectedCurrentBound, byte newBound, string backupDir, Action<string> log = null)
        {
            log ??= _ => { };
            byte[] data = File.ReadAllBytes(exePath);
            var sites = Scan(exePath).Where(s => s.CurrentBound == expectedCurrentBound).ToList();
            if (sites.Count == 0)
            {
                log($"No sites found at bound 0x{expectedCurrentBound:X2}.");
                return 0;
            }

            Directory.CreateDirectory(backupDir);
            string stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss");
            string backupPath = Path.Combine(backupDir, $"{Path.GetFileName(exePath)}.before-carcount-{stamp}.bak");
            File.Copy(exePath, backupPath, overwrite: false);
            log($"Backup: {backupPath}");

            foreach (var s in sites)
            {
                data[s.FileOffset] = newBound;
                log($"Patched VA 0x{s.VirtualAddress:X8}: cmp eax,0x{expectedCurrentBound:X2} -> cmp eax,0x{newBound:X2}");
            }
            File.WriteAllBytes(exePath, data);
            return sites.Count;
        }
    }
}
