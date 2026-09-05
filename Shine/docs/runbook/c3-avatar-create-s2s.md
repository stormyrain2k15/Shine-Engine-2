# TW2012 C3 - Character Create S2S

## Purpose

C3 restores the recovered 2012 character-create boundary. WorldManager no longer writes the character database directly. Character Service owns both roster reads and character creation.

Recovered create flow:

```text
TW client -> WorldManager            AVATAR_CREATE_REQ          0x1401
WorldManager -> Character Service    AVATAR_CREATEDATA_REQ      0x1402
Character Service -> WorldManager    AVATAR_CREATEDATAFAIL_ACK  0x1403
WorldManager -> TW client            AVATAR_CREATEFAIL_ACK      0x1404

Character Service -> WorldManager    AVATAR_CREATEDATASUC_ACK   0x1405
WorldManager -> TW client            AVATAR_CREATESUCC_ACK      0x1406
```

The recovered internal create request payload is exactly 29 bytes:

```text
u16 session handle
u32 account id
u8  create world
u8  admin level
21-byte TW client create data
```

Character Service runs `p_Char_Create`, then the original `p_Char_CreateSetDefaultData` initialization step using the recovered class defaults. If default initialization fails after a row was created, C3 attempts the original character-delete cleanup path before returning a create failure.

## Start order

1. `start-tw2012-character.cmd`
2. `start-tw2012-login.cmd`
3. `start-tw2012-worldmanager.cmd`
4. Start the TW2012 client and log in normally.

Only Character Service needs `SHINE_SQL_CONNECTION` / the SQL password. WorldManager has no direct character-database dependency in C3.

## Expected Character Service log

After S2S authentication and a create request:

```text
[tw2012-char] AVATAR_CREATE_DATA_REQ session=0 account=<account> slot=<slot> name=<name>
[tw2012-char-sql] p_Char_Create output @nCharNo=<value>
[tw2012-char-sql] p_Char_CreateSetDefaultData output @nRet=1
[tw2012-char] AVATAR_CREATE_DATA_SUC_ACK session=0 name=<name>
```

A database create rejection returns `0x1403` with the original Character error mapping (`0x0181` through `0x0184`).

## Expected WorldManager log

```text
[tw2012-wm] avatar create account=<account> slot=<slot> name=<name> ...
[tw2012-wm-char] AVATAR_CREATE_DATA_REQ sent session=0 account=<account> name=<name>
[tw2012-wm-char] AVATAR_CREATE_DATA_SUC_ACK received session=0
[tw2012-wm] AVATAR_CREATESUCC_ACK sent source=CharacterService
```

For a create failure, WorldManager converts the Character `0x1403` response to the client `0x1404` response and preserves the Character error code.

## What to send back

Send the Character Service and WorldManager console output from one clean login plus one character-create attempt. If the TW client still does not transmit `0x1401`, that is decisive evidence that the remaining fault is before the restored create service path rather than in SQL persistence.
