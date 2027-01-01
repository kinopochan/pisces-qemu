#!/bin/bash
# build.sh -- 写して組む。できる物は build/qemu-system-pisces
set -e
H="$(cd "$(dirname "$0")" && pwd)"; "$H/apply.sh"; mkdir -p "$H/build"; cd "$H/build"
[ -f build.ninja ] || ../qemu/configure --target-list=pisces-softmmu --disable-docs --disable-gtk --enable-sdl --enable-png --disable-slirp --disable-guest-agent --disable-tools --disable-werror
ninja ${J:+-j$J} qemu-system-pisces
