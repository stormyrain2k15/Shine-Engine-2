# Ara/ME 2016 Login version-check checkpoint

Scope: LoginServer only. This checkpoint deliberately stops after capturing the first 316-byte Ara regional login request. It does not authenticate that request yet and does not change WorldManager, Character Service, GameLog, or Zone behavior.

## Client identity

- Client specimen: `Fiesta(4).exe`
- SHA-256: `397b04842349577b5bad3513a819856a7f08a923494f7249bf3d11ca25cd8bc3`
- PE timestamp: `2016-01-18T03:16:33Z`
- Native build stamp sent by the client: `20160118121313`

The build stamp is not the old security/version-gate value. Ara sends it in a separate 64-byte `NC_USER_CLIENT_VERSION_CHECK_REQ` packet.

## Exact checkpoint contract

1. Login sends the normal seed.
2. Ara sends wire opcode `0x0C65`, payload exactly 64 bytes.
3. The client writes `20160118121313\0` at the beginning of that payload and leaves the remaining bytes uninitialized. The server therefore parses only through the first NUL and ignores the tail.
4. For the accepted build stamp, Login sends `0x0C67` with payload `00`, representing a zero-length XTrap server key.
5. Ara then sends wire opcode `0x0C68`, payload exactly 316 bytes.
6. Login records that 316-byte plaintext verbatim and does not authenticate or answer it in this checkpoint.

Expected build marker:

```text
[tw2012-login-build] RWM-ARA2016-VERSION-CAPTURE-1
```

Expected progression:

```text
CLIENT REQ opcode=0x0C65 payload=64
Ara 2016 build accepted version=20160118121313
CLIENT REQ opcode=0x0C68 payload=316
ARA2016 REGIONAL LOGIN CAPTURE payload=316 plaintext=...
```

The existing TW2012, TAW2009, Bright Kingdom / Shine v2, and original Shine 2005 Login paths remain append-only and are covered by the existing compatibility tests. The next Ara step is to decode the captured 316-byte request against the native Ara executable before attaching authentication semantics to it.
