# Kaze for Linux

![Kaze wind mark](kaze.svg)

Run `./kaze` or `./kaze --private https://example.org` on x86-64 Linux. This preview uses the system GTK 3, JSON-GLib and WebKitGTK 4.1 (2.40 or newer). The runtime packages on Arch Linux are `gtk3`, `json-glib` and `webkit2gtk-4.1`. Other distributions may require a local build for glibc compatibility. The executable uses no Python interpreter. Keep your system WebKitGTK updated.

## Browsing

Kaze defaults to disabling WebKit's DMA-BUF renderer to reduce memory use. If scrolling or video performance suffers, compare with `WEBKIT_DISABLE_DMABUF_RENDERER=0 ./kaze` after closing the browser. Memory saver separately unloads inactive tabs.

Type an HTTP(S) address or submit a Google search. Address completion uses local history and bookmarks. Open the top-right menu for the library, downloads, extensions, private windows and memory controls.

| Keys | Action |
| --- | --- |
| Ctrl+L / Ctrl+T / Ctrl+W | Edit address / open centered launcher / close tab |
| Ctrl+S | Collapse or expand the sidebar |
| Ctrl+Alt+S | Auto-hide both bars. Hover at the left or top edge to reveal them |
| Ctrl+Tab / Ctrl+Shift+Tab | Next / previous tab |
| Ctrl+Shift+T | Reopen a closed URL |
| Alt+Left / Alt+Right / Ctrl+R | Back / forward / reload |
| Ctrl+D / Ctrl+Shift+O | Toggle bookmark / manage bookmarks |
| Ctrl+Y / Ctrl+J | History / downloads |
| Ctrl+F / Esc | Find in page / dismiss |
| Ctrl+plus / Ctrl+minus / Ctrl+0 | Zoom in / out / reset |
| Ctrl+Shift+N / Ctrl+Q | New private window / quit this window |

**Background tabs stay live by default.** Restored and command-line tabs load when selected. Use the menu to pin a tab at the top of the sidebar. Memory saver unloads all other pages immediately and again each time you switch. Save your work first. Unloaded pages reopen from their URLs and can lose forms, media, scroll position and navigation history. Closing the browser saves tab addresses, titles, active position and pins. It does not save in-page state.

**New tabs** open from Ctrl+T or the plus button. The launcher highlights the first local suggestion. Use ↑ and ↓ to browse results, Enter to open the selection, or Escape to cancel. Type a URL or search to open it in a new tab. Tab switches to commands, including New blank tab for the Fuji home page. Drag the sidebar divider to resize it.

**Block ads and trackers** combines the original WebKit filters with 1,330 third-party rules converted from EasyList using Brave’s adblock-rust. Reload after changing the setting. See [filter sources, license and limitations](BLOCKING.md).

**Extensions** accepts local unpacked Manifest V2/V3 folders containing HTTP(S) content scripts or CSS. Select Load unpacked, review the requested sites, and approve only code you trust. Scripts can read and change those pages. Test with the included sample-extension folder and reload https://example.org/ to see a green heading with a checkmark. Reload pages after enabling, disabling or removing an extension. The manager stores a snapshot. To update it, remove and import again. Scripts run in isolated worlds. This subset has no Chrome Web Store installation, chrome.* APIs, background workers, toolbar popups or native messaging. Document idle runs at document end.

**Storage** keeps the existing `SearchLite` profile under the XDG data and cache folders. Only one regular profile window can run at a time. Regular browsing saves cookies, website data, settings, bookmarks and up to 1,000 history entries. Private windows use separate ephemeral contexts, a temporary in-memory library, no saved session, and no extensions. Downloaded files remain on disk. The download list lasts until exit.

## Build and tests

The tab and navigation logic in browser.rt targets [Rattle's Rust dialect](https://github.com/anthropics/rattle/tree/main/rattle/tests/dialect). The C adapter binds GTK and WebKit. The included binary was built with rustc 1.99.1 after removing the dialect directive. It has not been compiled or formally verified by the Rattle toolchain.

* Run `./build.sh` with a Rust 2024 compiler, cc, xxd, pkg-config and development headers for the runtime libraries. This runs address tests before building the optimized executable. With rustup and no default version use `RUSTUP_TOOLCHAIN=1.99.1 ./build.sh` if installed.
* Run `./test.sh` on a graphical display with the same build dependencies and Python 3 for the local HTTP fixture. It uses temporary profiles and disables GStreamer plug-in discovery for this non-media test.
* The experimental `RATTLE_ROOT=/path/to/rattle/rattle ./build-rattle.sh` stages a Bazel package inside a [bootstrapped Rattle checkout](https://github.com/anthropics/rattle/tree/main/rattle). This untested target requests an unproved build and may need dialect or linker adjustments. It follows upstream revision 3237c1496bb7566637d2bacf51c67d8c984d4e56.
* The optional bench.py compares startup URL lists with the earlier Python browser when run inside the full checkout. Only the foreground URL loads initially in Lite. Measurements of five supplied URLs do not represent five live pages.
