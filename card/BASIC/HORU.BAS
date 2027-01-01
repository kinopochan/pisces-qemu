10 ' HORU - 金塊をぜんぶ集めて、出てきたはしごで上へ逃げる
20 ' 矢印: 歩く、はしご    Z / X: 左 / 右の床を掘る (しばらくすると埋まる)
30 ' 面: 0 = 遠くの景色 (ゆっくり流れる)  1 = マップ  2, 3 = 人 (交互に描いて、描けた方を見せる)
40 ' マップ M(x,y): 0 空き 1 穴 3 はしご 4 棒 5 金塊 6 隠れたはしご 8 れんが 9 石
50 ' 人は I 番 (0 が自分): X Y 場所 (ドット) / D E 向き / H 最後に向いた方 / S 0 ふつう 1 落ちる 2 穴の中 3 はい上がる / T 待ち
60 ' 穴: A B 場所、C 埋まる時刻。L(x,y): 自分までの歩数。G: 0 残りの金塊 1 残りの人数 2 点 3 面 4 つかまった 6 題のデモ
70 ' K@: 押されているキー。28 右 29 左 30 上 31 下 1 Z 2 X (デモのときは 1800 からが代わりに押す)
100 U=&H8000000:DIM M(63,14),L(63,14),P(1000),Q(1000)
110 PMODE 0,2,640,240:PMODE 1,2,1024,240:PMODE 2,2:PMODE 3,2:CLS
120 FOR I=1 TO 3:PTRANS I,1:NEXT:LOCATE 54,18:PRINT "じゅんびちゅう..."
130 GOSUB 5000:GOSUB 6000
200 ' ---- 題
210 G(1)=3:G(2)=0:G(3)=1:G(6)=1:GOSUB 7000:X(0)=(RND(45)+7)*16
220 CLS:LOCATE 60,3:PRINT "H O R U":LOCATE 49,5:PRINT "金塊をぜんぶ集めて、上へ逃げろ":LOCATE 49,7:PRINT "矢印: 動く    Z X: 左右を掘る":LOCATE 54,9:PRINT "スペースで はじめる"
230 FOR J=1 TO 31:K@(J)=0:NEXT:GOTO 400
240 G(6)=0:G(2)=0:CLS
250 GOSUB 850
300 ' ---- 1面のはじめ
310 GOSUB 7000
320 CLS:GOSUB 1400:GOSUB 1500:LOCATE 60,6:PRINT "STAGE";G(3):FOR J=1 TO 60:VWAIT:NEXT:LOCATE 60,6:PRINT "         "
400 ' ---- 1コマ
405 IF G(6) THEN GOSUB 1800:IF KEY(32) THEN 240
407 IF G(6)=0 THEN GOSUB 1700
410 F=F+1:IF O>0 THEN O=O-1:IF O=0 THEN MUTE 0
420 FOR J=0 TO 15:IF C(J)>0 AND C(J)<=F THEN GOSUB 3600
430 NEXT:IF F MOD 8=0 THEN GOSUB 4000
440 FOR I=0 TO N:GOSUB 2000:NEXT
450 GOSUB 1500
460 IF G(4) THEN IF G(6) THEN 200
465 IF G(4) THEN 800
470 IF Y(0)<=0 THEN IF G(6) THEN 200
475 IF Y(0)<=0 THEN 900
480 GOTO 405
800 ' ---- つかまった、埋まった
810 BGMSTOP:FOR J=0 TO 40:TONE 0,150+J*12,J/4:VWAIT:NEXT:MUTE 0:G(1)=G(1)-1:IF G(1)>0 THEN GOSUB 7000:GOSUB 850:GOTO 320
820 GOSUB 1400:LOCATE 59,6:PRINT "GAME OVER":FOR J=1 TO 150:VWAIT:NEXT:CLS:GOTO 200
850 BGMPLAY 3,"[T150@14V9L8O2A>A<A>A<A>A<A>A<F>F<F>F<F>F<F>F<G>G<G>G<G>G<G>G<E>E<E>E<E>E<E>E]",4,"[T150@3V8L8O4A>CEC<A4>C4<FA>C<A>F4C4<GB>D<B>G4D4E<BG+B>E2]":RETURN
900 ' ---- 上へ逃げきった
910 G(2)=G(2)+1000:G(3)=G(3)+1:GOSUB 1400:LOCATE 60,6:PRINT "CLEAR!":FOR J=1 TO 60:TONE 0,200-J*2,2:VWAIT:NEXT:MUTE 0:GOTO 300
1400 IF G(6) THEN RETURN
1410 LOCATE 0,0:PRINT " SCORE";G(2);"  STAGE";G(3);"  のこり";G(1);"  金塊";G(0);"   ":RETURN
1500 ' ---- 描く。画面の切り替えとスクロールは、帰線のすぐ後にまとめて
1510 Z=X(0)-152:IF Z<0 THEN Z=0
1520 IF Z>704 THEN Z=704
1530 PLANE W:FILL (0,0),(319,239),0
1540 FOR I=N TO 0 STEP -1:J=(X(I)+8)/16:K=(Y(I)+8)/16:V=X(I)/8 AND 1:IF S(I)=1 OR M(J,K)=4 THEN V=3
1550 IF M(J,K)=3 AND D(I)=0 THEN V=2
1560 K=H(I):IF V=2 THEN K=Y(I)/8 AND 1
1570 BLIT U+((I>0)*8+K*4+V)*256,X(I)-Z,Y(I),16,16,W,16,1,0:NEXT
1580 VWAIT:SHOW W,1:SHOW 5-W,0:SCROLL 1,Z,0:SCROLL 0,Z/3,0:W=5-W:RETURN
1700 ' ---- キーを読む
1710 FOR J=28 TO 31:K@(J)=KEY(J):NEXT:K@(1)=KEY("Z"):K@(2)=KEY("X"):RETURN
1800 ' ---- デモ: 敵のそばを避けて、一番近い金塊 (なければ出口) へ。行き先はマスに乗ったときだけ決める
1810 IF (X(0) OR Y(0)) AND 15 THEN RETURN
1820 FOR J=0 TO 63:FOR K=0 TO 14:L(J,K)=9999:NEXT:NEXT:O(2)=0
1822 FOR I=1 TO N:IF S(I)=2 THEN 1828
1824 FOR R=-2 TO 2:J=(X(I)+8)/16+R:K=(Y(I)+8)/16:IF J>=0 AND J<64 THEN L(J,K)=9998
1826 J=J-R:K=K+R:IF K>=0 AND K<15 THEN L(J,K)=9998
1827 NEXT
1828 NEXT
1830 FOR J=0 TO 63:FOR K=0 TO 13:IF M(J,K)=5 OR (G(0)=0 AND K=0 AND M(J,K)=3) THEN P(O(2))=J:Q(O(2))=K:L(J,K)=0:O(2)=O(2)+1
1840 NEXT:NEXT:I=0:GOSUB 4030
1850 FOR J=1 TO 31:K@(J)=0:NEXT:J=X(0)/16:K=Y(0)/16:O(1)=L(J,K):R=0
1860 IF M(J+1,K)<8 AND L(J+1,K)<O(1) THEN O(1)=L(J+1,K):R=28
1870 IF M(J-1,K)<8 AND L(J-1,K)<O(1) THEN O(1)=L(J-1,K):R=29
1880 IF K>0 THEN IF M(J,K)=3 AND L(J,K-1)<O(1) THEN O(1)=L(J,K-1):R=30
1890 IF M(J,K+1)<8 AND L(J,K+1)<O(1) THEN R=31
1895 IF R=0 THEN GOSUB 1930
1900 V=(R=28)-(R=29):O(3)=R:R=1:IF V<>0 THEN IF M(J+V,K+1)=1 THEN I=0:J=J+V:GOSUB 3030:J=J-V:' 穴の手前では、敵がはまるまで待つ
1905 K@(O(3))=R
1910 FOR I=1 TO N:V=(X(I)-X(0))/16:IF Y(I)=Y(0) AND S(I)=0 AND ABS(V)>1 AND ABS(V)<5 THEN R=SGN(V):IF M(J+R,K+1)=8 AND M(J+R,K)<8 AND M(J+R,K)<>3 THEN K@(1+(R>0))=1
1920 NEXT:GOSUB 4000:RETURN
1930 ' ---- 道がないときは、敵から一番離れる方へ。O(7) は、いまの場所での近さ
1940 O(4)=J:O(5)=K:GOSUB 1990:O(7)=V:FOR I=28 TO 31:O(4)=J+(I=28)-(I=29):O(5)=K+(I=31)-(I=30):IF O(5)<0 THEN 1970
1950 IF M(O(4),O(5))>7 OR (I=30 AND M(J,K)<>3) THEN 1970
1960 GOSUB 1990:IF V>O(7) THEN O(7)=V:R=I
1970 NEXT:RETURN
1990 V=9999:FOR E@=1 TO N:Q@=ABS(X(E@)/16-O(4))+ABS(Y(E@)/16-O(5))*2:IF S(E@)<>2 AND Q@<V THEN V=Q@
1995 NEXT:RETURN
2000 ' ---- I 番を動かす。マスにぴったり乗ったときだけ、次の行き先を決める
2010 IF (X(I) OR Y(I)) AND 15 THEN 2100
2020 J=X(I)/16:K=Y(I)/16:V=M(J,K):IF I=0 THEN GOSUB 2200 ELSE GOSUB 2500
2030 GOTO 2130
2100 IF I=0 AND D(0)>0 AND K@(29) AND K@(28)=0 THEN D(0)=-1:H(0)=1
2110 IF I=0 AND D(0)<0 AND K@(28) AND K@(29)=0 THEN D(0)=1:H(0)=0
2130 K=1:IF I=0 OR S(I)=1 THEN K=2
2140 X(I)=X(I)+D(I)*K:Y(I)=Y(I)+E(I)*K
2150 IF I=0 THEN RETURN
2160 IF S(I)<>2 AND ABS(X(I)-X(0))<9 AND ABS(Y(I)-Y(0))<11 THEN G(4)=1
2170 RETURN
2200 ' ---- 自分
2210 IF V=5 THEN M(J,K)=0:GOSUB 3400:G(0)=G(0)-1:G(2)=G(2)+100:IF G(0)=0 THEN GOSUB 3700:J=X(0)/16:K=Y(0)/16
2220 IF V=5 THEN GOSUB 1400:IF G(6)=0 THEN TONE 0,85,3:O=5
2230 D(0)=0:E(0)=0:S(0)=0:IF T(0)>0 THEN T(0)=T(0)-1:RETURN
2240 GOSUB 3000:IF R=0 THEN E(0)=1:S(0)=1:RETURN
2250 IF K@(1) THEN H(0)=1:J=J-1:GOSUB 3500:RETURN
2260 IF K@(2) THEN H(0)=0:J=J+1:GOSUB 3500:RETURN
2270 IF K@(30) AND V=3 AND K>0 THEN IF M(J,K-1)<8 THEN E(0)=-1:RETURN
2280 IF K@(31) AND M(J,K+1)<8 THEN GOSUB 3020:IF R=0 THEN E(0)=1:RETURN
2290 IF K@(29) THEN H(0)=1:IF M(J-1,K)<8 THEN D(0)=-1:RETURN
2300 IF K@(28) THEN H(0)=0:IF M(J+1,K)<8 THEN D(0)=1
2310 RETURN
2500 ' ---- 敵。L が一番小さくなる方へ
2510 D(I)=0:E(I)=0:IF S(I)=2 THEN T(I)=T(I)-1:IF T(I)<=0 THEN GOSUB 3100:IF R=0 THEN S(I)=3:E(I)=-1
2515 IF S(I)=2 OR E(I)<0 THEN RETURN
2520 IF V=1 THEN S(I)=2:T(I)=150:G(2)=G(2)+50:GOSUB 1400:RETURN
2530 IF S(I)=3 THEN 2550
2540 GOSUB 3000:IF R=0 THEN S(I)=1:E(I)=1:RETURN
2550 O(1)=L(J,K):IF S(I)=3 THEN O(1)=9999
2555 IF M(J-1,K)<8 AND L(J-1,K)<O(1) THEN O(1)=L(J-1,K):D(I)=-1
2560 IF M(J+1,K)<8 AND L(J+1,K)<O(1) THEN O(1)=L(J+1,K):D(I)=1
2570 IF S(I)=3 THEN S(I)=0:GOTO 2610
2580 IF V=3 AND K>0 THEN IF L(J,K-1)<O(1) THEN O(1)=L(J,K-1):D(I)=0:E(I)=-1
2590 IF M(J,K+1)<8 AND L(J,K+1)<O(1) THEN GOSUB 3020:IF R=0 THEN D(I)=0:E(I)=1
2610 S(I)=0:IF D(I)<>0 THEN H(I)=D(I)<0
2620 FOR R=1 TO I-1:IF ABS(X(R)-X(I)-D(I)*16)<16 AND ABS(Y(R)-Y(I)-E(I)*16)<16 THEN D(I)=0:E(I)=0
2630 NEXT:RETURN
3000 ' ---- (J,K) に立っていられるなら R=1。V はそのマス
3010 R=1:IF V=3 OR V=4 OR M(J,K+1)>7 OR M(J,K+1)=3 THEN RETURN
3020 ' ---- 下が穴で、もう誰か入っている (入りかけ、出かけも) なら R=1。その頭の上に立てるし、そこへは入れない
3030 G(5)=0:IF M(J,K+1)<>1 THEN R=0:RETURN
3040 FOR R=1 TO N:IF R<>I AND ABS(X(R)-J*16)<16 AND ABS(Y(R)-K*16-16)<16 THEN G(5)=1
3050 NEXT:R=G(5):RETURN
3100 ' ---- はい上がる先に、ほかの敵がいれば R=1
3110 G(5)=0:FOR R=1 TO N:IF R<>I AND ABS(X(R)-J*16)<16 AND ABS(Y(R)-K*16+16)<16 THEN G(5)=1
3120 NEXT:R=G(5):RETURN
3400 PLANE 1:BLIT U+8192+M(J,K)*256,J*16,K*16,16,16,1,16:RETURN
3500 ' ---- 掘る
3510 IF M(J,K+1)<>8 OR M(J,K)>7 OR M(J,K)=3 THEN RETURN
3520 V=-1:FOR R=0 TO 15:IF C(R)=0 THEN V=R
3525 NEXT:R=V:IF R<0 THEN RETURN
3530 A(R)=J:B(R)=K+1:C(R)=F+300:K=K+1:M(J,K)=1:GOSUB 3400:T(0)=8:IF G(6)=0 THEN RHIT "S"
3535 RETURN
3600 ' ---- 穴 J が埋まる
3610 C(J)=0:R=J:J=A(R):K=B(R):M(J,K)=8:GOSUB 3400
3620 FOR I=1 TO N:IF ABS(X(I)-J*16)<16 AND ABS(Y(I)-K*16)<16 THEN X(I)=(2+RND(9)*6)*16:Y(I)=16:D(I)=0:E(I)=0:S(I)=1:G(2)=G(2)+100:GOSUB 1400
3630 NEXT:V=ABS(X(0)-J*16)<16 AND ABS(Y(0)-K*16)<16:J=R:IF V THEN G(4)=1
3640 RETURN
3700 ' ---- 隠れたはしごが出る
3710 FOR J=0 TO 63:FOR K=0 TO 14:IF M(J,K)=6 THEN M(J,K)=3:GOSUB 3400
3720 NEXT:NEXT:RETURN
4000 ' ---- 自分の所から、逆にたどって歩数を広げる
4010 FOR J=0 TO 63:FOR K=0 TO 14:L(J,K)=9999:NEXT:NEXT
4020 P(0)=(X(0)+8)/16:Q(0)=(Y(0)+8)/16:L(P(0),Q(0))=0:I=0:O(2)=1
4030 J=P(I):K=Q(I):V=L(J,K)+1:I=I+1
4040 FOR R=J-1 TO J+1 STEP 2:IF R<0 OR R>63 THEN 4060
4050 IF M(R,K)<8 AND L(R,K)=9999 AND K<14 THEN IF M(R,K)=3 OR M(R,K)=4 OR M(R,K+1)>7 OR M(R,K+1)=3 OR M(R,K+1)=1 THEN L(R,K)=V:P(O(2))=R:Q(O(2))=K:O(2)=O(2)+1
4060 NEXT
4070 IF K<14 THEN IF M(J,K+1)=3 AND L(J,K+1)=9999 THEN L(J,K+1)=V:P(O(2))=J:Q(O(2))=K+1:O(2)=O(2)+1
4080 IF K>0 THEN IF M(J,K-1)<8 AND L(J,K-1)=9999 THEN L(J,K-1)=V:P(O(2))=J:Q(O(2))=K-1:O(2)=O(2)+1
4090 IF I<O(2) THEN 4030
4100 RETURN
5000 ' ---- 色と、絵 (下の DATA。左から 走る1 走る2 登る ぶら下がる れんが 石 はしご 棒 金塊)
5005 FOR I=0 TO 12284 STEP 4:POKEL U+I,0:NEXT:' このメモリには、前に使った物が残っている。先に消しておく
5010 FOR I=1 TO 3:PLANE I:RESTORE 8000:FOR J=1 TO 15:READ A,B,C:PAL J,A,B,C:PAL J+16,A,B,C:NEXT:PAL 17,28,8,4:PAL 19,4,24,30:PAL 20,24,48,28
5020 PAL 33,10,50,8:PAL 34,20,50,12:PAL 35,24,6,8:PAL 36,12,4,12:PAL 37,6,10,6:PAL 38,31,0,0:NEXT
5030 RESTORE 8100:FOR K=0 TO 15:READ A$:FOR I=0 TO 8:FOR J=0 TO 15:V=VAL("&H"+A$[I*16+J])
5040 IF I>3 THEN R=I+4:R=(I=4)*8+(I=5)*9+(I=6)*3+(I=7)*4+(I=8)*5:POKE U+8192+R*256+K*16+J,V:GOTO 5060
5050 IF V>0 THEN POKE U+I*256+K*16+J,V+16:POKE U+(I+4)*256+K*16+15-J,V+16:POKE U+(I+8)*256+K*16+J,V+32:POKE U+(I+12)*256+K*16+15-J,V+32
5060 NEXT:NEXT:NEXT:RETURN
6000 ' ---- 遠くの景色: 夕方の空、月、山が2つ
6010 PLANE 0:FOR I=0 TO 59:PAL 32+I,I/4,I/3,8+I/5:NEXT:PAL 1,31,62,26:PAL 2,20,40,31:PAL 3,5,10,13:PAL 4,2,6,9
6020 FOR I=0 TO 239:R=32+I/4:FILL (0,I),(639,I),R:NEXT
6030 FOR I=1 TO 150:PSET (RND(640)-1,RND(110)-1),1+RND(2)-1:NEXT
6040 CIRCLE (470,50),22,1:PAINT (470,50),1,1
6050 A!=3.14159265*2/640:FOR J=0 TO 639
6060 K=150-22*SIN!(J*A!*2)-14*SIN!(J*A!*5+1)-5*SIN!(J*A!*13):LINE (J,K),(J,239),3
6070 K=195-12*SIN!(J*A!*3+2)-9*SIN!(J*A!*7)-3*SIN!(J*A!*17):LINE (J,K),(J,239),4:NEXT:RETURN
7000 ' ---- マップを読む。敵は面ごとに1人ずつ増える (2人から5人まで)
7010 RESTORE 8200:G(0)=0:N=0:F=0:W=2:PLANE 1:FOR I=0 TO 15:C(I)=0:NEXT
7020 FOR K=0 TO 14:READ A$:FOR J=0 TO 63:R=A$[J]:V=0:IF R=ASC("#") THEN V=8 ELSE IF R=ASC("=") THEN V=9 ELSE IF R=ASC("H") THEN V=3 ELSE IF R=ASC("-") THEN V=4 ELSE IF R=ASC("&") THEN V=6
7030 IF R=ASC("$") THEN V=5:G(0)=G(0)+1
7040 IF R=ASC("@") THEN X(0)=J*16:Y(0)=K*16
7050 IF R=ASC("E") AND N<5 AND N<G(3)+1 THEN N=N+1:X(N)=J*16:Y(N)=K*16
7060 M(J,K)=V:GOSUB 3400:NEXT:NEXT
7070 FOR I=0 TO N:D(I)=0:E(I)=0:S(I)=0:T(I)=0:H(I)=0:NEXT:G(4)=0:GOSUB 4000:RETURN
8000 DATA 28,8,4, 31,50,22, 4,24,30, 24,48,28, 12,16,6, 2,4,4, 24,18,6
8010 DATA 30,32,14, 13,28,15, 20,42,22, 6,14,8, 28,50,20, 14,24,8, 31,52,4, 31,62,20
8100 DATA "......................................11...........2......2.....8888888.88888888AAAAAAAAAAAAAAAA..CC........CC.................................."
8101 DATA ".....1111............1111.........2..1111..2.......2.1111.2.....8777777.87777777A99999999999999B..CC........CC..CCCCCCCCCCCCCCCC................"
8102 DATA "....111111..........111111........2.111111.2.......31111113.....8777777.87777777A9AA99999999AA9B..CCCCCCCCCCCC..DDDDDDDDDDDDDDDD................"
8103 DATA "....122222..........122222........33111111.3.......31222213.....8777777.87777777A9AB99999999AB9B..CCDDDDDDDDCC.................................."
8104 DATA "....122622..........122622.........33111133.........326623......................A99999999999999B..CC........CC.................................."
8105 DATA ".....2222............2222...........333333..........322223......888.88888888.888A99999999999999B..CC........CC.................................."
8106 DATA "......33..............33.............3333............3333.......777.87777777.877A99999999999999B..CC........CC........................FFF......."
8107 DATA "....333333...........3333............3333............3333.......777.87777777.877A99999999999999B..CC........CC.......................FEEEF......"
8108 DATA "...33333333..........33332...........3333............3333.......777.87777777.877A99999999999999B..CC........CC......................FEEEEEF....."
8109 DATA "..22.3333.22.........3322............4444............4444.......................A99999999999999B..CC........CC........................EEE......."
8110 DATA ".....3333............3333...........44..44...........4..44......8888888.88888888A99999999999999B..CCCCCCCCCCCC....................EEEEEEEEEEE..."
8111 DATA ".....4444.............444...........44..44..........44...4......8777777.87777777A99999999999999B..CCDDDDDDDDCC....................EFFFEFFFEFE..."
8112 DATA "....44..44............444...........44...55.........4....55.....8777777.87777777A9AA99999999AA9B..CC........CC....................EEEEEEEEEEE..."
8113 DATA "...44....44..........44.4...........55..............55..........8777777.87777777A9AB99999999AB9B..CC........CC.....................EEEEEEEEE...."
8114 DATA "..55......55.........55.55......................................................A99999999999999B..CC........CC.....................EEEEEEEEE...."
8115 DATA "................................................................................BBBBBBBBBBBBBBBB..CC........CC.................................."
8200 DATA "                                        &                       "
8201 DATA "=                                       &                      ="
8202 DATA "=                                       &                      ="
8203 DATA "=                                       &                      ="
8204 DATA "=  $       ---    $         E---  $     &               $      ="
8205 DATA "=#######H##   ######H########   ####H########  ===##H######    ="
8206 DATA "=       H           H               H               H          ="
8207 DATA "=       H      $ E  H---            H       $  ---  H    E  $  ="
8208 DATA "=   ######H##########   ###H###  ===#####H#####   #####H#######="
8209 DATA "=         H                H             H             H       ="
8210 DATA "=  $      H    ---    $    H     $ ---   H E    $      H       ="
8211 DATA "=#####H########   ##===#######H####   #######H#####  #####H####="
8212 DATA "=     H                       H              H            H    ="
8213 DATA "=   @ H     $            $    H              H    $       H E$ ="
8214 DATA "================================================================"
