'use strict';
// Writes main.cpp (and the Makefile) beside it: GP0 traffic timed between two Timer 2 reads, warm and COLD, into a GPU that is IDLE, DRAWING
// (a large gouraud quad, FIFO empty) or DRAWING with a triangle QUEUED behind it - the same function for all three states, so the code sits at
// the same line offsets and only the GPU's state differs.
//   node hwtests/gpu-acc-cold3/gen.js, then node hwtests/build.js gpu-acc-cold3
const fs = require('fs'), path = require('path');
const TRI = [0x20206040, (4 << 16) | 4, (4 << 16) | 60, (40 << 16) | 4];
const TTRI = [0x24808080, (4 << 16) | 4, 0x00000000, (4 << 16) | 60, 0x01000038, (40 << 16) | 4, 0x00002400];
const hex = (v) => '0x' + (v >>> 0).toString(16);
const st = (words, off) => words.map((w) => `        "lui $at, ${hex(w >>> 16)}\\n"\n        "ori $at, $at, ${hex(w & 0xFFFF)}\\n"\n        "sw $at, ${off}(%[b])\\n"\n`).join('');
const li = (v, off) => `        "lui $at, ${hex(v >>> 16)}\\n"\n        "ori $at, $at, ${hex(v & 0xFFFF)}\\n"\n        "sw $at, ${off}(%[b])\\n"\n`;
const SEQS = [
  ['TRI', st(TRI, '0x810')],
  ['TTRI', st(TTRI, '0x810')],
  ['TRI+STAT', st(TRI, '0x810') + '        "lw %[v], 0x814(%[b])\\n"\n'],
  // the fuzz host's GPU DMA: GP1(04h) = 2, MADR, BCR = 1 block of 4, CHCR = 01000201h (SyncMode 1, from RAM) - lui/ori/sw each; MADR from r
  ['DMA', li(0x04000002, '0x814') + '        "sw %[r], 0x0A0(%[b])\\n"\n' + li((1 << 16) | 4, '0x0A4') + li(0x01000201, '0x0A8')],
  // main's lead (2026-12-09): chains past the 16-word FIFO into a drawing GPU - where does the first store or block stall?
  ...[2, 3, 4, 5, 6].map((k) => ['TRIx' + k, st([].concat(...Array(k).fill(TRI)), '0x810')]),
  ['DMA16', li(0x04000002, '0x814') + '        "sw %[r], 0x0A0(%[b])\\n"\n' + li((1 << 16) | 16, '0x0A4') + li(0x01000201, '0x0A8')],
  ['DMA2x16', li(0x04000002, '0x814') + '        "sw %[r], 0x0A0(%[b])\\n"\n' + li((2 << 16) | 16, '0x0A4') + li(0x01000201, '0x0A8')],
];
let fns = '', names = [], list = [];
SEQS.forEach(([sn, body]) => {
  const id = sn.replace('+', '_').replace('x', 'X');
  fns += `static uint32_t f_${id}(uint32_t b, uint32_t r) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\\n.set noreorder\\n.set noat\\n"
        "lw %[ta], 0x120(%[b])\\n"
${body}        "lw %[tb], 0x120(%[b])\\n"
        "nop\\n"
        ".set pop\\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
`;
  names.push(`"${sn}"`); list.push(`f_${id}`);
});
const N = list.length, S = 3, REPS = 4;
const src = `/*
 * gpu/gpu-acc-cold3 - GP0 TRAFFIC INTO AN IDLE GPU AGAINST ONE STILL DRAWING, WARM AND COLD (the GPU session, 2026-12-09).
 *
 * WHY. The 7001 scoreboard's r3 GPU cases run early COLD on this core (-1911 over 69 cases, warm -174): a least-squares fit over their ops puts
 * it on GPU DMAs (-5.2 an op) and CPU-fed polygons (-9..-13), and the traced steps (fuzz 900011-18, the 900010-519 walk) are where stores or
 * blocks meet a GPU still drawing (STATUS "Where the r3 GPU cold bias lives", 166842fcb). gpu-acc-cold1 / -cold2 met an idle GPU only. No CPU
 * cold-stream knob reaches the walks. Here the same code runs against three GPU states; cold-io's io-cold-defer1 showed a GP0-vs-T1 comparison
 * mixes in the line offset, so this test compares a function with ITSELF - one function a sequence, the GPU's state the only difference.
 *
 * WHAT IT DOES. ${N} sequences between two Timer 2 reads (system clock): a triangle's 4 words (lui / ori / sw), a textured triangle's 7, the
 * triangle then a GPUSTAT read, the triangle by DMA2 (GP1(04h) = 2, MADR, BCR one block of 4, CHCR 01000201h; the fuzz host's way), and -
 * main's lead: r3's early cases are CHAINS into a drawing GPU - 2 to 6 triangles back to back (8-24 words, past the 16-word FIFO) and
 * DMA2 blocks of 16 and 2 x 16 words: where the first store or block stalls, and the next ones. Each
 * against the GPU: IDLE (reset, waited idle); DRAW (a gouraud quad over the whole 128 x 64 drawing area, stored just before: drawing, its FIFO
 * empty); DRAWQ (the same, and a 4-word triangle stored behind it, waiting in the FIFO).
 *   WARM: the sequence once at a RAM buffer (the I-cache warmed), then the state, then at 1F801000h;  COLD: BIOS A(44h) FlushCache, the state,
 *   then at 1F801000h. ${REPS} reps each, every rep printed.
 *
 * READ IT LIKE THIS. A line: the sequence and the state, then WARM's and COLD's cycles. Each sequence against its own IDLE line: what a drawing
 * GPU (and a queued word behind it) adds, warm and cold. No assertions.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/gpu-acc-cold3.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t pk[32] __attribute__((aligned(16))) = { ${[].concat(...Array(8).fill(TRI)).map(hex).join(', ')} };
__asm__(".set push\\n.set noreorder\\n.global ac_flush\\nac_flush:\\n  li $t1, 0x44\\n  j 0xA0\\n  nop\\n.set pop\\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void dmaIdle() { for (int i = 0; i < 400000 && (read32(0x1F8010A8u) & 0x01000000u); i++) {} }
static void prep() {
    gpuIdle(); dmaIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(GP0, 0x02404040u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    gpuIdle();
    waitT2(2000);
}
static void state(int s) {   // 0 IDLE; 1 DRAW: a gouraud quad over the drawing area; 2 DRAWQ: and a triangle queued behind it
    if (s == 0) return;
    write32(GP0, 0x38102030u); write32(GP0, 0u); write32(GP0, 0x00302010u); write32(GP0, 127u);
    write32(GP0, 0x00203010u); write32(GP0, (63u << 16)); write32(GP0, 0x00102030u); write32(GP0, (63u << 16) | 127u);
    if (s == 2) { write32(GP0, 0x20304050u); write32(GP0, (8u << 16) | 8u); write32(GP0, (8u << 16) | 40u); write32(GP0, (30u << 16) | 8u); }
    waitT2(16);
}

${fns}
static uint32_t (*const F[${N}])(uint32_t, uint32_t) = { ${list.join(', ')} };
static const char* const NM[${N}] = { ${names.join(', ')} };
static const char* const SN[${S}] = { "IDLE", "DRAW", "DRAWQ" };
static uint16_t w[${N}][${S}][${REPS}], c[${N}][${S}][${REPS}];

int main() {
    printf("\\ngpu/gpu-acc-cold3\\n");
    printf("GP0 traffic between two Timer 2 reads into an IDLE GPU, one DRAWing, one DRAWing with a triangle queued, WARM and COLD (FlushCache). No assertions.\\n\\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    write32(0x1F8010F0u, read32(0x1F8010F0u) | 0x00000800u);   // DPCR: DMA2 enabled
    const uint32_t ra = (uint32_t)&pk[0];
    for (int r = 0; r < ${REPS}; r++) for (int i = 0; i < ${N}; i++) for (int s = 0; s < ${S}; s++) {
        prep(); F[i]((uint32_t)&dummy[0], (uint32_t)&dummy[0x100]); state(s); w[i][s][r] = (uint16_t)F[i](0x1F801000u, ra);
        prep(); ac_flush(); state(s); c[i][s][r] = (uint16_t)F[i](0x1F801000u, ra);
    }
    gpuIdle(); dmaIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < ${N}; i++) for (int s = 0; s < ${S}; s++) {
        printf("%-9s %-6s WARM", NM[i], SN[s]);
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)w[i][s][r]);
        printf("  COLD");
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)c[i][s][r]);
        printf("\\n");
    }
    printf("\\ngpu/gpu-acc-cold3: Done.\\n");
    for (;;) VSync(0);
}
`;
fs.writeFileSync(path.join(__dirname, 'main.cpp'), src);
fs.writeFileSync(path.join(__dirname, 'Makefile'), 'TARGET = gpu-acc-cold3.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written');
