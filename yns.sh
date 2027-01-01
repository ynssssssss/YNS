#!/bin/sh
# Experimental C++17 host build for Linux and macOS.
set -eu
root=$(CDPATH='' cd "$(dirname "$0")" && pwd)
out="$root/build/posix"
mkdir -p "$out"
compile() {
    "${CXX:-c++}" -std=c++17 -O2 -pthread -I"$root/src" "$@"
}
bootstrap() {
    compile "$root/bootstrap/stage0.cpp" -o "$out/stage0"
    previous=stage0
    for pass in first second third; do
        "$out/$previous" "$root/bootstrap/seed.yns" native > "$out/$pass.cpp"
        if [ "$pass" != third ]; then compile "$out/$pass.cpp" -o "$out/$pass"; fi
        previous=$pass
    done
    cmp "$out/second.cpp" "$out/third.cpp"
    cp "$out/second" "$out/ynsc"
    compile "$root/agent/main.cpp" -o "$out/agent"
}
op=${1:-help}
case "$op" in
    bootstrap) bootstrap; exit ;;
    skill) cat "$root/skills/yns/SKILL.md"; exit ;;
    serve|check|test|build|run) shift ;;
    *) echo 'sh yns.sh bootstrap|serve|check|test|build|run|skill [file]' >&2; exit 2 ;;
esac
if [ ! -x "$out/ynsc" ] || [ ! -x "$out/agent" ]; then bootstrap; fi
if [ "$op" = serve ]; then exec "$out/agent" serve; fi
source=${1:?Expected a YNS source file}
shift
case "$source" in *.yns) ;; *) echo 'Expected .yns' >&2; exit 2 ;; esac
dir=$(dirname "$source")/build/posix
mkdir -p "$dir"
target="$dir/$(basename "$source" .yns).$op"
mode=native
if [ "$op" = test ]; then mode=test; fi
"$out/ynsc" "$source" "$mode" > "$target.cpp"
if [ "$op" = check ]; then compile -fsyntax-only "$target.cpp"; exit; fi
if grep -q '^#include "sqlite.hpp"' "$target.cpp"; then
    compile "$target.cpp" -o "$target" -lsqlite3
else
    compile "$target.cpp" -o "$target"
fi
if [ "$op" = build ]; then printf '%s\n' "$target"; else exec "$target" "$@"; fi
