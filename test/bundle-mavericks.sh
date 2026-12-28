#!/bin/sh
# platform: host-agnostic -- transports the cross build and installed Shipyard to a 10.9 guest
# usage: bundle-mavericks.sh BUILD OUT-DIR
# platform: generated CTest files use absolute paths; preserve them across hosts.
set -eu
B=$(cd "${1:?build directory}" && pwd)
OUT=${2:?output directory}
REPO=$(cd "$(dirname "$0")/.." && pwd)
SHIPYARD=/usr/local/mavergreen/shipyard
[ -x "$SHIPYARD/bin/shipyard-ctest" ]
[ -f "$B/CTestTestfile.cmake" ]
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
stage=$(mktemp -d "${TMPDIR:-/tmp}/avxemu-vm.XXXXXX")
trap 'rm -rf "$stage"' EXIT
export COPYFILE_DISABLE=1
mkdir -p "$stage/root$REPO" "$stage/root$B" "$stage/root/usr/local/mavergreen"
# spec: DEVELOPING.md "Mavericks CI" -- transport committed source and the generated registry.
git -C "$REPO" archive --output="$stage/source.tar" HEAD
tar -xf "$stage/source.tar" -C "$stage/root$REPO"
cp -R "$B/." "$stage/root$B/"
rm -rf "$stage/root$B/dist" "$stage/root$B/Testing"
# platform: install@v1 installs Shipyard launchers and the separate universal cmake product;
#           transporting only Shipyard leaves the launchers with no CTest executable.
cp -R "$SHIPYARD" "$stage/root/usr/local/mavergreen/"
# platform: CMake's standalone archive carries its OpenSSL and CA certificate
#           dependencies under deps/. The installed pkg carries links to separate
#           products, which are absent from this fresh guest's test bundle.
: "${SHIPYARD_SCRIPTS:?SHIPYARD_SCRIPTS is not set (install@v1 exports it)}"
pin=$(tr -d '[:space:]' < "$SHIPYARD_SCRIPTS/../components/cmake/version")
sh "$SHIPYARD_SCRIPTS/fetch_product_tar.sh" --platform macos-universal \
  cmake "$pin" "$stage/root/usr/local/mavergreen/cmake" >/dev/null
for f in bin/ctest deps/openssl35/lib/libssl.3.dylib \
         deps/openssl35/lib/libcrypto.3.dylib; do
  [ -f "$stage/root/usr/local/mavergreen/cmake/$f" ] || {
    echo "bundle-mavericks: pinned CMake archive lacks $f" >&2; exit 1;
  }
done
printf '%s\n' "$REPO" > "$OUT/source-path"
printf '%s\n' "$B" > "$OUT/build-path"
printf '%s\n' "${TMPDIR:-/tmp}" > "$OUT/tmp-path"
tar -czf "$OUT/root.tar.gz" -C "$stage/root" .
