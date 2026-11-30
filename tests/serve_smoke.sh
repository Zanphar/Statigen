#!/usr/bin/env bash
# Smoke test for the dev server: serving, 404s, content types, live reload.
set -uo pipefail

cd "$(dirname "$0")/.."
STATIGEN="${STATIGEN:-./bin/statigen.exe}"
[ -f "$STATIGEN" ] || STATIGEN="./bin/statigen"
[ -f "$STATIGEN" ] || { echo "build the generator first: ./build.sh"; exit 1; }

# Deliberately not named PORT: harnesses often export PORT=0.
BASE_PORT="${TEST_PORT:-4189}"
LOG="$(mktemp)"
PID=""
PORT="$BASE_PORT"

cleanup() {
    if [ -n "$PID" ]; then
        kill "$PID" 2>/dev/null || true
        wait "$PID" 2>/dev/null || true
    fi
    rm -f "$LOG"
}
trap cleanup EXIT

fail() {
    echo "FAIL: $1"
    echo "--- server log ---"
    cat "$LOG" 2>/dev/null | head -40
    exit 1
}

"$STATIGEN" serve -s examples/blog -p "$BASE_PORT" >"$LOG" 2>&1 &
PID=$!

# The server may move to the next free port; take the one it actually bound.
ready=0
for _ in $(seq 1 100); do
    bound="$(grep -o 'http://[0-9.]*:[0-9]*/' "$LOG" 2>/dev/null | head -n 1 | grep -o ':[0-9]*/' | tr -d ':/')"
    if [ -n "$bound" ]; then
        PORT="$bound"
        if (exec 3<>"/dev/tcp/127.0.0.1/$PORT") 2>/dev/null; then
            ready=1
            break
        fi
    fi
    sleep 0.1
done
[ "$ready" = "1" ] || fail "server never accepted a connection (base port $BASE_PORT)"

request() {
    local path="$1"
    exec 3<>"/dev/tcp/127.0.0.1/$PORT" || return 1
    printf 'GET %s HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n' "$path" >&3
    cat <&3
    exec 3<&-
}

status_of() {
    request "$1" | head -n 1 | tr -d '\r'
}

body_of() {
    request "$1" | sed '1,/^\r*$/d'
}

headers_of() {
    request "$1" | sed '/^\r*$/,$d'
}

page="$(request /)"
[ -n "$page" ] || fail "home page returned nothing"
echo "$page" | head -n 1 | grep -q "200 OK" || fail "home page did not return 200"
echo "$page" | grep -q 'data-statigen="live-reload"' || fail "live reload script missing"
echo "$page" | grep -q 'Statigen Journal' || fail "home page content missing"

status_of "/does-not-exist/" | grep -q "404" || fail "missing page did not return 404"
status_of "/style.css" | grep -q "200" || fail "stylesheet not served"
body_of "/style.css" | grep -q -- "--accent" || fail "stylesheet body wrong"

# A browser downloads anything that is not typed as HTML, so check the headers.
headers_of "/" | grep -q "Content-Type: text/html" || fail "home page was not served as text/html"
headers_of "/about/" | grep -q "Content-Type: text/html" || fail "pretty URL was not served as text/html"
headers_of "/style.css" | grep -q "Content-Type: text/css" || fail "stylesheet was not served as text/css"
headers_of "/feed.xml" | grep -q "Content-Type: application/xml" || fail "feed was not served as XML"

revision_of() {
    body_of "/__statigen/live" | grep -o '"revision":[0-9]*' | grep -o '[0-9]*'
}
rev_before="$(revision_of)"
[ -n "$rev_before" ] || fail "live endpoint did not return a revision"

# Touch content, expect a rebuild and a new revision.
touch examples/blog/content/index.md
rev_after="$rev_before"
for _ in $(seq 1 40); do
    sleep 0.25
    rev_after="$(revision_of)"
    [ -n "$rev_after" ] && [ "$rev_after" != "$rev_before" ] && break
done
[ "$rev_after" != "$rev_before" ] || fail "server did not rebuild after a content change (revision stayed $rev_before)"

grep -q "rebuilding" "$LOG" || fail "rebuild was not logged"

echo "Server smoke test passed (revision $rev_before -> $rev_after)."
