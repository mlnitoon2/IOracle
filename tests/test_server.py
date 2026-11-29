import pathlib
import hashlib
import tempfile
import threading
import unittest
from urllib.request import urlopen, Request
from urllib.error import HTTPError
import xml.etree.ElementTree as ET
import sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"server"))
from server import OracleServer

class ServerTest(unittest.TestCase):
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
                    with self.assertRaises(HTTPError) as failure:
                        fetch("rewards.php","udid=test")
                    self.assertEqual(failure.exception.code,501)
                finally:
                    server.shutdown()
                    thread.join()

if __name__=="__main__":
    unittest.main()
