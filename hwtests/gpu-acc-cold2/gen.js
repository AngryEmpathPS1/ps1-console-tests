'use strict';
// Writes main.cpp (and the Makefile) beside it: a CPU-fed triangle's four word stores, COLD and warm, to GP0 or (the same code) to
// Timer 1's target, then ONE follower access, between two Timer 2 reads - which accesses wait for a cold GP0 store's deferred cost?
//   node hwtests/gpu-acc-cold2/gen.js, then node hwtests/build.js gpu-acc-cold2
const fs = require('fs'), path = require('path');
const TRI = [0x20206040, (4 << 16) | 4, (4 << 16) | 60, (40 << 16) | 4];
const TGTS = [['GP0', '0x810'], ['T1', '0x118']];
const FOL = [
  ['NONE', ''],
  ['NOP8', '        "nop\\n"\n'.repeat(8)],
  ['NOP16', '        "nop\\n"\n'.repeat(16)],
  ['RAM', '        "lw %[v], 0(%[r])\\n"\n'],
  ['T1CNT', '        "lw %[v], 0x110(%[b])\\n"\n'],
  ['CHCR2', '        "lw %[v], 0x0A8(%[b])\\n"\n'],
  ['SPU', '        "lhu %[v], 0xDAA(%[b])\\n"\n'],
  ['GP1ACK', '        "sw %[g1], 0x814(%[b])\\n"\n'],
  ['GP0NOP', '        "sw $zero, 0x810(%[b])\\n"\n'],
  ['READ', '        "lw %[v], 0x810(%[b])\\n"\n'],
  ['STAT', '        "lw %[v], 0x814(%[b])\\n"\n'],
];
const hex = (v) => '0x' + (v >>> 0).toString(16);
let fns = '', names = [], list = [];
FOL.forEach(([fn, acc]) => TGTS.forEach(([tn, off]) => {
  const id = `${tn}_${fn}`;
  const st = TRI.map((w) => `        "lui $at, ${hex(w >>> 16)}\\n"\n        "ori $at, $at, ${hex(w & 0xFFFF)}\\n"\n        "sw $at, ${off}(%[b])\\n"\n`).join('');
  fns += `static uint32_t f_${id}(uint32_t b, uint32_t r) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\\n.set noreorder\\n.set noat\\n"
        "lw %[ta], 0x120(%[b])\\n"
${st}${acc}        "lw %[tb], 0x120(%[b])\\n"
        "nop\\n"
        ".set pop\\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
`;
  names.push(`"${tn} ${fn}"`); list.push(`f_${id}`);
}));
const N = list.length, REPS = 4;
const src = `/*
 * gpu/gpu-acc-cold2 - WHICH ACCESS PAYS A COLD GP0 STORE'S DEFERRED COST? A CPU-fed triangle's four word stores, cold and warm, to GP0
 * or (the same code) to Timer 1's target, then ONE follower access, between two Timer 2 reads (the GPU session, 2026-12-08).
 *
 * WHY. gpu-acc-cold1 (c1dc12942, SCPH-7001 x6): cold, a primitive's GP0 stores alone read 10-13 cycles UNDER this core, and with a
 * GPUSTAT read after they read the same as it - the stores' cost is paid by the GPUSTAT read, not by the stores (a posted store; the
 * cold-io / GPU paired knob PSX_GPS + PSX_GPR fits that, sum 76 -> 21). But the 7001 scoreboard's r3 GPU cases refute posting every cold
 * GP0 store: cases that are only GP0 stores and other ops (900011-0, -18) are exact on the core and go 22-30 early with it. So some
 * access the fuzz cases have and gpu-acc-cold1 had not also pays: more cold code (line refills), a RAM load, a GP1 / GP0 store, GPUREAD,
 * another device's register? Each row puts one of them after the stores.
 *
 * WHAT IT DOES. ${N} sequences: lw Timer 2; the triangle's 4 words (lui / ori / sw, as the fuzz host stores them) to GP0 or Timer 1's
 * target; one follower: NONE, 8 or 16 nops, a RAM load, Timer 1's counter, DMA2's CHCR, SPUCNT (lhu), GP1(02h) (acknowledge the GPU's IRQ),
 * a GP0 nop store, GPUREAD, GPUSTAT; lw Timer 2 (system clock). The GPU reset and idle first (gpu-acc-cold1's prep).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * ${REPS} reps each, every rep printed. Timer 1's target is restored after.
 *
 * READ IT LIKE THIS. A line: target and follower, then WARM's and COLD's cycles. For each follower, GP0 COLD minus T1 COLD against NONE's:
 * a follower that pays the deferred cost reads GP0 above T1 by the 10-13 that NONE lacks. No assertions.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/gpu-acc-cold2.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t ramw[4] __attribute__((aligned(16)));
__asm__(".set push\\n.set noreorder\\n.global ac_flush\\nac_flush:\\n  li $t1, 0x44\\n  j 0xA0\\n  nop\\n.set pop\\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void prep() {
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(GP0, 0x02404040u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    gpuIdle();
    waitT2(2000);
}

${fns}
static uint32_t (*const F[${N}])(uint32_t, uint32_t) = { ${list.join(', ')} };
static const char* const NM[${N}] = { ${names.join(', ')} };
static uint16_t w[${N}][${REPS}], c[${N}][${REPS}];

int main() {
    printf("\\ngpu/gpu-acc-cold2\\n");
    printf("a triangle's 4 word stores to GP0 or Timer 1's target, then one follower, between two Timer 2 reads, WARM and COLD (FlushCache). No assertions.\\n\\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), t1t = read16(0x1F801118u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    const uint32_t ra = (uint32_t)&ramw[0];
    for (int r = 0; r < ${REPS}; r++) for (int i = 0; i < ${N}; i++) {
        prep(); F[i]((uint32_t)&dummy[0], ra); w[i][r] = (uint16_t)F[i](0x1F801000u, ra);
        prep(); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u, ra);
    }
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(0x1F801118u, t1t);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < ${N}; i++) {
        printf("%-14s WARM", NM[i]);
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)c[i][r]);
        printf("\\n");
    }
    printf("\\ngpu/gpu-acc-cold2: Done.\\n");
    for (;;) VSync(0);
}
`;
fs.writeFileSync(path.join(__dirname, 'main.cpp'), src);
fs.writeFileSync(path.join(__dirname, 'Makefile'), 'TARGET = gpu-acc-cold2.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written');
