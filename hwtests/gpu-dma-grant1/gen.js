'use strict';
// Writes main.cpp (and the Makefile) beside it: WARM, a 16-word GPU DMA2 block, then Q = 0..15 nops after CHCR2's store, [a GPUSTAT read],
// a Timer 2 read - all asm, one function per (Q, stat), each line-aligned. Where does the block start to hold a read?
//   node hwtests/gpu-dma-grant1/gen.js, then node hwtests/build.js gpu-dma-grant1
const fs = require('fs'), path = require('path');
const QN = 16, REPS = 4;
const TRI = [0x20206040, (4 << 16) | 4, (4 << 16) | 60, (40 << 16) | 4];
const hex = (v) => '0x' + (v >>> 0).toString(16);
let asm = '', names = [];
for (let s = 0; s < 2; s++) for (let q = 0; q < QN; q++) {
  const nm = `grQ${q}S${s}`; names.push(nm);
  asm += `__asm__(".set push\\n.set noreorder\\n.set noat\\n.text\\n.align 4\\n.global ${nm}\\n${nm}:\\n"
    "  lw $t0, 0x120($a0)\\n"
    "  lui $at, 0x0400\\n  ori $at, $at, 0x0002\\n  sw $at, 0x814($a0)\\n"
    "  sw $a1, 0x0A0($a0)\\n"
    "  sw $a2, 0x0A4($a0)\\n"
    "  lui $at, 0x0100\\n  ori $at, $at, 0x0201\\n  sw $at, 0x0A8($a0)\\n"
    ${'"  nop\\n"'.repeat(q)}
    ${s ? '"  lw $t2, 0x814($a0)\\n"' : ''}
    "  lw $t1, 0x120($a0)\\n"
    "  nop\\n"
    "  subu $v0, $t1, $t0\\n"
    "  jr $ra\\n"
    "  andi $v0, $v0, 0xffff\\n"
    ".set pop\\n");
extern "C" uint32_t ${nm}(uint32_t b, uint32_t madr, uint32_t bcr);
`;
}
const src = `/*
 * gpu/gpu-dma-grant1 - HOW MANY CYCLES AFTER CHCR2'S STORE DOES A GPU DMA BLOCK START TO HOLD A READ? (the GPU session, 2026-12-09)
 *
 * WHY. On the SCPH-7001 a Timer 2 read 1-4 cycles after CHCR2's store is not held by a 16-word block (io-cold-dmard1 c1e6bba5b warm 12 / 12 /
 * 14 / 15 at 0-3 nops; gpu-dma-size1 393171150), where gpu-dma-knee / -knee2 (a15dc6b70) hold one ~8 cycles in (their sled's own cycles) to
 * the block's end. A GPUSTAT read waits from 1 nop after the store (dmard1 37), not right after it (16). This core holds them all (36-37).
 * The grant cycle is DMA2's start against the CPU: this sweep reads it a nop at a time.
 *
 * WHAT IT DOES. WARM (each function run once against a RAM buffer first): lw Timer 2; GP1(04h) = 2; MADR2 (a triangle list in RAM); BCR2 = one
 * block of 16; CHCR2 = 01000201h; Q nops (0..15); [S1: a GPUSTAT read]; lw Timer 2. One asm function per (Q, S), each aligned to a 16-byte
 * line. The GPU reset and idle, the channel idle, before each. ${REPS} reps.
 *
 * READ IT LIKE THIS. Not held, a row is its instructions' cycles (a cycle a nop); held, it jumps to the block's end and stays flat until Q
 * carries the read past it. The first held Q is the grant. No assertions.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/gpu-dma-grant1.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t pk[16] __attribute__((aligned(16))) = { ${[].concat(...Array(4).fill(TRI)).map(hex).join(', ')} };
${asm}
static uint32_t (*const F[${names.length}])(uint32_t, uint32_t, uint32_t) = { ${names.join(', ')} };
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
    waitT2(2000);
}
static uint16_t w[${names.length}][${REPS}];

int main() {
    printf("\\ngpu/gpu-dma-grant1\\n");
    printf("WARM: a 16-word GPU DMA2 block, Q nops after CHCR2's store, [a GPUSTAT read], a Timer 2 read: cycles by Q. No assertions.\\n\\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    write32(0x1F8010F0u, read32(0x1F8010F0u) | 0x00000800u);   // DPCR: DMA2 enabled
    const uint32_t ra = (uint32_t)&pk[0];
    for (int r = 0; r < ${REPS}; r++) for (int f = 0; f < ${names.length}; f++) {
        prep(); F[f]((uint32_t)&dummy[0], (uint32_t)&dummy[0x100], 0x00010010u); w[f][r] = (uint16_t)F[f](0x1F801000u, ra, 0x00010010u);
    }
    gpuIdle(); dmaIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf(" Q   TIMER              +GPUSTAT\\n");
    for (int q = 0; q < ${QN}; q++) {
        printf("%2d ", q);
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)w[q][r]);
        printf("   ");
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)w[${QN} + q][r]);
        printf("\\n");
    }
    printf("\\ngpu/gpu-dma-grant1: Done.\\n");
    for (;;) VSync(0);
}
`;
fs.writeFileSync(path.join(__dirname, 'main.cpp'), src);
fs.writeFileSync(path.join(__dirname, 'Makefile'), 'TARGET = gpu-dma-grant1.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written');
