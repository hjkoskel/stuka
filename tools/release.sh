#!/bin/sh
# Stuka - a side-view dive bomber game.
# Copyright (C) 2026  Stuka authors
# Licensed under the GNU GPL version 3 or later; see COPYING.
#
# Builds the release packages:
#
#   tools/release.sh [linux] [windows] [web] [all]     (default: all)
#
#   dist/stuka-VERSION-linux-x86_64.tar.gz   stuka + data/, raylib linked in
#   dist/stuka-VERSION-windows-x86_64.zip    stuka.exe + data/, no DLLs
#   dist/stuka-VERSION-web.zip               index.html, index.js/.wasm/.data
#   docs/                                    the same web files, for GitHub
#                                            Pages (served from /docs)
#
# VERSION is the first line of the file VERSION. Each package also holds
# README.md, HISTORY.md, COPYING and data/CREDITS.txt.
#
# raylib is built from its source, pinned below (downloaded once into
# build/deps/), so a release never depends on the raylib installed on the
# build machine.
#
# Toolchains, looked for in this order:
#   linux    $CC (default cc); needs the X11 and OpenGL headers
#   windows  x86_64-w64-mingw32-gcc, else zig (zig cc -target
#            x86_64-windows-gnu)
#   web      emcc on the PATH (activate emsdk first), else the official
#            emscripten/emsdk container through podman or docker
#            ($EMSDK_IMAGE, default docker.io/emscripten/emsdk:7.0.5)
#
# Every build is from clean objects of its own in build/release/TARGET/;
# the normal development build (make) is left alone. make test is not run
# here: run it before tagging a release (make release does both).
set -eu
cd "$(dirname "$0")/.."

RAYLIB_VERSION=6.2
RAYLIB_SHA256=df7a13129b1bec9e73a6962efff170beba310ee6eab8f94cd000b7316b4db5ee
RAYLIB_URL=https://github.com/raysan5/raylib/archive/refs/tags/$RAYLIB_VERSION.tar.gz
EMSDK_IMAGE=${EMSDK_IMAGE:-docker.io/emscripten/emsdk:7.0.5}

VERSION=$(head -n 1 VERSION | tr -d ' \r\n')
DEPS=build/deps
RAYLIB_SRC=$DEPS/raylib-$RAYLIB_VERSION/src
REL=build/release
DIST=dist
PAGES=docs           # the web build for GitHub Pages

# the game sources, as the Makefile has them (plat_raylib.c is C99)
GAME_SRC=$(ls src/*.c | grep -v 'src/plat_')
DOCS="README.md HISTORY.md COPYING"
GAME_CFLAGS="-DSTUKA_VERSION=\"$VERSION\""

say() { printf '== %s\n' "$*"; }
die() { printf 'release: %s\n' "$*" >&2; exit 1; }
have() { command -v "$1" >/dev/null 2>&1; }

sha256() {
    if have sha256sum; then sha256sum "$1" | cut -d' ' -f1
    else shasum -a 256 "$1" | cut -d' ' -f1; fi
}

fetch_raylib() {
    [ -f "$RAYLIB_SRC/raylib.h" ] && return
    mkdir -p "$DEPS"
    tgz=$DEPS/raylib-$RAYLIB_VERSION.tar.gz
    if [ ! -f "$tgz" ]; then
        say "downloading raylib $RAYLIB_VERSION"
        curl -fsSL -o "$tgz.part" "$RAYLIB_URL"
        mv "$tgz.part" "$tgz"
    fi
    [ "$(sha256 "$tgz")" = "$RAYLIB_SHA256" ] || die "$tgz: checksum mismatch"
    tar -xzf "$tgz" -C "$DEPS"
}

# the generated sine table (src/trig_tab.c) and the sprites come from the
# normal build
prepare() {
    make -s src/trig_tab.c data/gfx/sprites.spr
}

# build_raylib DIR CC AR CFLAGS...: compiles raylib into DIR/libraylib.a
# (DIR is in build/deps/, which make clean keeps)
build_raylib() {
    rl_dir=$1; rl_cc=$2; rl_ar=$3; shift 3
    RAYLIB_LIB=$rl_dir/libraylib.a
    [ -f "$RAYLIB_LIB" ] && return
    mkdir -p "$rl_dir"
    mods="rcore rshapes rtextures rtext rmodels raudio"
    case "$*" in *PLATFORM_DESKTOP*) mods="$mods rglfw";; esac
    for m in $mods; do
        # shellcheck disable=SC2086
        $rl_cc -c "$RAYLIB_SRC/$m.c" -o "$rl_dir/$m.o" -O2 -std=gnu99 -w -fno-strict-aliasing \
            -I"$RAYLIB_SRC" -I"$RAYLIB_SRC/external/glfw/include" "$@"
    done
    # shellcheck disable=SC2086
    $rl_ar rcs "$rl_dir/libraylib.a" "$rl_dir"/*.o
}

# build_game DIR CC OUT LDFLAGS...: the game, objects in DIR/obj, linked
# with the raylib that build_raylib last built (RAYLIB_LIB)
build_game() {
    g_dir=$1; g_cc=$2; g_out=$3; shift 3
    mkdir -p "$g_dir/obj"
    objs=
    for s in $GAME_SRC; do
        o=$g_dir/obj/$(basename "$s" .c).o
        # shellcheck disable=SC2086
        $g_cc -c "$s" -o "$o" -std=c89 -O2 -Wall -Wno-overlength-strings $GAME_CFLAGS
        objs="$objs $o"
    done
    $g_cc -c src/plat_raylib.c -o "$g_dir/obj/plat_raylib.o" -std=c99 -O2 -Wall -I"$RAYLIB_SRC" $GAME_CFLAGS
    # shellcheck disable=SC2086
    $g_cc -o "$g_out" $objs "$g_dir/obj/plat_raylib.o" "$RAYLIB_LIB" "$@"
}

# stage DIR: the files that go next to the program
stage() {
    rm -rf "$1"
    mkdir -p "$1"
    cp -R data "$1/data"
    # shellcheck disable=SC2086
    cp $DOCS "$1/"
}

# ---------------------------------------------------------------- linux

release_linux() {
    cc=${CC:-cc}
    have "$cc" || die "linux: no C compiler ($cc)"
    say "linux x86_64 with $cc"
    dir=$REL/linux
    rm -rf "$dir/obj"
    build_raylib "$DEPS/raylib-$RAYLIB_VERSION-linux" "$cc" ar -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 \
        -D_GNU_SOURCE -D_GLFW_X11 -fPIC
    name=stuka-$VERSION-linux-x86_64
    stage "$dir/$name"
    build_game "$dir" "$cc" "$dir/$name/stuka" -lGL -lm -lpthread -ldl -lrt -lX11
    strip "$dir/$name/stuka" 2>/dev/null || true
    mkdir -p "$DIST"
    tar -czf "$DIST/$name.tar.gz" -C "$dir" "$name"
    say "$DIST/$name.tar.gz"
}

# ---------------------------------------------------------------- windows

release_windows() {
    if have x86_64-w64-mingw32-gcc; then
        cc=x86_64-w64-mingw32-gcc
        ar=x86_64-w64-mingw32-ar
        windres=x86_64-w64-mingw32-windres
    elif have zig; then
        cc="zig cc -target x86_64-windows-gnu"
        ar="zig ar"
        windres=
    else
        die "windows: needs x86_64-w64-mingw32-gcc or zig"
    fi
    say "windows x86_64 with $cc"
    dir=$REL/windows
    rm -rf "$dir/obj"
    build_raylib "$DEPS/raylib-$RAYLIB_VERSION-windows" "$cc" "$ar" -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 \
        -D_WIN32_WINNT=0x0601 -DUNICODE
    name=stuka-$VERSION-windows-x86_64
    stage "$dir/$name"
    build_game "$dir" "$cc" "$dir/$name/stuka.exe" -lopengl32 -lgdi32 -lwinmm -lshell32 \
        -Wl,--subsystem,windows
    rm -f "$dir/$name/stuka.pdb"
    mkdir -p "$DIST"
    (cd "$dir" && rm -f "../../../$DIST/$name.zip" && zip -qr "../../../$DIST/$name.zip" "$name")
    say "$DIST/$name.zip"
}

# ---------------------------------------------------------------- web

# build_web: compiles and links with emcc (on the PATH: in emsdk or in
# its container) into build/release/web/out/
build_web() {
    dir=$REL/web
    rm -rf "$dir/obj" "$dir/out"
    mkdir -p "$dir/obj" "$dir/out"
    build_raylib "$DEPS/raylib-$RAYLIB_VERSION-web" emcc emar -DPLATFORM_WEB -DGRAPHICS_API_OPENGL_ES2
    # data/ is preloaded into the in-memory file system as /data; the save
    # file goes beside it and is kept in localStorage (plat_raylib.c)
    build_game "$dir" emcc "$dir/out/index.html" \
        -sUSE_GLFW=3 -sASYNCIFY -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB \
        -sSTACK_SIZE=1MB -sEXPORTED_RUNTIME_METHODS=FS,UTF8ToString -sFORCE_FILESYSTEM=1 \
        --preload-file data@/data --shell-file tools/web/shell.html
}

release_web() {
    if have emcc; then
        say "web with $(command -v emcc)"
        build_web
    else
        eng=
        for e in podman docker; do
            if have $e; then eng=$e; break; fi
        done
        [ -n "$eng" ] || die "web: needs emcc (emsdk) or podman/docker for $EMSDK_IMAGE"
        say "web with emcc in $EMSDK_IMAGE ($eng)"
        mkdir -p "$DEPS/emcache"
        uid="-u $(id -u):$(id -g)"
        [ $eng = podman ] && uid="--userns=keep-id"
        # shellcheck disable=SC2086
        $eng run --rm $uid -v "$PWD:/src:Z" -w /src -e EM_CACHE=/src/$DEPS/emcache \
            "$EMSDK_IMAGE" sh tools/release.sh web-build
    fi
    name=stuka-$VERSION-web
    rm -rf "$REL/web/$name"
    cp -R "$REL/web/out" "$REL/web/$name"
    # shellcheck disable=SC2086
    cp $DOCS "$REL/web/$name/"
    mkdir -p "$DIST"
    (cd "$REL/web" && rm -f "../../../$DIST/$name.zip" && zip -qr "../../../$DIST/$name.zip" "$name")
    say "$DIST/$name.zip  (serve the folder over http: file:// does not load)"
    publish_pages
}

# publish_pages: the web build into docs/, for GitHub Pages (which serves
# a repository's root or its docs/ folder). Only the game's own files
# there are replaced; anything else in docs/ is left alone. .nojekyll
# makes Pages serve the files as they are, without Jekyll.
publish_pages() {
    mkdir -p "$PAGES"
    for f in index.html index.js index.wasm index.data; do
        cp "$REL/web/out/$f" "$PAGES/$f"
    done
    : > "$PAGES/.nojekyll"
    say "$PAGES/ ready for GitHub Pages (commit it; Settings > Pages > branch, /docs)"
}

# ---------------------------------------------------------------- main

[ -n "$VERSION" ] || die "VERSION is empty"
if [ "${1:-}" = web-build ]; then          # inside the emsdk container
    build_web
    exit 0
fi
targets=${*:-all}
[ "$targets" = all ] && targets="linux windows web"
fetch_raylib
prepare
for t in $targets; do
    case $t in
    linux) release_linux;;
    windows) release_windows;;
    web) release_web;;
    *) die "unknown target $t (linux, windows, web, all)";;
    esac
done
