# TAW 2009 Runtime Test

This checkpoint adds TAW as an append-only compatibility profile. It does not replace the working Shine 2005, Bright Kingdom/Shine V2, or TW2012 paths.

## Client identity

Use the TAW client specimen identified by native executable provenance:

- PE timestamp: `2009-05-27T02:52:27Z`
- SHA-256: `aa1e9932c22f2b83d326c837fb4aaafa1951881da5f085bed9038083e30007f2`
- GameGuard/protection is outside the server protocol profile. Use the protection-removed executable for the runtime test.

Do not identify this pre-2010 client from the Login security/version-gate value.

## Locked TAW wire contracts

The first live 2009-client run exposed two additional native-era details. They were cross-checked against the Release TAW Login and WorldManager binaries before this checkpoint was rebuilt.

- Login `0x0C06`: 34-byte payload = `user[18] + password[16]`
- Login `0x0C0A`: `user[18] + numWorld:u8 + WorldInfo[numWorld]`
- `WorldInfo`: 18 bytes = `worldNo:u8 + worldName[16] + worldStatus:u8`
- Login world-select request `0x0C0B`
- Login world-select ACK `0x0C0C`: 21 bytes = `status:u8 + host[16] + port:u16 + validation:u16`
- The final `validation` word is the per-world rolling slot in range `0..2047`; it is not the Login client handle.
- WorldManager `0x0C0F`: 20 bytes = `user[18] + validation:u16`
- WorldManager `0x0C14`: `3 + avatar_count * 117`, maximum four avatars
- Character select request/ACK stays on the established `0x1001 -> 0x1003` path
- Zone `0x1801`: legacy 18-byte MAP_LOGIN with no TW2012 SHN checksum block
- Zone `0x1802`: 238-byte MAP_LOGIN_ACK
- Zone `0x1803`: MAP_LOGINCOMPLETE

The reconstructed Login-to-WorldManager S2S path may continue to use the normalized 64-byte validation internally. For a TAW client, the wire-visible validation is `FoldTransferValidation(validation)`, which reproduces the native per-world 11-bit slot. WorldManager matches the client request by all 18 user bytes plus that validation slot.

## Start order

From the extracted Windows package, start the existing services in this order:

1. `start-tw2012-login.cmd`
2. `start-tw2012-character.cmd`
3. `start-tw2012-gamelog.cmd` if the current test environment uses GameLog
4. `start-taw2009-worldmanager.cmd`
5. `start-tw2012-zones.cmd`

The TAW WorldManager launcher uses `taw2009-worldmanager.toml`. Login auto-detects TAW from the proven `0x0C06` 34-byte credential layout; it does not replace the 32-byte BK/Shine-V2 path or the 100-byte TW2012 path.

## Runtime proof required

A successful build or unit test is not the completion condition. Capture the server consoles while the 2009 TAW client performs:

`Login -> world select -> WorldManager roster -> character select -> Zone -> saved common map`

Useful proof lines include:

- `TAW 2009 login request user=...`
- `TAW 2009 world selected ... validation=...`
- WorldManager startup showing `client profile: taw2009`
- WorldManager `CLIENT REQ opcode=0x0C0F payload=20`
- `LOGINWORLD_ACK ... client_profile=taw2009`
- Zone `CLIENT REQ opcode=0x1801 payload=18`
- Zone `MAP_LOGIN_REQ ... checksum_bytes=0`
- Zone `MAP_LOGIN_ACK` / `0x1802`

Do not hard-code a TAW-only map or position. The saved character state and the shared map used by the already-working client generations remain authoritative.
