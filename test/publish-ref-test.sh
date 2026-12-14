#!/bin/sh
# platform: host-agnostic
#   usage: sh test/publish-ref-test.sh
#          Holds the shape of release.yml's version-check: the publish decision is shipyard's
#          release-decision.sh called for this product, its version/publish/mode lines mapped to the job
#          outputs the rest of the workflow reads, and no hand-rolled gate left beside it.
# spec: shipyard scripts/release-decision.sh -- only main publishes; the ref gate lives there
set -eu
WF="$(cd "$(dirname "$0")/.." && pwd)/.github/workflows/release.yml"
fails=0
has() { grep -qF -- "$1" "$WF" || { echo "FAIL: release.yml lacks: $1" >&2; fails=$((fails+1)); }; }
lacks() { ! grep -qF -- "$1" "$WF" || { echo "FAIL: release.yml still has: $1" >&2; fails=$((fails+1)); }; }
has 'release-decision.sh" --product avxemu --repo "$GITHUB_REPOSITORY"'
has 'LOCAL_RELEASE: ${{ inputs.repackage }}'
has 'GH_TOKEN: ${{ github.token }}'
has 'ver="$(get version)"; pub="$(get publish)"; mode="$(get mode)"'
has 'echo "ver=$ver"; echo "publish=$pub"; echo "mode=$mode"'
has '--publishing "$pub" --mode "$mode"'
has 'reconcile:'
has '[ "$GITHUB_EVENT_NAME" = workflow_dispatch ] || pub=no'
lacks 'release-needed.sh'
lacks 'SHIPYARD_SCRIPTS/release-mode.sh'
lacks 'SHIPYARD_SCRIPTS/release-version.sh'
lacks '$GITHUB_EVENT_NAME:$GITHUB_REF'
[ "$fails" -eq 0 ] || exit 1
echo "ok: version-check decides with release-decision.sh for avxemu"
