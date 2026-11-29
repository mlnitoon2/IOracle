# I, Oracle network protocol

## Building and running

Copy the entire `server/` directory anywhere on 192.168.1.207, then run `python server.py` from it. The folder is self-contained; the APK, HydraLegacy and assets.zip are not needed. The original store_def.bin and plants.bin are bundled. The SQLite database defaults to this directory, even when launched from another working directory. Python 3.9+, standard library only. Listens on port 9060; allow TCP 9060 on your private LAN firewall. Use `--host 127.0.0.1` for local-only testing. The server is a development implementation, not hardened for public Internet exposure. Device identifiers are not authentication secrets. The database begins empty. For real gameplay, publish questions in the admin panel before starting a new client. `GET /activequestions.php` must return `<qs>` containing at least one `<q>` with a future Unix expiry, unique ID and two to four answers. Login does not return followers: the client spawns questioners from these questions. `--demo` is an explicit server testing option only, not automatic production content.

CMake: `-DLOCALSERVER=ON` (default) selects `http://192.168.1.207:9060/`; OFF selects the original `http://webdev.bigbluebubble.com/iOracle/`. The Android workflow exposes a boolean LOCALSERVER input for manual builds; push builds always default ON. Android permits HTTP because both original and local URLs use HTTP. The Android startup sends a generated persistent UUID and the temporary name Oracle, then downloads questions. Tap the splash to retry. The original UI is not implemented.

## Keeping the server updated

If you use a Git checkout, stop the server with Ctrl+C and run `server\start.bat update` on Windows (or `git pull --ff-only` and restart). A standalone copy can be started with `start.bat` or `python server.py`, without Git. For standalone updates, replace the source and binary files but retain the database.

**Existing installations:** previous versions defaulted to `ioracle-server.db` in the repository root or the launch directory. Stop the old server and back up the database before copying it into this folder as `ioracle-server.db`, or run `python server.py --db PATH_TO_EXISTING_DB`. Do not overwrite an existing database. This migration is deliberately manual so a standalone server never reads a parent directory by default.

## Admin panel

Run `python server.py` from this folder, then open [http://127.0.0.1:9060/admin](http://127.0.0.1:9060/admin) on the server PC. Create questions with 2–4 answers, choose category/type IDs and expiry, approve or reject player submissions, see prediction counts, close and resolve questions, change settings, designate masters, queue ruby rewards, and edit the 12 plant records. Resolving inserts an immutable answer key and closes the question. The page is localhost-only; LAN players cannot access it. No public Internet exposure is supported.

### In-game admin access (Pass 30)

The same server dashboard is now available from **Menu → More options → Settings → Admin access**. It is a development feature, not recovered original game UI. It is disabled by default. On the server PC, stop the running server and start:

```cmd
python server.py --mobile-admin
```

Connect your Android device over authorized USB debugging and run:

```cmd
adb reverse tcp:9061 tcp:9061
```

Enter the mobile admin key printed by the server into the game. The key changes on every server restart; it is not stored by the client. The dashboard uses a session cookie and the existing CSRF validation. It accepts requests only from localhost and cannot be reached directly over LAN. The dedicated mobile listener uses port 9061 and does not serve the desktop admin or gameplay routes. Keep the key private, and enable USB debugging only for trusted devices. Close the admin dashboard to clear the mobile cookie. To disable access, restart the server without the flag and remove the forwarding with `adb reverse --remove tcp:9061`. The normal PC admin panel and gameplay endpoints are unchanged.

For Android testing, create an active question, connect to the server and press Continue on the welcome screen. The first real questioner should sprout and display a question mark. Tap the questioner to predict. A fresh database with no active questions cannot produce a questioner; publish a question and refresh. Refresh questions after publishing, select an answer, submit a prediction, then resolve the question in the admin panel and select My predictions on the device. The Android database uses the original four table definitions. The original-asset question and wager panels are connected; the world, population replay and some menus remain testing adapters.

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

GET /store_def.bin returns application/octet-stream, 3244 original bytes. The server reads its own bundled store_def.bin directly. The 544-byte original plants.bin supplies the twelve plant IDs. Both files are byte-identical to the IPA. Use --store PATH to override. No XML or JSON wrapping. The Android client loads the packaged catalog at startup and requests a refresh after login, retaining the local version on failed or invalid downloads. This is catalog loading only, not real-money purchase support. See [store layout and values](../docs/STORE.md).
