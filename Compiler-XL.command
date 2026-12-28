#!/bin/bash
# Double-click in Finder, or run ./Compiler-XL.command --check for an offline check.
set -euo pipefail
cd "$(dirname "$0")"
case "${1:-}" in
    ""|--check) ;;
    *) echo "Usage : ./Compiler-XL.command [--check]" >&2; exit 2 ;;
esac
mkdir -p build
log="$PWD/build/compilation-XL.log"
lock="$PWD/build/compilation-XL.lock"
if ! /usr/bin/shlock -f "$lock" -p "$$"; then
    echo "Une compilation est déjà en cours, ou le dossier est inaccessible."
    echo "Journal : $log"
    exit 1
fi
trap 'rm -f "$lock"' EXIT
echo "Prusa Slicer XL+ • Journal : $log"
# A separate process keeps errexit active even inside this conditional pipeline.
if /usr/bin/caffeinate -i /bin/bash tools/xl-sync/local-mac.sh "$@" 2>&1 | tee "$log"; then
    if [[ "${1:-}" != --check ]]; then
        path="$PWD/build/$(cat build/xl-package.txt)"
        test -s "$path"
        printf '\nPaquet vérifié et prêt à installer\n%s\n' "$path"
        /usr/bin/open -R "$path" || true
    fi
else
    printf '\nCompilation interrompue. Journal complet\n%s\n' "$log" >&2
    echo "Relance ce même fichier pour reprendre après correction." >&2
    exit 1
fi
