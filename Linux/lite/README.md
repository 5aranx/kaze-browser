# Kaze for Linux

![Kaze wind mark](kaze.svg)

Run `./kaze` or `./kaze --private https://example.org` on x86-64 Linux. Kaze uses the system GTK 3, JSON-GLib and WebKitGTK 4.1 (2.40 or newer). The runtime packages on Arch Linux are `gtk3`, `json-glib` and `webkit2gtk-4.1`. Other distributions may require a local build for glibc compatibility. The executable uses no Python interpreter. Keep your system WebKitGTK updated.

## Version 1.5.0

### Hardware video decoding

Kaze uses WebKitGTK and GStreamer. The Arch package now depends on `gst-plugin-va`. For portable builds install the same plugin and a compatible VA-API driver separately. Software decoding remains available. Check **Ctrl+, → Memory → Check VA hardware decoders** to see what GStreamer exposes. This on-demand check lists available codecs. It cannot tell which decoder is playing a specific stream.

On GPUs with H.264 decode but no VP9 or AV1, try **Prefer H.264 on YouTube** under Memory, save, then reload the video. The equivalent launch option is `KAZE_YOUTUBE_H264=1 ./kaze`. This restricts the YouTube page's Media Source Extensions choices if AVC is available. It can limit resolution, HDR or stream availability. Turn it off and reload to restore all codecs. Private settings last for that session. The option does not depend on ad blocking.

### Memory and ad blocking

Adaptive sleep checks roughly every 30 seconds. After 20 seconds of continuous media playback, a background tab idle for at least 20 seconds can sleep at the next check. Without media, the low-memory grace remains 60 seconds. Pinned, visible, editing and playing tabs remain protected from adaptive eviction. Sleep can be disabled under Memory.

YouTube filtering now compacts sponsored rows in one pass, covers two more promoted renderer types and avoids reserializing unmodified text responses. No quality settings or ad exceptions change by default.

### Desktop features

- Set a separate workspace accent in Appearance or when creating or renaming a workspace.
- Ctrl+J shows progress, saved sizes and an Open folder button. Clear finished removes the list entries and keeps downloaded files.
- Ctrl+Alt+K opens the last selected supported password manager. Select a different app from the menu. Only the application ID is remembered. Kaze does not store credentials or fill forms.
- In a Standard profile, Settings → Updates offers opt-in weekly filter updates. Managed per-user installs also support daily browser updates. Arch installs stay under pacman control.

## Version 1.4.0

- **Playback and memory.** On machines with up to four logical processors Kaze requests smaller JavaScriptCore heap growth factors and skips the top FTL compilation tier. It limits concurrent compiler and garbage collection workers to leave CPU time for playback. On desktop YouTube watch pages, supporting engines defer layout of offscreen recommendations and comments. This leaves other JIT tiers available but may reduce throughput for compute-heavy JavaScript. Set `KAZE_SYSTEM_JS=1` before launch to use the engine defaults. These are implementation-specific settings tested on WebKitGTK 4.1. Kaze keeps video quality, hardware decoder priority and ad blocking intact.
- **Adaptive sleep.** During sustained playback in the active tab or a split pane, Kaze can release eligible background tabs after 60 seconds idle. Brief previews under 30 seconds do not trigger this policy. Turn it off in Memory. Starting on a URL also defers Home controls until the first blank tab.
- **Kaze tasks.** See CPU usage (100% per core), RAM and sleeping tabs. The dashboard samples every two seconds only while open. An asterisk indicates a partial memory reading.
- **Floating player.** Press Ctrl+Shift+P, then use Space to pause or resume, the arrow keys to seek ten seconds, M to mute the tab or Esc to return. Sidebar motion now eases in and out.
- **Updates.** Ctrl+, → Updates checks for stable releases on request using curl. Weekly EasyList updates are optional and require a standard profile, Python 3 and an installed systemd user timer. Manage ad blocking per site under Privacy.

## Version 1.3.4

Kaze prefers the optional GStreamer libav VP9 decoder over libvpx for software playback. Primary-ranked hardware decoders still take priority. Kaze keeps existing `GST_PLUGIN_FEATURE_RANK` overrides. To compare with the system defaults, run `GST_PLUGIN_FEATURE_RANK='' ./kaze`. This does not cap resolution or frame rate. YouTube feed filtering skips timecode, progress bar and caption updates while still checking new cards.

## Version 1.3.2

YouTube filtering now batches checks for nested feed cards and avoids scanning the same JSON twice for ad markers. Kaze also skips redundant sidebar and session updates while the page loads. A filter refresh keeps using the previous compiled list until the new list is ready. Playback settings, quality selection, and live-tab limits are unchanged.

Run `node test-youtube.cjs` to check player and feed filtering offline. The browser does not need Node.js at runtime.

## Version 1.3.0

**Find a page** with **Ctrl+T**. Type words from a tab title and an address in either order. History and Bookmarks also support this search. Press Enter to open the selected result or the first match. Empty searches with no matches disable Open and Remove.

**Reduce background memory** in **Ctrl+, → Memory**. Fresh profiles and private windows target two live pages. Existing profiles keep their saved limit, including zero for unlimited. Set the limit to two to use the new default. Lowering it can put eligible tabs to sleep immediately.

Automatic sleeping skips pinned pages, split panes, loading pages, active media, detected drafts and pages without a confirmed HTTP(S) GET. This can leave more pages awake than the target. Waking a tab reloads its URL. Save your work because Kaze cannot detect all page state.

## Version 1.2.0

Kaze batches memory cleanup after tab closures and avoids scheduling sleep checks when there are no background pages. Under memory pressure, recently used tabs get a minute of protection once the configured live-tab limit has been met. Explicit Memory Saver and Feather controls still take precedence. The floating sidebar skips redundant layout passes during animation.

## Version 1.1.0

Open Settings with **Ctrl+,** to adjust the sidebar delay from 100 to 1,000 ms. Kaze can retry a committed HTTP(S) GET after a renderer crash, with a one-minute cooldown. Hidden tabs wait until selected. This does not restore form data.

**Block ads and trackers** is on by default. Kaze uses compatible network and cosmetic rules from uBlock Origin's uAssets alongside EasyList. Open **Privacy and windows** to check status, or **Settings** to allow a host. Reload after changing rules. This is a native filter integration with [limited rule support](BLOCKING.md#ublock-origin-filter-data). It does not install the Firefox extension.


The Arch package includes optional weekly EasyList updates. With Python installed, run `systemctl --user enable --now kaze-browser-filters.timer` or run `kaze-browser-update-filters` for a single refresh.

## Version 1.0

Run `./install.sh` for a desktop entry and a per-user executable in `~/.local/bin`. No root permissions are needed. The browser runs without Python. Installation and updates require Python 3.9 or newer.

**Updates are optional.** Run `~/.local/bin/kaze-update` to check GitHub for stable releases. The updater checks the GitHub SHA-256 asset digest and package version, switches the executable atomically and keeps previous versions. It trusts GitHub over HTTPS and has no independent signing key. Restart Kaze to use the new version. Rerun the installer for new helpers. Update WebKitGTK through your distribution.

For automatic browser and [EasyList updates](BLOCKING.md), enable either or both user timers.

```sh
systemctl --user daemon-reload
systemctl --user enable --now kaze-browser.timer kaze-filters.timer
```

To stop automatic checks, run `systemctl --user disable --now kaze-browser.timer kaze-filters.timer`.

- **Ctrl+Shift+P** detaches the current tab into a floating window and focuses its main video. Close it or select the tab to return. Use a single pane. A compositor may tile the window, and embedded players or custom controls may show the full page.
- **Password manager** opens an installed KeePassXC, Secrets, Bitwarden or 1Password application. Kaze does not read vault contents or autofill passwords.
- **Settings** adjusts website and browser opacity independently on composited displays. Reduce motion turns off browser transitions.
- **Customize Kaze** can sleep eligible tabs after 60 seconds of inactivity when available RAM falls below one sixth of total RAM. This option defaults on for new profiles. Kaze protects detected edits, active media and capture sessions. Save work before using unloading because detection cannot cover every web application.

## 0.9.5 · YouTube player filtering

With **Block ads and trackers** enabled, Kaze filters ad placements from YouTube's initial player data and subsequent player responses before playback. This replaces the skip and speed controls from 0.9.4. Reload open pages after changing the blocker or site exceptions. Ads embedded in the video stream or delivered through unsupported formats may still appear.

## 0.9.3 · Transparent site corners

Pages using Transparent Zen styles now show the window directly at all four corners. Split view checks the site on each side separately. Opaque pages and Home retain their rounded masks.

## 0.9.2 · Website corners

All four rounded corners now match the browser window opacity, including during toolbar animation.

## 0.9.1 · Transparent Zen site styles

Kaze embeds 27 site profiles from [Transparent Zen](https://github.com/frostybiscuit/transparent-zen/tree/2ad30bbba802f1b5c5b0db7d0a9807509f2d0e68) for sites including GitHub, YouTube, ChatGPT and Reddit. WebKit applies the matching CSS to the main page. The original MIT notice is in zen.h. No extension install or remote stylesheet download is required. Individual sites may change their layouts.

Use Ctrl+, to set Browser opacity below 100% and enable **Make website backgrounds translucent**. A composited desktop is required. Other sites use the automatic fallback below.

## 0.9.0 · Website transparency

Kaze softens solid page backgrounds after loading, including large content wrappers. Images, videos and controls retain their own opacity. Open Settings with Ctrl+, and select **Keep [host] opaque** to restore a site's original appearance, or turn off **Make website backgrounds translucent** globally. Standard remembers both choices. Dynamic layouts and background images may remain opaque.

## 0.8.9 · Transparent browser controls

Open Settings with Ctrl+, and adjust Browser opacity from 35% to 100%. Both palettes default to 72% on composited displays. The toolbar and sidebar reveal the desktop, and pages can use a transparent background. Site-defined backgrounds and the Fuji artwork stay intact. Standard saves your preference. Choose 100% for solid controls.

## 0.8.8 · Dusk and Mist

Choose **Switch to Mist** or **Switch to Dusk** from the main menu. Dusk pairs a slate toolbar with a violet sidebar gradient. Mist uses pale blue and lavender. Existing dark and light preferences carry over.

## 0.8.7 · Rounded sidebar icon

The Wind mode icon mirrors the sidebar position. Peek uses a centered divider for split view.

## 0.8.4 · Centered address bar

The address field uses half the window width up to 640 px and fits between the controls. Text aligns left during editing.

## 0.8.3 · Compact controls

Reduced vertical padding on the address bar, home search field, sidebar tabs and New tab button.

## 0.8.2 · Toolbar corners

The upper curves follow the exposed page edge as the toolbar slides. Both toolbar layouts use the selected background color.

## 0.8.1 · Sidebar and corners

Wind mode keeps page corners anchored while the toolbar moves. Rest the pointer at the sidebar edge for 300 ms to open it. Returning within 420 ms cancels dismissal. Reduce motion skips the sliding animation and keeps the hover delay.

## 0.8.0 · Workspaces and controls

Press **Ctrl+K** and type a command name. **Ctrl+T** also finds existing tabs, bookmarks and history. **Ctrl+Shift+L** edits the current address in the floating launcher.

Local search matches words in any order across titles and addresses. For example, typing `example fuji` finds a page titled Mount Fuji on example.org. The same matching works in History, Bookmarks, and the command palette.

| Control | What it does |
| --- | --- |
| New workspace / Rename workspace | Type a name with an optional symbol or emoji. Swipe horizontally on the sidebar with a touchscreen to cycle spaces. |
| Ghost workspace | Opens a separate temporary Ghost window. Close that window to discard its session. |
| Tab context menu | Rename, duplicate, mute, unload a background tab, reset a pin to its saved URL, or move a tab to another container. Moving can lose edits. |
| Group tabs by site | Groups regular tabs by host on demand and replaces their current folder assignments. Drop tabs on folder headers. Rename a folder from one of its tabs. |
| Peek | Alt-click a link, then close, open as a tab or split. Escape and clicking the backdrop dismiss the preview. Opening or splitting reloads the URL. |
| Wind mode | Ctrl+Alt+S hides both toolbars until you hover over an edge. |
| Reader mode | Toggle a reading stylesheet for the current document. Works best on article pages. |
| Customize Kaze | Set page radius, animation duration, extra shortcuts, second toolbar, Peek trigger and automatic previews for external links from pins. |
| Task manager | Shows live CPU, process-tree PSS and tab activity. Select a tab to switch to it or unload an eligible background tab. WebKitGTK does not expose reliable per-tab PSS. |

**Storage.** Each workspace uses its own WebKit cookie and website storage context when first loaded. The first workspace retains the pre-upgrade profile. Other Standard workspaces start with fresh website sessions under `SearchLite/containers/`. Kaze still shares the browser library, preferences, extensions and downloads across workspaces within the window. Closing a Guest or Ghost window discards all its workspaces. A site may still require authentication.

**Memory.** In Customize Kaze, enable adaptive sleeping to target one live page when Linux reports less than one sixth of system memory available or playback continues for at least 20 seconds. Feather mode applies that target continuously. Both protect visible, pinned, loading and audible pages and detect playing top-level HTML media. Muted embeds can be missed. Manual unload and immediate Memory Saver can interrupt playback. Save drafts first. Background containers may keep network processes alive.

**Privacy.** Customize Kaze can disable WebGL for newly created views and deny permission requests on the current host. These options reduce exposure but do not prevent all fingerprinting. To choose a DNS resolver on Linux, run `./kaze-dns RESOLVER_IP --guest` with a trusted IPv4 address and Bubblewrap installed. This optional Bash launcher gives the process tree a private resolver configuration, leaving host files unchanged. It uses ordinary DNS. Proxies, caches and applications using their own resolver may behave differently.

## 0.7.0 native tabs preview

- Right-click a tab to pin it, add it to Essentials, move it between workspaces or assign a folder. Type `Research/Linux` for nested folders. Submit a blank name to move out. Empty folders disappear.
- Essentials appear as tiles in every workspace. Selecting one switches to its original workspace. Pinned tabs belong to one workspace. The compact rail flattens folders to icons.
- Drag a tab onto another tab to reorder it and adopt the destination group. Dropping onto an Essential promotes it. Standard restores these groups at startup.
- Press Ctrl+Shift+S to split two sites. Drag the divider to resize them. Press the shortcut again to exit.
- Alt-click a link to preview it in a temporary view in the same browser session. Close it with Escape or open the page as a tab. Some Linux window managers reserve Alt-click.
- Under Settings, choose **Place sidebar on the right**. The floating sidebar follows the selected edge. Back and forward gestures depend on WebKitGTK and device support.

## 0.6.0 privacy preview

Open **Privacy and windows** from the menu to see the current mode, filter status and session counters. Kaze requires no account. Websites can still require sign-in. These modes do not hide your IP or bypass access controls.

| Launch | Behavior |
| --- | --- |
| `./kaze` | Uses Guest unless an existing Standard session file is present. |
| `./kaze --guest` or `--private` | Temporary cookies, tabs and library. No profile extensions. |
| `./kaze --ghost` | Guest plus WebGL disabled, permission requests denied, and HTTP navigation restrictions. |
| `./kaze --standard` | Saves the profile. Once a session is saved, later unflagged launches use Standard. |

Guest and Ghost share site data between tabs within one workspace. Close the window to discard the session. Downloads remain on disk, as can the shared compiled filter list. All modes request third-party cookie blocking and use WebKit tracking prevention.

Temporary windows remove UTM, fbclid, gclid and msclkid parameters on browser-initiated loads. Common signature and login keys skip cleanup. In-page requests may still include tracking parameters. The optional prompt control targets Google One Tap frames and visible English reject buttons in supported OneTrust and Cookiebot banners. Turn it off and reload if a site misbehaves.

Ghost upgrades typed HTTP addresses to HTTPS and refuses insecure navigation events outside localhost, 127.0.0.1 and ::1. This does not cover every subresource. Some sites need permissions or WebGL and may work better in Guest. The dashboard reports filter status, not per-request ad counts.

## Browsing

### 0.5.0 memory controls

Open **Settings** with Ctrl+, and set **Maximum live tabs** to 2 for a small working set. Zero is unlimited. When over the target, Kaze unloads the oldest eligible background tab first. Pinned, loading, audible and visible pages are protected, so this is a soft limit. A sleeping tab keeps its URL and reloads on selection. Save forms and edits before enabling this feature.

The home screen releases the decoded wallpaper after 1.5 seconds without repainting. The original artwork stays embedded in the executable. Background checks run when a background page exists and a sleep policy is active.

A dimmed tab with a moon icon loads when selected. For the smallest working set choose **1** under Maximum live tabs. Choose **2** if you often switch back and forth. Leave the immediate Memory Saver option off when using the limit so pinned and audible tabs stay protected.

### Navigation

Use the sidebar picker or Ctrl+1, Ctrl+2 and Ctrl+3 for Personal, Work and Development. Each has its own tab list. WebKit website data is isolated by workspace. History and bookmarks are shared.

With two websites open in a workspace, press Ctrl+Shift+S to pair the current site with the next website. Click a pane to focus it. Repeat the shortcut to leave split view. Selecting an unrelated tab also ends the split.

Ctrl+, opens Settings. Choose a theme, reduce motion, change blocking globally or allow ads on the current hostname. Reload pages after changing filters. Regular windows display favicons for loaded pages when available. Private windows use local fallback icons.

Timed sleep defaults to off. Choose a delay in minutes to unload inactive tabs. Kaze checks every 30 seconds and skips pinned, loading, audible and visible pages. Unsaved forms and paused media can be lost. The separate Memory Saver command is immediate and keeps both visible panes awake.

Kaze uses the system graphics defaults for video playback. No launch flags are required. Use the tab limit and idle timer to reduce background memory use.

Type an HTTP(S) address or submit a Google search. Address completion uses local history and bookmarks. Open the top-right menu for the library, downloads, extensions, private windows and memory controls.

| Keys | Action |
| --- | --- |
| Ctrl+L / Ctrl+T / Ctrl+W | Edit address / open centered launcher / close tab |
| Ctrl+S | Collapse or expand the sidebar |
| Ctrl+Alt+S | Auto-hide both bars. Hover at the sidebar or top edge to reveal them |
| Ctrl+Tab / Ctrl+Shift+Tab | Next / previous tab |
| Ctrl+Shift+T | Reopen a closed URL |
| Alt+Left / Alt+Right / Ctrl+R | Back / forward / reload |
| Ctrl+D / Ctrl+Shift+O | Toggle bookmark / manage bookmarks |
| Ctrl+Y / Ctrl+J | History / downloads |
| Ctrl+F / Esc | Find in page / dismiss |
| Ctrl+plus / Ctrl+minus / Ctrl+0 | Zoom in / out / reset |
| Ctrl+Shift+N / Ctrl+Q | New private window / quit this window |

**Background tabs.** Restored and command-line tabs load when selected. Use the menu to pin a tab at the top of the sidebar. Memory saver unloads eligible background pages immediately and again each time you switch. Save your work first. Unloaded pages reopen from their URLs and can lose forms, media, scroll position and navigation history. Closing the browser saves tab addresses, titles, active position and pins. It does not save in-page state.

**New tabs** open from Ctrl+T or the plus button. The launcher highlights the first local suggestion. Use ↑ and ↓ to browse results, Enter to open the selection, or Escape to cancel. Type a URL or search to open it in a new tab. Tab switches to commands, including New blank tab for the Fuji home page. Drag the sidebar divider to resize it.

**Block ads and trackers** combines the original WebKit filters with EasyList and uAssets subsets. See [filter sources, license and limitations](BLOCKING.md).

**Extensions** accepts local unpacked Manifest V2/V3 folders containing HTTP(S) content scripts or CSS. Select Load unpacked, review the requested sites, and approve only code you trust. Scripts can read and change those pages. Test with the included sample-extension folder and reload https://example.org/ to see a green heading with a checkmark. Reload pages after enabling, disabling or removing an extension. The manager stores a snapshot. To update it, remove and import again. Scripts run in isolated worlds. Scripts can read runtime.id and use runtime.getManifest(), i18n.getUILanguage() and i18n.getMessage(). This subset has no Chrome Web Store installation, background workers, toolbar popups or native messaging. Document idle runs at document end.

**Storage** keeps the existing `SearchLite` profile under the XDG data and cache folders. Only one regular profile window can run at a time. Regular browsing saves cookies, website data, settings, bookmarks and up to 1,000 history entries. Private windows use separate ephemeral contexts, a temporary in-memory library, no saved session, and no extensions. Downloaded files remain on disk. The download list lasts until exit.

## Build and tests

The tab and navigation logic in browser.rt targets [Rattle's Rust dialect](https://github.com/anthropics/rattle/tree/main/rattle/tests/dialect). The C adapter binds GTK and WebKit. The included binary was built with rustc 1.99.1 after removing the dialect directive. It has not been compiled or formally verified by the Rattle toolchain.

* Run `./build.sh` with a Rust 2024 compiler, cc, xxd, pkg-config and development headers for the runtime libraries. This runs address tests before building the optimized executable. With rustup and no default version use `RUSTUP_TOOLCHAIN=1.99.1 ./build.sh` if installed.
* Run `./test.sh` on a graphical display with the same build dependencies and Python 3 for the local HTTP fixture. It uses temporary profiles and disables GStreamer plug-in discovery for this non-media test.
* The experimental `RATTLE_ROOT=/path/to/rattle/rattle ./build-rattle.sh` stages a Bazel package inside a [bootstrapped Rattle checkout](https://github.com/anthropics/rattle/tree/main/rattle). This untested target requests an unproved build and may need dialect or linker adjustments. It follows upstream revision 3237c1496bb7566637d2bacf51c67d8c984d4e56.
* Run `python3 bench.py --runs 3` on Linux with a graphical display to measure summed process-tree PSS for the idle private home page and one local page with four deferred URLs. The benchmark reports MiB after eight and four seconds respectively. Use `--baseline /usr/bin/kaze-browser --runs 2` to compare a previous build in alternating order with fresh profiles. Use `--compare` in the full checkout to include the Python prototype.
* Run `python3 bench.py --live` to compare five visited local pages with the default profile, no limit, a limit of two and a limit of one. Add `--defaults-only --baseline /usr/bin/kaze-browser --runs 2` to compare fresh profiles against an installed version. It compiles a temporary GTK helper to send Ctrl+Tab to the executable in isolated profiles and samples PSS five seconds after the fifth page loads. This requires a C compiler, pkg-config and GTK 3 headers.
