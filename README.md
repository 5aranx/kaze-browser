# Kaze

Kaze is a small, focused Linux browser built around GTK 3 and WebKitGTK. Its visual language takes cues from Japanese wind: quiet space, indigo ink, and a single moving stroke.

## Highlights

- Vertical tabs with pinning, reopen, session restore, and private windows
- Searchable bookmarks and history, downloads with progress/cancel, find-in-page, and zoom
- Built-in ad and tracker filtering (53 maintained third-party domains plus generic ad-slot selectors)
- Memory Saver mode for unloading background tabs on demand
- Local unpacked Manifest V2/V3 content scripts and CSS with explicit approval controls
- Keyboard-first navigation, no account, no telemetry, no analytics, and no sync service
- Native x86_64 release binary; no Python runtime is needed to run the package

## Measured footprint

These local Linux measurements compare the supplied GTK Python prototype with Kaze Lite. They use summed PSS for the browser process tree, so they are directional rather than a cross-platform benchmark.

| Scenario | GTK prototype | Kaze Lite | Difference |
| --- | ---: | ---: | ---: |
| Empty private window | 94.0 MiB | 28.0 MiB | 70% lower |
| One local page | 184.6 MiB | 159.1 MiB | 14% lower |
| Five supplied URLs | 247.5 MiB | 158.8 MiB | 36% lower |

The release executable is about **340 KiB** and the compressed x86_64 package is about **191 KiB**. Web content still determines most runtime memory use.

## Download

- [Kaze x86_64 binary](https://github.com/5aranx/kaze-browser/releases/latest/download/Kaze-x86_64.tar.gz)
- [Kaze source archive](https://github.com/5aranx/kaze-browser/releases/latest/download/Kaze-source.tar.gz)

## Install on Arch Linux

```sh
sudo pacman -S gtk3 json-glib webkit2gtk-4.1
tar -xzf Kaze-x86_64.tar.gz
cd Kaze-x86_64
./kaze
```

Kaze stores browser data below `~/.local/share/SearchLite` (or `$XDG_DATA_HOME/SearchLite`). Private windows use an ephemeral WebKit context. Downloads remain on disk by design.

## Build from source

```sh
cd Linux/lite
RUSTUP_TOOLCHAIN=1.99.1 ./build.sh
./kaze
```

Required host libraries are GTK 3, JSON-GLib, and WebKitGTK 4.1. The source uses the Rattle Rust dialect for its core, with a native Rust-compatible release build included for straightforward Linux builds.

## Extension scope

Kaze can load local unpacked content scripts and stylesheets after approval. It intentionally does not implement the Chrome Web Store, `chrome.*` APIs, background workers, popups, or native messaging. This keeps the browser small and the supported surface clear.

## Website and source

- Project repository: <https://github.com/5aranx/kaze-browser>
- GitHub Pages site: <https://5aranx.github.io/kaze-browser/>
- Design preview: <https://kaze-browser-linux.cozylamp65536.chatgpt.site>

## License

MIT. See [LICENSE](LICENSE).
