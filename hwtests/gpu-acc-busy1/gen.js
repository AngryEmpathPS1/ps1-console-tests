'use strict';
// Writes main.cpp (and the Makefile) beside it: the CPU's cost of ONE GPU register access (GPUSTAT read, GP0 NOP store, GPUREAD
// read) k cycles after a CPU-fed primitive, k swept 0..381 - in warm code, each word stored as the fuzz host stores it.
//   node hwtests/gpu-acc-busy1/gen.js, then node hwtests/build.js gpu-acc-busy1
const fs = require('fs'), path = require('path');
const SLED = 384, KSTEP = 3, NK = 128;
// primitives, drawn in a0-lose2's area (x 0-127, y 256-319, offset (0,256)); the words exactly as stored
const PRIMS = [
  ['NONE', []],
  ['TRI', [0x20206040, (4 << 16) | 4, (4 << 16) | 60, (40 << 16) | 4]],                                    // GP0(20h) flat triangle
  ['TTRI', [0x24808080, (4 << 16) | 4, 0x00000000, (4 << 16) | 60, 0x01000038, (40 << 16) | 4, 0x00002400]],   // GP0(24h), 15-bit page 0
  ['PLINE', [0x48ff8040, (2 << 16) | 2, (30 << 16) | 100, (60 << 16) | 10, 0x55555555]],                   // GP0(48h) mono poly-line
  ['FILL', [0x02303030, (256 << 16) | 0, (16 << 16) | 64]],                                                // GP0(02h) 64 x 16
];
const ACCS = [
  ['STAT', 'lw %[v], 0x814(%[b])'],
  ['GP0', 'sw $zero, 0x810(%[b])'],      // GP0(00h), a NOP command word
  ['READ', 'lw %[v], 0x810(%[b])'],
];
const hex = (v) => '0x' + (v >>> 0).toString(16);
let fns = '';
PRIMS.forEach(([pn, words], p) => ACCS.forEach(([an, acc], a) => {
  const st = words.map((w) => `        "lui $at, ${hex(w >>> 16)}\\n"\n        "ori $at, $at, ${hex(w & 0xFFFF)}\\n"\n        "sw $at, 0x810(%[b])\\n"\n`).join('');
  fns += `static uint32_t pr_${p}_${a}(uint32_t b, uint32_t koff) {   // ${pn}, then ${an}
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\\n.set noreorder\\n.set noat\\n"
        "la $t1, 9f\\n"
        "subu $t1, $t1, %[k]\\n"
${st}        "jr $t1\\n"
        "nop\\n"
        ".rept ${SLED}\\n nop\\n .endr\\n"
        "9:\\n"
        "lw %[ta], 0x120(%[b])\\n"
        "${acc}\\n"
        "lw %[tb], 0x120(%[b])\\n"
        "nop\\n"
        ".set pop\\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
`;
}));
const table = PRIMS.map((_, p) => '{ ' + ACCS.map((_, a) => `pr_${p}_${a}`).join(', ') + ' }').join(',\n    ');
const src = `/*
 * gpu/gpu-acc-busy1 - THE CPU'S COST OF ONE GPU REGISTER ACCESS k CYCLES AFTER A CPU-FED PRIMITIVE: a GPUSTAT read, a GP0 NOP store
 * and a GPUREAD read, k = 0..${(NK - 1) * KSTEP} in steps of ${KSTEP}, behind nothing, a flat triangle, a textured triangle, a mono
 * poly-line and a 64 x 16 fill (the GPU session, 2026-12-08; the fuzzer's r3 GPU cold bias).
 *
 * WHY. The 7001 scoreboard's GPU cases run early COLD (r3, 52 cases: -35.6 cycles a case cold, -3.0 warm; no other mode does), and
 * the two shrunk walks (c6236e59f) grow their cold-only error in steps of 2-29 cycles at GPU register accesses after GPU work - a
 * GPUSTAT read after a CPU-fed poly-line, CPU-fed triangles, a fill - while their warm runs stay exact. This core charges a GPU
 * register access as any I/O access, whatever the GPU is doing. Cold code reaches each access later than warm code does; if the
 * console's access waits at some points of the GPU's work, cold and warm meet it at different k. This measures the curve.
 *
 * WHAT IT DOES. Per primitive and access: the GPU reset and idle (a0-lose2's prep), then one stretch of assembly - the primitive's
 * words stored to GP0 as the fuzz host stores them (lui / ori / sw through a base register), a jump into a NOP sled for k NOPs, a
 * Timer 2 read (system clock), the access, a Timer 2 read. It runs first with the base at a RAM buffer (the I-cache warmed, the
 * GPU untouched), then at once with the base at 1F801000h. The row's number is the two timer reads' difference: the access and
 * one timer read. NONE is the baseline.
 *
 * READ IT LIKE THIS. Each line: the primitive, the access, then runs "k0-k1:c" of equal cost c. A cost above NONE's at some k
 * is the console holding the access there. No assertions.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/gpu-acc-busy1.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x220] __attribute__((aligned(16)));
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
static uint32_t (*const PR[${PRIMS.length}][${ACCS.length}])(uint32_t, uint32_t) = {
    ${table}
};
static const char* const PN[${PRIMS.length}] = { ${PRIMS.map(([n]) => `"${n}"`).join(', ')} };
static const char* const AN[${ACCS.length}] = { ${ACCS.map(([n]) => `"${n}"`).join(', ')} };
static uint16_t cost[${PRIMS.length}][${ACCS.length}][${NK}];

int main() {
    printf("\\ngpu/gpu-acc-busy1\\n");
    printf("one GPU register access k NOPs after a CPU-fed primitive, warm; cost = Timer 2 around it (the access and one timer read).\\n");
    printf("Each line: primitive, access, runs k0-k1:cost. No assertions.\\n\\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    for (int p = 0; p < ${PRIMS.length}; p++) for (int a = 0; a < ${ACCS.length}; a++) for (int i = 0; i < ${NK}; i++) {
        const uint32_t koff = (uint32_t)(i * ${KSTEP}) * 4u;
        prep();
        PR[p][a]((uint32_t)&dummy[0], koff);
        cost[p][a][i] = (uint16_t)PR[p][a](0x1F801000u, koff);
    }
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int p = 0; p < ${PRIMS.length}; p++) for (int a = 0; a < ${ACCS.length}; a++) {
        printf("%s %s:", PN[p], AN[a]);
        int s = 0;
        for (int i = 1; i <= ${NK}; i++)
            if (i == ${NK} || cost[p][a][i] != cost[p][a][s]) { printf(" %d-%d:%d", s * ${KSTEP}, (i - 1) * ${KSTEP}, (int)cost[p][a][s]); s = i; }
        printf("\\n");
    }
    printf("\\ngpu/gpu-acc-busy1: Done.\\n");
    for (;;) VSync(0);
}
`;
fs.writeFileSync(path.join(__dirname, 'main.cpp'), src);
fs.writeFileSync(path.join(__dirname, 'Makefile'), 'TARGET = gpu-acc-busy1.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written');
