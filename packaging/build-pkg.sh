#!/bin/sh
# platform: host-agnostic -- shipyard's stage_pkg_from_archive.sh, stage_product.sh, build_component_pkg.sh and set_install_floor.sh run on any host
#   usage: build-pkg.sh BUILD-DIR VERSION OUT.pkg STANDALONE-ARCHIVE
#          The pkg is derived from the standalone archive build-standalone.sh made for VERSION:
#          shipyard's stage_pkg_from_archive.sh checks it and stages its tree (the dylib, the
#          LICENSE and the README) under /usr/local/mavergreen/avxemu. With the manifest and the
#          updater it is wrapped in a 10.9.5-floored product archive.
set -eu
U="usage: build-pkg.sh BUILD-DIR VERSION OUT.pkg STANDALONE-ARCHIVE"
[ $# -eq 4 ] || { echo "$U" >&2; exit 2; }
B=$1
V=$2
OUT=$3
SA=$4
REPO=$(cd "$(dirname "$0")/.." && pwd)
# spec: shipyard scripts/source-date-epoch.sh -- the pkg's mtime is this repo's commit time, wherever the script is run from
export MAVERICKS_ROOT="${MAVERICKS_ROOT:-$REPO}"
. "$REPO/build/msc.sh"
SHIPYARD=$SHIPYARD_SCRIPTS
[ -f "$B/libavxemu.dylib" ] || { echo "build-pkg: no $B/libavxemu.dylib" >&2; exit 1; }
[ -d "$B/avxemu-updater.app" ] || { echo "build-pkg: no updater; configure with -DAVXEMU_BUILD_UPDATER=ON" >&2; exit 1; }
[ "${SA##*/}" = "avxemu-$V-macos-x86_64.tar.gz" ] || { echo "build-pkg: $SA is not avxemu-$V-macos-x86_64.tar.gz" >&2; exit 1; }
[ -f "$SA" ] || { echo "build-pkg: no standalone archive at $SA" >&2; exit 1; }
work=$(mktemp -d "${TMPDIR:-/tmp}/avxemu-pkg.XXXXXX")
trap 'rm -rf "$work"' EXIT
ROOT=$work/root
mkdir -p "$ROOT"
sh "$SHIPYARD/stage_pkg_from_archive.sh" --repo "$REPO" "$SA" "$REPO/packaging/avxemu.standalone-bundled" "$ROOT" >&2
find "$ROOT" -name '._*' -delete
sh "$SHIPYARD/stage_product.sh" --stage "$ROOT" --product avxemu --name AVXEmu --version "$V" \
  --scripts-out "$work/scripts" --updater-app "$B/avxemu-updater.app"
sh "$SHIPYARD/build_component_pkg.sh" --root "$ROOT" --identifier dev.mavergreen.avxemu \
  --version "$V" --install-location / --scripts "$work/scripts" --out "$work/avxemu-component.pkg" >&2
mkdir -p "$(dirname "$OUT")"
sh "$SHIPYARD/set_install_floor.sh" --identifier dev.mavergreen.avxemu --title AVXEmu \
  --component "$work/avxemu-component.pkg" --out "$OUT" --require-scripts --host-arch x86_64 >&2
echo "built $OUT"
