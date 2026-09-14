# Shine Online V2 (2006) Compatibility Design

## Goal

Add a strictly isolated compatibility path for the September 2006 Shine Online client so it can authenticate, select a world and character, enter a zone, and walk around for a short nostalgia session without changing the working TW2012 implementation.

The retail 2006 client is the acceptance oracle. Existing TW2012 code is reference material only where behavior is genuinely generation-neutral.

## Scope

This work targets the minimum faithful path required to reach an explorable world:

1. Client connection and initial handshake.
2. V2 account login using the native 2006 request shape.
3. World list and world selection.
4. Character list and character login.
5. Zone/map handoff.
6. Minimal player spawn and movement loop sufficient for walking around.

It does not attempt to recreate the full 2006 production service set, economy, combat, quests, guilds, anti-cheat, billing, or content-authoring toolchain.

## Known protocol evidence

The current binary oracle is the uploaded 32-bit VC7.1-era client built 2006-09-14 with the embedded PDB path:

`D:\ProjectG\Client\ShMain\Release\ShMain.pdb`

The observed login request builder emits a single frame consisting of:

- wire opcode `0x0C06`
- account ID: fixed 16 bytes
- password: fixed 16 bytes
- login payload: 32 bytes

The higher-level UI/login path stores those credentials and then invokes the network builder. These facts are treated as evidence for the V2 protocol module, not generalized to later client generations.

This 2006 client generation does **not** perform the later SHN integrity/checksum login-stage used by TW2012. V2_2006 must not implement, require, or inherit SHN parity/checksum validation as a prerequisite for login, world transfer, or zone entry unless direct 2006 binary evidence proves some separate file-validation behavior.

## Isolation strategy

All V2-specific protocol and service code lives in dedicated generation-specific paths and namespaces, for example:

- `Shine/src/Protocol/V2_2006/`
- `Shine/src/V2_2006/Login/`
- `Shine/src/V2_2006/WorldManager/`
- `Shine/src/V2_2006/Zone/`
- `Shine/config/v2-2006-*.example.toml`

TW2012 packet definitions, opcodes, field widths, file-validation stages, and state machines must not be imported into V2_2006 unless a component is demonstrably generation-neutral.

Reusable neutral components may include socket abstractions, byte containers, logging, configuration plumbing, SQL connection infrastructure, and other transport helpers whose wire semantics are not TW-specific.

## Runtime/profile entry

Add a dedicated runnable profile named `Shine Online V2 (2006)` so this generation is explicit rather than auto-detected.

The profile supplies its own ports and service configuration and starts only the V2 compatibility services required for the nostalgia path. TW2012 profiles remain unchanged.

## Login architecture

The V2 login service owns the 2006 account handshake and packet dispatcher.

Initial implementation sequence:

1. Accept the retail client connection.
2. Reproduce only the seed/version/handshake traffic actually required by the 2006 client before the login click can succeed.
3. Do not add any TW2012-style SHN integrity/checksum stage.
4. Parse native `0x0C06` as exactly `ID[16] + Password[16]`.
5. Authenticate against a deliberately simple local account source suitable for the nostalgia environment.
6. Emit the exact success/failure response expected by the 2006 client.
7. Continue into world-list/world-select traffic as demanded by the client oracle.

Unknown opcodes are recorded with direction, raw frame bytes, and current state rather than guessed.

## World and character flow

World selection and character selection are implemented by tracing the retail client outward from the confirmed login path.

Each newly established packet contract must record:

- wire opcode
- direction
- exact payload size or framing rule
- fixed-width fields
- state precondition
- expected response
- source of evidence

A single local world and a single usable character are sufficient for the first milestone. The server may synthesize a minimal roster if that is simpler than recreating legacy database procedures, provided the client-visible packet format remains faithful.

## Zone and movement milestone

The first zone implementation needs only enough state to let the selected avatar appear and move.

Minimum responsibilities:

- complete world-to-zone transfer
- accept the client's zone login packet
- send required map/session initialization
- spawn the player
- accept movement updates
- echo/broadcast the authoritative position state required by the client
- keep the session alive without protocol errors

No combat or NPC simulation is required for the first success milestone.

## Client modification policy

Do not patch the 2006 executable by default.

Server-side compatibility is preferred because the purpose is to preserve the client Crystal remembers. Client patching is allowed only if external infrastructure that no longer exists makes an unmodified login impossible, and any such patch must be minimal, documented, reversible, and isolated from protocol reconstruction.

## Evidence-driven workflow

For every unknown boundary:

1. Inspect client strings, references, packet builders, dispatch tables, or PDB-derived source names.
2. Compare against other proven Shine/Fiesta lineage only as supporting evidence.
3. Capture the native packet contract.
4. Write a focused codec/test for that contract.
5. Implement the corresponding server state transition.
6. Validate with the retail 2006 client before moving to the next boundary.

No opcode is assigned from naming similarity alone. No TW2012-only prerequisite, including SHN file validation, may be introduced without 2006 evidence.

## Error handling and observability

The V2 services should log compact evidence useful for reverse engineering:

- connection/session identifier
- current protocol state
- direction
- opcode
- frame/payload length
- parse result
- transition result

Credential values must not be printed in ordinary logs.

Unexpected packets should fail locally to the V2 session and never affect TW2012 services.

## Testing

Protocol work follows focused tests before implementation where practical.

Required tests include:

- fixed-width V2 login request parsing
- rejection of malformed login payload sizes
- proof that V2 login does not require a TW2012 SHN/checksum stage
- account success/failure state transitions
- world-list/world-select codec tests as contracts become known
- character-select/login codec tests as contracts become known
- zone-login and movement codec tests as contracts become known

A final acceptance run uses the actual September 2006 client.

## Acceptance criteria

The feature is successful when all of the following are true:

1. `Shine Online V2 (2006)` can be started independently of TW2012.
2. The unmodified 2006 client reaches its native login screen and successfully authenticates to the V2 server with no SHN integrity/checksum prerequisite.
3. The client can select the local world.
4. The client can select a character.
5. The character enters a valid map/zone.
6. Crystal can move the character around for a normal nostalgia session without immediate disconnects or protocol errors.
7. Existing TW2012 tests and runtime behavior remain unchanged.

## Branching

Development is isolated on `shine-v2-2006`. `main` is not modified until the V2 path is independently validated and intentionally integrated.
