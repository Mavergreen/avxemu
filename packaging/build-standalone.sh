#!/bin/sh
# platform: host-agnostic -- shipyard's stage_standalone.sh and check-standalone-archive.sh run on any host
#   usage: build-standalone.sh BUILD-DIR VERSION OUT-DIR
#          The standalone archive, the release's primary form: OUT-DIR/avxemu-VERSION-macos-x86_64.tar.gz,
#          whose path it prints. It holds libavxemu.dylib (byte for byte as built and tested) under lib
#          and AVXEmu's LICENSE and the README under share/doc/avxemu. Unpacked anywhere, the dylib
#          loads from there by its @rpath install name. build-pkg.sh derives the pkg from it.
#          BUILD-DIR's updater is checked, not archived: only the pkg carries the updater.
set -eu
U="usage: build-standalone.sh BUILD-DIR VERSION OUT-DIR"
[ $# -eq 3 ] || { echo "$U" >&2; exit 2; }
B=$1
V=$2
OUTDIR=$3
REPO=$(cd "$(dirname "$0")/.." && pwd)
# spec: shipyard scripts/source-date-epoch.sh -- the archive's mtime is this repo's commit time
export MAVERICKS_ROOT="${MAVERICKS_ROOT:-$REPO}"
die() { echo "build-standalone: $*" >&2; exit 1; }
. "$REPO/build/msc.sh"
[ -f "$B/libavxemu.dylib" ] || die "no $B/libavxemu.dylib"
[ -d "$B/avxemu-updater.app" ] || die "no updater; configure with -DAVXEMU_BUILD_UPDATER=ON"
# platform: without it, cp on a Mac carries AppleDouble ._ files and extended attributes into the payload
COPYFILE_DISABLE=1; export COPYFILE_DISABLE
work=$(mktemp -d "${TMPDIR:-/tmp}/avxemu-standalone.XXXXXX")
trap 'rm -rf "$work"' EXIT
ROOT=$work/root
T=$ROOT/usr/local/mavergreen/avxemu
install -d "$T/lib" "$T/share/doc/avxemu"
cp -p "$B/libavxemu.dylib" "$T/lib/libavxemu.dylib"
cp "$REPO/LICENSE" "$REPO/README.md" "$T/share/doc/avxemu/"
find "$ROOT" -name '._*' -delete
mkdir -p "$OUTDIR"
rm -f "$OUTDIR"/avxemu-*-macos-*.tar.gz
OUT=$OUTDIR/avxemu-$V-macos-x86_64.tar.gz
sh "$SHIPYARD_SCRIPTS/stage_standalone.sh" "$ROOT" avxemu "$V" x86_64 "$OUT" >&2
sh "$SHIPYARD_SCRIPTS/check-standalone-archive.sh" --repo "$REPO" "$OUT" >&2 || { rm -f "$OUT"; die "check-standalone-archive.sh refused $OUT"; }
echo "$OUT"
