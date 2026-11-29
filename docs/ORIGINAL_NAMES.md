# Original names and source layout

ARMv7 STABS entries record game/src/gameworld/GameWorldContext.cpp, game/src/gameworld/objects/PersonObject.cpp, game/src/gameworld/tools/ToolBox.cpp and game/src/ActiveQuestions.cpp. New reconstructed source follows those basenames and relative directories. Original namespaces game::objects and game::tools are retained. The original file layout is not the recovered original source code.

| Original symbol | ARMv7 address | Reconstructed behavior |
|---|---|---|
| game::tools::ToolBox::setCameraTopLeft(float,float) | 0x1b5088 | writes camera coordinates |
| game::tools::ToolBox::calibrateTime(int) | 0x1b5354 | captures local and server timestamps |
| game::tools::ToolBox::getLocalTime() | 0x1b5370 | local Unix time |
| game::tools::ToolBox::getServerTime() | 0x1b5384 | local now - local calibration + server calibration |
| game::tools::ToolBox::setStoryLock(bool) | 0x1b531c | stores flag and emits update (portable callback) |
| game::objects::PersonObject::setRelationshipStatus(RELATIONSHIP_STATUS) | 0x1b0e58 | writes state and clears byte +0x18c |
| game::objects::PersonObject::getSoulMatePtr() | 0x1b0e64 | returns pointer |
| game::objects::PersonObject::setMovementState(ENTITY_MOVEMENT_STATES) | 0x1b0e6c | writes movement state |
| game::objects::PersonObject::setSoulMatePtr(PersonObject*) | 0x1b0e74 | assigns pointer, copies non-null partner name, clears byte +0x18c |
| game::objects::PersonObject::setFollowerState(FOLLOWER_STATES) | 0x1b0f3c | sets state and enables touch |
| game::GameWorldContext::checkForNewQuestions() | 0x19db5c | tests PersistentData question size |
| game::GameWorldContext::outOfStuffToDo() | 0x19d7b8 | tests question availability and waiting follower counts; unlocks story when all zero |

Portable helper names (clock injection, adapters, Protocol, WorldPreview, AndroidGame, HTTP probes) are explicitly new code, not original methods or source filenames. PersonObject is a partial portable representation, not a reconstructed complete inheritance chain, and enum names for unknown values are deliberately not invented. Hydra store reader uses a portable sys::store namespace; the original serialized StoreData class is global. Original ABI compatibility is not claimed.

## Pass 8
No new source files were introduced. Existing WorldPreview and AndroidGame adapters gained only the methods needed to open and hit-test a native question panel. It uses the original question.xml / template_question_archive box and font choices through existing Hydra MenuRuntime; explicit portable layout replaces still-unbound Lua. The old native Box format is implemented inside existing Hydra GfxBox, leaving newer NineSlice resources unchanged. Native selection and answer touch are not claimed as original method names.

## Pass 9
The previous asset probe failed at the original iOracle_font alphabet/metric length check. The IPA's iOracle_font.font is 457 bytes (version 11, 150 metrics); the UTF-16LE alphabet is 290 bytes (144 code units). title_berlin.font has 144 metrics and the same 144-character alphabet. All metric rectangles fit their respective original 460x352 and 976x480 atlases. ARMv7 ResourceSpriteFont::Open at 0x285ae0 reads the alphabet separately (0x285e84 onward), builds the index map (0x28607c), then loads metrics using the font header count (0x2863e8–0x2864f4). Hydra now bounds-checks all metrics and maps only the supplied alphabet. The extra six metrics remain unmapped, rather than inventing characters. Original question.xml references gfx/box/textbox_green/speechhook and template_question_archive.xml references textbox_purple_down.xml; both are used in the existing native panel. The panel is still an adaptation. Original question expiry is timer-driven; the portable runtime now removes expired IDs from the existing queue using calibrated server time. The original gotMsgQuestionExpired at 0x19dd7c calls checkForNewQuestions when its +0xec flag is clear; the adapter does not claim the entire original message dispatch or menu state. No new files were introduced.

## Pass 10 — wagers and prediction queries
Original global Lua exports: activeQuestionID() 0x18b160, setActiveQuestion(int) 0x18b254, postPrediction(int,int,int) 0x18cec8, questionWager(int) 0x18d29c, setWager(int) 0x18d7a4, questionHasAnswer(int) 0x18daf8, haveCorrectPrediction(int) 0x18dd78, playerPrediction(int) 0x18e12c, correctAnswer(int) 0x18e424. The portable host implementations use explicit LocalDB ownership, not original global singleton ABI. The original wager lookup selects Predictions with QuestionID=%d and reads Wager; setWager builds UPDATE Predictions SET Wager = ... WHERE QuestionID = ... and emits MsgWagerSet. The original comparison uses Predictions left joined with AnswerKey, Survey=0. Missing values return safe portable sentinels; setWager enforces the 1–5 menu range. postPrediction's wire body has no wager. Android stores it locally after acknowledgement in the existing Predictions table. The native wager panel adapts wager.xml and template_gamblebutton.xml, using wager_empty, level1_stand_down, button_idle and confirm from buttons.xml. The original questioner.lua calls addPeople(qid,cat,2*wager-1) on correct, removePeople(cat,wager-1) and killFollower.lua on incorrect. No population payout is applied yet: ObjectContainer denomination/cap/animation behavior is not reconstructed. This is not a real-money wager.
