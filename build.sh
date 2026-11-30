#!/usr/bin/env sh
# Builds the self-contained Statigen executables into bin/ without CMake.
#   ./build.sh              -> bin/statigen          (command line)
#   ./build.sh --gui        -> bin/statigen-studio   (native GUI)
#   ./build.sh --all        -> both
set -eu

CXX="${CXX:-g++}"
mkdir -p bin

# README.md, CHANGES.md and LICENSE.md are the single sources; the copies in
# bin/ are what ships, so refresh them with every build.
sync_docs() {
    for doc in README.md CHANGES.md LICENSE.md; do
        if [ -f "$doc" ]; then
            cp "$doc" "bin/$doc"
        fi
    done
}

CORE_SRC="src/common.cpp src/config.cpp src/markdown.cpp src/highlight.cpp \
src/template.cpp src/site.cpp src/server.cpp src/scaffold.cpp src/themes.cpp"
GUI_SRC="src/gui/main.cpp src/gui/window.cpp src/gui/controller.cpp src/gui/draw.cpp"

# Windows needs winsock; everything else links it into libc.
PLATFORM_LIBS=""
GUI_PLATFORM_LIBS=""
# The application icon and version information are Windows resources; there is
# nothing to embed elsewhere.
ICON_RES=""
GUI_ICON_RES=""
case "$(uname -s 2>/dev/null || echo unknown)" in
    MINGW* | MSYS* | CYGWIN*)
        PLATFORM_LIBS="-lws2_32 -lshell32"
        GUI_PLATFORM_LIBS="-lws2_32 -lgdiplus -lcomctl32 -lshell32 -lole32"
        ICON_RES="assets/statigen.rc"
        GUI_ICON_RES="assets/statigen-studio.rc"
        ;;
    *)
        GUI_PLATFORM_LIBS=""
        ;;
esac

compile_cli() {
    out="$1"
    echo "compiling $out with $CXX ..."
    # shellcheck disable=SC2086
    "$CXX" -std=c++20 -O2 -Wall -Wextra \
        -o "$out" \
        src/main.cpp $CORE_SRC $ICON_RES \
        -static -static-libgcc -static-libstdc++ \
        ${PLATFORM_LIBS} ${EXTRA_LDFLAGS:-}
    echo "built $out"
    sync_docs
}

compile_gui() {
    out="$1"
    echo "compiling $out with $CXX ..."
    # shellcheck disable=SC2086
    "$CXX" -std=c++20 -O2 -Wall -Wextra -mwindows -Isrc -D_WIN32_WINNT=0x0601 -DUNICODE -D_UNICODE \
        -o "$out" \
        $GUI_SRC $CORE_SRC $GUI_ICON_RES \
        -static -static-libgcc -static-libstdc++ \
        ${PLATFORM_LIBS} ${GUI_PLATFORM_LIBS} ${EXTRA_LDFLAGS:-}
    echo "built $out"
    sync_docs
}

case "${1:-}" in
    --gui)
        shift
        compile_gui "${1:-bin/statigen-studio.exe}"
        ;;
    --all)
        compile_cli "bin/statigen.exe"
        compile_gui "bin/statigen-studio.exe"
        ;;
    --help | -h)
        sed -n '2,5p' "$0"
        ;;
    *)
        compile_cli "${1:-bin/statigen.exe}"
        ;;
esac
