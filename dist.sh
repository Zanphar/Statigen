#!/usr/bin/env sh
# Packages a release: everything in bin/ -> dist/statigen-<version>-<platform>.
#
#   ./dist.sh
#
# The version is read from src/common.hpp, the same constant `statigen
# --version` prints, and the packaged binary is asked to confirm it, so an
# archive can never be named after a version it does not contain.
# Windows builds become .zip files, everything else .tar.gz.
set -eu

cd "$(dirname "$0")"

die() {
    echo "error: $1" >&2
    exit 1
}

# ------------------------------------------------------------------ version
VERSION="$(sed -n 's/.*kVersion = "\([^"]*\)".*/\1/p' src/common.hpp | head -n 1)"
[ -n "$VERSION" ] || die "could not read kVersion from src/common.hpp"

CMAKE_VERSION="$(sed -n 's/^project(statigen VERSION \([0-9][0-9.]*\).*/\1/p' CMakeLists.txt | head -n 1)"
if [ -n "$CMAKE_VERSION" ] && [ "$CMAKE_VERSION" != "$VERSION" ]; then
    die "src/common.hpp says $VERSION but CMakeLists.txt says $CMAKE_VERSION"
fi

# ----------------------------------------------------------------- platform
case "$(uname -s 2>/dev/null || echo unknown)" in
    MINGW* | MSYS* | CYGWIN*) OS=windows ;;
    Darwin) OS=macos ;;
    Linux) OS=linux ;;
    *) OS="$(uname -s | tr '[:upper:]' '[:lower:]')" ;;
esac

case "$(uname -m 2>/dev/null || echo unknown)" in
    x86_64 | amd64 | AMD64) ARCH=x64 ;;
    aarch64 | arm64 | ARM64) ARCH=arm64 ;;
    i386 | i486 | i586 | i686) ARCH=x86 ;;
    *) ARCH="$(uname -m)" ;;
esac

PLATFORM="$OS-$ARCH"
NAME="statigen-$VERSION-$PLATFORM"
STAGE="dist/$NAME"

# --------------------------------------------------------------- preflight
[ -d bin ] || die "bin/ is missing; build the executables first"
for doc in README.md CHANGES.md LICENSE.md; do
    [ -f "bin/$doc" ] || die "bin/$doc is missing"
done

if [ -f bin/statigen.exe ]; then CLI=bin/statigen.exe; else CLI=bin/statigen; fi
[ -f "$CLI" ] || die "bin/ has no statigen executable; run ./build.sh"

# Refuse to ship a stale binary under a new version number.
if ! "$CLI" --version 2>/dev/null | grep -q " $VERSION"; then
    die "$CLI does not report version $VERSION; rebuild with ./build.sh --all"
fi

# ------------------------------------------------------------------- stage
rm -rf "$STAGE"
mkdir -p "$STAGE"

COUNT=0
for file in bin/*; do
    [ -f "$file" ] || continue
    case "$file" in
        *.pdb) continue ;;
    esac
    cp "$file" "$STAGE/"
    COUNT=$((COUNT + 1))
done
[ "$COUNT" -gt 0 ] || die "bin/ contains no files to package"

# ----------------------------------------------------------------- archive
make_zip() {
    if command -v zip >/dev/null 2>&1; then
        ( cd dist && zip -qr "$NAME.zip" "$NAME" )
        return 0
    fi
    if [ -x /c/Windows/System32/tar.exe ]; then
        /c/Windows/System32/tar.exe -a -c -f "dist/$NAME.zip" -C dist "$NAME"
        return 0
    fi
    if command -v powershell.exe >/dev/null 2>&1; then
        powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \
            "Compress-Archive -Path '$(cygpath -w "$STAGE")' -DestinationPath '$(cygpath -w "dist/$NAME.zip")' -Force" \
            >/dev/null
        return 0
    fi
    return 1
}

if [ "$OS" = "windows" ]; then
    ARCHIVE="dist/$NAME.zip"
    make_zip || die "no zip tool available; run dist.bat instead"
else
    ARCHIVE="dist/$NAME.tar.gz"
    tar -czf "$ARCHIVE" -C dist "$NAME"
fi

rm -rf "$STAGE"

SIZE="$(wc -c <"$ARCHIVE" | tr -d ' ')"
echo "Statigen $VERSION"
echo "  platform $PLATFORM"
echo "  archive  $ARCHIVE"
echo "  contents $COUNT files from bin/, $SIZE bytes"
