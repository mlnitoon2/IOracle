# I, Oracle network protocol

## Building and running

Run `python server/server.py` on 192.168.1.207. Python 3.9+, standard library only. Listens on port 9060; allow TCP 9060 on your private LAN firewall. Use `--host 127.0.0.1` for local-only testing. The server is a development implementation, not hardened for public Internet exposure. Device identifiers are not authentication secrets. The database begins empty. Add `--demo` to seed one synthetic question for testing.

CMake: `-DLOCALSERVER=ON` (default) selects `http://192.168.1.207:9060/`; OFF selects the original `http://webdev.bigbluebubble.com/iOracle/`. The Android workflow exposes a boolean LOCALSERVER input for manual builds; push builds always default ON. Android permits HTTP because both original and local URLs use HTTP. The Android startup sends a generated persistent UUID and the temporary name Oracle, then downloads questions. Tap the splash to retry. The original UI is not implemented.

## Keeping the server updated

Clone once (if not already cloned): `git clone https://github.com/mlnitoon2/IOracle.git`. From the repository directory, stop the server with Ctrl+C, run `git pull --ff-only`, then restart `python server/server.py`. Your SQLite database is ignored by Git and migrations preserve rows. No individual source files need to be copied. On Windows use `server\start.bat` (starts server) or `server\start.bat update` (fast-forward update then start). It never replaces local modifications; resolve any Git conflict before proceeding.

## Admin panel

Run `python server/server.py`, then open [http://127.0.0.1:9060/admin](http://127.0.0.1:9060/admin) on the server PC. Create questions with 2–4 answers, choose category/type IDs and expiry, approve or reject player submissions, see prediction counts, close and resolve questions, change settings, designate masters, queue ruby rewards, and edit the 12 plant records. Resolving inserts an immutable answer key and closes the question. The page is localhost-only; LAN players cannot access it. No public Internet exposure is supported.

For Android testing, connect to the server and tap the world to open the temporary question menu. Refresh questions after publishing, select an answer, submit a prediction, then resolve the question in the admin panel and select My predictions on the device. The Android database uses the original four table definitions. The original-asset question and wager panels are connected; the world, population replay and some menus remain testing adapters.

## Request and response reference

Requests use HTTP GET with no body or POST with a nonempty form-encoded body. Field names are case-sensitive. The original URL and destination files are recorded in [binary evidence](../docs/NETWORKING.md). Examples are synthetic, not captured original server replies.

| Endpoint | What the client sends | What it expects | Development server |
|---|---|---|---|
| login.php | POST name=Oracle&udid=DEVICE | XML login/time and login/version | yes |
| activequestions.php | GET | qs/q, nested a | yes |
| answers.php | POST 12=answer&34=answer, GET when empty | answers/answer | yes |
| settings.php | GET | s/d with d and v attributes | yes, provisional values |
| plantinfo.php | GET | ps/p, fields i,pop,rr,l,d,rt | 12 editable local records |
| store_def.bin | GET | Original aligned binary store definition | yes, unchanged bytes |
| postpredictions.php | POST answerID=2&questionID=5&UDID=DEVICE&surveyResult=0 | postprediction.xml, acknowledgement schema unknown | stores prediction; provisional <ok/> |
| postuserquestions.php | POST question=Q&answer1=A&answer2=B&answer3=C&answer4=D | postprediction.xml, schema unknown | stores submission; provisional <ok/> |
| surveyresults.php | POST qid=5 | survey/answer, repeated answerID entries | yes |
| questionresults.php | POST qid=5 (shared request routine) | lifeline/answer, answerID and count | yes |
| questionmasters.php | POST qid=5 | lifeline/answer, answerID and count | yes, local admin-designated masters |
| highscore.php | POST udid=DEVICE&days=7 or days=30 | highscores/highscore (user,count); user (position, zero-based) | yes, local score policy |
| rewards.php | POST udid=DEVICE | rewards/reward, amount and message | yes, queued by admin |

Original client polls questions and answers every six hours, settings every ten minutes and plant info every six hours. The Android Pass 5 preview performs initial login and questions only; recurring poll integration is pending.

### Login

```xml
<login><time>1700000000</time><version>1.0</version></login>
```

Unix server time, exact version 1.0. Wrong version opens updategame; failure opens tryconnect in the original.

### Active questions

```xml
<qs><q i="10" q="Example?" c="1" e="1700000600" t="0">
  <a i="1" a="Yes"/><a i="2" a="No"/>
</q></qs>
```

i = ID, q = question, c = category, e = expiry timestamp, t = type; nested a has i = answer ID and a = answer text. Original packaged database contains no question rows.

### Answer keys

```xml
<answers><answer questionID="10" answerID="1" activationDate="1700000600" source="Example"/></answers>
```

### Settings

```xml
<s><d d="ShowAds" v="0"/><d d="QuestionCost" v="10"/>
<d d="PercentSpawnCap" v="100"/><d d="LoveFactorDenom" v="1"/></s>
```

Values are floats in the parser; ShowAds is converted to an integer in the native setter. Example values are development choices, not original production settings.

### Plant info

```xml
<ps><p i="1" pop="2" rr="3" l="4" d="5" rt="6"/></ps>
```

i, pop, rr, rt are read as integers; l and d as floats. Original gameplay meanings still being verified. No production values invented.

### Rewards / lifeline

```xml
<rewards><reward amount="4" message="Example"/></rewards>
<lifeline><answer answerID="1" count="5"/></lifeline>
```

Separate responses, not a single XML document. Rewards display the message and rupee amount. The admin may queue a local ruby reward for any registered device. The original protocol has no reward ID or acknowledgement, so the server marks it sent atomically before returning it: this avoids duplicates but an interrupted response can lose delivery. The admin can manually reissue if appropriate.

Survey responses contain one answer element per response, not aggregate counts. Example: `<survey><answer answerID="1"/><answer answerID="1"/><answer answerID="2"/></survey>`. The native code increments its answer bucket for each entry. The development server stores predictions and submitted questions, but its <ok/> acknowledgement is provisional. The high-score and reward POST request bodies and XML tags are verified from the executable. The local ranking policy counts correct non-survey predictions resolved during the requested window and returns the top ten with the caller's zero-based rank. Master eligibility is an admin designation, not a recovered historical policy. The original plants.bin contains 12 IDs and asset paths but no balance values; the local defaults are editable. All 13 known endpoints now have implementations; production equivalence is not claimed. More details: [original disassembly notes](../docs/NETWORKING.md).

### Store definition

GET /store_def.bin returns application/octet-stream, 3244 original bytes. The server automatically reads the file from assets/data/xml_bin/store_def.bin or assets.zip (including nested data prefixes). Use --store PATH to override. No XML or JSON wrapping. The Android client loads the packaged catalog at startup and requests a refresh after login, retaining the local version on failed or invalid downloads. This is catalog loading only, not real-money purchase support. See [store layout and values](../docs/STORE.md).
