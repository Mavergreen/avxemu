#!/bin/sh
# platform: macOS-only -- linked Mach-O fixtures, read as data even on a CPU without AVX2
set -eu
patchdiff=$1; zdecode=$2; mixed=$3; rejected=$4
before=$(cksum "$mixed")
for tool in "$patchdiff" "$zdecode"; do
    report=$("$tool" "$mixed") || { echo "$report"; exit 1; }
    echo "$report"
    echo "$report" | grep -qF 'rejected: 1'
    case "$tool" in
        *patchdiff) echo "$report" | grep -qF 'found(patched): 2   diffs: 2' ;;
        *) echo "$report" | grep -qF 'sites: 2 ' ;;
    esac
    rc=0
    report=$("$tool" "$rejected") || rc=$?
    test "$rc" = 1
    echo "$report" | grep -qF 'functions scanned: 0   rejected: 1'
    rc=0
    "$tool" /dev/null || rc=$?
    test "$rc" = 2
done
test "$(cksum "$mixed")" = "$before"
