'use strict';
// Writes main.cpp (and the Makefile) beside it: GP0(E1h) from a known old texture page to a new one, k NOPs, one GPUSTAT read - warm,
// cold (BIOS FlushCache first), through the KSEG1 alias, and behind a small fill. node hwtests/gpu-e1-vis1/gen.js, then
// node hwtests/build.js gpu-e1-vis1.
const fs = require('fs'), path = require('path');
const K = 32;
const nopsOf = (k) => Array.from({ length: k }, () => '        "nop\\n"\n').join('');
let probes = '';
for (let k = 0; k < K; k++) {
  // a0 = the E1 word; NRM / KS1: the store through 1F801810h / BF801810h; FIL: a GP0(02h) fill's three words first (a1, a2, a3)
  probes += `static uint32_t nrm${k}(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\\n"
        "lui $t0, 0x1f80\\n"
        "sw %1, 0x1810($t0)\\n"
${nopsOf(k)}        "lw %0, 0x1814($t0)\\n"
        "nop\\n"
        ".set reorder\\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks1${k}(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\\n"
        "lui $t0, 0x1f80\\n"
        "lui $t1, 0xbf80\\n"
        "sw %1, 0x1810($t1)\\n"
${nopsOf(k)}        "lw %0, 0x1814($t0)\\n"
        "nop\\n"
        ".set reorder\\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil${k}(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\\n"
        "lui $t0, 0x1f80\\n"
        "sw %2, 0x1810($t0)\\n"
        "sw %3, 0x1810($t0)\\n"
        "sw %4, 0x1810($t0)\\n"
        "sw %1, 0x1810($t0)\\n"
${nopsOf(k)}        "lw %0, 0x1814($t0)\\n"
        "nop\\n"
        ".set reorder\\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
`;
}
const list = (name) => Array.from({ length: K }, (_, k) => `${name}${k}`).join(', ');
const src = `/*
 * gpu/gpu-e1-vis1 - WHEN A CPU-FED GP0(E1h) REACHES GPUSTAT: the texture page bits and bits 26 / 28 read k NOPs after the store,
 * k = 0..${K - 1}, warm, cold, through the KSEG1 alias and behind a small fill (the GPU session, 2026-12-08; the fuzzer's r3 GPU cold
 * cases, an outside review's hypothesis B).
 *
 * WHY. Fuzz case 900014-506 shrunk (r3-417, c6236e59f) stores E1000312h and reads GPUSTAT on the next instruction from cold code: the
 * SCPH-7001 reads 00800012h - the OLD page, bits 26 and 28 clear - and this core 14800312h, the new page and both ready. Warm, both
 * read bits 26 / 28 clear (the page was already 312h there). This core holds 26 / 28 clear GPU_DECODE_FIRST (5) cycles after a CPU's
 * GP0 word (gpu-a0-ready) but applies the command when it is fed: the page shows at once. The console's cold read says the page waits
 * for the word to leave the FIFO, or the word waits longer cold - one read cannot say which, nor whether the store sat in the CPU's
 * write queue (then the GPU would read idle: it read busy).
 *
 * WHAT IT DOES. The page set to 012h (E1000012h) and the GPU idle; then in one stretch of assembly E1000312h stored, k NOPs, GPUSTAT:
 *   WARM  the store to 1F801810h, the probe run three times and the last kept (a warm instruction cache: a NOP a cycle);
 *   COLD  the same, BIOS A(44h) FlushCache before each of three runs, the last kept (the probe's code fetched from RAM);
 *   KS1   warm, the store through BF801810h (KSEG1) - the GPUSTAT read through 1F801814h as in the others;
 *   FIL   warm, a 16 x 2 fill (GP0(02h) at (512,400)) stored just before the E1 word: the word behind a drawing command.
 *
 * READ IT LIKE THIS. Per k, the page bits (GPUSTAT & 7FFh: 012 old, 312 new) and bits 26/27/28. The first k at which each turns says
 * when the page is published and when the ready bits return; if the page turns with the bits, the command applies as its word leaves
 * the FIFO. No assertions.
 *
 * THE RULE: run it here first: \`node tools/hwrunner.js hwtests/build/gpu-e1-vis1.exe --emu\`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

static volatile uint32_t *const GPU0 = (volatile uint32_t *)0x1F801810;
static volatile uint32_t *const GPU1 = (volatile uint32_t *)0x1F801814;
__asm__(".set push\\n.set noreorder\\n.global e1_flush\\ne1_flush:\\n  li $t1, 0x44\\n  j 0xA0\\n  nop\\n.set pop\\n");   // BIOS A(44h) FlushCache
extern "C" void e1_flush();

${probes}
static uint32_t (*const NRM[${K}])(uint32_t) = { ${list('nrm')} };
static uint32_t (*const KS1[${K}])(uint32_t) = { ${list('ks1')} };
static uint32_t (*const FIL[${K}])(uint32_t, uint32_t, uint32_t, uint32_t) = { ${list('fil')} };

static void idle() { for (int i = 0; i < 100000 && (*GPU1 & 0x14000000) != 0x14000000; i++) { } }
static void oldPage() { idle(); *GPU0 = 0xE1000012u; idle(); for (volatile int i = 0; i < 200; i++) { } }
static int firstNew(const uint32_t* v) { for (int k = 0; k < ${K}; k++) if ((v[k] & 0x7FF) == 0x312) return k; return -1; }
static int firstSet(const uint32_t* v, int bit) { for (int k = 0; k < ${K}; k++) if ((v[k] >> bit) & 1) return k; return -1; }

int main() {
    initVideo(320, 240);
    printf("\\ngpu/gpu-e1-vis1\\n");
    printf("GP0(E1h) 012h -> 312h, k NOPs, GPUSTAT: page bits and 26/27/28. No assertions.\\n\\n");
    EnterCriticalSection();
    *GPU1 = 0x04000000;                         /* DMA off: the CPU feeds the words */
    static uint32_t w[${K}], c[${K}], s[${K}], f[${K}];
    for (int k = 0; k < ${K}; k++)
        for (int rep = 0; rep < 3; rep++) {
            oldPage(); w[k] = NRM[k](0xE1000312u);
            oldPage(); e1_flush(); c[k] = NRM[k](0xE1000312u);
            oldPage(); s[k] = KS1[k](0xE1000312u);
            oldPage(); f[k] = FIL[k](0xE1000312u, 0x02000000u, (400u << 16) | 512u, (2u << 16) | 16u);
        }
    oldPage();
    ExitCriticalSection();
    static const char* NAMES[4] = { "WARM", "COLD", "KS1", "FIL" };
    const uint32_t* SETS[4] = { w, c, s, f };
    for (int t = 0; t < 4; t++) {
        printf("%s:\\n", NAMES[t]);
        for (int k = 0; k < ${K}; k++) {
            const uint32_t v = SETS[t][k];
            printf("  %s k=%2d  GPUSTAT %08x  page %03x  26/27/28 %d%d%d\\n", NAMES[t], k, (int)v, (int)(v & 0x7FF), (int)((v >> 26) & 1), (int)((v >> 27) & 1), (int)((v >> 28) & 1));
        }
        printf("  %s page new at k=%d, bit 28 at k=%d, bit 26 at k=%d\\n", NAMES[t], firstNew(SETS[t]), firstSet(SETS[t], 28), firstSet(SETS[t], 26));
    }
    printf("gpu/gpu-e1-vis1: Done.\\n");
    for (;;) { }
}
`;
const dir = __dirname;
fs.writeFileSync(path.join(dir, 'main.cpp'), src);
fs.writeFileSync(path.join(dir, 'Makefile'), 'TARGET = gpu-e1-vis1.elf\n\n\ninclude ../../common-test.mk\n');
console.log('written');
