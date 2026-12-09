'use strict';
// Writes main.cpp (and the Makefile) beside it: a DMA started (or only armed, or not started) from COLD code between two Timer 2 reads, then
// none or the device's own status read, with the end read at each word 0-3 of a cache line - does the line stream's word rule (io-cold-defer2)
// hold while a DMA channel is active? The GPU body is gpu-dma-size1's pad asm (the GPU session's, 391b393de) unchanged; MDEC's is the same shape.
//   node hwtests/io-cold-dmard1/gen.js, then node hwtests/build.js io-cold-dmard1
const fs = require('fs'), path = require('path');
const hex = (v) => '0x' + (v >>> 0).toString(16);
// [name, control register offset, control value, CHCR offset, CHCR value, status read]: the body is lw T2; lui/ori/sw control; sw MADR (a1);
// sw BCR (a2); lui/ori/sw CHCR; Q nops; [status read]; lw T2 - gpu-dma-size1's order exactly (control = GP1(04h) there).
const KINDS = [
  ['G', 0x814, 0x04000002, 0x0A8, 0x01000201, 'lw $t1, 0x814($a0)'],    // GPU DMA mode 2 (CPU -> GP0, requesting), DMA2 started: dma-size1
  ['GN', 0x814, 0x04000000, 0x0A8, 0x01000201, 'lw $t1, 0x814($a0)'],   // GPU DMA off (no request): DMA2 armed, never moves a word
  ['GOFF', 0x814, 0x04000002, 0x0A8, 0x00000201, 'lw $t1, 0x814($a0)'], // the same stores, CHCR2's start bit clear: no DMA active (the control)
  ['M', 0x824, 0x40000000, 0x088, 0x01000201, 'lw $t1, 0x824($a0)'],    // MDEC1: DMA0 request on; DMA0 started (a quant table into MDEC0)
  ['MN', 0x824, 0x00000000, 0x088, 0x01000201, 'lw $t1, 0x824($a0)'],   // MDEC1: requests off; DMA0 armed, never moves a word
];
// positions: [P nops before the first Timer 2 read, Q nops after the CHCR store]. Body 9 instructions: the end read at word (P + 9 + Q + fol) & 3.
const POS = [[0, 0], [1, 0], [2, 0], [3, 0], [0, 1], [0, 2], [0, 3]];
const FOL = [['', 0], ['+STAT', 1]];
let asm = '', names = [], list = [], kind = [];
KINDS.forEach(([k, co, cv, ho, hv, rd], ki) => POS.forEach(([P, Q]) => FOL.forEach(([fn, f]) => {
  const id = `${k}_P${P}Q${Q}${f ? '_S' : ''}`;
  asm += `__asm__(".set push\\n.set noreorder\\n.set noat\\n.pushsection .text\\n.align 4\\n.global f_${id}\\nf_${id}:\\n"
    ${'"  nop\\n"'.repeat(P)}
    "  lw $t0, 0x120($a0)\\n"
    "  lui $at, ${hex(cv >>> 16)}\\n  ori $at, $at, ${hex(cv & 0xFFFF)}\\n  sw $at, ${hex(co)}($a0)\\n"
    "  sw $a1, ${hex(ho - 8)}($a0)\\n"
    "  sw $a2, ${hex(ho - 4)}($a0)\\n"
    "  lui $at, ${hex(hv >>> 16)}\\n  ori $at, $at, ${hex(hv & 0xFFFF)}\\n  sw $at, ${hex(ho)}($a0)\\n"
    ${'"  nop\\n"'.repeat(Q)}${f ? `"  ${rd}\\n"` : ''}
    "  lw $t2, 0x120($a0)\\n"
    "  nop\\n"
    "  subu $v0, $t2, $t0\\n"
    "  jr $ra\\n"
    "  andi $v0, $v0, 0xffff\\n"
    ".popsection\\n.set pop\\n");
extern "C" uint32_t f_${id}(uint32_t b, uint32_t madr, uint32_t bcr);
`;
  names.push(`"${k} P${P}Q${Q} W${(P + 9 + Q + f) & 3}${fn}"`); list.push(`f_${id}`); kind.push(ki);
})));
const N = list.length, REPS = 4;
const src = `/*
 * io/io-cold-dmard1 - A COLD ON-DIE READ WHILE A DMA CHANNEL IS ACTIVE, BY ITS WORD IN THE LINE (cold-io, 2026-12-09)
 *
 * WHY. gpu-dma-size1 (the GPU session's, SCPH-7001 x6, 393171150): a DMA2 block started from cold code, the end Timer 2 read at word 1 / 2 / 3 /
 * 0 of its line, reads 20 / 27 / 24 / 22 on the console where this core reads 19 / 20 / 25 / 22. The core takes the code off the line stream
 * while ANY DMA channel is active (cbHere), so a word-2 read never gets the next-fill hold io-cold-defer2 measured (W2 33 against W0 29); and
 * keeping it in the stream overshoots words 1 and 0 by 13-15. r3 (5 seeds) has ~111 such reads per seed inside the cases' cold code (GPUREAD,
 * MDEC0 / MDEC1, GPUSTAT; experiments/coldio/gp0post/dmareach-preload.js) - so the rule reaches the fuzz scoreboard, MDEC's cold gap included.
 *
 * WHAT IT DOES. ${N} sequences, each starting on a cache line: P nops; lw Timer 2; lui / ori / sw the device's control (GP1(04h) or MDEC1);
 * sw MADR; sw BCR; lui / ori / sw CHCR; Q nops; none or the device's status read (GPUSTAT / MDEC1); lw Timer 2. Five kinds:
 *   G    GPU DMA mode 2 and DMA2 started: 16 GP0 NOPs (gpu-dma-size1's body, its exact asm)
 *   GN   GPU DMA off and DMA2 started: armed, never requested, never moves a word (stopped after)
 *   GOFF CHCR2's start bit clear: the same stores, no DMA active - the stream's own rule, the control
 *   M    MDEC1 DMA0 request on, DMA0 started: a 17-word luma quant table into MDEC0 (the MDEC reset first)
 *   MN   MDEC1 requests off, DMA0 started: armed, never requested (stopped after)
 * Positions: P = 0-3 with Q = 0, then P = 0 with Q = 1-3, so the end read takes every word twice (W in the row name).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * ${REPS} reps each, every rep printed. Every register written is restored after; each run's DMA waited out (bounded) or stopped.
 *
 * READ IT LIKE THIS. Down a kind's rows: the word rule while that DMA is active. G / GN / GOFF at one W: does an active DMA change the read at
 * all, and does it matter whether it ever moves a word. No assertions.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/io-cold-dmard1.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define MDEC1 0x1F801824u
#define CHCR0 0x1F801088u
#define CHCR2 0x1F8010A8u
#define DPCR 0x1F8010F0u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t gk[16] __attribute__((aligned(16)));   // 16 GP0 NOPs
static volatile uint32_t mq[17] __attribute__((aligned(16))) = { 0x40000000u, ${Array(16).fill('0x01010101u').join(', ')} };   // MDEC(2) luma table
__asm__(".set push\\n.set noreorder\\n.global ac_flush\\nac_flush:\\n  li $t1, 0x44\\n  j 0xA0\\n  nop\\n.set pop\\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
${asm}
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void dmaIdle(uint32_t ch) { for (int i = 0; i < 400000 && (read32(ch) & 0x01000000u); i++) {} }
static void stopAll() {
    dmaIdle(CHCR2); dmaIdle(CHCR0);
    write32(CHCR2, 0); write32(CHCR0, 0);   // an armed-but-never-requested channel (GN / MN) is stopped here
    write32(GP1, 0x04000000u); write32(MDEC1, 0x80000000u);
}
static void prep(int m) {
    stopAll(); gpuIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(MDEC1, 0x80000000u);
    (void)m;
    waitT2(2000);
}

static uint32_t (*const F[${N}])(uint32_t, uint32_t, uint32_t) = { ${list.join(', ')} };
static const char* const NM[${N}] = { ${names.join(', ')} };
static const uint8_t KI[${N}] = { ${kind.join(', ')} };
static uint16_t w[${N}][${REPS}], c[${N}][${REPS}];

int main() {
    printf("\\nio/io-cold-dmard1\\n");
    printf("a DMA2 / DMA0 started, armed only, or not started from cold code, then none or the device's status read, the end Timer 2 read at word 0-3, WARM and COLD. No assertions.\\n\\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint32_t dp = read32(DPCR), ma0 = read32(0x1F801080u), bc0 = read32(0x1F801084u), ma2 = read32(0x1F8010A0u), bc2 = read32(0x1F8010A4u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    write32(DPCR, dp | 0x00000808u);   // DPCR: DMA0 and DMA2 enabled
    for (int r = 0; r < ${REPS}; r++) for (int i = 0; i < ${N}; i++) {
        const int m = KI[i] >= 3;
        const uint32_t ra = m ? (uint32_t)&mq[0] : (uint32_t)&gk[0], bcr = m ? 0x00010011u : 0x00010010u;
        prep(m); F[i]((uint32_t)&dummy[0], (uint32_t)&dummy[0x100], bcr); w[i][r] = (uint16_t)F[i](0x1F801000u, ra, bcr);
        prep(m); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u, ra, bcr);
    }
    stopAll(); gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write32(0x1F801080u, ma0); write32(0x1F801084u, bc0); write32(0x1F8010A0u, ma2); write32(0x1F8010A4u, bc2);
    write32(DPCR, dp);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < ${N}; i++) {
        printf("%-18s WARM", NM[i]);
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)c[i][r]);
        printf("\\n");
    }
    printf("\\nio/io-cold-dmard1: Done.\\n");
    for (;;) VSync(0);
}
`;
fs.writeFileSync(path.join(__dirname, 'main.cpp'), src);
fs.writeFileSync(path.join(__dirname, 'Makefile'), 'TARGET = io-cold-dmard1.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written', N);
