# COOPERS texture export

Read-only extraction from `C:\Games\NFSU Graphics Menu Test\Cars\COOPERS\TEXTURES.BIN` using the Nikki reader shipped with Binary. The source game files were not changed.

- `out\textures\COOPERS_textures_contact_sheet.png` — overview of all 12 textures. Cell order is left-to-right, top-to-bottom, matching `texture-index.txt`.
- `out\textures\png\` — individual decoded PNGs.
- `out\textures\*.dds` — original-format texture exports.
- `out\textures\texture-index.txt` — names, hashes, dimensions, formats, mip counts, and output sizes.

The contact sheet only shows the textures stored in this car's `TEXTURES.BIN`; the body paint is a runtime skin/material and is not among these 12 entries.
