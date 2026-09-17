# Ara 2016 World Handoff Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add the native Ara 2016 Login↔WorldManager and client→WorldManager handoff wire shapes without replacing or widening any earlier client profile.

**Architecture:** Keep the existing normalized transfer core and add an Ara 2016 wire adapter. The Login session already identifies Ara before authentication; that generation must travel through `WorldControlHub` into the native Login↔WM S2S hub so Login emits the 347-byte `WILLLOGIN_REQ`, WorldManager returns the 348-byte append-only ACK, and the WM player endpoint consumes the 320-byte `LOGINWORLD_REQ`. TW2012/TAW2009/BK2006/Shine2005 remain separate unchanged wire paths.

**Tech Stack:** C++20, CMake/CTest, existing Shine `Result`, `ByteVector`, frame codec, GitHub Actions Linux + Windows x64.

**Spec:** Native layout evidence in `SHINE_ENGINE_Fiesta_Offset_Layout_Ledger_2026-09-09.txt` plus recovered WorldManager/Login PDB dispatcher/type evidence.

## Global Constraints

- `NC_USER_WILLLOGIN_REQ` stays wire opcode `0x0C0D` and Ara payload size is exactly 347 bytes.
- Ara `WILLLOGIN_REQ`: client handle/header prefix bytes `0..1`, world number byte `2`, user number LE32 bytes `3..6`, user id `char[256]` bytes `7..262`, validation `64` bytes `263..326`, spawnapps `char[20]` bytes `327..346`.
- `NC_USER_WILLLOGIN_ACK` stays wire opcode `0x0C0E`; payload is request bytes `0..346` plus `ok` at offset `347`, total 348 bytes.
- `NC_USER_LOGINWORLD_REQ` stays wire opcode `0x0C0F`; Ara payload is `user[256] + validation[64]`, total 320 bytes.
- The same 64 validation bytes returned in Login `WORLDSELECT_ACK` must survive byte-for-byte through WILLLOGIN and LOGINWORLD validation.
- Preserve TW2012 89/90-byte WILLLOGIN, TW2012 82-byte LOGINWORLD, TAW2009 compact, BK2006 compact, and Shine2005 paths.
- Do not claim a checkpoint green until both Linux and Windows CI complete successfully.

---

### Task 1: Ara 2016 handoff packet contracts

**Files:**
- Create: `Shine/src/Protocol/Ara2016/WorldHandoffPackets.h`
- Create: `Shine/tests/Ara2016/WorldHandoffPacketTests.cpp`
- Modify: `Shine/tests/CMakeLists.txt`

**Interfaces:**
- Produces `Ara2016::WillLoginRequest`, `Ara2016::WillLoginAck`, `Ara2016::LoginWorldRequest`.
- Produces `EncodeWillLoginRequest`, `DecodeWillLoginRequest`, `EncodeWillLoginAck`, `DecodeWillLoginAck`, `EncodeLoginWorldRequest`, `ParseLoginWorldRequest`.

- [x] **Step 1: Write failing byte-contract tests**
- [x] **Step 2: Run CI and verify RED** — failed at the intended missing-header boundary.
- [x] **Step 3: Implement the minimal exact codec**
- [ ] **Step 4: Run CI and verify GREEN on Linux and Windows**
- [x] **Step 5: Commit** — `feat: add Ara 2016 world handoff codecs`.

### Task 2: Carry Ara transfer metadata through Login→WM S2S

**Files:**
- Modify: `Shine/src/TW2012/Login/WorldTransferBroker.h`
- Modify: `Shine/src/TW2012/Login/Session.h`
- Modify: `Shine/src/TW2012/Login/Session.cpp`
- Modify: `Shine/src/TW2012/Login/WorldControlHub.h`
- Modify: `Shine/src/TW2012/Login/WorldControlHub.cpp`
- Modify: `Shine/src/TW2012/Login/WorldManagerS2SHub.h`
- Modify: `Shine/src/TW2012/Login/WorldManagerS2SHub.cpp`
- Modify: `Shine/src/TW2012/Login/Server.cpp`
- Modify: `Shine/tests/TW2012/FakeWorldTransferBroker.h`
- Modify: `Shine/tests/Ara2016/LoginSessionTests.cpp`
- Add/update focused S2S tests under `Shine/tests/TW2012/` as needed.

**Interfaces:**
- Add an explicit transfer wire profile/generation plus `spawnApps`; never infer Ara from account-name length or packet contents.
- Preserve the existing old-profile transfer behavior by selecting the old 89/90-byte codec unless the Session explicitly requests Ara 2016.
- Normalize successful ACK back to the same 64-byte validation returned to `Session::HandleWorldSelect`.

- [ ] **Step 1: Add RED tests proving an Ara Session requests Ara transfer format and preserves `spawnapps`**
- [ ] **Step 2: Run CI and verify only the new contract fails**
- [ ] **Step 3: Add the smallest profile-aware broker request and Ara 347/348 encode/decode branch through `WorldControlHub` and `WorldManagerS2SHub`**
- [ ] **Step 4: Run full Linux + Windows CI**
- [ ] **Step 5: Commit as `feat: route Ara transfers over native WM S2S`**

### Task 3: Add Ara WorldManager player profile and 320-byte LOGINWORLD

**Files:**
- Modify: `Shine/src/TW2012/WorldManager/Config.h`
- Modify: `Shine/src/TW2012/WorldManager/Config.cpp`
- Modify: `Shine/src/TW2012/WorldManager/ClientProfileBridge.h`
- Modify: `Shine/src/TW2012/WorldManager/Server.cpp`
- Modify: `Shine/src/TW2012/WorldManager/TransferRegistry.h`
- Modify: `Shine/src/TW2012/WorldManager/TransferRegistry.cpp`
- Modify: `Shine/tests/TW2012/WorldManagerTests.cpp`
- Modify/add transfer registry and config tests.

**Interfaces:**
- Add `ClientProfile::Ara2016` / config string `ara2016`.
- `LoginWorldRequestOpcode(Ara2016)` remains `0x0C0F`.
- Ara registry consume compares full logical user identity plus exact 64-byte validation, then consumes once.
- Ara roster adaptation remains identity only if tests/evidence show no required 2016 roster conversion at this seam.

- [ ] **Step 1: Add RED config/profile/parser/consume tests**
- [ ] **Step 2: Verify RED**
- [ ] **Step 3: Implement Ara profile and 320-byte LOGINWORLD consumption**
- [ ] **Step 4: Run full Linux + Windows CI**
- [ ] **Step 5: Commit as `feat: add Ara WorldManager handoff profile`**

### Task 4: Runtime checkpoint

**Files:**
- Add/update Ara runtime config/package staging only after Tasks 1-3 are green.

**Interfaces:**
- Real Ara client path must show `0x0C0B → 0x0C0C → disconnect Login → WM seed → 0x0C0D/0x0C0E S2S correlation → client 0x0C0F accepted` before character roster work is called complete.

- [ ] **Step 1: Build Windows runtime artifact from green CI**
- [ ] **Step 2: Run real-client checkpoint and retain raw packet/log evidence**
- [ ] **Step 3: Fix only evidence-backed differences; repeat tests first for every correction**
- [ ] **Step 4: Record the runtime-confirmed boundary and commit the final Ara handoff checkpoint**
