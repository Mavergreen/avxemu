#!/bin/sh
# platform: macOS-only -- otool reads the binary's sections and disassembly
#   usage: claude-decode.sh BINTEST PATCHDIFF ZDECODE WORKDIR
#          Decoder and lzcnt-patch checks over a real AVX2-targeted binary named by $CLAUDE_BIN.
#          Exit 77 when CLAUDE_BIN is unset.
set -eu
[ -n "${CLAUDE_BIN:-}" ] || { echo "SKIP: set CLAUDE_BIN to a Claude Code binary"; exit 77; }
[ -f "$CLAUDE_BIN" ] || { echo "CLAUDE_BIN=$CLAUDE_BIN is not a file"; exit 1; }
bintest=${1:?usage}; patchdiff=${2:?usage}; zdecode=${3:?usage}; out=${4:?usage}
mkdir -p "$out"
sh "$(dirname "$0")/corpus-disassemble.sh" "$bintest" "$out" > "$out/bintest.txt"
grep -E "decoded|mismatch" "$out/bintest.txt"
"$patchdiff" "$CLAUDE_BIN" > "$out/patchdiff.txt"; cat "$out/patchdiff.txt"
"$zdecode" "$CLAUDE_BIN" > "$out/zdecode.txt"; cat "$out/zdecode.txt"
