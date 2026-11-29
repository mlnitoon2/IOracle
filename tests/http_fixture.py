"""Run native client HTTP integration against the actual replacement server."""
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"server"))
from server import OracleServer

if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        with OracleServer(("127.0.0.1",0),Path(folder)/"test.db") as server:
            server.seed_demo()
            with server.db() as db:
                db.execute("INSERT INTO questions VALUES(2,'Resolved?',1,0,0)")
                db.execute("INSERT INTO options VALUES(2,1,'Yes')")
                db.execute("INSERT INTO answers VALUES(2,1,?,'fixture')",(int(time.time()),))
                db.execute("INSERT INTO masters VALUES('local-test')")
                db.execute("INSERT INTO rewards(device,amount,message) VALUES('local-test',17,'fixture')")
            thread=threading.Thread(target=server.serve_forever,daemon=True)
            thread.start()
            try:
                subprocess.run([sys.argv[1],f"http://127.0.0.1:{server.server_port}/"],check=True,timeout=30)
                with server.db() as db:
                    assert db.execute("SELECT question,a1 FROM submissions").fetchone()==("Example?","A&B")
                    assert db.execute("SELECT COUNT(*) FROM predictions").fetchone()[0]==2
            finally:
                server.shutdown()
                thread.join()
