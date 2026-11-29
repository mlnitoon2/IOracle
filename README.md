# I, Oracle

An unofficial reconstruction of Big Blue Bubble's I, Oracle, based on the surviving iOS 1.0 IPA. The aim is to preserve the original game and rebuild it in portable C++ using [HydraLegacy](https://github.com/mlnitoon2/HydraLegacy).

## Current progress

![Estimated reimplementation](https://img.shields.io/badge/reimplemented-13%25-blue)

**Estimated game reconstruction: 13%.** Provisional estimate, not measured coverage. Pass 6 reconstructs the original store catalog reader and server download, and adds an asset-based terrain/character rendering preview after login. Original world layout, interactive menus, purchases and full simulation remain incomplete. [Store evidence](docs/STORE.md) · [Network request reference](server/README.md).

`LOCALSERVER` defaults to ON: `http://192.168.1.207:9060/`. Run `python server/server.py` on your LAN host. [Server instructions](server/README.md).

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
