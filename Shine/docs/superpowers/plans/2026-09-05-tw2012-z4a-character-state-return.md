# TW2012 Z4a Character State Return Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Advance the runtime-confirmed Sweet Alliance Zone login from `0x101C NC_CHAR_ZONE_CHARDATA_REQ` through exact DB-backed BASE/SHAPE state and final `0x101D`, stopping before client `0x1802`.

**Architecture:** Keep Character Service as the sole owner of `World00_Character`. WorldManager requests the selected character through the original 2012 Character S2S mini-chain (`0x1004`), Character returns only the evidence-backed BASE (`0x1007`), SHAPE (`0x1008`), and final ACK (`0x1005`) subset, and WorldManager translates these into routed Zone commands `0x101F`, `0x1020`, and `0x101D`. Zone decodes/stores/logs these commands and stops at the Z4a boundary; it does not synthesize `0x1802` yet.

**Tech Stack:** C++20, existing Shine frame/S2S codecs, ODBC/SQL Server, CMake/CTest, Windows x64 runtime.

**Spec:** `Shine/docs/superpowers/specs/2026-09-05-tw2012-zone-main-pipe-design.md`

## Global Constraints

- Canonical repository is `stormyrain2k15/Shine-Engine-2`, branch `main`.
- TW Sweet Alliance runtime/client/ResourceSystem wins over CN evidence on conflict.
- 2012 CN/Moe Promise server is the closest server-side functional oracle.
- Keep the already runtime-confirmed 30-file Sweet Alliance SHN gate unchanged.
- Character Service remains DB owner; WorldManager must not query `World00_Character` directly.
- Do not emit `0x1802` in Z4a.
- Do not zero-fill unknown packet fields: every emitted BASE/SHAPE field must come from the original stored-procedure result contract or a runtime registration value already proved.
- Runtime success is not claimed until Josh confirms the Windows package.

---

### Task 1: Lock Character/Zone state packet codecs

**Files:**
- Create: `Shine/src/Protocol/TW2012/CharacterDataPackets.h`
- Create: `Shine/src/Protocol/TW2012/CharacterDataPackets.cpp`
- Modify: `Shine/src/Protocol/TW2012/ZoneS2SPackets.h`
- Modify: `Shine/src/Protocol/TW2012/ZoneS2SPackets.cpp`
- Modify: `Shine/CMakeLists.txt`
- Create: `Shine/tests/TW2012/CharacterDataPacketTests.cpp`
- Modify: `Shine/tests/CMakeLists.txt`

**Interfaces:**
- Produces exact `CharacterBaseData` (97 bytes) and `CharacterShapeData` (4 bytes).
- Produces original Character S2S codecs:
  - `0x1004` payload: `sessionHandle u16 + charNo u32` = 6 bytes.
  - `0x1007` payload: `sessionHandle u16 + CharacterBaseData` = 99 bytes.
  - `0x1008` payload: `sessionHandle u16 + CharacterShapeData` = 6 bytes.
  - `0x1005` payload: `sessionHandle u16` = 2 bytes.
- Produces Zone-facing BASE/SHAPE encode/decode using exact 97/4-byte bodies.

- [ ] **Step 1: Write failing packet-contract tests**

Tests must lock the PDB/binary recovered BASE offsets: `chrregnum=0`, `charid=4`, `slot=20`, `level=21`, `experience=22`, stones `30/32/34/36`, `CurHP=38`, `CurSP=42`, `fame=46`, `Cen=50`, login location `58..78`, stat distribution `79..84`, PK/prison/admin/flags `85..96`, total 97. They must lock SHAPE byte-0 bit packing (`race:2`, `class:5`, `gender:1`) and bytes 1..3 hair/hairColor/face.

- [ ] **Step 2: Run the new test and verify RED**

Run: `cmake -S Shine -B Shine/out/z4a-red -DSHINE_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug && cmake --build Shine/out/z4a-red --target TW2012CharacterDataPacketTests --parallel`
Expected: FAIL because `CharacterDataPackets` production interfaces do not exist.

- [ ] **Step 3: Implement minimal codecs**

Implement explicit little-endian encode/decode; reject any payload whose size differs from the exact contract. Do not use packed C++ struct layout as wire authority.

- [ ] **Step 4: Run packet tests and verify GREEN**

Run: `ctest --test-dir Shine/out/z4a-red -R TW2012CharacterDataPacketTests --output-on-failure`
Expected: PASS.

### Task 2: Load original Character BASE/SHAPE state from SQL

**Files:**
- Modify: `Shine/src/TW2012/CharacterService/CharacterRepository.h`
- Modify: `Shine/src/TW2012/CharacterService/SqlServerCharacterRepository.h`
- Modify: `Shine/src/TW2012/CharacterService/SqlServerCharacterRepository.cpp`

**Interfaces:**
- Add `Result<CharacterStateData> LoadState(std::int32_t charNo)`.
- `CharacterStateData` contains `CharacterBaseData base` and `CharacterShapeData shape`.

- [ ] **Step 1: Implement the recovered stored-procedure ordinal contract**

Call original `{CALL p_Char_GetAllData(?)}` and read the first row in the exact Character.exe ordinal/type order:
1. signed/32-bit auxiliary value (original code exposes it separately; do not place it in BASE)
2. character ID string → BASE +4 (16 bytes)
3. slot u8 → +20
4. level u8 → +21
5. experience u64 → +22
6. current HP u16 widened to u32 → +38
7. current SP u16 widened to u32 → +42
8. u32 legacy field not present in `PROTO_NC_CHAR_BASE_CMD` → read and discard deliberately
9. current HP stone u16 → +34
10. current SP stone u16 → +36
11. current power stone u16 → +30
12. current guard stone u16 → +32
13. Cen u64 → +50
14. fame u32 → +46
15. flags u32 → +93
16. admin level u8 → +92
17. current map string → +58 (12-byte Name3)
18. X u32 → +70
19. Y u32 → +74
20. direction u8 → +78
21. prison minutes u16 → +90
22. PK count u32 → +86
23. PK yellow time u8 → +85
24..29. Strength, Constitute, Dexterity, Intelligence, MentalPower, RedistributePoint u8 → +79..84.

Set BASE offset 0 to the requested `charNo`, matching the original Character.exe loader before WorldManager rewrites it to runtime `chrregnum` for Zone.

Call original `{CALL p_Char_GetShape(?)}` and read six u8 columns in order: race, class, gender, hairType, hairColor, faceShape; pack them into the exact four-byte shape payload.

Fail closed on missing rows, NULL required columns, out-of-range charNo, malformed ASCII names/map values, or ODBC errors.

### Task 3: Restore the original minimal Character S2S response sequence

**Files:**
- Modify: `Shine/src/TW2012/CharacterService/Server.cpp`

**Interfaces:**
- Consumes `0x1004 CharacterDataRequest` only after authenticated server ID 5.
- Produces, in order, `0x1007 BASE`, `0x1008 SHAPE`, `0x1005 final ACK`.

- [ ] **Step 1: Decode request and load DB state**

Require payload exactly 6 bytes and `charNo > 0`. Reject the request from non-WorldManager S2S peers.

- [ ] **Step 2: Emit only the evidence-backed minimal subset**

Send BASE then SHAPE then ACK with the same `sessionHandle`. Log each opcode, session and charNo. Other historical character-state packets remain deferred until the main pipe proves they are required.

### Task 4: Make WorldManager collect Character state and forward Zone state

**Files:**
- Modify: `Shine/src/TW2012/WorldManager/CharacterServiceClient.h`
- Modify: `Shine/src/TW2012/WorldManager/CharacterServiceClient.cpp`
- Modify: `Shine/src/TW2012/WorldManager/Server.cpp`

**Interfaces:**
- Add `Result<CharacterStateData> LoadState(std::uint16_t sessionHandle, std::int32_t charNo)`.
- `LoadState` sends `0x1004`, collects exactly one matching-session `0x1007`, one `0x1008`, then `0x1005`, and times out/fails on malformed or missing required state.

- [ ] **Step 1: Collect the three-message Character transaction**

Do not reuse the existing single-response pending state in a way that loses ordering; track BASE/SHAPE/final ACK as one request transaction protected by the existing request mutex.

- [ ] **Step 2: Translate accepted Zone `0x101C`**

After `ZoneTransferRegistry` validates `account/charNo/charid/player/charReg`, call Character `LoadState(0, charNo)`. Verify returned BASE character ID matches the prepared 16-byte char ID.

Rewrite BASE offset 0 from DB `charNo` to runtime `characterRegistrationNumber`, then send to the same Zone connection and same routed player:
1. routed `0x101F NC_CHAR_ZONE_BASE_CMD` with route registration=`charReg`, body 97;
2. routed `0x1020 NC_CHAR_ZONE_SHAPE_CMD` with route registration=`charReg`, body 4;
3. routed `0x101D NC_CHAR_ZONE_CHARDATA_ACK` with route registration=`charReg`, body=`wldmanhandle u16`.

No `0x1802` is generated by WorldManager.

### Task 5: Consume Z4a state in Zone and stop before MAP_LOGIN_ACK

**Files:**
- Modify: `Shine/src/TW2012/Zone/WorldManagerClient.h`
- Modify: `Shine/src/TW2012/Zone/WorldManagerClient.cpp`
- Modify: `Shine/src/TW2012/Zone/Server.cpp`
- Modify: `Shine/src/TW2012/Zone/main.cpp`

**Interfaces:**
- Extend the current post-`0x101C` transaction to receive routed `0x101F`, `0x1020`, and `0x101D`.

- [ ] **Step 1: Validate correlation on every packet**

Require route player handle and route registration to equal the values established by `0x104C`. Decode BASE/SHAPE exact sizes. Require BASE `chrregnum == charReg` and final ACK `wldmanhandle` to equal the client request value.

- [ ] **Step 2: Log Z4a boundary**

Log the decoded character ID, level, map, X/Y/direction, shape fields and final `0x101D`. Keep the player connection alive only as far as the current protocol permits, but deliberately do not emit `0x1802`.

- [ ] **Step 3: Remove stale Z2 checksum banner**

Startup text must say the 30-file SHN parity gate is enforced and identify the Z4a boundary; remove `checksum_policy=ignored` / `MAP_LOGIN response intentionally not implemented in Z2` wording.

### Task 6: Fresh verification and Windows package

**Files:**
- Modify: `.github/workflows/shine-tw2012.yml`
- Update/create Z4a runbook under `Shine/docs/runbook/`.

- [ ] **Step 1: Run full portable tests**

Run: `ctest --test-dir Shine/out/<fresh-build> --output-on-failure`.
Expected: all tests pass from a fresh configure/build.

- [ ] **Step 2: Run Windows x64 CI**

Compile all four executables and run CTest on Windows Server 2022/MSVC.

- [ ] **Step 3: Package**

Artifact name: `ShineTw2012-Z4a-CharacterStateReturn-Windows-x64`.
Include Login, WorldManager, Character Service, Zone, configs, launch scripts and Z4a runbook.

- [ ] **Step 4: Runtime acceptance remains external**

Expected Josh runtime evidence:
`0x1801 PASS → 0x104B → 0x104C → 0x101C → Character 0x1004 → 0x1007 → 0x1008 → 0x1005 → Zone 0x101F → 0x1020 → 0x101D`.
Do not claim Z4a runtime success until that appears in Josh's logs.
