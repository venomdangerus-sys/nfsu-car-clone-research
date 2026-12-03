# Two-car catalog recovery — 2026-12-02

## Installed state and failure

The test game at `C:\Games\NFSU Graphics Menu Test` uses `Speed.exe` SHA-256
`35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F`.
Its `Global\GlobalB.lzc` SHA-256 is
`6166C8EB6019C61444126D5D8DBD75D56AF9B9BE550003070ADBBC0DB8604952`.
The installed `CarStoreAddonPrototype.asi` had been replaced by the one-car
build (`25F8612E61C4FC8725A0C091AA28E6EF77AC0528A40399ADB49FF3D06B085D54`).
Its log reported 21 sidecar rows. The underlying database still contained both
add-on CarTypeInfos, so Mustang disappeared from the picker because the FE
sidecar stopped at COOPERS.

## Recovery

Rebuilt `CarStoreAddonPrototype.two-cars.cpp` as
`artifacts\CarStoreAddonPrototype.two-cars.asi`, SHA-256
`B0A55FD229B331D68480C9FB4188A0368B777B283D53DAE9DF0B916480429565`.
The source installs 22 FE rows: 20 original rows, COOPERS at CarTypeInfo index
35 (model hash `F74639DA`, FE key `DC54D8EB`), and MUSTANG at index 40 (model
hash `07560F1E`, FE key `EC64AE2F`). It writes those model hashes into free
compact-key entries at `006FB7A4` and `006FB7A8`, widens the verified 35-car
limits to 45, redirects the FE row readers, and constructs the two new rows
after the limit patches are installed.

The prior 22-car artifact left its constructor hook at `0041CFA9` active after
installation. This build restores the original five-byte call
`E8 B2 F4 08 00` on both success and refusal paths, using the one-shot
behavior from the previously installed one-car build. This avoids repeatedly
rebuilding the sidecar when the FE catalog initializes again.

`Install-TwoCarCatalog.ps1` checks the exact executable, database, supporting
ASI files, source and target hashes, and absence of `Speed.exe`. It stages the
replacement in the game `scripts` directory and supports `Check`, `Install`,
and `Rollback` without creating backup directories. `Install` returned
`INSTALL_OK` with the new SHA-256. The user then confirmed that both COOPERS
and MUSTANG appear in the selection list.

## Runtime observations and remaining work

The 11:28 run recorded the 22-row sidecar and nonzero render solids for MINI
BASE (`549353F4`), BODY (`553E9CEE`), and WHEEL (`3D4BEE55`). The user later
confirmed that the full MINI is visible. The same probe recorded nonzero
Mustang BASE, BODY, and WHEEL solids, but the user reports missing wheels,
headlights, and engine. Its wheel draw state was `0/0/0/0`; a nonzero solid
pointer alone does not prove the wheel is drawn.

The restored XMOD_PRESET Acura is present in the picker but renders only a
shadow. `AddonPresentationFix.log` shows its RideInfo arriving with car index
0 and no wheel; the current presentation fix changes its index to 14 and
attaches one Integra wheel. `ModelAssemblyProbe.log` then shows BASE and BODY
part pointers at zero and the wheel render solid at zero. This is an older,
separate preset assembly problem; the 22-row catalog does not repair it.

Do not infer full race, tuning, or Acura correctness merely from the two
picker entries. Preserve the working catalog while repairing these rendering
paths independently.

## 14:13 session: factory preset selection

The wheel guard from 1d742c1 logged ACTIVE and intercepted null wheels for
selector keys 30C5850E, 30C5850F, 30C58510 and 30C5852C. At those events
ModelAssemblyProbe recorded carIndex 0 and empty part slots. The installed
FrontB.lzc contains all ten matching factory preset records and their 120
part slots. The lookup key for 30C5850E is 1FD77C73 (PETEY_PABLO, ECLIPSE).
30C5850D maps to E3685AA9 (XMOD_PRESET, INTEGRA).

The call at 004BC48A puts the FE key in EAX and calls the catalog diagnostics.
The installed wrapper saved EAX for the log, then replaced EAX with 004AC0F0
to call the game resolver. The game looked for key 004AC0F0 and skipped the
preset builder at 004AC1A1. The log still showed the correct saved key.
This also explains why the later Acura stock-part fallback had to reconstruct
a RideInfo that arrived with index 0.

The rebuilt wrapper calls through a constant in memory, preserving the input
key and restoring the resolver registers and flags after logging. Both stack
arguments are removed by their original owners (native RET 4 and wrapper RET 4).
The existing 22-row layout and game asset files are unchanged by the rebuild.
Candidate SHA-256: E4D89F91670475D84E3E1475E83738A507551301A87D3498ED8BAE1405E45876.
The previous two-car binary is available in Git at 1d742c1. The installer
accepts its B0A55FD2 hash as the starting state for this update.
Runtime verification is pending: Eclipse Petey Pablo, Eddie’s Skyline,
and the intro Integra should each build their own parts after selection.
MINI and Mustang should remain in the picker.
