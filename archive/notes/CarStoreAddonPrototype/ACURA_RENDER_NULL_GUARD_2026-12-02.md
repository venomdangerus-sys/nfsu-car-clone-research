# Acura and add-on model render status — 2026-12-02

## Latest run and Eclipse crash

At 12:54, the user reported a crash while selecting Eclipse. The latest NFSUGraphicsMenu.log contains two recent access violations at Speed.exe+0x16A370 (0x0056A370): ECX=0, read address 0x14. Candidate callers are 0x004EFF45 and 0x004E7A9D. The same fault also occurred earlier in Acura selection. This is a shared render path that assumes RideInfo has a wheel part, not an Eclipse-only fault.

## Why the first guard never activated

The first installed AcuraRenderNullGuard.asi had SHA-256 C1FB6C4A…10376F3EA. It left no AcuraRenderNullGuard.log. Its worker expected bytes beginning with the instruction at 0x0056A364 but attempted to read them from 0x0056A367. The installed EXE has these bytes:

    0x0056A364  89 46 08                mov [esi+8],eax
    0x0056A367  8B 89 90 04 00 00       mov ecx,[ecx+490h]  ; RideInfo wheel slot 17
    0x0056A36D  8D 50 20                lea edx,[eax+20h]
    0x0056A370  8B 41 14                mov eax,[ecx+14h]   ; observed fault

That mismatch made the module return before installing its hook, explaining both the absent log and the repeated crash.

## Corrected null guard

AcuraRenderNullGuard.cpp now hooks at 0x0056A364 and verifies the nine bytes 89 46 08 8B 89 90 04 00 00. It replays the two instructions through 0x0056A36C, then:

- with a non-null wheel part, resumes at 0x0056A36D so the game's original LOD setup and [part+0x14] read run;
- with a null part, records object/RideInfo/index/selector and jumps to the existing empty-result path at 0x0056A394.

The worker now logs REFUSED executable identity, REFUSED site bytes, REFUSED page protection, or ACTIVE, so a future failed install is visible in AcuraRenderNullGuard.log. The corrected artifact SHA-256 is 8E76A7EA8032B23061F9226402BBB4FE37D82369DE69C62EA09DE46485C6FCB6. The installer can replace the previously installed C1FB6C4A… file. This corrected build is not yet installed or runtime-tested.

## What the same run says about the other cars

ModelAssemblyProbe.log shows unresolved geometry for more than Acura:

- MINI / COOPERS (index 35, 12:53:50): BASE, BODY, WHEEL, HOOD, HEADLIGHT, and BRAKELIGHT have non-zero render solids. ROOF (slot 7) and SPOILER (slot 11) have zero solids. This is partial geometry resolution, consistent with the missing pieces in the screenshot.
- Mustang (index 40, 12:54:18): BASE, BODY, HEADLIGHT (slot 13), and WHEEL (slot 17) have non-zero solids. The presentation log records the stock engine part attached (5043B088), though that does not prove it is visibly rendered. ROOF (7), HOOD (8), SPOILER (11), and BRAKELIGHT (14) have zero solids; the wheel is resolving to the current plain wheel asset, which does not prove the intended GT500 rim is displayed.
- Starter Acura / Integra (index 14, 12:54:35): BASE, BODY, ROOF, HOOD, SPOILER, HEADLIGHT, BRAKELIGHT, and WHEEL parts are present in RideInfo, but their render-solid pointers are all zero. ENGINE and the brake/chassis slot have solids. This explains why the screenshot shows shadow and brake pieces instead of a complete car.

So the visible defects are not just texture choices: the game has part records, but its geometry resolver fails for specific LOD meshes. The MINI/Mustang LOD and geometry-bank references still need their own repair after the null wheel crash is safely guarded. The guard itself does not create geometry.

## Files and next verification

Install-AcuraRenderNullGuard.ps1 checks the EXE, catalog and presentation module hashes, accepts the old guard hash for replacement, and refuses to modify files while Speed.exe is running. Finish-AcuraRenderNullGuard.ps1 commits the changed files from its six allowed paths and installs the corrected guard. It accepts guard files staged by an earlier attempt and stops before staging if the index contains unrelated files. The first retry stopped after staging five files because the unchanged build command was incorrectly required in the staged list.

After running it, expect INSTALL_OK guardHash=44C03ABD…. Start the game and select Eclipse once. AcuraRenderNullGuard.log must show ACTIVE; if the null branch runs, it will show NULL_WHEEL records. Then check whether the crash is gone. Test Acura/MINI/Mustang visuals separately and use fresh ModelAssemblyProbe.log entries to work through each unresolved mesh.
