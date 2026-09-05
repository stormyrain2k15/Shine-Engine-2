# TW2012 C2 - Character Service Avatar List S2S

## Purpose

C2 moves the character roster read out of WorldManager and across the recovered original Character Service boundary.

Recovered 2012 internal flow:

```text
WorldManager -> Character Service  NC_USER_AVATAR_LIST_REQ  0x0C12
Character Service -> WorldManager  NC_USER_AVATARINFO_ACK   0x0C13
WorldManager -> TW client           LOGINWORLD_ACK           0x0C14
```

The `0x0C13` payload is forwarded to the client as the `0x0C14` payload after validation. The avatar record size is 125 bytes (`0x7D`).

C2 intentionally leaves character creation itself on the temporary WorldManager direct-SQL path. Create moves into Character Service in C3.

## Start order

1. `start-tw2012-character.cmd`
2. `start-tw2012-login.cmd`
3. `start-tw2012-worldmanager.cmd`
4. Start the TW2012 client and log in normally.

Both Character Service and WorldManager currently ask for the SQL password because C2 moves roster reads to Character Service while the temporary create path still remains in WorldManager.

## Expected Character Service log

After the S2S handshake:

```text
[tw2012-char] S2S RDY sent
[tw2012-char] S2S REQ from server=5 world=0 zone=0
[tw2012-char] S2S ACK sent; session authenticated
```

When the client enters character select:

```text
[tw2012-char] AVATAR_LIST_REQ session=0 account=<account>
[tw2012-char] AVATARINFO_ACK session=0 avatars=<count>
```

A database failure is explicit:

```text
[tw2012-char] AVATARINFO_ACK session=0 backend_failure
```

## Expected WorldManager log

```text
[tw2012-wm-char] AVATAR_LIST_REQ sent session=0 account=<account>
[tw2012-wm-char] AVATARINFO_ACK received session=0 avatars=<count>
[tw2012-wm] LOGINWORLD_ACK sent session_handle=0 avatars=<count> source=CharacterService
```

For an empty account, `avatars=0` is correct and the internal Character response payload is exactly three bytes: session handle plus zero count.

## Exact recovered request example

For session handle 0 and account 6, the complete unencrypted S2S frame is:

```text
08-12-0C-00-00-06-00-00-00
```

That is the original `0x0C12` packet shape recovered from the WorldManager binary.

## What to send back

Send the Character Service and WorldManager console output from one clean login attempt. If a character already exists in `World00_Character`, note whether it appears in character select.
