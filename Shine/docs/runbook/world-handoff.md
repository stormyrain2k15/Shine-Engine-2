# TW2012 M2d — Character Create

This package tests the first writable Character Select boundary against the untouched TW2012 retail client.

## What changed

- World login transfer verification remains the proven 82-byte TW2012 `NC_USER_LOGINWORLD_REQ` path.
- WorldManager now retains the authenticated account ID after the transfer GUID is consumed.
- Retail `NC_AVATAR_CREATE_REQ` (`0x1401`) is parsed as the observed 21-byte TW2012 layout: slot + 16-byte name + 4-byte shape.
- The shape byte is decoded as Race(2) / Class(5) / Gender(1), matching the recovered Fiesta World implementation. The original class value is sent to SQL unchanged.
- Character creation calls `World00_Character.dbo.p_Char_Create`.
- Success is returned as `NC_AVATAR_CREATESUCC_ACK` (`0x1406`); failures use `NC_AVATAR_CREATEFAIL_ACK` (`0x1404`).

## Start order

1. Extract the ZIP to a new folder.
2. Start `start-tw2012-login.cmd` and enter the SQL SA password when prompted. This launcher connects Login to the `Account` database.
3. Start `start-tw2012-worldmanager.cmd` and enter the same SQL password when prompted. This launcher connects WorldManager to `World00_Character`.
4. Confirm both consoles report World 0 registration on the internal control connection.
5. Launch the untouched TW2012 client with the same launcher used for the previous retail tests.
6. Log in, select `Sweet Alliance`, and reach native Character Select.
7. Create one character with an unused name.

## Expected WorldManager boundary

Before character creation, the already-proven handoff should include lines similar to:

```text
[tw2012-wm] player connected; seed sent
[tw2012-wm] player opcode=0xC0F payload=82
[tw2012-wm] player transfer verified account=6
[tw2012-wm] LOGINWORLD_ACK sent
```

The retail client currently follows that with the empty `0x080D` request. It is still traced and intentionally left untouched in this milestone.

When Create is pressed, WorldManager should log the observed request and decoded fields:

```text
[tw2012-wm] player opcode=0x1401 payload=21
[tw2012-wm] avatar create account=6 slot=0 name=<name> race=<n> class=<n> gender=<0|1> hair=<n> color=<n> face=<n>
```

A successful database create should then end with:

```text
[tw2012-wm] AVATAR_CREATESUCC_ACK sent char=<positive character number>
```

If SQL rejects the request, the console will emit the ODBC diagnostic and/or an `AVATAR_CREATEFAIL_ACK` line instead. Keep the entire console output; the exact result is useful evidence.

## Scope

- This milestone is specifically a retail character-create test.
- It does not yet claim that existing-character roster loading, character selection, or Zone handoff are complete.
- Client packet widths remain TW2012-specific wherever the live retail capture proves them.
- `Login -> WorldManager` on port 9015 is Shine's internal control channel; client-facing packets remain retail TW2012 protocol.
