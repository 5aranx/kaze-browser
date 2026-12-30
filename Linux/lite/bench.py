"""Measure Linux process-tree PSS using fresh profiles on a graphical display."""
import argparse
import http.server
import os
from pathlib import Path
import subprocess
import threading
import tempfile
import time

class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if args.live and self.path in {f"/ready{i}" for i in range(5)}:
            (profile / self.path[1:]).touch()
            self.send_response(204)
            self.end_headers()
            return
        if self.path.startswith("/page"):
            hits.add(self.path)
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.end_headers()
        self.wfile.write(b"<title>Search benchmark</title><h1>Local page</h1>")
        if args.live and self.path.startswith("/page"):
            self.wfile.write(b"""<script>
            window.onload=()=>fetch(location.pathname.replace('page','ready'))
            </script>""")

def process_tree(pid):
    pending = {str(pid)}
    seen = set()
    while pending:
        current = pending.pop()
        seen.add(current)
        for task in (Path("/proc") / current / "task").iterdir():
            pending.update(set((task / "children").read_text().split()) - seen)
    return seen

def process_pss(pid):
    rollup = (Path("/proc") / pid / "smaps_rollup").read_text()
    for line in rollup.splitlines():
        if line.startswith("Pss:"):
            return int(line.split()[1])
    raise OSError(f"Missing PSS for PID {pid}")

def memory(pid):
    # Threads and renderer processes can exit mid-read. Never count an unreadable
    # branch as zero or mix two different trees in the reported measurement.
    for attempt in range(8):
        try:
            before = process_tree(pid)
            total = sum(process_pss(child) for child in before)
            if before != process_tree(pid):
                raise OSError("Process tree changed during sampling")
            return total
        except OSError as error:
            if attempt == 7:
                raise RuntimeError(f"Cannot measure complete process tree for {pid}") from error
            time.sleep(.05)

def trials(scenarios):
    for run in range(args.runs):
        for scenario in scenarios:
            for exe in (binaries if run % 2 == 0 else binaries[::-1]):
                yield scenario, exe

parser=argparse.ArgumentParser()
mode=parser.add_mutually_exclusive_group()
mode.add_argument("--baseline",type=Path,help="Compare an earlier Kaze executable in alternating order")
mode.add_argument("--compare",action="store_true",help="Include the earlier Python port")
parser.add_argument("--live",action="store_true",help="Visit five tabs with and without live limits")
parser.add_argument("--defaults-only",action="store_true",help="Only run the fresh-profile scenario with --live")
parser.add_argument("--runs",type=int,default=1,choices=range(1,11))
args=parser.parse_args()
if args.defaults_only and not args.live:
    parser.error("--defaults-only requires --live")
if args.live and args.compare:
    parser.error("--live requires a Kaze executable, use --baseline instead of --compare")
binaries=["./kaze"]
if args.baseline:
    binaries.append(str(args.baseline.resolve(strict=True)))
elif args.compare:
    binaries.append("../search-browser")
os.chdir(Path(__file__).resolve().parent)
server = http.server.HTTPServer(("127.0.0.1", 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
if args.live:
    urls=[f"http://127.0.0.1:{server.server_port}/page{i}" for i in range(5)]
    with tempfile.TemporaryDirectory() as temp:
        module=Path(temp)/"advance.so"
        flags=subprocess.check_output(["pkg-config","--cflags","--libs","gtk+-3.0"],text=True)
        subprocess.run(["cc","-shared","-fPIC","bench-tabs.c","-o",module,*flags.split()],check=True)
        limits = ("default",) if args.defaults_only else ("default",0,2,1)
        for limit,exe in trials(limits):
            hits=set()
            profile=Path(tempfile.mkdtemp(dir=temp))
            data=profile/"data"/"SearchLite"
            data.mkdir(parents=True)
            if limit != "default":
                (data/"session.ini").write_text(f"[window]\nadaptive=false\nliveLimit={limit}\n")
            env=dict(os.environ,GTK_MODULES=str(module),KAZE_BENCH_DIR=str(profile),
                     XDG_DATA_HOME=str(data.parent),XDG_CACHE_HOME=str(profile/"cache"),
                     XDG_CONFIG_HOME=str(profile/"config"),GSETTINGS_BACKEND="memory")
            p=subprocess.Popen([exe,*urls],env=env)
            try:
                deadline=time.monotonic()+45
                while not (profile/"ready4").exists():
                    if p.poll() is not None or time.monotonic()>deadline:
                        raise RuntimeError(f"Only visited {hits}")
                    time.sleep(.1)
                time.sleep(5)
                assert len(hits)==5 and p.poll() is None
                print(exe,"visited",len(hits),"limit",limit or "off",round(memory(p.pid)/1024,1),"MiB PSS",flush=True)
            finally:
                p.terminate()
                p.wait()
    raise SystemExit
for count,exe in trials((0,5)):
    hits = set()
    urls = [f"http://127.0.0.1:{server.server_port}/page{i}" for i in range(count)]
    with tempfile.TemporaryDirectory() as tmp:
        env=dict(os.environ, XDG_CACHE_HOME=tmp+"/cache", XDG_DATA_HOME=tmp+"/data",
                 XDG_CONFIG_HOME=tmp+"/config", GSETTINGS_BACKEND="memory")
        p = subprocess.Popen([exe, "--private", *urls],env=env)
        try:
            deadline = time.monotonic() + 35
            while len(hits) < (count if exe=="../search-browser" else min(count,1)):
                assert p.poll() is None and time.monotonic() < deadline, (exe, hits)
                time.sleep(.1)
            time.sleep(8 if count == 0 else 4)
            assert p.poll() is None
            print(exe, count, len(hits), round(memory(p.pid)/1024, 1), "MiB PSS", flush=True)
        finally:
            p.terminate()
            p.wait()
            time.sleep(1)
