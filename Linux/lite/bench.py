"""Run with a Linux display, an isolated profile and the original port beside lite/."""
import http.server
import os
from pathlib import Path
import subprocess
import threading
import time

class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.startswith("/page"):
            hits.add(self.path)
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.end_headers()
        self.wfile.write(b"<title>Search benchmark</title><h1>Local page</h1>")

def memory(pid):
    root = Path("/proc") / str(pid)
    try:
        value = int(next(line for line in (root / "smaps_rollup").read_text().splitlines()
                         if line.startswith("Pss:")).split()[1])
        children = set()
        for task in (root / "task").iterdir():
            children.update((task / "children").read_text().split())
        return value + sum(memory(child) for child in children)
    except (OSError, StopIteration):
        return 0

os.chdir(Path(__file__).resolve().parent)
server = http.server.HTTPServer(("127.0.0.1", 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
for count in (0, 5):
    for exe in ("./kaze", "../search-browser"):
        hits = set()
        urls = [f"http://127.0.0.1:{server.server_port}/page{i}" for i in range(count)]
        p = subprocess.Popen([exe, "--private", *urls])
        try:
            deadline = time.monotonic() + 35
            while len(hits) < (min(count, 1) if exe.startswith("./") else count):
                assert p.poll() is None and time.monotonic() < deadline, (exe, hits)
                time.sleep(.1)
            time.sleep(8 if count == 0 else 4)
            assert p.poll() is None
            print(exe, count, len(hits), round(memory(p.pid)/1024, 1), "MiB PSS", flush=True)
        finally:
            p.terminate()
            p.wait()
            time.sleep(1)
