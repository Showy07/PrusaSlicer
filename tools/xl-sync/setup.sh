#!/usr/bin/env bash
set -euo pipefail
test "$(uname -m)" = arm64
xcodebuild -version
# Recent CMake versions reject Boost 1.86's locale source_group.
# Use the same verified Kitware binaries in both jobs, including ExternalProject.
kit="$RUNNER_TEMP/cmake-xl"
mkdir -p "$kit"
curl --fail --location --silent --show-error --retry 3 \
    "https://github.com/Kitware/CMake/releases/download/v4.0.3/cmake-4.0.3-macos-universal.tar.gz" \
    -o "$kit/kitware.tar.gz"
echo "4e85de4daf1c3e82d7dc6b8ba5683972944b466343aeb9c327a742437bb3ce9a  $kit/kitware.tar.gz" | shasum -a 256 -c -
tar -xzf "$kit/kitware.tar.gz" -C "$kit" --strip-components=1
cmake_bin="$(find "$kit" -type f -path '*/Contents/bin/cmake' -print -quit)"
test -x "$cmake_bin"
"$cmake_bin" --version | grep -Fx 'cmake version 4.0.3'
missing=()
for name in ninja automake autoconf libtool gettext texinfo; do
    if ! brew list --versions "$name" >/dev/null 2>&1; then
        missing+=("$name")
    fi
done
if (( ${#missing[@]} )); then brew install "${missing[@]}"; fi
for name in gettext texinfo libtool; do
    echo "$(brew --prefix "$name")/bin" >> "$GITHUB_PATH"
done
echo "$(dirname "$cmake_bin")" >> "$GITHUB_PATH"
df -h .
