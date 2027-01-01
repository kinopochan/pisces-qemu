#!/bin/bash
# emu.sh プログラム.bin [-b] [-n 数] [-d 絵] [-D 絵] [-s 文字] [-w 出力.f32] -- 試験用。~/64bit/emu/emu と同じ書き方で QEMU を走らせる (-n は見ない)
Q=${QEMU:-$(dirname "$(readlink -f "$0")")/build/qemu-system-pisces}; M=kinocom93,test=on; A=(); S=
while [ $# -gt 0 ]; do case $1 in -b) ;; -n) shift ;; -d) A+=(-drive "if=sd,format=raw,file=$2,snapshot=on"); shift ;; -D) A+=(-drive "if=sd,format=raw,file=$2"); shift ;; -s) S=$2; shift ;; -w) M+=,wav=$2; shift ;; *) P=$1 ;; esac; shift; done
if [ -n "$S" ]; then { printf %s "$S"; sleep ${T:-60}; } | exec $Q -M $M -display none -monitor none -serial stdio -kernel "$P" "${A[@]}"; else exec $Q -M $M -display none -monitor none -serial stdio -kernel "$P" "${A[@]}" < /dev/null; fi
