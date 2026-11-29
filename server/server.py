"""Local I, Oracle protocol development server. No external services contacted."""
import argparse
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import sqlite3
from pathlib import Path
import struct
import time
import secrets
import threading
import admin
from urllib.parse import parse_qs, urlsplit
import xml.etree.ElementTree as ET

def xml(tag, children=()):
    root = ET.Element(tag)
    for name, attrs, value in children:
        child = ET.SubElement(root, name, attrs)
        if value is not None:
            child.text = str(value)
    return root

SERVER_DIR = Path(__file__).resolve().parent

def load_store(path=None):
    data = Path(path if path is not None else SERVER_DIR/"store_def.bin").read_bytes()
    if not data or len(data)>4*1024*1024:
        raise ValueError("Invalid store definition size")
    return data

def load_plant_ids():
    data = (SERVER_DIR/"plants.bin").read_bytes()
    if len(data)<4:
        raise ValueError("Truncated plants.bin")
    count, = struct.unpack_from("<I",data)
    if count!=12:
        raise ValueError("Unexpected original plant count")
    offset=4
    ids=[]
    for _ in range(count):
        if offset+8>len(data):
            raise ValueError("Truncated plant record")
        plant,length=struct.unpack_from("<II",data,offset)
        offset+=8
        end=offset+length
        if length==0 or end>len(data) or data[end-1]!=0:
            raise ValueError("Invalid plant path")
        path=data[offset:end-1].decode("ascii")
        if plant in ids or path!=f"sprite_sheet_anim/Plants/plant{plant+1}.xml":
            raise ValueError("Invalid plant record")
        ids.append(plant)
        offset=(end+3)&~3
    if offset!=len(data) or sorted(ids)!=list(range(12)):
        raise ValueError("Invalid original plant catalog")
    return ids

class OracleServer(ThreadingHTTPServer):
    def __init__(self, address, database, store_path=None, mobile_admin=False):
        self.database = database
        self.store_data = load_store(store_path)
        self.admin_token = secrets.token_urlsafe(32)
        self.mobile_admin_key = secrets.token_urlsafe(24) if mobile_admin else None
        self.mobile_admin_session = secrets.token_urlsafe(32) if mobile_admin else None
        with self.db() as db:
            db.executescript("""
                CREATE TABLE IF NOT EXISTS players(device TEXT PRIMARY KEY,name TEXT NOT NULL);
                CREATE TABLE IF NOT EXISTS predictions(device TEXT,qid INTEGER,survey INTEGER,answer INTEGER,
                    PRIMARY KEY(device,qid,survey));
                CREATE TABLE IF NOT EXISTS questions(id INTEGER PRIMARY KEY,text TEXT,category INTEGER,expires INTEGER,type INTEGER);
                CREATE TABLE IF NOT EXISTS options(qid INTEGER,id INTEGER,text TEXT,PRIMARY KEY(qid,id));
                CREATE TABLE IF NOT EXISTS answers(qid INTEGER PRIMARY KEY,answer INTEGER,activation INTEGER,source TEXT);
                CREATE TABLE IF NOT EXISTS submissions(id INTEGER PRIMARY KEY,question TEXT,a1 TEXT,a2 TEXT,a3 TEXT,a4 TEXT);
                CREATE TABLE IF NOT EXISTS settings(name TEXT PRIMARY KEY,value REAL NOT NULL);
                CREATE TABLE IF NOT EXISTS plantinfo(id INTEGER PRIMARY KEY,pop INTEGER NOT NULL,rr INTEGER NOT NULL,l REAL NOT NULL,d REAL NOT NULL,rt INTEGER NOT NULL);
                CREATE TABLE IF NOT EXISTS rewards(id INTEGER PRIMARY KEY,device TEXT NOT NULL,amount INTEGER NOT NULL,message TEXT NOT NULL,delivered INTEGER NOT NULL DEFAULT 0);
                CREATE TABLE IF NOT EXISTS masters(device TEXT PRIMARY KEY);
            
            """)
            # The IPA's plants.bin lists IDs 0..11 but not live tuning.
            # These neutral local defaults are editable from the admin panel.
            db.executemany("INSERT OR IGNORE INTO plantinfo VALUES(?,?,?,?,?,?)",
                           [(i,10*(i+1),1,1.0,0.0,3600) for i in load_plant_ids()])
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
        if self.server.mobile_admin_key:
            if path.rstrip("/") == "/mobile-admin":
                return admin.mobile_dispatch(self,form)
            return self.send_error(404)
        if path.rstrip("/") == "/mobile-admin":
            return self.send_error(403)
        if path.rstrip("/") == "/admin":
            return admin.dispatch(self,form)
        if endpoint == "store_def.bin":
            if self.command != "GET":
                return self.send_error(405)
            data = self.server.store_data
            if data is None:
                return self.send_error(404,"No original store definition")
            self.send_response(200)
            self.send_header("Content-Type","application/octet-stream")
            self.send_header("Content-Length",str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return
        get = lambda key: admin.field(form,key)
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
                    values=dict(admin.DEFAULT_SETTINGS)
                    values.update(dict(db.execute("SELECT name,value FROM settings")))
                    result=xml("s",[("d",{"d":k,"v":str(v)},None) for k,v in values.items()])
                elif endpoint == "plantinfo.php" and self.command == "GET":
                    result=ET.Element("ps")
                    for i,pop,rr,l,d,rt in db.execute("SELECT * FROM plantinfo ORDER BY id"):
                        ET.SubElement(result,"p",{"i":str(i),"pop":str(pop),"rr":str(rr),"l":str(l),"d":str(d),"rt":str(rt)})
                elif endpoint == "postpredictions.php" and self.command == "POST":
                    device = get("UDID")
                    qid, aid, survey = int(get("questionID")), int(get("answerID")), int(get("surveyResult"))
                    if survey not in (0,1) or not db.execute("SELECT 1 FROM players WHERE device=?",(device,)).fetchone():
                        raise ValueError()
                    if not db.execute("SELECT 1 FROM options JOIN questions ON questions.id=options.qid WHERE qid=? AND options.id=? AND expires>?",(qid,aid,now)).fetchone():
                        raise ValueError()
                    # Retries are idempotent; a conflicting second prediction cannot replace the first.
                    db.execute("INSERT OR IGNORE INTO predictions VALUES(?,?,?,?)",(device,qid,survey,aid))
                    if db.execute("SELECT answer FROM predictions WHERE device=? AND qid=? AND survey=?",(device,qid,survey)).fetchone()[0]!=aid:
                        return self.send_xml(ET.Element("error"),409)
                    result = ET.Element("ok")  # provisional acknowledgement, not recovered
                elif endpoint == "postuserquestions.php" and self.command == "POST":
                    values = [get("question")]+[get("answer"+str(i)) for i in range(1,5)]
                    values=[v.strip() for v in values]
                    if not values[0] or any(len(x)>255 for x in values) or len(set(v for v in values[1:] if v))<2:
                        raise ValueError()
                    db.execute("INSERT INTO submissions(question,a1,a2,a3,a4) VALUES(?,?,?,?,?)",values)
                    result = ET.Element("ok")  # provisional acknowledgement, not recovered
                elif endpoint == "surveyresults.php" and self.command == "POST":
                    qid=int(get("qid"))
                    result=ET.Element("survey")
                    for (aid,) in db.execute("SELECT answer FROM predictions WHERE qid=? AND survey=1",(qid,)):
                        ET.SubElement(result,"answer",{"answerID":str(aid)})
                elif endpoint in ("questionresults.php","questionmasters.php") and self.command == "POST":
                    qid=int(get("qid"))
                    result=ET.Element("lifeline")
                    sql="SELECT answer,COUNT(*) FROM predictions WHERE qid=? AND survey=0"
                    if endpoint=="questionmasters.php":
                        sql+=" AND device IN (SELECT device FROM masters)"
                    for aid,count in db.execute(sql+" GROUP BY answer",(qid,)):
                        ET.SubElement(result,"answer",{"answerID":str(aid),"count":str(count)})
                elif endpoint == "highscore.php" and self.command == "POST":
                    device=get("udid")
                    days=int(get("days"))
                    if days not in (7,30) or not db.execute("SELECT 1 FROM players WHERE device=?",(device,)).fetchone():
                        raise ValueError()
                    # Local ranking policy: number of correct resolved predictions in period.
                    scores=db.execute("""SELECT p.device,p.name,COUNT(k.qid) AS score
                        FROM players p LEFT JOIN predictions v ON p.device=v.device AND v.survey=0
                        LEFT JOIN answers k ON k.qid=v.qid AND k.answer=v.answer AND k.activation>=? AND k.activation<=?
                        GROUP BY p.device,p.name ORDER BY score DESC,p.device""",(now-days*86400,now)).fetchall()
                    result=ET.Element("highscores")
                    for _,name,count in scores[:10]:
                        ET.SubElement(result,"highscore",{"user":name,"count":str(count)})
                    # Original reads zero-based position and adds one for display.
                    position=next(i for i,row in enumerate(scores) if row[0]==device)
                    ET.SubElement(result,"user",{"position":str(position)})
                elif endpoint == "rewards.php" and self.command == "POST":
                    device=get("udid")
                    if not db.execute("SELECT 1 FROM players WHERE device=?",(device,)).fetchone():
                        raise ValueError()
                    # No reward ID or acknowledgement exists in the recovered client.
                    # Serialize retrieval so concurrent polls cannot grant twice.
                    db.execute("BEGIN IMMEDIATE")
                    result=ET.Element("rewards")
                    for rid,amount,message in db.execute("SELECT id,amount,message FROM rewards WHERE device=? AND delivered=0 ORDER BY id",(device,)).fetchall():
                        ET.SubElement(result,"reward",{"amount":str(amount),"message":message})
                        db.execute("UPDATE rewards SET delivered=? WHERE id=?",(now,rid))
                else:
                    return self.send_error(404)
            self.send_xml(result)
        except (KeyError, ValueError, OverflowError, sqlite3.IntegrityError):
            self.send_error(400)

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--host",default="0.0.0.0")
    p.add_argument("--port",type=int,default=9060)
    p.add_argument("--db",type=Path,default=SERVER_DIR/"ioracle-server.db")
    p.add_argument("--demo",action="store_true",help="Seed one synthetic test question")
    p.add_argument("--store",type=Path,help="Override store_def.bin with a locally supplied file")
    p.add_argument("--mobile-admin",action="store_true",help="Enable authenticated admin access over ADB localhost forwarding")
    a=p.parse_args()
    with OracleServer((a.host,a.port),a.db,a.store) as server:
        if a.demo: server.seed_demo()
        print(f"I, Oracle development server listening on {a.host}:{a.port}",flush=True)
        print(f"Admin panel: http://127.0.0.1:{server.server_port}/admin",flush=True)
        if a.mobile_admin:
            # Forward only this dedicated listener, never the desktop admin.
            with OracleServer(("127.0.0.1",9061),a.db,a.store,mobile_admin=True) as mobile:
                thread=threading.Thread(target=mobile.serve_forever,daemon=True)
                thread.start()
                print("Mobile admin key (keep private): "+mobile.mobile_admin_key,flush=True)
                try:
                    server.serve_forever()
                finally:
                    mobile.shutdown()
                    thread.join()
        else:
            server.serve_forever()

if __name__=="__main__":
    main()
