# TW2012 Client Zone Entry Design

## Goal

Extend the Windows-only TW2012 live client probe from CharacterSelect through a real character login and Zone MAP_LOGIN handshake without fabricating the 960-byte SHN checksum block or changing shared/server packet contracts.

## Evidence authority

1. TW2012 retail runtime and binary are authoritative.
2. CN2012, OutSpark USA(OP), old Shine/BrightKingdom, and later Gamigo/Ara clients are implementation lenses only.
3. The 2017 Fiesta PDB is authoritative for recovered source/class ownership where it does not conflict with TW runtime behavior.

## Recovered ownership

- `CharSelectFrameWork` reuses the already-open WorldManager `Net` session.
- `ZoneLoginNetFrameWork` owns only Zone login wire/state behavior.
- Retail SHN digest generation belongs to `CSCode\DataReader\DataReader.cpp`, `CSCode\DataReader\ShnDataFileCheckSum.cpp`, and `CSCode\Md5\MD5Checksum.cpp`; it is not a Zone-specific algorithm.
- Until that shared CSCode owner is restored without colliding with parallel server work, the live probe may use a clearly test-only checksum builder under `Client/ShMain/tests/live`.

## WorldManager lifetime correction

The current live probe returns from `RunWorldManager()` after CharacterSelect, destroying the TCP connection. That cannot support the historical `CharSelectFrameWork`, which must reuse the same WorldManager socket/stream.

The live harness therefore keeps the `TcpConnection` and `std::shared_ptr<Net>` alive together in a test-only session object. The `Net` send sink captures the stable `TcpConnection*`, and the session owns the `unique_ptr<TcpConnection>` for the whole character-select handoff.

## Character selection

Headless live-probe policy selects the first returned avatar only. This is test policy, not production client policy.

`CharSelectFrameWork::SelectSlot(slot)` sends the existing proven character-login request over the retained WorldManager `Net`. The same live receive loop feeds `CharSelectFrameWork::ProcessNetMsg()` until `ZoneTransferReady` or failure.

## TW2012 protected SHN checksum block

Retail TW2012 `NC_MAP_LOGIN_REQ` is 978 payload bytes:

- `worldManagerHandle`: 2 bytes
- `characterId`: 16 bytes
- 30 lowercase ASCII MD5 digests: 30 x 32 = 960 bytes

Protected-file order:

1. `AbState.shn`
2. `ActiveSkill.shn`
3. `CharacterTitleData.shn`
4. `ChargedEffect.shn`
5. `ClassName.shn`
6. `Gather.shn`
7. `GradeItemOption.shn`
8. `ItemDismantle.shn`
9. `ItemInfo.shn`
10. `MapInfo.shn`
11. `MiniHouse.shn`
12. `MiniHouseFurniture.shn`
13. `MiniHouseObjAni.shn`
14. `MobInfo.shn`
15. `PassiveSkill.shn`
16. `Riding.shn`
17. `SubAbState.shn`
18. `UpgradeInfo.shn`
19. `WeaponAttrib.shn`
20. `WeaponTitleData.shn`
21. `MiniHouseFurnitureObjEffect.shn`
22. `MiniHouseEndure.shn`
23. `DiceDividind.shn`
24. `ActionViewInfo.shn`
25. `AuctionCost.shn`
26. `AuctionLimit.shn`
27. `AuctionPeriod.shn`
28. `MapLinkPoint.shn`
29. `MapWayPoint.shn`
30. `PVPNoAttack.shn`

For each SHN:

1. Read the file.
2. Read little-endian declared file size at offset `0x20`.
3. Trim to that declared size.
4. Decode bytes `0x24..EOF` with the recovered Shine rolling XOR in reverse order:
   - initial key = low byte of encrypted body size
   - for `i = size-1 .. 0`: `data[i] ^= key`
   - next key = `((i & 0x0F) + 0x55) ^ (i * 11) ^ key ^ 0xAA`, all modulo 8 bits
5. MD5 the entire decoded file including the unchanged `0x00..0x23` prefix.
6. Append the lowercase 32-character hex digest.

The live probe receives the directory containing these SHNs through `TW2012_DATA_ROOT`. Missing files, malformed declared sizes, or digest failures are fatal; no zero/fake checksum fallback is allowed.

## MAP_LOGIN failure behavior

TW/CN/OutSpark clients all handle `NC_MAP_LOGINFAIL_ACK` as exactly 3 payload bytes:

- `err`: little-endian `u16`
- `nWrongDataFileIndex`: `u8`

When `err == 0x0147`, the client resolves the index through `ShnDataFile.GetDataFileName(index)` for the bad-data-file path. The symbolic enum label for `0x0147` is not yet proven, so client code must keep it numeric.

The current reconstructed Zone framework will expose the numeric error/index and enter `Failed`; no invented symbolic error name or UI behavior is added.

## Zone live flow

1. Retained WM connection reaches `ZoneTransferReady`.
2. Build the real 960-byte checksum block from `TW2012_DATA_ROOT`.
3. Connect `ZoneTransfer.host:port`.
4. Bind `ZoneLoginNetFrameWork` send sink to the Zone TCP connection.
5. `OnConnected()` waits for Zone seed.
6. Seed ACK sets the XOR position and causes exact `0x1801` MAP_LOGIN request.
7. On exact 238-byte `0x1802` MAP_LOGIN_ACK, framework sends retail 32-zero-byte `0x1803` MAP_LOGINCOMPLETE.
8. Success milestone is `ZoneLoginState::MapLoginCompleteSent`.

No gameplay-frame reconstruction is added in this slice.

## Anti-cheat boundary

Do not load GameGuard/nProtect/XTrap vendor DLLs and do not add XTrap2 traffic. The already-proven Login XTrap wire exchange remains unchanged. Any later requirement must be proven by TW runtime first.

## Scope constraints

- Work only on `client/tw2012-shmain`.
- No `Server/**` edits.
- No `src/Protocol/**` edits.
- No fabricated checksums.
- No reconnecting WorldManager just to make character selection easier.
- No production `ClientSessionDriver` abstraction.
