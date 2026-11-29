# Original I, Oracle 1.0 HTTP protocol (ARMv7)

Historical base: http://webdev.bigbluebubble.com/iOracle/. No traffic sent there. All addresses are Mach-O VM addresses, not file offsets (cstring VM minus 0x1000 in this slice).

CURLWrapper::init at 0x1dd7c0 configures CURLOPT_POST (47), CURLOPT_POSTFIELDSIZE (60), CURLOPT_POSTFIELDS (10015) only if the body is nonempty. Otherwise it uses default GET. URL is separate. OpenConnection supports a byte-vector destination or a file destination. ExecuteConnection and MsgFinishedDownload handle asynchronous completion.

| Endpoint | Method / body | Destination | Evidence |
|---|---|---|---|
| login.php | POST name=NAME&udid=DEVICE | memory (preload), login.xml (world) | 0x1c4f30, 0x1c4f52, 0x1c5006; 0x19de64 |
| activequestions.php | GET | activequestions.xml | 0x198c98 |
| answers.php | POST 12=answer&34=answer; empty body GET | answers.xml | 0x199068, 0x1990ac, 0x1990d0 |
| settings.php | GET | settings.xml | 0x198a7c |
| plantinfo.php | GET | plantinfo.xml | 0x198550 |
| store_def.bin | GET | store_def.bin | 0x1986c2 |
| postpredictions.php | POST answerID=2&questionID=5&UDID=DEVICE&surveyResult=1 | postprediction.xml | 0x18cf4a |
| postuserquestions.php | POST question=Q&answer1=A&answer2=B&answer3=C&answer4=D | postprediction.xml | 0x18cc8a |
| surveyresults.php | POST qid=5 | surveyresults.xml | 0x19e2f8 |

Other endpoints identified but not implemented: questionresults.php, questionmasters.php, rewards.php, highscore.php. Parameter order, result schema and authentication for those remain incomplete. The native request builder concatenates strings; portable callers must supply escaped form values where needed. The historical UDID is an identifier, not evidence of secure authentication; a replacement service should not use it as a secret. No production server is contacted.

## Responses

PreloadingContext::gotLogin at 0x1c51c8 parses the XML root login, child time (atoi, ToolBox::calibrateTime), and child version. Exact version 1.0 sets byte +0x84; mismatch opens updategame; failed download opens tryconnect.

Example synthetic response:
```xml
<login><time>1700000000</time><version>1.0</version></login>
```

XMLToSQL::insertNewQuestions at 0x19aa88 reads qs/q; attributes i, q, c, e, t; nested a with attributes i and a. e is expiry timestamp. On a newly inserted question, timer delay is expiry minus calibrated server time (0x19af54-0x19af6e).

```xml
<qs><q i="10" q="Example?" c="1" e="1700000600" t="0"><a i="1" a="Yes"/><a i="2" a="No"/></q></qs>
```

XMLToSQL::insertNewAnswers at 0x19a3d8 reads answers/answer attributes questionID, answerID, activationDate, source.
```xml
<answers><answer questionID="10" answerID="1" activationDate="1700000600" source="Example"/></answers>
```

LocalDB uses the original four-table schema; the unanswered query selects Predictions with no matching AnswerKey. The portable SQLite adapter uses bound SQL parameters, transactions, and insert-or-ignore for existing keys. Original iOracleDBHelper::insertRecord (0x196f14) checks recordCount, inserts only when zero, and returns whether inserted. Date storage encoding remains to be verified. ActiveQuestion::addThink 0x1c0cac schedules expiry; onExpired 0x1c0ce8 emits MsgQuestionExpired with the question ID. The portable list uses a frame tick with one-shot callbacks rather than the original TimerDispatch object lifecycle.

## Current limitations

Host integration uses HydraLegacy's shared native HTTP GET/POST adapter and a synthetic loopback fixture. The Android startup is not wired to transport yet. No original live service is contacted. XML parsing uses HydraLegacy. LocalDB currently builds only on hosts with SQLite3 installed (Android integration pending). The examples are synthetic test fixtures based on recovered tags, not captured server responses. Actual menu interaction, world initialization, and original response edge cases remain pending.

The original postPrediction(int,int,int) passes question ID first, answer ID second, survey flag third; the portable protocol::prediction helper names its arguments in wire field order (answer, question, device, survey).

## Pass 38 transport coverage
All thirteen known request builders now participate in the native HTTP probe against a temporary SQLite-backed replacement server (not a mock). It checks login, catalog, settings, plants, store bytes, prediction retry/conflict, survey, audience, masters, answer polling, leaderboards, rewards and encoded question submission. Android splits long unanswered lists into 512-field POSTs and isolates settings, plant and answer refresh failures. Server retries of already accepted predictions remain idempotent after expiry. Production server traffic and undocumented acknowledgement formats remain unavailable; this cannot establish exact historical backend parity.

Android adds a version-3 SQLite PendingPredictions table without altering the four original tables or claim ledger. A locally validated prediction/survey is recorded before HTTP submission; a successful response inserts the original Predictions row and removes the journal row in one transaction. Reconnect retries pending entries even if their original question is no longer active. Definitive HTTP 400/409 removes the rejected pending entry; transient failures retain it. This relies on the replacement server's idempotent accepted retry behavior and does not add any wire fields. This client path requires device testing; the host probe tests the server-side contract only.
