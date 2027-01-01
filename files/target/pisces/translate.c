/* target/pisces/translate.c -- 翻訳器。一口命令は TCG のベクトル (gvec) に、番地と曲がる命令は 64bit の整数に直す。命令の表 ops.h は isa.py が作る */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/translator.h"
#include "exec/exec-all.h"
#include "tcg/tcg-op.h"
#include "tcg/tcg-op-gvec.h"
#include "exec/helper-proto.h"
#include "exec/helper-gen.h"
#include "exec/log.h"
#define HELPER_H "helper.h"
#include "exec/helper-info.c.inc"
#undef  HELPER_H
#include "ops.h"
#define DISAS_LOOKUP  DISAS_TARGET_0        /* env->pc から次を探す */
#define DISAS_CHECK   DISAS_TARGET_1        /* 段が変わった: 割り込みを調べ直す */
typedef struct DisasContext { DisasContextBase base; CPUPiscesState *env; } DisasContext;
void pisces_translate_init(void) { }

#define R(n)     (offsetof(CPUPiscesState, r) + (n) * 16)
static TCGv_i64 rd64(int n) { TCGv_i64 t = tcg_temp_new_i64(); tcg_gen_ld_i64(t, tcg_env, R(n)); return t; }
static void wr64(int n, TCGv_i64 v) { tcg_gen_st_i64(v, tcg_env, R(n)); tcg_gen_st_i64(tcg_constant_i64(0), tcg_env, R(n) + 8); }      /* 上の 64bit は 0 */
static TCGv_ptr rptr(int n) { TCGv_ptr p = tcg_temp_new_ptr(); tcg_gen_addi_ptr(p, tcg_env, R(n)); return p; }
static TCGv_i64 addr(int ra, int64_t imm, int size)                         /* 揃っていない番地は、下の桁を無視する */
{
    TCGv_i64 t = rd64(ra);
    tcg_gen_addi_i64(t, t, imm); tcg_gen_andi_i64(t, t, A40 & -(uint64_t)size);
    return t;
}
static void setpc(uint64_t pc) { tcg_gen_st_i64(tcg_constant_i64(pc), tcg_env, offsetof(CPUPiscesState, pc)); }
static void jump(DisasContext *c, int n, uint64_t to)
{
    to &= A40;
    if (translator_use_goto_tb(&c->base, to)) { tcg_gen_goto_tb(n); setpc(to); tcg_gen_exit_tb(c->base.tb, n); }
    else { setpc(to); tcg_gen_lookup_and_goto_ptr(); }
}
static int find(uint32_t w)
{
    for (int k = 0; k < ARRAY_SIZE(op_tab); k++) if ((w & op_tab[k].mask) == op_tab[k].val) return op_tab[k].op;
    return O_UND;
}
typedef void fp3(TCGv_ptr, TCGv_ptr, TCGv_ptr);
static fp3 *fpfn(int f, bool dbl)
{
    switch (f) {
#define FP(n) case 0x##n: return dbl ? gen_helper_f64_##n : gen_helper_f32_##n;
    FP(01) FP(02) FP(03) FP(04) FP(05) FP(06) FP(10) FP(11) FP(12) FP(13) FP(14) FP(20) FP(21) FP(22) FP(23) FP(28) FP(29) FP(2a) FP(2b) FP(30) FP(31) FP(40) FP(41)
#undef FP
    }
    g_assert_not_reached();
}
static void shift(int op, int ew, int d, int a, uint32_t w)
{
    int m = (8 << ew) - 1;
    switch (op) {
    case O_SHLI: tcg_gen_gvec_shli(ew, R(d), R(a), w & m, 16, 16); return;
    case O_SHRI: tcg_gen_gvec_shri(ew, R(d), R(a), w & m, 16, 16); return;
    case O_SARI: tcg_gen_gvec_sari(ew, R(d), R(a), w & m, 16, 16); return;
    }
    TCGv_i32 n = tcg_temp_new_i32(); tcg_gen_ld_i32(n, tcg_env, R(w >> 8 & 63)); tcg_gen_andi_i32(n, n, m);
    if (op == O_SHL) tcg_gen_gvec_shls(ew, R(d), R(a), n, 16, 16);
    else if (op == O_SHR) tcg_gen_gvec_shrs(ew, R(d), R(a), n, 16, 16);
    else tcg_gen_gvec_sars(ew, R(d), R(a), n, 16, 16);
}
static void insn(DisasContext *c, uint32_t w)
{
    uint64_t pc = c->base.pc_next; int op = find(w), ew = w >> 26 & 3, d = w >> 20 & 63, a = w >> 14 & 63, b = w >> 8 & 63, sz;
    int64_t i12 = sextract32(w, 0, 12), i14 = sextract32(w, 0, 14), i20 = sextract32(w, 0, 20);
    TCGv_i64 t, u; TCGv_i128 q;
#define V3(f)  f(ew, R(d), R(a), R(b), 16, 16); break
#define CMP(x) tcg_gen_gvec_cmp(x, ew, R(d), R(a), R(b), 16, 16); break
    switch (op) {
    case O_ADD:   V3(tcg_gen_gvec_add);
    case O_SUB:   V3(tcg_gen_gvec_sub);
    case O_AND:   V3(tcg_gen_gvec_and);
    case O_OR:    V3(tcg_gen_gvec_or);
    case O_XOR:   V3(tcg_gen_gvec_xor);
    case O_ANDN:  V3(tcg_gen_gvec_andc);
    case O_SEL:   tcg_gen_gvec_bitsel(MO_64, R(d), R(d), R(a), R(b), 16, 16); break;
    case O_ADDI:  tcg_gen_gvec_addi(ew, R(d), R(a), i14, 16, 16); break;
    case O_ANDI:  tcg_gen_gvec_andi(ew, R(d), R(a), i14, 16, 16); break;
    case O_ORI:   tcg_gen_gvec_ori(ew, R(d), R(a), i14, 16, 16); break;
    case O_XORI:  tcg_gen_gvec_xori(ew, R(d), R(a), i14, 16, 16); break;
    case O_LI:    tcg_gen_gvec_dup_imm(ew, R(d), 16, 16, i20); break;
    case O_LIH:   tcg_gen_gvec_dup_imm(MO_64, R(d), 16, 16, i20 * 4096); break;
    case O_LIPC:  wr64(d, tcg_constant_i64((pc + i20 * 4) & A40)); break;
    case O_SHL: case O_SHR: case O_SAR: case O_SHLI: case O_SHRI: case O_SARI: shift(op, ew, d, a, w); break;
    case O_EXT:
        sz = 8 << (w >> 3 & 3);                                             /* 元の幅 */
        if (w >> 5 & 1) { tcg_gen_gvec_shli(ew, R(d), R(a), (8 << ew) - sz, 16, 16); tcg_gen_gvec_sari(ew, R(d), R(d), (8 << ew) - sz, 16, 16); }
        else tcg_gen_gvec_andi(ew, R(d), R(a), MAKE_64BIT_MASK(0, sz), 16, 16);
        break;
    case O_MUL:   V3(tcg_gen_gvec_mul);
    case O_AVGU: (ew ? gen_helper_avgu_h : gen_helper_avgu_b)(rptr(d), rptr(a), rptr(b)); break;
    case O_MULHU: case O_MULHS: if (ew == 1) { (op == O_MULHU ? gen_helper_mulhu_h : gen_helper_mulhs_h)(rptr(d), rptr(a), rptr(b)); break; } /* fall through */
    case O_CLZ: case O_CTZ: gen_helper_each(tcg_constant_i32(op * 4 + ew), rptr(d), rptr(a), rptr(b)); break;
    case O_DIVU: case O_DIVS: case O_REMU: case O_REMS:
        t = tcg_temp_new_i64();
        gen_helper_div(t, tcg_constant_i32(ew | (op == O_DIVS || op == O_REMS) << 2 | (op == O_REMU || op == O_REMS) << 3), rd64(a), rd64(b)); wr64(d, t); break;
    case O_CMPEQ:  CMP(TCG_COND_EQ);
    case O_CMPGT:  CMP(TCG_COND_GT);
    case O_CMPGTU: CMP(TCG_COND_GTU);
    case O_MINS:  V3(tcg_gen_gvec_smin);
    case O_MAXS:  V3(tcg_gen_gvec_smax);
    case O_MINU:  V3(tcg_gen_gvec_umin);
    case O_MAXU:  V3(tcg_gen_gvec_umax);
    case O_ADDSS: V3(tcg_gen_gvec_ssadd);
    case O_ADDUS: V3(tcg_gen_gvec_usadd);
    case O_SUBSS: V3(tcg_gen_gvec_sssub);
    case O_SUBUS: V3(tcg_gen_gvec_ussub);
    case O_SHUF:  gen_helper_shuf(rptr(d), rptr(a), rptr(b)); break;
    case O_SHUF2: gen_helper_shuf2(rptr(d), rptr(a), rptr(b)); break;
    case O_SPLAT: tcg_gen_gvec_dup_mem(ew, R(d), R(a), 16, 16); break;
    case O_MSK:   t = tcg_temp_new_i64(); gen_helper_msk(t, rptr(a), tcg_constant_i32(ew)); wr64(d, t); break;
    case O_ALGN: {
        int n = w & 15, k = n >> 3; TCGv_i64 x[3];                          /* ra の下、ra の上、rb の下、rb の上 と並べて、n バイト目から */
        for (int i = 0; i < 3; i++) { int j = k + i; x[i] = tcg_temp_new_i64(); tcg_gen_ld_i64(x[i], tcg_env, j < 2 ? R(a) + j * 8 : R(b) + (j - 2) * 8); }
        n = (n & 7) * 8; t = tcg_temp_new_i64(); u = tcg_temp_new_i64();
        tcg_gen_extract2_i64(t, x[0], x[1], n); tcg_gen_extract2_i64(u, x[1], x[2], n);
        tcg_gen_st_i64(t, tcg_env, R(d)); tcg_gen_st_i64(u, tcg_env, R(d) + 8); break;
    }
    case O_LD: case O_LDS:
        t = addr(a, i12, 1 << ew);
        tcg_gen_qemu_ld_i64(t, t, 0, MO_LE | ew | (op == O_LDS ? MO_SIGN : 0)); wr64(d, t); break;
    case O_LD_Q:
        q = tcg_temp_new_i128(); tcg_gen_qemu_ld_i128(q, addr(a, i12, 16), 0, MO_LE | MO_128 | MO_ATOM_NONE); tcg_gen_st_i128(q, tcg_env, R(d)); break;
    case O_ST: tcg_gen_qemu_st_i64(rd64(d), addr(a, i12, 1 << ew), 0, MO_LE | ew); break;
    case O_ST_Q:
        q = tcg_temp_new_i128(); tcg_gen_ld_i128(q, tcg_env, R(d)); tcg_gen_qemu_st_i128(q, addr(a, i12, 16), 0, MO_LE | MO_128 | MO_ATOM_NONE); break;
    case O_STM: gen_helper_stm(tcg_env, addr(a, (int64_t)(int8_t)w * 16, 16), rptr(d), rptr(b)); break;
    case O_CAS: t = tcg_temp_new_i64(); gen_helper_cas(t, tcg_env, addr(a, 0, 1 << ew), rd64(b), rd64(d), tcg_constant_i32(ew == 3)); wr64(d, t); break;
    case O_BZ: case O_BNZ: {
        TCGLabel *l = gen_new_label(); int64_t off = sextract32(d << 14 | (w & 0x3fff), 0, 20);
        t = rd64(a); if (ew < 3) tcg_gen_extract_i64(t, t, 0, 8 << ew);
        tcg_gen_brcondi_i64(op == O_BZ ? TCG_COND_EQ : TCG_COND_NE, t, 0, l);
        jump(c, 0, pc + 4); gen_set_label(l); jump(c, 1, pc + off * 4); c->base.is_jmp = DISAS_NORETURN; break;
    }
    case O_J:
        if (i20 == 0) gen_helper_self(tcg_env, tcg_constant_i64(pc)); else jump(c, 0, pc + i20 * 4);
        c->base.is_jmp = DISAS_NORETURN; break;
    case O_FENCE: break;
    case O_FENCE_I: jump(c, 0, pc + 4); c->base.is_jmp = DISAS_NORETURN; break;
    case O_CALL: wr64(d, tcg_constant_i64((pc + 4) & A40)); jump(c, 0, pc + i20 * 4); c->base.is_jmp = DISAS_NORETURN; break;
    case O_JR: case O_CALLR:
        t = addr(a, i12, 4); if (op == O_CALLR) wr64(d, tcg_constant_i64((pc + 4) & A40));
        tcg_gen_st_i64(t, tcg_env, offsetof(CPUPiscesState, pc)); c->base.is_jmp = DISAS_LOOKUP; break;
    case O_TRAP: gen_helper_except(tcg_env, tcg_constant_i32(16 + (b & 15)), tcg_constant_i64((pc + 4) & A40), tcg_constant_i32(w)); c->base.is_jmp = DISAS_LOOKUP; break;
    case O_RTE:  gen_helper_rte(tcg_env); c->base.is_jmp = DISAS_CHECK; break;
    case O_MFS:  t = tcg_temp_new_i64(); gen_helper_mfs(t, tcg_env, tcg_constant_i32(b & 7)); wr64(d, t); break;
    case O_MTS:  gen_helper_mts(tcg_env, tcg_constant_i32(b & 7), rd64(a)); if ((b & 7) == 1) { setpc((pc + 4) & A40); c->base.is_jmp = DISAS_CHECK; } break;
    case O_FWIDEN:  gen_helper_fwiden(rptr(d), rptr(a), rptr(b)); break;
    case O_FNARROW: gen_helper_fnarrow(rptr(d), rptr(a), rptr(b)); break;
    case O_FNEG: ew = w >> 26 & 1 ? MO_64 : MO_32; tcg_gen_gvec_xori(ew, R(d), R(a), 1ull << ((8 << ew) - 1), 16, 16); break;
    case O_FABS: ew = w >> 26 & 1 ? MO_64 : MO_32; tcg_gen_gvec_andi(ew, R(d), R(a), (1ull << ((8 << ew) - 1)) - 1, 16, 16); break;
    case O_UND:  gen_helper_except(tcg_env, tcg_constant_i32(1), tcg_constant_i64(pc), tcg_constant_i32(w)); c->base.is_jmp = DISAS_LOOKUP; break;
    default: fpfn(w & 255, w >> 26 & 1)(rptr(d), rptr(a), rptr(b)); break;
    }
}
static void tr_init(DisasContextBase *b, CPUState *cs) { container_of(b, DisasContext, base)->env = cpu_env(cs); b->max_insns = MIN(b->max_insns, -(b->pc_first | TARGET_PAGE_MASK) / 4); }
static void tr_tb_start(DisasContextBase *b, CPUState *cs) { }
static void tr_insn_start(DisasContextBase *b, CPUState *cs) { tcg_gen_insn_start(b->pc_next); }
static void tr_insn(DisasContextBase *b, CPUState *cs)
{
    DisasContext *c = container_of(b, DisasContext, base);
    insn(c, translator_ldl(c->env, b, b->pc_next)); b->pc_next += 4;
}
static void tr_stop(DisasContextBase *b, CPUState *cs)
{
    DisasContext *c = container_of(b, DisasContext, base);
    switch (b->is_jmp) {
    case DISAS_NORETURN: break;
    case DISAS_NEXT: case DISAS_TOO_MANY: jump(c, 0, b->pc_next); break;
    case DISAS_CHECK: tcg_gen_exit_tb(NULL, 0); break;
    default: tcg_gen_lookup_and_goto_ptr();
    }
}
static const TranslatorOps tr_ops = { .init_disas_context = tr_init, .tb_start = tr_tb_start, .insn_start = tr_insn_start, .translate_insn = tr_insn, .tb_stop = tr_stop };
void gen_intermediate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc, void *host_pc)
{
    DisasContext c = { };
    translator_loop(cs, tb, max_insns, pc, host_pc, &tr_ops, &c.base);
}
