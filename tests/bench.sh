#!/usr/bin/env bash
# Generates a synthetic site and reports wall-clock build time.
# Usage: tests/bench.sh [pages]
set -euo pipefail

cd "$(dirname "$0")/.."
STATIGEN="${STATIGEN:-./bin/statigen.exe}"
[ -f "$STATIGEN" ] || STATIGEN="./bin/statigen"
[ -f "$STATIGEN" ] || { echo "build the generator first: ./build.sh"; exit 1; }

N="${1:-1000}"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

mkdir -p "$TMP/content/posts" "$TMP/templates" "$TMP/static"
cp -r examples/blog/templates/. "$TMP/templates/"
cp -r examples/blog/static/. "$TMP/static/"

cat >"$TMP/statigen.toml" <<'EOF'
title = "Bench"
description = "Synthetic benchmark site"
base_url = "https://example.com"
author = "Bench"
[build]
pretty_urls = true
EOF

for i in $(seq 1 "$N"); do
    month=$(printf '%02d' $(((i % 12) + 1)))
    day=$(printf '%02d' $(((i % 28) + 1)))
    {
        printf -- '---\n'
        printf 'title: Post number %s\n' "$i"
        printf 'date: 2026-%s-%s\n' "$month" "$day"
        printf 'tags: [tag%s, perf]\n' $((i % 20))
        printf 'description: Synthetic post %s.\n' "$i"
        printf -- '---\n\n'
        printf 'Body text with **bold**, a [link](/about/) and `code`.\n\n'
        printf '## Section one\n\nLorem ipsum dolor sit amet, consectetur adipiscing elit.\n\n'
        printf '```cpp\nint main() { return 0; }\n```\n\n'
        printf '## Section two\n\n- one\n- two\n- three\n'
    } >"$TMP/content/posts/2026-$month-$day-post-$i.md"
done

start=$(date +%s%N)
"$STATIGEN" build -s "$TMP" >/dev/null
end=$(date +%s%N)
ms=$(((end - start) / 1000000))
files=$(find "$TMP/build" -type f | wc -l | tr -d ' ')

printf 'built %s content pages in %s ms (%s output files)\n' "$N" "$ms" "$files"
