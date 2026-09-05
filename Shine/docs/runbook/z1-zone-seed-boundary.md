# TW2012 Z1a — Proactive Zone Seed Runtime Check

Z1a follows the runtime-confirmed C4 path one boundary farther:

```text
Login -> WorldManager -> Character -> 0x1001 -> 0x1003 -> Zone :9120
```

This build intentionally stops after the real Zone transport seed and first decrypted client request. It does **not** fake `NC_MAP_LOGIN_ACK`, Zone character state, or map entry.

## Why Z1a exists

The first Z1 runtime on the TW2012 / Sweet Alliance retail client proved:

```text
WorldManager -> client 0x1003 CHAR_LOGIN_ACK, zone 127.0.0.1:9120
client connects to Zone :9120
Zone waits for plaintext 0x0806
client sends zero bytes and disconnects
```

That is direct TW retail evidence that the client does not initiate the Zone seed exchange with plaintext `0x0806` on this handoff. Z1a therefore changes only that transport boundary: Zone now sends `0x0807` immediately after accept, matching the already-proven Login/WorldManager transport pattern, then begins XOR499 receive processing.

## Evidence hierarchy

- TW2012 retail runtime is authoritative when it directly contradicts an inference.
- Untouched 2012 CN Zone (`Z00-orig.zip`) remains the closest semantic oracle.
- Code-caved CN Zone (`Zone.zip`) is differential/runtime corroboration only.
- Outspark 2010 USA-Develop binaries are structural corroboration only.

The CN `sp_NC_MISC_SEED_REQ` handler remains useful evidence that `0x0807` carries a 16-bit XOR position, but the first TW runtime showed that treating it as a required player->Zone `0x0806` request at this socket boundary was the wrong interpretation.

## Z1a transport sequence

```text
client -> Zone  TCP connect to :9120
Zone   -> client 0x0807 NC_MISC_SEED_ACK, uint16 LE XOR499 position
client -> Zone  subsequent framed body uses XOR499 from that position
client -> Zone  next decrypted request is captured exactly as sent
```

`0x1801 NC_MAP_LOGIN_REQ` remains the expected MAP-family candidate from the CN evidence, but Z1a does not require it. Whatever TW actually decrypts to is the next authority.

## Package contents

- `ShineTw2012Login.exe`
- `ShineTw2012WorldManager.exe`
- `ShineTw2012CharacterService.exe`
- `ShineTw2012Zone.exe`
- `tw2012-login.toml`
- `tw2012-worldmanager.toml`
- `tw2012-character.toml`
- `tw2012-zone.toml`
- service start scripts
- this runbook

## Run

1. Start Login.
2. Start Character Service.
3. Start WorldManager.
4. Start Zone.
5. Launch the TW2012 / Sweet Alliance retail client and log in normally.
6. Select a character.

WorldManager should still reach:

```text
[tw2012-wm] CLIENT REQ opcode=0x1001 payload=1
[tw2012-wm] CHAR_LOGIN_REQ slot=... charNo=...
[tw2012-wm] SERVER TX opcode=0x1003 payload=18 raw=...
[tw2012-wm] CHAR_LOGIN_ACK sent ... zone=127.0.0.1:9120 ...
[tw2012-wm] player disconnected
```

The next useful evidence is on the Zone console.

## Z1a expected Zone trace

```text
[tw2012-zone-build] Z1a-zone-proactive-seed
[tw2012-zone] accepting TW2012 zone player connections on 127.0.0.1:9120
[tw2012-zone] player connected; sending SEED_ACK
[tw2012-zone] SERVER TX opcode=0x0807 payload=2 raw=04-07-08-XX-XX
[tw2012-zone] SEED_ACK sent xor_position=...; awaiting encrypted request
[tw2012-zone] CLIENT RX raw bytes=... raw=...
[tw2012-zone] CLIENT REQ opcode=0x.... payload=...
[tw2012-zone] CLIENT REQ plaintext=...
```

If the first decrypted opcode is `0x1801`, the logger also prints:

```text
[tw2012-zone] MAP_LOGIN_REQ observed payload=...; proactive-seed boundary reached; no MAP_LOGIN_ACK emitted
```

## What each outcome means

### Client connects, receives `0x0807`, then sends encrypted bytes

The proactive seed correction is runtime-confirmed. Preserve the first decrypted opcode and payload exactly; that packet becomes the next implementation boundary.

### Client connects, `0x0807` is sent, then disconnects without sending bytes

The next blocker is still before the first Zone request. Preserve the exact `SERVER TX 0x0807` raw bytes and the Zone disconnect. Do not guess a MAP_LOGIN response.

### Client sends bytes but XOR/frame decode fails

Preserve every Zone `CLIENT RX raw`, `SERVER TX`, and protocol-error line. The next investigation is seed position/cipher framing, not MAP_LOGIN layout.

### A decrypted opcode other than `0x1801` arrives

That is useful TW evidence. Do not force the CN expectation. Preserve opcode, payload length, plaintext, and raw bytes.

### `0x1801` arrives

The reconstructed Zone transport has reached the real MAP_LOGIN boundary. It is still expected not to enter the map because Z1a deliberately sends no MAP_LOGIN ACK.

## What not to debug in Z1a

Do not divert into character create/delete/rename, full WM->Zone preparation, character-data restoration, GR/web certification, the code-cave shim, XTrap/APEX/OSK, or gameplay state. The only question for this build is what the retail client does after Zone proactively supplies its seed.
