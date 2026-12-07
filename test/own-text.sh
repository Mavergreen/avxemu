#!/bin/sh
# platform: host-agnostic -- Darwin (otool) and Linux (objdump or llvm-objdump)
#   usage: own-text.sh LIBRARY ASM-LIST
#          Fails when LIBRARY's __text holds an instruction avxemu patches or emulates (VEX,
#          including FMA and AVX2; BMI1/BMI2; LZCNT, TZCNT; MOVBE) outside a function that
#          ASM-LIST's objects (avxemu's own assembly, which uses them on purpose) define. An
#          injected emulator that runs such code itself depends on emulating its own image, and
#          whatever the toolchain links in (a compat library's CPU dispatch, say) must not
#          bring any in unnoticed.
set -eu
lib=${1:?usage: own-text.sh LIBRARY ASM-LIST}
asm=${2:?usage: own-text.sh LIBRARY ASM-LIST}
case "$(uname -s)" in
  # platform: guarded macOS-only call -- Darwin case of uname
  Darwin) disassemble() { otool -tV "$1"; }; syms() { nm "$1"; } ;;
  Linux) tool=${OBJDUMP:-objdump}; nmtool=${NM:-nm}
         # platform: llvm-objdump -d reads every section, otool -tV only __text; avxemu scans only
         #           __text (the selftest's code lives outside it), so read only that.
         disassemble() {
           case "$(od -An -tx1 -N4 "$1" | tr -d ' ')" in
             cffaedfe) "$tool" -d --no-show-raw-insn --section=__text "$1" ;;
             *) "$tool" -d --no-show-raw-insn --section=.text "$1" ;;
           esac
         }
         syms() { "$nmtool" "$1"; } ;;
  *) echo "own-text: unsupported platform"; exit 2 ;;
esac
# platform: the 10.9 guest runs the hermetic tests with no developer tools; this is a build-host test.
case "$(uname -s)" in
  Darwin) need="otool nm" ;;
  *) need="${OBJDUMP:-objdump} ${NM:-nm}" ;;
esac
# platform: without developer tools, 10.9's nm and otool are xcode-select shims that exist and fail.
for c in $need; do
  command -v "$c" >/dev/null 2>&1 || { echo "SKIP: own-text: no $c here"; exit 77; }
done
syms /bin/sh >/dev/null 2>&1 && disassemble /bin/sh >/dev/null 2>&1 \
  || { echo "SKIP: own-text: this host's $need do not run"; exit 77; }
t=$(mktemp -d "${TMPDIR:-/tmp}/own-text.XXXXXX"); trap 'rm -rf "$t"' EXIT
while IFS= read -r o; do
  [ -n "$o" ] || continue
  syms "$o" > "$t/syms" || { echo "own-text: cannot list symbols of $o"; exit 2; }
  awk '$2 ~ /^[Tt]$/ {print $3}' "$t/syms" >> "$t/allowed"
done < "$asm"
[ -s "$t/allowed" ] || { echo "own-text: $asm names no functions"; exit 1; }
disassemble "$lib" > "$t/dis" || { echo "own-text: disassembly failed on $lib"; exit 2; }
[ -s "$t/dis" ] || { echo "own-text: no disassembly of $lib"; exit 2; }
awk '
  FNR == NR { ok[$0] = 1; next }
  /^_[^ \t]*:$/ { fn = substr($0, 1, length($0) - 1); next }          # otool label
  /^[0-9a-f]+ <[^>]*>:$/ { fn = $2; gsub(/[<>:]/, "", fn); next }      # objdump label
  {
    if ($1 ~ /^[0-9a-f]+:$/) m = $2; else { split($0, parts, "\t"); m = parts[2] }
    n++
    if (m ~ /^v/ || m ~ /^(lzcnt|tzcnt|andn|bextr|blsi|blsmsk|blsr|bzhi|mulx|pdep|pext|rorx|sarx|shlx|shrx|movbe)[wlq]?$/) {
      if (!(fn in ok)) hit[fn] = hit[fn] " " m
      else own++
    }
  }
  END { for (f in hit) print f ":" hit[f]; if (n < 100) print "TOO-FEW " n; print "OWN " own + 0 > "/dev/stderr" }' "$t/allowed" "$t/dis" > "$t/found" 2> "$t/own" \
  || { echo "own-text: scan failed"; exit 2; }
grep -q '^TOO-FEW' "$t/found" && { echo "own-text: $lib disassembled to almost nothing -- the scan is blind"; exit 2; }
if [ -s "$t/found" ]; then
  sort "$t/found" | sed 's/^/own-text: patchable instruction in /'
  echo "own-text: $lib carries code avxemu would have to emulate in itself; find what linked it in"
  exit 1
fi
# platform: a stripped library has no labels for avxemu's own assembly, whose instructions
#           are the control: seeing none of them means the scan is blind.
[ "$(awk '{print $2}' "$t/own")" -gt 0 ] || { echo "own-text: found none in avxemu's own assembly -- the scan is blind"; exit 1; }
echo "own-text: clean: no patchable instruction outside avxemu's own assembly ($(awk '{print $2}' "$t/own") inside it)"
