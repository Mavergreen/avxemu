#!/bin/sh
# platform: host-agnostic
#   usage: sh test/publish-ref-test.sh
#          Evaluates release.yml's publish gate (its test of "$GITHUB_EVENT_NAME:$GITHUB_REF") and holds
#          that only a dispatch on refs/heads/main can publish: a push, a pull request, a schedule or a
#          dispatch on any other branch never does.
set -eu
WF="$(cd "$(dirname "$0")/.." && pwd)/.github/workflows/release.yml"
cond=$(sed -n 's/^ *if \(\[ "\$GITHUB_EVENT_NAME:\$GITHUB_REF" = [^]]*\]\); then$/\1/p' "$WF")
[ "$(printf '%s\n' "$cond" | grep -c .)" -eq 1 ] || { echo "FAIL: no single publish gate on \$GITHUB_EVENT_NAME:\$GITHUB_REF in $WF" >&2; exit 1; }
gate() { GITHUB_EVENT_NAME=$1 GITHUB_REF=$2 sh -c "if $cond; then echo yes; else echo no; fi"; }
fails=0
want() {
  got=$(gate "$2" "$3")
  [ "$got" = "$1" ] || { echo "FAIL: $2 on $3: expected publish gate $1, got $got" >&2; fails=$((fails+1)); }
}
want yes workflow_dispatch refs/heads/main
want no workflow_dispatch refs/heads/linux-build
want no workflow_dispatch refs/tags/20261024.1
want no push refs/heads/main
want no push refs/heads/linux-build
want no pull_request refs/pull/1/merge
want no schedule refs/heads/main
[ "$fails" -eq 0 ] || exit 1
echo "ok: only a dispatch on main passes the publish gate"
