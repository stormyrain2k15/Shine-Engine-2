# TW2012 Character Service Design

## Goal

Restore the original TW2012 server boundary by adding a standalone Character Service between WorldManager and `World00_Character`, then migrate avatar-list and avatar-create handling from WorldManager's temporary direct-ODBC path into that service.

## Evidence and authority order

Implementation must be evidence-driven. For this subsystem, use this authority order:

1. TW2012 retail client wire behavior and `tw-2012.exe` for client-facing packet contracts.
2. `Character Release.exe` from the Moe Promise server for Character Service behavior.
3. The complete Moe Promise `Server.zip` service/config layout for server topology and S2S routing.
4. `char.sql` for stored-procedure signatures, table semantics, output values, and defaults.
5. `GameLog Release.exe` as a same-era reference for shared DataServer/S2S infrastructure.
6. `4WorldManagerServer2.exe/.pdb` only for WorldManager-side semantics where applicable.

Do not invent packet IDs, payload fields, state transitions, or DB defaults when the evidence above can establish them.

## Runtime architecture

The TW2012 runtime remains split into independent executables:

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
                         v
                  World00_Character
```

The Moe Promise server configuration identifies Character as server ID `2`, WorldManager as server ID `5`, and world-0 Character as port `9100`. These values become the defaults for the reconstructed TW2012 configuration but remain configurable.

WorldManager remains a standalone process, just as it is currently separate from Login. Character Service is a third standalone process; it is not a library hosted inside WorldManager.

## Checkpoint sequence

### C1 — Character Service process and S2S boundary

Create `ShineTw2012CharacterService` with its own config, startup logging, Winsock lifetime, listener, and S2S session handling. Recover the original same-era `NC_MISC_S2SCONNECTION_REQ` / `NC_MISC_S2SCONNECTION_RDY` wire contract from the supplied binaries before implementing the codec. Tests must lock the recovered bytes before production handlers are added.

Success for C1 means WorldManager can establish and retain an authenticated/identified S2S connection to Character Service on port 9100. No avatar behavior changes are required in this checkpoint.

### C2 — Avatar roster service path

Move roster reads behind the Character Service boundary. Character Service owns the ODBC connection and uses `char.sql` semantics to retrieve the account's active characters and shapes. WorldManager sends the recovered internal avatar-list request, receives the recovered Character Service avatar-info response, and then emits the TW2012 client-facing `0x0C14` roster packet.

The existing 125-byte TW2012 client avatar record remains a WorldManager/client-wire responsibility unless binary evidence proves the Character Service sends that exact client layout internally. Do not assume the internal and client-facing layouts are identical.

Success for C2 means reconnecting an account with persisted characters causes WorldManager to report the correct avatar count and the TW client displays those characters.

### C3 — Avatar create service path

Move create persistence behind the Character Service boundary. WorldManager forwards the validated create request to Character Service. Character Service executes the exact `p_Char_Create` contract from `char.sql`, applies `p_Char_CreateSetDefaultData` when required by the original service behavior, and returns an evidence-backed success/failure response. WorldManager translates that result into the TW2012 client create success/failure ACK.

After create success, Character Service must verify the created character from DB state before returning success data if the original flow does so; otherwise WorldManager must request the canonical character data before constructing the client success packet. The final choice is determined from `Character Release.exe`, not guessed.

Success for C3 means a client create action persists a row in `World00_Character`, receives the proper client ACK, and the character appears after reconnect through the C2 roster path.

## Component boundaries

### `ShineTW2012CharacterCore`

Owns Character Service protocol/session semantics that do not depend on sockets or ODBC: server identity, S2S packet parsing/encoding, request validation, and service-level result types.

### `ShineTW2012CharacterPersistence`

Owns all Character DB access. It links `ShineOdbc`, uses the configured SQL connection string, and implements only evidence-backed operations required by C2/C3. WorldManager must not call these classes.

### `ShineTw2012CharacterService`

Owns the TCP listener, S2S connection lifecycle, request dispatch, startup diagnostics, and translation between S2S packets and Character persistence operations.

### WorldManager Character client

WorldManager gains a focused S2S client responsible only for communicating with Character Service. It must not contain SQL calls. Existing client-facing Login/WorldManager packet handling remains separate from this internal transport.

## Temporary M2h direct-ODBC path

The current WorldManager direct-ODBC character repository is retained temporarily as diagnostic/reference code while C1 is introduced. It must not be deleted before C2/C3 are proven because it provides a comparison implementation for DB field mapping.

Once C2 is active, roster reads in normal runtime use Character Service. Once C3 is active, create writes in normal runtime use Character Service. At that point the WorldManager SQL connection requirement can be removed and the direct repository can be retired in a separate cleanup checkpoint.

Do not run both persistence paths for the same operation in normal runtime.

## Configuration

Add `Shine/config/tw2012-character.example.toml` with explicit values for:

- bind address, default `127.0.0.1`
- S2S port, default `9100`
- world ID, default `0`
- server ID, default `2`
- SQL connection string/environment variable integration matching the existing TW2012 services

WorldManager configuration gains Character Service host/port only when C1 wiring is enabled. Character DB credentials belong to Character Service, not WorldManager, in the final architecture.

## Error handling and diagnostics

S2S protocol errors must identify direction, semantic packet name, wire opcode once recovered, payload length, and rejection reason. Malformed internal packets close only the affected S2S session unless original behavior requires process termination.

Character DB diagnostics retain SQLSTATE, native SQL Server code, and message text. Service logs must distinguish transport failure, protocol rejection, DB unavailability, stored-procedure business failure, and successful completion.

No client-facing packet is synthesized from a failed or ambiguous Character Service result.

## Testing strategy

Use red-green TDD for every new wire contract and service behavior.

Portable tests cover packet codecs, exact payload sizes/offsets, server-ID validation, state transitions, roster mapping, and create result classification. Socket-level integration tests cover C1 handshake and later request/response framing. Windows CI builds all three TW2012 executables and runs the same core tests.

For every recovered packet contract, first add an assertion against known bytes/evidence and verify it fails against the prior implementation. Only then add production codec/handler code.

## Packaging

The Windows TW2012 artifact eventually contains:

- `ShineTw2012Login.exe`
- `ShineTw2012WorldManager.exe`
- `ShineTw2012CharacterService.exe`
- example/runtime configs and launch scripts for all three services

The first C1 package may leave WorldManager's avatar behavior on the temporary direct-ODBC path; its purpose is to prove the Character Service process and S2S link without conflating that with roster/create migration.

## Non-goals for this phase

Do not implement Zone, GameLog, delete-character, rename, character login, inventory, quest defaults beyond what create explicitly requires, or unrelated Character procedures. Do not refactor the existing Login/WorldManager client protocol unless required by the Character Service boundary.
