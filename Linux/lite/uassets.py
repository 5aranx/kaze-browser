"""Refresh the compatible data subset from a pinned uAssets checkout."""
from collections import defaultdict
from pathlib import Path
import gzip
import json
import re
import sys

REVISION = "7d83b49fb0ffd6c6524a18a162c4b7b7318fc935"
FILES = ["filters", "filters-general", "privacy", "resource-abuse", "unbreak"]
FILES += [f"filters-{year}" for year in range(2020, 2027)]
HOST = r"[a-z0-9][a-z0-9.-]*\.[a-z]{2,63}"
BLOCK = re.compile(rf"\|\|({HOST})\^(?:\$(?:3p|third-party))?")
HIDE = re.compile(rf"({HOST})##([.#][A-Za-z_][A-Za-z0-9_-]{{1,100}})")

def extract(folder):
    hosts, excluded, exceptions, hide = set(), set(), set(), set()
    for name in FILES:
        depth = 0
        for line in (folder / (name + ".txt")).read_text(encoding="utf8").splitlines():
            if line.startswith("!#if "):
                depth += 1
            if line.startswith("!#endif"):
                depth -= 1
            if line.startswith("@@") or "badfilter" in line:
                excluded.update(re.findall(HOST, line.lower()))
            if "#@#" in line:
                exceptions.add(line.split("#@#", 1)[1])
            if depth or name == "unbreak":
                continue
            block = BLOCK.fullmatch(line)
            cosmetic = HIDE.fullmatch(line)
            if block:
                hosts.add(block[1])
            if cosmetic:
                hide.add(cosmetic.groups())
        if depth:
            raise ValueError("Unbalanced condition in " + name)
    denied = {parent for host in excluded for parent in
              ['.'.join(host.split('.')[i:]) for i in range(host.count('.'))]}
    source = ["! Adapted for Kaze from uBlock Origin uAssets " + REVISION,
              "! Copyright uAssets contributors. GPL-3.0, see COPYING-uAssets."]
    source.extend("||" + h + "^$third-party" for h in sorted(hosts - denied))
    source.extend(h + "##" + s for h, s in sorted(hide) if s not in exceptions)
    return source

def compile_rules(lines):
    rules = []
    selectors = defaultdict(list)
    for line in lines:
        if line.startswith("!"):
            continue
        block = BLOCK.fullmatch(line)
        if block:
            pattern = r"^https?://([^/]+\.)?" + block[1].replace(".", r"\.") + "[:/]"
            rules.append({"trigger":{"url-filter":pattern,"load-type":["third-party"]},
                          "action":{"type":"block"}})
        else:
            host, selector = HIDE.fullmatch(line).groups()
            selectors[host].append(selector)
    print(len(rules), "network rules,", sum(map(len, selectors.values())),
          "selectors across", len(selectors), "sites")
    if not 100 < len(rules) < 5000 or not 100 < len(selectors) < 5000:
        raise ValueError("Unexpected filter totals")
    for host, group in sorted(selectors.items()):
        rules.append({"trigger":{"url-filter":".*", "if-domain":[host, "*." + host]},
                      "action":{"type":"css-display-none","selector":",".join(group)}})
    return json.dumps(rules, separators=(",", ":")).encode()

if __name__ == "__main__":
    target = Path(__file__).with_name("uassets.txt")
    lines = extract(Path(sys.argv[1])) if len(sys.argv)>1 else target.read_text().splitlines()
    data = compile_rules(lines)
    if len(sys.argv)>1:
        target.write_text("\n".join(lines)+"\n")
    target.with_suffix(".json.gz").write_bytes(gzip.compress(data, mtime=0))
