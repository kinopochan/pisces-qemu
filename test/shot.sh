#!/bin/bash
# shot.sh プログラム.bin 絵.ppm 秒 [QEMU の引数...] -- 走らせて、その秒数の後の画面を撮る。KEYS="秒:キー ..." で打つ (sendkey の書き方)
P=$1 O=$2 S=$3; shift 3; T=0
{ for k in $KEYS; do sleep $(echo "${k%%:*} - $T" | bc); T=${k%%:*}; echo "sendkey ${k#*:}"; done; sleep $(echo "$S - $T" | bc); echo "screendump $O"; sleep 0.5; echo quit; } | \
  timeout $((S + 20)) "$(dirname "$0")/../build/qemu-system-pisces" -display none -serial "file:$O.ser" -monitor stdio -kernel "$P" "$@" > "$O.mon" 2>&1
