# TW2012 Z2 — Exact MAP_LOGIN Request Boundary

Z2 begins from the runtime-confirmed Z1a path:

```text
Login -> WorldManager -> Character -> 0x1001 -> 0x1003 -> Zone :9120
Zone -> client 0x0807 proactive seed
client -> Zone encrypted 0x1801 NC_MAP_LOGIN_REQ
```

This checkpoint parses the exact retail TW2012 `NC_MAP_LOGIN_REQ` layout. It deliberately does not fabricate `NC_MAP_LOGIN_ACK`, character state, or map entry.

## Retail runtime proof

Z1a was confirmed with the Sweet Alliance/TW2012 retail client:

```text
[tw2012-zone] player connected; sending SEED_ACK
[tw2012-zone] SERVER TX opcode=0x0807 payload=2 raw=04-07-08-FF-00
[tw2012-zone] SEED_ACK sent xor_position=255; awaiting encrypted request
[tw2012-zone] CLIENT RX raw bytes=983 raw=...
[tw2012-zone] CLIENT REQ opcode=0x1801 payload=978
[tw2012-zone] player opcode=0x1801 payload=978
```

The decrypted payload began with:

```text
00-00-4C-69-7A-7A-69-65-42-6F-72-64-65-6E-00-00-00-00-...
```

which resolves to `wldmanhandle=0` and 16-byte `charid="LizzieBorden"` followed by a 960-byte checksum block.

## Exact request layout

The untouched 2012 CN Zone PDB identifies `PROTO_NC_MAP_LOGIN_REQ` as exactly `0x03D2` / 978 bytes:

```text
offset  size  field
0x000   2     wldmanhandle, uint16 LE
0x002   16    charid[16]
0x012   960   checksum[960]
---------------------------
total   978
```

The same PDB identifies the first 18 bytes as the layout used by `PROTO_NC_CHAR_ZONE_CHARDATA_REQ`:

```text
uint16 wldmanhandle
char   charid[16]
```

The untouched CN MAP_LOGIN handler copies those 18 bytes into its character-data request to WorldManager. The 960-byte checksum is handled separately as 30 entries of 32 bytes each.

## Checksum policy

Shine preserves the checksum block but does not enforce the legacy integrity gate.

This is intentional. The checksum is separate from the `wldmanhandle + charid` character-data correlation used by the main connection pipe. Z2 records its presence and exact size without cloning the old validator.

## Expected Z2 trace

Run Login, Character Service, WorldManager, and Zone, then enter the same character through the retail client.

Expected Zone output includes:

```text
[tw2012-zone-build] Z2-map-login-request
[tw2012-zone] player connected; sending SEED_ACK
[tw2012-zone] SERVER TX opcode=0x0807 payload=2 raw=04-07-08-XX-XX
[tw2012-zone] SEED_ACK sent xor_position=...; awaiting encrypted request
[tw2012-zone] CLIENT REQ opcode=0x1801 payload=978
[tw2012-zone] MAP_LOGIN_REQ wldmanhandle=0 charid=LizzieBorden checksum_bytes=960 checksum_policy=ignored
[tw2012-zone] MAP_LOGIN_REQ parsed; Z2 boundary reached; awaiting reconstructed WM/Zone character-data path; no MAP_LOGIN_ACK emitted
```

The client is expected to disconnect because Z2 deliberately sends no MAP_LOGIN response.

## Next boundary

The next main-pipe work is not a guessed client ACK. It is reconstruction of the original WM/Zone character-data preparation and stream.

Known evidence to recover/lock includes:

- client `0x1001` character selection;
- WM/Character `0x1413` / `0x1414` relationship;
- WM -> Zone preparation including observed `0x1036`;
- Zone -> WM `NC_CHAR_ZONE_CHARDATA_REQ`, 18-byte `{wldmanhandle,charid[16]}` contract;
- Zone WM-session character state commands (`BASE`, `SHAPE`, item/quest/etc. streams);
- final `NC_CHAR_ZONE_CHARDATA_ACK`, whose PDB payload is only the 2-byte `wldmanhandle` completion marker;
- only after the required state is present, the real client `0x1802 NC_MAP_LOGIN_ACK` payload.

Do not invent the 240-byte MAP_LOGIN ACK or fake the character-data stream merely to force the client forward.
