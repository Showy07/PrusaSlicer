#!/usr/bin/env bash
# Preview standard upstream releases in the disposable checkout only.
set -euo pipefail
[[ -n "${UPSTREAM_TAG:-}" ]] || exit 0
[[ "${GITHUB_ACTIONS:-}" == true && "$UPSTREAM_TAG" =~ ^version_3\.0\.[0-9]+(-(alpha|beta|rc)[0-9]+)?$ ]]
git fetch --no-tags https://github.com/prusa3d/PrusaSlicer.git "refs/tags/$UPSTREAM_TAG"
upstream="$(git rev-parse 'FETCH_HEAD^{commit}')"
if [[ -n "${EXPECTED_UPSTREAM:-}" && "$upstream" != "$EXPECTED_UPSTREAM" ]]; then
    echo "Upstream tag moved. Restart the run." >&2
    exit 1
fi
echo "upstream=$upstream" >> "$GITHUB_OUTPUT"
echo "Preview $UPSTREAM_TAG ($upstream) on $GITHUB_SHA" >> "$GITHUB_STEP_SUMMARY"
git -c user.name="Prusa Slicer XL+ CI" -c user.email="ci@users.noreply.github.com" \
    merge --no-commit --no-ff "$upstream"
