#!/usr/bin/env python3
"""mkskk.py — SKK 辞書 (EUC-JP) を 細筆用の SKK.DIC (UTF-8) にする

  python3 mkskk.py SKK-JISYO.L SKK.DIC      元の辞書は https://github.com/skk-dev/dict

- 送りなし・送りあり両方を使う。送りありのよみは「かk」のように送りの最初のローマ字で
  終わる (SKK の決まり)。送りかなごとの候補ブロック `[く/書/]` は落とす
- 候補の注釈 (`;` 以降) と Lisp 式 (`(concat ...)` 等) の候補は落とす
- フォント (美咲) に無い字を含む候補も落とす
- 行を UTF-8 のバイト順に並べ替える。ime.c はこのファイルを
  二分探索で引く
- 先頭に出典とライセンスの 1 行 (`;` はかなより小さいので並び順を崩さない)

元の辞書は GPL v2 以降。SKK.DIC も同じ条件で、プログラムとは別のファイルとして
カードに置く。git にも入れない。配るときは GPL v2 の本文を添える。
"""
import os
import re
import struct
import sys


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    src, dst = sys.argv[1], sys.argv[2]
    text = open(src, 'rb').read().decode('euc_jisx0213', errors='replace')

    b = open(os.path.dirname(os.path.abspath(__file__)) + '/MISAKI.HFN', 'rb').read()
    n, at = struct.unpack('>II', b[8:16]); font = set(struct.unpack(f'>{n}I', b[at:at + 4 * n]))

    entries = {}
    for line in text.splitlines():
        if not line or line.startswith(';'):
            continue
        if ' /' not in line:
            continue
        yomi, rest = line.split(' /', 1)
        rest = re.sub(r'\[[^\]]*\]/', '', rest)     # 送りかなごとのブロック
        cands = []
        for c in rest.split('/'):
            c = c.split(';', 1)[0]
            if not c or c.startswith('(') or '�' in c:
                continue
            if any(ord(ch) not in font for ch in c):
                continue
            if c not in cands:
                cands.append(c)
        if cands:
            entries.setdefault(yomi, [])
            for c in cands:
                if c not in entries[yomi]:
                    entries[yomi].append(c)

    lines = [(y + ' /' + '/'.join(c) + '/').encode('utf-8') for y, c in entries.items()]
    lines.sort()
    head = (';; SKK.DIC for hosofude, from %s (GPL v2 or later, see COPYING)'
            % src.split('/')[-1]).encode('utf-8')
    with open(dst, 'wb') as f:
        f.write(head + b'\n' + b'\n'.join(lines) + b'\n')
    print(f'wrote {dst}: {len(lines)} entries, '
          f'{sum(len(l) + 1 for l in lines) + len(head) + 1} bytes')


if __name__ == '__main__':
    main()
