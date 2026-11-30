#!/usr/bin/env bash
# Verifies the GUI front end's command layer (init, build, serve) headlessly.
set -uo pipefail

cd "$(dirname "$0")/.."
STUDIO="${STUDIO:-./bin/statigen-studio.exe}"
[ -f "$STUDIO" ] || STUDIO="./bin/statigen-studio"
[ -f "$STUDIO" ] || { echo "build the GUI first: ./build.sh --gui"; exit 1; }

ROOT="$(mktemp -d)"
cleanup() { rm -rf "$ROOT"; }
trap cleanup EXIT

# The app is a native Windows binary, so hand it a Windows-style path.
if command -v cygpath >/dev/null 2>&1; then
    WINDOWS_ROOT="$(cygpath -w "$ROOT")"
else
    WINDOWS_ROOT="$ROOT"
fi

"$STUDIO" --self-test "$WINDOWS_ROOT" >/dev/null 2>&1
status=$?

REPORT="$ROOT/studio-selftest.log"
if [ -f "$REPORT" ]; then
    cat "$REPORT"
else
    echo "FAIL: the self-test wrote no report"
    exit 1
fi

[ "$status" -eq 0 ] || { echo "FAIL: self-test exited with $status"; exit 1; }
grep -q "SELFTEST OK" "$REPORT" || { echo "FAIL: report is missing SELFTEST OK"; exit 1; }
if grep -q "^FAIL" "$REPORT"; then
    echo "FAIL: the report contains failing checks"
    exit 1
fi

echo "GUI self-test passed."
