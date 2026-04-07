"""LightSword dev server — serves payloads, proxies JIT bridge via SSH."""
import http.server
import json
import os
import subprocess
import time
from datetime import datetime

PORT = 8080
SERVE_DIR = os.path.join(os.path.dirname(__file__), "www")
IPAD_HOST = "root@<IPAD_IP>"
SSH_OPTS = ["-o", "StrictHostKeyChecking=no", "-o", "ConnectTimeout=3"]

def ssh_cmd(cmd):
    """Run a command on the iPad via SSH."""
    r = subprocess.run(["ssh"] + SSH_OPTS + [IPAD_HOST, cmd],
                       capture_output=True, text=True, timeout=10)
    return r.stdout.strip()

class LightSwordHandler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=SERVE_DIR, **kwargs)

    def _cors_headers(self):
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "POST, GET, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")

    def _json_response(self, code, data):
        body = json.dumps(data).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self._cors_headers()
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/jit/status":
            try:
                ready = ssh_cmd("cat /tmp/ls-ready.txt 2>/dev/null").strip()
                self._json_response(200, {"ready": ready == "1"})
            except Exception as e:
                self._json_response(500, {"ready": False, "error": str(e)})
            return
        super().do_GET()

    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(length).decode("utf-8", errors="replace")
        ts = datetime.now().strftime("%H:%M:%S")

        # Trigger JSC injection
        if self.path == "/jit/trigger-inject":
            try:
                ssh_cmd("echo 1 > /tmp/ls-inject-trigger")
                time.sleep(0.5)
                done = ssh_cmd("cat /tmp/ls-inject-done 2>/dev/null").strip()
                self._json_response(200, {"ok": done == "1"})
            except Exception as e:
                self._json_response(500, {"ok": False, "error": str(e)})
            return

        # JIT execution proxy
        if self.path == "/jit/exec":
            try:
                data = json.loads(body)
                hex_code = data.get("hex", "")
                # Write hex to iPad, wait for result
                ssh_cmd(f"echo '{hex_code}' > /tmp/ls-request.txt")
                # Poll for result (up to 3s)
                # Clear old result first
                ssh_cmd("rm -f /tmp/ls-result.txt")
                time.sleep(0.05)
                ssh_cmd(f"echo '{hex_code}' > /tmp/ls-request.txt")
                for _ in range(30):
                    time.sleep(0.1)
                    result = ssh_cmd("cat /tmp/ls-result.txt 2>/dev/null")
                    if result:
                        try:
                            rdata = json.loads(result)
                            self._json_response(200, rdata)
                            print(f"[{ts}] JIT exec: {hex_code[:24]}... → {rdata}")
                            return
                        except json.JSONDecodeError:
                            pass
                self._json_response(504, {"ok": False, "error": "timeout"})
            except Exception as e:
                self._json_response(500, {"ok": False, "error": str(e)})
            return

        # Regular phone-home
        print(f"\n[{ts}] PHONE HOME from {self.client_address[0]}{self.path}")
        try:
            data = json.loads(body)
            print(json.dumps(data, indent=2))
        except json.JSONDecodeError:
            print(body[:500])
        log_path = os.path.join(os.path.dirname(__file__), "phonehome.log")
        with open(log_path, "a") as f:
            f.write(f"[{ts}] {self.path} | {body[:1000]}\n")
        self._json_response(200, {"ok": True})

    def do_OPTIONS(self):
        self.send_response(200)
        self._cors_headers()
        self.end_headers()

if __name__ == "__main__":
    os.makedirs(SERVE_DIR, exist_ok=True)
    server = http.server.HTTPServer(("0.0.0.0", PORT), LightSwordHandler)
    print(f"LightSword dev server on :{PORT} — serving {SERVE_DIR}")
    print(f"JIT bridge proxy → {IPAD_HOST}")
    server.serve_forever()
