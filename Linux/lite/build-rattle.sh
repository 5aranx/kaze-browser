#!/bin/sh
# Experimental upstream backend. No fallback to rustc.
set -eu
cd "$(dirname "$0")"
out="$PWD"
root=$(realpath "${RATTLE_ROOT:?Set RATTLE_ROOT to the bootstrapped rattle/rattle directory}")
test -x "$root/build/rattle" || { echo "Run upstream bootstrap.sh first" >&2; exit 1; }
pkg=$(mktemp -d "$root/kaze_XXXXXXXX")
trap 'rm -f "$pkg/symbols.inc" "$pkg/ui.o" "$pkg/browser.rt" "$pkg/BUILD.bazel"; rmdir "$pkg"' EXIT
cp browser.rt BUILD.bazel "$pkg/"
sh bindings.sh > "$pkg/symbols.inc"
cc -I"$pkg" -Os -fPIC -c ui.c $(pkg-config --cflags webkit2gtk-4.1 json-glib-1.0) -o "$pkg/ui.o"
cd "$root"
bazel build --define checked=off "//${pkg##*/}:kaze"
install -m755 "bazel-bin/${pkg##*/}/kaze" "$out/kaze-rattle"
