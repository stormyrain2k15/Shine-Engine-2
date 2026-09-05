# TW2012 Zone Main-Pipe Design

## Goal

Continue the proven TW2012 retail connection pipe from WorldManager character handoff (`NC_CHAR_LOGIN_ACK`, wire `0x1003`) into a standalone Zone process and reconstruct only the minimum evidence-backed sequence required to enter a map.

This phase deliberately follows the main connection pipe first. Character create/delete, unrelated gameplay systems, publisher certification, and anti-cheat integrations remain out of scope until the login-to-zone path is mapped and runtime-proven.

## Evidence and authority order

Use this order when evidence conflicts:

1. TW2012 retail client wire behavior and `tw-2012.exe`.
2. Original unmodified TW2012 `5ZoneServer2.exe` plus its matching 2012 PDB.
3. Original TW2012 WorldManager executable/PDB behavior at the Zone boundary.
4. Outspark internal USA-Develop test set: development client, no-XTrap WorldManager, matching Zone/PDB, Character and GameLog binaries.
5. 2011 production-era Zone/WorldManager evidence with real XTrap present.
6. 2008 WorldManager/Zone pair as the earliest clean Shine architecture control.
7. The code-caved TW2012 Zone only as a runtime/differential oracle; modifications made to bypass later security/certification are not protocol authority.

Do not invent packet IDs, payload fields, checksum counts, state transitions, S2S roles, or DB behavior when the supplied binaries/PDBs can establish them.

## Security and regional wrappers

Do not reproduce the later GR/web certification mechanism, external security-key validation, `Fiesta.dll` patch shim, or the code-cave itself. Those artifacts are useful only to identify and remove publisher/startup baggage from the protocol analysis.

Likewise, do not add XTrap or APEX simply because their packet names exist in shared headers/PDB type information. The Outspark USA-Develop Zone executable contains no active XTrap/APEX string/import evidence while its PDB still contains the shared XTrap/APEX command names. The matching WorldManager explicitly identifies itself as an APEX-inactive build and rejects APEX client packets. This proves that protocol-definition presence is not sufficient evidence of an active runtime dependency.

The Outspark development client uses OSK-specific login arguments (`-osk_store`, `-osk_server`, `-osk_token`), but OSK login is outside the Zone pipe. Its Zone-side behavior remains useful as a structural oracle.

## Cross-version evidence

The supplied Outspark internal set is a coherent USA-Develop family. GameLog, Character, and WorldManager were built within minutes of one another on 2010-10-25; the matching Zone is a 2010-10-28 USA-Develop build; the development client is a 2010-11-02 build. Their embedded paths identify the same internal USA development lineage.

The 2010 and 2012 Zone PDBs expose the same protocol department model. The wire opcode is composed as `(department << 10) | command`, which matches the already-proven TW2012 opcodes in the rewrite. Relevant departments are:

- `NC_MISC = 2`
- `NC_USER = 3`
- `NC_CHAR = 4`
- `NC_AVATAR = 5`
- `NC_MAP = 6`

This independently explains existing working wire values such as `0x0807` (`NC_MISC_SEED_ACK`), `0x1001` (`NC_CHAR_LOGIN_REQ`), and `0x1401` (`NC_AVATAR_CREATE_REQ`).

## Client-to-Zone wire contracts

### Seed handshake

Both 2010 and 2012 define:

- `NC_MISC_SEED_REQ`: command 6 in `NC_MISC`, wire `0x0806`; no typed payload is present, so Z1 treats it as an empty request unless the TW2012 retail capture proves otherwise.
- `NC_MISC_SEED_ACK`: command 7 in `NC_MISC`, wire `0x0807`; payload is exactly one little-endian `uint16 seed` (2 bytes).

The original Zone exposes `ShinePlayer::sp_NC_MISC_SEED_REQ` and `ClientSession::Send_NC_MISC_SEED_ACK`, establishing request then ACK direction for the Zone connection.

### Map login request

`NC_MAP_LOGIN_REQ` is command 1 in `NC_MAP`, wire `0x1801`.

The TW2012 PDB defines `PROTO_NC_MAP_LOGIN_REQ` as exactly 978 bytes:

```text
offset  size  field
0x0000    18  chardata : PROTO_NC_CHAR_ZONE_CHARDATA_REQ
0x0012   960  checksum : Name8[30]
TOTAL    978
```

`PROTO_NC_CHAR_ZONE_CHARDATA_REQ` is exactly 18 bytes:

```text
offset  size  field
0x0000     2  wldmanhandle : uint16
0x0002    16  charid       : Name4
TOTAL     18
```

`Name4` is 16 bytes and `Name8` is 32 bytes in the matching PDB type system.

The 2010 USA-Develop Zone uses the same 18-byte `chardata` prefix but a 25-element checksum array, making its `PROTO_NC_MAP_LOGIN_REQ` 818 bytes (`18 + 25*32`). TW2012 expands only the checksum list to 30 entries (`18 + 30*32 = 978`). Therefore the 2010 build is a structural oracle, but TW2012's 30-entry/978-byte request is authoritative.

### Map login ACK

`NC_MAP_LOGIN_ACK` is command 2 in `NC_MAP`, wire `0x1802`.

Both the 2010 and 2012 PDBs define the payload type `PROTO_NC_CHAR_MAPLOGIN_ACK` as exactly 238 bytes:

```text
offset  size  field
0x0000     2  charhandle : uint16
0x0002   228  param      : CHAR_PARAMETER_DATA
0x00E6     8  logincoord : SHINE_XY_TYPE
TOTAL     238
```

`CHAR_PARAMETER_DATA` is 228 bytes in both compared PDBs and `SHINE_XY_TYPE` is 8 bytes.

Z1 does not synthesize this ACK. It becomes a later checkpoint only after the prerequisite WM/Zone character-data path is reconstructed and the fields can be populated from authoritative state.

### Map login complete

`NC_MAP_LOGINCOMPLETE_CMD` is command 3 in `NC_MAP`, wire `0x1803`.

TW2012 defines `PROTO_NC_MAP_LOGINCOMPLETE_CMD` as exactly 32 bytes containing one `Name8 checksumDoorBlock` field. The older 2010 PDB does not expose an equivalent typed payload, so the 32-byte TW2012 contract is target-specific and authoritative.

### Map login failure

`NC_MAP_LOGINFAIL_ACK` is command 4 in `NC_MAP`, wire `0x1804`.

Both compared PDBs define `PROTO_NC_MAP_LOGINFAIL_ACK` as exactly 3 bytes:

```text
offset  size  field
0x0000     2  err                 : uint16
0x0002     1  nWrongDataFileIndex : uint8
TOTAL      3
```

Do not invent error values until they are recovered from TW2012 executable semantics or observed wire behavior.

## Zone-to-WorldManager character identity path

The Zone PDB exposes `WorldManagerSession` handlers and the WorldManager executable exposes `fc_NC_CHAR_ZONE_CHARDATA_REQ`, establishing a real S2S Zone/WM path rather than a client-only Zone login.

The shared character commands are stable across 2010 and 2012:

- `NC_CHAR_ZONE_CHARDATA_REQ`: command 28, wire `0x101C`
- `NC_CHAR_ZONE_CHARDATA_ACK`: command 29, wire `0x101D`
- `NC_CHAR_ZONE_CHARDATAFAIL_ACK`: command 30, wire `0x101E`

The request payload is the same 18-byte `PROTO_NC_CHAR_ZONE_CHARDATA_REQ` embedded at the front of the client `0x1801` request. TW2012 defines the `NC_CHAR_ZONE_CHARDATA_ACK` payload as exactly the 2-byte `wldmanhandle`.

WorldManager's old diagnostic strings show that handling `NC_CHAR_ZONE_CHARDATA_REQ` is followed by a fanout of `NC_CHAR_ZONE_*` state toward Zone (link-from, item, UI state, charged buff, character title, chest/equipment/inventory and other state depending on build). Do not implement the entire fanout up front; add only the state required by the next observed client/Zone transition.

`NC_CHAR_LOGIN_DB` is command 54 in `NC_CHAR`, wire `0x1036`, in both 2010 and 2012. The original TW2012 WorldManager has already shown `0x1036` during Zone preparation, but its exact payload/ordering is not yet pinned. Treat it as a named known opcode with pending semantics, not as permission to guess a packet body.

## Runtime architecture

Introduce a fourth standalone TW2012 executable:

```text
TW client
   |
   v
ShineTw2012Login
   |
   v
ShineTw2012WorldManager :9110
   |
   +---- S2S ----> ShineTw2012CharacterService :9100
   |
   +<--- S2S ----- ShineTw2012Zone
                      |
                      +---- client listener :9120
```

The original Zone's `WorldManagerSession::wms_NC_MISC_S2SCONNECTION_RDY` naming is consistent with Zone making the outbound connection to a WorldManager listener and receiving `NC_MISC_S2SCONNECTION_RDY` before sending the existing S2S request/ACK sequence. This direction must be verified against the original binaries/runtime before the WM listener is modified to multiplex player and Zone S2S sessions.

Zone also has historical Character/GameDB and GameLog sessions, but those connections are not added merely because they exist. Add them only when the main map-login path proves they are required for the next transition.

## Checkpoint sequence

### Z1 — Zone listener and seed boundary

Create `ShineTw2012Zone` with a configurable player bind address/port, defaulting to `127.0.0.1:9120`. Accept the client connection produced by the already-proven WM `0x1003` handoff.

Implement only the proven Zone seed contract: accept an empty `0x0806`, generate a valid XOR499 position, send `0x0807` with the two-byte seed, switch the inbound frame stream to that seed, and trace raw/decrypted traffic with the same diagnostics used by Login/WorldManager.

Z1 success is runtime evidence that the retail TW2012 client connects to Zone, completes the seed exchange, and sends the next decrypted request. The expected next request from binary evidence is `0x1801`, but the runtime trace is the acceptance criterion.

### Z2 — Parse TW2012 map-login identity/checksum request

Add an exact 978-byte parser for `0x1801` and expose/log, without modifying, the 18-byte `chardata` prefix and 30 `Name8` checksum entries. Tests lock every size and offset recovered from the 2012 PDB.

Z2 success is a real TW2012 client request parsed as `wldmanhandle + charid + checksum[30]` with no guessed padding or truncation.

### Z3 — Zone/WorldManager S2S identity bridge

Establish the original-direction Zone-to-WM S2S session using the already-recovered `0x0801/0x0802/0x0803` handshake and heartbeat behavior. Forward the 18-byte identity from client `0x1801` as `0x101C` and implement only the proven `0x101D`/`0x101E` response boundary.

Z3 success means the selected player's map-login identity is correlated across the client and WM sessions by the original `wldmanhandle`/`charid` contract.

### Z4 — Character-state preparation and map-login ACK

Recover the minimal WM-to-Zone state sequence, including the observed role and exact ordering of `0x1036`, required before Zone can construct the 238-byte `0x1802` payload. Do not bulk-port every `NC_CHAR_ZONE_*` command.

Z4 success means the retail client accepts `0x1802` and advances to the next request/state.

### Z5 — Map-login complete

Parse the TW2012 32-byte `0x1803` `checksumDoorBlock` payload and reproduce only the map-entry completion behavior required to transition the player into the map.

Z5 success means the client is visibly in the selected map and remains connected without synthetic unrelated gameplay packets.

## Protocol implementation boundaries

Add Zone-specific codecs to `ShineProtocol` rather than embedding byte offsets in socket handlers. The Zone executable owns sockets/session lifecycle only. WorldManager changes for Zone S2S stay in a focused Zone-session bridge rather than being mixed into the existing client handler or CharacterService client.

Use the current `TW2012InboundFrameStream`, `XorCipher`, `FrameCodec`, tracing helpers, and existing S2S codec wherever the recovered Zone behavior is identical. Do not duplicate those implementations in Zone.

## Testing strategy

Use red-green TDD for every recovered wire contract.

Portable tests must lock at least:

- opcode composition for `0x0806`, `0x0807`, `0x1801`, `0x1802`, `0x1803`, `0x1804`, `0x101C`, `0x101D`, `0x101E`, and known `0x1036` naming;
- empty seed request and 2-byte seed ACK;
- TW2012 `0x1801` exact payload size 978 and offsets 0/18;
- `PROTO_NC_CHAR_ZONE_CHARDATA_REQ` exact size 18;
- `PROTO_NC_CHAR_MAPLOGIN_ACK` exact size 238 and offsets 0/2/230;
- TW2012 `0x1803` exact payload size 32;
- `0x1804` exact payload size 3 and fields;
- rejection of the 2010 818-byte map-login request as a TW2012 payload.

Runtime completion is always a separate gate. Passing unit/CI tests proves the encoded contract, not that the retail client accepted it.

## Diagnostics

Zone traces must distinguish:

- TCP accept/disconnect;
- raw client bytes;
- decrypted opcode and payload length;
- seed state;
- map-login identity (`wldmanhandle`, `charid`) without treating checksum bytes as text;
- Zone/WM S2S direction and semantic packet name;
- protocol rejection reason;
- the exact checkpoint reached before disconnect.

Do not interpret a client crash/report packet as normal map-entry traffic without corroborating binary or runtime evidence.

## Packaging

Each runtime checkpoint Windows artifact includes the existing TW2012 services plus `ShineTw2012Zone.exe`, the Zone config, and a checkpoint runbook. Z1 is intentionally not a complete Zone server; its artifact is a diagnostic/runtime milestone for the next leg of the main connection pipe.

## Non-goals

For this phase do not implement:

- GR/web certification or security-key checks;
- the historical code cave or `Fiesta.dll` patching;
- XTrap/APEX integration unless the actual TW2012 retail client demonstrably blocks the target pipe on such a packet;
- OSK login behavior;
- character create/delete/rename;
- auction, guild, quest, combat, NPC, inventory gameplay semantics beyond the minimum state proven necessary for map entry;
- broad Character/GameLog/Zone DB support before the pipe requires it.

The governing rule is to follow the next proven packet in the main connection path and stop at each newly exposed boundary rather than guessing ahead.