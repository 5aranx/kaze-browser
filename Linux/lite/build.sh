#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d "$PWD/.build.XXXXXXXX")
export TMPDIR="$tmp"
trap 'rm -rf "$tmp"' EXIT
sh bindings.sh > "$tmp/symbols.inc"
cc -I"$tmp" -Os -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter -c ui.c $(pkg-config --cflags webkit2gtk-4.1 json-glib-1.0) -o "$tmp/ui.o"
sed '1d' browser.rt > "$tmp/browser.rs"
compile() {
    rustc --edition=2024 "$tmp/browser.rs" -C link-arg="$tmp/ui.o" -C link-args="$(pkg-config --libs-only-l gtk+-3.0 json-glib-1.0) -ldl" "$@"
}
compile --test -o "$tmp/tests"
"$tmp/tests"
compile -C opt-level=z -C panic=abort -C lto=fat -C codegen-units=1 -C strip=symbols -o "$tmp/kaze"
install -m755 "$tmp/kaze" kaze
