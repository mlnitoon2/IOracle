import pathlib
import hashlib
from urllib.parse import urlencode
import re
import tempfile
import threading
import unittest
from urllib.request import urlopen, Request, build_opener, HTTPCookieProcessor
from http.cookiejar import CookieJar
from urllib.error import HTTPError
import xml.etree.ElementTree as ET
import sys
import shutil
import subprocess
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"server"))
from server import OracleServer

class ServerTest(unittest.TestCase):
    def test_standalone(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=pathlib.Path(tmp)
            folder=root/"isolated"
            shutil.copytree(pathlib.Path(__file__).resolve().parents[1]/"server",folder,
                            ignore=shutil.ignore_patterns("*.db","*.db-*","__pycache__"))
            result=subprocess.run([sys.executable,"-c",
                "import sys;sys.path.insert(0,sys.argv[1]);from server import OracleServer,SERVER_DIR; "
                "import hashlib; "
                "s=OracleServer(('127.0.0.1',0),SERVER_DIR/'test.db'); "
                "assert hashlib.sha256(s.store_data).hexdigest()=='34583ad3e0b6103fd7b718ce0475ebc5eb0985afa27b73a1c594fbdf343b3ef2'; "
                "s.server_close()",
                str(folder)],cwd=root,capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertTrue((folder/"test.db").is_file())
            self.assertFalse((root/"test.db").exists())

    def test_mobile_admin(self):
        with tempfile.TemporaryDirectory() as tmp:
            for enabled in (False,True):
                with OracleServer(("127.0.0.1",0),str(pathlib.Path(tmp)/"test.db"),mobile_admin=enabled) as server:
                    thread=threading.Thread(target=server.serve_forever,daemon=True)
                    thread.start()
                    url=f"http://127.0.0.1:{server.server_port}/mobile-admin"
                    opener=build_opener(HTTPCookieProcessor(CookieJar()))
                    def post(**form):
                        return opener.open(Request(url,data=urlencode(form).encode()),timeout=5)
                    try:
                        with self.assertRaises(HTTPError) as bad:
                            opener.open(url,timeout=5)
                        self.assertEqual(bad.exception.code,403)
                        with self.assertRaises(HTTPError) as bad:
                            post(action="login",key="wrong")
                        self.assertEqual(bad.exception.code,403)
                        if not enabled:
                            continue
                        with self.assertRaises(HTTPError) as desktop:
                            opener.open(url.replace("/mobile-admin","/admin"),timeout=5)
                        self.assertEqual(desktop.exception.code,404)
                        with self.assertRaises(HTTPError) as game:
                            opener.open(url.replace("/mobile-admin","/activequestions.php"),timeout=5)
                        self.assertEqual(game.exception.code,404)
                        with post(action="login",key=server.mobile_admin_key) as reply:
                            page=reply.read().decode()
                        self.assertIn('action="/mobile-admin"',page)
                        token=re.search(r'name="csrf" value="([^"]+)"',page).group(1)
                        with self.assertRaises(HTTPError) as bad:
                            post(action="create",csrf="wrong")
                        self.assertEqual(bad.exception.code,403)
                        with post(action="create",csrf=token,question="Mobile question?",a1="Yes",a2="No",category=5,type=0,hours=1) as reply:
                            self.assertIn("Mobile question?",reply.read().decode())
                        with self.assertRaises(HTTPError) as bad:
                            opener.open(Request(url,headers={"Host":"example.invalid"}),timeout=5)
                        self.assertEqual(bad.exception.code,403)
                        with self.assertRaises(HTTPError) as bad:
                            urlopen(Request(url,data=urlencode(dict(action="close",qid=1,csrf=token)).encode()),timeout=5)
                        self.assertEqual(bad.exception.code,403)
                    finally:
                        server.shutdown()
                        thread.join()

    def test_protocol(self):
        with tempfile.TemporaryDirectory() as tmp:
            with OracleServer(("127.0.0.1",0),str(pathlib.Path(tmp)/"test.db")) as server:
                server.seed_demo()
                thread=threading.Thread(target=server.serve_forever,daemon=True)
                thread.start()
                base=f"http://127.0.0.1:{server.server_port}/"
                def fetch(path,body=None):
                    data=None if body is None else body.encode()
                    with urlopen(Request(base+path,data=data),timeout=5) as reply:
                        return ET.fromstring(reply.read())
                try:
                    with urlopen(base+"store_def.bin",timeout=5) as reply:
                        self.assertEqual(reply.headers.get_content_type(),"application/octet-stream")
                        catalog=reply.read()
                        self.assertEqual(len(catalog),3244)
                        self.assertEqual(hashlib.sha256(catalog).hexdigest(),"34583ad3e0b6103fd7b718ce0475ebc5eb0985afa27b73a1c594fbdf343b3ef2")
                    self.assertEqual(fetch("login.php","name=Oracle&udid=test").findtext("version"),"1.0")
                    self.assertEqual(fetch("activequestions.php").find("q").get("i"),"1")
                    self.assertEqual(fetch("postpredictions.php","answerID=1&questionID=1&UDID=test&surveyResult=0").tag,"ok")
                    self.assertEqual(fetch("questionresults.php","qid=1").find("answer").get("count"),"1")
                    fetch("postpredictions.php","answerID=2&questionID=1&UDID=test&surveyResult=1")
                    self.assertEqual(fetch("surveyresults.php","qid=1").find("answer").get("answerID"),"2")
                    self.assertEqual(fetch("postuserquestions.php","question=Q&answer1=A&answer2=B&answer3=C&answer4=D").tag,"ok")
                    self.assertEqual(fetch("settings.php").tag,"s")
                    self.assertEqual(fetch("plantinfo.php").tag,"ps")
                    self.assertEqual(fetch("answers.php","1=answer").tag,"answers")
                    with server.db() as db:
                        db.execute("INSERT INTO answers VALUES(1,1,0,'demo')")
                    self.assertEqual(fetch("answers.php","1=answer").find("answer").get("answerID"),"1")
                    self.assertEqual(fetch("rewards.php","udid=test").tag,"rewards")
                    scores=fetch("highscore.php","udid=test&days=7")
                    self.assertEqual(scores.find("highscore").get("count"),"0") # fixture activation=0
                    self.assertEqual(scores.find("user").get("position"),"0")
                    self.assertEqual(fetch("highscore.php","udid=test&days=30").tag,"highscores")
                    self.assertIsNone(fetch("questionmasters.php","qid=1").find("answer"))
                    self.assertEqual(len(fetch("plantinfo.php")),12)
                    with self.assertRaises(HTTPError) as conflict:
                        fetch("postpredictions.php","answerID=2&questionID=1&UDID=test&surveyResult=0")
                    self.assertEqual(conflict.exception.code,409)
                    with urlopen(base+"admin",timeout=5) as reply:
                        page=reply.read().decode()
                    token=re.search(r'name="csrf" value="([^"]+)"',page).group(1)
                    def admin(**values):
                        data=urlencode(dict(csrf=token,**values)).encode()
                        with urlopen(Request(base+"admin",data=data),timeout=5) as reply:
                            return reply.read().decode()
                    self.assertIn("Admin",admin(action="create",question="<Test & question>",a1="A",a2="B",hours=1))
                    question=fetch("activequestions.php").findall("q")[-1]
                    self.assertEqual(question.get("q"),"<Test & question>")
                    qid=question.get("i")
                    self.assertIn("&lt;Test &amp; question&gt;",admin(action="resolve",qid=qid,answer=2,source="Local"))
                    self.assertEqual(fetch("answers.php",qid+"=answer").find("answer").get("answerID"),"2")
                    self.assertNotIn(qid,[q.get("i") for q in fetch("activequestions.php").findall("q")])
                    admin(action="approve",submission=1)
                    self.assertTrue(any(q.get("q")=="Q" for q in fetch("activequestions.php").findall("q")))
                    admin(action="master",device="test",enabled=1)
                    self.assertEqual(fetch("questionmasters.php","qid=1").find("answer").get("count"),"1")
                    admin(action="reward",device="test",amount=40,message="Local reward")
                    reward=fetch("rewards.php","udid=test").find("reward")
                    self.assertEqual(reward.get("amount"),"40")
                    self.assertEqual(reward.get("message"),"Local reward")
                    self.assertIsNone(fetch("rewards.php","udid=test").find("reward"))
                    admin(action="plant",plant=0,pop=30,rr=2,l=1.5,d=0.2,rt=60)
                    self.assertEqual(fetch("plantinfo.php").find("p").get("pop"),"30")
                    admin(action="settings",ShowAds=0,QuestionCost=20,PercentSpawnCap=100,LoveFactorDenom=1)
                    self.assertEqual(float(next(x.get("v") for x in fetch("settings.php") if x.get("d")=="QuestionCost")),20)
                    with self.assertRaises(HTTPError) as bad:
                        urlopen(Request(base+"admin",data=b"csrf=bad&action=create"),timeout=5)
                    self.assertEqual(bad.exception.code,403)
                    with self.assertRaises(HTTPError) as remote:
                        urlopen(Request(base+"admin",headers={"Host":"example.invalid"}),timeout=5)
                    self.assertEqual(remote.exception.code,403)
                finally:
                    server.shutdown()
                    thread.join()

if __name__=="__main__":
    unittest.main()
