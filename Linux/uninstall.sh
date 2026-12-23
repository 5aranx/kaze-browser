#!/bin/sh
set -eu
data=${XDG_DATA_HOME:-"$HOME/.local/share"}
app="$data/search-browser"
bin="$HOME/.local/bin/search-browser"
if [ ! -f "$app/uninstall.sh" ] || [ "$(readlink "$bin" || true)" != "$app/search-browser" ]; then
    echo "No matching Search installation found." >&2
    exit 1
fi
rm -f "$bin" "$data/applications/search-browser.desktop" "$data/icons/hicolor/scalable/apps/search-browser.svg"
while IFS= read -r file; do
    case "$file" in */*) exit 1 ;; *.py|style.css) rm -f "$app/$file" ;; esac
done < "$app/files"
rm -f "$app/files" "$app/search-browser.svg" "$app/search-browser" "$app/uninstall.sh" "$app/INSTALL.md" "$app/LICENSE"
rmdir "$app"
echo "Removed Search. Browsing data was preserved."
