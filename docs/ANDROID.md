# Android Pass 2

Download the IOracle-arm64-APK artifact from the Android workflow after it succeeds. It contains the debug-signed IOracle-arm64.apk. This preview loads the original splash image and reads the loading and BBB AE compositions using HydraLegacy. It does not yet run a full game loop or original server.

The manifest uses com.bigbluebubble.ioracle, an exported launcher activity, portrait layout (matching the 640x960 startup assets), GLES1 and Internet permission. No legacy signing identity is reused. No cleartext networking is enabled.

The workflow checks out the exact HydraLegacy revision a2b4bb93174989c9e14fc0d0ad869dac693ca6a7. Since HydraLegacy is private, add a read-only HYDRA_REPO_TOKEN Actions secret to **IOracle** if the default repository token cannot read it. The same secret name in RaftPirates does not automatically propagate.

The build stages the existing assets.zip by detecting the game data root and verifies every staged file is present byte-for-byte in the APK. It does not require the IPA. Local host asset probe requires a Hydra-enabled CMake build:
```
cmake -S . -B build/probe -DIORACLE_USE_HYDRA=ON
cmake --build build/probe --target ioracle_asset_probe
python tools/stage_apk_assets.py assets.zip build/android-stage/assets
build/probe/ioracle_asset_probe build/android-stage/assets/data
```

Animation classification: all eight AE-style BINs from the IPA match Rev 1.5's sparse aligned layout exactly; the last five channels are empty in these samples, so no new revision ID is justified. Older spriteSheet / Animation XML is now handled in HydraLegacy, not IOracle.
