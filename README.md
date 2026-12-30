# Kaze

Kaze is a lightweight Linux browser built with GTK 3 and WebKitGTK. Choose Dusk or Mist from the menu, and hide the controls when you want more space for the page.

[Download for Linux](https://github.com/5aranx/kaze-browser/releases/latest) · [Website](https://5aranx.github.io/kaze-browser/) · [Keyboard shortcuts](Linux/lite/README.md)

![Kaze’s Mount Fuji home page with auto-hide enabled](preview.png)

## Kaze 1.4.0 for Linux

Kaze now sleeps eligible background tabs during sustained playback and shows live CPU and RAM usage. In a two-tab local playback test, memory fell from 259 to 197 MiB compared with v1.3.4. Single-tab YouTube memory stayed near 900 MiB. [Release notes](releases/v1.4.0.md) · [Playback tests](releases/v1.4.0-tests.md).

Press **Ctrl+T** to find tabs, bookmarks and history using words from the title and address in any order. In History and Bookmarks, press Enter to open the first match.

Fresh profiles target two live pages. Existing profiles keep their saved setting. To try the new default, open **Ctrl+, → Memory** and set **Maximum live tabs** to **2**. Sleeping pages reload from their URLs. Pinned pages, detected drafts, active media and other protected pages can exceed the limit.

### Arch Linux

The Arch package includes optional weekly EasyList updates. With Python installed, run `systemctl --user enable --now kaze-browser-filters.timer` or run `kaze-browser-update-filters` for a single refresh.


Run this command in a terminal on x86_64 Arch Linux. It requires Python 3 and installs the latest stable GitHub release and any missing dependencies **without a full system upgrade**.

```bash
curl -fsSL https://raw.githubusercontent.com/5aranx/kaze-browser/main/packaging/arch/setup-repo.sh | bash
```

The [installer](packaging/arch/setup-repo.sh) checks GitHub on every run, verifies the signing key fingerprint, package signature, name and version, then uses `pacman -U --needed`. It keeps newer installed builds and stops if the latest signed package is unavailable. It uses sudo to trust the key and enable the Kaze repository for future updates, backing up `/etc/pacman.conf` before changes. Run the same command again to update directly from GitHub, even while the repository index is catching up. Launch with `kaze-browser`.

#### Manual repository setup

**Signed repository for x86_64** · This third-party repository is maintained by Kaze. It is independent of the official Arch repositories and the AUR. Use one installation method to avoid duplicate launchers.

Download the repository key and inspect its fingerprint.

```sh
curl -fsSLo kaze.asc https://5aranx.github.io/kaze-browser/arch/kaze.asc
gpg --show-keys --fingerprint kaze.asc
```

Only proceed if the primary fingerprint matches **`8AFC43C8A47B2309D1D22C8DCF995FC5B20F1361`**. Locally signing this key grants it package-signing trust in your pacman keyring.

```sh
sudo pacman-key --add kaze.asc
sudo pacman-key --lsign-key 8AFC43C8A47B2309D1D22C8DCF995FC5B20F1361
```

Append this block once at the end of `/etc/pacman.conf`, below Arch's repositories.

```ini
[kaze]
SigLevel = Required TrustedOnly
Server = https://5aranx.github.io/kaze-browser/arch/$arch
```

Use the [setup script](packaging/arch/setup-repo.sh) for the latest GitHub release. If the repository is already synced, you can instead run `sudo pacman -S --needed kaze/kaze-browser-bin` or `yay -S kaze-browser-bin`. Launch with `kaze-browser`.

#### Standalone Arch package

Download the [x86_64 pacman package](https://github.com/5aranx/kaze-browser/releases/download/v1.4.0/kaze-browser-bin-1.4.0-1-x86_64.pkg.tar.zst) and its [SHA-256 checksum](https://github.com/5aranx/kaze-browser/releases/download/v1.4.0/kaze-browser-bin-1.4.0-1-x86_64.pkg.tar.zst.sha256) into the same directory. Then run

```sh
sha256sum -c kaze-browser-bin-1.4.0-1-x86_64.pkg.tar.zst.sha256 &&
sudo pacman -U ./kaze-browser-bin-1.4.0-1-x86_64.pkg.tar.zst
```

Launch with `kaze-browser`. This standalone package is distributed through GitHub. Install new package files with `pacman -U` to upgrade. Choose either this package or the per-user installer to avoid duplicate launchers. [Arch build files](packaging/arch)

### Portable and per-user installation

Kaze now includes 510 third-party network rules and 2,080 site-specific selectors from uBlock Origin’s uAssets. WebKit applies these rules directly. The Firefox extension and its dashboard are not included.

[Download the x86_64 archive](https://github.com/5aranx/kaze-browser/releases/latest/download/Kaze-x86_64.tar.gz) and extract it. On Arch Linux install `gtk3`, `json-glib` and `webkit2gtk-4.1`. Install GStreamer codecs for media playback.

```sh
tar -xzf Kaze-x86_64.tar.gz
cd Kaze
./install.sh
```

The installer adds a desktop launcher for your account. You can also run `./kaze` directly. Python 3.9+ is needed for installation and updates only. [Setup, privacy and optional updates](Linux/lite/README.md#version-10)

| Feature | How to use it |
| --- | --- |
| Workspaces and folders | Right-click a tab to organize it. Each workspace has separate website storage. |
| Website transparency | Press Ctrl+, to adjust page and toolbar opacity independently. |
| Picture in picture | Press Ctrl+Shift+P on a video page. Close the floating window to return. |
| Memory | Use Customize Kaze to adjust automatic sleeping under memory pressure. |
| Ad filtering | Leave Block ads and trackers enabled. Reload after changing exceptions. |

After visiting five local pages under headless Weston, fresh profiles used **323.5 MiB** on average in 1.3.0 and **509.5 MiB** in 1.2.0. The new two-page default reduced memory use by **36.5%** in this test. [See Home, single-page and five-page measurements](releases/v1.3.0.md).

## 0.8.0 · Native workspace preview

Press **Ctrl+K** to find commands, **Ctrl+T** to search tabs and sites, or **Ctrl+Shift+L** to edit the address in place. Create workspaces with independent WebKit sessions. Right-click tabs to organize them, Alt-click links to preview them, and use **Customize Kaze** for layout, shortcuts and memory controls.

Read the [controls and privacy notes](Linux/lite/README.md#080--workspaces-and-controls) before moving live tabs between containers or enabling unloading.

## 0.7.0 native tabs preview

Right-click a tab to organize Essentials, nested folders and workspaces. Drag tabs to reorder or regroup them. Use Alt-click for Peek and Ctrl+Shift+S for a resizable split. Settings can move the sidebar to either edge.

See [native tab controls](Linux/lite/README.md#070-native-tabs-preview).

## 0.6.0 privacy preview

New profiles open in Guest. Existing saved sessions still open in Standard. Choose **Privacy and windows** to inspect protections or open a separate window. Ghost adds restrictions on HTTP navigation, site permissions and WebGL. Kaze needs no account. Website sign-in rules still apply.

See [privacy modes and limitations](Linux/lite/README.md#060-privacy-preview).

## 0.5.0 memory preview

Set **Maximum live tabs** in **Settings** to unload the least recently used eligible tabs. The default of zero keeps all tabs live. Pinned, loading, audible and visible pages are protected. Unloading can discard unsaved forms. The original Fuji wallpaper now releases its decoded pixel buffer while idle.

See [memory controls](Linux/lite/README.md#050-memory-controls) for details.

## Navigation

Switch between Personal, Work and Development with **Ctrl+1–3**. Workspaces keep separate tabs and isolate website storage while sharing bookmarks and history. Use **Ctrl+Shift+S** to pair two open websites side by side.

Open **Settings** with **Ctrl+,** to set an idle tab timer, reduce motion or allow ads on a specific host. Timed sleep is optional because it can discard unsaved edits. Regular tabs display site icons when available.

The sidebar now animates between widths and centers icons in compact mode. The floating menu and page frame have rounded corners. Both themes keep the original Mount Fuji wallpaper.

Press **Ctrl+T** to search or open a URL in a new tab. Use **↑/↓** to choose a suggestion and **Enter** to open it. **Tab** switches to browser commands, including New blank tab for the Fuji home page. **Esc** cancels.

Drag the divider to resize the sidebar. **Ctrl+S** collapses it to a narrow rail. **Ctrl+Alt+S** hides both bars until you move the pointer to the left or top edge. Set the sidebar delay in Settings (Ctrl + comma).

## Highlights

- Vertical tabs with pinning, reopen, session restore, and private windows
- Searchable bookmarks and history, downloads with progress/cancel, find-in-page, and zoom
- WebKit ad blocking with 1,434 additional third-party rules converted using Brave’s adblock-rust. [Filter sources and license](Linux/lite/BLOCKING.md)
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

The 0.5.0 preview executable was **854 KiB**. The 1.22 MB archive includes artwork, source and a sample extension. GTK and WebKitGTK are shared system libraries.

Kaze now uses system graphics defaults for YouTube compatibility. Memory use varies by driver and page. Run `python3 bench.py --live` from Linux/lite to compare five visited pages with different tab limits.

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

Kaze can load local unpacked content scripts and stylesheets after approval. It supports runtime ID, manifest lookup and basic localization. It does not implement the Chrome Web Store, background workers, popups, or native messaging. This keeps the browser small and the supported surface clear.

## Website and source

- Project repository: <https://github.com/5aranx/kaze-browser>
- GitHub Pages site: <https://5aranx.github.io/kaze-browser/>

## License

MIT. See [LICENSE](LICENSE).
