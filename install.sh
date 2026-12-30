#!/usr/bin/env bash
set -euo pipefail
umask 077

# Parse the entire function before starting installation, including when piped.
main() {
    [[ $(uname -m) == x86_64 ]] || { echo 'Kaze requires x86_64.' >&2; exit 1; }
    for tool in pacman pacman-conf pacman-key sudo curl gpg gpgv python3 vercmp; do
        command -v "$tool" >/dev/null || { echo "Missing dependency: $tool" >&2; exit 1; }
    done
    key=8AFC43C8A47B2309D1D22C8DCF995FC5B20F1361
    url=https://5aranx.github.io/kaze-browser/arch
    tmp=$(mktemp -d)
    trap 'rm -rf -- "$tmp"' EXIT
    repo=5aranx/kaze-browser
    curl -fsSLo "$tmp/key" "https://raw.githubusercontent.com/$repo/gh-pages/arch/kaze.asc"
    gpg --homedir "$tmp" --batch --dearmor -o "$tmp/key.gpg" "$tmp/key"
    actual=$(gpg --homedir "$tmp" --batch --with-colons --show-keys "$tmp/key" |
        awk -F: '$1=="pub"{primary=1} $1=="fpr" && primary{print $10;primary=0}')
    [[ $actual == "$key" ]] || { echo 'Unexpected repository key' >&2; exit 1; }
    # Resolve one stable release, then pin both downloads to that tag.
    curl -fsSL --retry 2 -o "$tmp/latest.json" "https://api.github.com/repos/$repo/releases/latest"
    file=$(python3 - "$tmp/latest.json" <<'PYTHON'
import json, re, sys
with open(sys.argv[1]) as stream:
    release = json.load(stream)
tag = release["tag_name"]
if release["draft"] or release["prerelease"] or not re.fullmatch(r"v[0-9]+(?:[.][0-9]+)+", tag):
    sys.exit("Expected a stable Kaze release")
names = {asset["name"] for asset in release["assets"] if asset["state"] == "uploaded"}
pattern = r"kaze-browser-bin-" + re.escape(tag[1:]) + r"-[0-9]+(?:[.][0-9]+)?-x86_64[.]pkg[.]tar[.]zst"
packages = [name for name in names if re.fullmatch(pattern, name)]
if len(packages) != 1 or packages[0] + ".sig" not in names:
    sys.exit("Latest release needs one signed x86_64 Arch package")
print(packages[0])
PYTHON
    )
    version=${file#kaze-browser-bin-}
    version=${version%-x86_64.pkg.tar.zst}
    base="https://github.com/$repo/releases/download/v${version%-*}"
    pkg="$tmp/$file"
    curl -fsSL --retry 2 -o "$pkg" "$base/$file"
    curl -fsSL --retry 2 -o "$pkg.sig" "$base/$file.sig"
    gpgv --keyring "$tmp/key.gpg" "$pkg.sig" "$pkg"
    [[ $(pacman -Qp "$pkg") == "kaze-browser-bin $version" ]] ||
        { echo 'Package identity does not match the GitHub release.' >&2; exit 1; }
    echo "Verified latest GitHub release: kaze-browser-bin $version"
    if installed=$(pacman -Q kaze-browser-bin 2>/dev/null); then
        if (( $(vercmp "${installed##* }" "$version") > 0 )); then
            echo "Keeping newer installed package: $installed"
            exit 0
        fi
    fi
    printf '\n[kaze]\nSigLevel = Required TrustedOnly\nServer = %s/$arch\n' "$url" > "$tmp/repo"
    if pacman-conf --repo-list | grep -Fxq kaze; then
        [[ $(pacman-conf -r kaze SigLevel) == $'PackageRequired\nPackageTrustedOnly\nDatabaseRequired\nDatabaseTrustedOnly' ]] ||
            { echo 'Kaze requires trusted package and database signatures.' >&2; exit 1; }
        [[ $(pacman-conf -r kaze Server) == "$url/x86_64" ]] ||
            { echo 'Existing kaze repository has a different URL.' >&2; exit 1; }
    else
        cat /etc/pacman.conf "$tmp/repo" > "$tmp/config"
        pacman-conf --config "$tmp/config" -r kaze Server | grep -Fx "$url/x86_64"
    fi
    [[ ${1:-} != --check ]] || exit 0
    [[ -t 0 ]] || { echo 'Run from an interactive terminal.' >&2; exit 1; }
    echo "This will trust Kaze signing key $key and enable the Kaze repository."
    sudo pacman-key --add "$tmp/key"
    sudo pacman-key --lsign-key "$key"
    if ! pacman-conf --repo-list | grep -Fxq kaze; then
        sudo cp -a /etc/pacman.conf "/etc/pacman.conf.before-kaze-$(date +%s)"
        sudo tee -a /etc/pacman.conf < "$tmp/repo" >/dev/null
    fi
    sudo pacman -U --needed "$pkg"
}
if [[ ${1:-} == --check ]]; then
    main "$@"
else
    main "$@" </dev/tty
fi
