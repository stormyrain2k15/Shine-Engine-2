# TW2012 World Visibility Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Load CN 2012 Hero MobRegen/NPC data and present the active map's entities to the TW2012 client after the proven `0x1803` map-login-complete boundary.

**Architecture:** Add an isolated portable data/catalog library plus a BriefInfo packet codec, then append a post-`0x1803` population send to the existing Zone server. Do not alter the proven map-login/state-transfer path.

**Tech Stack:** C++20, CMake, existing `Result`, `ByteVector`, `FrameCodec`, GitHub Actions Linux/Windows CI.

**Spec:** `Shine/docs/superpowers/specs/2026-09-07-tw2012-world-visibility-design.md`

## Global Constraints

- `Hero/MobRegen/*.txt`, `Hero/World/NPC.txt`, and `Hero/MobInfo.shn` are read-only source contracts.
- The proven `0x104B/0x104C/0x101C/0x101F/0x1020/0x101D/0x1802/0x1803` path must not regress.
- No combat, detailed stats, AI, roaming, respawn timing, quest, merchant, or `0x581B` behavior in this slice.
- Unknown PDB BriefInfo flag bytes are zeroed, not assigned invented semantics.

---

### Task 1: BriefInfo visual packet codec

**Files:**
- Create: `Shine/src/Protocol/TW2012/BriefInfoPackets.h`
- Create: `Shine/src/Protocol/TW2012/BriefInfoPackets.cpp`
- Modify: `Shine/src/Protocol/TW2012/Opcodes.h`
- Modify: `Shine/CMakeLists.txt`
- Create/Test: `Shine/tests/TW2012/BriefInfoPacketsTests.cpp`
- Modify: `Shine/tests/CMakeLists.txt`

**Interfaces:**
- Produces: `EncodeBriefInfoRegenMob(const BriefInfoRegenMob&) -> ByteVector`
- Produces: `EncodeBriefInfoMobBatch(std::span<const BriefInfoRegenMob>) -> Result<ByteVector>`

- [ ] Write tests asserting the PDB-backed 124-byte record size and every known offset.
- [ ] Run CI and observe the test fail before production symbols exist.
- [ ] Implement the codec and normalized `0x0708` / `0x0709` opcode definitions.
- [ ] Run Linux and Windows tests; require the codec tests to pass.
- [ ] Commit.

### Task 2: Hero spawn source catalog

**Files:**
- Create: `Shine/src/TW2012/Data/ShnTable.h/.cpp`
- Create: `Shine/src/TW2012/Data/WorldText.h/.cpp`
- Create: `Shine/src/TW2012/Data/SpawnData.h/.cpp`
- Create: `Shine/src/TW2012/Data/WorldSpawnCatalog.h/.cpp`
- Modify: `Shine/CMakeLists.txt`
- Create/Test: `Shine/tests/TW2012/WorldSpawnCatalogTests.cpp`
- Modify: `Shine/tests/CMakeLists.txt`

**Interfaces:**
- Produces: `WorldSpawnCatalog::Load(heroRoot) -> Result<WorldSpawnCatalog>`
- Produces: `spawnsForMap(mapName) -> span/vector view of WorldVisualSpawn`
- `WorldVisualSpawn` contains source name, mob ID, map, x/y, signed source direction, and NPC flag.

- [ ] Port the already-tested SHN/World/MobRegen parsing behavior from `Shine-engine-rewrite` without porting any stale Zone networking.
- [ ] Add tests for RouN-style `MobRegenGroup` + `MobRegen` matching and NPC `#RecordIn` parsing.
- [ ] Test name-to-ID resolution and unresolved-name preservation/skip behavior.
- [ ] Build the catalog from `MobInfo.shn`, `MobRegen`, and `World/NPC.txt`.
- [ ] Run all portable tests and commit.

### Task 3: Post-0x1803 Zone population

**Files:**
- Modify: `Shine/src/TW2012/Zone/Server.h`
- Modify: `Shine/src/TW2012/Zone/Server.cpp`
- Modify: `Shine/CMakeLists.txt`
- Create/Test: `Shine/tests/TW2012/WorldVisibilityTests.cpp`
- Modify: `Shine/tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `WorldSpawnCatalog` and BriefInfo encoders from Tasks 1-2.
- Produces: initial `NC_BRIEFINFO_MOB_CMD` frames after client `0x1803`.

- [ ] Add a pure test that converts visual spawns into deterministic handles/BriefInfo records and batches them without touching sockets.
- [ ] Load the catalog once at Zone startup; failure disables population but does not kill Zone/login.
- [ ] Retain the successful map name in the player session after `0x1802`.
- [ ] On `kMapLoginComplete.wire`, select active-map entities, build conservative visual records, and transmit BriefInfo batches.
- [ ] Keep every pre-`0x1803` line of the proven flow unchanged.
- [ ] Run full Linux + Windows CI and commit.

### Task 4: Runtime package

**Files:**
- Modify only packaging/runbook files if needed; do not change protocol behavior to make packaging green.

- [ ] Confirm Windows Release build succeeds.
- [ ] Confirm all new tests pass and inspect any unrelated legacy failure separately.
- [ ] Stage a Windows x64 package containing the rebuilt Zone and existing companion services/configs.
- [ ] Download the exact artifact and verify its SHA-256.
- [ ] Hand the ZIP directly to Josh in chat with the runtime success markers to look for: catalog load, `0x1803`, BriefInfo batch transmission, and rendered RouN entities.