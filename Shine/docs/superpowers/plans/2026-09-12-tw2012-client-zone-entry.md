# TW2012 Client Zone Entry Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Extend the Windows-only TW2012 live client probe from CharacterSelect through real character login and the retail Zone MAP_LOGIN handshake using actual decoded-SHN MD5 checksums.

**Architecture:** Preserve production framework ownership. `CharSelectFrameWork` and `ZoneLoginNetFrameWork` remain callback-driven production state machines. A Windows-only test harness retains the real WorldManager TCP session, computes the proven 30-file checksum block under `tests/live`, then drives a real Zone TCP connection. The temporary checksum helper stays test-only until the recovered shared `CSCode\DataReader` owner can be restored without colliding with parallel server work.

**Tech Stack:** C++20, CMake 3.20+, existing `FiestaClientCore`, existing `Shine::Net::TcpConnection`, existing TW2012 frame/XOR code, Windows live-probe build lane.

**Spec:** `Shine/docs/superpowers/specs/2026-09-12-tw2012-client-zone-entry-design.md`

## Global Constraints

- Work only on `client/tw2012-shmain`.
- Do not modify `Server/**`.
- Treat `Shine/src/Protocol/**` as read-only input.
- Do not fabricate or zero-fill the 960-byte SHN checksum block.
- Do not reconnect WorldManager for character selection.
- Keep GameGuard/nProtect/XTrap2 vendor lifecycle out of this slice.
- Headless first-avatar selection is live-probe policy only.
- Keep the numeric MAP_LOGIN failure code `0x0147` numeric until a symbolic name is proven.

---

### Task 1: Recover MAP_LOGIN failure behavior in `ZoneLoginNetFrameWork`

**Files:**
- Modify: `Shine/Client/ShMain/zoneloginnetframework.h`
- Modify: `Shine/Client/ShMain/zoneloginnetframework.cpp`
- Modify: `Shine/Client/ShMain/tests/zoneloginnetframeworktests.cpp`

**Interfaces:**
- Consumes: existing `kMapLoginFailAck.wire` opcode.
- Produces: `mapLoginError()` and `wrongDataFileIndex()` evidence surfaces.

- [ ] **Step 1: Write the failing test**

Add a test that drives the framework to `AwaitingMapLoginAck`, sends `kMapLoginFailAck` with payload `{0x47, 0x01, 0x1D}`, then asserts:

```cpp
CHECK(zoneLogin.state() == ZoneLoginState::Failed);
CHECK(zoneLogin.mapLoginError() == 0x0147);
CHECK(zoneLogin.wrongDataFileIndex().has_value());
CHECK(*zoneLogin.wrongDataFileIndex() == 0x1D);
CHECK(!zoneLogin.error().empty());
```

Also add a malformed two-byte failure ACK case and require failure without reading a nonexistent index.

- [ ] **Step 2: Verify RED**

Run the portable client test lane. Expected: compilation fails because the new getters do not exist.

- [ ] **Step 3: Implement minimal production behavior**

In `zoneloginnetframework.h` add:

```cpp
[[nodiscard]] std::uint16_t mapLoginError() const noexcept { return mapLoginError_; }
[[nodiscard]] const std::optional<std::uint8_t>& wrongDataFileIndex() const noexcept {
    return wrongDataFileIndex_;
}
```

Add members:

```cpp
std::uint16_t mapLoginError_{};
std::optional<std::uint8_t> wrongDataFileIndex_;
```

Add `On_NC_MAP_LOGINFAIL_ACK`. It must require `AwaitingMapLoginAck`, require exactly three payload bytes, parse `u16 err + u8 index`, store both fields, and call `Fail` with a concrete numeric error message. Reset these fields in `OnConnected()`.

Dispatch `kMapLoginFailAck.wire` to this handler.

- [ ] **Step 4: Verify GREEN**

Run full portable CTest. Expected: all tests pass.

- [ ] **Step 5: Commit**

Commit message:

```text
feat: recover TW2012 MAP_LOGIN failure handling
```

---

### Task 2: Add a test-only real TW2012 SHN checksum builder

**Files:**
- Create: `Shine/Client/ShMain/tests/live/tw2012shnchecksum.h`
- Create: `Shine/Client/ShMain/tests/live/tw2012shnchecksum.cpp`
- Create: `Shine/Client/ShMain/tests/tw2012shnchecksumtests.cpp`
- Modify: `Shine/Client/ShMain/CMakeLists.txt`

**Interfaces:**
- Produces:

```cpp
Shine::Result<Shine::ByteVector> BuildTw2012ShnChecksumBlock(
    const std::filesystem::path& dataRoot);
```

The result is exactly 960 bytes of lowercase ASCII MD5 text in recovered TW file order.

- [ ] **Step 1: Write a deterministic failing checksum test**

The test creates a temporary synthetic SHN-like file with a valid declared size at `0x20`, encrypts its `0x24..EOF` body using the involutive recovered rolling-XOR routine, then calls the helper and verifies the helper's per-file digest logic against a fixed known MD5 vector. The production change that makes this pass is the decoded-file MD5 implementation; do not assert only on helper internals.

Also test that a missing protected file returns `Failure` naming that file instead of creating zero digest bytes.

- [ ] **Step 2: Verify RED**

Build tests. Expected: missing checksum helper/header.

- [ ] **Step 3: Implement the recovered decoder and MD5**

Implement under `tests/live` only:

```cpp
void DecodeShnBody(Shine::MutableByteView body) {
    Shine::Byte key = static_cast<Shine::Byte>(body.size());
    for (std::size_t k = body.size(); k > 0; --k) {
        const std::size_t i = k - 1;
        body[i] ^= key;
        Shine::Byte next = static_cast<Shine::Byte>((i & 0x0FU) + 0x55U);
        next ^= static_cast<Shine::Byte>(i * 11U);
        next ^= key;
        next ^= 0xAAU;
        key = next;
    }
}
```

For each file, read declared size from offset `0x20`, trim, decode `0x24..EOF`, MD5 the whole decoded image, and append lowercase 32-byte hex.

The protected file array must contain exactly the 30 filenames from the design spec, in that order.

Use a small local C++ MD5 implementation inside this test-only helper; do not add an external package dependency and do not modify shared protocol/data code.

- [ ] **Step 4: Verify GREEN**

Run `Tw2012ShnChecksumTests` and then full CTest. Expected: pass on Ubuntu and Windows.

- [ ] **Step 5: Commit**

Commit message:

```text
feat: build real TW2012 SHN checksum block
```

---

### Task 3: Retain the WorldManager connection through character selection

**Files:**
- Modify: `Shine/Client/ShMain/tests/live/tw2012clientlive.cpp`

**Interfaces:**
- Consumes: `LoginWorldNetFrameWork::worldMgrNet()`, `CharSelectFrameWork`.
- Produces a test-only live session that owns both `std::unique_ptr<Shine::Net::TcpConnection>` and `std::shared_ptr<Net>` until Zone transfer is obtained.

- [ ] **Step 1: Add the failing live-surface contract**

Replace the old value-only `LiveCharacterSelect` result with a session object that includes:

```cpp
struct LiveWorldSession {
    std::unique_ptr<Shine::Net::TcpConnection> connection;
    std::shared_ptr<Net> worldMgrNet;
    std::uint16_t sessionHandle{};
    ClientGameTime gameTime{};
    std::vector<ClientAvatarInfo> avatars;
};

Shine::Result<ZoneTransfer> RunCharacterSelect(LiveWorldSession& session);
```

Call `RunCharacterSelect` from `main` before adding its body. Expected Windows link RED.

- [ ] **Step 2: Verify RED**

Build only `Tw2012ClientLiveProbe` on Windows CI. Expected unresolved `RunCharacterSelect` implementation while portable tests remain green.

- [ ] **Step 3: Preserve the socket correctly**

In `RunWorldManager`, create the `Net` explicitly so its send sink captures `TcpConnection* connectionPtr = connection.get()`. Construct `LoginWorldNetFrameWork` with that shared `Net`. On CharacterSelect, move the `unique_ptr<TcpConnection>` and the same shared `Net` into `LiveWorldSession`.

Do not reconnect.

- [ ] **Step 4: Implement first-avatar character selection**

`RunCharacterSelect` must:

```cpp
// reject null connection/net and empty avatar list
// construct CharSelectFrameWork(session.worldMgrNet, session.sessionHandle, session.avatars)
// SelectSlot(session.avatars.front().slot) exactly once
// receive from session.connection and feed framework.ProcessNetMsg
// on ZoneTransferReady require zoneTransfer().has_value() and return a copy
// on Failed return framework.error()
// socket error/disconnect returns concrete Failure
```

- [ ] **Step 5: Verify GREEN**

Windows live target links. Full portable CTest remains green.

- [ ] **Step 6: Commit**

Commit message:

```text
feat: keep TW2012 WorldManager session through character select
```

---

### Task 4: Drive the real Zone handshake with actual SHN digests

**Files:**
- Modify: `Shine/Client/ShMain/tests/live/tw2012clientlive.cpp`
- Modify: `Shine/Client/ShMain/CMakeLists.txt`

**Interfaces:**
- Consumes: `BuildTw2012ShnChecksumBlock`, `ZoneTransfer`, `ZoneLoginNetFrameWork`.
- Produces: live proof reaching `ZoneLoginState::MapLoginCompleteSent`.

- [ ] **Step 1: Add the failing Zone live contract**

Declare and call before implementation:

```cpp
struct LiveZoneReady {
    Shine::Protocol::TW2012::MapLoginAck mapLogin;
};

Shine::Result<LiveZoneReady> RunZone(
    const ZoneTransfer& transfer,
    Shine::ByteVector checksum);
```

Expected Windows link RED.

- [ ] **Step 2: Verify RED**

Build Windows live target. Expected missing `RunZone` definition.

- [ ] **Step 3: Implement Zone TCP loop**

`RunZone` must connect `transfer.host:transfer.port`, bind `ZoneLoginNetFrameWork` send sink to the Zone TCP connection, call `OnConnected()`, receive into 4096 bytes, and feed `ProcessNetMsg`.

Return failure on framework `Failed`, socket error, or disconnect. On `MapLoginCompleteSent`, require `mapLogin().has_value()` and return the parsed ACK.

- [ ] **Step 4: Require a real data root**

Before character selection/Zone connection, read `TW2012_DATA_ROOT` using `std::getenv`. If missing/empty, fail with:

```text
TW2012_DATA_ROOT must point to the directory containing the TW2012 protected SHN files
```

Call `BuildTw2012ShnChecksumBlock(dataRoot)` and abort on failure. Never substitute zero bytes.

- [ ] **Step 5: Print deterministic Zone success output**

Replace the final success marker with:

```text
TW2012_CLIENT_LIVE=ZONE_LOGIN_COMPLETE
character_handle=<n>
zone_x=<n>
zone_y=<n>
```

Do not print transfer validation, GUIDs, tokens, anti-cheat material, or raw checksum bytes.

- [ ] **Step 6: Verify GREEN**

Windows live target builds; Ubuntu full CTest is green. CI compile-checks but does not run against network services.

- [ ] **Step 7: Commit**

Commit message:

```text
feat: drive TW2012 client through real Zone login
```

---

### Task 5: Final regression and scope verification

**Files:**
- Inspect all files changed by Tasks 1-4.

- [ ] **Step 1: Run complete Ubuntu portable lane**

```text
cmake -S Shine/Client/ShMain -B build-client
cmake --build build-client --config Release --parallel 2
ctest --test-dir build-client --output-on-failure
```

Expected: every registered test passes.

- [ ] **Step 2: Run Windows live build lane**

```text
cmake -S Shine/Client/ShMain -B build-client-live
cmake --build build-client-live --config Release --target Tw2012ClientLiveProbe
```

Expected: successful compile/link.

- [ ] **Step 3: Review diff scope**

Confirm:

- no `Server/**` changes
- no `Shine/src/Protocol/**` changes
- no anti-cheat vendor DLL loading
- no fake checksum fallback
- no WorldManager reconnect
- checksum helper remains under `tests/live`

- [ ] **Step 4: Record next boundary**

Next work begins after `MAP_LOGINCOMPLETE` and must recover retail post-login Zone bootstrap/GameFrameWork ownership before accepting arbitrary gameplay frames.
