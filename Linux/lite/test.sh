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
rules[0]["trigger"]["url-filter"]=pattern.split(")?")[0]+")?localhost[:/].*ad-probe"
with gzip.open(os.path.join(os.environ["FIXTURE"],"probe.gz"),"wb") as f:
    f.write(json.dumps(rules).encode())
PY
python3 - <<'PY'
import gzip,json,os
rules=json.loads(gzip.open("uassets.json.gz").read())
rules[0]["trigger"]["url-filter"]=rules[0]["trigger"]["url-filter"].split(")?")[0]+")?localhost[:/].*uassets-probe"
hide=next(rule for rule in rules if rule["action"]["type"]=="css-display-none")
hide["trigger"]["if-domain"]=["127.0.0.1"]
hide["action"]["selector"]=".uassets-test"
with gzip.open(os.path.join(os.environ["FIXTURE"],"uassets.gz"),"wb") as f:
    f.write(json.dumps(rules).encode())
PY
KAZE_TEST_UASSETS="$tmp/uassets.gz" KAZE_TEST_RULES="$tmp/probe.gz" sh bindings.sh > "$tmp/symbols.inc"
cc -I"$tmp" -Wall -Wextra -Wno-unused-parameter -c test_ui.c $(pkg-config --cflags webkit2gtk-4.1 json-glib-1.0) -o "$tmp/test.o"
sed '1d' browser.rt > "$tmp/browser.rs"
rustc --edition=2024 "$tmp/browser.rs" -C link-arg="$tmp/test.o" -C link-args="$(pkg-config --libs-only-l gtk+-3.0 json-glib-1.0) -ldl" -o "$tmp/driver"
cat > "$tmp/manifest.json" <<'JSON'
{"manifest_version":3,"name":"__MSG_title__","default_locale":"en","version":"1","content_scripts":[{"matches":["http://127.0.0.1/*"],"js":["script.js"]}]}
JSON
mkdir -p "$tmp/_locales/en"
echo '{"title":{"message":"Fixture"},"test":{"message":"$word$","placeholders":{"word":{"content":"$1"}}}}' > "$tmp/_locales/en/messages.json"
echo 'if(browser.runtime.getManifest().version==="1" && chrome.runtime.id==="fixture") document.documentElement.dataset.extension=chrome.i18n.getMessage("test",["injected"])' > "$tmp/script.js"
python3 - <<'PY'
import http.server,threading,os,subprocess,pathlib,base64
class H(http.server.BaseHTTPRequestHandler):
    leaked=False
    def do_GET(self):
        if self.path in ("/ad-probe","/uassets-probe"):
            H.leaked=True
        self.send_response(200)
        if self.path=="/favicon.ico":
            self.send_header("Content-Type","image/png")
            self.end_headers()
            self.wfile.write(base64.b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII="))
            return
        if self.path=="/download":
            self.send_header("Content-Type","application/octet-stream")
            self.send_header("Content-Disposition","attachment; filename=check.txt")
            self.send_header("Content-Length","5")
            self.end_headers()
            self.wfile.write(b"saved")
            return
        self.send_header("Content-Type","text/html")
        self.end_headers()
        if self.path=="/isolate":
            self.wfile.write(b"""<body><script>
            var ytInitialData={contents:{richGridRenderer:{contents:[
              {richItemRenderer:{content:{adSlotRenderer:{}}}},
              {richItemRenderer:{content:{videoRenderer:{}}}},{continuationItemRenderer:{}}]}}};
            const cookie=document.cookie.includes('isolate=1'),stored=localStorage.getItem('isolate')==='1';
            var ytInitialPlayerResponse={adPlacements:[1],playerAds:[2],adSlots:[3],streamingData:{url:'ok'}};
            const next=JSON.parse('[{"playerResponse":{"adSlots":[4],"videoDetails":{"title":"ok"}}}]')[0].playerResponse;
            const p=ytInitialPlayerResponse;
            document.body.insertAdjacentHTML('beforeend',
              '<ytd-rich-item-renderer id="promo"><yt-lockup-view-model>Twin-screw Extruder for Puff Snacks<span class="yt-content-metadata-view-model__metadata-text">Sponsored</span> Saixin Machinery<button>Watch</button><button>Get quote</button></yt-lockup-view-model></ytd-rich-item-renderer>'+
              '<ytd-rich-item-renderer id="normal">Sponsored<span class="yt-content-metadata-view-model__metadata-text">Regular channel</span></ytd-rich-item-renderer>');
            setTimeout(()=>{document.title=ytInitialData.contents.richGridRenderer.contents.length===2 &&
              getComputedStyle(document.getElementById('promo')).display==='none' &&
              getComputedStyle(document.getElementById('normal')).display!=='none' && cookie===stored && !p.adPlacements && !p.playerAds && !p.adSlots &&
              p.streamingData.url==='ok' && !next.adSlots && next.videoDetails.title==='ok'
              ?(cookie?'same':'clean'):'leak';},100);
            document.cookie='isolate=1';localStorage.setItem('isolate','1');
            </script>""")
            return
        if self.path=="/privacy?keep=a%2Fb":
            self.wfile.write(b"""<div id="onetrust-banner-sdk">
              <button type="button" id="onetrust-reject-all-handler" onclick="document.title='declined'">Reject all</button>
              </div><script>document.cookie="probe=1"</script>""")
            return
        if not getattr(H,"probed",False):
            H.probed=True
            self.wfile.write(f'<img src="http://localhost:{self.server.server_port}/ad-probe">'.encode())
            self.wfile.write(f'<img src="http://localhost:{self.server.server_port}/uassets-probe">'.encode())
        self.wfile.write(b"""<link rel="icon" href="/favicon.ico"><title>waiting</title><div class="ad-slot">test</div><div class="uassets-test">test</div>
        <script>setTimeout(()=>{document.title=document.documentElement.dataset.extension+":"+
          (getComputedStyle(document.querySelector('.ad-slot')).display!==getComputedStyle(document.querySelector('.uassets-test')).display?'mismatch':
          getComputedStyle(document.querySelector('.ad-slot')).display==='none'?'blocked':'visible')},100)</script>""")
server=http.server.ThreadingHTTPServer(("127.0.0.1",0),H)
threading.Thread(target=server.serve_forever,daemon=True).start()
driver=pathlib.Path(os.environ["FIXTURE"])/"driver"
for flags,env in [([],{}),(["--ghost"],{"EXPECT_GHOST":"1"})]:
    subprocess.run([driver,*flags,f"http://127.0.0.1:{server.server_port}/privacy?utm_source=test&keep=a%2Fb&fbclid=123#anchor"],
                   env=dict(os.environ,CHECK_PRIVACY="1",**env),check=True,timeout=25)
    assert not (pathlib.Path(os.environ["XDG_DATA_HOME"])/"SearchLite").exists()
isolate=f"http://127.0.0.1:{server.server_port}/isolate"
subprocess.run([driver,"--guest",isolate],env=dict(os.environ,CHECK_SPACES=isolate),check=True,timeout=55)
subprocess.run([driver,"--standard",f"http://127.0.0.1:{server.server_port}/"],check=True,timeout=75)
assert not H.leaked
subprocess.run([driver],env=dict(os.environ,CHECK_RESTORE="1"),check=True,timeout=25)
subprocess.run([driver,"--private"],check=True,timeout=25)
PY
