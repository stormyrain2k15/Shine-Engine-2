# Shine Engine 2

Clean canonical repository for the reconstructed Fiesta/Shine server work.

## Current target

The active protocol target is **TW / Sweet Alliance 2012**. Material labeled `CN` is Moe Promise and is secondary reference evidence only.

Current main-pipe objective:

`Login -> WorldManager -> Character -> Zone -> in-map`

The first imported checkpoint is Z3: Zone file parity plus the internal WorldManager/Zone character-transfer path.

## Reconstruction oracle rules

Fiesta/Shine evolved largely by layering new systems on top of the existing game rather than rewriting the old core. For systems that already existed in the original level-80-era game, treat the old implementation as a potentially closer view of the frozen core behavior than a later regional wrapper.

Use evidence in this order, with subsystem age taken into account:

1. Actual TW / Sweet Alliance 2012 runtime and wire behavior remain final authority for the 2012 target.
2. TW / Sweet Alliance client binaries, ResourceSystem data, and resources define the 2012 client-side truth.
3. For an old subsystem that demonstrably existed in the level-80-era core (login, character transfer/data, map entry, and similar legacy pipe mechanics), Shine-era / older Fiesta server code is a primary core-behavior oracle because the original behavior was preserved while later systems were layered around it.
4. 2012 CN / Moe Promise server binaries remain the closest same-era server-side oracle for 2012 wrappers, regional glue, packet IDs, field additions, and behavior not visible in the older core.
5. Never force older content limitations onto newer systems that did not exist in that era. Old level caps, missing instances/KQs, later maps/features, and regional additions are not assumed to match 2012.
6. When an old-core source and a 2012 source differ, determine whether the difference is a later wrapper/addition or a true change to the core. Actual TW 2012 runtime wins whenever it provides direct evidence.

Practical rule: **older can be closer to the core; newer can be closer to the 2012 wrapper. Do not rank evidence by date alone.**

## SHN parity setup

A historical Sweet Alliance server data directory is not available. For reconstruction/runtime testing, create a local `Hero` directory from the Sweet Alliance ResourceSystem SHNs and point the Zone configuration at it.

The Zone checksum gate validates the client MAP_LOGIN block as 30 consecutive lowercase MD5 strings and compares them against the server-side SHNs after applying the Shine body transform to bytes `0x24..EOF` while preserving the first `0x24` bytes.

The local `Hero` directory is runtime data. Keep it outside Git unless intentionally adding a small test fixture.

## Repository policy

This repository is the canonical source for new reconstruction work from this point forward. The older `Shine-engine-rewrite` repository is reference/export history only and is not the development target.
