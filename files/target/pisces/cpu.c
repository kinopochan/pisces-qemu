/* target/pisces/cpu.c -- CPU の型、リセット、例外と割り込み、番地の対応 */
#include "qemu/osdep.h"
#include "qemu/qemu-print.h"
#include "qapi/error.h"
#include "cpu.h"
#include "exec/exec-all.h"
#include "exec/page-protection.h"
#include "hw/qdev-properties.h"
#include "tcg/debug-assert.h"

/* 例外に入る。行き先は VBR + 番号 * 64。段ごとに戻り先と状態を持つので、多重の割り込みでも退避は要らない */
void pisces_except(CPUPiscesState *env, int num, uint64_t ret, uint32_t insn, int ctx)
{
    env->epc[ctx] = ret; env->prev[ctx] = env->ctx; env->cause[ctx] = num; env->insn[ctx] = insn;
    env->ctx = ctx; env->pc = (env->vbr + num * 64) & A40;
}
static void pisces_set_pc(CPUState *cs, vaddr v) { cpu_env(cs)->pc = v & A40; }
static vaddr pisces_get_pc(CPUState *cs) { return cpu_env(cs)->pc; }
static void pisces_sync_from_tb(CPUState *cs, const TranslationBlock *tb) { cpu_env(cs)->pc = tb->pc; }
static void pisces_restore(CPUState *cs, const TranslationBlock *tb, const uint64_t *data) { cpu_env(cs)->pc = data[0]; }
static int pisces_level(CPUPiscesState *env) { return env->irq ? 31 - clz32(env->irq) : 0; }           /* 一番高い要求 */
static bool pisces_has_work(CPUState *cs) { return (cs->interrupt_request & CPU_INTERRUPT_HARD) && pisces_level(cpu_env(cs)) > cpu_env(cs)->ctx >> 1; }
static int pisces_mmu_index(CPUState *cs, bool ifetch) { return 0; }
static void pisces_set_irq(void *opaque, int n, int level)
{
    CPUState *cs = opaque; CPUPiscesState *env = cpu_env(cs);
    env->irq = deposit32(env->irq, n, 1, !!level);
    if (env->irq) cpu_interrupt(cs, CPU_INTERRUPT_HARD); else cpu_reset_interrupt(cs, CPU_INTERRUPT_HARD);
}
static bool pisces_exec_interrupt(CPUState *cs, int req)
{
    CPUPiscesState *env = cpu_env(cs); int n = pisces_level(env);
    if (!(req & CPU_INTERRUPT_HARD) || n <= env->ctx >> 1) return false;
    pisces_except(env, 8 + n, env->pc, 0, n << 1);
    if (env->ack) env->ack(env->ack_opaque, n);
    return true;
}
static void pisces_do_interrupt(CPUState *cs) { cs->exception_index = -1; }

/* MMU は無い。[39:38] が 0x: メモリ (256MB で折り返し)、10: I/O (下 21bit)、11: グラフィックの VRAM (1MB で折り返し) */
static hwaddr pisces_phys(vaddr a)
{
    a &= A40;
    return a >> 39 == 0 ? a & 0xfffffff : a >> 38 & 1 ? (3ull << 38 | (a & 0xfffff)) : (1ull << 39 | (a & 0x1fffff));
}
static bool pisces_tlb_fill(CPUState *cs, vaddr addr, int size, MMUAccessType t, int mmu_idx, bool probe, uintptr_t ra)
{
    vaddr page = addr & TARGET_PAGE_MASK;
    tlb_set_page(cs, page, pisces_phys(page), PAGE_READ | PAGE_WRITE | PAGE_EXEC, mmu_idx, TARGET_PAGE_SIZE);
    return true;
}
static hwaddr pisces_phys_debug(CPUState *cs, vaddr a) { return pisces_phys(a) & TARGET_PAGE_MASK; }

static void pisces_dump(CPUState *cs, FILE *f, int flags)
{
    CPUPiscesState *env = cpu_env(cs);
    for (int i = 0; i < 64; i++) qemu_fprintf(f, "r%-2d=%016" PRIx64 "%016" PRIx64 "%s", i, env->r[i].d[1], env->r[i].d[0], i & 1 ? "\n" : "  ");
    qemu_fprintf(f, "pc=%010" PRIx64 " ctx=%x vbr=%010" PRIx64 " epc=%010" PRIx64 " cause=%d irq=%02x\n", env->pc, env->ctx, env->vbr, env->epc[env->ctx], env->cause[env->ctx], env->irq);
}
static void pisces_reset_hold(Object *obj, ResetType type)
{
    CPUState *cs = CPU(obj); PiscesCPUClass *pc = PISCES_CPU_GET_CLASS(obj); CPUPiscesState *env = cpu_env(cs);
    if (pc->parent_phases.hold) pc->parent_phases.hold(obj, type);
    memset(env, 0, offsetof(CPUPiscesState, end_reset_fields));
    env->ctx = 14;                                  /* 段 7: 何も受けない */
}
static void pisces_realize(DeviceState *dev, Error **errp)
{
    CPUState *cs = CPU(dev); Error *err = NULL;
    cpu_exec_realizefn(cs, &err);
    if (err) { error_propagate(errp, err); return; }
    qemu_init_vcpu(cs); cpu_reset(cs);
    PISCES_CPU_GET_CLASS(dev)->parent_realize(dev, errp);
}
static void pisces_init(Object *obj) { qdev_init_gpio_in(DEVICE(obj), pisces_set_irq, 8); }
static ObjectClass *pisces_class_by_name(const char *model) { return object_class_by_name(TYPE_PISCES_CPU); }
#include "hw/core/sysemu-cpu-ops.h"
static const struct SysemuCPUOps pisces_sysemu_ops = { .get_phys_page_debug = pisces_phys_debug };
#include "hw/core/tcg-cpu-ops.h"
static const TCGCPUOps pisces_tcg_ops = {
    .initialize = pisces_translate_init, .synchronize_from_tb = pisces_sync_from_tb, .restore_state_to_opc = pisces_restore, .tlb_fill = pisces_tlb_fill,
    .cpu_exec_interrupt = pisces_exec_interrupt, .cpu_exec_halt = pisces_has_work, .do_interrupt = pisces_do_interrupt,
};
static Property pisces_props[] = { DEFINE_PROP_BOOL("stop", PiscesCPU, env.stop, false), DEFINE_PROP_END_OF_LIST() };
static void pisces_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass); CPUClass *cc = CPU_CLASS(klass); PiscesCPUClass *pc = PISCES_CPU_CLASS(klass);
    device_class_set_parent_realize(dc, pisces_realize, &pc->parent_realize);
    resettable_class_set_parent_phases(RESETTABLE_CLASS(klass), NULL, pisces_reset_hold, NULL, &pc->parent_phases);
    device_class_set_props(dc, pisces_props);
    cc->class_by_name = pisces_class_by_name; cc->has_work = pisces_has_work; cc->mmu_index = pisces_mmu_index;
    cc->dump_state = pisces_dump; cc->set_pc = pisces_set_pc; cc->get_pc = pisces_get_pc;
    cc->sysemu_ops = &pisces_sysemu_ops; cc->tcg_ops = &pisces_tcg_ops;
}
static const TypeInfo pisces_cpu_info = {
    .name = TYPE_PISCES_CPU, .parent = TYPE_CPU, .instance_size = sizeof(PiscesCPU), .instance_align = __alignof(PiscesCPU),
    .instance_init = pisces_init, .class_size = sizeof(PiscesCPUClass), .class_init = pisces_class_init,
};
static void pisces_register(void) { type_register_static(&pisces_cpu_info); }
type_init(pisces_register)
