/*
 * bus/bus-mcw - what a byte or halfword store leaves in a 32-bit on-die register (2026-12-15, cold-io; experiments/coldio/mcw/
 * FORECAST.md, which holds the forecast frozen before the first console run).
 *
 * WHY. psx-spx's "I/O Write Datasize" table (vendored reference/docs/psx-spx.txt ~39437, nocash's DIAG 8/16/32BIT WRITE TEST) says
 * MEMCTRL, I_MASK and the timers are "(w32)": a byte or halfword store writes the whole 32-bit bus word, the CPU register
 * left-shifted to the address's lane. The core has done that since M202 (ioWrite8 / ioWrite16: writeMemCtrl(val << lane)), judged
 * only on nocash's DIAG grades - none of our consoles has read it back. hwtests/bus-mcs's sb / sh rows store the register's own value
 * at its own address, which every candidate reads the same. Candidates (the forecast):
 *   W32    - the register gets (rt << 8 * (addr & 3)), masked to its bits (psx-spx; the core);
 *   LANES  - only the stored byte / halfword lanes change, the rest keep the old value;
 *   FLAT   - the register gets rt unshifted, whatever the lane;
 *   I32    - an unaligned byte / halfword store is ignored, an aligned one writes rt (psx-spx's "(i32)", as CACHE.CTRL).
 *
 * WHAT IT DOES. Interrupts off. For EXP3's Delay/Size (1F80100Ch - no region the test or the runner uses), I_MASK and Timer 1's
 * target: sw P (the old value), then one store of V (sw +0, sh +0 / +2, sb +0..+3, in inline asm so the whole register goes out),
 * then lw of the register. Every register is written back to the value found. A row:
 *   W <reg> <store> +<off> P <old as read back> V <stored> -> <read back>
 * No timing: one console run decides it (each row is a read-back, not a count). No assertions.
 * THE RULE: run here first: `node hwtests/run.js bus-mcw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include "../memctl/start.h"

#define EXP3D 0x1F80100Cu
#define IMASK 0x1F801074u
#define T1TGT 0x1F801118u

static void __attribute__((noinline)) st(uint32_t a, uint32_t v, int how) {
    switch (how) {
    case 0: __asm__ volatile("sw %0, 0(%1)" : : "r"(v), "r"(a) : "memory"); break;
    case 1: __asm__ volatile("sh %0, 0(%1)" : : "r"(v), "r"(a) : "memory"); break;
    default: __asm__ volatile("sb %0, 0(%1)" : : "r"(v), "r"(a) : "memory"); break;
    }
}

struct Row { uint32_t reg; int how; int off; uint32_t p, v, before, after; };
#define MAXR 64
static Row R[MAXR];
static int nr = 0;

static const uint32_t REG[3] = { EXP3D, IMASK, T1TGT };
static const char* const REGN[3] = { "exp3d", "imask", "t1tgt" };
static const char* const STN[3] = { "sw", "sh", "sb" };
/* two old / new pairs, every byte of each pair unlike. EXP3 delay bits 16-20 are its window size (1 SHL N bytes, psx-spx "Memory
 * Control 1"): r1 on the SCPH-7001 froze it, an sh / sb at +2 putting 1Ch there (a 256 MB EXP3 window over RAM). So every byte of P and V
 * keeps bits 0-4 zero, and no candidate - any lane, any shift - sets bits 16-20. */
static const uint32_t PP[2] = { 0x052040C0u, 0x29A06020u };
static const uint32_t VV[2] = { 0x2BE0A060u, 0x0E60E0A0u };

int main() {
    printf("\nbus/bus-mcw\n");
    printMemCtrlStart();
    printf("A byte / halfword / word store to EXP3 delay, I_MASK, Timer 1 target, read back by lw: W reg store +off P old V stored -> read. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t keep[3]; for (int r = 0; r < 3; r++) keep[r] = read32(REG[r]);
    for (int k = 0; k < 2; k++) for (int r = 0; r < 3; r++) {
        const int HOW[7] = { 0, 1, 1, 2, 2, 2, 2 }, OFF[7] = { 0, 0, 2, 0, 1, 2, 3 };
        for (int i = 0; i < 7 && nr < MAXR; i++) {
            Row& w = R[nr++];
            w.reg = (uint32_t)r; w.how = HOW[i]; w.off = OFF[i]; w.p = PP[k]; w.v = VV[k];
            write32(REG[r], PP[k]);
            w.before = read32(REG[r]);
            st(REG[r] + OFF[i], VV[k], HOW[i]);
            w.after = read32(REG[r]);
        }
    }
    for (int r = 0; r < 3; r++) write32(REG[r], keep[r]);
    ExitCriticalSection();
    for (int i = 0; i < nr; i++) {
        const Row& w = R[i];
        printf("W %s %s +%d P %08X V %08X -> %08X\n", REGN[w.reg], STN[w.how], w.off, (unsigned)w.before, (unsigned)w.v, (unsigned)w.after);
    }
    printf("\nbus/bus-mcw: Done.\n");
    for (;;) VSync(0);
}
