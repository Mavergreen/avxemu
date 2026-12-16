#!/bin/sh
# platform: macOS-only -- otool reads the binary's sections and disassembly
#   usage: claude-hardware.sh CPUPROBE FUZZ WORKDIR
#          Runs every register-only vector instruction in $CLAUDE_BIN natively and emulated. That
#          needs real AVX2 silicon: exit 77 without CLAUDE_BIN, without AVX2, or under Rosetta.
#          claude-trampoline.sh compares a forced-trampolined `--help` with the native one.
set -eu
[ -n "${CLAUDE_BIN:-}" ] || { echo "SKIP: set CLAUDE_BIN to a Claude Code binary"; exit 77; }
probe=${1:?usage}; fuzz=${2:?usage}; out=${3:?usage}
feats=$("$probe")
case " $feats " in *" translated "*) echo "SKIP: translated, not real silicon"; exit 77 ;; esac
case " $feats " in *" avx2 "*) ;; *) echo "SKIP: this CPU has no AVX2"; exit 77 ;; esac
mkdir -p "$out"
sh "$(dirname "$0")/corpus-disassemble.sh" "$fuzz" "$out" > "$out/fuzz.txt"
grep -E "distinct|runs|mismatch" "$out/fuzz.txt"
distinct=$(awk -F': ' '/^distinct reg-only insns:/{total+=$2} END {print total+0}' "$out/fuzz.txt")
[ -n "$distinct" ] && [ "$distinct" -gt 0 ] 2>/dev/null || { echo "fuzz found zero distinct register-only instructions -- the scan is blind"; exit 1; }
