#!/bin/sh
# platform: macOS-only -- the CLT provide otool, without requiring an AVX2 CPU.
set -eu
b=$1
t=$(mktemp -d "${TMPDIR:-/tmp}/avxemu-corpus.XXXXXX")
trap 'rm -rf "$t"' EXIT
# spec: src/platform/darwin/image.c code_range -- section still names its original segment.
export CLAUDE_BIN="$t/split.dylib"
perl -0777 -pe 's/(__text\0{10})__TEXT\.1\0{8}/$1 . pack("a16","__TEXT")/e or die "missing second section"' \
    "$b/libcorpus-mixed.dylib" > "$CLAUDE_BIN"
before=$(cksum "$CLAUDE_BIN")
sh test/claude-decode.sh "$b/bintest" "$b/patchdiff" "$b/zdecode" "$t/decode"
test "$(grep -c '^decoded by us:' "$t/decode/bintest.txt")" = 2
grep -q 'vpxor' "$t/decode/cand.2.txt"
grep -q 'vpcmpeqd' "$t/decode/cand.2.txt"

# spec: claude-hardware.sh -- substitute recorders for the CPU probe and hardware runner.
printf '#!/bin/sh\necho avx2\n' > "$t/probe"
cat > "$t/record" <<'SH'
#!/bin/sh
set -eu
test "$#" = 4 && test -s "$2" || exit 1
printf '%s %s\n' "$3" "$4" >> "$LOG"
echo 'distinct reg-only insns: 1'
SH
ln -s "$b/corpus-sections" "$t/corpus-sections"
chmod +x "$t/probe" "$t/record"
export LOG="$t/pairs"
sh test/claude-hardware.sh "$t/probe" "$t/record" "$t/hardware"
test "$(sort -u "$LOG" | wc -l)" -eq 2
cmp "$t/decode/cand.2.txt" "$t/hardware/cand.2.txt"
test "$(cksum "$CLAUDE_BIN")" = "$before"
