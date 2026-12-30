# Kaze content blocking

## YouTube

Kaze checks new metadata once per batch of page changes. It skips duplicate scans of nested cards and uses one check for ad markers in JSON. When a list refresh is in progress, new pages use the current compiled filter until the replacement is ready. The first page still waits for the initial filter.

Run `node test-youtube.cjs` for the offline player, feed, badge, Fetch and XHR fixtures. Run `./test.sh` for the WebKit integration suite. Live playback without a visible ad cannot establish whether YouTube offered one.

The player filter runs at document start on supported YouTube hosts. It removes known ad fields from initial player data, nested and serialized player responses, subsequent Fetch and XMLHttpRequest responses, and Shorts responses. It follows only recognized player fields to a limited depth. Kaze removes known sponsored entries from feed and search data, including continued results. WebKit hides cards with ad markers or an English Sponsored or Ad badge in the metadata. Matching skips video titles. Other languages and new layouts can still show ads. The filter does not click buttons or change playback speed, position or volume. Ads encoded into video streams or delivered through unknown formats can still appear. Reload the tab after changing the blocking setting or a host exception.

## uBlock Origin filter data

Kaze 1.0.1 ships a native WebKit conversion of [uAssets](https://github.com/uBlockOrigin/uAssets/tree/7d83b49fb0ffd6c6524a18a162c4b7b7318fc935/filters) by the uBlock Origin contributors. The adapted source list `uassets.txt` and its generated `uassets.json.gz` are distributed under [GPLv3](COPYING-uAssets). The application embeds the compressed data and uses the same on/off control and host exceptions as its other WebKit filters.

The snapshot contains 510 domain blocks limited to third-party requests and 2,080 simple CSS class or ID selectors for 1,369 sites. The converter skips conditional sections, excludes matching exception targets conservatively and groups selectors by host. It does not run Firefox extension code or import dynamic rules, procedural selectors, scriptlets, or arbitrary list options. Kaze's YouTube player filter remains separate. Some ads may still appear.

To reproduce the compiled data, run `python3 uassets.py` before building. To regenerate the adapted source, check out uAssets at the revision in `uassets.py` and run `python3 uassets.py /path/to/uAssets/filters`. Review the changes, rebuild and run `./test.sh`. This data ships with browser updates. The optional EasyList timer leaves it intact.

The bundled domains.json.gz is adapted from [EasyList by the EasyList authors](https://github.com/easylist/easylist/blob/master/easylist/easylist_adservers.txt) under [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/). The adapted list retains this license. Kaze selects simple domain rules matching the terms below, limits them to third-party requests and anchors HTTP(S) host boundaries.

[Brave adblock-rust](https://github.com/brave/adblock-rust) 0.14.0 converts the selected list at build time. WebKitGTK applies the result alongside the original Kaze rules. The snapshot does not update automatically. Brave Shields features such as scriptlets and fingerprinting protection are outside this integration.

## Optional weekly updates

With Python 3.8 or later, run `./kaze-update-filters` from the extracted archive or `kaze-browser-update-filters` for the Arch package to fetch the current EasyList ad server file directly from GitHub over HTTPS. This request reveals your IP address to GitHub. The updater sends no browsing history. It replaces the EasyList portion only. YouTube player filtering and built-in rules ship with Kaze releases.

Kaze 1.1 watches for local list changes while the blocker is active. It keeps the current rules in place until WebKit compiles a replacement. Reload existing pages to apply the new rules. On filesystems without file notifications, restart Kaze. The browser itself makes no automatic list downloads. The optional weekly timer retries failed checks at 30-minute intervals, up to three attempts in six hours. Unchanged lists are left in place.

To schedule weekly checks with systemd, install the following files for your user account and enable the timer.

```sh
install -Dm755 kaze-update-filters "$HOME/.local/bin/kaze-update-filters"
install -Dm644 kaze-filters.service "$HOME/.config/systemd/user/kaze-filters.service"
install -Dm644 kaze-filters.timer "$HOME/.config/systemd/user/kaze-filters.timer"
systemctl --user daemon-reload
systemctl --user enable --now kaze-filters.timer
```

The updater accepts simple domain blocks, validates the download size and domain count, then atomically saves a sorted list in `${XDG_DATA_HOME:-$HOME/.local/share}/Kaze/easylist.hosts`. The local SHA-256 digest detects corruption and identifies the WebKit filter cache. Source authenticity relies on HTTPS. Kaze validates the domain names again and creates third-party block rules locally. A rejected download leaves the previous file in place. Invalid local data or a WebKit compilation failure falls back to the bundled snapshot.

To stop weekly checks, run `systemctl --user disable --now kaze-filters.timer`. To return to the bundled snapshot, move `easylist.hosts` out of that folder and restart Kaze.

## Rebuilding the bundled snapshot

To refresh the snapshot from this directory with Cargo and ripgrep installed, run in Bash and inspect the new file before replacing the bundled copy.

```bash
set -o pipefail
curl -fsSL https://raw.githubusercontent.com/easylist/easylist/master/easylist/easylist_adservers.txt |
  rg 'ads|advert|banner|click|promo|track|pixel|affiliat|popunder|adserver|adtech|adnetwork|admarket|admedia|adserv|adzone|adexchange|adtraffic|adpush|adview|adblock|adroll|admanager|adlink|rtb|popads|admonet|adunit|adpartner|adware|bidding|adspace|adcast|smartad|adbox|adfeed|adclick' |
  cargo run --locked --manifest-path blockgen/Cargo.toml |
  gzip -n -9 > domains.new.gz
```

Run ./build.sh and ./test.sh after replacing the snapshot. The test substitutes a local host for one domain to exercise blocking without contacting an ad server.
