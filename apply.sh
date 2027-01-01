#!/bin/bash
# apply.sh [QEMU のソース] -- files/ を QEMU 9.2.3 のソースへ写し、機械を登録する。何度走らせてもよい
set -e
H="$(cd "$(dirname "$0")" && pwd)"; Q="${1:-$H/qemu}"
[ "$(cat "$Q/VERSION" 2>/dev/null)" = 9.2.3 ] || { echo "QEMU 9.2.3 のソースがありません: $Q"; exit 1; }
if command -v rsync > /dev/null; then rsync -rpc "$H/files/" "$Q/"; else cp -Rpu "$H/files/." "$Q/"; fi     # 中身が変わった物だけ (時刻だけで全部作り直しにしない)
ins() { grep -qF "$3" "$Q/$1" || sed -i "\\|$2|a $3" "$Q/$1"; }
ins target/meson.build "subdir('openrisc')" "subdir('pisces')"; ins hw/meson.build "subdir('openrisc')" "subdir('pisces')"
ins target/Kconfig "source openrisc/Kconfig" "source pisces/Kconfig"; ins hw/Kconfig "source openrisc/Kconfig" "source pisces/Kconfig"
grep -q QEMU_ARCH_PISCES "$Q/include/sysemu/arch_init.h" || sed -i '/QEMU_ARCH_LOONGARCH/a\    QEMU_ARCH_PISCES = (1 << 26),' "$Q/include/sysemu/arch_init.h"
if [ -n "$MSYSTEM" ]; then sed -i 's|"--find-links", f"file://{str(wheels_dir)}"|"--find-links", str(wheels_dir)|' "$Q/python/scripts/mkvenv.py"; fi     # MSYS2 の pip は file:// の形の場所を読めない
grep -q code_lines "$Q/accel/tcg/tb-maint.c" || { if command -v patch > /dev/null; then patch -p1 -d "$Q" < "$H/qemu.patch"; else (cd "$Q" && git apply -p1 "$H/qemu.patch"); fi; grep -q code_lines "$Q/accel/tcg/tb-maint.c"; }      # コードと変数が同じ 4KB にあるときの書き込みを軽くする
