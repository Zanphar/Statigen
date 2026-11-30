#!/usr/bin/env bash
# Checks the website's theme gallery at phone widths in a headless browser.
# Requires a built CLI, Python 3, curl, and Chrome, Chromium or Edge.
set -euo pipefail

cd "$(dirname "$0")/.."

STATIGEN="${STATIGEN:-}"
BROWSER_BIN="${BROWSER:-}"
PORT="${PORT:-4811}"
if [ "$PORT" = 0 ]; then
    PORT=4811
fi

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
[ -n "$PYTHON" ] || die "Python 3 is required to serve the built site"
command -v curl >/dev/null 2>&1 || die "curl is required"

WORK="$(mktemp -d)"
SITE="$WORK/site"
SERVER_PID=""
cleanup() {
    if [ -n "$SERVER_PID" ]; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi
    rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

echo "building website ..."
if ! "$STATIGEN" build -s website -o "$(native_path "$SITE")" --check-links \
    >"$WORK/build.log" 2>&1; then
    cat "$WORK/build.log" >&2
    die "website build failed"
fi
cp tests/gallery_responsive_check.html "$SITE/__gallery-check.html"
cp tests/gallery_responsive_check.js "$SITE/__gallery-check.js"
cp tests/theme_snippet_check.js "$SITE/__theme-snippet-check.js"
if ! "$PYTHON" - "$SITE/index.html" <<'PY'
import pathlib
import sys

path = pathlib.Path(sys.argv[1])
html = path.read_text(encoding="utf-8")
marker = "</body>"
if marker not in html:
    raise SystemExit("index.html has no closing body tag")
scripts = (
    '<script src="/__gallery-check.js"></script>\n'
    '<script src="/__theme-snippet-check.js"></script>\n'
)
path.write_text(
    html.replace(marker, scripts + marker, 1),
    encoding="utf-8",
)
PY
then
    die "could not inject the browser checks into index.html"
fi

cp tests/docs_dropdown_check.html "$SITE/__docs-dropdown-check.html"
cp tests/docs_dropdown_check.js "$SITE/__docs-dropdown-check.js"
if ! "$PYTHON" - "$SITE/docs" <<'PY'
import pathlib
import sys

pages = sorted(pathlib.Path(sys.argv[1]).rglob("index.html"))
if not pages:
    raise SystemExit("the build has no documentation pages")
for page in pages:
    html = page.read_text(encoding="utf-8")
    marker = "</body>"
    if marker not in html:
        raise SystemExit(f"{page} has no closing body tag")
    page.write_text(
        html.replace(marker, '<script src="/__docs-dropdown-check.js"></script>\n' + marker, 1),
        encoding="utf-8",
    )
PY
then
    die "could not inject the docs dropdown check into the documentation pages"
fi

"$PYTHON" -m http.server "$PORT" --bind 127.0.0.1 \
    --directory "$(native_path "$SITE")" >"$WORK/server.log" 2>&1 &
SERVER_PID=$!
ready=0
for _ in $(seq 1 50); do
    if curl -fsS --max-time 1 "http://127.0.0.1:$PORT/" >/dev/null 2>&1; then
        ready=1
        break
    fi
    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        cat "$WORK/server.log" >&2
        die "the local server did not start"
    fi
    sleep 0.2
done
if [ "$ready" != 1 ]; then
    cat "$WORK/server.log" >&2
    die "timed out waiting for the local server"
fi

echo "checking gallery at 390, 360 and 320px ..."
dom="$WORK/dom.html"
browser_log="$WORK/browser.log"
if ! "$BROWSER_BIN" --headless=new --disable-gpu --hide-scrollbars \
    --disable-extensions --no-first-run --no-default-browser-check \
    --force-device-scale-factor=1 --window-size=1100,2400 \
    --virtual-time-budget=3000 \
    --user-data-dir="$(native_path "$WORK/profile")" \
    --dump-dom "http://127.0.0.1:$PORT/__gallery-check.html" \
    >"$dom" 2>"$browser_log"; then
    cat "$browser_log" >&2
    die "the headless browser failed"
fi

[ -s "$dom" ] || die "the browser wrote no DOM output"
for width in 390 360 320; do
    result="$(grep -o "<pre id=\"result-$width\"[^>]*>[^<]*</pre>" "$dom" | head -n 1 |
        sed 's/<pre[^>]*>//; s#</pre>##')"

    case "$result" in
        PASS:*) echo "  $result" ;;
        FAIL:*)
            echo "FAIL: ${result#FAIL: }"
            cat "$browser_log" >&2
            exit 1
            ;;
        *)
            cat "$browser_log" >&2
            die "the browser check did not finish at ${width}px (result: ${result:-missing})"
            ;;
    esac
done

echo "checking the theme snippets follow the style and pattern previews ..."
snippet_dom="$WORK/theme-snippet.html"
if ! "$BROWSER_BIN" --headless=new --disable-gpu --hide-scrollbars \
    --disable-extensions --no-first-run --no-default-browser-check \
    --force-device-scale-factor=1 --window-size=1100,900 \
    --virtual-time-budget=3000 \
    --user-data-dir="$(native_path "$WORK/profile-snippet")" \
    --dump-dom "http://127.0.0.1:$PORT/?theme-snippet-check=1" \
    >"$snippet_dom" 2>"$browser_log"; then
    cat "$browser_log" >&2
    die "the headless browser failed"
fi

[ -s "$snippet_dom" ] || die "the browser wrote no DOM output"
snippet_result="$(grep -o "<pre id=\"theme-snippet-result\"[^>]*>[^<]*</pre>" "$snippet_dom" |
    head -n 1 | sed 's/<pre[^>]*>//; s#</pre>##')"
case "$snippet_result" in
    PASS:*) echo "  $snippet_result" ;;
    FAIL:*)
        echo "FAIL: ${snippet_result#FAIL: }"
        cat "$browser_log" >&2
        exit 1
        ;;
    *)
        cat "$browser_log" >&2
        die "the theme snippet check did not finish (result: ${snippet_result:-missing})"
        ;;
esac

echo "checking the docs navigation at 320, 768 and 860px ..."
for scheme in light dark; do
    if [ "$scheme" = dark ]; then
        preferred=0
    else
        preferred=1
    fi
    docs_dom="$WORK/docs-dropdown-$scheme.html"
    if ! "$BROWSER_BIN" --headless=new --disable-gpu --hide-scrollbars \
        --disable-extensions --no-first-run --no-default-browser-check \
        --force-device-scale-factor=1 --window-size=1000,1200 \
        --virtual-time-budget=3000 \
        --blink-settings=preferredColorScheme="$preferred" \
        --user-data-dir="$(native_path "$WORK/profile-docs-$scheme")" \
        --dump-dom "http://127.0.0.1:$PORT/__docs-dropdown-check.html" \
        >"$docs_dom" 2>"$browser_log"; then
        cat "$browser_log" >&2
        die "the headless browser failed"
    fi

    [ -s "$docs_dom" ] || die "the browser wrote no DOM output"
    for width in 320 768 860; do
        docs_result="$(grep -o "<pre id=\"docs-dropdown-result-$width-$scheme\"[^>]*>[^<]*</pre>" "$docs_dom" |
            head -n 1 | sed 's/<pre[^>]*>//; s#</pre>##')"

        case "$docs_result" in
            PASS:*) echo "  $docs_result" ;;
            FAIL:*)
                echo "FAIL: ${docs_result#FAIL: }"
                cat "$browser_log" >&2
                exit 1
                ;;
            *)
                cat "$browser_log" >&2
                die "the docs check at ${width}px did not finish in $scheme mode (result: ${docs_result:-missing})"
                ;;
        esac
    done
done

echo "Website responsive checks passed."