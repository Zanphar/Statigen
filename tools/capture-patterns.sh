#!/usr/bin/env sh
# Regenerate the README pattern and paper-density galleries from the example blog.
#   PALETTES="light dark" DENSITIES="12 24 48" ./tools/capture-patterns.sh
# Requirements: a built Statigen CLI, Python 3, curl, and Chrome, Chromium or Edge.
set -eu

cd "$(dirname "$0")/.."

PATTERNS="paper grid dots diagonal crosshatch waves"
PALETTES="${PALETTES:-light dark}"
# The README's paper-density row is shown in the dark palette.
DENSITIES="${DENSITIES:-12 24 48}"
WIDTH=1200
HEIGHT=760
if [ -z "${PORT:-}" ] || [ "$PORT" = 0 ]; then
    PORT=4810
fi
STATIGEN="${STATIGEN:-}"
BROWSER_BIN="${BROWSER:-}"

die() {
    echo "error: $1" >&2
    exit 1
}

# Native paths are needed when Git Bash starts Windows programs.
native_path() {
    path="$1"
    case "$path" in
        /* | [A-Za-z]:*) ;;
        *) path="$PWD/$path" ;;
    esac
    if command -v cygpath >/dev/null 2>&1; then
        cygpath -w "$path"
    else
        printf '%s' "$path"
    fi
}

if [ -z "$STATIGEN" ]; then
    if [ -x bin/statigen.exe ]; then
        STATIGEN=bin/statigen.exe
    elif [ -x bin/statigen ]; then
        STATIGEN=bin/statigen
    else
        die "bin/statigen not found; run ./build.sh first"
    fi
fi
[ -x "$STATIGEN" ] || die "statigen executable is not runnable: $STATIGEN"

if [ -z "$BROWSER_BIN" ]; then
    for candidate in msedge microsoft-edge google-chrome google-chrome-stable chromium chromium-browser; do
        if command -v "$candidate" >/dev/null 2>&1; then
            BROWSER_BIN="$(command -v "$candidate")"
            break
        fi
    done
fi
if [ -z "$BROWSER_BIN" ]; then
    for candidate in \
        "/c/Program Files (x86)/Microsoft/Edge/Application/msedge.exe" \
        "/c/Program Files/Microsoft/Edge/Application/msedge.exe" \
        "/c/Program Files/Google/Chrome/Application/chrome.exe" \
        "/c/Program Files (x86)/Google/Chrome/Application/chrome.exe" \
        "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" \
        "/Applications/Chromium.app/Contents/MacOS/Chromium" \
        "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge"; do
        if [ -x "$candidate" ]; then
            BROWSER_BIN="$candidate"
            break
        fi
    done
fi
[ -n "$BROWSER_BIN" ] || die "no Chrome, Chromium or Edge found; set BROWSER to its path"

PYTHON="$(command -v python3 || command -v python || true)"
[ -n "$PYTHON" ] || die "Python 3 is required to serve the example site"
command -v curl >/dev/null 2>&1 || die "curl is required"

for palette in $PALETTES; do
    case "$palette" in
        light | dark) ;;
        *) die "unknown palette: $palette (expected light or dark)" ;;
    esac
done
for density in $DENSITIES; do
    case "$density" in
        '' | *[!0-9]*) die "invalid paper density: $density" ;;
    esac
    if [ "$density" -lt 8 ] || [ "$density" -gt 64 ]; then
        die "paper density must be between 8 and 64: $density"
    fi
done

WORK="$(mktemp -d)"
SERVER_PID=""
cleanup() {
    if [ -n "$SERVER_PID" ]; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi
    rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

start_server() {
    "$PYTHON" -m http.server "$PORT" --bind 127.0.0.1 \
        --directory "$(native_path "$1")" >"$WORK/server.log" 2>&1 &
    SERVER_PID=$!
    for _ in 1 2 3 4 5 6 7 8 9 10; do
        if curl -fsS --max-time 1 "http://127.0.0.1:$PORT/" >/dev/null 2>&1; then
            return 0
        fi
        if ! kill -0 "$SERVER_PID" 2>/dev/null; then
            cat "$WORK/server.log" >&2
            die "the local server did not start"
        fi
        sleep 0.2
    done
    cat "$WORK/server.log" >&2
    die "timed out waiting for http://127.0.0.1:$PORT/"
}

stop_server() {
    if [ -n "$SERVER_PID" ]; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
        SERVER_PID=""
    fi
}

capture() {
    scheme="$1"
    target="$2"
    profile="$3"
    if [ "$scheme" = light ]; then
        # Chromium's preferredColorScheme: 1 is light, 0 is dark.
        color_scheme=1
    else
        color_scheme=0
    fi
    echo "capturing $target ..."
    rm -f "$target"
    if ! "$BROWSER_BIN" --headless=new --disable-gpu --hide-scrollbars \
        --disable-extensions --no-first-run --no-default-browser-check \
        --force-device-scale-factor=1 --window-size="$WIDTH,$HEIGHT" \
        --blink-settings="preferredColorScheme=$color_scheme" \
        --virtual-time-budget=1500 \
        --user-data-dir="$(native_path "$WORK/$profile")" \
        --screenshot="$(native_path "$target")" \
        "http://127.0.0.1:$PORT/" >"$WORK/browser.log" 2>&1; then
        cat "$WORK/browser.log" >&2
        die "screenshot failed for $target"
    fi
    [ -s "$target" ] || die "browser did not write $target"
}

for pattern in $PATTERNS; do
    out="$WORK/$pattern"
    echo "building $pattern ..."
    if ! "$STATIGEN" build -s examples/blog -o "$(native_path "$out")" \
        --style corporate --pattern "$pattern" >"$WORK/build.log" 2>&1; then
        cat "$WORK/build.log" >&2
        die "build failed for $pattern"
    fi

    start_server "$out"
    for scheme in $PALETTES; do
        suffix=""
        [ "$scheme" = dark ] || suffix="-light"
        capture "$scheme" "docs/pattern-$pattern$suffix.png" "profile-$pattern-$scheme"
    done
    stop_server
done

for density in $DENSITIES; do
    out="$WORK/paper-$density"
    echo "building paper at ${density}px ..."
    if ! "$STATIGEN" build -s examples/blog -o "$(native_path "$out")" \
        --style corporate --pattern paper --paper-grid "$density" >"$WORK/build.log" 2>&1; then
        cat "$WORK/build.log" >&2
        die "build failed for paper at ${density}px"
    fi

    start_server "$out"
    if [ "$density" = 24 ]; then
        target="docs/pattern-paper.png"
    else
        target="docs/paper-density-$density.png"
    fi
    capture dark "$target" "profile-density-$density"
    stop_server
done

echo "wrote the pattern pairs and paper density captures to docs/"
