# TW2012 Client Login Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build the first runnable Sweet Alliance client networking slice under the recovered `Client/ShMain` tree, from Login seed through a parsed WorldManager transfer endpoint.

**Architecture:** `AccountFrameWork` owns the initial login state machine, with its network send/receive methods implemented in `accountframenet.cpp` to match PDB ownership. The client reuses the proven Shine frame/opcode/XOR contracts read-only and keeps its own standalone CMake project so concurrent server work is untouched.

**Tech Stack:** C++20, CMake, existing Shine frame codec/TW2012 opcode definitions/XOR cipher, platform-neutral unit tests.

**Spec:** `docs/superpowers/specs/2026-09-10-tw2012-client-login-design.md`

## Global Constraints

- Target behavior is TW / Sweet Alliance 2012.
- Later PDB evidence supplies names/layouts/ownership only where TW runtime does not contradict it.
- Preserve the recovered `Client/ShMain` source home and PDB-backed filenames.
- Do not modify server service implementation while the parallel server finalization is active.
- Treat existing `src/Protocol/**` as read-only inputs during this slice.
- Do not add Gamebryo integration yet.

---

### Task 1: Standalone client build and RED test harness

**Files:**
- Create: `Client/ShMain/CMakeLists.txt`
- Create: `Client/ShMain/tests/CMakeLists.txt`
- Create: `Client/ShMain/tests/accountframeworktests.cpp`

**Interfaces:**
- Consumes: `Shine::Protocol::Frame`, `EncodeFrame`, `DecodeFrame`, `ProbeFrame`, TW2012 opcodes, `XorCipher`.
- Produces: failing tests that define the `AccountFrameWork` login-state API.

- [ ] **Step 1: Create the standalone CMake project**

Compile the client tests against `../../src/Protocol/FrameCodec.cpp` and `../../src/Protocol/TW2012/XorCipher.cpp` with include root `../../src`. Do not edit the root CMake file.

- [ ] **Step 2: Write RED tests**

Tests instantiate `AccountFrameWork` with a byte-send callback and verify seed/version/XTrap/login/world-list/world-select behavior from the design spec.

- [ ] **Step 3: Run the client tests and verify RED**

Run:

```bash
cmake -S Client/ShMain -B build-client
cmake --build build-client
ctest --test-dir build-client --output-on-failure
```

Expected: compile failure because `AccountFrameWork` does not yet exist.

### Task 2: PDB-owned AccountFrameWork state core

**Files:**
- Create: `Client/ShMain/accountframework.h`
- Create: `Client/ShMain/accountframework.cpp`

**Interfaces:**
- Produces: `AccountFrameWork`, `AccountState`, `WorldEntry`, `WorldTransfer`.
- Public behavior: `OnConnected()`, `ProcessNetMsg(ByteView)`, `TryUserLogin(...)`, `WorldSelectOk(uint8_t)`, state/world/transfer/error accessors.

- [ ] **Step 1: Implement state/data definitions**

Use only the states and packet layouts in the design spec.

- [ ] **Step 2: Implement receive accumulation and server-frame dispatch**

Decode seed/version/XTrap/login/world-status/world-select ACK frames and reject malformed payloads deterministically.

- [ ] **Step 3: Keep packet-send methods declared but implemented in `accountframenet.cpp`**

This preserves recovered source ownership.

### Task 3: PDB-owned AccountFrameNet send path

**Files:**
- Create: `Client/ShMain/accountframenet.cpp`

**Interfaces:**
- Implements `AccountFrameWork::NcUserVersionReq`, `NcUserXtrapReq`, `NcUserLoginReq`, `NcUserWorldStatusReq`, `NcUserWorldSelectReq`, plus the internal encoded/encrypted send helper.

- [ ] **Step 1: Implement exact fixed-width TW login packing**

100 bytes = 36 username + 36 serial + 20 UID + 8 SID, zero padded and rejected if oversized/non-ASCII.

- [ ] **Step 2: Encode client frames with existing Shine `EncodeFrame`**

After seed negotiation, encrypt the complete encoded outbound frame through `XorCipher` before invoking the send callback.

- [ ] **Step 3: Implement version, XTrap, login, world-status, and world-select requests**

Use only existing TW2012 opcode constants.

### Task 4: GREEN verification

**Files:**
- Modify as required only under `Client/ShMain/**`.

- [ ] **Step 1: Run the focused client tests**

```bash
cmake -S Client/ShMain -B build-client
cmake --build build-client
ctest --test-dir build-client --output-on-failure
```

Expected: PASS.

- [ ] **Step 2: Verify source ownership names against Fiesta.pdb extraction**

Confirm `accountframework.cpp/.h` and `accountframenet.cpp` remain exact recovered names.

- [ ] **Step 3: Commit the green slice**

Commit message:

```text
feat: reconstruct TW2012 client login state machine
```

### Task 5: Next-slice seam only

**Files:**
- Create only if required for compile-time seam: `Client/ShMain/loginworldnetframework.h`

**Interfaces:**
- Consumes `WorldTransfer` from `AccountFrameWork`.
- Does not yet connect or send WorldManager traffic.

- [ ] **Step 1: Define the handoff input without implementing the WM protocol**

This keeps the next ownership boundary explicit while preventing scope creep into character select/Zone work.
