'use strict';
// Writes main.cpp (and the Makefile) beside it: a CPU-fed primitive's word stores timed end to end, COLD (BIOS FlushCache first) and
// warm, stored to GP0 and - the same instructions - to Timer 1's target register, with and without a GPUSTAT read after.
//   node hwtests/gpu-acc-cold1/gen.js, then node hwtests/build.js gpu-acc-cold1
const fs = require('fs'), path = require('path');
const PRIMS = [
  ['TRI', [0x20206040, (4 << 16) | 4, (4 << 16) | 60, (40 << 16) | 4]],
  ['TTRI', [0x24808080, (4 << 16) | 4, 0x00000000, (4 << 16) | 60, 0x01000038, (40 << 16) | 4, 0x00002400]],
  ['PLINE', [0x48ff8040, (2 << 16) | 2, (30 << 16) | 100, (60 << 16) | 10, 0x55555555]],
  ['FILL', [0x02303030, (256 << 16) | 0, (16 << 16) | 64]],
];
const TGTS = [['GP0', '0x810'], ['T1', '0x118']];   // Timer 1's target: an I/O register a store leaves harmless (restored after)
const ACCS = [['', ''], ['+STAT', '        "lw %[v], 0x814(%[b])\\n"\n']];
const hex = (v) => '0x' + (v >>> 0).toString(16);
let fns = '', names = [], list = [];
PRIMS.forEach(([pn, words]) => TGTS.forEach(([tn, off]) => ACCS.forEach(([an, acc]) => {
  const id = `${pn}_${tn}${an ? '_S' : ''}`;
  const st = words.map((w) => `        "lui $at, ${hex(w >>> 16)}\\n"\n        "ori $at, $at, ${hex(w & 0xFFFF)}\\n"\n        "sw $at, ${off}(%[b])\\n"\n`).join('');
  fns += `static uint32_t f_${id}(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\\n.set noreorder\\n.set noat\\n"
        "lw %[ta], 0x120(%[b])\\n"
${st}${acc}        "lw %[tb], 0x120(%[b])\\n"
        "nop\\n"
        ".set pop\\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
`;
  names.push(`"${pn} ${tn}${an}"`); list.push(`f_${id}`);
})));
const N = list.length, REPS = 4;
const src = `/*
 * gpu/gpu-acc-cold1 - A CPU-FED PRIMITIVE'S WORD STORES, TIMED END TO END, COLD AND WARM: to GP0 and - the same instructions - to
 * Timer 1's target register, with and without one GPUSTAT read after (the GPU session, 2026-12-08; the fuzzer's r3 GPU cold bias).
 *
 * WHY. The 7001 scoreboard's GPU cases run early COLD (r3: -35.6 cycles a case cold, -3.0 warm; no other fuzz mode does), and the
 * shrunk walks (c6236e59f) grow the cold-only error at CPU-fed polygons and GPU register reads. gpu-acc-busy1 (3d64f725a) showed a
 * GPU register access is not held while the GPU draws (warm). Left: the cold store sequences themselves. Stored to GP0 and to an
 * I/O register that is not the GPU's, the same code, cold: if GP0's costs the console more and this core not, it is the GPU's.
 *
 * WHAT IT DOES. Each of ${N} sequences (the primitive's words as the fuzz host stores them: lui / ori / sw through a base register;
 * then optionally lw GPUSTAT) between two Timer 2 reads (system clock). The GPU reset and idle first (a0-lose2's prep).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * ${REPS} reps each, every rep printed. Timer 1's target is restored after.
 *
 * READ IT LIKE THIS. A line: the sequence, then WARM's and COLD's cycles. COLD - WARM is what the cold fetches add; compare GP0's
 * with T1's for each primitive. No assertions.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/gpu-acc-cold1.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x220] __attribute__((aligned(16)));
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
static uint32_t (*const F[${N}])(uint32_t) = { ${list.join(', ')} };
static const char* const NM[${N}] = { ${names.join(', ')} };
static uint16_t w[${N}][${REPS}], c[${N}][${REPS}];

int main() {
    printf("\\ngpu/gpu-acc-cold1\\n");
    printf("a primitive's word stores (lui/ori/sw) between two Timer 2 reads, WARM and COLD (FlushCache), to GP0 or Timer 1's target. No assertions.\\n\\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), t1t = read16(0x1F801118u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    for (int r = 0; r < ${REPS}; r++) for (int i = 0; i < ${N}; i++) {
        prep(); F[i]((uint32_t)&dummy[0]); w[i][r] = (uint16_t)F[i](0x1F801000u);
        prep(); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u);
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
    printf("\\ngpu/gpu-acc-cold1: Done.\\n");
    for (;;) VSync(0);
}
`;
fs.writeFileSync(path.join(__dirname, 'main.cpp'), src);
fs.writeFileSync(path.join(__dirname, 'Makefile'), 'TARGET = gpu-acc-cold1.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written');
