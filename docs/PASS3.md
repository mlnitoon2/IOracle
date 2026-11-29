# Pass 3 — startup, menus and server base

Source: original iOS 1.0 ARMv7 Mach-O. These are portable reimplementations, not an original object layout.

## ServerPoller

Constructor 0x198444 initializes next timestamps (+0x14, +0x18, +0x1c) and enabled byte (+0x24) to zero. At 0x1994e4, tick checks enabled, calls ToolBox::getLocalTime, compares absolute timestamps and schedules the following:

| Methods | Address | Interval |
|---|---|---|
| pollQuestions / pollAnswers | 0x198c98 / 0x198eec | 0x5460 = 21600 seconds |
| pollSettings | 0x198a7c | 0x258 = 600 seconds |
| pollPlantInfo | 0x198550 | 21600 seconds |

The tick float argument is not used for scheduling. First enabled tick runs all three groups in order. Missed intervals are not replayed. Request callbacks are injected adapters; HTTP submission, response formats and login are not yet implemented.

The original base URL recovered from pollQuestions and pollPlantInfo sprintf arguments is http://webdev.bigbluebubble.com/iOracle/ (cstring 0x42e23b). This is historical evidence only; no requests are made there. pollQuestions builds the URL with %s%s (0x43ea0c), activequestions.php (0x42e7fc), output activequestions.xml (0x42e810), and CURLManager::OpenConnection. plantinfo.php is at 0x42e7b8. Other literal endpoint strings include answers.php, settings.php, login.php, postpredictions.php, postuserquestions.php, questionmasters.php, questionresults.php, surveyresults.php, rewards.php and highscore.php. Login-associated strings include name= and &udid=; exact request method/encoding not yet established. Answers has an unanswered-predictions SQL query; the exact wire body needs a separate pass. The native protocol is HTTP/CURL, not SmartFox.

## World base

stopSpawning (0x19d26c) and startSpawning (0x19d274) set byte +0x125. questionWaiting (0x19d27c) counts people whose +0x1d8 integer equals 1; exclamationWaiting (0x19d2b0) counts state 4. The portable adapter accepts these state values, not yet reconstructed PersonObject instances.

## Startup and assets

bbb_splash.bin: single composition "gfx/bbb logo", 320x480, 6.5948567 seconds, non-looping marker -1. loading_animation.bin: "loading_anim", 208x208, 2.0666666 seconds, loop marker 0. Both remain Rev 1.5 compatible. Seven referenced images are absent in the supplied IPA:

- gfx/bbb_bg.png
- gfx/bbb_logo_animated.png
- gfx/fire_strip.png
- gfx/logo_char.png
- gfx/logo_spark.png
- gfx/menus/loadingrays.png
- gfx/menus/loadingrays2.png

The preview skips unavailable animations and displays the surviving original 640x960 splash. If supplied assets contain the missing files, Hydra's renderer can draw the animations. This is a provisional preview sequence, not the original context transition implementation. The original bbb_splash_menu.xml invokes lua_sys.loadFireworksRacing(0) on init.

Menus are parsed as XML into a registry, with per-file errors retained. Several menus falsely declare UTF-16 while containing UTF-8, some with a BOM (tryconnect.xml); shared fix is in HydraLegacy. No Lua execution or interactive menu layout is claimed. Original menu templates and game bindings still need implementation.

The original database schema is recorded in evidence/database.sql; original tables contain zero rows. No invented production questions are included.

## Build

Android is pinned to HydraLegacy e8e5e395e0a21b5c5266d865bf292e9350024bc5. A repository-local HYDRA_REPO_TOKEN is still necessary while HydraLegacy is private. The Android build is not verified until CI succeeds. Host tests cover the reconstructed polling and world-state logic without network access.
