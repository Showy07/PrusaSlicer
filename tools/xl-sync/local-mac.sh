#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
fail() { echo "$*" >&2; exit 1; }
[[ "$(uname -sm)" == "Darwin arm64" ]] || fail "Il faut un Mac Apple Silicon, en mode natif."
[[ "$PWD" != *[[:space:]]* ]] || fail "Les dépendances GNU nécessitent un chemin sans espace."
export LC_ALL=en_US.UTF-8
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
export MACOSX_DEPLOYMENT_TARGET=14.0
export XL_LOCAL_SUFFIX="-local-$(date '+%Y%m%d-%H%M%S')"
# GMP and MPFR ship their manuals and configure scripts. Do not regenerate
# them on a stock Mac with only Xcode installed.
export XL_MPFR_RELEASE_CONFIGURE=ON MAKEINFO=/usr/bin/true
echo "1/4  Vérification de l’environnement Apple Silicon"
xcodebuild -version
xcrun --sdk macosx --show-sdk-version
git rev-parse --short HEAD
df -h .
kit="$PWD/build/kitware"
for dir in "$HOME/.platformio/packages/tool-cmake/bin" "$HOME/.platformio/tools/tool-cmake/bin" \
           "$kit"/CMake*.app/Contents/bin "$kit"/Contents/bin /Applications/CMake.app/Contents/bin; do
    if [[ -x "$dir/cmake" ]] && "$dir/cmake" --version | grep -Fxq 'cmake version 4.0.3'; then
        export PATH="$dir:$PATH"
        break
    fi
done
if ! cmake --version 2>/dev/null | grep -Fxq 'cmake version 4.0.3'; then
    [[ "${1:-}" != --check ]] || fail "CMake 4.0.3 sera téléchargé au premier lancement."
    echo "Installation de CMake 4.0.3 dans le projet"
    mkdir -p "$kit"
    curl -fsSL --retry 3 'https://github.com/Kitware/CMake/releases/download/v4.0.3/cmake-4.0.3-macos-universal.tar.gz' \
        -o "$kit/kitware.tar.gz"
    echo "4e85de4daf1c3e82d7dc6b8ba5683972944b466343aeb9c327a742437bb3ce9a  $kit/kitware.tar.gz" | shasum -a 256 -c -
    tar -xzf "$kit/kitware.tar.gz" -C "$kit" --strip-components=1
    binary="$(find "$kit" -type f -path '*/Contents/bin/cmake' -print -quit)"
    test -x "$binary"
    export PATH="$(dirname "$binary"):$PATH"
fi
cmake --version | grep -Fx 'cmake version 4.0.3'
for dir in "$HOME/.platformio/packages/tool-ninja" "$HOME/.platformio/tools/tool-ninja"; do
    if [[ -x "$dir/ninja" ]]; then export PATH="$dir:$PATH"; break; fi
done
if [[ -f build/CMakeCache.txt ]]; then
    XL_GENERATOR="$(sed -n 's/^CMAKE_GENERATOR:INTERNAL=//p' build/CMakeCache.txt)"
elif command -v ninja >/dev/null; then
    XL_GENERATOR=Ninja
else
    XL_GENERATOR="Unix Makefiles"
fi
export XL_GENERATOR
echo "Générateur de l’application : $XL_GENERATOR"
if [[ "$XL_GENERATOR" == Ninja ]]; then ninja --version; fi
echo "2/4  Vérification du catalogue français et de la configuration"
check="$(mktemp -d "$PWD/build/xl-check.XXXXXX")"
trap 'rm -rf "$check"' EXIT
cp resources/localization/fr/PrusaSlicer.mo "$check/fr.mo"
/usr/bin/python3 tools/xl-sync/merge-fr.py "$check/fr.mo"
if [[ "${1:-}" == --check ]]; then
    /bin/bash tools/xl-sync/build-macos.sh configure
    echo "Contrôles locaux réussis. Aucun téléchargement, aucune application produite."
    exit 0
fi
echo "3/4  Téléchargement et compilation des dépendances (premier lancement long)"
/bin/bash tools/xl-sync/build-macos.sh deps
echo "4/4  Tests XL, compilation de l’application, signature locale et création du paquet"
/bin/bash tools/xl-sync/build-macos.sh app
