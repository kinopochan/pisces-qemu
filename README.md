# kinocom93-qemu

自作コンピューター [Kinocom93](https://www.kinoko.pw/kinocom93/) の QEMU。CPU は自作の 64bit CPU「[Pisces](https://github.com/kinopochan/pisces)」。QEMU 9.2.3 に足す形 (`files/` と `qemu.patch`)。ライセンスは QEMU と同じ GPL v2 以降。

## Windows

- **組んである物**: Releases の `qemu-kinocom93-win64-*.zip`。広げて `kinocom93.bat` を動かすと、ほひ゛こんBASIC が立ち上がる。漢字変換の辞書の作り方などは、中の `README-win.txt` ([ここ](tools/win/README-win.txt) にもある)
- **手元で組む**: MSYS2 の UCRT64 (MINGW64 でもよい) のシェルで `./build_local.sh`。QEMU のソースは自分で取ってくる。要る物は `.github/workflows/build-win.yml` の install の並び。できる物は `dist-win/`
- **Releases に出す**: `v` で始まるタグを送ると、GitHub Actions が同じ `build_local.sh` で組んで zip を置く。`main` に送るたびにも組む (こちらは artifact だけ)

## Linux (WSL2 も)

    git clone --depth=1 --branch v9.2.3 https://github.com/qemu/qemu.git qemu
    ./build.sh                          # qemu/ へ写して組む -> build/qemu-system-pisces
    ./run.sh プログラム.bin [カードの絵かフォルダ]      # 窓を開いて走らせる (フォルダを渡すときは mtools と dosfstools が要る)
    ./emu.sh -b プログラム.bin -d 絵 -s 文字            # 試験用。窓なし、終わったら終了コードを返す

## 引数

- `-kernel` は番地 0 から置く生のバイト列 (`cc.sh` の作る `.bin`)。カードは `-drive if=sd,format=raw,file=絵`。音は `-M kinocom93,audiodev=名前 -audiodev sdl,id=名前`
- `-M kinocom93,wav=出力.f32` で、音を 48kHz の生の値 (f32 x 2) で書き出す
- `-M kinocom93,test=on` で、+0x10070 への書き込みか、自分自身へのジャンプで終わる (試験用)

## 本物と違う所

- **速さは合わせていない** (時計だけ合っている)。キャッシュや待ち時間もないので、サイクル数を測る物には使えない
- 文字の画面とそのビットマップは、本物では読めないが、ここでは読める
- 自己書き換えは、`fence.i` なしでもすぐ効く
- 走査線の割り込みは、PC が混んでいると遅れる。受けてから 1ms の間に書いた画面の設定は、頼まれた線で書いたことにしている (数ミリ秒より遅れると、そのコマは乱れる)
- 音の割り込みは 1ms ごとにまとめて来る。数と音の並びは変わらない

## 作り

| ファイル | 中身 |
|---|---|
| `files/target/pisces/translate.c` | 翻訳器。一口命令は TCG のベクトルに |
| `files/target/pisces/ops.h` `fp.h` `ftab.h` | 命令の表と、小数の正解。公開版の `emu/` と同じ物 (手で直さない) |
| `files/target/pisces/fphelper.c` | 小数。ふつうの大きさの値だけなら PC の命令でまとめて、それ以外は `fp.h` で |
| `files/hw/pisces/kinocom93.c` | 画面、キーボード、SD カード、音、シリアル、割り込み |
| `qemu.patch` | コードと変数が同じ 4KB にあるときの書き込みを軽くする 。命令があるかを、64 バイトごとに見る |
| `build_local.sh` `tools/` | Windows 版を組む、DLL を集める、`kinocom93.bat` |
| `card/` | zip に入れるカードの中身。ほひ゛こんBASIC for Kinocom93 (組んだ物) と見本 |
| `tools/mkskk.py` | 漢字変換の辞書 `SKK.DIC` を作る |
| `test/` | (手元の道具が要る) `gfx.sh` 画面9通りの照合、`shot.sh` 決まった秒数の画面を撮る、`speed.sh` 速さ |

ライセンスともとになった物は `NOTICE.md`。
