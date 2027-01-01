# ライセンスと、もとになった物

- QEMU 9.2.3 に足すファイル (`files/`、`qemu.patch`) は、QEMU と同じ **GPL v2 以降** (`LICENSE`)
- `files/target/pisces/` の `ops.h` `fp.h` `ftab.h` は、[pisces](https://github.com/kinopochan/pisces) の `emu/` と同じ物。もとは 0BSD
- `files/hw/pisces/k93_font.h` は、門真なむ (Num Kadoma) さんの**美咲フォント** <http://littlelimit.net/> の字形。自由に使えて配れる (`LICENSES/misaki.txt`)
- Windows 版の zip に入っている DLL (SDL、GLib など) は MSYS2 の物で、それぞれのライセンスに従う。Windows 版の QEMU のソースは、このリポジトリと、QEMU 9.2.3 <https://github.com/qemu/qemu/tree/v9.2.3>

## `card/` のプログラム

`card/PISCES/BASIC.BIN` (ほひ゛こんBASIC for Kinocom93) と `card/BASIC/` の見本は 0BSD。QEMU の一部ではなく、その上で動く別のプログラム。ソースは Kinocom93 本体を公開するときに一緒に出す予定。`BASIC.BIN` には、次の物が入っている

- FM 音源: Mitsutaka Okazaki さんの **emu2413** <https://github.com/digital-sound-antiques/emu2413> を元に組み直した物。MIT (`LICENSES/emu2413.txt`)
- カードの読み書き: ChaN さんの **FatFs** <http://elm-chan.org/fsw/ff/> (`LICENSES/fatfs.txt`)
- 文字: **美咲フォント** (`LICENSES/misaki.txt`) と **M+ BITMAP FONTS** (`LICENSES/mplus.txt`)。`tools/MISAKI.HFN` も美咲フォント
- LZE の展開: GORRY さんの **LZE** <https://gorry.haun.org/pw/?lze> の形式とアルゴリズム

漢字変換の辞書は入れていない (SKK の辞書は GPL v2 以降。作り方は `tools/win/README-win.txt`)
