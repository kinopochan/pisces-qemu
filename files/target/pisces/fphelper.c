/* target/pisces/fphelper.c -- 小数。正解は fp.h (回路の試験の正解役と同じ物)。
 *   4つ (2つ) とも、ふつうの大きさの答えになるときだけ、PC の小数の命令でまとめて計算する。それ以外は1つずつ fp.h で */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/helper-proto.h"
#include "fp.h"
#define SLOW32(f) do { PReg *d = vd, *a = va, *b = vb; for (int k = 0; k < 4; k++) d->w[k] = fp_op(f, a->w[k], b->w[k], d->w[k]); } while (0);
#define SLOW64(f) do { PReg *d = vd, *a = va, *b = vb; for (int k = 0; k < 2; k++) d->d[k] = fp_opd(f, a->d[k], b->d[k], d->d[k]); } while (0);
#define PLAIN(n) void HELPER(f32_##n)(void *vd, void *va, void *vb) { SLOW32(0x##n) } void HELPER(f64_##n)(void *vd, void *va, void *vb) { SLOW64(0x##n) }
#ifdef __x86_64__
#include <immintrin.h>
static bool have_fma;
static void __attribute__((constructor)) fp_probe(void) { __builtin_cpu_init(); have_fma = __builtin_cpu_supports("fma") && __builtin_cpu_supports("avx"); }
/* z: とても小さい入力を 0 に。ok: 答えが 2^-125 より大きく、無限でも NaN でもない。または、足す前の片方が 0 (答えは丸めなしで正しい) */
#define FMAF __attribute__((target("avx,fma")))
FMAF static inline __m128  zs(__m128 x) { __m128 e = _mm_castsi128_ps(_mm_set1_epi32(0x7f800000)); return _mm_and_ps(x, _mm_or_ps(_mm_cmpneq_ps(_mm_and_ps(x, e), _mm_setzero_ps()), _mm_set1_ps(-0.0f))); }
FMAF static inline __m128d zd(__m128d x) { __m128d e = _mm_castsi128_pd(_mm_set1_epi64x(0x7ff0000000000000ll)); return _mm_and_pd(x, _mm_or_pd(_mm_cmpneq_pd(_mm_and_pd(x, e), _mm_setzero_pd()), _mm_set1_pd(-0.0))); }
FMAF static inline __m128  oks(__m128 r) { __m128 m = _mm_andnot_ps(_mm_set1_ps(-0.0f), r); return _mm_and_ps(_mm_cmpgt_ps(m, _mm_set1_ps(0x1p-125f)), _mm_cmplt_ps(m, _mm_set1_ps(INFINITY))); }
FMAF static inline __m128d okd(__m128d r) { __m128d m = _mm_andnot_pd(_mm_set1_pd(-0.0), r); return _mm_and_pd(_mm_cmpgt_pd(m, _mm_set1_pd(0x1p-1021)), _mm_cmplt_pd(m, _mm_set1_pd(INFINITY))); }
/* zero: このときの 0 の答えは、そのまま正しい */
#define FAST(n, es, zeros, ed, zerod) \
FMAF static bool q32_##n(void *vd, void *va, void *vb) { \
    __m128 a = zs(_mm_load_ps(va)), b = zs(_mm_load_ps(vb)), c = zs(_mm_load_ps(vd)), o = _mm_setzero_ps(), r = es; (void)c; (void)o; \
    if (_mm_movemask_ps(_mm_or_ps(oks(r), _mm_and_ps(_mm_cmpeq_ps(r, o), zeros))) != 15) { return false; } _mm_store_ps(vd, r); return true; } \
FMAF static bool q64_##n(void *vd, void *va, void *vb) { \
    __m128d a = zd(_mm_load_pd(va)), b = zd(_mm_load_pd(vb)), c = zd(_mm_load_pd(vd)), o = _mm_setzero_pd(), r = ed; (void)c; (void)o; \
    if (_mm_movemask_pd(_mm_or_pd(okd(r), _mm_and_pd(_mm_cmpeq_pd(r, o), zerod))) != 3) { return false; } _mm_store_pd(vd, r); return true; } \
void HELPER(f32_##n)(void *vd, void *va, void *vb) { if (!have_fma || !q32_##n(vd, va, vb)) SLOW32(0x##n) } \
void HELPER(f64_##n)(void *vd, void *va, void *vb) { if (!have_fma || !q64_##n(vd, va, vb)) SLOW64(0x##n) }
#define ZS _mm_or_ps(_mm_cmpeq_ps(a, o), _mm_cmpeq_ps(b, o))
#define ZD _mm_or_pd(_mm_cmpeq_pd(a, o), _mm_cmpeq_pd(b, o))
FAST(01, _mm_add_ps(a, b), _mm_cmpeq_ps(a, _mm_xor_ps(b, _mm_set1_ps(-0.0f))), _mm_add_pd(a, b), _mm_cmpeq_pd(a, _mm_xor_pd(b, _mm_set1_pd(-0.0))))
FAST(02, _mm_sub_ps(a, b), _mm_cmpeq_ps(a, b), _mm_sub_pd(a, b), _mm_cmpeq_pd(a, b))
FAST(03, _mm_mul_ps(a, b), ZS, _mm_mul_pd(a, b), ZD)
FAST(04, _mm_fmadd_ps(a, b, c), _mm_and_ps(ZS, _mm_cmpeq_ps(c, o)), _mm_fmadd_pd(a, b, c), _mm_and_pd(ZD, _mm_cmpeq_pd(c, o)))
FAST(05, _mm_fnmadd_ps(a, b, c), _mm_and_ps(ZS, _mm_cmpeq_ps(c, o)), _mm_fnmadd_pd(a, b, c), _mm_and_pd(ZD, _mm_cmpeq_pd(c, o)))
FAST(06, _mm_fmsub_ps(a, b, c), _mm_and_ps(ZS, _mm_cmpeq_ps(c, o)), _mm_fmsub_pd(a, b, c), _mm_and_pd(ZD, _mm_cmpeq_pd(c, o)))
/* 比べる: NaN があれば偽 (x86 も同じ)。最小最大、丸め、整数へ: NaN や入らない値があれば、1つずつの方へ */
#define WRAP(n) void HELPER(f32_##n)(void *vd, void *va, void *vb) { if (!have_fma || !q32_##n(vd, va, vb)) SLOW32(0x##n) } \
                void HELPER(f64_##n)(void *vd, void *va, void *vb) { if (!have_fma || !q64_##n(vd, va, vb)) SLOW64(0x##n) }
#define PURE(n, oks_, es, okd_, ed) \
FMAF static bool q32_##n(void *vd, void *va, void *vb) { __m128 a = zs(_mm_load_ps(va)), b = zs(_mm_load_ps(vb)), r = es; (void)b; if (_mm_movemask_ps(oks_)) { return false; } _mm_store_ps(vd, r); return true; } \
FMAF static bool q64_##n(void *vd, void *va, void *vb) { __m128d a = zd(_mm_load_pd(va)), b = zd(_mm_load_pd(vb)), r = ed; (void)b; if (_mm_movemask_pd(okd_)) { return false; } _mm_store_pd(vd, r); return true; } WRAP(n)
#define NS _mm_setzero_ps()
#define ND _mm_setzero_pd()
PURE(10, NS, _mm_cmpeq_ps(a, b), ND, _mm_cmpeq_pd(a, b))
PURE(11, NS, _mm_cmpgt_ps(a, b), ND, _mm_cmpgt_pd(a, b))
PURE(12, NS, _mm_cmpge_ps(a, b), ND, _mm_cmpge_pd(a, b))
PURE(13, _mm_cmpunord_ps(a, b), _mm_blendv_ps(a, b, _mm_cmpgt_ps(a, b)), _mm_cmpunord_pd(a, b), _mm_blendv_pd(a, b, _mm_cmpgt_pd(a, b)))
PURE(14, _mm_cmpunord_ps(a, b), _mm_blendv_ps(a, b, _mm_cmpgt_ps(b, a)), _mm_cmpunord_pd(a, b), _mm_blendv_pd(a, b, _mm_cmpgt_pd(b, a)))
PURE(28, _mm_cmpunord_ps(a, a), _mm_round_ps(a, 8), _mm_cmpunord_pd(a, a), _mm_round_pd(a, 8))
PURE(29, _mm_cmpunord_ps(a, a), _mm_round_ps(a, 11), _mm_cmpunord_pd(a, a), _mm_round_pd(a, 11))
PURE(2a, _mm_cmpunord_ps(a, a), _mm_round_ps(a, 9), _mm_cmpunord_pd(a, a), _mm_round_pd(a, 9))
PURE(2b, _mm_cmpunord_ps(a, a), _mm_round_ps(a, 10), _mm_cmpunord_pd(a, a), _mm_round_pd(a, 10))
FMAF static bool q32_20(void *vd, void *va, void *vb) { _mm_store_ps(vd, _mm_cvtepi32_ps(_mm_load_si128(va))); return true; }
FMAF static bool q32_22(void *vd, void *va, void *vb) { __m128i r = _mm_cvttps_epi32(zs(_mm_load_ps(va))); if (_mm_movemask_epi8(_mm_cmpeq_epi32(r, _mm_set1_epi32(0x80000000)))) return false; _mm_store_si128(vd, r); return true; }
#define q64_20(d, a, b) false
#define q64_22(d, a, b) false
WRAP(20) WRAP(22)
#else
PLAIN(01) PLAIN(02) PLAIN(03) PLAIN(04) PLAIN(05) PLAIN(06) PLAIN(10) PLAIN(11) PLAIN(12) PLAIN(13) PLAIN(14) PLAIN(20) PLAIN(22) PLAIN(28) PLAIN(29) PLAIN(2a) PLAIN(2b)
#endif
PLAIN(21) PLAIN(23) PLAIN(30) PLAIN(31)
/* 割り算と平方根は、一番下の1つだけ。上は 0 */
#define ONE(n) void HELPER(f32_##n)(void *vd, void *va, void *vb) { PReg *d = vd, *a = va, *b = vb; d->d[0] = fp_op(0x##n, a->w[0], b->w[0], 0); d->d[1] = 0; } \
               void HELPER(f64_##n)(void *vd, void *va, void *vb) { PReg *d = vd, *a = va, *b = vb; d->d[0] = fp_opd(0x##n, a->d[0], b->d[0], 0); d->d[1] = 0; }
ONE(40) ONE(41)
void HELPER(fwiden)(void *vd, void *va, void *vb) { PReg *d = vd, a = *(PReg *)va; d->d[0] = fd_widen(a.w[0]); d->d[1] = fd_widen(a.w[1]); }
void HELPER(fnarrow)(void *vd, void *va, void *vb) { PReg *d = vd, a = *(PReg *)va; d->w[0] = fd_narrow(a.d[0]); d->w[1] = fd_narrow(a.d[1]); d->d[1] = 0; }
