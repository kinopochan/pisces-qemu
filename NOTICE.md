# ライセンスと、もとになった物

- QEMU 9.2.3 に足すファイル (`files/`、`qemu.patch`) は、QEMU と同じ **GPL v2 以降** (`LICENSE`)
- `files/target/pisces/` の `ops.h` `fp.h` `ftab.h` は、[pisces](https://github.com/kinopochan/pisces) の `emu/` と同じ物。もとは 0BSD
- `files/hw/pisces/k93_font.h` は、門真なむ (Num Kadoma) さんの**美咲フォント** <http://littlelimit.net/> の字形。自由に使えて配れる (`LICENSES/misaki.txt`)
- Windows 版の zip に入っている DLL (SDL、GLib など) は MSYS2 の物で、それぞれのライセンスに従う。Windows 版の QEMU のソースは、このリポジトリと、QEMU 9.2.3 <https://github.com/qemu/qemu/tree/v9.2.3>
