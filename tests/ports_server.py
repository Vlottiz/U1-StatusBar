"""Pretend printers for ports_test.cpp: one address each. Port 80 needs root."""
import http.server, json, threading
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        kind = self.server.kind; code = 200; b = b"<!DOCTYPE html><title>fluidd</title>"
        if kind != "page":
            b = {"/server/info": {"klippy_state": "ready"}, "/printer/info": {"hostname": "U1", "state": "ready"}}.get(self.path, {})
            if kind == "starting":
                if self.path == "/server/info": b = {"klippy_state": "disconnected"}
                else: code = 503
            b = json.dumps({"result": b} if code == 200 else {"error": {"code": 503}}).encode()
        self.send_response(code); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
for ip, port, kind in [("127.0.0.2", 7125, "mk"), ("127.0.0.2", 80, "page"), ("127.0.0.3", 80, "mk"), ("127.0.0.4", 7130, "mk"), ("127.0.0.5", 80, "page"), ("127.0.0.6", 7125, "starting")]:
    s = http.server.ThreadingHTTPServer((ip, port), H); s.kind = kind; threading.Thread(target=s.serve_forever).start()
print("ready", flush=True)
