// fp.h -- f32 (fp_op) と f64 (fp_opd) の命令の正解。PC の小数で計算し、違う所 (とても小さい数は 0、NaN は1種類) だけ直す。エミュレータと、回路の試験の正解役が使う
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "ftab.h"
#define FNAN 0x7fc00000u
static float  fp_f(uint32_t u) { float r; memcpy(&r, &u, 4); return r; }
static uint32_t fp_u(float r) { uint32_t u; memcpy(&u, &r, 4); return u; }
static int fp_nan(uint32_t u) { return (u & 0x7fffffff) > 0x7f800000; }
static uint32_t fp_z(uint32_t u) { return u & 0x7f800000 ? u : u & 0x80000000; }          // 小さい数は 0
static uint32_t fp_fma(uint32_t a, uint32_t b, uint32_t c) {
  if (fp_nan(a) || fp_nan(b) || fp_nan(c)) return FNAN;
  volatile float x = fp_f(fp_z(a)), y = fp_f(fp_z(b)), z = fp_f(fp_z(c)); float r = fmaf(x, y, z);
  if (r != r) return FNAN;
  if (r != 0 && fabsf(r) <= 0x1p-125f) {                 // 小さい答え: 2^64 倍して計算し直す (指数に限りがないものとして丸めるため)
    if (fabsf(x) < fabsf(y)) x *= 0x1p64f; else y *= 0x1p64f;
    r = fmaf(x, y, z * 0x1p64f);
    r = fabsf(r) < 0x1p-62f ? copysignf(0, r) : r * 0x1p-64f;
  }
  return fp_u(r);
}
static uint32_t fp_est(int s, uint32_t u) {     // おおよその 1/x (s = 0)、1/√x (s = 1)
  uint32_t sg = u & 0x80000000, m = u & 0x7fffff; int e = u >> 23 & 255, i, l, v, x;
  if (fp_nan(u)) return FNAN;
  if (e == 0) return sg | 0x7f800000;
  if (s && sg) return FNAN;
  if (e == 255) return sg;
  if (s) { i = (~e & 1) << 6 | m >> 17; l = m >> 7 & 1023; x = 126 - ((e + 1) / 2 - 64); }
  else   { i = m >> 16;                 l = m >> 6 & 1023; x = 253 - e; }
  v = ftab[s][i][0] - (ftab[s][i][1] * l >> 10);
  if (v < 1 << 19) { v <<= 1; x--; }
  return x <= 0 ? sg : sg | (uint32_t)x << 23 | (uint32_t)(v & 0x7ffff) << 4;
}
// f: 命令の番号 (下の 8bit)
static uint32_t fp_op(int f, uint32_t a, uint32_t b, uint32_t c) {
  const uint32_t S = 0x80000000; uint32_t az = fp_z(a), bz = fp_z(b); float x = fp_f(az), y = fp_f(bz), r; int un = fp_nan(a) || fp_nan(b);
  switch (f) {
    case 0x01: return fp_fma(a, 0x3f800000, b);
    case 0x02: return fp_fma(a, 0x3f800000, b ^ S);
    case 0x03: return fp_fma(a, b, (a ^ b) & S);
    case 0x04: return fp_fma(a, b, c);
    case 0x05: return fp_fma(a ^ S, b, c);
    case 0x06: return fp_fma(a, b, c ^ S);
    case 0x08: return a ^ S;
    case 0x09: return a & ~S;
    case 0x10: return -(uint32_t)(!un && x == y);
    case 0x11: return -(uint32_t)(!un && x > y);
    case 0x12: return -(uint32_t)(!un && x >= y);
    case 0x13: return un ? fp_nan(a) ? fp_nan(b) ? FNAN : bz : az : x > y ? bz : az;
    case 0x14: return un ? fp_nan(a) ? fp_nan(b) ? FNAN : bz : az : y > x ? bz : az;
    case 0x20: return fp_u((float)(int32_t)a);
    case 0x21: return fp_u((float)a);
    case 0x22: return fp_nan(a) ? 0 : x >= 0x1p31f ? 0x7fffffff : x < -0x1p31f ? S : (uint32_t)(int32_t)x;
    case 0x23: return fp_nan(a) || x <= 0 ? 0 : x >= 0x1p32f ? ~0u : (uint32_t)x;
    case 0x28: r = rintf(x); break;
    case 0x29: r = truncf(x); break;
    case 0x2a: r = floorf(x); break;
    case 0x2b: r = ceilf(x); break;
    case 0x30: return fp_est(0, a);
    case 0x31: return fp_est(1, a);
    case 0x40: r = x / y; if (!un && fabsf(r) <= 0x1p-125f && r != 0) { r = x * 0x1p64f / y; r = fabsf(r) < 0x1p-62f ? copysignf(0, r) : r * 0x1p-64f; } un = un || r != r; return un ? FNAN : fp_u(r);
    case 0x41: r = sqrtf(x); break;
    default: return 0;
  }
  return r != r ? FNAN : fp_u(r);
}

// ---- f64。考え方は同じ
#define DNAN 0x7ff8000000000000ull
static double   fd_f(uint64_t u) { double r; memcpy(&r, &u, 8); return r; }
static uint64_t fd_u(double r) { uint64_t u; memcpy(&u, &r, 8); return u; }
static int fd_nan(uint64_t u) { return (u & ~0ull >> 1) > 0x7ff0000000000000ull; }
static uint64_t fd_z(uint64_t u) { return u & 0x7ff0000000000000ull ? u : u & 1ull << 63; }
static uint64_t fd_fma(uint64_t a, uint64_t b, uint64_t c) {
  if (fd_nan(a) || fd_nan(b) || fd_nan(c)) return DNAN;
  volatile double x = fd_f(fd_z(a)), y = fd_f(fd_z(b)), z = fd_f(fd_z(c)); double r = fma(x, y, z);
  if (r != r) return DNAN;
  if (r != 0 && fabs(r) <= 0x1p-1021) {
    if (fabs(x) < fabs(y)) x *= 0x1p128; else y *= 0x1p128;
    r = fma(x, y, z * 0x1p128);
    r = fabs(r) < 0x1p-894 ? copysign(0, r) : r * 0x1p-128;
  }
  return fd_u(r);
}
static uint32_t fd_narrow(uint64_t a) {         // f64 -> f32
  if (fd_nan(a)) return FNAN;
  double x = fd_f(fd_z(a)); volatile float r = (float)x;
  if (x != 0 && fabsf(r) <= 0x1p-125f) { x *= 0x1p64; r = (float)x; r = fabs(x) < 0x1p-70 || fabsf(r) < 0x1p-62f ? copysignf(0, r) : r * 0x1p-64f; }
  return fp_u(r);
}
static uint64_t fd_widen(uint32_t a) { return fp_nan(a) ? DNAN : fd_u((double)fp_f(fp_z(a))); }
static uint64_t fp_opd(int f, uint64_t a, uint64_t b, uint64_t c) {
  const uint64_t S = 1ull << 63; uint64_t az = fd_z(a), bz = fd_z(b); double x = fd_f(az), y = fd_f(bz), r; int un = fd_nan(a) || fd_nan(b);
  switch (f) {
    case 0x01: return fd_fma(a, 0x3ff0000000000000ull, b);
    case 0x02: return fd_fma(a, 0x3ff0000000000000ull, b ^ S);
    case 0x03: return fd_fma(a, b, (a ^ b) & S);
    case 0x04: return fd_fma(a, b, c);
    case 0x05: return fd_fma(a ^ S, b, c);
    case 0x06: return fd_fma(a, b, c ^ S);
    case 0x08: return a ^ S;
    case 0x09: return a & ~S;
    case 0x10: return -(uint64_t)(!un && x == y);
    case 0x11: return -(uint64_t)(!un && x > y);
    case 0x12: return -(uint64_t)(!un && x >= y);
    case 0x13: return un ? fd_nan(a) ? fd_nan(b) ? DNAN : bz : az : x > y ? bz : az;
    case 0x14: return un ? fd_nan(a) ? fd_nan(b) ? DNAN : bz : az : y > x ? bz : az;
    case 0x20: return fd_u((double)(int64_t)a);
    case 0x21: return fd_u((double)a);
    case 0x22: return fd_nan(a) ? 0 : x >= 0x1p63 ? ~S : x < -0x1p63 ? S : (uint64_t)(int64_t)x;
    case 0x23: return fd_nan(a) || x <= 0 ? 0 : x >= 0x1p64 ? ~0ull : (uint64_t)x;
    case 0x28: r = rint(x); break;
    case 0x29: r = trunc(x); break;
    case 0x2a: r = floor(x); break;
    case 0x2b: r = ceil(x); break;
    case 0x40: r = x / y; if (!un && fabs(r) <= 0x1p-1021 && r != 0) { r = x * 0x1p128 / y; r = fabs(r) < 0x1p-894 ? copysign(0, r) : r * 0x1p-128; } un = un || r != r; return un ? DNAN : fd_u(r);
    case 0x41: r = sqrt(x); break;
    default: return 0;
  }
  return r != r ? DNAN : fd_u(r);
}
