# TW2012 World Visibility Design

## Goal

Populate the already-working TW2012 Zone session with entities sourced from the supplied CN 2012 `9Data/Hero` tree, without changing the proven Login/WM/Character/Zone handoff or implementing combat/stat simulation.

## Source authority

The server data files stay authoritative and read-only:

- `Hero/MobInfo.shn` resolves server spawn names to client mob IDs.
- `Hero/MobRegen/*.txt` is the authoritative map mob-spawn layout.
- `Hero/World/NPC.txt` is the authoritative standing-NPC layout.

No new file format is introduced and no source file is rewritten.

## Runtime boundary

The existing path through `0x104B -> 0x104C -> 0x101C -> 0x101F -> 0x1020 -> 0x101D`, the 15 pre-`0x1802` frames, the exact 238-byte `0x1802`, and the client's `0x1803` response remain untouched. World visibility starts only after the client sends proven `NC_MAP_LOGINCOMPLETE_CMD` (`0x1803` wire).

## Components

### Data loading

Add a reusable `TW2012/Data` layer sufficient for this slice:

- SHN reader/decrypter for `MobInfo.shn`.
- World text parser compatible with `#Table`, `#ColumnType`, `#ColumnName`, `#Record`, and `#RecordIn` plus the real outer-tab padding used by the CN files.
- MobRegen/NPC typed records.
- `WorldSpawnCatalog` that resolves `MobIndex`/`MobName` to `MobInfo.shn` IDs and groups results by map.

Unresolved retail spawn names are recorded and skipped for presentation; they do not fail the whole data load.

### Visual spawn records

`WorldSpawnCatalog` produces presentation-only records containing:

- source name
- client mob ID
- map name
- x/y
- source direction
- NPC/mob kind

For initial MobRegen population, each `MobRegen` row is matched to its `MobRegenGroup` by `RegenIndex == GroupIndex` and expanded by `MobNum`. A zero-size group spawns at its center. Nonzero rectangles use deterministic centered placement for this first visibility slice; retail roaming/regen randomization is intentionally out of scope.

### Client protocol

Use PDB-recovered TW2012 BriefInfo layouts:

- normalized `NC_BRIEFINFO_REGENMOB_CMD = 0x0708`, 124-byte record
- normalized `NC_BRIEFINFO_MOB_CMD = 0x0709`, payload `mobnum:u8 + REGENMOB[?]`
- wire opcodes continue to use the existing `ComposeWireOpcode()` mapping.

`PROTO_NC_BRIEFINFO_REGENMOB_CMD` is encoded exactly at known offsets: handle u16 at 0, mode u8 at 2, mobid u16 at 3, `SHINE_COORD_TYPE` at 5 (x u32, y u32, dir u8), flagstate u8 at 14, opaque flag bytes through offset 91, and animation char[32] at 92. Unknown flag/animation state stays zero for the first runtime probe instead of inventing semantics.

Initial map population uses `NC_BRIEFINFO_MOB_CMD` batches. `NC_BRIEFINFO_REGENMOB_CMD` remains available for later real-time respawn use.

## Handles and batching

Entity handles are Zone-local 16-bit values allocated away from the player's handle and reserved values 0/0xFFFF. Initial batches are capped well below the u8 count and frame-size limits so one malformed entity cannot create an oversized frame.

## Logging and failure behavior

At Zone startup, log whether the Hero spawn catalog loaded and how many maps/entities/unresolved names it contains. If the catalog cannot load, Zone still starts and the proven login path remains available; only world population is disabled. After `0x1803`, log active map, resolved entity count, and each BriefInfo batch count.

## Out of scope

No attacks, AI, STR/DEX/INT/VIT, damage, drops, respawn timers, roaming, NPC menus, merchant transactions, quests, or `0x581B` behavior. The success criterion for this slice is strictly that entities sourced from the CN Hero files are consumed and presented to the client for the active map.