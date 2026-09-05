# TW2012 C1 Character Service

C1 proves the reconstructed standalone Character Service can establish and maintain the original TW2012 S2S relationship with the reconstructed WorldManager. Character roster/create still use the existing WorldManager SQL path in this checkpoint.

## Start order

1. Run `start-tw2012-character.cmd`.
2. Run `start-tw2012-login.cmd`.
3. Run `start-tw2012-worldmanager.cmd` and provide the Character DB SQL password when prompted.

The default Character S2S endpoint is `127.0.0.1:9100`.

## Expected Character Service handshake

The Character Service should log that it is listening, sends S2S RDY, receives the WorldManager request, and sends the connection ACK. The authenticated peer should identify as server 5, world 0, zone 0.

Expected wire sequence for world 0:

```text
Character -> WM  02-01-08
WM -> Character  09-02-08-00-02-05-00-00-07-00
Character -> WM  05-03-08-00-00-00
```

These are `NC_MISC_S2SCONNECTION_RDY (0x0801)`, `REQ (0x0802)`, and `ACK (0x0803)`.

## Heartbeat

C1 accepts the original empty S2S heartbeat frames:

```text
REQ  02-04-08
ACK  02-05-08
```

An empty heartbeat request receives an empty heartbeat ACK. An empty heartbeat ACK is accepted without another response.

## C1 scope

C1 does not move avatar roster or avatar creation SQL to Character Service. Those remain on the existing WorldManager path so S2S bring-up can be tested independently. Roster forwarding is C2 and create forwarding is C3.
