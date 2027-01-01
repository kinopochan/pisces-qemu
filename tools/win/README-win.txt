Kinocom93 の QEMU (Windows 64bit)

kinocom93.bat を動かすと、ほひ゛こんBASIC が立ち上がる
  FILES で見本の一覧。RUN "HORU" (ゲーム)、RUN "MUSIC"、RUN "BALLS"、RUN "MANDEL" など。止めるのは Ctrl+C
  SAVE "名前" で保存、LIST で中身
ほかのプログラムは、card フォルダに置いて、.bin を kinocom93.bat の上に落とす

日本語入力 (F10 か Ctrl+Space で入/切) の漢字変換には、辞書 card\PISCES\SKK.DIC が要る。付いていないので、自分で作る
  1. https://github.com/skk-dev/dict から SKK-JISYO.L を取ってくる (GPL v2 以降)
  2. Python で: python tools\mkskk.py SKK-JISYO.L card\PISCES\SKK.DIC
  3. card.img があれば消して、kinocom93.bat を動かす (下の注意も見る)
  辞書がなくても、かなは打てる

- はじめの1回に、card フォルダから card.img (カードの中身) を作る。プログラムが保存した物は card.img に入り、card フォルダには戻らない
- card フォルダを変えたら、card.img を消してからもう一度動かす。消すと、保存した物も消える
- 窓からマウスが出なくなったら Ctrl+Alt+G。全画面は Ctrl+Alt+F
