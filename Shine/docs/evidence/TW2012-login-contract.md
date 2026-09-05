# TW2012 Sweet Alliance Login Wire Contract — Milestone 1

This file records only the compatibility facts needed to take the untouched TW2012 Sweet Alliance client from a Login TCP connection to the normal server/world-selection screen.

The primary implementation oracle is the recovered C# Login emulator that was used as a working TW compatibility harness. It is not treated as an internal architecture template. The retail TW2012 client remains the final acceptance oracle.

## Packet type representation

The emulator's `USER`/`MISC` enums are **normalized packet identifiers**, not raw on-wire opcodes. `Fiesta.Networking.Packets.OutPacket.WriteHeader()` converts a normalized identifier with:

```text
wire = ((normalized >> 8) << 10) + (normalized & 0xFF)
```

`Fiesta.Networking.Packets.InPacket.ReadType()` performs the inverse mapping. For example:

```text
normalized USER.TW_LOGIN_REQ = 0x033D
wire opcode                  = 0x0C3D
```

The on-wire opcode is a little-endian 16-bit value.

## Frame format

Cross-check: the near-period Zepheus implementation independently uses the same framing and opcode packing.

### Short frame

```text
u8  length        # number of bytes after this prefix: opcode + payload
u16 opcode_le
... payload
```

Total TCP bytes = `1 + length`.

### Extended frame

```text
u8  zero          # 0x00 marks extended length
u16 length_le     # number of bytes after the three-byte prefix
u16 opcode_le
... payload
```

Total TCP bytes = `3 + length`.

`length` therefore includes the two opcode bytes but excludes the length prefix itself.

Evidence:
- `Fiesta.Networking.Packets.OutPacket.WriteHeader()` writes the prefix and then the packed opcode.
- `Fiesta.Networking.Packets.InPacket.ReadLength()` recognizes `0x00` plus a little-endian `UInt16` extended length.
- Zepheus `Networking.Client.EndReceive()` consumes `length + HeaderLength` bytes and decrypts exactly `length` bytes after the prefix.
- Zepheus `Packet.ToArray()` emits the same short/extended layout.

## XOR direction and state

The working TW emulator uses `Fiesta.Networking.Encryption.XorEncryption`:

- the table contains exactly **499 bytes**;
- the state is a **UInt16 table position**, not a 32-bit RNG seed;
- valid initial positions are `0..498`;
- each protected byte is XORed with the current table byte;
- the position increments per byte and wraps from 498 to 0;
- only **client -> server** packet bytes after the length prefix are XOR protected (`opcode + payload`);
- server -> client packets are sent plaintext.

On player connect, `Fiesta.Players.PlayerManager.Connect()` sends `EncryptionInitialization`; its packet type is `MISC.SEED_ACK` and its payload is `WriteUInt16(xorPosition)`.

Deterministic test vector derived directly from the recovered 499-byte table:

```text
initial position: 291 (0x0123)
plaintext:        3d0c4142434445464748494a
ciphertext:       0d8bcf125c6b944af3b543f6
```

The plaintext begins with little-endian wire opcode `0x0C3D` followed by ASCII `ABCDEFGHIJ`.

## Milestone-1 packet table

| Packet / behavior | Direction | Normalized value | Wire opcode | Evidence | Source anchor |
|---|---:|---:|---:|---|---|
| Seed acknowledgement | S -> C | `0x0207` | `0x0807` | Proven working harness | `Libraries/Fiesta/Game/Networking/PacketTypes/MISC.cs` `SEED_ACK`; `Players/Networking/Packets/Misc/Out/EncryptionInitialization.cs` |
| TW version request | C -> S | `0x0301` | `0x0C01` | Proven working harness | `Login/Players/Networking/Packets/User/In/VersionInfo.cs`, TW handler literal |
| XTrap request | C -> S | `0x0304` | `0x0C04` | Proven working harness | `USER.cs` + `Login/.../In/XTrapPing.cs` |
| XTrap acknowledgement | S -> C | `0x0305` | `0x0C05` | Proven working harness | `USER.cs` + `Login/.../Out/XTrapPong.cs` |
| Login failure | S -> C | `0x0309` | `0x0C09` | Proven working harness | `USER.cs` + `Login/.../Out/LoginError.cs` |
| Successful login/world list | S -> C | `0x030A` | `0x0C0A` | Proven working harness | `USER.cs` + `Login/.../Out/WorldList.cs` |
| World status refresh request | C -> S | `0x031B` | `0x0C1B` | Proven working harness | `USER.cs` + `Login/.../In/WorldListUpdateRequest.cs` |
| World status refresh ack | S -> C | `0x031C` | `0x0C1C` | Proven working harness | `USER.cs` + `Login/.../Out/WorldList.cs` |
| TW login request | C -> S | `0x033D` | `0x0C3D` | Proven working harness | `USER.cs` + `Login/.../In/Login.cs` TW branch |
| TW password check req | C -> S | `0x033E` | `0x0C3E` | Enum evidence; not needed before server select | `USER.cs` |
| TW password check ack | S -> C | `0x033F` | `0x0C3F` | Enum evidence; not needed before server select | `USER.cs` |
| TW IP block req | C -> S | `0x0340` | `0x0C40` | Enum evidence; not needed before server select | `USER.cs` |
| TW IP block ack | S -> C | `0x0341` | `0x0C41` | Enum evidence; not needed before server select | `USER.cs` |
| Version accepted | S -> C | `0x0367` | `0x0C67` | Proven working harness | `USER.CLIENT_RIGHTVERSION_CHECK_ACK`; `Login/.../Out/VersionAllowed.cs` |

## Payloads required before server select

### `MISC.SEED_ACK` / wire `0x0807`

```text
u16 xor_position_le   # 0..498
```

### TW version request / wire `0x0C01`

The recovered TW handler does not consume any request payload. It responds with the version-accepted packet below. Any payload observed from the real client must be retained/captured before adding validation.

### Version accepted / wire `0x0C67`

```text
i16 allowed_le   # 1 = allowed, 0 = rejected
```

The working harness always sends `1`.

### XTrap acknowledgement / wire `0x0C05`

```text
i16 allowed_le   # 1 = allowed
```

The working harness ignores the request payload and sends `1`.

### TW login request / wire `0x0C3D`

Exactly 100 bytes are consumed by the TW handler:

```text
char username[36]
char serial[36]
char uid[20]
char sid[8]
```

The emulator reads each fixed span as ASCII and trims trailing NUL bytes. For authentication it calls its account procedure with `userID = username` and `userPW = serial`. `uid` and `sid` are read but are not used in its authentication decision. Shine must not invent validation for them until target evidence proves one.

### Successful login/world list / wire `0x0C0A`

```text
u8 world_count
repeat world_count times:
    u8   world_id
    char world_name[16]   # ASCII, NUL-padded
    u8   status
```

No `uint16` world ID, variable-length string, or extra PvP byte is present in this working TW response.

### World status acknowledgement / wire `0x0C1C`

Payload is identical to the world list above; only the response opcode differs.

### Login failure / wire `0x0C09`

```text
u16 error_le
```

Known working-emulator values: `0x43` DatabaseError, `0x45` InvalidIDOrPassword, `0x47` Blocked, `0x48` WorldServersDownForMaintenance.

## Historical direct-launch test clue

The archived Dec 2017 debugging workspace preserves an Olly/Revengi history entry associating `Fiesta.VersionChanged.exe` with this argument string:

```text
-i 127.0.0.1 - testtest
```

That is strong evidence that the old TW compatibility work used a deliberately hard-coded/direct test launch instead of always running the full portal/patcher chain. The history entry alone does **not** prove how the client command-line parser splits the literal `testtest` string, so Shine must not invent that rule. The server-side TW handler independently proves the part that matters for server authentication: `username` is the account ID and the wire `serial` field is passed to SQL as `userPW`; `uid` and `sid` are not used by that working handler for the authentication decision.

## SQL authentication semantic contract

The TW handler maps `username` + `serial` to the historical account-login operation and distinguishes account/credential mismatch, blocked account, login-disabled/maintenance, and accepted login. The supplied `Account.sql` contains `dbo.usp_User_loginGame`, which exposes `@userNo`, `@authID`, `@block`, and `@isLoginable` outputs and matches those semantics. The working emulator wrapper is named `usp_User_loginGame_US`; that suffix is treated as deployment/schema naming rather than a protocol requirement. Milestone 1 defaults to the supplied `dbo.usp_User_loginGame` and keeps procedure naming inside the persistence adapter.

## Acceptance authority

These facts come from the known-working TW compatibility harness and an independent near-period cross-check where available. The untouched TW2012 client still has the final say. Any live mismatch becomes a failing byte/state test before production code changes.
