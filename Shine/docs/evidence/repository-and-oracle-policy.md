# Repository and oracle policy

## Canonical repository

`stormyrain2k15/Shine-Engine-2` is the canonical repository for the Shine Engine reconstruction.

The previous `Shine-engine-rewrite` repository is archival/reference only. New implementation work belongs here.

## TW/CN labels

- `TW` = Sweet Alliance.
- `CN` = Moe Promise.
- The 2012 CN Zone is Moe Promise, not Sweet Alliance.

## Evidence authority

For the TW2012 path currently under reconstruction:

1. Sweet Alliance client runtime captures and ResourceSystem data are client-side truth.
2. TW-labeled Sweet Alliance binaries/data are target evidence.
3. The 2012 CN/Moe Promise Zone is the closest server-side functional oracle and is used to reconstruct shared core systems.
4. Older/internal/dev builds are corroborating evidence only.

CN and TW are close enough that core Zone, character, map, and shared service behavior is expected to be highly comparable where the same source-region flags apply. Region-specific security, publisher authentication, login, version, certification, and anti-cheat checks must not be assumed identical.

When evidence conflicts, observed Sweet Alliance runtime behavior wins for the TW target.

## SHN parity data

No historical Sweet Alliance server data directory is assumed to exist. A local dummy `Hero`/`9Data/Hero` directory may be populated from the Sweet Alliance ResourceSystem SHNs for reconstruction of the Zone file-parity gate. Those local data files are runtime inputs and are intentionally excluded from Git.
