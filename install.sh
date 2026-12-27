#!/usr/bin/env bash
set -euo pipefail
umask 077

# Parse the entire function before starting installation, including when piped.
main() {
    [[ $(uname -m) == x86_64 ]] || { echo 'Kaze requires x86_64.' >&2; exit 1; }
    for tool in pacman pacman-conf pacman-key sudo curl gpg gpgv bsdtar; do
        command -v "$tool" >/dev/null || { echo "Missing dependency: $tool" >&2; exit 1; }
    done
    key=8AFC43C8A47B2309D1D22C8DCF995FC5B20F1361
    url=https://5aranx.github.io/kaze-browser/arch
    tmp=$(mktemp -d)
    trap 'rm -rf -- "$tmp"' EXIT
    curl -fsSLo "$tmp/key" "$url/kaze.asc"
    gpg --homedir "$tmp" --batch --dearmor -o "$tmp/key.gpg" "$tmp/key"
    actual=$(gpg --homedir "$tmp" --batch --with-colons --show-keys "$tmp/key" |
        awk -F: '$1=="pub"{primary=1} $1=="fpr" && primary{print $10;primary=0}')
    [[ $actual == "$key" ]] || { echo 'Unexpected repository key' >&2; exit 1; }
    curl -fsSLo "$tmp/db" "$url/x86_64/kaze.db"
    curl -fsSLo "$tmp/db.sig" "$url/x86_64/kaze.db.sig"
    gpgv --keyring "$tmp/key.gpg" "$tmp/db.sig" "$tmp/db"
    bsdtar -tf "$tmp/db" | grep -E '^kaze-browser-bin-.+/desc$'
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
    printf '[options]\nArchitecture = auto\n' > "$tmp/kaze-only.conf"
    cat "$tmp/repo" >> "$tmp/kaze-only.conf"
    [[ $(pacman-conf --config "$tmp/kaze-only.conf" --repo-list) == kaze ]]
    [[ ${1:-} != --check ]] || exit 0
    [[ -t 0 ]] || { echo 'Run from an interactive terminal.' >&2; exit 1; }
    echo "This will trust Kaze signing key $key and enable the Kaze repository."
    sudo pacman-key --add "$tmp/key"
    sudo pacman-key --lsign-key "$key"
    if ! pacman-conf --repo-list | grep -Fxq kaze; then
        sudo cp -a /etc/pacman.conf "/etc/pacman.conf.before-kaze-$(date +%s)"
        sudo tee -a /etc/pacman.conf < "$tmp/repo" >/dev/null
    fi
    sudo pacman --config "$tmp/kaze-only.conf" -Sy
    sudo pacman -S --needed kaze/kaze-browser-bin
}
if [[ ${1:-} == --check ]]; then
    main "$@"
else
    main "$@" </dev/tty
fi
