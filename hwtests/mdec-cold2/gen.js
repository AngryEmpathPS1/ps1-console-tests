'use strict';
// Writes main.cpp (and the Makefile) beside it: N cold stores to the MDEC's command register (a quant / scale table's command and words) or
// N cold loads of its status, against the same N on Timer 1 (on-die, the control), between two Timer 2 reads, warm and COLD.
// Built on cold-io's hwtests/io-cold-defer1 (its harness, prep and the BIOS FlushCache) - the MDEC session, 2026-12-13.
//   node hwtests/mdec-cold2/gen.js, then node hwtests/build.js mdec-cold2
const fs = require('fs'), path = require('path');
const hex = (v) => '0x' + (v >>> 0).toString(16);
// [name, stores [[offset, value]], load offset, load count]
const W = (n, cmd) => [[0x820, cmd]].concat(Array.from({ length: n - 1 }, (_, i) => [0x820, (0x01010101 * ((i % 7) + 1)) >>> 0]));
const T = (n) => Array.from({ length: n }, (_, i) => [0x118, (i * 37 + 11) & 0xFFFF]);
const CASES = [];
// quant tables back to back (each its command and 32 words), a decode command's words (DC-only blocks: 1000h words then FE00h padding), T1
const Q = (k) => [].concat(...Array.from({ length: k }, () => W(33, 0x40000001)));
const D = (n) => [[0x820, 0x30000000 | (n - 1)]].concat(Array.from({ length: n - 1 }, (_, i) => [0x820, i % 6 === 0 ? 0xFE001000 : 0xFE00FE00]));
for (const k of [1, 2, 3]) { CASES.push(['MDECQ' + 33 * k, Q(k), 0x824, 1]); CASES.push(['T1S' + 33 * k, T(33 * k), 0x110, 1]); }
for (const n of [32, 64]) CASES.push(['MDECD' + n, D(n), 0x824, 1]);
for (const n of [8, 32]) { CASES.push(['MDECO' + n, [], 0x820, n]); CASES.push(['T1L' + n, [], 0x110, n]); }
let asm = '', names = [], list = [];
for (const [id, st, lo, ln] of CASES) {
  const s = st.map(([o, v]) => `  lui $at, ${hex(v >>> 16)}\\n  ori $at, $at, ${hex(v & 0xFFFF)}\\n  sw $at, ${hex(o)}($a0)\\n`).join('');
  const l = Array.from({ length: ln }, () => `  lw $t1, ${hex(lo)}($a0)\\n`).join('');
  asm += `__asm__(".set push\\n.set noreorder\\n.set noat\\n.pushsection .text\\n.align 4\\n.global f_${id}\\nf_${id}:\\n  lw $t0, 0x120($a0)\\n${s}${l}  lw $t2, 0x120($a0)\\n  nop\\n  subu $v0, $t2, $t0\\n  jr $ra\\n  andi $v0, $v0, 0xFFFF\\n.popsection\\n.set pop\\n");\nextern "C" uint32_t f_${id}(uint32_t);\n`;
  names.push(`"${id}"`); list.push(`f_${id}`);
}
const N = list.length, REPS = 4;
const src = `/*
 * mdec/mdec-cold2 - DO LONG COLD RUNS OF MDEC STORES COST WHAT THIS CORE CHARGES? (the MDEC session, 2026-12-13; the owner is AngryEmpath)
 *
 * WHY. r3's 74 MDEC-mode cases run +28 cold (core slower), warm right; the cold error fits +0.26 a cycle per store to MDEC0 and +0.44 per load
 * of it (experiments/mdec1/cold/coldfit2.js, R2 0.71; the cases average ~105 MDEC0 stores). hwtests/mdec-cold1 (7001, 7501-u2, 1001): at 8 / 16
 * stores and 8-32 status loads the consoles AND this core price the MDEC as Timer 1, but at 33 stores this core charges the MDEC ~6 more than
 * T1 (254 / 248) and the consoles do not (247-251 both). So: past the first table, does it grow?
 *
 * WHAT IT DOES. Cold and warm, each on a cache line between two Timer 2 reads: 1 / 2 / 3 colour quant tables back to back (each 40000001h and
 * its 32 words; the MDEC reset first) against 33 / 66 / 99 stores to Timer 1's target; a decode command's 32 / 64 words (DC-only blocks); 8 / 32
 * loads of MDEC0 (the data port, nothing decoded) against T1's counter. ${REPS} reps, every rep printed.
 *
 * FORECAST (frozen before any console run). This core (PREDICTED.txt, v0.377.467) cold: MDEC - T1 +6 / +5 / ~0 at 33 / 66 / 99 stores (it does
 * NOT grow), a decode's 32 / 64 words 256 / 497, MDEC0 loads as T1's; warm alike but 99 (+10, the table busy). FORECAST: the consoles' cold
 * MDEC rows sit 3-8 below this core's at every length (r3's per-store fit), their T1 rows as this core's within the phase spread; if instead
 * the consoles' MDEC rows equal this core's, the per-store fit is a confound and r3's +28 sits in what the fuzz cases do around the stores.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/mdec-cold2.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define MDEC1 0x1F801824u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
__asm__(".set push\\n.set noreorder\\n.global ac_flush\\nac_flush:\\n  li $t1, 0x44\\n  j 0xA0\\n  nop\\n.set pop\\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
${asm}
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void prep() { write32(MDEC1, 0x80000000u); waitT2(2000); }

static uint32_t (*const F[${N}])(uint32_t) = { ${list.join(', ')} };
static const char* const NM[${N}] = { ${names.join(', ')} };
static uint16_t w[${N}][${REPS}], c[${N}][${REPS}];

int main() {
    printf("\\nmdec/mdec-cold2\\n");
    printf("quant tables / a decode command to MDEC0 or N stores to Timer 1's target, or N loads of MDEC0 / T1's counter, between two Timer 2 reads, WARM and COLD. No assertions.\\n\\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), t1t = read16(0x1F801118u);
    write16(T2_MODE, 0);
    for (int r = 0; r < ${REPS}; r++) for (int i = 0; i < ${N}; i++) {
        prep(); F[i]((uint32_t)&dummy[0]); w[i][r] = (uint16_t)F[i](0x1F801000u);
        prep(); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u);
    }
    write32(MDEC1, 0x80000000u);
    write16(0x1F801118u, t1t);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < ${N}; i++) {
        printf("%-8s WARM", NM[i]);
        for (int r = 0; r < ${REPS}; r++) printf(" %4d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < ${REPS}; r++) printf(" %4d", (int)c[i][r]);
        printf("\\n");
    }
    printf("\\nmdec/mdec-cold2: Done.\\n");
    for (;;) VSync(0);
}
`;
fs.writeFileSync(path.join(__dirname, 'main.cpp'), src);
fs.writeFileSync(path.join(__dirname, 'Makefile'), 'TARGET = mdec-cold2.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written');
