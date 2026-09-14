# Shine Online V2 (2006) Compatibility Design

## Goal

Let the unmodified September 2006 Shine Online client authenticate against the existing emulator, then reuse the emulator's already-working world, character, zone, NPC, map, and movement path so Crystal can log in and walk around the old client for a nostalgia session.

The retail 2006 client is the acceptance oracle. This is a login-compatibility change, not a second emulator stack.

## Proven protocol delta

The uploaded 32-bit VC7.1-era client built 2006-09-14 contains the original PDB breadcrumb:

`D:\ProjectG\Client\ShMain\Release\ShMain.pdb`

Its native login request builder sends:

- wire opcode `0x0C06`
- account ID: fixed 16 bytes
- password: fixed 16 bytes
- payload size: 32 bytes

The current TW2012 login path instead uses wire opcode `0x0C3D` and a 100-byte launcher identity block.

The 2006 client dispatch table confirms that the post-authentication USER lane already matches the emulator's existing contracts:

- `0x0C09` login fail ACK
- `0x0C0A` login success/world-list ACK
- `0x0C0B` world-select request
- `0x0C0C` world-select ACK
- `0x0C1B` world-status request
- `0x0C1C` world-status ACK

Therefore the compatibility boundary is immediately before authentication. Once the server accepts `0x0C06`, the existing downstream world/character/zone implementation is reused unchanged unless direct runtime evidence proves another client-generation difference.

## No SHN stage

This 2006 client does not perform the later TW2012 SHN integrity/checksum login stage.

The V2 compatibility path must not require SHN parity, SHN checksums, or TW2012 Zone file-validation before login, world selection, character selection, or zone entry.

## Architecture

Do not add separate V2 WorldManager, Character, Zone, NPC, map, or movement services.

Add a small V2_2006 login protocol adapter beside the existing login code:

- `Shine/src/Protocol/V2_2006/LoginPackets.h/.cpp` owns only the old `0x0C06` request contract.
- The login session recognizes both the existing TW2012 request and the 2006 request while keeping their parsing separate.
- The old request is converted into the account-repository authentication input required by the existing server.
- Successful authentication enters the same authenticated state and uses the same existing world-list encoder, world-select flow, WorldManager transfer, character service, Zone, NPC, map, and movement systems.

No auto-detection beyond the opcode is required: `0x0C06` selects the V2 parser and `0x0C3D` selects the TW2012 parser.

## Authentication

The V2 parser must:

1. Accept only opcode `0x0C06`.
2. Require exactly 32 payload bytes.
3. Read bytes `0..15` as the fixed-width account ID.
4. Read bytes `16..31` as the fixed-width password.
5. Trim only trailing NUL padding; do not reinterpret the credential bytes using TW2012 launcher-field rules.
6. Never print the password in diagnostics.
7. Call the existing account authentication repository through a narrow legacy-login input/adapter instead of fabricating TW2012 serial/UID/SID fields in protocol code.

On success, the existing `0x0C0A` world-list response is used. On failure, the existing `0x0C09` login-failure response is used.

## Startup handshake

The 2006 binary shows the same USER startup family used by the current login server, including the existing `0x0C01` request / `0x0C03` allowed-ACK boundary that triggers the old client to send its login request.

Do not add TW2012-only XTrap or launcher stages as mandatory prerequisites for V2. If the client emits an optional legacy request already handled safely by the current session, acknowledge it without changing the downstream state model.

## Runtime/profile entry

A dedicated profile or launch option named `Shine Online V2 (2006)` may be added for convenience, but it must launch the same emulator services. Its purpose is configuration clarity, not service duplication.

The profile should differ only where the old client requires a different login endpoint or launch configuration.

## Testing

Add focused tests for the compatibility boundary:

- parse a valid `0x0C06` payload into 16-byte ID/password fields
- reject payloads other than exactly 32 bytes
- verify trailing NUL padding is trimmed correctly
- verify accepted V2 credentials enter the same authenticated/world-list state as accepted TW2012 credentials
- verify rejected V2 credentials emit the existing login-failure ACK
- verify V2 login does not require SHN validation
- run all existing TW2012 tests unchanged

Do not duplicate character, Zone, NPC, or movement tests for V2 unless runtime evidence exposes a real protocol difference after login.

## Acceptance criteria

The change is successful when:

1. Existing TW2012 behavior and tests remain unchanged.
2. The unmodified 2006 client completes its startup handshake and sends `0x0C06`.
3. The server accepts a valid 16-byte-ID/16-byte-password login.
4. The client receives the existing world list and can select the existing local world.
5. The existing emulator carries the session through character selection and Zone entry.
6. Existing NPCs, maps, and movement are visible/usable through the 2006 client without a second V2 implementation.
7. Crystal can enter the world and walk around normally.

## Branching

Development remains isolated on `shine-v2-2006`. `main` is not modified until this compatibility path is validated intentionally.
