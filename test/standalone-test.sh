#!/bin/sh
# platform: host-agnostic -- shipyard's stage_standalone.sh, check-standalone-archive.sh and pkg scripts run on any host
#   usage: sh test/standalone-test.sh
#          build-standalone.sh makes avxemu-VERSION-macos-x86_64.tar.gz from a stand-in dylib and updater;
#          it holds lib/libavxemu.dylib and share/doc/avxemu/{LICENSE,README.md} and no manifest;
#          build-pkg.sh, given that archive, installs the files it always installed.
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/build/msc.sh"
# platform: the 10.9 VM runs a copy of the repo with no git history, so source-date-epoch.sh has no commit time to take; any fixed time serves
SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1700000000}"; export SOURCE_DATE_EPOCH
T="$(mktemp -d "${TMPDIR:-/tmp}/avxemu-standalone.XXXXXX")"; trap 'rm -rf "$T"' EXIT INT TERM
fail() { echo "FAIL: $1" >&2; exit 1; }
eq() { [ "$1" = "$2" ] || fail "$3 (want: $1; got: $2)"; }
B="$T/build"
mkdir -p "$B/avxemu-updater.app/Contents/MacOS" "$T/dist"
# platform: a stand-in, not a host Mach-O: a modern host's binaries fail the archive's 10.9 pin
printf 'not a dylib\n' > "$B/libavxemu.dylib"; chmod 755 "$B/libavxemu.dylib"
printf '#!/bin/sh\n' > "$B/avxemu-updater.app/Contents/MacOS/avxemu-updater"; chmod +x "$B/avxemu-updater.app/Contents/MacOS/avxemu-updater"
cat > "$B/avxemu-updater.app/Contents/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>$(sh "$SHIPYARD_SCRIPTS/product-name.sh" updater-bundle-id avxemu)</string>
<key>SUFeedURL</key><string>$(sh "$SHIPYARD_SCRIPTS/product-name.sh" feed avxemu)</string>
<key>CFBundleExecutable</key><string>avxemu-updater</string>
<key>CFBundlePackageType</key><string>APPL</string>
</dict></plist>
PL
V=20261209.1
SA="$(sh "$ROOT/packaging/build-standalone.sh" "$B" "$V" "$T/dist" 2>"$T/sa-err")" || { cat "$T/sa-err" >&2; fail "build-standalone.sh failed"; }
eq "$T/dist/avxemu-$V-macos-x86_64.tar.gz" "$SA" "build-standalone.sh prints the archive's path"
[ -f "$SA" ] || fail "the archive exists"
tar tzf "$SA" | sed 's|/$||' | LC_ALL=C sort > "$T/members"
for m in lib/libavxemu.dylib share/doc/avxemu/LICENSE share/doc/avxemu/README.md; do
  eq 1 "$(grep -c "^avxemu-$V/$m\$" "$T/members")" "the archive holds $m"
done
eq 0 "$(grep -c 'mavergreen\.plist' "$T/members")" "the archive has no manifest"
eq 0 "$(grep -c 'updater' "$T/members")" "the archive has no updater"

PKG="$T/dist/avxemu-$V.pkg"
sh "$ROOT/packaging/build-pkg.sh" "$B" "$V" "$PKG" "$SA" >/dev/null 2>"$T/pkg-err" || { cat "$T/pkg-err" >&2; fail "build-pkg.sh failed"; }
[ -f "$PKG" ] || fail "build-pkg.sh makes the pkg"
# spec: shipyard scripts/pkg_read.sh list -- MODE 100xxx is a regular file; directories and the updater (Library/...) are not in the pkg's avxemu tree
sh "$SHIPYARD_SCRIPTS/pkg_read.sh" list "$PKG" dev.mavergreen.avxemu | awk -F'\t' '$2 ~ /^100/ {print $1}' | grep '^\./usr/local/mavergreen/avxemu/' > "$T/list"
eq "./usr/local/mavergreen/avxemu/lib/libavxemu.dylib
./usr/local/mavergreen/avxemu/mavergreen.plist
./usr/local/mavergreen/avxemu/share/doc/avxemu/LICENSE
./usr/local/mavergreen/avxemu/share/doc/avxemu/README.md" "$(cat "$T/list")" "the pkg installs the files it always did"
echo "ok: the archive is built first and the pkg derives from it"
