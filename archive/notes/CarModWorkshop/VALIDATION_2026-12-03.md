# CarModWorkshop and game launch verification — 2026-12-03

## Test game launch evidence

Target game: `C:\Games\NFSU Graphics Menu Test\Speed.exe`.

- The newest Windows Error Reporting crash for this exact path is 2026-12-03 15:36:58: `0xC0000005` in `ucrtbase.dll`, offset `0x00097A99`.
- The 16:00:16 `Speed.exe` crash is from a different installation: `C:\Games\R.G. Mechanics — копия\Need for Speed Underground\Speed.exe`. It must not be attributed to the test copy.
- The test copy produced fresh startup and model-build logs at 16:44–16:51. `AddonPresentationFix.log` records `MUSTANG_ENGINE_ATTACHED` and `MUSTANG_TEXTURE_PREFETCH`; `ModelAssemblyProbe.log` records texture/material resolution for `carIndex=40` through 16:51:34.
- No later Windows crash event for the test-game path was present during this check. No `Speed.exe` process remained running when checked. The evidence shows the test copy launched and ran through model assembly after the earlier crash; it does not prove a race completed or that all visuals are correct.
- `MustangBaseRating.asi` is absent from the test game's `scripts` directory. The native `GlobalB.lzc` currently has SHA-256 `4791AC9D3001CAA6BB8E74E9013D6FD1575F7AA349F0D9903712AAF16BA7B53B`.

## Read-only workshop smoke run

The current Mustang BIN pair was staged into a temporary candidate and audited against the `SENTRA` donor catalog. No game files were modified.

| Check | Result |
| --- | ---: |
| GEOMETRY entries / unique mesh keys | 93 / 93 |
| Donor parts | 144 |
| Donor LOD mesh keys present | 0 / 426 |
| Candidate textures | 148 |
| Shared texture-key intersections | 0 |
| Duplicate texture-key groups | 0 |
| Mip-chain mismatches | 9 |
| Workshop state | `READY_FOR_REVIEW` |

`READY_FOR_REVIEW` means only that the files were structurally readable. This Mustang/SENTRA comparison has all 426 donor LOD keys missing and must not be treated as a compatible donor mapping. The report correctly lists that as a warning; manual mapping and a build-specific catalog adapter remain required before installation.

The staged pair matched the installed source files byte-for-byte:

- `GEOMETRY.BIN` SHA-256: `A1A6EB6F70FED8546267244970D972221A13501E24B3314CD95CBBECD630AD10`
- `TEXTURES.BIN` SHA-256: `321BDE2C9FCF80D839E85D3209858F2139FB42331BEDE4DF93E753726C04C29D`

The smoke run was repeated after the 512 MiB folder-input guard was added; both runs produced the same metrics and reported that no game files were installed or modified.

Latest temporary report: `%TEMP%\CarModWorkshop-FinalSmoke\MUSTANG_AUDIT2-20261203-170448-957\CHECKLIST_RU.md`.
