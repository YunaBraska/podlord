#!/bin/sh
set -eu

if [ "$#" -ne 3 ]; then
    printf 'Usage: %s <release-version> <linux-release-archive> <new-snap-project-directory>\n' "$0" >&2
    exit 2
fi
version=$1
archive=$2
output=$3
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
asset=$(basename -- "$archive")
case "$asset" in
    podlord-native-linux-x64.tar.gz|podlord-native-linux-arm64.tar.gz) ;;
    *) printf 'Unsupported PodLord release asset: %s\n' "$asset" >&2; exit 2 ;;
esac
case "$version" in *[!0-9.]*) exit 2 ;; esac
if ! printf '%s\n' "$version" | grep -Ex '[0-9]{4}\.([1-9]|1[0-2])\.([1-9]|[12][0-9]|3[01])' >/dev/null; then
    printf 'Invalid stable release version: %s\n' "$version" >&2
    exit 2
fi
(
    cd -- "$(dirname -- "$archive")"
    awk -v asset="$asset" '$2 == asset { line=$0; found++ } END { if (found != 1) exit 1; print line }' SHA256SUMS |
        sha256sum --strict --check
)
mkdir -- "$output"
mkdir -p -- "$output/package" "$output/snap/gui"
tar -tzf "$archive" | awk '$0 !~ /^podlord\// || $0 ~ /(^|\/)\.\.(\/|$)/ { bad=1 } END { exit bad || !NR }'
tar -xzf "$archive" --no-same-owner -C "$output/package"
test -x "$output/package/podlord/bin/podlord-native"
# The standalone archive is user-private. Snapd mounts an immutable public tree.
chmod -R u=rwX,go=rX "$output/package/podlord"
printf '%s\n' "$version" > "$output/package/version"
install -Dm755 "$root/snap/snap-desktop" "$output/package/bin/snap-desktop"
install -m 644 "$root/snap/snapcraft.yaml" "$output/snap/snapcraft.yaml"
install -m 644 "$root/snap/podlord.desktop" "$output/snap/gui/podlord.desktop"
install -m 644 "$root/native/assets/brand/Icons/podlord-icon-512.png" "$output/snap/gui/icon.png"
