# I, Oracle

An unofficial reconstruction of Big Blue Bubble's I, Oracle, based on the surviving iOS 1.0 IPA. The aim is to preserve the original game and rebuild it in portable C++ using [HydraLegacy](https://github.com/mlnitoon2/HydraLegacy).

## Current progress

![Estimated reimplementation](https://img.shields.io/badge/reimplemented-6%25-blue)

**Estimated game reconstruction: 6%.** Provisional estimate, not measured coverage. Pass 4 adds recovered HTTP request builders, XML response decoders, preloading login state, active-question timers and optional host SQLite persistence. The Android startup preview builds; gameplay and live networking are not yet wired. [Original networking findings](docs/NETWORKING.md).

[Android APK builds](https://github.com/mlnitoon2/IOracle/actions/workflows/android.yml)

Pass 1 establishes the repository, reproducible IPA inspection, original asset import and the first reconstructed PersistentData methods. The preview is a diagnostic executable, not a playable client. The original binary contains ARMv6 and ARMv7 slices with debug symbols. No Android APK is required.

See [binary findings](docs/REVERSE_ENGINEERING.md), [build instructions](docs/BUILDING.md) and [evidence](evidence/ipa.json).

## Layout

- `include/game/`, `src/`: reconstructed game-specific C++.
- `assets/`: locally imported original data.
- `evidence/`: verified binary facts and generated inventories.
- `tools/`: IPA inspector and importer.
- `tests/`: behavior checks.

The repository's supplied assets.zip is used for build packaging. The original IPA executable and provisioning profile are not required. This is not the original source or an official release.
