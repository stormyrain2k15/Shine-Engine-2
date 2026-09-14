# Shine Online V2 (2006) Login Adapter Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Accept the September 2006 client's native `0x0C06` 16-byte ID + 16-byte password login request and feed it into the existing emulator's authenticated world/character/zone path without duplicating downstream services.

**Architecture:** Add a generation-specific V2_2006 login packet parser and a legacy credential method on the existing account repository. Extend the existing `Shine::Login::LoginSession` dispatcher to accept either the V2 `0x0C06` request or the existing TW2012 `0x0C3D` request, then converge both paths on the same existing success/failure/world-list state transitions.

**Tech Stack:** C++20, CMake, existing Shine frame codec, existing `Shine::Login` session, existing ODBC account repository, current focused C++ test executables.

**Spec:** `Shine/docs/superpowers/specs/2026-09-13-shine-v2-2006-compat-design.md`

## Global Constraints

- Do not add a second WorldManager, Character, Zone, NPC, map, or movement implementation.
- V2 wire login is `0x0C06` with exactly 32 payload bytes: `ID[16] + Password[16]`.
- Existing post-auth USER contracts remain `0x0C09`, `0x0C0A`, `0x0C0B`, `0x0C0C`, `0x0C1B`, and `0x0C1C`.
- Do not require SHN parity/checksum validation for V2.
- Do not log passwords.
- Existing TW2012 login behavior and tests must remain unchanged.

---

### Task 1: V2_2006 login packet contract

**Files:**
- Create: `Shine/src/Protocol/V2_2006/LoginPackets.h`
- Create: `Shine/src/Protocol/V2_2006/LoginPackets.cpp`
- Create: `Shine/tests/Protocol/V2_2006LoginPacketTests.cpp`
- Modify: `Shine/CMakeLists.txt`
- Modify: `Shine/tests/CMakeLists.txt`

**Interfaces:**
- Produces: `Shine::Protocol::V2_2006::LegacyLoginIdentity { std::string accountId; std::string password; }`
- Produces: `inline constexpr std::uint16_t kLoginRequestWire = 0x0C06`
- Produces: `Result<LegacyLoginIdentity> ParseLoginRequest(ByteView payload)`

- [ ] **Step 1: Write the failing parser tests**

Create tests that build exactly 32 bytes, place `crystal` in bytes `0..15`, place `fiesta` in bytes `16..31`, and assert both values parse without trailing NULs. Add rejection cases for 31 and 33 bytes and a case proving embedded bytes before the first trailing NUL are preserved while only trailing NUL padding is removed.

```cpp
ByteVector payload(32, 0);
std::copy_n("crystal", 7, payload.begin());
std::copy_n("fiesta", 6, payload.begin() + 16);
auto parsed = ParseLoginRequest(payload);
CHECK(parsed.ok());
CHECK(parsed.value().accountId == "crystal");
CHECK(parsed.value().password == "fiesta");
```

- [ ] **Step 2: Register the test target and run it to verify failure**

Add `src/Protocol/V2_2006/LoginPackets.cpp` to `ShineProtocol` and register `V2_2006LoginPacketTests` against `ShineProtocol`.

Run:

```bash
cmake --build --preset windows-debug --target V2_2006LoginPacketTests
ctest --preset windows-debug -R V2_2006LoginPacketTests --output-on-failure
```

Expected: build/test failure until the new header/parser exists.

- [ ] **Step 3: Implement the minimal parser**

Implement a fixed-width ASCII/byte-field reader that returns strings trimmed at the first NUL within each 16-byte field. Reject any payload whose size is not exactly 32 bytes. Keep V2 constants and types entirely under `Protocol::V2_2006`.

- [ ] **Step 4: Run the parser test and full protocol tests**

Run the V2 packet test, then existing `FrameCodecTests` and `TW2012LoginPacketTests`.

Expected: all PASS.

- [ ] **Step 5: Commit**

```bash
git add Shine/src/Protocol/V2_2006 Shine/tests/Protocol/V2_2006LoginPacketTests.cpp Shine/CMakeLists.txt Shine/tests/CMakeLists.txt
git commit -m "feat: add Shine V2 2006 login packet parser"
```

---

### Task 2: Legacy credential authentication seam

**Files:**
- Modify: `Shine/src/Login/AccountRepository.h`
- Modify: `Shine/src/Persistence/SqlServerAccountRepository.h`
- Modify: `Shine/src/Persistence/SqlServerAccountRepository.cpp`
- Modify: `Shine/tests/Login/FakeAccountRepository.h`
- Modify: `Shine/tests/Persistence/SqlServerAccountRepositoryTests.cpp`

**Interfaces:**
- Consumes: `Protocol::V2_2006::LegacyLoginIdentity`
- Produces: `IAccountRepository::AuthenticateLegacySession(const Protocol::V2_2006::LegacyLoginIdentity&) -> AuthResult`

- [ ] **Step 1: Extend the fake repository and persistence tests first**

Add a separate legacy-call counter and last-legacy-identity field to `FakeAccountRepository`. Add a persistence test proving the legacy path feeds `accountId` as stored-procedure parameter 1 and `password` as stored-procedure parameter 2, using the same output classification as the existing TW path.

- [ ] **Step 2: Run the affected tests and verify compile failure**

Run:

```bash
cmake --build --preset windows-debug --target LoginSessionTests SqlServerAccountRepositoryTests
ctest --preset windows-debug -R "LoginSessionTests|SqlServerAccountRepositoryTests" --output-on-failure
```

Expected: compile failure because `AuthenticateLegacySession` does not exist yet.

- [ ] **Step 3: Add the repository interface method**

Add:

```cpp
virtual AuthResult AuthenticateLegacySession(
    const Protocol::V2_2006::LegacyLoginIdentity& identity) = 0;
```

Update `SqlServerAccountRepository` and the fake repository accordingly.

- [ ] **Step 4: Reuse the existing SQL execution body without fabricating TW launcher fields**

Refactor the SQL call body into one private helper taking `std::string_view user` and `std::string_view credential`. Have `AuthenticateTwSession` pass `identity.username` and `identity.serial`; have `AuthenticateLegacySession` pass `identity.accountId` and `identity.password`.

Both methods must retain the existing six-parameter stored procedure call and `ClassifyLoginOutputs` behavior.

- [ ] **Step 5: Run persistence and login tests**

Expected: existing TW tests remain PASS and the new legacy repository test passes.

- [ ] **Step 6: Commit**

```bash
git add Shine/src/Login/AccountRepository.h Shine/src/Persistence/SqlServerAccountRepository.* Shine/tests/Login/FakeAccountRepository.h Shine/tests/Persistence/SqlServerAccountRepositoryTests.cpp
git commit -m "feat: add legacy account authentication seam"
```

---

### Task 3: Converge V2 login into the existing session

**Files:**
- Modify: `Shine/src/Login/LoginSession.h`
- Modify: `Shine/src/Login/LoginSession.cpp`
- Modify: `Shine/tests/Login/LoginSessionTests.cpp`

**Interfaces:**
- Consumes: `Protocol::V2_2006::kLoginRequestWire`
- Consumes: `Protocol::V2_2006::ParseLoginRequest`
- Consumes: `IAccountRepository::AuthenticateLegacySession`
- Reuses unchanged: TW2012 `kLoginAck`, `kLoginFailAck`, world-list encoding, session states, and world-status behavior.

- [ ] **Step 1: Write failing V2 session tests**

Add a test that performs the existing connection + `kVersionRequest` startup, then sends frame opcode `0x0C06` with `crystal`/`fiesta` packed into 32 bytes. Configure the fake repository to accept account 42 and assert:

```cpp
CHECK(repo.legacyCalls == 1);
CHECK(repo.twCalls == 0);
CHECK(repo.lastLegacy.accountId == "crystal");
CHECK(repo.lastLegacy.password == "fiesta");
CHECK(session.accountId() == 42);
CHECK(session.state() == LoginSessionState::WorldListSent);
CHECK(DecodeSent(conn.sent.back()).opcode == kLoginAck.wire);
```

Also assert the joined diagnostics do not contain `fiesta`.

Add a rejected-login test and assert the outbound opcode remains existing `kLoginFailAck.wire` (`0x0C09`). Add a malformed 31-byte V2 payload test and assert the session closes without calling either repository method.

- [ ] **Step 2: Run `LoginSessionTests` and verify failure**

Expected: failure because the session does not dispatch `0x0C06` yet.

- [ ] **Step 3: Add a dedicated V2 handler and shared auth-result finalizer**

Add private methods:

```cpp
void HandleLegacyLogin(const Protocol::Frame& frame);
void FinishAuthentication(const AuthResult& result);
```

`OnFrame` must dispatch `Protocol::V2_2006::kLoginRequestWire` to `HandleLegacyLogin` while leaving the existing TW2012 branch intact.

Both `HandleLogin` and `HandleLegacyLogin` require `LoginSessionState::AwaitingLogin`. Each parses with its own generation-specific parser and calls its own repository method. Both then call `FinishAuthentication`, which owns the existing accepted/rejected response logic and world-list state transition.

- [ ] **Step 4: Run focused and regression tests**

Run:

```bash
cmake --build --preset windows-debug --target LoginSessionTests TW2012LoginSessionTests
ctest --preset windows-debug -R "LoginSessionTests|TW2012LoginSessionTests|V2_2006LoginPacketTests" --output-on-failure
```

Expected: all PASS.

- [ ] **Step 5: Run the full test suite**

Run:

```bash
ctest --preset windows-debug --output-on-failure
```

Expected: no TW2012 regressions.

- [ ] **Step 6: Commit**

```bash
git add Shine/src/Login/LoginSession.* Shine/tests/Login/LoginSessionTests.cpp
git commit -m "feat: accept Shine V2 2006 login requests"
```

---

### Task 4: Retail 2006 acceptance run

**Files:**
- No protocol/service duplication.
- Modify documentation only if the retail run reveals an additional proven startup delta.

**Interfaces:**
- Uses the existing emulator executable/service topology.
- Uses the unmodified September 2006 client.

- [ ] **Step 1: Start the existing emulator services with the same world/character/zone content used by the working TW2012 path.**

- [ ] **Step 2: Point the 2006 client at the login endpoint and capture concise login diagnostics.**

Expected first USER sequence:

```text
client -> server 0x0C01 version/startup request
server -> client 0x0C03 allowed ACK
client -> server 0x0C06 ID[16] + Password[16]
server -> client 0x0C0A existing world-list ACK
```

- [ ] **Step 3: Select the existing world.**

Expected existing sequence includes `0x0C0B` request and `0x0C0C` ACK.

- [ ] **Step 4: Continue through the existing character and Zone services without V2-specific forks.**

Success is the existing character entering the existing map with existing NPCs visible and movement functioning.

- [ ] **Step 5: Record only proven additional differences if the retail client stops after the login boundary.**

Do not preemptively add generation-specific WorldManager/Zone behavior.
