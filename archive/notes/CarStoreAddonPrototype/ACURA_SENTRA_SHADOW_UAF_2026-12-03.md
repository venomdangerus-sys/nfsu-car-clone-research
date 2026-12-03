# Acura switch crash: stale Sentra shadow resource (2026-12-03)

## Result

The latest run reached the custom Acura selector and crashed before the Acura ride builder ran. The dump proves a use-after-free while a render object still holds a pointer to a freed texture resource. The stale owners are tied to carIndex=17 render records and key SENTRA_SHADOWIG (0xEFF514E1). This is a resource-lifetime failure during the transition; the log does not implicate Acura geometry as the crash source.

No game file was changed by this investigation. A proposed Mustang-only alias for this key was discarded: the same key is also present in stock SENTRA and EVO8 archives, and the dump's two stale owners belong to the carIndex=17 render objects. Renaming the Mustang copy would not be a proven repair.

## Evidence from the latest run

Files in C:\Games\NFSU Graphics Menu Test\scripts:

- NFSUGraphicsMenu.log, last crash: ACCESS VIOLATION (read) EIP=0x0040F0F7, bad address=0xEEEEEF0A.
- Registers at the fault: ESI=0x0E094F34, EBP=0xEEEEEEEE.
- Speed.exe SHA-256: 35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F.
- In this executable, the faulting sequence is mov ebp,[esi] followed by mov eax,[ebp+0x1C]. The first load obtains the freed-memory sentinel 0xEEEEEEEE; the next instruction attempts to read 0xEEEEEF0A.
- The return address is 0x0056F41A, inside the render/resource traversal that calls this routine.
- ModelAssemblyProbe.log records two render objects at 0x04589E28 and 0x0D3F0758, both with carIndex=17. The dump shows the first object's key at 0x0458A2D8 (object+0x4B0) and its resource pointer at 0x0458A2DC (object+0x4B4). The second has the same fields at 0x0D3F0C08 and 0x0D3F0C0C. Both pointers still equal freed address 0x0E094F34; both keys are 0xEFF514E1.
- ModelAssemblyProbe.log records Acura selection key 0x30C5850D and preset key 0xE3685AA9 immediately before the crash.
- AddonPresentationFix.log records INTRO_ACURA_ALLOWED, but no INTRO_ACURA_RIDE or stock ride build for this attempt. AcuraRenderNullGuard.log is active, but has no null-wheel event for selected key 0x30C5850D. The crash is before Acura wheel/model repair code.

## Key inventory and limits

The byte key 0xEFF514E1 occurs in EVO8/TEXTURES.BIN, MUSTANG/TEXTURES.BIN, and SENTRA/TEXTURES.BIN (three key-table fields per archive). The Mustang geometry archive contains no reference to this key. That makes the Mustang copy suspicious, but not enough to establish causality; the current crash owners are the two render records above, not a Mustang render record.

Current files were not changed:

- Mustang TEXTURES.BIN: SHA-256 5397B124120AAE1D8E904669271AFB6C11A43A40821D703F8B5A2FF628F5A23C.
- Mustang GEOMETRY.BIN: SHA-256 0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC.
- Sentra TEXTURES.BIN: SHA-256 DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090.

The current probe records only numeric carIndex values, not model names. I have not verified which of the records in this last run corresponds to MUSTANG, so I cannot map its entries to the reported missing wheels, front lamps, grille, and engine. Those visual defects still need a Mustang-specific slot-to-model mapping before a data repair can be chosen.

## Next diagnostic/fix target

The freeing path is now located at executable VA 0x005654C0, where the game writes 0xEEEEEEEE into a block before continuing its heap free. ModelAssemblyProbe.cpp now hooks that exact five-byte instruction (expected bytes B8 EE EE EE EE) and tracks the constructor-created RenderInfo objects. Before the poison write, it logs FREE_WITH_LIVE_SENTRA_SHADOW if an owner with key 0xEFF514E1 still points into the block. The hook preserves registers/flags and replays the original fill instruction. This is passive tracing only; it does not suppress the free or clear owner pointers.

The build is artifacts/ModelAssemblyProbe.asi (SHA-256 CFB643CFAF64E5A03242630189B452CD283AED995FFF80EEEE16053C3714F41D). The prior probe is retained as artifacts/ModelAssemblyProbe.before-free-probe.asi (SHA-256 C4DBCF7970DC54D16A26B19793FC1F5C18B40B8429AEFB50C921D822EA08CFD8). Install-ModelAssemblyFreeProbe.ps1 checks Speed.exe SHA-256 and the old/new probe hashes and supports rollback. The new build is not installed because the Codex sandbox Windows identity is denied writes to C:\Games; do not treat the next run as already instrumented until the script reports INSTALL_OK.

After one run selecting custom Sentra and then the custom Acura, read ModelAssemblyProbe.log for FREE_WITH_LIVE_SENTRA_SHADOW and caller. Only then choose a lifetime repair. A blanket guard at 0x0040F0F7, changing Acura meshes, or renaming only Mustang's copy is not established by this evidence.

## Git index access

The main .git/index exists; the sandbox identity cannot create .git/index.lock because that directory is protected by the execution environment. Commit-ProjectChanges.ps1 uses the configured service Git directory with a temporary index under %TEMP%, commits only explicit paths, and leaves the main .git/index untouched.
