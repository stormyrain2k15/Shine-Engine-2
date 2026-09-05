# TW2012 Character Service C1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a standalone `ShineTw2012CharacterService` process and prove the original 2012 WorldManager ↔ Character Service S2S connection handshake on port 9100 without changing avatar-list/create runtime behavior yet.

**Architecture:** Reuse Shine's existing frame codec and WinSock transport, but keep the Character Service's S2S protocol in a focused TW2012 Character module. Character Service accepts the WM connection and follows the original 2012 sequence: send `NC_MISC_S2SCONNECTION_RDY`, validate WM's `NC_MISC_S2SCONNECTION_REQ`, then send `NC_MISC_S2SCONNECTION_ACK`. WorldManager gets a dedicated Character S2S client that completes this handshake while the M2h direct-ODBC character repository remains the active avatar path during C1.

**Tech Stack:** C++20, CMake 3.28+, existing `ShineProtocol`, existing `ShineNet`, Windows WinSock, TOML-like existing config parsers, Catch-style project test macros.

**Spec:** `Shine/docs/superpowers/specs/2026-09-05-tw2012-character-service-design.md`

## Global Constraints

- Work on existing branch `shine/tw2012-character-select`; do not create another branch.
- Do not change client-facing avatar behavior in C1.
- Do not guess protocol values when the supplied 2012 binaries establish them.
- Evidence for C1 wire bytes comes from `Character Release.exe`, `GameLog Release.exe`, `4WorldManagerServer2.exe/.pdb`, and the Moe Promise server configuration.
- World 0 defaults: Character server ID `2`, WorldManager server ID `5`, Character S2S port `9100`.
- Keep the current M2h WorldManager direct-ODBC repository active for avatar list/create until C2/C3.

## Recovered C1 wire contract

The 2012 `PROTOCOL_COMMAND_MISC` enum in the matching WorldManager PDB orders these commands as `NC_MISC_NULL`, `NC_MISC_S2SCONNECTION_RDY`, `NC_MISC_S2SCONNECTION_REQ`, `NC_MISC_S2SCONNECTION_ACK`, `NC_MISC_HEARTBEAT_REQ`, `NC_MISC_HEARTBEAT_ACK`, `NC_MISC_SEED_REQ`, `NC_MISC_SEED_ACK`, which maps to `0x0800` through `0x0807` and agrees with the already observed TW2012 `SEED_ACK=0x0807`.

The original Character Service accept path sends S2S ready immediately after registering the accepted socket. The original WorldManager CharDB request builder emits a 10-byte frame for world 0 / zone 0:

```text
02 01 08                         NC_MISC_S2SCONNECTION_RDY, no payload
09 02 08 00 02 05 00 00 07 00  NC_MISC_S2SCONNECTION_REQ
05 03 08 00 00 00                NC_MISC_S2SCONNECTION_ACK
```

`REQ` payload is seven bytes:

```text
offset  size  meaning
0x00    1     echo_data = 0
0x01    1     server_to_id = 2 (Character)
0x02    1     server_from_id = 5 (WorldManager)
0x03    1     server_from_world_num = 0
0x04    1     server_from_zone_num = 0
0x05    2     key = server_to_id + server_from_id = 7, little-endian
```

The Character Service validates `server_to_id` against its own server ID and validates `key == server_to_id + server_from_id`. On success it records the remote server ID/world/zone and returns the 3-byte ACK payload `{echo_data, 0, 0}`.

---

### Task 1: Lock the 2012 S2S packet contract in red tests

**Files:**
- Create: `Shine/src/Protocol/TW2012/S2SPackets.h`
- Test: `Shine/tests/TW2012/S2SPacketTests.cpp`
- Modify: `Shine/tests/CMakeLists.txt`

**Interfaces:**
- Produces opcode constants `kS2SConnectionReady`, `kS2SConnectionRequest`, `kS2SConnectionAck` and request/result data types used by Tasks 2-4.
- Production codec functions are intentionally absent in the first red commit.

- [ ] **Step 1: Add the test target and failing evidence assertions**

Create tests that require these exact APIs and bytes:

```cpp
CHECK(kS2SConnectionReady.wire == 0x0801);
CHECK(kS2SConnectionRequest.wire == 0x0802);
CHECK(kS2SConnectionAck.wire == 0x0803);

const S2SConnectionRequest req{
    .echoData = 0,
    .serverToId = 2,
    .serverFromId = 5,
    .serverFromWorldNum = 0,
    .serverFromZoneNum = 0,
};
const auto payload = EncodeS2SConnectionRequest(req);
CHECK(payload == ByteVector{0x00, 0x02, 0x05, 0x00, 0x00, 0x07, 0x00});

const auto frame = EncodeFrame(Frame{kS2SConnectionRequest.wire, payload});
CHECK(frame.value() == ByteVector{0x09, 0x02, 0x08, 0x00, 0x02, 0x05, 0x00, 0x00, 0x07, 0x00});

const auto ack = EncodeS2SConnectionAck(0);
CHECK(ack == ByteVector{0x00, 0x00, 0x00});
```

Also require rejection of wrong payload length, wrong `server_to_id`, and bad sum-key.

- [ ] **Step 2: Run the focused test and verify RED**

Run:

```bash
cmake --preset default
cmake --build --preset default --target TW2012S2SPacketTests
ctest --test-dir build -R TW2012S2SPacketTests --output-on-failure
```

Expected: compile/test failure because the S2S codec/constants do not exist yet.

- [ ] **Step 3: Commit the red checkpoint**

```bash
git add Shine/src/Protocol/TW2012/S2SPackets.h Shine/tests/TW2012/S2SPacketTests.cpp Shine/tests/CMakeLists.txt
git commit -m "test: lock TW2012 character S2S handshake bytes"
```

### Task 2: Implement the minimal evidence-backed S2S codec

**Files:**
- Modify: `Shine/src/Protocol/TW2012/S2SPackets.h`
- Create: `Shine/src/Protocol/TW2012/S2SPackets.cpp`
- Modify: `Shine/CMakeLists.txt`

**Interfaces:**
- `Result<S2SConnectionRequest> DecodeS2SConnectionRequest(ByteView payload, std::uint8_t expectedServerId)`
- `ByteVector EncodeS2SConnectionRequest(const S2SConnectionRequest&)`
- `ByteVector EncodeS2SConnectionReady()` returns empty payload.
- `ByteVector EncodeS2SConnectionAck(std::uint8_t echoData)` returns `{echoData,0,0}`.

- [ ] **Step 1: Implement exact opcode and payload definitions**

Use packed logical fields, not compiler struct serialization. Encode the request explicitly in seven bytes and compute the two-byte key as `serverToId + serverFromId`.

- [ ] **Step 2: Implement request validation**

Reject unless:

```cpp
payload.size() == 7
payload[1] == expectedServerId
ReadLe16(payload, 5) == static_cast<uint16_t>(payload[1] + payload[2])
```

Return all five semantic fields plus the recovered key.

- [ ] **Step 3: Run focused and protocol tests**

```bash
cmake --build --preset default --target TW2012S2SPacketTests FrameCodecTests
ctest --test-dir build -R "TW2012S2SPacketTests|FrameCodecTests" --output-on-failure
```

Expected: PASS.

- [ ] **Step 4: Commit**

```bash
git add Shine/src/Protocol/TW2012/S2SPackets.h Shine/src/Protocol/TW2012/S2SPackets.cpp Shine/CMakeLists.txt
git commit -m "feat: add TW2012 S2S handshake codec"
```

### Task 3: Add Character Service configuration and handshake state machine

**Files:**
- Create: `Shine/src/TW2012/CharacterService/Config.h`
- Create: `Shine/src/TW2012/CharacterService/Config.cpp`
- Create: `Shine/src/TW2012/CharacterService/S2SSession.h`
- Create: `Shine/src/TW2012/CharacterService/S2SSession.cpp`
- Create: `Shine/config/tw2012-character.example.toml`
- Test: `Shine/tests/TW2012/CharacterServiceTests.cpp`
- Modify: `Shine/tests/CMakeLists.txt`
- Modify: `Shine/CMakeLists.txt`

**Interfaces:**
- `CharacterServiceConfig { bindAddress="127.0.0.1", port=9100, worldId=0, serverId=2 }`
- `S2SSession::OnAccepted()` produces one `0x0801` ready frame.
- `S2SSession::OnFrame(Frame)` accepts only a valid `0x0802` request before authentication and produces one `0x0803` ACK frame.
- `S2SSession::remoteIdentity()` exposes `{serverId, world, zone}` only after successful request validation.

- [ ] **Step 1: Write failing state-machine tests**

Require:

```text
Accepted -> TX 02-01-08
REQ 09-02-08-00-02-05-00-00-07-00 -> authenticated WM{5,0,0} + TX 05-03-08-00-00-00
bad target/key -> reject and unauthenticated
second REQ after authenticated -> reject
non-REQ before authenticated -> reject
```

- [ ] **Step 2: Run focused test and verify RED**

```bash
cmake --build --preset default --target TW2012CharacterServiceTests
ctest --test-dir build -R TW2012CharacterServiceTests --output-on-failure
```

- [ ] **Step 3: Implement config parser and pure session state machine**

No sockets or SQL in this class. It consumes/produces `Protocol::Frame` objects only.

- [ ] **Step 4: Run focused tests and verify GREEN**

Use the command from Step 2; expected PASS.

- [ ] **Step 5: Commit**

```bash
git add Shine/src/TW2012/CharacterService Shine/config/tw2012-character.example.toml Shine/tests/TW2012/CharacterServiceTests.cpp Shine/tests/CMakeLists.txt Shine/CMakeLists.txt
git commit -m "feat: add TW2012 character S2S session core"
```

### Task 4: Add the standalone Character Service executable

**Files:**
- Create: `Shine/src/TW2012/CharacterService/Server.h`
- Create: `Shine/src/TW2012/CharacterService/Server.cpp`
- Create: `Shine/src/TW2012/CharacterService/main.cpp`
- Modify: `Shine/CMakeLists.txt`

**Interfaces:**
- New Windows executable: `ShineTw2012CharacterService.exe`.
- Listens at configured bind/port, default `127.0.0.1:9100`.
- For each accepted connection: send RDY, decode framed traffic with existing `FrameCodec`, dispatch to `S2SSession`, send returned ACK, log the authenticated remote identity.

- [ ] **Step 1: Implement listener and connection loop using existing `ShineNet` primitives**

Startup output must include:

```text
[tw2012-char-build] C1-s2s-handshake
Shine TW2012 Character Service
  world: 0
  server id: 2
  S2S bind: 127.0.0.1:9100
[tw2012-char] accepting S2S connections on 127.0.0.1:9100
```

On success:

```text
[tw2012-char] S2S RDY sent
[tw2012-char] S2S REQ from server=5 world=0 zone=0
[tw2012-char] S2S ACK sent; session authenticated
```

- [ ] **Step 2: Build the Windows target in CI-compatible CMake**

```bash
cmake --build --preset default --target ShineTw2012CharacterService
```

On non-Windows hosts the executable may remain inside the existing `if(WIN32)` block; portable core/tests must still build.

- [ ] **Step 3: Commit**

```bash
git add Shine/src/TW2012/CharacterService Shine/CMakeLists.txt
git commit -m "feat: add standalone TW2012 character service"
```

### Task 5: Add WorldManager Character S2S client without changing avatar persistence

**Files:**
- Create: `Shine/src/TW2012/WorldManager/CharacterServiceClient.h`
- Create: `Shine/src/TW2012/WorldManager/CharacterServiceClient.cpp`
- Modify: `Shine/src/TW2012/WorldManager/Config.h`
- Modify: `Shine/src/TW2012/WorldManager/Config.cpp`
- Modify: `Shine/src/TW2012/WorldManager/main.cpp`
- Modify: `Shine/config/tw2012-worldmanager.example.toml`
- Modify: `Shine/CMakeLists.txt`
- Test: `Shine/tests/TW2012/WorldManagerTests.cpp`

**Interfaces:**
- Config defaults: `character_host="127.0.0.1"`, `character_port=9100`.
- Client sends request identity `{to=2, from=5, world=config.worldId, zone=0}` only after receiving `0x0801` RDY.
- Client marks connected only after receiving valid `0x0803` ACK `{0,0,0}`.
- No avatar/list/create method is exposed in C1.

- [ ] **Step 1: Write failing handshake-transition tests around a transport-neutral client core**

Require sequence:

```text
connect -> wait RDY
RX RDY -> TX exact WM→Character REQ
RX ACK -> ready=true
REQ/ACK out of order -> ready=false + protocol error
```

- [ ] **Step 2: Verify RED**

Run the focused WorldManager test target.

- [ ] **Step 3: Implement the client and startup wiring**

WorldManager must continue using `SqlServerCharacterRepository` for M2h avatar behavior. Character S2S connection is diagnostic/architectural only in C1.

Startup logging adds:

```text
[tw2012-wm] Character S2S connected 127.0.0.1:9100 server=2
```

only after the ACK completes.

- [ ] **Step 4: Verify GREEN**

Run `TW2012WorldManagerTests` plus `TW2012S2SPacketTests` and `TW2012CharacterServiceTests`.

- [ ] **Step 5: Commit**

```bash
git add Shine/src/TW2012/WorldManager Shine/config/tw2012-worldmanager.example.toml Shine/CMakeLists.txt Shine/tests/TW2012/WorldManagerTests.cpp
git commit -m "feat: connect world manager to TW2012 character service"
```

### Task 6: Package and verify C1 end to end

**Files:**
- Modify: `.github/workflows/shine-tw2012.yml`
- Modify/add package launch scripts as required by the existing workflow staging layout.
- Modify: `Shine/docs/runbook/world-handoff.md`

**Interfaces:**
- Windows artifact includes Login, WorldManager, and Character Service executables plus configs/scripts.

- [ ] **Step 1: Update CI package staging**

Stage `ShineTw2012CharacterService.exe` and `tw2012-character.example.toml` alongside existing TW2012 binaries.

- [ ] **Step 2: Run/observe the complete CI matrix**

Required green evidence:

```text
Portable C++20 tests: success
Windows x64 host + tests: success
Character Service executable built
package artifact uploaded
```

- [ ] **Step 3: Verify package contents and compute SHA-256**

Download the workflow artifact, inspect its ZIP contents, rename the delivered archive to `ShineTw2012-C1-CharacterS2S-Windows-x64.zip`, and compute SHA-256.

- [ ] **Step 4: Runtime acceptance test**

With Character Service started before WorldManager, expected handshake logs are:

```text
CHAR: S2S RDY sent
WM:   received Character S2S RDY
WM:   S2S REQ sent to server=2 from=5 world=0 zone=0
CHAR: S2S REQ from server=5 world=0 zone=0
CHAR: S2S ACK sent; session authenticated
WM:   Character S2S connected ... server=2
```

Existing client login/character-select behavior must remain unchanged from M2h during C1.

- [ ] **Step 5: Commit package/runbook changes**

```bash
git add .github/workflows/shine-tw2012.yml Shine/docs/runbook/world-handoff.md
git commit -m "chore: package TW2012 character service C1"
```
