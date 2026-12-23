# Kaze

Kaze is a small, focused Linux browser built around GTK 3 and WebKitGTK. Its visual language takes cues from Japanese wind: quiet space, indigo ink, and a single moving stroke.

[Download for Linux](https://github.com/5aranx/kaze-browser/releases/latest) · [Website](https://5aranx.github.io/kaze-browser/) · [Keyboard shortcuts](Linux/lite/README.md)

![Kaze’s Mount Fuji home page in a private window](preview.png)

## What's new in 0.2.0

Press **Ctrl+T** to search or open a URL in a new tab. Press **Esc** to cancel or **Enter** with an empty field to visit the Fuji home page.

Drag the divider to resize the sidebar. **Ctrl+S** collapses it to a narrow rail. **Ctrl+Alt+S** hides both bars until you move the pointer to the left or top edge.

## Highlights

- Vertical tabs with pinning, reopen, session restore, and private windows
- Searchable bookmarks and history, downloads with progress/cancel, find-in-page, and zoom
- WebKit ad blocking with 1,330 additional third-party rules converted using Brave’s adblock-rust. [Filter sources and license](Linux/lite/BLOCKING.md)
- Memory Saver mode for unloading background tabs on demand
- Local unpacked Manifest V2/V3 content scripts and CSS with explicit approval controls
- Keyboard-first navigation, no account, no telemetry, no analytics, and no sync service
- Native x86_64 release binary; no Python runtime is needed to run the package

## Measured footprint

These historical Linux measurements compare the GTK Python prototype with Kaze Lite **before 0.2.0**. They use summed PSS for the browser process tree. Only the foreground URL loaded initially in Lite.

| Scenario | GTK prototype | Kaze Lite | Difference |
| --- | ---: | ---: | ---: |
| Empty private window | 94.0 MiB | 28.0 MiB | 70% lower |
| One local page | 184.6 MiB | 159.1 MiB | 14% lower |
| Five supplied URLs | 247.5 MiB | 158.8 MiB | 36% lower |

The 0.2.0 executable is **829 KiB**. The archive also includes artwork, source and a sample extension. GTK and WebKitGTK are shared system libraries.

## Download

- [Kaze x86_64 binary](https://github.com/5aranx/kaze-browser/releases/latest/download/Kaze-x86_64.tar.gz)
- [Kaze source archive](https://github.com/5aranx/kaze-browser/releases/latest/download/Kaze-source.tar.gz)

## Install on Arch Linux

```sh
sudo pacman -S gtk3 json-glib webkit2gtk-4.1
tar -xzf Kaze-x86_64.tar.gz
cd Kaze
./kaze
```

Kaze stores browser data below `~/.local/share/SearchLite` (or `$XDG_DATA_HOME/SearchLite`). Private windows use an ephemeral WebKit context. Downloads remain on disk by design.

## Build from source

From a repository checkout, use the commands below. For the standalone source archive, enter the extracted Kaze directory instead of Linux/lite. See [build dependencies and tests](Linux/lite/README.md#build-and-tests).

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

## License

MIT. See [LICENSE](LICENSE).
