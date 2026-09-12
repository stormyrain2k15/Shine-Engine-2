# TW2012 Client Live Transport Design

## Goal

Prove the reconstructed Sweet Alliance TW2012 client networking path against real TCP sockets through Login -> WorldManager -> GameTime -> CharacterSelect without inventing a new production framework or mixing vendor anti-cheat lifecycle code into core networking.

## Evidence-backed ownership

- `AccountFrameWork` owns `m_spLoginNet` and `m_spWorldMgrNet` in the recovered client layout.
- `LoginWorldNetFrameWork` owns `m_spWorldMgrNet` and has the recovered `OnConnectWorldMgr` method.
- `ZoneLoginNetFrameWork` owns `m_spZoneNet`.
- Existing reconstructed `Net` remains the Shine frame/XOR codec and stream accumulator.
- Existing shared `Shine::Net::ConnectTcp`, `TcpConnection`, and `WinSockRuntime` provide the Windows socket implementation and are reused without changing server code.

## Boundary

The first live milestone is a clearly non-historical test executable under `Client/ShMain/tests/live`. It is a proof harness, not a replacement production architecture. It connects to Login using `LaunchOptions`, builds the existing TW launcher identity, drives `AccountFrameWork`, chooses the first available world, connects to the WorldManager transfer endpoint, drives `LoginWorldNetFrameWork`, performs the proven `0x080D/0x080E` GameTime exchange, and stops only after `LoginWorldState::CharacterSelect` with the roster parsed.

The harness must not add a fake production `ClientSessionDriver` class. Socket receive loops remain in the live test harness until original MainApp/framework connection ownership is reconstructed far enough to absorb them without guessing.

## Anti-cheat/provider boundary

- TW retail `NC_USER_XTRAP_REQ/ACK` remains in `AccountFrameWork` because it is proven on the Login wire.
- GameGuard/nProtect is a MainApp/provider lifecycle concern and is not required by this first live TCP proof.
- XTrap2 WorldManager challenge traffic is not added unless a TW runtime capture requires it.
- No vendor DLL is loaded or bundled by this milestone.
- No anti-cheat bypass, patching, emulation of trust decisions, or license/security disabling is implemented.

## Live flow

1. Parse `Fiesta.exe -i <login-host> -u <launcher-user>` using the existing `ParseLaunchOptions` contract.
2. Initialize Winsock using the existing `Shine::Net::WinSockRuntime`.
3. Connect to `<login-host>:9010` with `ConnectTcp`.
4. Construct `AccountFrameWork` with a send sink that writes to that TCP connection and call `OnConnected()`.
5. Receive bytes and feed them to `AccountFrameWork::ProcessNetMsg`.
6. When `ReadyForLogin`, submit the existing `TwLoginIdentity` exactly once.
7. When `WorldSelect`, select the first world in the server-provided list exactly once.
8. When `WorldTransferReady`, retain the `WorldTransfer`, close Login, and connect to its host/port.
9. Construct `LoginWorldNetFrameWork` against the WorldManager socket, call `OnConnected()`, and feed received bytes until `CharacterSelect` or `Failed`.
10. On success print session handle, GameTime, and parsed avatars and exit zero. On connection/framework failure print the concrete error and exit nonzero.

## Explicit non-goals

- No renderer, Gamebryo, UI, input, or window loop.
- No server-side source changes.
- No shared protocol changes.
- No character auto-selection in this milestone.
- No Zone connection in this milestone.
- No fabricated 960-byte checksum block. Zone live proof waits for the actual TW checksum builder/file path.
- No GameGuard/XTrap vendor DLL execution.

## Verification

Portable client CTest remains unchanged and must stay green on Ubuntu. A Windows CI job must configure the standalone `Client/ShMain` project and build the live probe target. CI does not execute the live probe because it has no TW server endpoint; the compile/link proof verifies the real Winsock/TcpConnection integration while existing unit tests verify state-machine behavior.
