#!/bin/sh
# Only the GTK shell is linked at startup. Resolve WebKit on the first page.
set -eu
printf '#define WEBKIT_SYMBOLS(X) '
grep -hoE 'wk\.[a-z_0-9]+' ui.c *.h | cut -c4- | grep -vx name | sort -u | awk '{printf " X(%s)", $1} END {print ""}'
xxd -i kaze.svg
