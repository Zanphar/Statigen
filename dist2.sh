#!/usr/bin/env sh
# Packages the source distribution: src/, tests/, the example site, the build
# scripts and the documentation -> dist/statigen-<version>-source.zip
#
#   ./dist2.sh
#
# No compiled output is included, so the archive builds from scratch with
# ./build.sh or build.bat. The version is read from src/common.hpp, the same
# constant `statigen --version` prints.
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

NAME="statigen-$VERSION-source"
STAGE="dist/$NAME"

# --------------------------------------------------------------- preflight
[ -d src ] || die "src/ is missing"
[ -d tests ] || die "tests/ is missing"
[ -d assets ] || die "assets/ is missing"
[ -f assets/statigen.ico ] || die "assets/statigen.ico is missing; regenerate it with tools/make_icon.cpp"
[ -d tools ] || die "tools/ is missing"
for file in CMakeLists.txt build.sh build.bat release.sh; do
    [ -f "$file" ] || die "$file is missing"
done
for doc in README.md CHANGES.md LICENSE.md; do
    [ -f "bin/$doc" ] || die "bin/$doc is missing; the documentation lives in bin/"
done

# ------------------------------------------------------------------- stage
rm -rf "$STAGE"
mkdir -p "$STAGE"

cp -R src "$STAGE/src"
cp -R tests "$STAGE/tests"
cp -R assets "$STAGE/assets"
cp -R tools "$STAGE/tools"
if [ -d examples ]; then
    cp -R examples "$STAGE/examples"
fi
for file in CMakeLists.txt build.sh build.bat release.sh; do
    cp "$file" "$STAGE/$file"
done
# The documentation sits with the binaries in bin/; a source archive should have
# it at the root, next to CMakeLists.txt.
for doc in README.md CHANGES.md LICENSE.md; do
    cp "bin/$doc" "$STAGE/$doc"
done

# Never ship build output, debug files or editor noise copied from a working tree.
find "$STAGE" -type d \( -name build -o -name .cache -o -name .git \) -prune -exec rm -rf {} + 2>/dev/null || true
find "$STAGE" -type f \( -name '*.pdb' -o -name '*.o' -o -name '*.obj' -o -name '*.exe' \
    -o -name '.DS_Store' -o -name 'Thumbs.db' \) -exec rm -f {} + 2>/dev/null || true

COUNT="$(find "$STAGE" -type f | wc -l | tr -d ' ')"
[ "$COUNT" -gt 0 ] || die "nothing to package"

# ----------------------------------------------------------------- archive
# Always .zip, whatever the host: this archive is meant to be uploaded as-is.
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

ARCHIVE="dist/$NAME.zip"
rm -f "$ARCHIVE"
make_zip || die "no zip tool available; run dist2.bat instead"

rm -rf "$STAGE"

SIZE="$(wc -c <"$ARCHIVE" | tr -d ' ')"
echo "Statigen $VERSION"
echo "  archive  $ARCHIVE"
echo "  contents $COUNT files from src/, tests/, assets/, tools/, examples/ and the build scripts, $SIZE bytes"
