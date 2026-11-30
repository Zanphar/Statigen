#!/usr/bin/env sh
# Cuts a release in one step: bumps the version everywhere it is written down,
# turns the Unreleased changelog section into a dated version heading, rebuilds
# both executables and packages the archive.
#
#   ./release.sh 1.1.0            an explicit version
#   ./release.sh patch            patch, minor or major, from the current version
#   ./release.sh --dry-run patch  show what would change; edit, build and package nothing
#
# The version of record is kVersion in src/common.hpp; this script keeps
# CMakeLists.txt, both Windows resource scripts and CHANGES.md in step with it.
# The build and package steps call ./build.sh --all and ./dist.sh.
set -eu

cd "$(dirname "$0")"

die() {
    echo "error: $1" >&2
    exit 1
}

CURRENT="$(sed -n 's/.*kVersion = "\([^"]*\)".*/\1/p' src/common.hpp | head -n 1)"
[ -n "$CURRENT" ] || die "could not read kVersion from src/common.hpp"

DRY_RUN=0
REQUEST=""
for arg in "$@"; do
    case "$arg" in
        --dry-run) DRY_RUN=1 ;;
        -h | --help)
            echo "usage: ./release.sh [--dry-run] <version|major|minor|patch>"
            exit 0
            ;;
        -*)
            echo "error: unknown option: $arg" >&2
            exit 2
            ;;
        *)
            if [ -n "$REQUEST" ]; then
                echo "usage: ./release.sh [--dry-run] <version|major|minor|patch>" >&2
                exit 2
            fi
            REQUEST="$arg"
            ;;
    esac
done
if [ -z "$REQUEST" ]; then
    echo "usage: ./release.sh [--dry-run] <version|major|minor|patch>" >&2
    exit 2
fi

case "$REQUEST" in
    major | minor | patch)
        major="${CURRENT%%.*}"
        rest="${CURRENT#*.}"
        minor="${rest%%.*}"
        patch="${rest#*.}"
        case "$REQUEST" in
            major)
                major=$((major + 1))
                minor=0
                patch=0
                ;;
            minor)
                minor=$((minor + 1))
                patch=0
                ;;
            patch) patch=$((patch + 1)) ;;
        esac
        NEW="$major.$minor.$patch"
        ;;
    *) NEW="$REQUEST" ;;
esac

printf '%s' "$NEW" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' ||
    die "not a version number: $NEW (expected MAJOR.MINOR.PATCH)"
[ "$NEW" != "$CURRENT" ] || die "the version is already $NEW"

# ----------------------------------------------------------------- changelog
grep -qx '## Unreleased' CHANGES.md || die "CHANGES.md has no '## Unreleased' section"
UNRELEASED_BODY="$(awk '/^## Unreleased$/{inside=1; next} /^## /{inside=0} inside' CHANGES.md |
    tr -d '[:space:]')"
[ -n "$UNRELEASED_BODY" ] || die "the Unreleased section is empty; nothing to release"

DATE="$(date +%Y-%m-%d)"
RC_VERSION="$(printf '%s' "$NEW" | sed 's/\./,/g'),0"
DASH="$(printf '\342\200\224')"

if [ "$DRY_RUN" -eq 1 ]; then
    echo "Dry run: Statigen $CURRENT -> $NEW ($DATE)"
    echo "  src/common.hpp  CMakeLists.txt  assets/statigen.rc  assets/statigen-studio.rc"
    echo "  CHANGES.md      Unreleased would become ## $NEW $DASH $DATE"
    echo "Nothing written; no build or package run."
    exit 0
fi

TMP="$(mktemp)"
trap 'rm -f "$TMP"' EXIT

awk -v version="$NEW" -v date="$DATE" -v dash="$DASH" '
    /^## Unreleased$/ {
        print "## Unreleased"
        print ""
        print "## " version " " dash " " date
        next
    }
    { print }
' CHANGES.md >"$TMP"
mv "$TMP" CHANGES.md

# ------------------------------------------------------------------- version
sed "s/\(constexpr const char\* kVersion = \"\)[^\"]*\"/\1$NEW\"/" \
    src/common.hpp >"$TMP"
mv "$TMP" src/common.hpp

sed "s/^project(statigen VERSION [0-9][0-9.]*/project(statigen VERSION $NEW/" \
    CMakeLists.txt >"$TMP"
mv "$TMP" CMakeLists.txt

for rc in assets/statigen.rc assets/statigen-studio.rc; do
    sed \
        -e "s/^FILEVERSION .*/FILEVERSION $RC_VERSION/" \
        -e "s/^PRODUCTVERSION .*/PRODUCTVERSION $RC_VERSION/" \
        -e "s/\"FileVersion\", \"[0-9.]*\"/\"FileVersion\", \"$NEW.0\"/" \
        -e "s/\"ProductVersion\", \"[0-9.]*\"/\"ProductVersion\", \"$NEW\"/" \
        "$rc" >"$TMP"
    mv "$TMP" "$rc"
done

echo "Statigen $CURRENT -> $NEW ($DATE)"
echo "  src/common.hpp  CMakeLists.txt  assets/statigen.rc  assets/statigen-studio.rc"
echo "  CHANGES.md      Unreleased is now ## $NEW $DASH $DATE"
echo
echo "Building both executables ..."
./build.sh --all
echo
echo "Packaging the release ..."
./dist.sh
