#!/bin/sh
set -eu
cd "$(dirname "$(readlink -f -- "$0")")"
data=${XDG_DATA_HOME:-"$HOME/.local/share"}
app="$data/search-browser"
bin="$HOME/.local/bin/search-browser"
desktop="$data/applications/search-browser.desktop"
icon="$data/icons/hicolor/scalable/apps/search-browser.svg"

for path in "$app" "$bin" "$desktop" "$icon"; do
    if [ -e "$path" ] || [ -L "$path" ]; then
        echo "Already present: $path. Remove any previous installation first." >&2
        exit 1
    fi
done
for file in main.py state.py engine.py; do
    test -f "$file" || { echo "Missing $file" >&2; exit 1; }
done
mkdir -p "$(dirname "$bin")" "$(dirname "$desktop")" "$(dirname "$icon")"
mkdir "$app"
install -m755 search-browser uninstall.sh "$app/"
for file in *.py style.css; do
    case "$file" in test*) continue ;; esac
    if [ -f "$file" ]; then
        install -m644 "$file" "$app/"
        printf "%s\n" "$file" >> "$app/files"
    fi
done
install -m644 search-browser.svg INSTALL.md "$app/"
if [ -f ../LICENSE ]; then install -m644 ../LICENSE "$app/"; fi
install -m644 search-browser.svg "$icon"
ln -s "$app/search-browser" "$bin"
# Desktop launchers do not always inherit the shell PATH.
/usr/bin/python3 - "$bin" "$desktop" <<'PY'
import pathlib, re, sys
command = re.sub(r'(["`$\\])', r'\\\1', sys.argv[1]).replace('\\', '\\\\').replace('%', '%%')
template = pathlib.Path('search-browser.desktop').read_text()
pathlib.Path(sys.argv[2]).write_text(template.replace('Exec=search-browser', f'Exec="{command}"'))
PY
echo "Launch Search from your applications menu or run $bin"
