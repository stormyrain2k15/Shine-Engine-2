# TW2012 Gameplay Persistence Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the capture-proven item/storage gameplay lane durable through Character and GameLog, with no Zone-direct database ownership.

**Architecture:** Zone performs client-facing runtime sequencing and sends mutation requests over authenticated S2S. Character executes the original database procedures and returns ITEMDB success/failure; GameLog persists the committed gameplay event. Character login/reload streams durable items back to the runtime.

**Tech Stack:** C++20, existing Shine frame/S2S codecs, ODBC SQL Server, CMake/CTest, GitHub Actions.

**Spec:** `Shine/docs/superpowers/specs/2026-09-08-tw2012-persistence-design.md`

## Global Constraints

- TW2012 retail capture and target-era evidence override older layouts.
- Original Character/GameLog database procedures are persistence authority.
- Zone must not write Character/GameLog SQL directly.
- Do not invent unproven packet bodies.
- Preserve current `main` login/map/NPC/combat regressions.
- SoulStone remains excluded.

---

### Task 1: Pin the item persistence wire contracts

**Files:**
- Create: `Shine/src/Protocol/TW2012/ItemDbPackets.h`
- Create: `Shine/src/Protocol/TW2012/ItemDbPackets.cpp`
- Modify: `Shine/src/Protocol/TW2012/Opcodes.h`
- Test: `Shine/tests/TW2012/ItemDbPacketsTests.cpp`

**Interfaces:**
- Consumes: recovered ITEMDB PDB layouts, long retail client transaction ordering, `NETPACKETZONEHEADER` routing conventions.
- Produces: typed decode/encode functions for the subset proven by evidence, beginning with relocation/open-storage and expanding to buy/sell/equip/use as each exact layout is pinned.

- [ ] Add exact fixture tests for each proven request/ACK body and verify they fail before the codec exists.
- [ ] Implement packed codecs with exact size validation and no semantic guessing.
- [ ] Add opcode definitions and CMake test target.
- [ ] Run the focused codec tests to green.

### Task 2: Add Character item/storage persistence

**Files:**
- Modify: `Shine/src/TW2012/CharacterService/CharacterRepository.h`
- Modify: `Shine/src/TW2012/CharacterService/SqlServerCharacterRepository.h`
- Create: `Shine/src/TW2012/CharacterService/SqlServerItemState.cpp`
- Test: `Shine/tests/TW2012/CharacterPersistenceTests.cpp`

**Interfaces:**
- Consumes: exact database procedures such as `p_Item_SetStorage`, `p_Item_SetStorageAndOwner`, sell/buy procedures, and item list procedures.
- Produces: item load and mutation methods whose result distinguishes committed success from validation/database failure.

- [ ] Add repository-interface tests around item identity, placement, ownership, and mutation result contracts.
- [ ] Implement item/storage loading using original stored procedures/result columns.
- [ ] Implement relocation using original collision/owner semantics.
- [ ] Implement the capture-proven buy/sell/equip/use mutations only where their required DB procedure arguments are pinned.
- [ ] Run repository unit/contract tests to green.

### Task 3: Turn Character's Zone boundary into an ITEMDB dispatcher

**Files:**
- Create: `Shine/src/TW2012/CharacterService/ItemDbHandler.h`
- Create: `Shine/src/TW2012/CharacterService/ItemDbHandler.cpp`
- Modify: `Shine/src/TW2012/CharacterService/Server.cpp`
- Test: `Shine/tests/TW2012/CharacterItemDbServiceTests.cpp`

**Interfaces:**
- Consumes: `ItemDbPackets` and `ICharacterRepository` mutation methods.
- Produces: authenticated Zone request -> exact ITEMDB success/failure response.

- [ ] Add tests proving server-id 6 may execute ITEMDB mutations and other server identities may not.
- [ ] Replace the current Zone capture-only branch for supported ITEMDB opcodes with typed handler dispatch.
- [ ] Preserve capture-only behavior for unsupported authenticated Zone opcodes.
- [ ] Test success, failure, malformed body, wrong-owner, and duplicate-slot cases.

### Task 4: Implement the real GameLog writer

**Files:**
- Create: `Shine/src/TW2012/GameLogService/GameLogRepository.h`
- Create: `Shine/src/TW2012/GameLogService/SqlServerGameLogRepository.h`
- Create: `Shine/src/TW2012/GameLogService/SqlServerGameLogRepository.cpp`
- Create: `Shine/src/Protocol/TW2012/GameLogPackets.h`
- Create: `Shine/src/Protocol/TW2012/GameLogPackets.cpp`
- Modify: `Shine/src/TW2012/GameLogService/Server.cpp`
- Modify: `Shine/src/TW2012/GameLogService/Config.h/.cpp`
- Test: `Shine/tests/TW2012/GameLogPersistenceTests.cpp`

**Interfaces:**
- Consumes: `NC_LOG_FROMZONE`/typed item log evidence and original `p_GameLog_Add*` procedure signatures.
- Produces: authenticated Zone event -> durable GameLog row, with unknown events still captured rather than guessed.

- [ ] Pin and test the minimum FromZone/item-log body required by the capture-proven transaction lane.
- [ ] Add SQL config and repository abstraction.
- [ ] Implement `p_GameLog_Add*` binding with exact integer widths and map text bounds.
- [ ] Dispatch supported log opcodes from authenticated Zone sessions.
- [ ] Keep unknown authenticated traffic observable without fabricating ACKs.

### Task 5: Add Zone Character/GameLog S2S clients and transaction ordering

**Files:**
- Modify: `Shine/src/TW2012/Zone/Config.h/.cpp`
- Create: `Shine/src/TW2012/Zone/DataServiceClient.h/.cpp`
- Modify: `Shine/src/TW2012/Zone/Server.h`
- Modify: relevant `Shine/src/TW2012/Zone/server_parts/*.inc`
- Test: `Shine/tests/TW2012/ZoneItemTransactionTests.cpp`

**Interfaces:**
- Consumes: Character ITEMDB request/ACK codecs and GameLog event codecs.
- Produces: client item action -> Character durable commit -> client-visible success/state change -> GameLog event.

- [ ] Test the service-2 key 8 and service-3 key 9 handshake/heartbeat behavior.
- [ ] Add Character/GameLog endpoints to Zone config.
- [ ] Wire relocate/storage first because its client and DB semantics are fully proven.
- [ ] Wire buy/sell/pick/equip/use in evidence order, keeping unsupported branches explicit.
- [ ] Assert no client success is sent before Character success.
- [ ] Assert GameLog is emitted after Character commit.

### Task 6: Stream durable items on login and prove reload

**Files:**
- Modify: `Shine/src/Protocol/TW2012/CharacterDataPackets.h/.cpp` or create a focused item-stream codec if cleaner.
- Modify: `Shine/src/TW2012/CharacterService/Server.cpp`
- Modify: WM/Zone character transfer code only as required by the original routed item stream.
- Test: `Shine/tests/TW2012/CharacterItemReloadTests.cpp`

**Interfaces:**
- Consumes: Character item load and pinned `NC_CHAR_ITEM_CMD`/item-record contract.
- Produces: durable DB inventory/storage reconstructed into a new gameplay session.

- [ ] Pin the exact `NC_CHAR_ITEM_CMD` opcode, packet ordering fields, and item record from target/same-era evidence.
- [ ] Add fixture tests and implement the item stream.
- [ ] Preserve BASE/SHAPE/ACK ordering requirements while inserting the original item chunks at the proven boundary.
- [ ] Add a reload test: relocate item to account storage, destroy runtime state, reload Character state, assert the new placement is returned.

### Task 7: Full regression and integration

**Files:**
- Modify only CI trigger temporarily if needed for the scratch branch; revert before merge.

**Interfaces:**
- Consumes: Tasks 1-6.
- Produces: a mergeable persistence checkpoint.

- [ ] Run all Linux C++20 tests.
- [ ] Run Windows x64 Release build and all tests.
- [ ] Confirm package staging/upload succeeds.
- [ ] Inspect branch diff for unrelated changes and remove temporary CI trigger.
- [ ] Merge the verified branch to `main` and confirm the integrated `main` CI run.
