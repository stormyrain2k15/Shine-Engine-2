# TW2012 retail Zone checksum oracle proxy

Purpose: run the real TW2012 Zone against the reconstructed WorldManager/Character/GameLog services while the retail Zone keeps the unmodified CN-2012 server Hero data it needs to boot.

The TW Sweet Alliance client sends 30 lowercase MD5 strings in `0x1801 NC_MAP_LOGIN_REQ`. The matching retail Zone checks those hashes against its own 30 loaded SHNs. The CN-2012 server copies differ from the Sweet Alliance copies, so the retail Zone rejects the request at SHN index 0 and sends WM `0x0C1A` with reason `0x068E` before it ever reaches `0x104B`.

The oracle proxy does one narrow transformation:

- accepts the TW client on `127.0.0.1:9121`;
- connects upstream to the real retail Zone on `127.0.0.1:9120`;
- forwards the retail Zone `0x0807` seed unchanged;
- uses that seed to decrypt/re-encrypt the client request stream;
- for an exact 978-byte `0x1801`, preserves bytes `0..17` and replaces only bytes `18..977` with the 30 checksums calculated from the supplied `CN-2012-Server.zip` Hero data;
- forwards every other client packet unchanged at the plaintext level and keeps the XOR stream synchronized;
- forwards all retail Zone -> client traffic byte-for-byte.

This is an oracle harness only. It is not part of the reconstructed Sweet Alliance runtime and it does not change the real Zone, the TW client files, or the reconstructed Zone checksum policy.

## Run

Keep the real retail Zone on `127.0.0.1:9120`.

In `tw2012-worldmanager.toml`, change only:

```toml
zone_host = "127.0.0.1"
zone_port = 9121
```

Then start `start-tw2012-zone-oracle-proxy.cmd` before selecting a character.

Expected bridge log:

```text
[tw2012-zone-oracle] retail Zone seed xor_position=...
[tw2012-zone-oracle] rewrote 0x1801 checksum block TW->CN files=30 bytes=960 first=a985769e6dd0d75db073b21ce3720759
```

Expected retail-Zone/WM boundary after the checksum gate is crossed:

```text
retail Zone -> WM 0x104B NC_CHAR_REGISTNUMBER_REQ
```

If the retail Zone still returns `0x1804` / WM `0x0C1A reason=0x068E`, preserve the proxy console and the exact retail Zone Hero data in use; that would mean its 30-file set differs from the supplied CN-2012 oracle archive.
