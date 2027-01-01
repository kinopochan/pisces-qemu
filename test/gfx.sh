#!/bin/bash
# gfx.sh -- 画面の設定9通り (~/64bit/sw/c/test/gfx.c) を、~/64bit のエミュレータ (回路と全画素で照合済み) の絵と比べる
cd "$(dirname "$0")"; R=~/64bit; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
one() { m=$1; $R/sw/c/cc.sh $W/g$m $R/sw/c/test/gfx.c -- -DMODE=$m || return; $R/emu/emu -b $W/g$m.bin -n 12000000 -p $W/e$m.ppm > /dev/null 2>&1 & ./shot.sh $W/g$m.bin $W/q$m.ppm 4; wait
  python3 - $W/q$m.ppm $W/e$m.ppm $m <<'P'
import sys
q=open(sys.argv[1],'rb').read(); i=0
for _ in range(3): i=q.index(b'\n',i)+1
q=q[i:]; e=open(sys.argv[2]).read().split()[4:]; n=640*480*3
assert len(q)==n and len(e)==n
bad=sum(any((q[k+c]&(0xfc if c==1 else 0xf8))!=int(e[k+c]) for c in range(3)) for k in range(0,n,3)); kinds=len(set(zip(e[::3],e[1::3],e[2::3])))
print(f'モード{sys.argv[3]}: {"合格" if not bad else "失敗 違う画素 %d"%bad} (色の種類 {kinds})')
P
}
for m in 0 1 2 3 4 5 6 7 8; do one $m & done; wait
