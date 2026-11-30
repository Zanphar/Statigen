#!/usr/bin/env bash
# End-to-end tests: builds the example site and checks the output tree.
set -euo pipefail

cd "$(dirname "$0")/.."
STATIGEN="${STATIGEN:-./bin/statigen.exe}"
[ -f "$STATIGEN" ] || STATIGEN="./bin/statigen"
[ -f "$STATIGEN" ] || { echo "build the generator first: ./build.sh"; exit 1; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

fail() {
    echo "FAIL: $1"
    if [ -n "${2:-}" ]; then
        echo "--- $2 ---"
    fi
    exit 1
}

expect_file() {
    [ -f "$1" ] || fail "missing file: $1"
}

expect_contains() {
    grep -q -- "$2" "$1" || fail "$1 does not contain: $2"
}

# README.md, CHANGES.md and LICENSE.md are the single sources; every build
# copies them into bin/.
for doc in README.md CHANGES.md LICENSE.md; do
    cmp -s "$doc" "bin/$doc" ||
        fail "$doc and bin/$doc differ; rebuild to refresh the shipped copy"
done

echo "building example site ..."
"$STATIGEN" build -s examples/blog -o "$TMP/blog" --check-links >"$TMP/build.log" 2>&1 ||
    { cat "$TMP/build.log"; fail "build reported a problem"; }

# --- expected output tree -------------------------------------------------
for f in index.html about/index.html 404.html \
         posts/index.html posts/page/2/index.html \
         posts/hello-statigen/index.html \
         posts/markdown-kitchen-sink/index.html \
         posts/templates-and-filters/index.html \
         notes/index.html notes/first-note/index.html \
         tags/index.html tags/cpp/index.html tags/markdown/index.html \
         feed.xml sitemap.xml robots.txt style.css favicon.svg; do
    expect_file "$TMP/blog/$f"
done

# --- markdown features ----------------------------------------------------
expect_contains "$TMP/blog/index.html" '<strong>Statigen</strong>'
expect_contains "$TMP/blog/posts/hello-statigen/index.html" 'class="language-cpp"'
expect_contains "$TMP/blog/posts/hello-statigen/index.html" 'class="k">int</span>'
expect_contains "$TMP/blog/posts/hello-statigen/index.html" 'class="s">&quot;Statigen&quot;</span>'
expect_contains "$TMP/blog/posts/hello-statigen/index.html" '<nav class="toc"'
expect_contains "$TMP/blog/posts/markdown-kitchen-sink/index.html" '<table>'
expect_contains "$TMP/blog/posts/markdown-kitchen-sink/index.html" 'text-align:center'
expect_contains "$TMP/blog/posts/markdown-kitchen-sink/index.html" 'class="footnotes"'
expect_contains "$TMP/blog/posts/markdown-kitchen-sink/index.html" 'type="checkbox" checked'
expect_contains "$TMP/blog/posts/markdown-kitchen-sink/index.html" '<del>yesterday&rsquo;s plan</del>'
expect_contains "$TMP/blog/posts/markdown-kitchen-sink/index.html" '<strong>bold with <em>italic</em> inside</strong>'
expect_contains "$TMP/blog/posts/markdown-kitchen-sink/index.html" 'Someone, probably'
expect_contains "$TMP/blog/posts/markdown-kitchen-sink/index.html" '<blockquote>'
expect_contains "$TMP/blog/posts/templates-and-filters/index.html" 'class="language-html"'
expect_contains "$TMP/blog/about/index.html" '<a href="https://example.com">Example</a>'
expect_contains "$TMP/blog/about/index.html" '<a href="/feed.xml">RSS feed</a>'

# --- site chrome ----------------------------------------------------------
expect_contains "$TMP/blog/index.html" 'href="/posts/"'
expect_contains "$TMP/blog/index.html" 'Welcome to the Journal'
expect_contains "$TMP/blog/posts/index.html" 'Page 1 of 2'
expect_contains "$TMP/blog/posts/page/2/index.html" 'Newer'
expect_contains "$TMP/blog/posts/page/2/index.html" 'Hello, Statigen'
expect_contains "$TMP/blog/posts/hello-statigen/index.html" 'href="/tags/cpp/"'
expect_contains "$TMP/blog/tags/index.html" 'href="/tags/markdown/"'
expect_contains "$TMP/blog/tags/cpp/index.html" 'Hello, Statigen'
expect_contains "$TMP/blog/notes/index.html" 'Notes'
expect_contains "$TMP/blog/404.html" '404'

# No duplicate tags rendered in the post header.
count=$(grep -o 'class="tag"' "$TMP/blog/posts/hello-statigen/index.html" | wc -l | tr -d ' ')
[ "$count" = "2" ] || fail "expected 2 tag links on the post, found $count"

# --- feeds and metadata ---------------------------------------------------
expect_contains "$TMP/blog/feed.xml" '<title type="text">Hello, Statigen</title>'
expect_contains "$TMP/blog/feed.xml" '<link rel="self"'
expect_contains "$TMP/blog/sitemap.xml" '<loc>https://example.com/posts/hello-statigen/</loc>'
expect_contains "$TMP/blog/sitemap.xml" '<loc>https://example.com/tags/cpp/</loc>'
expect_contains "$TMP/blog/robots.txt" 'Sitemap: https://example.com/sitemap.xml'

# --- minified build -------------------------------------------------------
"$STATIGEN" build -s examples/blog -o "$TMP/min" --minify >/dev/null 2>&1
expect_file "$TMP/min/index.html"
size_plain=$(wc -c <"$TMP/blog/index.html")
size_min=$(wc -c <"$TMP/min/index.html")
[ "$size_min" -lt "$size_plain" ] || fail "minified output is not smaller ($size_min vs $size_plain)"

# --- init scaffolding -----------------------------------------------------
"$STATIGEN" init "$TMP/newsite" >/dev/null
for f in statigen.toml content/index.md templates/base.html static/style.css; do
    expect_file "$TMP/newsite/$f"
done
"$STATIGEN" build -s "$TMP/newsite" --check-links >/dev/null 2>&1 ||
    fail "freshly scaffolded site does not build cleanly"
expect_file "$TMP/newsite/build/index.html"
expect_file "$TMP/newsite/build/posts/index.html"

# --- drafts are excluded by default, included with --drafts ---------------
mkdir -p "$TMP/newsite/content/posts"
cat >"$TMP/newsite/content/posts/draft-post.md" <<'EOF'
---
title: Secret Draft
date: 2026-05-01
draft: true
---
Unfinished thoughts.
EOF
expect_contains "$TMP/newsite/build/index.html" 'Build something fast'
expect_contains "$TMP/newsite/build/index.html" 'content/posts'

"$STATIGEN" build -s "$TMP/newsite" >/dev/null 2>&1
[ ! -e "$TMP/newsite/build/posts/draft-post/index.html" ] || fail "draft was published without --drafts"
"$STATIGEN" build -s "$TMP/newsite" --drafts >/dev/null 2>&1
expect_file "$TMP/newsite/build/posts/draft-post/index.html"
expect_contains "$TMP/newsite/build/posts/draft-post/index.html" 'Unfinished thoughts.'

# --- a build fills in a missing site -------------------------------------
mkdir -p "$TMP/blank"
"$STATIGEN" build -s "$TMP/blank" >/dev/null 2>&1 ||
    fail "building an empty folder should create a starter site"
for f in statigen.toml content/index.md templates/base.html static/style.css; do
    expect_file "$TMP/blank/$f"
done
expect_file "$TMP/blank/build/index.html"

# Directories are created even when the configuration already exists.
mkdir -p "$TMP/sparse"
printf 'title = "Sparse"\n' >"$TMP/sparse/statigen.toml"
"$STATIGEN" build -s "$TMP/sparse" >/dev/null 2>&1 || fail "sparse site does not build"
for d in content templates static; do
    [ -d "$TMP/sparse/$d" ] || fail "build did not create $d/"
done

# An existing site gains no new files beyond its output.
before=$(find "$TMP/newsite" -path "*/build" -prune -o -type f -print | wc -l)
"$STATIGEN" build -s "$TMP/newsite" >/dev/null 2>&1
after=$(find "$TMP/newsite" -path "*/build" -prune -o -type f -print | wc -l)
[ "$before" = "$after" ] || fail "build added files to an existing site ($before -> $after)"

echo "All site tests passed."
