/* hw/pisces/kinocom93.c -- Kinocom93: 自作の CPU「Pisces」を中心にした機械
 *   番地 0 から           メモリ 256MB
 *   0x8000000000 から     I/O
 *     +0x00000  W 文字の画面 (80 x 60、1バイト1文字)      +0x10000 W 文字の色 [15:0]、地の色 [31:16] (RGB565)
 *     +0x10020  R キーボード  +0x10030 RW シリアル  +0x10040 R 送れるか  +0x10050 R 250MHz で数えた時間
 *     +0x10070  W 終了コード (-M kinocom93,test=on のときだけ)
 *     +0x20000  画面のレジスタ  +0x30000 W パレット  +0x40000 SD カード  +0x80000 音  +0x100000 W 文字の面のビットマップ
 *   0xC000000000 から     グラフィックの VRAM 640KB
 *   割り込み: 段6 音 / 段5 走査線 / 段4 画面1枚ごと / 段3 キーボード / 段2 シリアル。CPU が受けると消える
 * 本物と違う所: 速さは合わせていない (時計だけ合っている)。文字の画面とビットマップは、本物では読めないが、ここでは読める
 */
#include "qemu/osdep.h"
#include "qemu/error-report.h"
#include "qapi/error.h"
#include "hw/boards.h"
#include "hw/irq.h"
#include "hw/qdev-properties.h"
#include "exec/address-spaces.h"
#include "chardev/char-fe.h"
#include "sysemu/sysemu.h"
#include "sysemu/runstate.h"
#include "sysemu/reset.h"
#include "sysemu/block-backend.h"
#include "sysemu/blockdev.h"
#include "qemu/timer.h"
#include "ui/console.h"
#include "ui/input.h"
#include "audio/audio.h"
#include "cpu.h"
#include <math.h>
typedef uint8_t u8;
#include "k93_font.h"

#define TYPE_K93 MACHINE_TYPE_NAME("kinocom93")
typedef struct K93 K93;
DECLARE_INSTANCE_CHECKER(K93, K93_OF, TYPE_K93)
#define LINE_NS  32000                                      /* 走査線1本。画面1枚は 525 本 */
#define VRAM_N   655360
#define KEY_N    64
#define RING     16384                                      /* 音の輪 (左右の組) */
struct K93 {
    MachineState parent;
    CPUState *cpu; qemu_irq irq[8];
    MemoryRegion ram, io, vram, hole, tv, tb;
    uint8_t *vp, *tvp, *tbp; char *img; size_t imgn; bool test; char *wav_path, *audiodev;
    int64_t t0;
    CharBackend uart; uint8_t rxq[256]; unsigned rxh, rxt;
    uint32_t keyq[KEY_N]; unsigned kh, kt; uint8_t kmod, kdown[16];
    /* 画面 */
    QemuConsole *con; QEMUTimer *vt; int64_t vnext, fstart, ht; int drawn, hold;
    uint32_t base, stride, vh, sx, sy, ctrl, back, tsy, lcmp, color; uint8_t pal[512]; uint32_t fb[480][640];
    /* SD カード (SPI) */
    BlockBackend *blk; uint64_t sdn, sec; uint8_t q[600], cmd[6], wbk[514], sbuf[512], srx; int qh, qn, ci, cs, app, acmd, multi, wst, wn; uint32_t div;
    /* 音 */
    QEMUTimer *st; uint64_t out, ring[RING]; unsigned ri, ro; int rate; int64_t sn, s0; int busy;                           /* busy: 0 なし 1 割り込みを受けてもらう前 2 受けたが OUT はまだ */
    uint64_t sk, wk; int64_t at; bool play; QEMUSoundCard card; SWVoiceOut *voice; FILE *wav;
};
static int64_t now(void) { return qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL); }
static void raise_(K93 *s, int n) { qemu_irq_raise(s->irq[n]); }
static void k93_ack(void *o, int n) { K93 *s = o; qemu_irq_lower(s->irq[n]); if (n == 6 && s->busy) { s->busy = 2; s->at = now(); } if (n == 5) s->ht = now() + SCALE_MS; }

/* ---- 画面 */
static uint32_t rgb(unsigned c) { unsigned r = c >> 11, g = c >> 5 & 63, b = c & 31; return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2); }
static void scan(K93 *s, int y)
{
    int dbl = s->ctrl >> 3 & 1, c8 = s->ctrl >> 8 & 1; uint32_t *o = s->fb[y], fg = rgb(s->color & 0xffff), bg = rgb(s->color >> 16);
    uint32_t sy = s->sy + (dbl ? y / 2 : y); if (sy >= s->vh) sy -= s->vh;
    if (!(s->ctrl & 1)) { uint32_t c = rgb(s->back); for (int x = 0; x < 640; x++) o[x] = c; }
    else {
        uint32_t line = s->base + (sy & 4095) * s->stride, h = s->sx * (c8 ? 1 : 2), p[256], c = 0; int n = dbl ? 320 : 640;
        if (c8) for (int i = 0; i < 256; i++) p[i] = rgb(s->pal[2 * i] | s->pal[2 * i + 1] << 8);
        for (int x = 0; x < n; x++) {
            uint32_t a = h >= s->stride ? h - s->stride : h; a = (line + a) & 0xfffff;
            if (c8) { c = p[a < VRAM_N ? s->vp[a] : 0]; h++; } else { a &= ~1u; c = rgb(a < VRAM_N ? lduw_le_p(s->vp + a) : 0); h += 2; }
            if (dbl) o[2 * x] = o[2 * x + 1] = c; else o[x] = c;
        }
    }
    if (s->ctrl & 2) {
        int t = (y + s->tsy) % 480, clear = s->ctrl >> 2 & 1;
        for (int x = 0; x < 640; x++) {
            int dot = s->ctrl & 16 ? s->tbp[t * 640 + x] & 1 : font[s->tvp[t / 8 * 80 + x / 8] * 8 + t % 8] >> (7 - x % 8) & 1;
            if (dot) o[x] = fg; else if (!clear) o[x] = bg;
        }
    }
}
/* 走査線の割り込みは、PC の都合で何本か遅れて届く。受けてから 1ms の間に書いた値は、頼まれた線で書いたことにする */
static void line_irq(K93 *s) { s->hold = s->lcmp; s->ht = INT64_MAX; raise_(s, 5); }
static int line_now(K93 *s) { int64_t l = (now() - s->fstart) / LINE_NS; return MIN(l, 524); }
/* 値は次の走査線から効くので、レジスタを書く前に、今の線までを前の値で描いておく */
static void catch_up(K93 *s) { int l = s->hold >= 0 && now() < s->ht ? s->hold : line_now(s); l = MIN(l + 1, 480); while (s->drawn < l) scan(s, s->drawn++); }
static void vid_sched(K93 *s)
{
    int64_t v = s->fstart + 490 * LINE_NS, l = s->fstart + (int64_t)s->lcmp * LINE_NS, e = s->fstart + 525 * LINE_NS, t = e;
    if (v > s->vnext && v < t) t = v;
    if (s->lcmp < 525 && l > s->vnext && l < t) t = l;
    timer_mod(s->vt, t);
}
static void vid_tick(void *o)
{
    K93 *s = o; int64_t t = now(), v = s->fstart + 490 * LINE_NS, l = s->fstart + (int64_t)s->lcmp * LINE_NS;
    /* vnext: ここまでの出来事は済み */
    if (s->lcmp < 525 && l > s->vnext && l <= t) line_irq(s);
    if (v > s->vnext && v <= t && s->hold >= 0 && t < s->ht && t < v + 4 * SCALE_MS) { s->vnext = v - 1; timer_mod(s->vt, t + 200 * SCALE_US); return; }      /* 遅れた走査線の割り込みが先 */
    if (v > s->vnext && v <= t) { while (s->drawn < 480) scan(s, s->drawn++); s->hold = -1; raise_(s, 4); dpy_gfx_update_full(s->con); }
    s->vnext = t;
    if (t >= s->fstart + 525 * LINE_NS) {
        s->fstart += (t - s->fstart) / (525 * LINE_NS) * (525 * LINE_NS); s->drawn = 0; s->vnext = s->fstart - 1;
        if (s->lcmp == 0) line_irq(s);
        s->vnext = s->fstart;
    }
    vid_sched(s);
}
static void gfx_update(void *o)
{
    K93 *s = o; DisplaySurface *d = qemu_console_surface(s->con);
    if (!d || surface_width(d) != 640 || surface_height(d) != 480) return;
    for (int y = 0; y < 480; y++) memcpy((uint8_t *)surface_data(d) + y * surface_stride(d), s->fb[y], sizeof s->fb[y]);
    dpy_gfx_update_full(s->con);
}
static const GraphicHwOps gfx_ops = { .gfx_update = gfx_update };

/* ---- キーボード。番号は USB HID */
static const uint8_t hid[Q_KEY_CODE__MAX] = {
#define K(a, n) [Q_KEY_CODE_##a] = n,
    K(A,4) K(B,5) K(C,6) K(D,7) K(E,8) K(F,9) K(G,10) K(H,11) K(I,12) K(J,13) K(K,14) K(L,15) K(M,16) K(N,17) K(O,18) K(P,19) K(Q,20) K(R,21) K(S,22) K(T,23) K(U,24) K(V,25) K(W,26) K(X,27) K(Y,28) K(Z,29)
    K(1,30) K(2,31) K(3,32) K(4,33) K(5,34) K(6,35) K(7,36) K(8,37) K(9,38) K(0,39)
    K(RET,0x28) K(ESC,0x29) K(BACKSPACE,0x2a) K(TAB,0x2b) K(SPC,0x2c) K(MINUS,0x2d) K(EQUAL,0x2e) K(BRACKET_LEFT,0x2f) K(BRACKET_RIGHT,0x30) K(BACKSLASH,0x31) K(SEMICOLON,0x33) K(APOSTROPHE,0x34)
    K(GRAVE_ACCENT,0x35) K(COMMA,0x36) K(DOT,0x37) K(SLASH,0x38) K(CAPS_LOCK,0x39) K(F1,0x3a) K(F2,0x3b) K(F3,0x3c) K(F4,0x3d) K(F5,0x3e) K(F6,0x3f) K(F7,0x40) K(F8,0x41) K(F9,0x42) K(F10,0x43) K(F11,0x44) K(F12,0x45)
    K(INSERT,0x49) K(HOME,0x4a) K(PGUP,0x4b) K(DELETE,0x4c) K(END,0x4d) K(PGDN,0x4e) K(RIGHT,0x4f) K(LEFT,0x50) K(DOWN,0x51) K(UP,0x52)
    K(KP_DIVIDE,0x54) K(KP_MULTIPLY,0x55) K(KP_SUBTRACT,0x56) K(KP_ADD,0x57) K(KP_ENTER,0x58) K(KP_1,0x59) K(KP_2,0x5a) K(KP_3,0x5b) K(KP_4,0x5c) K(KP_5,0x5d) K(KP_6,0x5e) K(KP_7,0x5f) K(KP_8,0x60) K(KP_9,0x61) K(KP_0,0x62) K(KP_DECIMAL,0x63)
};
static const uint8_t hidmod[Q_KEY_CODE__MAX] = { K(CTRL,1) K(SHIFT,2) K(ALT,4) K(META_L,8) K(CTRL_R,16) K(SHIFT_R,32) K(ALT_R,64) K(META_R,128) };
static void kbd_event(DeviceState *dev, QemuConsole *src, InputEvent *e)
{
    K93 *s = K93_OF(qdev_get_machine()); InputKeyEvent *k = e->u.key.data; int q = qemu_input_key_value_to_qcode(k->key), c = hid[q], m = hidmod[q]; uint32_t v = 0;
    if (m) { uint8_t n = k->down ? s->kmod | m : s->kmod & ~m; if (n == s->kmod) return; s->kmod = n; }        /* 修飾キーだけが変わった: 番号 0 で知らせる */
    else { if (!c || k->down == (s->kdown[c >> 3] >> (c & 7) & 1)) return; s->kdown[c >> 3] ^= 1 << (c & 7); v = c | (k->down ? 0x80 : 0); }   /* PC 側の繰り返しは捨てる */
    if (s->kt - s->kh < KEY_N) s->keyq[s->kt++ % KEY_N] = 0x10000 | s->kmod << 8 | v;
    raise_(s, 3);
}
static const QemuInputHandler kbd = { .name = "Kinocom93 keyboard", .mask = INPUT_EVENT_MASK_KEY, .event = kbd_event };

/* ---- SD カード。いつも送受信が終わっているように見える */
static void sp(K93 *s, int b) { s->q[s->qn++] = b; }
static void sdrw(K93 *s, uint64_t sec, uint8_t *p, bool wr)
{
    if (sec < s->sdn) { if ((wr ? blk_pwrite(s->blk, sec * 512, 512, p, 0) : blk_pread(s->blk, sec * 512, 512, p, 0)) < 0) error_report("SD カードの絵を%sません", wr ? "書け" : "読め"); }
    else if (!wr) memset(p, 0, 512);
}
static void sblock(K93 *s, uint64_t sec) { s->qh = s->qn = 0; sp(s, 0xff); sp(s, 0xff); sp(s, 0xfe); sdrw(s, sec, s->q + s->qn, false); s->qn += 512; sp(s, 0); sp(s, 0); }
static void sdcmd(K93 *s)
{
    int c = s->cmd[0] & 63, idle = s->acmd > 3 ? 0 : 1, app = s->app; uint32_t arg = ldl_be_p(s->cmd + 1);
    s->ci = 0; s->qh = s->qn = 0; s->app = 0; sp(s, 0xff);
    if (c == 12) { s->multi = s->wst = 0; sp(s, 0xff); }
    if (app && c == 41) { s->acmd++; sp(s, s->acmd > 3 ? 0 : 1); return; }
    switch (c) {
    case 0: s->acmd = 0; sp(s, 1); break;
    case 8: sp(s, 1); sp(s, 0); sp(s, 0); sp(s, 1); sp(s, 0xaa); break;
    case 12: sp(s, 0); sp(s, 0); sp(s, 0); break;
    case 13: sp(s, idle); sp(s, 0); break;
    case 17: sblock(s, arg); memmove(s->q + 2, s->q, s->qn); s->q[0] = 0xff; s->q[1] = 0; s->qn += 2; break;
    case 18: sp(s, 0); s->sec = arg; s->multi = 1; break;
    case 24: case 25: sp(s, 0); s->sec = arg; s->wst = c == 25 ? 3 : 1; break;
    case 55: sp(s, idle); s->app = 1; break;
    case 58: sp(s, idle); sp(s, s->acmd <= 3 ? 0 : 0xc0); sp(s, 0xff); sp(s, 0x80); sp(s, 0); break;
    default: sp(s, 4);
    }
}
static uint8_t sxb(K93 *s, uint8_t b)                     /* 1バイト送って、1バイト受ける */
{
    uint8_t o;
    if (!s->blk || !s->cs) return 0xff;
    if (s->qh == s->qn && s->multi) sblock(s, s->sec++);
    o = s->qh < s->qn ? s->q[s->qh++] : 0xff;
    if (s->wst == 3 && b == 0xfd) { s->wst = 0; s->qh = s->qn = 0; sp(s, 0xff); sp(s, 0); sp(s, 0); return o; }
    if (s->wst & 1 && b == (s->wst == 1 ? 0xfe : 0xfc)) { s->wst++; s->wn = 0; return o; }        /* 1 = 印待ち (CMD24)、3 = 印待ち (CMD25)、2 と 4 = データ */
    if (s->wst == 2 || s->wst == 4) {
        s->wbk[s->wn++] = b;
        if (s->wn == 514) { sdrw(s, s->sec++, s->wbk, true); s->wst = s->wst == 4 ? 3 : 0; s->qh = s->qn = 0; sp(s, 0xe5); sp(s, 0); sp(s, 0); }
        return o;
    }
    if (s->ci || b >> 6 == 1) { s->cmd[s->ci++] = b; if (s->ci == 6) sdcmd(s); }
    return o;
}

/* ---- 音。OUT の値を次に書くまで出し続ける。割り込みは「OUT を取り込んだ直後」。
 *   PC の時計が遅れて来ても、時刻は決まった間隔で数えるので、割り込みの数と音の並びは変わらない */
static void snd_run(K93 *s, int64_t t)                    /* 時刻 t までの 48kHz の値を並べる */
{
    for (;;) {
        int64_t u = s->t0 + (int64_t)(s->wk * 62500 / 3); if (u > t) return;
        s->wk++; if (s->ri - s->ro < RING) s->ring[s->ri++ % RING] = s->out;
        if (s->wav) { uint64_t v = cpu_to_le64(s->out); fwrite(&v, 8, 1, s->wav); }
    }
}
static void snd_wait(K93 *s) { timer_mod(s->st, QEMU_ALIGN_UP(s->sn, SCALE_MS)); }                      /* 1ms ごとにまとめて起こす。その中の2回目からは、下の OUT への書き込みが起こす */
static void snd_fire(K93 *s)
{
    snd_run(s, s->sn); raise_(s, 6); s->busy = 1; s->sk++; s->sn = s->s0 + (int64_t)(s->sk * 1000000000ull / (6000u << s->rate));
}
static void snd_tick(void *o)
{
    K93 *s = o; int64_t t = now();
    if (!s->rate) { snd_run(s, t); timer_mod(s->st, t + 10 * SCALE_MS); return; }
    if (s->busy == 1) { timer_mod(s->st, t + SCALE_MS); return; }                                     /* 前の回を CPU がまだ受けていない */
    if (s->busy == 2 && t - s->at < 10 * SCALE_MS) { timer_mod(s->st, t + SCALE_MS); return; }       /* 受けて、まだ書いていない。10ms 待っても書かなければ、書かない回だったと見て次へ */
    if (t - s->sn > 200 * SCALE_MS) { s->s0 += t - s->sn; s->sn = t; }                                /* 長く止まっていた: 取り返さない */
    if (t >= s->sn) snd_fire(s);
    snd_wait(s);
}
static void snd_rate(K93 *s, int r)
{
    int64_t t = now();
    snd_run(s, t); s->rate = r > 4 ? 0 : r; k93_ack(s, 6); s->busy = 0; s->s0 = t; s->sk = 1; s->sn = t + 1000000000 / (6000u << s->rate);
    if (s->rate) snd_wait(s); else timer_mod(s->st, t + 10 * SCALE_MS);
}
static void snd_out(void *o, int free_)                   /* PC の側が欲しがった */
{
    K93 *s = o; float b[1024][2]; int n = free_ / 8, k; unsigned have = s->ri - s->ro;
    if (have > 9600) s->ro = s->ri - 4800;                /* 溜まりすぎたら、遅れを 0.1 秒に戻す */
    if (!s->play && have < 3600) return;                  /* はじめに 75ms 溜める。この分だけ、PC がもたついても途切れない (それでも尽きたら、途切れた長さだけ余裕が増える) */
    s->play = true;
    while (n > 0 && s->ro != s->ri) {
        for (k = 0; k < n && k < 1024 && s->ro != s->ri; k++) for (int c = 0; c < 2; c++) {
            union { uint32_t l; float f; } f = { .l = s->ring[s->ro % RING] >> (32 * c) }; b[k][c] = isnan(f.f) ? 0 : f.f > 1 ? 1 : f.f < -1 ? -1 : f.f; if (c) s->ro++;
        }
        AUD_write(s->voice, b, k * 8); n -= k;
    }
}

/* ---- シリアル */
static int rx_can(void *o) { K93 *s = o; return 256 - (s->rxt - s->rxh); }
static void rx(void *o, const uint8_t *b, int n) { K93 *s = o; while (n--) s->rxq[s->rxt++ % 256] = *b++; raise_(s, 2); }

/* ---- I/O */
static uint64_t io_read(void *o, hwaddr a, unsigned n)
{
    K93 *s = o; uint64_t v = 0;
    switch (a >> 16 & 31) {
    case 1:
        switch (a & 0xfff8) {
        case 0x20: return s->kh != s->kt ? s->keyq[s->kh++ % KEY_N] : 0;
        case 0x30: if (s->rxh == s->rxt) return 0;
                   v = 0x100 | s->rxq[s->rxh++ % 256]; if (s->rxh != s->rxt) raise_(s, 2); qemu_chr_fe_accept_input(&s->uart); return v;
        case 0x40: return 1;
        case 0x50: return (now() - s->t0) / 4;
        }
        return 0;
    case 2:
        switch (a & 0xfc) {
        case 0x00: return s->base; case 0x04: return s->stride; case 0x08: return s->vh; case 0x0c: return s->sx; case 0x10: return s->sy;
        case 0x80: return s->ctrl; case 0x84: return s->back; case 0x88: return s->tsy; case 0x90: return s->lcmp;
        case 0x8c: { int l = line_now(s); return l | (l >= 480) << 15; }
        }
        return 0;
    case 4:
        if (a & 0x200) { memcpy(&v, s->sbuf + (a & 511), MIN(n, 512 - (a & 511))); return le64_to_cpu(v); }
        return (a & 0x30) == 0 ? s->div << 8 | s->cs : (a & 0x30) == 0x20 ? s->srx : 0;
    }
    return 0;
}
static void io_write(void *o, hwaddr a, uint64_t v, unsigned n)
{
    K93 *s = o; uint8_t b[8]; stq_le_p(b, v);
    switch (a >> 16 & 31) {
    case 1:
        switch (a & 0xffff) {
        case 0x00: if (n >= 4) { catch_up(s); s->color = v; } break;
        case 0x30: qemu_chr_fe_write_all(&s->uart, b, 1); break;
        case 0x70: if (s->test) { cpu_env(s->cpu)->stop = false; qemu_system_shutdown_request_with_code(SHUTDOWN_CAUSE_GUEST_SHUTDOWN, b[0]); cpu_interrupt(s->cpu, CPU_INTERRUPT_EXITTB); } break;
        }
        break;
    case 2:
        catch_up(s);
        if (n == 1) v = (v & 255) * 0x01010101u; else if (n == 2) v = (v & 65535) * 0x10001u;
        for (unsigned k = 0; k < (n == 8 ? 2 : 1); k++, a += 4, v >>= 32) switch (a & 0xfc) {
        case 0x00: s->base = v & 0xfffff; break; case 0x04: s->stride = v & 0xffff; break; case 0x08: s->vh = v & 4095; break;
        case 0x0c: s->sx = v & 4095; break; case 0x10: s->sy = v & 4095; break; case 0x80: s->ctrl = v & 511; break;
        case 0x84: s->back = v & 0xffff; break; case 0x88: s->tsy = v & 511; break; case 0x90:
            vid_tick(s); s->lcmp = v & 4095;
            if (s->hold >= 0 && now() < s->ht) s->vnext = s->fstart + (int64_t)s->hold * LINE_NS;      /* もう過ぎた線でも、頼まれた線より後なら起こす */
            vid_sched(s); break;
        }
        break;
    case 3: catch_up(s); for (unsigned k = 0; k < n; k++) s->pal[(a + k) & 511] = b[k]; break;
    case 4:
        if (a & 0x200) { for (unsigned k = 0; k < n; k++) s->sbuf[(a + k) & 511] = b[k]; break; }
        switch (a & 0x3f) {
        case 0x00: s->div = MAX(4, v >> 8 & 1023); s->cs = v & 1; if (!s->cs) s->ci = s->qh = s->qn = s->multi = s->wst = 0; break;
        case 0x20: s->srx = sxb(s, v); break;
        case 0x30: for (int i = 0; i < 514; i++) { uint8_t c = sxb(s, v & 1 ? (i < 512 ? s->sbuf[i] : 0) : 0xff); if (v & 1) s->srx = c; else if (i < 512) s->sbuf[i] = c; } break;
        }
        break;
    case 8:
        if (a & 16) { if (!(a & 15)) snd_rate(s, v & 7); break; }
        if (!s->rate) snd_run(s, now());
        for (unsigned k = 0; k < n; k++) s->out = deposit64(s->out, ((a & 7) + k) * 8 & 63, 8, b[k]);
        k93_ack(s, 6); s->busy = 0;
        if (s->rate && now() >= s->sn) snd_fire(s);                                     /* 遅れている次の回 */
        break;
    }
}
static const MemoryRegionOps io_ops = { .read = io_read, .write = io_write, .endianness = DEVICE_LITTLE_ENDIAN, .valid = { 1, 8, false }, .impl = { 1, 8, false } };
static uint64_t hole_read(void *o, hwaddr a, unsigned n) { return 0; }
static void hole_write(void *o, hwaddr a, uint64_t v, unsigned n) { }
static const MemoryRegionOps hole_ops = { .read = hole_read, .write = hole_write, .endianness = DEVICE_LITTLE_ENDIAN, .valid = { 1, 8, false }, .impl = { 1, 8, false } };

/* ---- 組み立て */
static void k93_reset(void *o)
{
    K93 *s = o; int64_t t = now();
    s->t0 = s->fstart = s->vnext = t; s->drawn = 0; s->hold = -1; s->wk = 0; s->out = 0; s->rate = 0; s->kh = s->kt = 0; s->div = 999; s->cs = 0; s->srx = 0xff;
    s->base = 0; s->stride = 1280; s->vh = 480; s->sx = s->sy = s->back = s->tsy = 0; s->ctrl = 2; s->lcmp = 4095; s->color = 0xffff;
    for (int i = 0; i < 256; i++) { int c = (i >> 5) * 4 + (i >> 6), g = (i >> 2 & 7) * 9, l = (i & 3) * 10 + (i >> 1 & 1); stw_le_p(s->pal + 2 * i, c << 11 | g << 5 | l); }
    for (int i = 2; i < 7; i++) qemu_irq_lower(s->irq[i]);
    address_space_write(&address_space_memory, 0, MEMTXATTRS_UNSPECIFIED, s->img, s->imgn);
    cpu_reset(s->cpu); vid_sched(s); timer_mod(s->st, t + 10 * SCALE_MS);
}
static void k93_init(MachineState *m)
{
    K93 *s = K93_OF(m); MemoryRegion *sys = get_system_memory(); Object *c = object_new(TYPE_PISCES_CPU); DriveInfo *di = drive_get(IF_SD, 0, 0); GError *ge = NULL;
    object_property_set_bool(c, "stop", s->test, &error_fatal); object_property_set_bool(c, "realized", true, &error_fatal);
    s->cpu = CPU(c); cpu_env(s->cpu)->ack = k93_ack; cpu_env(s->cpu)->ack_opaque = s;
    for (int i = 0; i < 8; i++) s->irq[i] = qdev_get_gpio_in(DEVICE(c), i);
    memory_region_init_ram(&s->ram, NULL, "ram", 256 << 20, &error_fatal); memory_region_add_subregion(sys, 0, &s->ram);
    memory_region_init_io(&s->io, NULL, &io_ops, s, "io", 0x200000); memory_region_add_subregion(sys, 1ull << 39, &s->io);
    memory_region_init_ram(&s->tv, NULL, "text", 8192, &error_fatal); memory_region_add_subregion(&s->io, 0, &s->tv);
    memory_region_init_ram(&s->tb, NULL, "bitmap", 512 << 10, &error_fatal); memory_region_add_subregion(&s->io, 0x100000, &s->tb);
    memory_region_init_ram(&s->vram, NULL, "vram", VRAM_N, &error_fatal); memory_region_add_subregion(sys, 3ull << 38, &s->vram);
    memory_region_init_io(&s->hole, NULL, &hole_ops, s, "hole", (1 << 20) - VRAM_N); memory_region_add_subregion(sys, (3ull << 38) + VRAM_N, &s->hole);
    s->vp = memory_region_get_ram_ptr(&s->vram); s->tvp = memory_region_get_ram_ptr(&s->tv); s->tbp = memory_region_get_ram_ptr(&s->tb);
    if (!m->kernel_filename) { error_report("-kernel プログラム.bin を指定してください"); exit(1); }
    if (!g_file_get_contents(m->kernel_filename, &s->img, &s->imgn, &ge)) { error_report("%s", ge->message); exit(1); }
    if (s->imgn > 256 << 20) { error_report("プログラムが 256MB を超えています"); exit(1); }
    if (di) { s->blk = blk_by_legacy_dinfo(di); blk_attach_dev(s->blk, DEVICE(c)); blk_set_perm(s->blk, BLK_PERM_CONSISTENT_READ | (blk_supports_write_perm(s->blk) ? BLK_PERM_WRITE : 0), BLK_PERM_ALL, &error_fatal); s->sdn = blk_getlength(s->blk) / 512; }
    s->con = graphic_console_init(NULL, 0, &gfx_ops, s); qemu_console_resize(s->con, 640, 480);
    qemu_input_handler_activate(qemu_input_handler_register(DEVICE(c), &kbd));
    qemu_chr_fe_init(&s->uart, serial_hd(0), &error_abort); qemu_chr_fe_set_handlers(&s->uart, rx_can, rx, NULL, NULL, s, NULL, true);
    s->vt = timer_new_ns(QEMU_CLOCK_VIRTUAL, vid_tick, s); s->st = timer_new_ns(QEMU_CLOCK_VIRTUAL, snd_tick, s);
    if (s->wav_path && !(s->wav = fopen(s->wav_path, "wb"))) { error_report("書けません: %s", s->wav_path); exit(1); }
    if (s->audiodev) {
        struct audsettings as = { .freq = 48000, .nchannels = 2, .fmt = AUDIO_FORMAT_F32, .endianness = HOST_BIG_ENDIAN }; Error *e = NULL;
        s->card.state = audio_state_by_name(s->audiodev, &e);
        if (s->card.state && AUD_register_card("kinocom93", &s->card, &e)) { s->voice = AUD_open_out(&s->card, NULL, "out", s, snd_out, &as); if (s->voice) AUD_set_active_out(s->voice, 1); }
        else { warn_report("音を鳴らせません: %s", error_get_pretty(e)); error_free(e); }
    }
    qemu_register_reset(k93_reset, s);
}
static bool get_test(Object *o, Error **e) { return K93_OF(o)->test; }
static void set_test(Object *o, bool v, Error **e) { K93_OF(o)->test = v; }
static char *get_wav(Object *o, Error **e) { return g_strdup(K93_OF(o)->wav_path); }
static void set_wav(Object *o, const char *v, Error **e) { g_free(K93_OF(o)->wav_path); K93_OF(o)->wav_path = g_strdup(v); }
static char *get_aud(Object *o, Error **e) { return g_strdup(K93_OF(o)->audiodev); }
static void set_aud(Object *o, const char *v, Error **e) { g_free(K93_OF(o)->audiodev); K93_OF(o)->audiodev = g_strdup(v); }
static void k93_class_init(ObjectClass *oc, void *data)
{
    MachineClass *mc = MACHINE_CLASS(oc);
    mc->desc = "Kinocom93 (Pisces 250MHz, 256MB)"; mc->init = k93_init; mc->max_cpus = 1; mc->is_default = true; mc->default_cpu_type = TYPE_PISCES_CPU;
    mc->block_default_type = IF_SD; mc->no_parallel = mc->no_floppy = mc->no_cdrom = 1; mc->default_ram_size = 256 << 20;
    object_class_property_add_bool(oc, "test", get_test, set_test); object_class_property_set_description(oc, "test", "+0x10070 に書くか、自分自身へ跳ぶと、エミュレータを終える");
    object_class_property_add_str(oc, "wav", get_wav, set_wav); object_class_property_set_description(oc, "wav", "音を 48kHz の生の値 (f32 x 2) で書き出すファイル");
    object_class_property_add_str(oc, "audiodev", get_aud, set_aud); object_class_property_set_description(oc, "audiodev", "音を鳴らす -audiodev の id");
}
static const TypeInfo k93_type = { .name = TYPE_K93, .parent = TYPE_MACHINE, .instance_size = sizeof(K93), .class_init = k93_class_init };
static void k93_register(void) { type_register_static(&k93_type); }
type_init(k93_register)
