# TW2012 C4 Character Login Handoff

C4 advances the verified TW2012 character-select path one step past the C3/C3a roster checkpoint.

## Runtime evidence behind this checkpoint

The clean A/B capture is now deterministic:

Character-select idle / single-click only:

```text
0x0C0F LOGINWORLD_REQ
0x0C14 LOGINWORLD_ACK (avatar roster)
0x080D GAMETIME_REQ
0x080E GAMETIME_ACK
```

Double-click / enter the selected character adds:

```text
0x1001 NC_CHAR_LOGIN_REQ
payload: one byte avatar slot
```

For the current account-6 test, selecting LizzieBorden sends slot `02`.

The original WorldManager executable and PDB establish the client response family:

- `0x1001` NC_CHAR_LOGIN_REQ: one-byte avatar slot.
- `0x1002` NC_CHAR_LOGINFAIL_ACK.
- `0x1003` NC_CHAR_LOGIN_ACK: `zoneip[16] + uint16 zoneport`.
- invalid slot >= 5 maps to failure `0x0143`.
- an empty roster slot maps to failure `0x0144`.

With the default local endpoint, the successful `0x1003` payload is:

```text
31-32-37-2E-30-2E-30-2E-31-00-00-00-00-00-00-00-A0-23
```

which is `127.0.0.1` padded to 16 bytes followed by port 9120 little-endian.

## C4 behavior

WorldManager caches the authenticated Character Service roster that it already returned to the client in `0x0C14`.

When `0x1001` arrives, WorldManager:

1. requires an authenticated roster;
2. parses the one-byte requested slot;
3. locates that slot in the cached 125-byte avatar records;
4. rejects invalid/empty slots with the original `0x1002` error values;
5. for a valid character, returns `0x1003` with the configured zone host and port.

Default configuration:

```toml
zone_host = "127.0.0.1"
zone_port = 9120
```

## Deliberate fidelity boundary

C4 is a client-facing handoff checkpoint, not the complete original zone-entry sequence.

The original WorldManager performs more internal work before sending `0x1003`. Current reverse engineering shows it sends `0x1413 NC_CHAR_CHARDATA_REQ` to Character Service using a 7-byte payload containing the WM/session handle, selected character number, and slot. Character Service answers `0x1414`. The original WM also prepares the Zone server; an outbound `0x1036` packet is visible in that path.

Those internal `0x1413 -> 0x1414` and WM -> Zone preparation steps are intentionally **not** implemented in C4. C4 uses the already-authenticated cached roster to validate the selected character and sends the exact client-facing `0x1003` shape so the TW2012 client can reveal its next behavior.

Do not treat a successful `0x1003` as proof that complete zone login is implemented.

## Start order

1. `start-tw2012-character.cmd`
2. `start-tw2012-login.cmd`
3. `start-tw2012-worldmanager.cmd`
4. TW2012 client

Character Service still owns the Character database connection and asks for the SQL password. WorldManager does not access the Character database directly.

## Expected WorldManager trace

After the existing roster/GameTime path, double-click the character:

```text
[tw2012-wm] CLIENT REQ opcode=0x1001 payload=1
[tw2012-wm] CLIENT REQ plaintext=02
[tw2012-wm] CHAR_LOGIN_REQ slot=2 charNo=18
[tw2012-wm] SERVER TX opcode=0x1003 payload=18 raw=14-03-10-...
[tw2012-wm] CHAR_LOGIN_ACK sent slot=2 charNo=18 zone=127.0.0.1:9120 source=cached-roster
```

If nothing is listening on port 9120, the client is expected to fail at the next connection stage. That next attempt/packet is the evidence this checkpoint is intended to expose.
