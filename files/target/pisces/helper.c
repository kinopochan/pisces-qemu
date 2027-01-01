/* target/pisces/helper.c -- TCG の命令に直しにくい物 */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/exec-all.h"
#include "exec/helper-proto.h"
#include "exec/cpu_ldst.h"
#include "ops.h"
#ifdef __x86_64__
#include <immintrin.h>
#endif
void HELPER(except)(CPUPiscesState *env, uint32_t num, uint64_t ret, uint32_t insn) { pisces_except(env, num, ret, insn, env->ctx | 1); }
void HELPER(rte)(CPUPiscesState *env) { int c = env->ctx; env->pc = env->epc[c]; env->ctx = env->prev[c]; }
uint64_t HELPER(mfs)(CPUPiscesState *env, uint32_t n)
{
    int c = env->ctx;
    switch (n) { case 0: return env->vbr; case 1: return c; case 2: return env->epc[c]; case 3: return env->prev[c]; case 4: return env->cause[c]; default: return env->insn[c]; }
}
void HELPER(mts)(CPUPiscesState *env, uint32_t n, uint64_t v)
{
    int c = env->ctx;
    switch (n) { case 0: env->vbr = v & A40 & ~2047ull; break; case 1: env->ctx = v & 15; break; case 2: env->epc[c] = v & A40 & ~3ull; break; case 3: env->prev[c] = v & 15; break; }
}
/* 自分自身へ跳ぶ: 割り込みが来るまで PC を休ませる */
void HELPER(self)(CPUPiscesState *env, uint64_t pc)
{
    CPUState *cs = env_cpu(env);
    if (env->stop) { fflush(stdout); fprintf(stderr, "%010" PRIx64 " で止まった\n", pc); exit(125); }
    env->pc = pc; cs->halted = 1; cs->exception_index = EXCP_HLT; cpu_loop_exit(cs);
}
uint64_t HELPER(div)(uint32_t op, uint64_t a, uint64_t b)          /* op: [1:0] 幅 [2] 符号つき [3] 余り */
{
    int n = 8 << (op & 3), rem = op >> 3; uint64_t m = n == 64 ? ~0ull : (1ull << n) - 1; int64_t x, y;
    a &= m; b &= m;
    if (!b) return rem ? a : m;
    if (!(op & 4)) return rem ? a % b : a / b;
    x = (int64_t)(a << (64 - n)) >> (64 - n); y = (int64_t)(b << (64 - n)) >> (64 - n);
    if (y == -1) return rem ? 0 : -(uint64_t)x & m;
    return (rem ? x % y : x / y) & m;
}
/* 透過ストア。ふつうのメモリなら PC のメモリへ直に、I/O なら書く所を1バイトずつ */
void HELPER(stm)(CPUPiscesState *env, uint64_t a, void *vc, void *vm)
{
    PReg *c = vc, *m = vm; uint64_t *p;
    if (!((m->d[0] | m->d[1]) & 0x8080808080808080ull)) return;
    p = probe_write(env, a, 16, 0, GETPC());
    if (p) for (int k = 0; k < 2; k++) { uint64_t t = ((m->d[k] >> 7) & 0x0101010101010101ull) * 255; p[k] = (c->d[k] & t) | (p[k] & ~t); }
    else for (int k = 0; k < 16; k++) if (m->b[k] >> 7) cpu_stb_data_ra(env, a + k, c->b[k], GETPC());
}
uint64_t HELPER(cas)(CPUPiscesState *env, uint64_t a, uint64_t b, uint64_t c, uint32_t dbl)
{
    uint64_t v;
    if (a >> 38 == 2) return 0;                                    /* 共有のメモリはつながっていない */
    if (dbl) { v = cpu_ldq_le_data_ra(env, a, GETPC()); if (v == b) cpu_stq_le_data_ra(env, a, c, GETPC()); }
    else { v = cpu_ldl_le_data_ra(env, a, GETPC()); if (v == (uint32_t)b) cpu_stl_le_data_ra(env, a, c, GETPC()); }
    return v;
}
#ifdef __x86_64__
__attribute__((target("ssse3"))) void HELPER(shuf)(void *d, void *a, void *b) { _mm_store_si128(d, _mm_shuffle_epi8(_mm_load_si128(a), _mm_load_si128(b))); }
__attribute__((target("sse4.1"))) void HELPER(shuf2)(void *d, void *a, void *b)
{
    __m128i i = _mm_load_si128(b), x = _mm_shuffle_epi8(_mm_load_si128(d), i), y = _mm_shuffle_epi8(_mm_load_si128(a), i);
    _mm_store_si128(d, _mm_blendv_epi8(x, y, _mm_slli_epi16(i, 3)));                                                      /* 番号の bit4 で選ぶ */
}
#define SSE(n, f) void HELPER(n)(void *d, void *a, void *b) { _mm_store_si128(d, f(_mm_load_si128(a), _mm_load_si128(b))); }
SSE(mulhs_h, _mm_mulhi_epi16) SSE(mulhu_h, _mm_mulhi_epu16) SSE(avgu_b, _mm_avg_epu8) SSE(avgu_h, _mm_avg_epu16)
#else
#define ONE(n, f, x) void HELPER(n)(void *vd, void *va, void *vb) { PReg *d = vd, *a = va, *b = vb; for (int k = 0; k < 16 / sizeof a->f[0]; k++) d->f[k] = x; }
ONE(mulhs_h, sh, a->sh[k] * b->sh[k] >> 16) ONE(mulhu_h, h, (uint32_t)a->h[k] * b->h[k] >> 16) ONE(avgu_b, b, (a->b[k] + b->b[k] + 1) >> 1) ONE(avgu_h, h, (a->h[k] + b->h[k] + 1) >> 1)
void HELPER(shuf)(void *vd, void *va, void *vb) { PReg z, *a = va, *b = vb; for (int k = 0; k < 16; k++) z.b[k] = b->b[k] & 128 ? 0 : a->b[b->b[k] & 15]; *(PReg *)vd = z; }
void HELPER(shuf2)(void *vd, void *va, void *vb) { PReg z, *a = va, *b = vb, *c = vd; for (int k = 0; k < 16; k++) z.b[k] = b->b[k] & 128 ? 0 : b->b[k] & 16 ? a->b[b->b[k] & 15] : c->b[b->b[k] & 15]; *c = z; }
#endif
#define EACH(op, x) \
    case op * 4 + 0: for (int k = 0; k < 16; k++) { d->b[k] = x(b, sb, 8); } break; \
    case op * 4 + 1: for (int k = 0; k < 8; k++) { d->h[k] = x(h, sh, 16); } break; \
    case op * 4 + 2: for (int k = 0; k < 4; k++) { d->w[k] = x(w, sw, 32); } break; \
    case op * 4 + 3: for (int k = 0; k < 2; k++) { d->d[k] = x(d, sd, 64); } break;
#define X_CLZ(f, sf, n) (a->f[k] ? __builtin_clzll(a->f[k]) - (64 - n) : n)
#define X_CTZ(f, sf, n) (a->f[k] ? __builtin_ctzll(a->f[k]) : n)
#define X_HU(f, sf, n) ((unsigned __int128)a->f[k] * b->f[k] >> n)
#define X_HS(f, sf, n) ((__int128)a->sf[k] * b->sf[k] >> n)
#define X_AVG(f, sf, n) (((uint64_t)a->f[k] + b->f[k] + 1) >> 1)
void HELPER(each)(uint32_t op, void *vd, void *va, void *vb)       /* op: 命令 * 4 + 幅 */
{
    PReg *d = vd, *a = va, *b = vb;
    switch (op) { EACH(O_CLZ, X_CLZ) EACH(O_CTZ, X_CTZ) EACH(O_MULHU, X_HU) EACH(O_MULHS, X_HS) EACH(O_AVGU, X_AVG) }
}
uint64_t HELPER(msk)(void *va, uint32_t ew)
{
    PReg *a = va; uint32_t m = 0;
    switch (ew) {
    case 0: for (int k = 0; k < 16; k++) m |= (uint32_t)(a->b[k] >> 7) << k; break;
    case 1: for (int k = 0; k < 8; k++) m |= (uint32_t)(a->h[k] >> 15) << k; break;
    case 2: for (int k = 0; k < 4; k++) m |= (a->w[k] >> 31) << k; break;
    default: m = a->d[0] >> 63 | a->d[1] >> 63 << 1;
    }
    return m;
}
