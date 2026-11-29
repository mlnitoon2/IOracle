# Build and inspect

Requires CMake 3.16+, C++17 and Python 3.9+. From the repository root:

```powershell
python tools/inspect_ipa.py "C:/path/I, Oracle.ipa"
python tools/import_assets.py "C:/path/I, Oracle.ipa"
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Run build/Release/ioracle_preview.exe (Visual Studio generator), or build/ioracle_preview on a single-config Unix generator. This is a diagnostic, not a graphical game.

To opt into Hydra integration, place an accessible HydraLegacy checkout next to this repository and configure with -DIORACLE_USE_HYDRA=ON. You may override HYDRA_LEGACY_DIR. This path needs Hydra's own dependencies and is not verified in Pass 1. Default CI intentionally does not require access to a private repository.

The Python inspector writes inventories under evidence/generated/. Use llvm-objdump --macho --arch=armv7 --disassemble original/ioracle for manual disassembly after extracting the executable locally. No modern iOS or Android app packaging is implemented yet.
