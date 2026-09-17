# Ara 2016 World Handoff Runtime Checkpoint

This checkpoint verifies the native Ara 2016 Login-to-WorldManager handoff through the client's 320-byte `NC_USER_LOGINWORLD_REQ`. It is append-only: TW2012, TAW 2009, Bright Kingdom / Shine V2, and Shine 2005 remain separate compatibility paths.

The earlier `ara2016-login-version-check.md` remains the historical Login-only capture checkpoint. This runbook starts from the later authenticated Ara path and does not rewrite that evidence.

## Client identity

Use the Ara specimen already tied to the native 2016 login evidence:

- Client specimen: `Fiesta(4).exe`
- SHA-256: `397b04842349577b5bad3513a819856a7f08a923494f7249bf3d11ca25cd8bc3`
- PE timestamp: `2016-01-18T03:16:33Z`
- Native build stamp: `20160118121313`

## Locked handoff wire contracts

- Client world-select request: `0x0C0B`
- Client world-select ACK: `0x0C0C`; the 64 validation bytes returned here are the same bytes carried through the native transfer.
- Login -> WorldManager `NC_USER_WILLLOGIN_REQ`: `0x0C0D`, exactly 347 payload bytes.
- Ara `WILLLOGIN_REQ`: `clientHandle:u16 + worldId:u8 + userNo:u32 + userId[256] + validation[64] + spawnapps[20]`.
- WorldManager -> Login `NC_USER_WILLLOGIN_ACK`: `0x0C0E`, exactly 348 payload bytes; the request bytes are echoed and the final byte is `ok`.
- Client -> WorldManager `NC_USER_LOGINWORLD_REQ`: `0x0C0F`, exactly 320 payload bytes = `userId[256] + validation[64]`.
- WorldManager accepts the transfer only when the full logical user identity and all 64 validation bytes match a pending Ara transfer, then consumes that transfer once.

Do not fold Ara validation to the TAW 11-bit client value, shorten the user field, or infer Ara from packet contents. The Ara profile is selected explicitly as `client_profile = "ara2016"`.

## Start order

From the extracted Windows artifact, start the shared services in this order:

1. `start-tw2012-login.cmd`
2. `start-tw2012-character.cmd`
3. `start-tw2012-gamelog.cmd` if the current test environment uses GameLog
4. `start-ara2016-worldmanager.cmd`
5. `start-tw2012-zones.cmd` if continuing beyond the WorldManager handoff

The Ara WorldManager launcher uses `ara2016-worldmanager.toml`. Login identifies Ara from the proven 2016 version-check/login sequence; this does not replace any earlier login method.

## Runtime proof required

The handoff checkpoint is reached when one real Ara client produces this sequence:

`0x0C0B -> 0x0C0C -> Login disconnect -> WorldManager seed -> 0x0C0D/0x0C0E native S2S correlation -> client 0x0C0F accepted`

Retain the Login and WorldManager consoles or raw packet capture. Useful evidence lines from the current build include:

- `Ara 2016 build accepted version=20160118121313`
- `ARA2016 US LOGIN decoded user=... spawnapps=...`
- `Ara 2016 regional authentication accepted account=...`
- `world selected id=... transfer=...`
- WorldManager startup showing `client profile: ara2016`
- `Ara native WILLLOGIN userNo=... clienthandle=... spawnapps=... ok=1`
- `player connected wldmanhandle=...; seed sent`
- `CLIENT REQ opcode=0x0C0F payload=320`
- `player transfer verified account=... wldmanhandle=... client_profile=ara2016`

A successful build alone is not runtime proof. The real client must reach the accepted `0x0C0F` boundary.

## Boundary after handoff

Do not treat an accepted `0x0C0F` as proof that the Ara 2016 character-roster layout is identical to TW2012. Capture what the client does immediately after the transfer. If the next failure is roster encoding, opcode shape, or another post-handoff packet, preserve that evidence and reconstruct that seam separately before claiming Ara roster compatibility.

Do not hard-code a client-specific map or character position. Saved character state and the shared compatibility paths remain authoritative.
