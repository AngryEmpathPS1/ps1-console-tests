'use strict';
// Writes main.cpp (and the Makefile) beside it: four cold word / halfword stores to ONE device's registers, then one follower (none, a read of
// the same device, a read of another), between two Timer 2 reads, warm and COLD - does the console defer a cold store's cost to the next read
// of the same device on every device (one bus mechanism) or on the GPU alone (gpu-acc-cold1 / -cold2)?
//   node hwtests/io-cold-defer1/gen.js, then node hwtests/build.js io-cold-defer1
const fs = require('fs'), path = require('path');
// [name, store op, [[offset, value] x4], same-device read, other-device read]. Every value is harmless and restored after (see main()).
const DEVS = [
  ['GP0', 'sw', [[0x810, 0x20206040], [0x810, (4 << 16) | 4], [0x810, (4 << 16) | 60], [0x810, (40 << 16) | 4]], 'lw %v, 0x814', 'lw %v, 0x110'],   // a triangle; GPUSTAT; T1 counter
  ['MDEC', 'sw', [[0x820, 0x40000001], [0x820, 0x01010101], [0x820, 0x01010101], [0x820, 0x01010101]], 'lw %v, 0x824', 'lw %v, 0x110'],   // a colour quant table's head; MDEC1 status
  ['SPU', 'sh', [[0xD70, 0], [0xD72, 0], [0xD74, 0x1000], [0xD76, 0x0200]], 'lhu %v, 0xDAE', 'lw %v, 0x110'],   // voice 23's volumes, pitch, start (voice off); SPUSTAT
  ['DMA', 'sw', [[0x0A0, 0x00100000], [0x0A4, 0x00010010], [0x0A0, 0x00100000], [0x0A4, 0x00010010]], 'lw %v, 0x0A8', 'lw %v, 0x110'],   // DMA2's MADR / BCR (not started); CHCR2
  ['T1', 'sw', [[0x118, 0x20206040], [0x118, (4 << 16) | 4], [0x118, (4 << 16) | 60], [0x118, (40 << 16) | 4]], 'lw %v, 0x110', 'lw %v, 0x0F0'],   // on-die control; T1 counter; DPCR
];
const FOL = [['NONE', -1], ['SAME', 3], ['OTHER', 4]];
const hex = (v) => '0x' + (v >>> 0).toString(16);
let asm = '', names = [], list = [];
DEVS.forEach((d) => FOL.forEach(([fn, k]) => {
  const id = `${d[0]}_${fn}`;
  const st = d[2].map(([o, v]) => `  lui $at, ${hex(v >>> 16)}\\n  ori $at, $at, ${hex(v & 0xFFFF)}\\n  ${d[1]} $at, ${hex(o)}($a0)\\n`).join('');
  const fol = k < 0 ? '' : '  ' + d[k].replace('%v', '$t1') + '($a0)\\n';
  // every case starts on a line (.align 4): the first Timer 2 read at word 0, the stores at words 1-12, the follower at 13, the end read at 13 / 14
  asm += `__asm__(".set push\\n.set noreorder\\n.set noat\\n.pushsection .text\\n.align 4\\n.global f_${id}\\nf_${id}:\\n  lw $t0, 0x120($a0)\\n${st}${fol}  lw $t2, 0x120($a0)\\n  nop\\n  subu $v0, $t2, $t0\\n  jr $ra\\n  andi $v0, $v0, 0xFFFF\\n.popsection\\n.set pop\\n");\nextern "C" uint32_t f_${id}(uint32_t);\n`;
  names.push(`"${d[0]} ${fn}"`); list.push(`f_${id}`);
}));
const N = list.length, REPS = 4;
const src = `/*
 * io/io-cold-defer1 - IS A COLD STORE'S COST DEFERRED TO THE SAME DEVICE'S NEXT READ ON EVERY DEVICE, OR ON THE GPU ALONE? (cold-io, 2026-12-08)
 *
 * WHY. gpu-acc-cold1 / -cold2 (SCPH-7001 x6, c1dc12942 / e20c31d4b): from cold code a primitive's GP0 stores cost the console 10-13 cycles
 * LESS than this core charges, and the next GPUSTAT / GPUREAD read pays them back; no other follower pays (the paired knob PSX_GPS / PSX_GPR,
 * experiments/coldio/gp0post). On the 7001 scoreboard's r3, cold error is 9,501 against 3,810 warm, and after the GPU (2,063) the biggest cold
 * modes are MDEC (1,646), DMA (1,635) and SPU (1,047). If every device's cold stores are deferred to its next read, it is one bus mechanism.
 *
 * WHAT IT DOES. ${N} sequences, each starting on a cache line: lw Timer 2; four stores to ONE device (lui / ori / sw or sh, as the fuzz host
 * stores them) - GP0 (a triangle), MDEC0 (a quant table's first words, the MDEC reset first), SPU voice 23's registers (halfwords, voice off),
 * DMA2's MADR / BCR (not started), Timer 1's target (on-die, the control); then NONE, SAME (the device's own status: GPUSTAT, MDEC1, SPUSTAT,
 * CHCR2, T1's counter) or OTHER (Timer 1's counter; for T1, DPCR); lw Timer 2 (system clock). The GPU reset and idle first (gpu-acc-cold1).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * ${REPS} reps each, every rep printed. Every register written is restored after.
 *
 * READ IT LIKE THIS. Per device, COLD SAME - COLD NONE against T1's: a device whose stores are deferred reads NONE low and SAME high (GP0's
 * shape: 29 / 39 where T1 reads 35-43 / 37); one whose stores are paid at the store reads like T1. No assertions.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/io-cold-defer1.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define MDEC1 0x1F801824u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
__asm__(".set push\\n.set noreorder\\n.global ac_flush\\nac_flush:\\n  li $t1, 0x44\\n  j 0xA0\\n  nop\\n.set pop\\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
${asm}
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
    write32(MDEC1, 0x80000000u);
    waitT2(2000);
}

static uint32_t (*const F[${N}])(uint32_t) = { ${list.join(', ')} };
static const char* const NM[${N}] = { ${names.join(', ')} };
static uint16_t w[${N}][${REPS}], c[${N}][${REPS}];

int main() {
    printf("\\nio/io-cold-defer1\\n");
    printf("four stores to one device (GP0, MDEC0, SPU voice 23, DMA2 MADR/BCR, T1 target), then none / its own read / another, between two Timer 2 reads, WARM and COLD. No assertions.\\n\\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), t1t = read16(0x1F801118u);
    uint16_t v23[4]; for (int i = 0; i < 4; i++) v23[i] = read16(0x1F801D70u + 2 * i);
    const uint32_t ma2 = read32(0x1F8010A0u), bc2 = read32(0x1F8010A4u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    for (int r = 0; r < ${REPS}; r++) for (int i = 0; i < ${N}; i++) {
        prep(); F[i]((uint32_t)&dummy[0]); w[i][r] = (uint16_t)F[i](0x1F801000u);
        prep(); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u);
    }
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write32(MDEC1, 0x80000000u);
    for (int i = 0; i < 4; i++) write16(0x1F801D70u + 2 * i, v23[i]);
    write32(0x1F8010A0u, ma2); write32(0x1F8010A4u, bc2);
    write16(0x1F801118u, t1t);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < ${N}; i++) {
        printf("%-12s WARM", NM[i]);
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < ${REPS}; r++) printf(" %3d", (int)c[i][r]);
        printf("\\n");
    }
    printf("\\nio/io-cold-defer1: Done.\\n");
    for (;;) VSync(0);
}
`;
fs.writeFileSync(path.join(__dirname, 'main.cpp'), src);
fs.writeFileSync(path.join(__dirname, 'Makefile'), 'TARGET = io-cold-defer1.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written');
