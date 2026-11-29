# Pass 1: Binary findings

The input is iOS bundle com.bigbluebubble.ioracle version 1.0. The universal Mach-O has ARMv7 and ARMv6 slices; LC_ENCRYPTION_INFO reports cryptid 0 in both. LC_SYMTAB includes debug/STABS records as well as ordinary symbols. These counts are not unique functions.

Original game source basenames recovered from debug entries include Game.cpp, GameMain.cpp, GameLoading.cpp, GameWorldContext.cpp, GameWorldWrapper.cpp, PreloadingContext.cpp, PreloadingContextWrapper.cpp, PersistentData.cpp, ActiveQuestions.cpp, LocalDB.cpp, iOracleDBHelper.cpp, XMLToSQL.cpp, ServerPoller.cpp, EntityObject.cpp, DynamicObject.cpp, StaticObject.cpp, ObjectContainer.cpp, PersonObject.cpp, PlantObject.cpp, RubyObject.cpp, EyeInSky.cpp, ToolBox.cpp, pathworld.cpp, lua_game_global.cpp and luabind_generated.cpp.

## First reconstructed methods (ARMv7)

| Address | Method | Observed behavior |
|---|---|---|
| 0x1924a4 | PersistentData::unload | returns immediately |
| 0x1924a8 | setSelectedEntity | stores pointer at +0x20 |
| 0x1924ac | questionSize | reads count at +0x64 |
| 0x1924c0 | removeQuestionID | invokes SuperVector<int>::remove on +0x60 |
| 0x192580 | popQuestionID | reads first ID from +0x6c, removes it, returns ID |
| 0x1925ec | pushSurveyQuestion | inserts into container +0x78 |
| 0x192600 | pushQuestion | inserts into container +0x60 |
| 0x194374 | SuperVector<int>::remove | finds first equal ID, swaps in last ID, decrements count |
| 0x1959e8 | SuperVector<int>::insert | appends and increments count |

The portable implementation uses std::vector, not the original ARM32 object layout. An empty pop throws rather than accessing invalid memory. Return types not encoded by the original mangling are inferred; full ABI and call sites are not yet verified.

## Architecture

- `game::ServerPoller`: pollPlantInfo, pollSettings, pollQuestions, pollAnswers, tick and network::msg::MsgFinishedDownload handlers.
- `game::GameWorldContext`: login, question and survey results, rewards, highscores, spawning, plant placement, touch input, saving.
- `game::ActiveQuestion`: addThink registers a TimerDispatch callback unless a flag is set; onExpired sends MsgQuestionExpired.
- `game::objects::PersonObject` and ObjectContainer: movement, relationship handling, animation, question/answer and follower behavior.
- `game::XMLToSQL`, LocalDB, iOracleDBHelper: local persistence and downloaded XML processing.
- `iOracleStartup`: startup, preloader, resource caching, question and answer messages.
- `sys::`, LuaScript2, TinyXML, OpenAL, OpenGLES and SQLite are present. The game appears to use an older Hydra generation than Raft Pirates. Do not assume the Raft Pirates SmartFox protocol; observed networking uses download callbacks, and request formats remain unverified.

The packaged SQLite database contains Answers, AnswerKey, Predictions and Questions, all empty. Thus offline questions need separate evidence or clearly labeled test fixtures. Menus include question, answer, wager, surveyresults, store, mainmenu, hud, options, tutorial and networkerror. Six Lua files cover bounce, follower, killFollower, miracles, questioner and tutorial.

## Next pass

Recover startup and GameWorldContext lifecycle; map original HTTP requests from ServerPoller and XMLToSQL call sites; compare the older engine symbols against HydraLegacy; inspect resource loading, UTF-16 menus and Lua bindings. Do not connect to original live services while reconstructing.
