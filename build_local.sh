#!/bin/bash
# build_local.sh [QEMU 9.2.3 のソース] -- Windows 版を手元で組む (前に作った物があれば上書き。card フォルダと card.img は残す)。MSYS2 の UCRT64 (または MINGW64) のシェルで走らせる
#   ソースの場所のはじめの値は、このスクリプトの隣の qemu-src。なければ取ってくる。できる物は dist-win/qemu-kinocom93-win64/
#   要る物: .github/workflows/build-win.yml の install の並び
set -e
H="$(cd "$(dirname "$0")" && pwd)"; Q="${1:-$H/qemu-src}"; D="$H/dist-win/qemu-kinocom93-win64"
[ -n "$MINGW_PREFIX" ] || { echo "MSYS2 の UCRT64 か MINGW64 のシェルで走らせてください"; exit 2; }
[ -f "$Q/VERSION" ] || git -c core.autocrlf=false clone --depth=1 --branch v9.2.3 https://github.com/qemu/qemu.git "$Q"      # submodule (ほかの機械の起動 ROM) は要らない
Q="$(cd "$Q" && pwd)"; bash "$H/apply.sh" "$Q"; mkdir -p "$Q/build-win"; cd "$Q/build-win"
[ -f build.ninja ] || ../configure --target-list=pisces-softmmu --enable-sdl --enable-png --enable-tools --disable-docs --disable-gtk --disable-slirp --disable-guest-agent --disable-werror
ninja ${J:+-j$J} qemu-system-pisces.exe qemu-img.exe
bash "$H/tools/collect-dlls.sh" "$D" qemu-system-pisces.exe qemu-img.exe
cp "$H/tools/win/kinocom93.bat" "$H/tools/win/README-win.txt" "$H/LICENSE" "$H/NOTICE.md" "$H/README.md" "$D/"; cp -R "$H/LICENSES" "$D/"; mkdir -p "$D/card" "$D/tools"; cp -R "$H/card/." "$D/card/"; cp "$H/tools/mkskk.py" "$H/tools/MISAKI.HFN" "$D/tools/"
echo "できました: $D"; ls "$D"
