# I, Oracle

An unofficial reconstruction of Big Blue Bubble's I, Oracle, based on the surviving iOS 1.0 IPA. The aim is to preserve the original game and rebuild it in portable C++ using [HydraLegacy](https://github.com/mlnitoon2/HydraLegacy).

## Current progress

![Estimated reimplementation](https://img.shields.io/badge/reimplemented-20%25-blue)

**Estimated game reconstruction: 20%.** Provisional estimate, not measured symbol coverage. Pass 8 restores early Hydra box rendering and adds an original-asset question panel with native hit testing; question selection, confirmation and results still use temporary Android dialogs. Original Lua menu execution and full world behavior remain incomplete. Build and rendering verification are tracked by CI.

`LOCALSERVER` defaults to ON: `http://192.168.1.207:9060/`. Run `python server/server.py` on your LAN host. [Server instructions](server/README.md).

[Download IOracle.apk](https://github.com/mlnitoon2/IOracle/raw/refs/heads/main/IOracle.apk) (published after a verified default build) · [Android build logs](https://github.com/mlnitoon2/IOracle/actions/workflows/android.yml)

Start the server, then open **http://127.0.0.1:9060/admin** on the server PC. Run `python tools/format.py` to format tracked C++ files (clang-format 18 recommended); the Android workflow runs it automatically.

Pass 1 establishes the repository, reproducible IPA inspection, original asset import and the first reconstructed PersistentData methods. The preview is a diagnostic executable, not a playable client. The original binary contains ARMv6 and ARMv7 slices with debug symbols. No Android APK is required.

See [binary findings](docs/REVERSE_ENGINEERING.md), [build instructions](docs/BUILDING.md) and [evidence](evidence/ipa.json).

## Layout

- `include/game/`, `src/`: reconstructed game-specific C++.
- `assets/`: locally imported original data.
- `evidence/`: verified binary facts and generated inventories.
- `tools/`: IPA inspector and importer.
- `tests/`: behavior checks.

The repository's supplied assets.zip is used for build packaging. The original IPA executable and provisioning profile are not required. This is not the original source or an official release.
