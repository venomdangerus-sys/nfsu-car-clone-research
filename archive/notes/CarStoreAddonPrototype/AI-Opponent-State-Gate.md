# NFSU opponent AI state-gate investigation

Updated: 2026-12-01

## Target run

The latest target logs ended at 14:00:35. `AIOpponentTelemetry.log` shows three AI controllers whose actors remain near their starting positions after an initial repositioning. `AI_COMMAND_BUILD` first appears at 14:00:34.595, leaving only about one second of post-build telemetry in this capture. `RaceCarBridge.log` contains `ORIGINAL_RESOLVER key=BE9A671E` and no `COOPERS_ROW_DISPATCHED`; the observed motion failure therefore also occurs on the original resolver path, not only the MINI dispatch path.

`AIOpponentControlProbe.log` records caller `0044B354` sending `0,0,0,1` to all three AI-associated sink objects. The probe calls the original sink before logging. This is a measured argument set, not an inferred action from `actionFloats`.

## Disassembly of the zero-command branch

Disassembly was read from the target `Speed.exe` (SHA-256 `35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F`). The relevant block begins at `0044B316`:

1. `mov esi,[0x0073619C]`; `mov eax,[esi]` reads a global state value (`mode`). If `mode == 4`, execution skips the zero-command call.
2. `mov ecx,[0x0078A368]`; if that global is nonzero and `mode >= 2`, execution skips the zero-command call.
3. If byte `[0x0078A344] != 0`, execution skips the zero-command call.
4. If dword `[0x007361A8] != 0`, execution skips the zero-command call.
5. Otherwise, the code pushes `1,0,0,0` and calls the current sink vtable slot `+0x38` at `0044B351`; the return address logged by the probe is `0044B354`.

The existing telemetry recorded `[0x0078A344]` and `[0x007361A8]` as zero. It did **not** record `modePtr=[0x0073619C]`, `mode=[modePtr]`, or `[0x0078A368]`, which are necessary to evaluate the first two gates. The working-copy telemetry also has zeros for the two already-known globals and `actionFloats`; those values alone do not explain why its cars move.

## State-gate probe candidate

`AIOpponentControlProbe.cpp` is updated to log the four gate values at the existing passive hook site `0x0045E180`. The original sink call still runs first, then the probe logs the arguments, post-call fields, `modePtr`, `mode`, `[0x0078A368]`, `[0x0078A344]`, and `[0x007361A8]`. Its new output file is `AIOpponentStateGateProbe.log`; the old `AIOpponentControlProbe.log` is preserved.

Build command: `CarStoreAddonPrototype/build-ai-opponent-control-probe.cmd` using the repository's MinGW x86 compiler, no Visual Studio/MSVC.

| Artifact | SHA-256 | State |
| --- | --- | --- |
| Previous `AIOpponentControlProbe.asi` | `E8A0B06EC42507AA88015707C45353BB7F1D8BF62667E4B0563E54251DAA3733` | Previously installed in the target game's `scripts` folder |
| New `artifacts/AIOpponentControlProbe.asi` | `5C12AF899F8EA9758A24F37E74823AA56F99FD9918DE3DBBF9A42FCB3EB7B59C` | Built candidate; installer validates target exe SHA-256 `35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F` and only allows replacement of the known previous probe |

The new probe is installed in the target `scripts` folder and has **not yet been runtime-tested**. The installer confirmed the expected new hash and that the game was closed. It measures state only and does not change AI commands. No new `AIOpponentStateGateProbe.log` existed at the latest check; the prior logs still ended at 14:00:35. No game was launched by the assistant.

## Follow-up static trace — command-builder sink call

The old `AIOpponentControlProbe.log` was searched across all captures. It has no sink calls with return addresses `0044B293` or `0044B2F8` (the two other `FUN_0044B1B0` sink-call paths), while repeated calls at `0044B354` and `0044C7F1` are present. `0044B293` follows a call that passes `0x42C80000` (100.0f), `0,0,1`; its absence means the captured AI sinks never took that nonzero path during those sessions.

`0044C7F1` is the return address from the sink vtable `+0x38` call at `0044C7EE`, inside the function entered at `0044C550` and instrumented as `AI_COMMAND_BUILD`. The target log records the first three arguments as zero for each AI sink; the fourth word is `5E802A01` (low byte 1). This is more directly connected to the command-builder output than the periodic neutral call at `0044B354`. The exact semantics of the three words are not proven, so they are recorded as sink arguments rather than labeled throttle/steering.

The next run's `AIOpponentStateGateProbe.log` will record the full argument words and the state globals for **both** call sites. That should distinguish a controller mode gate from a command-builder output of zeros. It remains a diagnostic probe; no behavior patch is justified yet.

## Honda no-motion capture — 2026-12-01 14:28–14:29

This section supersedes the earlier note that the state-gate probe had not yet run. The user started a Honda race after installation; the assistant did not launch the game.

### Runtime evidence

- `AIOpponentStateGateProbe.log` loaded at `14:28:29.459` and reports `ACTIVE` at `14:28:29.499`, PID `4136`. This validates the installed passive probe `scripts/AIOpponentControlProbe.asi`, SHA-256 `5C12AF899F8EA9758A24F37E74823AA56F99FD9918DE3DBBF9A42FCB3EB7B59C`, against `Speed.exe` SHA-256 `35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F`.
- The global state read through `[0x0073619C]` progresses from `0` (`14:29:03–08`) to `2` (`14:29:09–11`), `3` (`14:29:13–17`), then `4` (`14:29:18–33`). The other sampled global gates `[0x0078A368]`, byte `[0x0078A344]`, and `[0x007361A8]` remain zero. The race therefore reaches its active state; the sampled global pause gates do not explain the immobility.
- Three AI controllers continue ticking at roughly 30 Hz through the end of the capture (`~808` calls each). At `14:29:32.590–32.696`, their actor positions are `1645.637,297.332,56.411`, `1642.171,297.356,56.400`, and `1652.419,297.366,56.434`; all report `dpos=0,0,0`.
- `AI_COMMAND_BUILD` continues to run (56 calls/controller by `14:29:33`), but each actor's action vtable remains `006C9374`, and the three words passed at return site `0x0044C7F1` remain zero. The fourth word is `5DE32A01`; its meaning is still unverified. This is evidence that the AI command/state path is stuck after race mode becomes active, not evidence that the AI update thread stopped.
- `RaceCarBridge.log` records the ordinary resolver at `0x004B4BA1` with key `BE9A671E`, and no `COOPERS_ROW_DISPATCHED`. `AddonPrototype.log` builds opponent rows for original `NEON` (index 3), `PEUGOT` (5), and `CIVIC` (4), followed by traffic. This no-motion capture does not involve COOPERS dispatch.
- In the working-copy control capture (`AIOpponentTelemetryCopy.log`, `13:57:17–20`), `actionFloats` are also all zero, while actor Y positions advance from about `310` to `352.825` and action vtables switch among `006C9374`, `006C9324`, and `006C90CC`. Therefore `actionFloats=0` is not a useful failure discriminator; the unchanged vtable is a stronger observed difference, but it is not yet proven to be the root cause.

### Same executable, different mod/data state

Read-only comparison of the target and reference copy found the same `Speed.exe` SHA-256 above. `FrontEnd\\FrontB.lzc` is identical in both (`F530E2D2AE161A44BB1728A5232444FEED477E2A4C61F75571AEF4208D8BD72A`). `Global\\GlobalB.lzc` differs: target is 2,856,232 bytes, SHA-256 `C813D22ACC0A2597F98D9B3D9A29FE791C204BD1D5E0DC991470B001B3C30EE5`; reference copy is 972,201 bytes, SHA-256 `DCFEA6677B0893B40937C886CF2FD953FBDD12CC878FB8FF9DD228FF3A9F9236`. Existing Nikki audit reports target/reference counts respectively: `CarTypeInfos 45/35`, `DBModelParts 53/43`, `Materials 141/139`, `TPKBlocks 3/2`, and `Tracks 31/31`.

The target and reference also load different ASI sets and different `NFSUGraphicsMenu.asi` builds. Consequently, the current evidence narrows the fault to AI action/route initialization but does **not** isolate whether the cause is a target-only ASI, expanded `GlobalB.lzc` records, or an interaction. No gameplay behavior patch is justified from these logs alone. Next code-level investigation: trace the initializer and transition writer for action vtable `006C9374` versus the working `006C9324`/`006C90CC` states, then run a controlled single-variable test in the target folder. Do not alter the reference copy or original installation.

## Honda 10-second repro and deeper state fields — 2026-12-01

The user ran a Honda race in the target folder for about ten seconds. The game reached active race state (`[0x0073619C]` value `4`). The three opponent controllers continued ticking at about 30 Hz, but their actor coordinates stayed fixed and `dpos` remained zero through the end of the capture. All three action vtables remained `0x006C9374`; action-state flags at `+0x1F0..+0x1F2` were `1,1,1`. At `AI_COMMAND_BUILD` return site `0x0044C7F1`, the first three command words remained zero for all three opponents. This reproduces the issue on Honda and does not use the COOPERS race-row bridge.

The same probe fields in the working-copy capture are not a sufficient explanation: its global gate values and action flags are also zero/one in the same pattern, while actor positions move. What differs in that capture is that action vtables progress from `0x006C9374` to `0x006C9324` and `0x006C90CC`. This remains a correlation; the existing logs cannot show which action transition predicate failed.

Static reads from the same validated `Speed.exe` SHA-256 (`35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F`) identify more values used by the controller/action path:

- `FUN_0044BD10` checks controller byte `+0x46C`, the pointer at `*(controller+4)+0x18`, and globals `0x0078A344` / `0x007361A8` before advancing its update path. Later it branches on globals `0x007360AC`, `*(uint32_t*)0x007361F0 == 9`, `0x0078A320`, and `0x007361C4`.
- The per-vehicle wrapper at `0x0058350D` reads action word `+0x1F8` and compares it to `9`, `1`, and `3`; logging only the vtable and `+0x1F0..+0x1F2` missed this state discriminator.
- The extended telemetry candidate keeps the existing passive hook sites (`0x0044B1B0`, `0x0044C550`) and original-call forwarding. It additionally records `action+0x1F3`, `action+0x1F4`, `action+0x1F8`, controller `+0x410/+0x46C/+0x470/+0x478/+0x4D0/+0x4D1`, `*(controller+4)+0x18`, and the globals above. The deeper snapshot goes to the new `AIOpponentStateDetail.log`; the existing `AIOpponentTelemetry.log` remains untouched.

| Artifact | SHA-256 | State |
| --- | --- | --- |
| Previously installed `scripts/AIOpponentTelemetry.asi` | `3B1088110571E76A9DF64399B9A2AA139CCB11B5B160E5EDC92BE0E264F772B8` | Remains installed; original log preserved |
| New `artifacts/AIOpponentTelemetry.asi` | `DC2B788EBE4FCFEC59D772B1FC07DC0C4424F1D15360D537FA9B6CA9FC1CDCFB` | Compiled candidate, not installed or runtime-tested |

No AI behavior has been patched. The new capture should identify which controller condition or state word differs from the moving control run before changing gameplay logic. The executable was not launched by the assistant.

## Honda 10-second no-motion rerun — 2026-12-01 14:57–14:58

The user ran Honda in the target game and reported that opponents still did not move. `AIOpponentStateDetail.log` was written from `14:57:44.691` through `14:58:21.694`; `Speed.exe` was closed when checked. This capture is about 19 seconds of AI telemetry and uses the original Honda resolver path (`RaceCarBridge.log`: caller `004B4BA1`, key `BE9A671E`, result `0075B980`; no `COOPERS_ROW_DISPATCHED`). The race-row bridge therefore is not implicated in this Honda repro.

- Three AI controllers ticked through 643 calls each at approximately 30 Hz, and global race state reached `4`.
- Actors moved/repositioned during the first few seconds. For example, at `14:58:06.596`, controller `046A7C08` reported `dpos=-0.652,8.585,-0.531`; at `14:58:07.649`, controller `046B8C18` reported `dpos=0.357,8.180,-0.492`.
- By `14:58:08.660`, all three actors reported `dpos=0,0,0`. They remained essentially stationary until the end at `14:58:21.694` (positions `1645.584,297.309,56.424`, `1648.848,297.249,56.376`, `1651.938,297.254,56.395`). Thus the initial position changes are not sustained race movement; the user-visible no-motion report matches the later samples.
- The active AI action is still `actionType1f8=7`, vtable `006C9374`, with `ctrlRoute470=0D78FAB8` and `ctrlChoice478=FFFFFFFF`. The sampled pause gates stay zero. These values correlate with the stopped actors, but the log does not identify which route/action transition predicate is failing.
- The same capture's sink probe logs nonzero first words from caller `005838EB` (values in the 14–20 range) while the other sink call at `0044C7F1` supplies three zeros. Their meanings remain unverified; do not call them throttle or steering without decoding the call sites.

### Next controlled isolation

The target currently has both `AIOpponentControlProbe.asi` (SHA-256 `5C12AF899F8EA9758A24F37E74823AA56F99FD9918DE3DBBF9A42FCB3EB7B59C`) and `AIOpponentTelemetry.asi` (SHA-256 `DC2B788EBE4FCFEC59D772B1FC07DC0C4424F1D15360D537FA9B6CA9FC1CDCFB`) installed. The former hooks the shared sink vtable method at `0045E180`; although it calls through to the original method, it remains a possible instrumentation interaction. `CarStoreAddonPrototype.asi` built three original opponent rows (`FOCUS`, `MIATA`, `GOLF`) during this Honda race, so opponent creation itself completed.

`Toggle-AIOpponentControlProbe.ps1` is a reversible switch candidate. It validates the target `Speed.exe` SHA-256 (`35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F`), requires `Speed.exe` to be closed, validates the exact probe hash, and renames only `scripts/AIOpponentControlProbe.asi` to `AIOpponentControlProbe.asi.ai-control-probe-off` (or restores it byte-for-byte with `-Mode Restore`). It does not remove or edit the probe, and leaves `AIOpponentTelemetry.asi` active so the next run remains observable. The script itself has SHA-256 `B0E0C19E41978804AE7D98D5C68FAED15857E8AFD59F530CD3CF861364637984`.

The switch has **not** yet been applied. A controlled Honda run with only the shared-sink probe disabled is the next isolation step; compare whether motion persists and confirm `AIOpponentStateDetail.log` is still produced. Do not interpret a change as proof of causation until the probe's load state and the same race conditions are confirmed. No behavior-changing AI patch has been made.
