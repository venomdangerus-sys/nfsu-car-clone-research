# NFSU CarStore Add-on Prototype

Experimental, fail-closed ASI for the verified test `Speed.exe` build. It attempts to append the already installed `COOPERS` CarTypeInfo entry (index 35, model hash `0xF74639DA`) to a private 21-row FE catalog buffer. It does not alter `GlobalB.lzc`, `CarTypeInfo`, the static game CarStore, or save files.

The ASI verifies the exact executable path, size, SHA-256, PE base/entry point, COOPERS record identity, and every instruction signature before redirecting the two known car-list builders and their FE row lookup. If any signature or data check differs, it leaves the original list path in place. The diagnostic build records ASI load, hook installation status, the call-site bytes, and constructor arguments (including unexpected `self` values) in `Documents\Codex\_nfs_research\CarStoreAddonPrototype\logs\AddonPrototype.log`.

## Build

Run `build-mingw.cmd` from this directory. It uses the bundled 32-bit MinGW compiler; Visual Studio is not required.

Run `node verify_signatures.js` to compare the prototype's expected byte signatures with the target `Speed.exe` on disk. This is a static check only; it does not launch or modify the game.

## Scope of this first prototype

It is for a controlled menu-visibility check in the test game only. The code has not been exercised inside the game. The user starts the game manually; do not start a race with the additional entry yet. Handling all gameplay-side CarTypeInfo limit checks is a later step if the menu card appears and selects correctly.

## Latest static update (2026-11-26 08:27)

The build also patches the shared FE-key-to-CarTypeInfo resolver at 0x4ACCFD (cmp eax, 0x23 -> cmp eax, 0x2D), so index 35 can be considered by callbacks that use FUN_004ACCE0. Static signatures were checked against the target executable (22/22), and the installed ASI hash matches the build hash: 1421CBE3E7D378989219C38D8FB68005F446937D8F345356C3EA81381D3D8BDC.

No runtime result is available for this build yet: the old read-only catalog log predates it, and AddonPrototype.log has not been created. The Garage-specific builder FUN_004E0D90 uses per-profile FE data and is not covered by this first list prototype. Do not treat static verification as proof that COOPERS appears.

## Runtime diagnosis and delayed initialization (2026-11-26)

The user-run session showed the old build loaded, but its constructor hook never ran: AddonPrototype.log had hookStatus=1, initCalls=0, installState=0, no ACTIVE line; the read-only log still showed CarStore count 20 and no COOPERS selection. The probe ASI was replaced after that game process had started, so its new second-profile capture requires another manual launch.

The prototype now retries initialization from its diagnostic worker after verifying the target catalog is ready (CarTypeInfo[35] hash/name and original 20-row store count). The constructor hook and delayed path share an atomic install-state guard. Build succeeded; 22/22 expected instruction signatures match the target executable; deployed build SHA-256: E78BF8B281F9B1320D37E1068F889BAB1D9904850D15311B93BBEF496F46990F. This is still unverified in-game.

## Null-list guard + context probe (2026-11-26)

Built `CarStoreAddonPrototype.diagnostic.asi` as a candidate for a user-run selection retest. It retains the sidecar catalog setup and adds a small trampoline at `0x0056A367`:

- logs the COOPERS-specific input pointer, its `+0x490` nested-list pointer, the associated object, CarTypeInfo pointer, and the function return address;
- replays the original load from `[input+0x490]`;
- if that nested pointer is null, follows the existing empty-list fallback at `0x0056A394` (the branch the stock function takes when the list data pointer is null), after reproducing the stack local written by the normal path;
- if non-null, jumps back to the original continuation at `0x0056A36D` without altering normal behavior.

Evidence/checks: target `Speed.exe` bytes at `0x56A367` were disassembled locally; diagnostic ASI compiled with bundled 32-bit MinGW; its hook disassembly confirms register save/restore, the null branch, and both continuations; static target-byte verifier passes 23/23, including the new hook-site signature. Artifact SHA-256: `1AD6B45D0EB7E1DB7C02C3EEE443DC6BB48B51924686A0BCDBEB8F7A93FFD054`.

This is still only a candidate. It has not been installed in the game folder or exercised in-game. It could reveal another failure later in the selection flow; do not treat the static checks as proof that the car can be selected or driven.

## STYLE resource probe (2026-11-26)

The current user-run log shows `input+0x490` is valid for NEON and null for COOPERS. Static disassembly traced that field to the lookup of `_STYLE%02d_%2d_%2d` resources. The new `CarStoreAddonPrototype.styleprobe.asi` keeps the existing sidecar and null guard, then passively logs each formatted STYLE candidate and the immediate lookup result. It does not change the returned resource, model, catalog, or save state.

Before the next manual test, run `node verify_signatures.js`; it should report 25/25. The deployed `scripts\CarStoreAddonPrototype.asi` is the styleprobe build (SHA-256 `BB8034CCDB4055262BD33CAEA65599A47D85B6389F410258427474882FAFEFC`). The former test ASI is preserved as `CarStoreAddonPrototype.asi.before-styleprobe-20261126`. The probe has not yet run in-game. If testing it, display NEON and COOPERS once on the same picker screen, then exit without starting a race or saving; after closing the game inspect `AddonPrototype.log` for `STYLE_CANDIDATE` and `STYLE_LOOKUP`.

## Early STYLE probe revision (2026-11-26)

The 09:47–09:48 run loaded the first probe and captured NEON/COOPERS object pointers, but emitted no STYLE lines. The reason is timing: it installed the STYLE hooks only after waiting for the FE catalog. The current deployment moves those hooks to the start of the diagnostic worker, before that wait, and emits a `STYLE_PROBES` status line. It also logs a bounded number of raw candidate pointers/strings if its CarTypeInfo pointer filter does not match.

Current deployed ASI hash: `042BED819BDCC60ED7ED9DB5D0FC2617FF7602818B640B5B05A7A3D5FE2278A4`. Previous ASI is preserved as `CarStoreAddonPrototype.asi.before-early-styleprobe-20261126`. This version has not run in-game. For the next manual check, show NEON and COOPERS on the same picker screen, exit without starting a race or saving, and inspect `AddonPrototype.log` for `STYLE_PROBES`, `STYLE_CANDIDATE`, `STYLE_LOOKUP`, or `STYLE_CANDIDATE_RAW`.

## Resolver gate probe (2026-11-26)

The 10:04 user run loaded the early style probes and captured both NEON and COOPERS, but no style-format or lookup call occurred. Disassembly shows the resource-processing function at `0x0057D860` checks a local gate at `0x0057DC9D`; when zero, it jumps around the `_STYLE` search loop. A new read-only probe logs entry calls and that gate for CarTypeInfo indices 3 and 35 while replaying the original instructions. Build signature check: 27/27. SHA-256: `B38457455490179F5234519E2DE75D0365CEF7351786D68D7E21E942FD5CBC8D`.

The probe is deployed only to `C:\Games\NFSU Graphics Menu Test\scripts\CarStoreAddonPrototype.asi`. The prior ASI is backed up as `CarStoreAddonPrototype.asi.before-resolver-gate-20261126`; the named build artifact is `CarStoreAddonPrototype.resolver-gate.asi`. This build has not been run in-game. For the manual test, display NEON and COOPERS in the car picker, close without saving, then inspect `STYLE_RESOLVER_ENTRY`, `STYLE_GATE`, `STYLE_CANDIDATE`, and `STYLE_LOOKUP` in `Documents\Codex\_nfs_research\CarStoreAddonPrototype\logs\AddonPrototype.log`.
