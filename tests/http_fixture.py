"""Synthetic protocol fixture; not the original server or production backend."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import subprocess
import sys
import threading

class Handler(BaseHTTPRequestHandler):
    def reply(self, xml):
        data = xml.encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/xml")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        if self.path != "/login.php" or body != b"name=Oracle&udid=local-test":
            return self.send_error(400)
        self.reply("<login><time>1700000000</time><version>1.0</version></login>")

    def do_GET(self):
        if self.path != "/activequestions.php":
            return self.send_error(404)
        self.reply('<qs><q i="10" q="Example?" c="1" e="1700000600" t="0"><a i="1" a="Yes"/></q></qs>')

if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            subprocess.run([sys.argv[1], f"http://127.0.0.1:{server.server_port}/"], check=True, timeout=30)
        finally:
            server.shutdown()
            thread.join()
