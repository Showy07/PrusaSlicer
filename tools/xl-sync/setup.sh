#!/usr/bin/env bash
set -euo pipefail
test "$(uname -m)" = arm64
xcodebuild -version
missing=()
for name in cmake ninja automake autoconf libtool gettext texinfo; do
    if ! brew list --versions "$name" >/dev/null 2>&1; then
        missing+=("$name")
    fi
done
if (( ${#missing[@]} )); then brew install "${missing[@]}"; fi
for name in gettext texinfo libtool; do
    echo "$(brew --prefix "$name")/bin" >> "$GITHUB_PATH"
done
df -h .
