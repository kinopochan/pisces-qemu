#!/bin/bash
# run.sh プログラム.bin [カードの絵かフォルダ] [QEMU の引数...] -- 窓を開いて走らせる。シリアルはこの端末
#   フォルダを渡すと、中身を入れたカードの絵を build/card.img に作る (その絵への書き込みは残るが、フォルダには戻らない。作り直すと消える)
H="$(cd "$(dirname "$0")" && pwd)"; P=${1:?使い方: run.sh プログラム.bin [カードの絵かフォルダ]}; C=$2; shift; shift; A=()
if [ -d "$C" ]; then
  I=$H/build/card.img; k=$(du -sm "$C" | cut -f1); rm -f "$I"; truncate -s $((k + k / 4 + 64))M "$I"; /usr/sbin/mkfs.vfat -F 32 "$I" > /dev/null; MTOOLS_SKIP_CHECK=1 mcopy -s -i "$I" "$C"/* ::/; C=$I
fi
[ -n "$C" ] && A+=(-drive "if=sd,format=raw,file=$C")
exec "$H/build/qemu-system-pisces" -M kinocom93,audiodev=snd -audiodev ${AUDIO:-sdl},id=snd -display sdl -serial mon:stdio -kernel "$P" "${A[@]}" "$@"
