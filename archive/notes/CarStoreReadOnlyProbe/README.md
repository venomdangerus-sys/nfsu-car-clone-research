# NFSU1 passive car-catalog logger (separate ASI)

This is a standalone ASI plugin, separate from `NFSUGraphicsMenu.asi` and all nitro/shader menu modules. It is already built and placed at `C:\Games\NFSU Graphics Menu Test\scripts\CarStoreReadOnlyProbe.asi`. The game folder already has `dinput8.dll` and ASI plugins under `scripts`, so the existing loader should load this file on the next launch.

## What it reads and reports

- `CarTypeInfo` at global VA `0x734588`, using record stride `0xC90`; logs the bounded ASCII model key, model hash `+0xD0`, self-index `+0xC50`, racer flag byte `+0xC54`, raw filter field `+0xC58`, and catalog key `+0xC5C`.
- Front-end `CarStore` at `0x75AC60`, exactly 20 rows of `0x348` bytes, plus the adjacent count DWORD at `0x75EE00`. The count never increases the read length. For each row it maps the model hash at `+0x08` to a `CarTypeInfo` name and index, and prints raw fields `+0x338`, `+0x340`, `+0x344` without guessing their meanings.
- Summary counts: physical row capacity, reported count DWORD, occupied/empty hashes, matched/unmatched rows, unique matched models, duplicate rows, and matched racer rows (`+0xC54 == 0`).
- Current front-end selection key at `0x758C28` and raw selection mode at `0x777B4C`, polled every 100 ms. A changed key is mapped to a model by matching it to FE CarStore row `+0x344`; each change is written as a `UI_SELECTION` event.

It does not scan general process memory, so shader and model texture heaps are excluded. It does not hook functions, patch code, write game memory, change menus, set breakpoints, or suspend the game. It checks the exact game path, executable size, SHA-256, PE entry point, and image base before reading.

The FE store is a 20-row catalog in the inspected build. The count is a snapshot of entries in that front-end store, not the number of player-owned custom builds. Duplicate store rows would show repeated model hashes, but two customized builds of the same NEON may be held in profile/preset data elsewhere. The selection key is confirmed in the inspected executable: the front-end car-list code stores the selected node's `+0x738` value at `0x758C28`, and scroll handling updates that global from the newly selected node. The logger maps this key back through CarStore `+0x344` and the model hash at `+0x08`. Performance fields such as acceleration, top speed, and handling have not been assigned verified offsets; the raw `CarTypeInfo` snapshot remains available for follow-up reverse engineering.

## Run and output

Launch the game normally. The ASI loader starts the logger automatically. It takes an initial snapshot once the structures are readable and polls every 100 ms. Selection changes appear as timestamped `UI_SELECTION` lines; catalog snapshots are written only when catalog bytes remain changed across two consecutive polls. Browse the Garage/car selection and Quick Race screens to capture each selection.

Log and binary snapshots are written to:

```text
C:\Users\PUBLIC_PROFILE\Documents\Codex\_nfs_research\CarStoreReadOnlyProbe\logs\
```

`CatalogReadOnly.log` lists model names, indexes, hashes, raw flags, every FE store row, the computed occupancy summary, and each detected `UI_SELECTION` change. Find those lines to review your browsing sequence. `snapshots` contains bounded raw captures. To disable the logger, remove only `CarStoreReadOnlyProbe.asi` from the game's `scripts` folder.

## Build source

The source and build command are included. A portable 32-bit MinGW-w64 toolchain is kept under `toolchain`; the downloaded archive was SHA-256 verified against the release checksum. Run `build-mingw.cmd` to rebuild. No Visual Studio/MSVC is used.

This is an observer, not a car-limit patch: it cannot add slots or make extra cars appear.
