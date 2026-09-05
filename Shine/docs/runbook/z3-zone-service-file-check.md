# TW2012 Z3 — Zone service + SHN file check

## Scope

This package advances the main Sweet Alliance pipe from the confirmed Z2 MAP_LOGIN request into the server-side Zone handoff path.

It intentionally stops before fabricating BASE/SHAPE character state or MAP_LOGIN_ACK. Runtime evidence must determine that next boundary.

## What Z3 adds

- WorldManager internal Zone S2S listener on `127.0.0.1:9115` (service 5).
- Zone identifies as service 6 and performs the standard `0801 RDY -> 0802 REQ -> 0803 ACK` handshake.
- WorldManager preserves the selected 16-byte character ID separately from SQL `charNo`.
- WorldManager assigns runtime user/character registration numbers; these are not SQL character numbers.
- Zone MAP_LOGIN enforces the required 960-byte SHN file check instead of ignoring it.
- SHN check uses 30 files, decrypts bytes `0x24..total`, then MD5s the complete decrypted in-memory file and compares lowercase 32-byte hashes in file-check order.
- After a valid file check, reconstructed Zone sends `0x104B`, consumes `0x104C`, then sends `0x101C`.
- Character Service preserves and logs unknown authenticated server-6 packets from a real CN/Moe Promise Zone instead of immediately closing the S2S socket.

## Configuration

WorldManager:

```toml
zone_service_bind_address = "127.0.0.1"
zone_service_port = 9115
```

Zone:

```toml
world_manager_host = "127.0.0.1"
world_manager_port = 9115
world_id = 0
zone_id = 0
shn_data_root = "../9Data/Hero"
```

`shn_data_root` must point to the server-side Sweet Alliance SHNs corresponding to the client ResourceSystem. The package does not include those game-data files.

## Attempt A — reconstructed Shine Zone

Start Login, Character, WorldManager, and Zone, then log in and select a character.

Useful Zone evidence:

```text
MAP_LOGIN_REQ ... checksum_bytes=960
MAP_LOGIN file check PASS files=30
WMS 0x104B NC_CHAR_REGISTNUMBER_REQ ...
WMS 0x104C NC_CHAR_REGISTNUMBER_ACK userReg=... charReg=...
WMS 0x101C NC_CHAR_ZONE_CHARDATA_REQ sent ...
Z3 boundary reached ... MAP_LOGIN_ACK not emitted
```

If the configured SHN set differs, Z3 should instead report the first exact mismatch:

```text
MAP_LOGIN file check MISMATCH index=N file=... client=... server=...
```

Missing, unreadable, malformed, wrong-length, or non-hex checksum data fails closed. Z3 does not invent the `0x1804` regional error code before it is pinned.

Useful WorldManager evidence:

```text
accepting TW2012 Zone S2S connections on 127.0.0.1:9115 service=5
Zone S2S authenticated server=6 world=0 zone=0
NC_CHAR_REGISTNUMBER_ACK account=... charNo=... userReg=... charReg=...
NC_CHAR_ZONE_CHARDATA_REQ accepted ...
Z3 character-data boundary reached; BASE/SHAPE not fabricated
```

## Attempt B — real 2012 CN/Moe Promise Zone interoperability probe

Run Shine Character + Shine WorldManager, then start the real CN Zone against them.

The CN Zone is expected to connect separately to:

- Character `:9100`, service 2
- GameLog `:9101`, service 3
- WMS `:9115`, service 5
- Zone-to-Zone listener `:12000`

This Z3 WorldManager should remove the previous `WMS Socket cut` failure by accepting the `:9115` service-6 connection.

For direct Character traffic from the real Zone, unknown post-auth packets are deliberately captured rather than rejected. Look for:

```text
[tw2012-char] ZONE RX server=6 opcode=0x.... payload=... raw=...
[tw2012-char] ZONE RX plaintext=...
```

Send those lines back verbatim. They identify what the real Zone carries on the direct Zone-to-Character pipe and prevent us from guessing whether that traffic overlaps the WMS character-data route.

## Boundary

Z3 does not claim in-map completion. The intended evidence boundary is:

```text
validated MAP_LOGIN file parity
-> 104B registration request
-> 104C registration ACK
-> 101C character-data request
```

The next patch should be based on the actual packets seen after `101C` and/or the real CN Zone's direct Character packet capture.
