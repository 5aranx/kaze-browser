# Search for Linux

[Kaze](lite/README.md) is the low-memory variant. Run `./lite/kaze` to try it. It keeps visited tabs live unless you enable Memory saver.
This independent Linux preview follows the vertical tab layout in Office Commun’s Search. It uses Python, GTK 3 and the system WebKitGTK 4.1. The original macOS sources remain in place.

Run `./search-browser` from this folder or see [installation instructions](INSTALL.md) for dependencies and optional desktop integration. Keep WebKitGTK updated through your distribution. This preview has not had a security audit.

Type a URL or search in the centered field. Searches go to Google when submitted. Completion uses local history and bookmarks. Click the site name at the bottom left to inspect the full URL. Right-click a tab to pin, duplicate or close it. Restored tabs load when selected.

| Keys | Action |
| --- | --- |
| Ctrl+L, Ctrl+T, Ctrl+W | Address field, new tab, close tab |
| Ctrl+Shift+T, Ctrl+K | Reopen tab, search tabs |
| Ctrl+Tab, Ctrl+Shift+Tab | Next or previous tab |
| Ctrl+Shift+N | New private window |
| Ctrl+D, Ctrl+Shift+O | Toggle bookmark, search bookmarks |
| Ctrl+Y, Ctrl+Shift+J | Search history, show downloads |
| Ctrl+F, Esc | Find in page, dismiss or stop |
| Alt+Left, Alt+Right, Ctrl+R | Back, forward, reload |
| Ctrl+plus, Ctrl+minus, Ctrl+0 | Zoom in, out, reset |

Regular sessions save tabs, bookmarks and up to 2,000 history entries in `$XDG_DATA_HOME/SearchLinux/state.json` (normally under `~/.local/share`). WebKit keeps cookies and site data under the same SearchLinux directory and cache under `$XDG_CACHE_HOME/SearchLinux`. Private windows use separate ephemeral contexts and in-memory state. Files you download remain on disk. Uninstalling preserves browser data.

The Linux preview omits horizontal tabs, split view, extensions, reader mode, the upstream ad blocker, password management, Apple integrations and automatic updates. Some sites requiring popups, DRM or special permissions may not work.

Run `python3 -B -m unittest test_state test_browser` with a graphical display for the unit tests and a WebKit integration test using a temporary profile. To run only the display-independent tests, use `python3 -B -m unittest test_state`.
