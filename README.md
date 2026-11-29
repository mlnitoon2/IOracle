# I, Oracle

An unofficial reconstruction of Big Blue Bubble's I, Oracle, based on the surviving iOS 1.0 IPA. The aim is to preserve the original game and rebuild it in portable C++ using [HydraLegacy](https://github.com/mlnitoon2/HydraLegacy).

## Current progress

Pass 1 establishes the repository, reproducible IPA inspection, original asset import and the first reconstructed PersistentData methods. The preview is a diagnostic executable, not a playable client. The original binary contains ARMv6 and ARMv7 slices with debug symbols. No Android APK is required.

See [binary findings](docs/REVERSE_ENGINEERING.md), [build instructions](docs/BUILDING.md) and [evidence](evidence/ipa.json).

## Layout

- `include/game/`, `src/`: reconstructed game-specific C++.
- `assets/`: locally imported original data.
- `evidence/`: verified binary facts and generated inventories.
- `tools/`: IPA inspector and importer.
- `tests/`: behavior checks.

No original IPA, executable, artwork, provisioning profile or service credentials are redistributed by this repository. This is not the original source or an official release.
