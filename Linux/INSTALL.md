# Search for Linux

Run these commands from the Linux directory in the Search checkout. This port uses the system Python 3 interpreter, PyGObject, GTK 3 and WebKitGTK 4.1. Install the dependencies for your distribution if needed.

**Arch Linux / Ryoku**

```sh
sudo pacman -S --needed python python-gobject gtk3 webkit2gtk-4.1
```

**Debian 12+ / Ubuntu 24.04+**

```sh
sudo apt install python3 python3-gi gir1.2-gtk-3.0 gir1.2-webkit2-4.1
```

**Fedora**

```sh
sudo dnf install python3 python3-gobject gtk3 webkit2gtk4.1
```

### Run from the checkout

```sh
./search-browser
./search-browser https://example.org
./search-browser --private
```

### Optional desktop installation

Run `./install.sh` as your regular user. Open **Search** from the application menu or run `~/.local/bin/search-browser`. The menu also offers **New Private Window**. Installation leaves your default browser unchanged.

App files, the desktop entry and the icon live under `$XDG_DATA_HOME` (normally `~/.local/share`). The launcher is a symlink in `~/.local/bin`. The installer refuses to replace existing files. To update, close Search, run `./uninstall.sh`, then run `./install.sh` from the new checkout. To remove the application without a checkout, run the following command.

```sh
"${XDG_DATA_HOME:-$HOME/.local/share}/search-browser/uninstall.sh"
```

Removal preserves your browsing data. Keep WebKitGTK up to date through your distribution’s package manager.
