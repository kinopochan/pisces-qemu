#!/bin/bash
# collect-dlls.sh 出力フォルダ exe... -- exe と、それが使う DLL を1か所に集める (ほびこんの QEMU の同じ名前の物から)
#   import をたどって $MINGW_PREFIX/bin にある物だけを写す。そこにない物は Windows の DLL
set -e
O=$1; shift; B=${MINGW_PREFIX:?MSYS2 の UCRT64 か MINGW64 のシェルで走らせてください}/bin; mkdir -p "$O"; cp "$@" "$O/"; strip "${@/#/$O/}"; q=("$@"); seen=" "
add() { [ -f "$B/$1" ] || return 0; case "$seen" in *" $1 "*) return 0 ;; esac; seen="$seen$1 "; cp "$B/$1" "$O/"; q+=("$B/$1"); }
walk() { while [ ${#q[@]} -gt 0 ]; do f=${q[0]}; q=("${q[@]:1}"); for d in $(objdump -p "$f" | sed -n 's/^\s*DLL Name: //p'); do add "$d"; done; done; }
walk
# 今の MSYS2 の SDL2 は、走るときに SDL3.dll を読む薄い層。import には出ない
if grep -aq sdl2-compat "$O/SDL2.dll"; then [ -f "$B/SDL3.dll" ] || { echo "SDL3.dll がありません"; exit 1; }; add SDL3.dll; walk; fi
echo "DLL:$seen"
