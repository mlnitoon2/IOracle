# Original assets

Run `python tools/import_assets.py path/to/ioracle.ipa` to extract only the original app's data directory into `assets/data/`. Original bytes are preserved, including UTF-16 menus, binary XML, PNG/PVR textures, audio, Lua and SQLite. They are ignored by Git.
