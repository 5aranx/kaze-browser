#!/bin/sh
# Only the GTK shell is linked at startup. Resolve WebKit on the first page.
set -eu
printf '#define WEBKIT_SYMBOLS(X) '
grep -hoE 'wk\.[a-z_0-9]+' ui.c test_ui.c *.h | cut -c4- | grep -vx name | sort -u | awk '{printf " X(%s)", $1} END {print ""}'
xxd -i kaze-icon.png
xxd -i home.webp
xxd -i youtube.js
xxd -i playback.js
xxd -i youtube-render.css
xxd -i -n domains_json_gz "${KAZE_TEST_RULES:-domains.json.gz}"
xxd -i -n uassets_json_gz "${KAZE_TEST_UASSETS:-uassets.json.gz}"
printf '#define FILTER_KEY "kaze-%s"\n' "$(sha256sum domains.json.gz uassets.json.gz filters.h | sha256sum | cut -c1-16)"
printf '#define KAZE_VERSION "%s"\n' "$(cat VERSION)"
