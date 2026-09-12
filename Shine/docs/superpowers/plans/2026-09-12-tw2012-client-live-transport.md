# TW2012 Client Live Transport Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a Windows-only live TCP proof that drives the reconstructed TW2012 client from Login through WorldManager GameTime into CharacterSelect while preserving recovered client ownership boundaries.

**Architecture:** Keep all production state machines callback-driven and portable. Add only a clearly labeled live-test executable under `Client/ShMain/tests/live` that binds those callbacks to the existing shared Windows TCP implementation; do not invent a new production framework class or add anti-cheat vendor lifecycle code.

**Tech Stack:** C++20, CMake 3.20+, existing `FiestaClientCore`, existing `Shine::Net::WinSockRuntime`, `ConnectTcp`, `TcpConnection`, GitHub Actions Ubuntu + Windows runners.

**Spec:** `Shine/docs/superpowers/specs/2026-09-12-tw2012-client-live-transport-design.md`

## Global Constraints

- Work only on `client/tw2012-shmain`.
- Do not modify server implementation files.
- Do not change shared TW packet contracts for this milestone.
- Do not introduce a production `ClientSessionDriver` or equivalent invented source owner.
- Keep GameGuard/nProtect and XTrap2 vendor lifecycle outside this milestone; only the already-proven Login XTrap wire exchange remains active.
- Stop live execution at `LoginWorldState::CharacterSelect`.
- Do not fabricate the 960-byte Zone checksum block.

---

### Task 1: Add the Windows live-probe build target

**Files:**
- Modify: `Shine/Client/ShMain/CMakeLists.txt`
- Modify: `.github/workflows/tw2012-client-login-tdd.yml`
- Create: `Shine/Client/ShMain/tests/live/tw2012clientlive.cpp`

**Interfaces:**
- Consumes: `FiestaClientCore`, `Shine::Net::WinSockRuntime`, `Shine::Net::ConnectTcp`, `Shine::Net::TcpConnection`.
- Produces: Windows executable target `Tw2012ClientLiveProbe` that is compiled/link-checked by CI but not executed there.

- [ ] **Step 1: Write the failing build contract**

Add a Windows CI job that configures the standalone client project and builds only `Tw2012ClientLiveProbe`:

```yaml
  client-live-windows:
    runs-on: windows-latest
    steps:
      - uses: actions/checkout@v4
      - name: Configure client slice
        run: cmake -S Shine/Client/ShMain -B build-client-live
      - name: Build live probe
        run: cmake --build build-client-live --config Release --target Tw2012ClientLiveProbe
```

Do not create the target yet.

- [ ] **Step 2: Verify RED**

Push the workflow-only change and inspect the Windows job. Expected result: configuration succeeds or reaches generation, then build fails because target `Tw2012ClientLiveProbe` does not exist.

- [ ] **Step 3: Add the minimal WIN32 target**

Inside `Shine/Client/ShMain/CMakeLists.txt`, add a `WIN32`-guarded executable with the existing shared network sources:

```cmake
if(WIN32)
    add_executable(Tw2012ClientLiveProbe
        tests/live/tw2012clientlive.cpp
        ../../src/Net/WinSockRuntime.cpp
        ../../src/Net/TcpConnection.cpp
        ../../src/Net/TcpClient.cpp
    )
    target_link_libraries(Tw2012ClientLiveProbe PRIVATE FiestaClientCore ws2_32)
    target_include_directories(Tw2012ClientLiveProbe PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../src"
    )
    target_compile_options(Tw2012ClientLiveProbe PRIVATE /W4)
endif()
```

Start `tw2012clientlive.cpp` with a compile-only skeleton that includes the exact network and client headers and returns zero:

```cpp
#include "accountframework.h"
#include "launchoptions.h"
#include "loginworldnetframework.h"
#include "twloginidentity.h"

#include "Net/TcpClient.h"
#include "Net/TcpConnection.h"
#include "Net/WinSockRuntime.h"

int main() {
    return 0;
}
```

- [ ] **Step 4: Verify GREEN build surface**

Run the Windows CI job. Expected result: `Tw2012ClientLiveProbe` compiles and links successfully. Confirm the existing Ubuntu client-login job also remains green.

- [ ] **Step 5: Commit**

Commit message:

```text
build: add TW2012 live client probe target
```

---

### Task 2: Drive real Login TCP to WorldTransferReady

**Files:**
- Modify: `Shine/Client/ShMain/tests/live/tw2012clientlive.cpp`
- Test: existing `AccountFrameWorkTests`, `LaunchOptionsTests`, `TwLoginIdentityTests`

**Interfaces:**
- Consumes: `ParseLaunchOptions`, `BuildTwLoginIdentity`, `AccountFrameWork`, `TcpConnection::Send`, `TcpConnection::Receive`.
- Produces: live probe phase that returns a proven `WorldTransfer` from a real Login server connection.

- [ ] **Step 1: Add a compile-time/live-flow contract**

Implement a small file-local function signature before its body:

```cpp
Shine::Result<WorldTransfer> RunLogin(
    const LaunchOptions& options,
    const Shine::Protocol::TW2012::TwLoginIdentity& identity);
```

Call it from `main`. This intentionally creates a linker/compile RED until the body exists.

- [ ] **Step 2: Verify RED**

Build the Windows target. Expected result: unresolved or missing `RunLogin` implementation; existing portable tests remain green.

- [ ] **Step 3: Implement Login receive/state loop**

`RunLogin` must:

```cpp
// connect options.loginHost:options.loginPort
// AccountFrameWork send sink -> connection->Send(bytes)
// framework.OnConnected()
// receive into std::array<Shine::Byte, 4096>
// feed framework.ProcessNetMsg(received span)
// when ReadyForLogin: framework.TryUserLogin(identity) exactly once
// when WorldSelect: choose framework.worlds().front().id exactly once
// when WorldTransferReady: copy and return *framework.worldTransfer()
// when Failed: return Failure(framework.error())
// when socket Receive fails or returns 0: return Failure with the concrete socket error/disconnect reason
```

Reject an empty world list instead of indexing it. Do not add world-selection policy to production classes; first-world selection is only the live probe’s headless test policy.

- [ ] **Step 4: Verify GREEN**

Build the Windows live target and run the full portable CTest lane. Expected result: Windows link success and all existing Linux tests pass.

- [ ] **Step 5: Commit**

Commit message:

```text
feat: drive TW2012 Login over live TCP
```

---

### Task 3: Drive WorldManager TCP through GameTime to CharacterSelect

**Files:**
- Modify: `Shine/Client/ShMain/tests/live/tw2012clientlive.cpp`
- Test: existing `LoginWorldNetFrameWorkTests`, `LoginWorldGameTimeTests`

**Interfaces:**
- Consumes: `WorldTransfer`, `LoginWorldNetFrameWork`, `TcpConnection`.
- Produces: live proof that reaches `LoginWorldState::CharacterSelect` and returns the parsed session handle, GameTime, and avatar roster.

- [ ] **Step 1: Add the failing result surface**

Define a test-only result type and declaration:

```cpp
struct LiveCharacterSelect {
    std::uint16_t sessionHandle{};
    ClientGameTime gameTime{};
    std::vector<ClientAvatarInfo> avatars;
};

Shine::Result<LiveCharacterSelect> RunWorldManager(const WorldTransfer& transfer);
```

Call it from `main` after `RunLogin`, before implementing the body.

- [ ] **Step 2: Verify RED**

Build the Windows target. Expected result: missing `RunWorldManager` implementation while the portable client tests remain green.

- [ ] **Step 3: Implement WM receive/state loop**

`RunWorldManager` must:

```cpp
// connect transfer.host:transfer.port
// LoginWorldNetFrameWork send sink -> connection->Send(bytes)
// framework.OnConnected()
// receive and feed ProcessNetMsg
// framework itself sends LOGINWORLD_REQ after seed
// framework itself sends empty GAMETIME_REQ after LOGINWORLD_ACK
// when CharacterSelect: require gameTime().has_value(), then copy
//   sessionHandle(), gameTime(), avatars() into LiveCharacterSelect
// when Failed: return Failure(framework.error())
// connection errors/disconnects return concrete Failure
```

Do not add XTrap2 or GameGuard traffic here. If the live server later proves either is required, that becomes a separate evidence-backed task.

- [ ] **Step 4: Print deterministic success output**

On success print only useful proof fields:

```text
TW2012_CLIENT_LIVE=CHARACTER_SELECT
session_handle=<n>
game_time=<hh>:<mm>:<ss>
avatars=<count>
slot=<slot> char_no=<n> name=<name>
```

Never print transfer validation/GUID, tokens, or anti-cheat material.

- [ ] **Step 5: Verify GREEN**

Run Windows target build and full portable CTest. Expected result: all compile/tests green. CI does not run the probe against a network server.

- [ ] **Step 6: Commit**

Commit message:

```text
feat: drive TW2012 WorldManager over live TCP
```

---

### Task 4: Final regression and evidence check

**Files:**
- No production source changes expected.
- Inspect: `.github/workflows/tw2012-client-login-tdd.yml`
- Inspect: `Shine/Client/ShMain/tests/live/tw2012clientlive.cpp`

**Interfaces:**
- Consumes: all prior tasks.
- Produces: verified live-probe build with no accidental server/vendor coupling.

- [ ] **Step 1: Run the complete Ubuntu client test lane**

```text
cmake -S Shine/Client/ShMain -B build-client
cmake --build build-client --config Release --parallel 2
ctest --test-dir build-client --output-on-failure
```

Expected: every registered portable client test passes.

- [ ] **Step 2: Run Windows compile/link lane**

```text
cmake -S Shine/Client/ShMain -B build-client-live
cmake --build build-client-live --config Release --target Tw2012ClientLiveProbe
```

Expected: target builds successfully on `windows-latest`.

- [ ] **Step 3: Review scope**

Confirm the diff contains no modifications under server implementations, no shared protocol edits, no GameGuard/XTrap vendor binary loading, and no Zone fake checksum data.

- [ ] **Step 4: Record the next boundary**

The next implementation plan begins from CharacterSelect and must first restore/generate the proven 960-byte TW SHN checksum block before adding the live Zone connection. Do not make Zone accept a fabricated block merely to advance the harness.

- [ ] **Step 5: Commit any verification-only workflow adjustment if needed**

If no adjustment is needed, do not create an empty commit.
