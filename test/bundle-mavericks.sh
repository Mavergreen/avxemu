#!/bin/sh
# platform: host-agnostic -- transports the cross build and installed Shipyard to a 10.9 guest
# usage: bundle-mavericks.sh BUILD OUT-DIR
# platform: generated CTest files use absolute paths; preserve them across hosts.
set -eu
B=$(cd "${1:?build directory}" && pwd)
OUT=${2:?output directory}
REPO=$(cd "$(dirname "$0")/.." && pwd)
SHIPYARD=/usr/local/mavergreen/shipyard
CMAKE=/usr/local/mavergreen/cmake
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
# platform: the guest runs the cmake product's own ctest. A Mac build host has it installed; a Linux
#           host has only its own cmake, so the product's pkg at shipyard's pin supplies the payload.
if [ "$(uname -s)" = Darwin ] && [ -x "$CMAKE/bin/ctest" ]; then
  cp -R "$CMAKE" "$stage/root/usr/local/mavergreen/"
else
  : "${SHIPYARD_SCRIPTS:?SHIPYARD_SCRIPTS is not set (install@v1 exports it)}"
  pin=$(tr -d '[:space:]' < "$SHIPYARD_SCRIPTS/../components/cmake/version")
  pkg=$(sh "$SHIPYARD_SCRIPTS/fetch-release-pkg.sh" cmake "$pin" "cmake-$pin.pkg" "$stage")
  sh "$SHIPYARD_SCRIPTS/pkg_read.sh" payload "$pkg" dev.mavergreen.cmake "$stage/root"
  [ -x "$stage/root/usr/local/mavergreen/cmake/bin/ctest" ] || { echo "bundle-mavericks: cmake-$pin.pkg has no bin/ctest" >&2; exit 1; }
  rm -f "$pkg"
fi
printf '%s\n' "$REPO" > "$OUT/source-path"
printf '%s\n' "$B" > "$OUT/build-path"
printf '%s\n' "${TMPDIR:-/tmp}" > "$OUT/tmp-path"
tar -czf "$OUT/root.tar.gz" -C "$stage/root" .
