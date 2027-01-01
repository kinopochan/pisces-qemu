/* target/pisces/cpu.h -- 自作の 64bit CPU「Pisces」。仕様は https://github.com/kinopochan/pisces の docs/isa.md */
#ifndef PISCES_CPU_H
#define PISCES_CPU_H
#include "cpu-qom.h"
#include "exec/cpu-defs.h"
#define A40 0xffffffffffull                     /* 番地は 40bit */
typedef union PReg { uint64_t d[2]; uint32_t w[4]; uint16_t h[8]; uint8_t b[16]; int64_t sd[2]; int32_t sw[4]; int16_t sh[8]; int8_t sb[16]; } PReg;
typedef struct CPUArchState {
    PReg r[64] QEMU_ALIGNED(16);
    uint64_t pc, vbr, epc[16];
    uint32_t ctx;                               /* [3:1] 割り込みの段 [0] 同期の例外の中 */
    uint32_t prev[16], cause[16], insn[16];
    struct {} end_reset_fields;
    uint32_t irq;                               /* 線の様子。bit n = 段 n */
    void (*ack)(void *, int); void *ack_opaque; /* 段 n の割り込みを受けた */
    bool stop;                                  /* 自分自身へ跳んだら終わる (試験用。終了コード 125) */
} CPUPiscesState;
struct ArchCPU { CPUState parent_obj; CPUPiscesState env; };
struct PiscesCPUClass { CPUClass parent_class; DeviceRealize parent_realize; ResettablePhases parent_phases; };
#define CPU_RESOLVING_TYPE TYPE_PISCES_CPU
void pisces_translate_init(void);
void pisces_except(CPUPiscesState *env, int num, uint64_t ret, uint32_t insn, int ctx);
#include "exec/cpu-all.h"
static inline void cpu_get_tb_cpu_state(CPUPiscesState *env, vaddr *pc, uint64_t *cs_base, uint32_t *flags) { *pc = env->pc; *cs_base = 0; *flags = 0; }
#endif
