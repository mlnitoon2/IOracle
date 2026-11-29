# Pass 5 evidence
- XMLToSQL::adjustSettings at 0x199f30: s/d, attribute d and v, keys ShowAds, QuestionCost, PercentSpawnCap, LoveFactorDenom.
- XMLToSQL::adjustPlantInfo at 0x199c18: ps/p, i, pop, rr, l, d, rt, with ReadInt/ReadFloat calls at 0x199d26 through 0x199d9e.
- GameWorldContext::gotRewards at 0x19e6e4: rewards/reward, amount (0x19e818), message (0x19e850).
- GameWorldContext::questionResultsDownloaded at 0x19ef1c: lifeline/answer, count and answerID.
- GameWorldContext::surveyResultsDownloaded at 0x19e4f8: survey/answer; ReadInt(answerID) at 0x19e602 increments the corresponding bucket once for each element. No count field is read.
- GameWorldContext::questionResults at 0x19f13c: qid=, questionmasters.php / questionresults.php, questionresults.xml.
- GameWorldContext::readHighScore at 0x19eaf8: highscores/highscore, count, user, position. Full behavior remains pending. Highscore and rewards request strings are adjacent at VM 0x42ec40; exact call sites not recovered in this pass.

The new shared Android transport lives in HydraLegacy. The IOracle JNI adapter constructs requests with the C++ build-selected base URL and uses Java only for background transport. The Android client currently connects and downloads question data into its partial in-memory question list; no original login UI, persistent Android DB, recurring polls, or gameplay is claimed. Server implementation is a development subset. Progress is an estimate, not a symbol-matching measurement.
