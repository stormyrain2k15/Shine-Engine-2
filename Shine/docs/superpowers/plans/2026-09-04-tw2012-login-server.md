# TW2012 Login Server Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a new Windows-first C++20 TW2012 Sweet Alliance Login service that takes the retail client from TCP connect through SQL authentication to the native SERVER SELECT screen.

**Architecture:** Keep the new service under `Shine/src/TW2012/Login` and treat `Shine/src/Login` as reference-only. Reuse only the already-verified neutral frame/TW2012 packet/XOR primitives and neutral ODBC environment. The server sends plaintext responses, decrypts only client frame bodies with persistent XOR state, dispatches the emulator-proven opcodes without an invented protocol state machine, authenticates `username` + `serial`, and returns a config-backed world list with World ID 0.

**Tech Stack:** C++20, CMake, Winsock2 on Windows, SQL Server ODBC, existing Shine protocol primitives.

**Spec:** `Shine/docs/evidence/TW2012-login-contract.md`

## Global Constraints

- Work only on `shine/tw2012-server-select`; do not merge to main.
- `Shine/src/Login/*` is reference-only for this milestone.
- Retail TW2012 client and recovered `Emulator (1).zip` are the acceptance oracles.
- Milestone 1 stops when the native SERVER SELECT screen is rendered.
- Username and serial are independent 36-byte and 36-byte fields; validated credentials are `test` / `test`.
- Never log serial/password, UID, SID, or the SQL connection string.
- SQL connection string comes only from `SHINE_SQL_CONNECTION`.
- World ID is 0 for the current Sweet Alliance test configuration.

---

### Task 1: Lock the TW2012 core behavior with failing tests

**Files:**
- Create: `Shine/tests/TW2012/LoginSessionTests.cpp`
- Create: `Shine/tests/TW2012/InboundFrameStreamTests.cpp`
- Create: `Shine/tests/TW2012/LoginConfigTests.cpp`
- Create: `Shine/tests/TW2012/FakeConnection.h`
- Create: `Shine/tests/TW2012/FakeAccountRepository.h`
- Modify: `Shine/tests/CMakeLists.txt`

- [ ] Add tests for seed ACK, permissive version/XTrap/world-status dispatch, `test`/`test` authentication, exact World-0 world-list payload, failure mapping, malformed login handling, and secret-redacted diagnostics.
- [ ] Add fragmented/coalesced/extended inbound frame tests proving persistent XOR continuity.
- [ ] Add config parsing tests including World ID 0 and configurable procedure name.
- [ ] Run the tests and verify they fail because the new `TW2012/Login` production units do not exist.
- [ ] Commit the red tests.

### Task 2: Implement the portable TW2012 Login core

**Files:**
- Create: `Shine/src/TW2012/Login/AccountRepository.h`
- Create: `Shine/src/TW2012/Login/WorldDirectory.h`
- Create: `Shine/src/TW2012/Login/Session.h`
- Create: `Shine/src/TW2012/Login/Session.cpp`
- Reuse: `Shine/src/Protocol/TW2012/TW2012InboundFrameStream.h/.cpp`
- Create: `Shine/src/TW2012/Login/Config.h`
- Create: `Shine/src/TW2012/Login/Config.cpp`
- Modify: `Shine/CMakeLists.txt`

- [ ] Implement the minimum TW2012 Login production interfaces required by the tests and reuse the verified neutral protocol frame stream.
- [ ] Keep dispatch opcode-driven after connection initialization; do not impose version/login ordering.
- [ ] Decrypt only complete inbound frame bodies and preserve XOR position across frames and TCP fragments.
- [ ] Encode all outbound packets plaintext with the existing verified frame encoder.
- [ ] Run all portable tests and require green.
- [ ] Commit the core implementation.

### Task 3: Add SQL Server authentication for the TW2012 service

**Files:**
- Create: `Shine/src/TW2012/Login/SqlServerAccountRepository.h`
- Create: `Shine/src/TW2012/Login/SqlServerAccountRepository.cpp`
- Create: `Shine/tests/TW2012/SqlServerAccountRepositoryTests.cpp`
- Modify: `Shine/CMakeLists.txt`
- Modify: `Shine/tests/CMakeLists.txt`

- [ ] Write a failing test for output classification and procedure-name validation.
- [ ] Implement a TW-specific ODBC repository that binds `username` as parameter 1 and `serial` as parameter 2, then consumes the four historical outputs.
- [ ] Return backend-unavailable rather than leaking SQL diagnostics or secrets to the protocol layer.
- [ ] Run the repository tests and all portable tests.
- [ ] Commit the persistence adapter.

### Task 4: Add the Windows Login host

**Files:**
- Reuse: `Shine/src/Net/WinSockRuntime.*`, `TcpConnection.*`, `TcpServer.*`
- Create: `Shine/src/TW2012/Login/Server.h`
- Create: `Shine/src/TW2012/Login/Server.cpp`
- Create: `Shine/src/TW2012/Login/main.cpp`
- Create: `Shine/config/tw2012-login.toml`
- Modify: `Shine/CMakeLists.txt`

- [ ] Bind the configured IPv4 address/port and accept clients.
- [ ] Generate exactly one XOR position in `0..498` per connection and pass the same value to seed ACK and inbound decryption.
- [ ] Use a simple thread-per-client receive loop; feed arbitrary TCP chunks through the verified inbound frame stream and dispatch complete frames to `Session`.
- [ ] Load `SHINE_SQL_CONNECTION`; refuse startup if missing; never print it.
- [ ] Use the current config: `127.0.0.1:9010`, World 0, `Sweet Alliance`, status 2.
- [ ] Build the portable targets on Linux; Windows host compilation remains a required Windows verification step.
- [ ] Commit the host.

### Task 5: Verification and retail-client acceptance

- [ ] Configure and build with CMake.
- [ ] Run CTest and require all portable tests to pass.
- [ ] On Windows, build `ShineTw2012Login`, set `SHINE_SQL_CONNECTION`, and run with `config/tw2012-login.toml`.
- [ ] Launch the localhost-patched TW client with the existing BAT account flow using `test` / `test`.
- [ ] Acceptance is the native SERVER SELECT screen showing Sweet Alliance; stop before WorldManager/character work.
