# TW2012 M2a World Handoff Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the proven TW2012 Login hand an authenticated retail client from Server Select to a new console `ShineTw2012WorldManager` process and stop after WM receives the first client traffic.

**Architecture:** Client-facing packets remain retail TW2012-compatible. Login↔WorldManager uses a Shine-native internal control channel on 9015, so no historical server-to-server wire format is copied. WM registers world 0 and its player endpoint, Login issues a shared 32-character transfer token on world selection, and the client is sent to `127.0.0.1:9110`.

**Tech Stack:** C++20, existing Shine frame/TW2012 protocol code, WinSock wrappers, CMake/CTest, GitHub Actions.

**Spec:** This plan is the M2a spec.

## Global Constraints

- Work only on `shine/tw2012-character-select`.
- Do not modify or merge `main` or the proven `shine/tw2012-server-select` milestone.
- Do not copy historical executable/source implementation code; historical materials are behavioral/spec oracles only.
- Retail client-facing TW2012 wire behavior must match the oracle.
- Shine internal Login↔WM protocol may be clean/native and does not need historical compatibility.
- WorldManager runs as a console EXE for now.
- Stop M2a when the client successfully selects World 0 and connects to the WM player listener; character-select behavior is M2b.
- Preserve M1 login behavior and tests.

---

### Task 1: Lock the retail world-select contract

**Files:**
- Modify: `Shine/src/Protocol/TW2012/Opcodes.h`
- Modify: `Shine/src/Protocol/TW2012/LoginPackets.h`
- Modify: `Shine/src/Protocol/TW2012/LoginPackets.cpp`
- Modify: `Shine/tests/Protocol/TW2012OpcodeTests.cpp`
- Modify: `Shine/tests/Protocol/TW2012LoginPacketTests.cpp`

**Interfaces:**
- Produce `kWorldSelectRequest` = normalized `0x030B` / wire `0x0C0B`.
- Produce `kWorldSelectAck` = normalized `0x030C` / wire `0x0C0C`.
- Produce `EncodeWorldSelectAck(WorldStatus, std::string_view host, std::uint16_t port, std::string_view token)` with payload `status[1] + host[16] + port_le[2] + token[32] + zero_filler[32]`.

- [ ] Add failing opcode and 83-byte payload tests.
- [ ] Run CI and confirm only the new expectations fail.
- [ ] Implement the minimal constants/encoder.
- [ ] Run all tests green.

### Task 2: Add a testable world-transfer broker boundary to Login

**Files:**
- Create: `Shine/src/TW2012/Login/WorldTransferBroker.h`
- Modify: `Shine/src/TW2012/Login/Session.h`
- Modify: `Shine/src/TW2012/Login/Session.cpp`
- Create: `Shine/tests/TW2012/FakeWorldTransferBroker.h`
- Modify: `Shine/tests/TW2012/LoginSessionTests.cpp`

**Interfaces:**
- `WorldEndpoint { worldId, status, host, playerPort }`.
- `IWorldTransferBroker::FindWorld(std::uint8_t)` returns the live endpoint if registered.
- `IWorldTransferBroker::PrepareTransfer(std::uint8_t, std::uint32_t, std::string_view)` sends the account/token to WM.

- [ ] Add failing session test for authenticated `0x0C0B` payload `{0}`.
- [ ] Require the broker to receive account 6 and the same 32-character lowercase-hex token sent in the client ACK.
- [ ] Implement only the world-select handler and token generation.
- [ ] Keep the no-live-WM behavior as a disconnect, matching the old emulator milestone behavior.
- [ ] Run all tests green.

### Task 3: Implement the Shine-native Login↔WM control channel

**Files:**
- Create: `Shine/src/TW2012/Login/WorldControlProtocol.h/.cpp`
- Create: `Shine/src/TW2012/Login/WorldControlHub.h/.cpp`
- Modify: `Shine/src/TW2012/Login/Config.h/.cpp`
- Modify: `Shine/src/TW2012/Login/Server.h/.cpp`
- Modify: `Shine/config/tw2012-login.example.toml`
- Add portable protocol/config tests.

**Protocol:**
- WM→Login registration line: `REGISTER <worldId> <status> <host> <playerPort>\n`.
- Login→WM transfer line: `TRANSFER <accountId> <token>\n`.
- Login keeps the configured world list display independent from registration; registration is required only when the player selects a world.

- [ ] Add failing parser/encoder/config tests.
- [ ] Implement line parsing/validation and thread-safe live-world registration.
- [ ] Start the control listener on `127.0.0.1:9015` from Login.
- [ ] Wire `Session` to the concrete broker.
- [ ] Run all tests green.

### Task 4: Add outbound TCP connect support and the console WorldManager

**Files:**
- Create: `Shine/src/Net/TcpClient.h/.cpp`
- Create: `Shine/src/TW2012/WorldManager/Config.h/.cpp`
- Create: `Shine/src/TW2012/WorldManager/TransferRegistry.h/.cpp`
- Create: `Shine/src/TW2012/WorldManager/LoginControlClient.h/.cpp`
- Create: `Shine/src/TW2012/WorldManager/Server.h/.cpp`
- Create: `Shine/src/TW2012/WorldManager/main.cpp`
- Modify: `Shine/CMakeLists.txt`
- Add portable config/registry tests.

**Runtime:**
- Connect to Login control at `127.0.0.1:9015`.
- Register `world_id=0`, `status=2`, `player_host=127.0.0.1`, `player_port=9110`.
- Store each `TRANSFER account token` in `TransferRegistry`.
- Listen for retail client connections on `127.0.0.1:9110`.
- On player accept, send the same TW seed framing used by player services and log every raw receive chunk in hex so the next retail handshake can be identified without guessing.

- [ ] Add failing portable tests for config and transfer registry.
- [ ] Implement minimal production code.
- [ ] Build Windows x64 target `ShineTw2012WorldManager`.
- [ ] Run all portable and Windows tests green.

### Task 5: Package the M2a live-test ZIP

**Files:**
- Create: `Shine/config/tw2012-worldmanager.example.toml`
- Create: `Shine/tools/start-tw2012-worldmanager.cmd`
- Create: `Shine/docs/runbook/world-handoff.md`
- Modify: `.github/workflows/shine-tw2012.yml`

**Package contents:**
- `ShineTw2012Login.exe`
- `ShineTw2012WorldManager.exe`
- Login and WM TOML configs
- Login and WM launchers
- M2a runbook

- [ ] Make Actions run on `shine/tw2012-character-select`.
- [ ] Stage/upload an M2a Windows x64 artifact.
- [ ] Verify Ubuntu tests, Windows build/tests, package staging, and artifact upload.
- [ ] Download artifact, verify SHA-256, and provide ZIP to Josh.

## Live acceptance

1. Start Login console.
2. Start WorldManager console and confirm world 0 registration.
3. Launch the untouched TW2012 client and authenticate.
4. At native Server Select, choose Sweet Alliance.
5. Login logs `world selected id=0` and sends `0x0C0C` transfer ACK.
6. WM logs the prepared account/token and a retail client connection on 9110.
7. WM logs the first raw retail client traffic after its seed.
8. Stop. Do not implement Character Select until this boundary is proven live.
