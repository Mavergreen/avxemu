#!/bin/sh
# platform: macOS-only -- otool -t only reports __TEXT,__text on Mavericks.
#   usage: corpus-disassemble.sh READER OUTPUT-DIR
set -eu
reader=$1; out=$2
mkdir -p "$out"
tmp=$(mktemp -d "${TMPDIR:-/tmp}/avxemu-sections.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
"$(dirname "$reader")/corpus-sections" "$CLAUDE_BIN" "$tmp/view" > "$out/sections.txt"
view=$CLAUDE_BIN
[ ! -f "$tmp/view" ] || view="$tmp/view"
i=0; runs=0
while read -r segment vm fo end; do
    i=$((i + 1))
    otool -v -s "$segment" __text "$view" > "$out/dis.$i.txt"
    awk -v first="$vm" -v last="$end" -F '\t' '
      $1 ~ /^[0-9a-fA-F]+$/ && NF >= 2 {
          addr = "x" tolower($1)
          if ((!seen && addr != "x" first) || addr >= "x" last || (seen && addr <= prev)) exit 1
          prev = addr
          if (pc) print prevaddr, prevmnem, $1
          prevaddr=$1; prevmnem=$2
          pc=($2 ~ /^(v|mulx|pdep|pext|bzhi|sarx|shlx|shrx|rorx|andn|bextr|blsi|blsmsk|blsr|tzcnt|lzcnt|movbe)/)
          seen=1
      }
      END { if (!seen) exit 1; if (pc) print prevaddr, prevmnem, last }
    ' "$out/dis.$i.txt" > "$out/cand.$i.txt" || { echo "cannot disassemble $segment,__text" >&2; exit 1; }
    [ -s "$out/cand.$i.txt" ] || continue
    echo "Section $segment,__text"
    "$reader" "$CLAUDE_BIN" "$out/cand.$i.txt" "$vm" "$fo" </dev/null
    runs=$((runs + 1))
done < "$out/sections.txt"
[ "$runs" -gt 0 ] || { echo "no candidate instructions found -- the scan is blind" >&2; exit 1; }
