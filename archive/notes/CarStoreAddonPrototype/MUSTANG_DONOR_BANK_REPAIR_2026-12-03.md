# Mustang donor-bank repair — 2026-12-03

## Fresh evidence

The last captured `ModelAssemblyProbe.log` run is 2026-12-03 11:17. For Mustang `carIndex=40`, the wheel mesh `D760A26E` and headlight meshes `352A40A3–352A40A5` resolve to non-null solids, while their six referenced textures all resolve to the default alpha texture `0D7EAEC0`. The base brake-light LODs `1F8DCDB6–1F8DCDB8` have no local geometry solids. This matches the missing wheels, lamps and rear lights in the screenshots.

The newest dump records an access violation in the `rep movsd` texture-copy loop at `Speed.exe+0x7FC0`, reading from a reserved page for `SENTRA_DOORLINE_WIDEBOD` (`0x71124DE8`). No mesh in the installed Mustang geometry references that key, and the installed Mustang texture archive has no donor bank. That crash is therefore not caused by a direct Mustang mesh reference. The candidate below removes Sentra/Mustang donor texture-key sharing when Mustang is loaded; it does not claim to repair the separate Sentra resource lifetime fault.

## Candidate built from the installed game

Inputs were hash-checked before building:

| File | Input SHA-256 |
| --- | --- |
| Mustang `TEXTURES.BIN` | `5397B124120AAE1D8E904669271AFB6C11A43A40821D703F8B5A2FF628F5A23C` |
| Mustang `GEOMETRY.BIN` | `0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC` |
| stock Sentra `TEXTURES.BIN` | `DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090` |
| stock Sentra `GEOMETRY.BIN` | `8C8995CF28BFE75DAD0F5B00B271ABB6AD506970F6D27DFBE99D20C6FDDF5CD4` |

| File | Before SHA-256 | Candidate SHA-256 |
| --- | --- | --- |
| `CARS/MUSTANG/TEXTURES.BIN` | `5397B124120AAE1D8E904669271AFB6C11A43A40821D703F8B5A2FF628F5A23C` | `A11AFCC878E3505B7F4EFEB2D099FECF690996577C60AE3F6EBB6AB003ACCE00` |
| `CARS/MUSTANG/GEOMETRY.BIN` | `0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC` | `76A55F411E64BD34C68FCBE63AB660B7A0E30BF053CC6976F113AAF3A81C5085` |

`Build-MustangDonorBankRepair.mjs` makes a third Mustang bank at offset `0xBB400` from the stock Sentra TPK. It adjusts all 120 pixel-data offsets by `+0xBB400`, assigns each entry a private `MSTX_*` name/hash, changes its resource path to `Global\Art\Cars\MUSTANG\MUSTANG_Extras.tpk`, and keeps the existing first 766,848 bytes of Mustang texture data byte-for-byte unchanged. The 120 new keys were scanned against every other car's `TEXTURES.BIN` (48 archives) and the current Mustang archive before packaging.

The builder updates 55 texture references in the 65 already copied Sentra meshes in Mustang, so donor meshes use Mustang-private texture keys while author meshes keep their original Mustang texture keys. It also copies Sentra base brake-light LODs `F487AACF–F487AAD1` into the Mustang archive as `MST_KIT00_BRAKELIGHT_A/B/C` with existing Mustang target keys `1F8DCDB6–1F8DCDB8`. Those keys are already present in Mustang's `DBModelParts` table.

No `GlobalB.lzc`, Sentra file, Mustang author texture, profile, or ASI is changed. The geometry operation changes only texture-reference DWORDs in imported donor meshes and adds three base brake-light LOD meshes. It re-keys and rebinds the donor meshes; it does **not** deform their vertices. Physical fit and the front grille shape still need visual confirmation.

## Reproducible files

- Builder: `Build-MustangDonorBankRepair.mjs`.
- Install/rollback: `Install-MustangDonorBankRepair.ps1`.
- Complete 120-entry source-to-private-key map: `artifacts/Mustang/MUSTANG.donor-texture-aliases.tsv`.
- Candidate artifacts: `artifacts/Mustang/TEXTURES.donor-bank-repair.BIN` and `GEOMETRY.donor-bank-repair.BIN`.

The builder round-trips the geometry container, checks all 120 sorted TPK keys and alias hashes, confirms 55 donor references were changed, confirms no donor mesh still uses one of the 120 old texture keys, and compares the unchanged Mustang texture prefix. This is static validation; the game has not yet been run with this candidate.

The installer checks the exact executable, current Mustang files, stock Sentra files, candidate hashes, and that `Speed.exe` is closed. It replaces only the two Mustang files, retains per-file rescue copies until both hashes verify, rolls back changed files on error, and accepts `Check`, `Install`, and `Rollback`.
