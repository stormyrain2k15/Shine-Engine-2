# Shine Engine 2

Clean canonical repository for the reconstructed Fiesta/Shine server work.

## Current target

The active protocol target is **TW / Sweet Alliance 2012**. Material labeled `CN` is Moe Promise and is secondary reference evidence only.

Current main-pipe objective:

`Login -> WorldManager -> Character -> Zone -> in-map`

The first imported checkpoint is Z3: Zone file parity plus the internal WorldManager/Zone character-transfer path.

## SHN parity setup

A historical Sweet Alliance server data directory is not available. For reconstruction/runtime testing, create a local `Hero` directory from the Sweet Alliance ResourceSystem SHNs and point the Zone configuration at it.

The Zone checksum gate validates the client MAP_LOGIN block as 30 consecutive lowercase MD5 strings and compares them against the server-side SHNs after applying the Shine body transform to bytes `0x24..EOF` while preserving the first `0x24` bytes.

The local `Hero` directory is runtime data. Keep it outside Git unless intentionally adding a small test fixture.

## Repository policy

This repository is the canonical source for new reconstruction work from this point forward. The older `Shine-engine-rewrite` repository is reference/export history only and is not the development target.
