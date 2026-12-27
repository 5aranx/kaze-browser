#!/usr/bin/env bash
# Run locally with an already verified pacman archive and a gh-pages checkout.
set -euo pipefail
export GNUPGHOME="${GNUPGHOME:-$HOME/.local/share/kaze-signing}"
key=8AFC43C8A47B2309D1D22C8DCF995FC5B20F1361
package=$(realpath "${1:?pass the verified .pkg.tar.zst}")
pages=$(realpath "${2:?pass the gh-pages directory}")
name=$(basename "$package")
[[ $name == kaze-browser-bin-*-x86_64.pkg.tar.zst ]]
[[ $(pacman -Qp "$package") == "kaze-browser-bin "* ]]
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
cp "$package" .
sign() {
    secret-tool lookup application kaze-arch role repository-signing |
        gpg --batch --pinentry-mode loopback --passphrase-fd 0 --local-user "$key" --detach-sign "$1"
    gpg --verify "$1.sig" "$1"
}
sign "$name"
repo-add --include-sigs kaze.db.tar.gz "$name"
gpg --armor --export "$key" > kaze.asc
test -s kaze.asc
for db in kaze.db kaze.files; do
    # Pages needs regular files at the extensionless pacman URLs.
    cp --remove-destination "$db.tar.gz" "$db.tmp"
    mv -f "$db.tmp" "$db"
    sign "$db"
done
install -Dm644 -t "$pages/arch/x86_64" "$name" "$name.sig" kaze.{db,files}{,.sig}
install -Dm644 kaze.asc "$pages/arch/kaze.asc"
