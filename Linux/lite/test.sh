#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d "$PWD/.suite.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
export GST_PLUGIN_SYSTEM_PATH_1_0="" GST_PLUGIN_PATH_1_0="" NO_AT_BRIDGE=1 TMPDIR="$tmp" GSETTINGS_BACKEND=memory XDG_CONFIG_HOME="$tmp/config" XDG_DATA_HOME="$tmp/data" XDG_CACHE_HOME="$tmp/cache" FIXTURE="$tmp"
python3 - <<'PY'
import gzip,json,os
rules=json.loads(gzip.open("domains.json.gz").read())
pattern=rules[0]["trigger"]["url-filter"]
assert "third-party" in rules[0]["trigger"]["load-type"]
rules[0]["trigger"]["url-filter"]=pattern.split(")?")[0]+")?localhost[:/]"
with gzip.open(os.path.join(os.environ["FIXTURE"],"probe.gz"),"wb") as f:
    f.write(json.dumps(rules).encode())
PY
KAZE_TEST_RULES="$tmp/probe.gz" sh bindings.sh > "$tmp/symbols.inc"
cc -I"$tmp" -Wall -Wextra -Wno-unused-parameter -c test_ui.c $(pkg-config --cflags webkit2gtk-4.1 json-glib-1.0) -o "$tmp/test.o"
sed '1d' browser.rt > "$tmp/browser.rs"
rustc --edition=2024 "$tmp/browser.rs" -C link-arg="$tmp/test.o" -C link-args="$(pkg-config --libs-only-l gtk+-3.0 json-glib-1.0) -ldl" -o "$tmp/driver"
cat > "$tmp/manifest.json" <<'JSON'
{"manifest_version":3,"name":"Fixture","version":"1","content_scripts":[{"matches":["http://127.0.0.1/*"],"js":["script.js"]}]}
JSON
echo 'document.documentElement.setAttribute("data-extension","injected")' > "$tmp/script.js"
python3 - <<'PY'
import http.server,threading,os,subprocess,pathlib
class H(http.server.BaseHTTPRequestHandler):
    leaked=False
    def do_GET(self):
        if self.path=="/ad-probe":
            H.leaked=True
        self.send_response(200)
        if self.path=="/download":
            self.send_header("Content-Type","application/octet-stream")
            self.send_header("Content-Disposition","attachment; filename=check.txt")
            self.send_header("Content-Length","5")
            self.end_headers()
            self.wfile.write(b"saved")
            return
        self.send_header("Content-Type","text/html")
        self.end_headers()
        self.wfile.write(f'<img src="http://localhost:{self.server.server_port}/ad-probe">'.encode())
        self.wfile.write(b"""<title>waiting</title><div class="ad-slot">test</div>
        <script>setTimeout(()=>{document.title=document.documentElement.dataset.extension+":"+
          (getComputedStyle(document.querySelector('.ad-slot')).display==='none'?'blocked':'visible')},100)</script>""")
server=http.server.ThreadingHTTPServer(("127.0.0.1",0),H)
threading.Thread(target=server.serve_forever,daemon=True).start()
driver=pathlib.Path(os.environ["FIXTURE"])/"driver"
subprocess.run([driver,f"http://127.0.0.1:{server.server_port}/"],check=True,timeout=75)
assert not H.leaked
subprocess.run([driver],env=dict(os.environ,CHECK_RESTORE="1"),check=True,timeout=25)
subprocess.run([driver,"--private"],check=True,timeout=25)
PY
