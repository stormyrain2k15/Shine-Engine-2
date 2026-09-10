# TW2012 Client Login Reconstruction Design

## Goal

Reconstruct the first runnable Sweet Alliance client slice under the recovered `Client/ShMain` source home without changing server-side implementation or forcing a renderer SDK decision into client architecture.

## Evidence and ownership rules

- TW / Sweet Alliance 2012 runtime, captures, resources, and wire behavior are authoritative for target behavior.
- Later Fiesta PDBs may recover source paths, filenames, symbols, class names, layouts, and dependency boundaries, but do not override TW behavior.
- The recovered US client PDB proves `Client/ShMain` as the client source root and `Client/ShMain/servercode/1SharedCode` as a shared-code include root.
- PDB-backed first-pipe source files include `accountframework.cpp/.h`, `accountframenet.cpp`, `accountframeinitterminate.cpp`, `netmgr.cpp/.h`, `loginworldnetframework.cpp/.h`, `worldselectwin.cpp/.h`, `zoneloginnetframework.cpp/.h`, `charselectnet.cpp`, `charcreatenet.cpp`, `waitloadingnet.cpp`, `gameframenet.cpp`, `mainapp.cpp/.h`, and `mainappproc.cpp`.
- PDB-backed `AccountFrameWork` network symbols include `NcMiscSeedReq`, `NcUserVersionReq`, `NcUserXtrapReq`, `NcUserLoginReq`, `NcUserWorldStatusReq`, `NcUserWorldSelectReq`, `TryUserLogin`, `On_NC_MISC_SEED_ACK`, `On_NC_USER_CLIENT_RIGHTVERSION_CHECK_ACK`, `On_NC_USER_XTRAP_ACK`, `On_NC_USER_LOGIN_ACK`, `On_NC_USER_LOGINFAIL_ACK`, `On_NC_USER_WORLD_STATUS_ACK`, and `On_NC_USER_WORLDSELECT_ACK`.
- PDB-backed `LoginWorldNetFrameWork` symbols include `NcMiscSeedReq`, `NcUserLoginWorldReq`, `OnConnectWorldMgr`, `On_NC_MISC_SEED_ACK`, `On_NC_USER_LOGINWORLD_ACK`, and `On_NC_USER_LOGINWORLDFAIL_ACK`.
- PDB-backed `ZoneLoginNetFrameWork` symbols include `NcMiscSeedReq`, `NcMapLoginReq`, `NcMapLoginCompleteCmd`, `OnTryConnectToZone`, `On_NC_MISC_SEED_ACK`, and `On_NC_MAP_LOGIN_ACK`.

## Concurrent server work boundary

Another worker/chat is finalizing server-side source concurrently. This client reconstruction must not modify `Server/**`, `src/TW2012/Login/**`, `src/TW2012/WorldManager/**`, `src/TW2012/CharacterService/**`, `src/TW2012/GameLogService/**`, or `src/TW2012/Zone/**` during this slice.

Existing `src/Protocol/**` definitions are read-only inputs. Client-specific encode/decode glue belongs in `Client/ShMain` until both workstreams are ready for deliberate integration.

## First executable slice

The first testable client milestone is the Login service path through a parsed WorldManager transfer endpoint:

`connect Login -> seed -> version -> XTrap -> login -> world list -> world select -> transfer endpoint ready`

It deliberately stops before WorldManager socket handoff. That next step belongs to `LoginWorldNetFrameWork` and will be implemented as the following client slice.

## Architecture

`AccountFrameWork` owns the initial login state machine because the client PDB places the initial seed/version/XTrap/login/world-select handlers there. Network-specific methods remain implemented in `accountframenet.cpp`, while general state and parsing remain in `accountframework.cpp`. Initialization/termination methods belong in `accountframeinitterminate.cpp` when needed.

The client consumes the existing Shine frame format, TW2012 opcode constants, and XOR table as protocol truth. Incoming Login-server frames are accumulated and decoded with the existing frame codec. The first seed ACK is plaintext and establishes the XOR position used to encrypt subsequent client-to-server frames, matching the current proven server receive path.

`AccountFrameWork` exposes the parsed world list and the selected `WorldTransfer` value (status, host, port, 64-byte validation block). Rendering, windows, Gamebryo, and character creation are intentionally absent from this slice.

## Build isolation

`Client/ShMain` gets its own `CMakeLists.txt`. It compiles a small client core plus only the protocol source files needed by this slice. It does not require editing the root `Shine/CMakeLists.txt`, which avoids collisions with concurrent server work.

Tests live under `Client/ShMain/tests` and run on Linux or Windows. A Windows `Fiesta` executable target can be added after the login core is green, using the same source files and original `MainApp` ownership.

## State machine

States:

- `Disconnected`
- `AwaitingSeed`
- `AwaitingVersionAck`
- `AwaitingXTrapAck`
- `ReadyForLogin`
- `AwaitingLoginAck`
- `WorldSelect`
- `AwaitingWorldSelectAck`
- `WorldTransferReady`
- `Failed`

Transitions are driven only by the expected TW opcode for the current state. Unexpected/malformed packets move the client to `Failed` with a diagnostic string rather than silently inventing recovery behavior.

## Packet contracts in this slice

- Seed ACK: two-byte little-endian XOR position, range `0..498`.
- Version request: TW2012 `kVersionRequest` opcode. Payload remains caller-provided/configurable until the exact SA payload is recovered; an empty payload is valid for the reconstruction harness because the proven Login server dispatches on opcode.
- XTrap request: TW2012 `kXTrapRequest` opcode. Payload is caller-provided/configurable for the same reason.
- TW login request: exactly 100 bytes: username 36, serial 36, UID 20, SID 8, each zero-padded fixed-width ASCII.
- Login ACK/world status ACK: count byte followed by repeated `{id:1, name:16, status:1}` records.
- World select request: one-byte world id.
- World select ACK: `{status:1, host:16, port:u16le, validation:64}`.

## Testing

Tests must prove:

1. A valid seed ACK initializes TX XOR and emits an encrypted version request.
2. Version acceptance emits an encrypted XTrap request.
3. XTrap acceptance reaches `ReadyForLogin`.
4. `TryUserLogin` emits a decryptable 100-byte TW login request with exact field widths.
5. Login ACK parses the world list and enters `WorldSelect`.
6. World status ACK refreshes the list without changing ownership.
7. `WorldSelectOk` emits a one-byte world-select request.
8. World-select ACK parses status/host/port/64-byte validation and enters `WorldTransferReady`.
9. Malformed packet sizes fail deterministically.

## Non-goals

- No Gamebryo code or SDK integration.
- No evaluation/license bypass work.
- No login-server behavior changes.
- No character-select, character-create, Zone login, movement, UI rendering, or SHN scene loading in this slice.
- No invented modern source-tree restructuring.
