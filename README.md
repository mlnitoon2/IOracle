# I, Oracle

An unofficial reconstruction of Big Blue Bubble's I, Oracle, based on the surviving iOS 1.0 IPA. The aim is to preserve the original game and rebuild it in portable C++ using [HydraLegacy](https://github.com/mlnitoon2/HydraLegacy).

## Current progress

![Estimated reimplementation](https://img.shields.io/badge/reimplemented-73%25-blue)

**Estimated game reconstruction: 73%.** Pass 34 restores dedicated follower and plant detail layouts from the original XML structure, including individual stat rows, original artwork and a single Continue action. Pass 34 executes the original questioner, killFollower and follower coroutine branches through a bounded game facade; editor touch-up events run in full. Original live entity ownership and message scheduling remain pending. Pass 34 loads original per-plant animation definitions, resolves their sprite sheets and uses their authored frame timings, offsets and flips in the world and placement preview. Pass 33 also adds per-follower animation clocks, state transition resets, resolution DELAY support when present in original assets, and camera centering on follower stories. Pass 33 implements the original 4x4 fine-grid plant footprint as a 2x2 coarse footprint, including collision, preview, pathfinding, and compatible saves. Pass 32 also adds original editor command and wager arithmetic extraction with safe native fallbacks; exact script compatibility is tested against the staged assets. Pass 32 restores weighted random frontier expansion for new plant purchases and the original staged follower reward queue, with migration-compatible terrain and population saves. Pass 31 replaces the mobile admin dashboard with a reconstructed island editor: ground, shovel, path, lock/pan and exit, terrain persistence, protected plant/tree cells and path grid updates. Original editor toolbar art and exact bindings remain unavailable. Pass 29 introduces a narrow Lua 5.1 compatibility bridge for the recovered tutorial start/stop calls and compiles packaged original Lua scripts to identify remaining binding work. Pass 28 restores timed denomination gathering with path movement and the original population/capacity HUD counter. The hotfix for the fullscreen startup exception passed CI; device behavior is still not independently verified. Pass 27 moves asset extraction off the Android main thread, gates login until native resources and plant saves initialize, adds startup diagnostics and JNI exception guards. Pass 26 restores arrival coordinates, protects relationships in population deductions and reduces redundant movement and pairing work. Android launch remains device-unverified. Pass 25 connects original lifeline requests, survey result charts, plant inspection, newborn sprouting and persistent anniversaries. Pass 24 adds a persistent civilization snapshot, incremental prediction resolution the original daily reproduction interval, and original-art placement controls. Pass 23 restores weighted terrain frontier calculation, original cliff atlas boundary geometry, question costs, interactive follower stories and the original 230-entry name generator. Pass 22 restores the original initial ruby balance and out-of-questions text, improves island rendering and camera caching, adds immersive fullscreen, and restores the two-stage survey flow. Passes 20–21 focus on stability and original online tutorial spawning. Publish active server questions before starting a fresh game; there is no offline practice mode. Provisional estimate, not measured coverage. Pass 19 connects per-person path movement, exact category tints, denomination animation sets, relationship markers, illustrated nine-item store and base population capacity to the world. Original movement-state machine, persistent relationship history, reproduction, terrain expansion and Lua menus remain incomplete.

`LOCALSERVER` defaults to ON: `http://192.168.1.207:9060/`. Copy the self-contained `server/` folder to your LAN host and run `python server.py` from it (or `start.bat`). A Git checkout supports `server/start.bat update`. See the server README before migrating an existing root database. [Server instructions](server/README.md).

[Download IOracle.apk](https://github.com/mlnitoon2/IOracle/raw/refs/heads/main/IOracle.apk) (published after a verified default build) · [Android build logs](https://github.com/mlnitoon2/IOracle/actions/workflows/android.yml)

Start the server, then open **http://127.0.0.1:9060/admin** on the server PC. Run `python tools/format.py` to format tracked C++ files (clang-format 18 recommended); the Android workflow runs it automatically.

Pass 1 establishes the repository, reproducible IPA inspection, original asset import and the first reconstructed PersistentData methods. The Android client has a partial playable question/prediction and plant-purchasing loop; world and UI remain under reconstruction. The original binary contains ARMv6 and ARMv7 slices with debug symbols. No Android APK is required.

See [binary findings](docs/REVERSE_ENGINEERING.md), [build instructions](docs/BUILDING.md) and [evidence](evidence/ipa.json).

## Layout

- `include/game/`, `src/`: reconstructed game-specific C++.
- `assets/`: locally imported original data.
- `evidence/`: verified binary facts and generated inventories.
- `tools/`: IPA inspector and importer.
- `tests/`: behavior checks.

The repository's supplied assets.zip is used for build packaging. The original IPA executable and provisioning profile are not required. This is not the original source or an official release.

### Stable Android signing (required once)

CI previously generated a new debug certificate on every runner. Create a private PKCS12 keystore with alias `ioracle`, use the same password for the store and key, and configure repository Actions secrets `IORACLE_KEYSTORE_B64` (base64 of the file) and `IORACLE_KEYSTORE_PASSWORD`. Keep a backup of the keystore and password outside Git. The workflow will not publish a new root APK without these secrets, and pins the first stable certificate SHA-256 in `apk-signing-sha256.txt` to reject accidental key changes. Test artifacts without secrets are not upgrade-compatible. The first stable APK cannot upgrade older randomly signed builds unless their original key is available. Do not uninstall before backing up local data. Existing stored device UUIDs are retained; fresh installs use the Android ID scoped to device/user/signing key on Android 8+. A signer change may change that ID; missing old UUIDs cannot automatically be recovered.
