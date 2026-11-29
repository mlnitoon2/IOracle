"""Local I, Oracle protocol development server. No external services contacted."""
import argparse
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import sqlite3
import time
from urllib.parse import parse_qs, urlsplit
import xml.etree.ElementTree as ET

def xml(tag, children=()):
    root = ET.Element(tag)
    for name, attrs, value in children:
        child = ET.SubElement(root, name, attrs)
        if value is not None:
            child.text = str(value)
    return root

class OracleServer(ThreadingHTTPServer):
    def __init__(self, address, database):
        self.database = database
        with self.db() as db:
            db.executescript("""
                CREATE TABLE IF NOT EXISTS players(device TEXT PRIMARY KEY,name TEXT NOT NULL);
                CREATE TABLE IF NOT EXISTS predictions(device TEXT,qid INTEGER,survey INTEGER,answer INTEGER,
                    PRIMARY KEY(device,qid,survey));
                CREATE TABLE IF NOT EXISTS questions(id INTEGER PRIMARY KEY,text TEXT,category INTEGER,expires INTEGER,type INTEGER);
                CREATE TABLE IF NOT EXISTS options(qid INTEGER,id INTEGER,text TEXT,PRIMARY KEY(qid,id));
                CREATE TABLE IF NOT EXISTS answers(qid INTEGER PRIMARY KEY,answer INTEGER,activation INTEGER,source TEXT);
                CREATE TABLE IF NOT EXISTS submissions(id INTEGER PRIMARY KEY,question TEXT,a1 TEXT,a2 TEXT,a3 TEXT,a4 TEXT);
            """)
        super().__init__(address, Handler)

    @contextmanager
    def db(self):
        db = sqlite3.connect(self.database, timeout=5)
        try:
            with db:
                yield db
        finally:
            db.close()

    def seed_demo(self):
        with self.db() as db:
            db.execute("INSERT OR IGNORE INTO questions VALUES(1,?,1,?,0)",
                       ("Will the demo question work?",int(time.time())+86400))
            db.executemany("INSERT OR IGNORE INTO options VALUES(1,?,?)",[(1,"Yes"),(2,"No")])

class Handler(BaseHTTPRequestHandler):
    def send_xml(self, root, status=200):
        data = ET.tostring(root, encoding="utf-8", xml_declaration=True)
        self.send_response(status)
        self.send_header("Content-Type", "application/xml; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        self.dispatch({})

    def do_POST(self):
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if not 0 <= length <= 65536:
                return self.send_error(413)
            form = parse_qs(self.rfile.read(length).decode("utf-8"), keep_blank_values=True, max_num_fields=2048)
            self.dispatch(form)
        except (ValueError, UnicodeError):
            self.send_error(400)

    def dispatch(self, form):
        path = urlsplit(self.path).path
        endpoint = path.removeprefix("/iOracle/") if path.startswith("/iOracle/") else path.lstrip("/")
        get = lambda key: form[key][0]
        now = int(time.time())
        try:
            with self.server.db() as db:
                if endpoint == "login.php" and self.command == "POST":
                    device, name = get("udid"), get("name")
                    if not device or len(device)>256 or len(name)>256:
                        raise ValueError()
                    db.execute("INSERT INTO players VALUES(?,?) ON CONFLICT(device) DO UPDATE SET name=excluded.name",(device,name))
                    result = xml("login",[("time",{},now),("version",{},"1.0")])
                elif endpoint == "activequestions.php" and self.command == "GET":
                    result = ET.Element("qs")
                    for qid,text,cat,expiry,kind in db.execute("SELECT * FROM questions WHERE expires>? ORDER BY id",(now,)):
                        q=ET.SubElement(result,"q",{"i":str(qid),"q":text,"c":str(cat),"e":str(expiry),"t":str(kind)})
                        for aid,answer in db.execute("SELECT id,text FROM options WHERE qid=? ORDER BY id",(qid,)):
                            ET.SubElement(q,"a",{"i":str(aid),"a":answer})
                elif endpoint == "answers.php":
                    result = ET.Element("answers")
                    for key in form:
                        if form[key] != ["answer"]:
                            raise ValueError()
                        qid=int(key)
                        row=db.execute("SELECT answer,activation,source FROM answers WHERE qid=? AND activation<=?",(qid,now)).fetchone()
                        if row:
                            aid,activation,source=row
                            ET.SubElement(result,"answer",{"questionID":str(qid),"answerID":str(aid),"activationDate":str(activation),"source":source})
                elif endpoint == "settings.php" and self.command == "GET":
                    # Development values; original live configuration was not recovered.
                    result=xml("s",[("d",{"d":k,"v":str(v)},None) for k,v in
                        {"ShowAds":0,"QuestionCost":10,"PercentSpawnCap":100,"LoveFactorDenom":1}.items()])
                elif endpoint == "plantinfo.php" and self.command == "GET":
                    result=ET.Element("ps")  # no invented original plant tuning
                elif endpoint == "postpredictions.php" and self.command == "POST":
                    device = get("UDID")
                    qid, aid, survey = int(get("questionID")), int(get("answerID")), int(get("surveyResult"))
                    if survey not in (0,1) or not db.execute("SELECT 1 FROM players WHERE device=?",(device,)).fetchone():
                        raise ValueError()
                    if not db.execute("SELECT 1 FROM options JOIN questions ON questions.id=options.qid WHERE qid=? AND options.id=? AND expires>?",(qid,aid,now)).fetchone():
                        raise ValueError()
                    db.execute("INSERT INTO predictions VALUES(?,?,?,?) ON CONFLICT(device,qid,survey) DO UPDATE SET answer=excluded.answer",(device,qid,survey,aid))
                    result = ET.Element("ok")  # provisional acknowledgement, not recovered
                elif endpoint == "postuserquestions.php" and self.command == "POST":
                    values = [get("question")]+[get("answer"+str(i)) for i in range(1,5)]
                    if not values[0] or any(len(x)>255 for x in values):
                        raise ValueError()
                    db.execute("INSERT INTO submissions(question,a1,a2,a3,a4) VALUES(?,?,?,?,?)",values)
                    result = ET.Element("ok")  # provisional acknowledgement, not recovered
                elif endpoint == "surveyresults.php" and self.command == "POST":
                    qid=int(get("qid"))
                    result=ET.Element("survey")
                    for (aid,) in db.execute("SELECT answer FROM predictions WHERE qid=? AND survey=1",(qid,)):
                        ET.SubElement(result,"answer",{"answerID":str(aid)})
                elif endpoint == "questionresults.php" and self.command == "POST":
                    qid=int(get("qid"))
                    result=ET.Element("lifeline")
                    for aid,count in db.execute("SELECT answer,COUNT(*) FROM predictions WHERE qid=? AND survey=0 GROUP BY answer",(qid,)):
                        ET.SubElement(result,"answer",{"answerID":str(aid),"count":str(count)})
                elif endpoint in ("questionmasters.php","highscore.php","rewards.php","store_def.bin"):
                    # Do not claim unknown response contracts. These can be expanded after verification.
                    return self.send_xml(xml("error",[("message",{},"Response contract not yet implemented")]),501)
                else:
                    return self.send_error(404)
            self.send_xml(result)
        except (KeyError, ValueError, OverflowError, sqlite3.IntegrityError):
            self.send_error(400)

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--host",default="0.0.0.0")
    p.add_argument("--port",type=int,default=9060)
    p.add_argument("--db",default="ioracle-server.db")
    p.add_argument("--demo",action="store_true",help="Seed one synthetic test question")
    a=p.parse_args()
    with OracleServer((a.host,a.port),a.db) as server:
        if a.demo: server.seed_demo()
        print(f"I, Oracle development server listening on {a.host}:{a.port}",flush=True)
        server.serve_forever()

if __name__=="__main__":
    main()
