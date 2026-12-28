#!/usr/bin/env bash
# Run from any directory. The dependency prefix must stay at the same path for wx-config.
set -euo pipefail
cd "$(dirname "$0")/../.."
[[ "$(uname -sm)" == "Darwin arm64" ]] || { echo "Apple Silicon required" >&2; exit 1; }
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-14.0}"
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
export CMAKE_POLICY_VERSION_MINIMUM=3.5
prefix="$PWD/deps/build/destdir/usr/local"
common=(-DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$MACOSX_DEPLOYMENT_TARGET")
phase="${1:-all}"
case "$phase" in configure|deps|app|all) ;; *) echo "Use configure, deps, app or all"; exit 2 ;; esac

if [[ "$phase" != app ]]; then
    cmake -S deps -B deps/build "${common[@]}" \
        "-DXL_MPFR_RELEASE_CONFIGURE:BOOL=${XL_MPFR_RELEASE_CONFIGURE:-OFF}"
    [[ "$phase" != configure ]] || exit 0
    cmake --build deps/build --parallel "$CMAKE_BUILD_PARALLEL_LEVEL"
    test -s "$prefix/include/nlohmann/json.hpp"
    test -s "$prefix/share/matdb/matdb.zip"
    [[ "$phase" != deps ]] || exit 0
fi

bash tools/xl-sync/test.sh "$prefix/include"
cmake -S . -B build -G "${XL_GENERATOR:-Ninja}" "${common[@]}" \
    -DCMAKE_PREFIX_PATH="$prefix" -DSLIC3R_GUI=ON -DSLIC3R_STATIC=ON \
    -DSLIC3R_BUILD_TESTS=OFF -DSLIC3R_SENTRY_DSN= -DSLIC3R_RELEASE_DEBUG_SYMBOLS=OFF
# Dependency builds already run their own parallel sub-builds. The app
# uses a single Ninja/Make invocation and can use more of a local Mac.
jobs="$CMAKE_BUILD_PARALLEL_LEVEL"
if [[ -n "${XL_LOCAL_SUFFIX:-}" ]]; then
    ram="$(sysctl -n hw.memsize 2>/dev/null || echo 0)"
    cores="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 0)"
    if [[ "$ram" =~ ^[0-9]+$ && "$cores" =~ ^[0-9]+$ ]]; then
        if (( ram >= 32 * 1024 ** 3 && cores >= 10 )); then jobs=6
        elif (( ram >= 24 * 1024 ** 3 && cores >= 8 )); then jobs=4
        fi
    fi
    jobs="${XL_APP_JOBS:-$jobs}"
fi
echo "Application build parallelism: $jobs"
cmake --build build --target slic3r-app-launcher --parallel "$jobs"

exe="$PWD/build/src/slic3r-app-launcher/slic3r-app-launcher"
if [[ ! -x "$exe" ]]; then
    exe="$(find build -type f -name slic3r-app-launcher -perm -111 -print -quit)"
fi
test -n "$exe" && test -x "$exe"
stage="$(mktemp -d "$PWD/build/xl-package.XXXXXX")"
trap 'rm -rf "$stage"' EXIT
app="$stage/Prusa Slicer XL+.app"
contents="$app/Contents"
mkdir -p "$contents/MacOS" "$contents/Frameworks"
cp "$exe" "$contents/MacOS/PrusaSlicerXLPlus"
ditto resources "$contents/Resources"
cp resources/icons/PrusaSlicer.icns "$contents/Resources/"
fr="$contents/Resources/localization/fr"
/usr/bin/python3 tools/xl-sync/merge-fr.py "$fr/PrusaSlicer.mo"
cp "$fr/PrusaSlicer.mo" "$fr/LC_MESSAGES/PrusaSlicer.mo"
test -s "$contents/Resources/matdb/matdb.zip"
cp build/src/Info.plist "$contents/Info.plist"
version="$(sed -nE 's/^set\(SLIC3R_VERSION "([^"]+)"\).*/\1/p' version.inc)"
test -n "$version"
plist="$contents/Info.plist"
# Login uses ASWebAuthenticationSession. Leave shared links to PrusaSlicer.
plutil -remove CFBundleURLTypes "$plist"
for page in login_before_redirect login_before_redirect_dark; do
    cp tools/xl-sync/login.html "$contents/Resources/web/$page.html"
done
plutil -replace CFBundleExecutable -string PrusaSlicerXLPlus "$plist"
plutil -replace CFBundleName -string "Prusa Slicer XL+" "$plist"
plutil -insert CFBundleDisplayName -string "Prusa Slicer XL+" "$plist"
plutil -replace CFBundleIdentifier -string "io.github.showy07.prusaslicer-xl-plus" "$plist"
plutil -replace CFBundleShortVersionString -string "${version%%-*}" "$plist"
plutil -replace CFBundleVersion -string "${GITHUB_RUN_NUMBER:-3}" "$plist"
plutil -lint "$plist"
# Include non-system dylibs rather than relying on a Homebrew installation on the Mac.
cmake -DAPP="$app" -DPREFIX="$prefix" -P tools/xl-sync/bundle.cmake
lipo -verify_arch arm64 "$contents/MacOS/PrusaSlicerXLPlus"
codesign --force --deep --sign - --timestamp=none "$app"
codesign --verify --deep --strict --verbose=2 "$app"
# ReadCLI directs both CLI11 output streams to stderr, even for successful help.
"$contents/MacOS/PrusaSlicerXLPlus" --help >build/xl-cli-help.txt 2>&1 || {
    cat build/xl-cli-help.txt >&2
    exit 1
}
grep -q -- '--help' build/xl-cli-help.txt
/usr/bin/python3 tests/xl_sync/performance.py "$contents/MacOS/PrusaSlicerXLPlus"
ln -s /Applications "$stage/Applications"
base="Prusa-Slicer-XL-Plus-$version-arm64-$(git rev-parse --short HEAD)${XL_LOCAL_SUFFIX:-}"
name="$base.dmg"
if ! hdiutil create -ov -format UDZO -volname "Prusa Slicer XL+" -srcfolder "$stage" "build/$name" \
    || ! hdiutil verify "build/$name"; then
    # Some virtualized Macs cannot allocate a disk device. Preserve the signed
    # bundle and verify the actual round-trip before offering a ZIP instead.
    echo "::warning::Disk image unavailable. Packaging the signed application as ZIP."
    rm -f "build/$name"
    name="$base.zip"
    ditto -c -k --sequesterRsrc --keepParent "$app" "build/$name"
    ditto -x -k "build/$name" "$stage/check"
    codesign --verify --deep --strict --verbose=2 "$stage/check/Prusa Slicer XL+.app"
fi
(cd build && shasum -a 256 "$name" > "$name.sha256" && shasum -a 256 -c "$name.sha256")
printf '%s\n' "$name" > build/xl-package.txt
