#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -DJSON_USE_IMPLICIT_CONVERSIONS=0 \
    -Isrc/slic3r-shared/include -isystem "${1:-deps/build/destdir/usr/local/include}" \
    tests/xl_sync/filaments.cpp -o "$work/check-xl"
"$work/check-xl" src/slic3r-shared/test/data/hw_config_connect/printer_4.json
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror \
    -Isrc/slic3r-shared/include -Isrc/slic3r-base/include \
    tests/xl_sync/import.cpp -o "$work/check-import"
"$work/check-import" "$work/profile test"
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -Isrc/slic3r-shared/src \
    tests/xl_sync/mac_login.cpp -o "$work/check-login"
"$work/check-login"
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -Isrc/slic3r-shared/include \
    tests/xl_sync/flow.cpp -o "$work/check-flow"
"$work/check-flow"
python3 tests/xl_sync/catalogue.py
