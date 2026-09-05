# TW2012 Z4a — Character State Return

## Scope

Z4a advances the runtime-confirmed Sweet Alliance Zone login after `0x101C NC_CHAR_ZONE_CHARDATA_REQ` through the DB-backed Character state return. It deliberately stops before client `0x1802 NC_MAP_LOGIN_ACK`.

The Sweet Alliance 30-file SHN parity gate remains enforced and unchanged.

## Expected service topology

- Login player: `127.0.0.1:9010`
- WorldManager player: `127.0.0.1:9110`
- Character S2S: `127.0.0.1:9100`
- WorldManager Zone S2S: `127.0.0.1:9115`
- Zone player: `127.0.0.1:9120`

Character Service remains the sole owner of `World00_Character` database access.

## Sweet Alliance SHN root

`tw2012-zone.toml` must point `shn_data_root` at the Hero directory populated with the 30 Sweet Alliance ResourceSystem SHNs. A historical Sweet Alliance server Hero directory is not required for this checkpoint.

Example:

```toml
shn_data_root = "C:/SweetAlliance/9Data/Hero"
```

## Z4a transaction

Expected main-pipe sequence:

```text
TW client -> Zone  0x1801 MAP_LOGIN_REQ
Zone               30-file SHN parity PASS
Zone -> WM          0x104B NC_CHAR_REGISTNUMBER_REQ
WM -> Zone          0x104C NC_CHAR_REGISTNUMBER_ACK
Zone -> WM          0x101C NC_CHAR_ZONE_CHARDATA_REQ
WM -> Character     0x1004 Character data request
Character -> WM     0x1007 BASE
Character -> WM     0x1008 SHAPE
Character -> WM     0x1005 final character-data ACK
WM -> Zone          0x101F NC_CHAR_ZONE_BASE_CMD
WM -> Zone          0x1020 NC_CHAR_ZONE_SHAPE_CMD
WM -> Zone          0x101D NC_CHAR_ZONE_CHARDATA_ACK
Zone                Z4a boundary reached; 0x1802 deferred
```

For LizzieBorden in the current test database, the prepared selection is account `6`, slot `2`, DB `charNo=18`. Runtime registration numbers are assigned independently and must not be assumed to equal `charNo`.

## Character database source

Character Service loads BASE data using the original stored procedure:

```text
p_Char_GetAllData(?)
```

and SHAPE data using:

```text
p_Char_GetShape(?)
```

The implementation reads the original Character-service result sets by ordinal/type. WorldManager replaces BASE offset 0 from DB `charNo` to the runtime character registration number before forwarding `0x101F` to Zone.

## What to capture

For a runtime attempt, retain the Character, WorldManager, and Zone console logs around the selected-character login.

Useful Character evidence:

```text
0x1004
0x1007
0x1008
0x1005
```

Useful WorldManager evidence:

```text
0x101C accepted
0x101F sent
0x1020 sent
0x101D sent
```

Useful Zone evidence:

```text
MAP_LOGIN file check PASS files=30
0x104B
0x104C
0x101C
0x101F BASE
0x1020 SHAPE
0x101D CHARDATA_ACK
Z4a boundary reached
```

## Intentional boundary

Z4a does not emit `0x1802 MAP_LOGIN_ACK`. A successful Z4a runtime attempt proves the full DB-backed Character → WorldManager → Zone state return. The next checkpoint uses that state to reconstruct the exact 238-byte map-login ACK and observe the client `0x1803 MAP_LOGINCOMPLETE_CMD` transition.
