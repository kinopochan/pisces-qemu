#!/bin/bash
# speed.sh 作業場所 -- 速さを3つ (前もって作ったカードの絵 v.img と dn.img で): FMDSP の CPU%、DOOM の timedemo、bench
W=$1; H=$(dirname "$(readlink -f "$0")")
KEYS="1.5:ret" $H/shot.sh ~/64bit/sw/fmdsp/build/fmdsp.bin $W/f.ppm 12 -drive if=sd,format=raw,file=$W/v.img,snapshot=on; python3 -c "
from PIL import Image; Image.open('$W/f.ppm').crop((0,415,640,480)).save('$W/f.png')"
timeout 60 $H/../emu.sh ~/pisces-doom/build/doom.bin -d $W/dn.img 2>/dev/null | grep -ao "[0-9.]* fps"; $H/../emu.sh ~/64bit/sw/c/build/bench.bin | grep -v "1 by\|libr"
