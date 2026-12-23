# Kaze content blocking

The bundled domains.json.gz is adapted from [EasyList by the EasyList authors](https://github.com/easylist/easylist/blob/master/easylist/easylist_adservers.txt) under [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/). The adapted list retains this license. Kaze selects simple domain rules matching the terms below, limits them to third-party requests and anchors HTTP(S) host boundaries.

[Brave adblock-rust](https://github.com/brave/adblock-rust) 0.14.0 converts the selected list at build time. WebKitGTK applies the result alongside the original Kaze rules. The snapshot does not update automatically. Brave Shields features such as scriptlets and fingerprinting protection are outside this integration.

To refresh the snapshot from this directory with Cargo and ripgrep installed, run in Bash and inspect the new file before replacing the bundled copy.

```bash
set -o pipefail
curl -fsSL https://raw.githubusercontent.com/easylist/easylist/master/easylist/easylist_adservers.txt |
  rg 'ads|advert|banner|click|promo|track|pixel|affiliat|popunder|adserver|adtech|adnetwork|admarket|admedia|adserv|adzone|adexchange|adtraffic|adpush|adview|adblock|adroll|admanager|adlink|rtb|popads|admonet|adunit|adpartner|adware|bidding|adspace|adcast|smartad|adbox|adfeed|adclick' |
  cargo run --locked --manifest-path blockgen/Cargo.toml |
  gzip -n -9 > domains.new.gz
```

Run ./build.sh and ./test.sh after replacing the snapshot. The test substitutes a local host for one domain to exercise blocking without contacting an ad server.
