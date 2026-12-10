/*
 * obs-dma-pline - hwtests/gpu-dma-size1's measurement under the observer arm "pline" (experiments/observer/gen.js writes this file;
 * edit the generator). A line: pad and size, WARM's and COLD's cycles. No assertions.
 * Run it here first: node tools/hwrunner.js hwtests/build/obs-dma-pline.exe --emu --crumbs
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

/* THE OBSERVATION (experiments/observer/gen.js): EVERY arm carries every hook body, picked at run time by obsArm (one data word), so the
 * code and data of all the non-placement arms are the same bytes but that word - the compiler cannot lay one arm out unlike another
 * (the first build const-propagated the hook's argument away in some arms: main 984 / 988 / 992 bytes, the emulator's window 110 / 101 / 108) */
static volatile uint32_t obsArm = 8;   /* 1 pre, 2 clean, 3 mark, 4 buf, 5 sio, 6 cart, 7 p4k, 8 pline (from 1: a 0 puts the word in .bss and moves the data) */
static const char *const obsName[9] = { "?", "pre", "clean", "mark", "buf", "sio", "cart", "p4k", "pline" };
#define T2_COUNT_ 0x1F801120u
extern "C" void obs_putc(int c);
__asm__(".set push\n.set noreorder\n.global obs_putc\nobs_putc:\n  li $t1, 0x3C\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(3Ch) putchar: the runner's
static void __attribute__((noinline, noipa)) obs_hook(uint32_t v);
static void __attribute__((noinline, noipa)) obs_report(uint32_t a0, uint32_t a1);

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t pk[32] __attribute__((aligned(16))) = { 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004 };
__asm__(".set push\n.set noreorder\n.global ac_flush\nac_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.skip 0x20\n.align 4\n.global dmaP0\ndmaP0:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t dmaP0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global dmaP1\ndmaP1:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t dmaP1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global dmaP2\ndmaP2:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t dmaP2(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global dmaP3\ndmaP3:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t dmaP3(uint32_t b, uint32_t madr, uint32_t bcr);

static uint32_t (*const F[4])(uint32_t, uint32_t, uint32_t) = { dmaP0, dmaP1, dmaP2, dmaP3 };
static const uint32_t BCR[5] = { 0x10001, 0x10004, 0x10008, 0x10010, 0x20010 };
static const char* const SZ[5] = { "1", "4", "8", "16", "2x16" };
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
static uint16_t w[4][5][4], c[4][5][4];

static void header() {
    printf("\nobs-dma-%s\n", obsName[obsArm]);
    printf("a GPU DMA2 block (size from a register) started between two Timer 2 reads, by pad (line offset) and size, WARM and COLD. No assertions.\n\n");
}

int main() {
    if (obsArm == 1) header();   /* pre: the header ahead of the window */
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    write32(0x1F8010F0u, read32(0x1F8010F0u) | 0x00000800u);   // DPCR: DMA2 enabled
    const uint32_t ra = (uint32_t)&pk[0];
    for (int r = 0; r < 4; r++) for (int p = 0; p < 4; p++) for (int s = 0; s < 5; s++) {
        prep(); F[p]((uint32_t)&dummy[0], (uint32_t)&dummy[0x100], BCR[s]); w[p][s][r] = (uint16_t)F[p](0x1F801000u, ra, BCR[s]);
        obs_hook(w[p][s][r]);
        prep(); ac_flush(); c[p][s][r] = (uint16_t)F[p](0x1F801000u, ra, BCR[s]);
        obs_hook(c[p][s][r]);
    }
    gpuIdle(); dmaIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    if (obsArm != 1) header();
    for (int p = 0; p < 4; p++) for (int s = 0; s < 5; s++) {
        printf("PAD%d %-5s WARM", p, SZ[s]);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[p][s][r]);
        printf("  COLD");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)c[p][s][r]);
        printf("\n");
    }
    obs_report((uint32_t)dmaP0, (uint32_t)dmaP3);
    printf("\nobs-dma-%s: Done.\n", obsName[obsArm]);
    for (;;) VSync(0);
}

/* THE OBSERVATION's bodies (every arm has all of them; obsArm picks) */
static volatile uint32_t obsTrace[4096];
static volatile uint32_t obsK, obsSink;
static void __attribute__((noinline, noipa)) obs_hook(uint32_t v) {
    switch (obsArm) {
    case 3: obs_putc('.'); if ((obsK & 63) == 63) obs_putc('\n'); break;                                                   /* mark */
    case 4: obsTrace[(obsK * 2) & 4095] = v; obsTrace[(obsK * 2 + 1) & 4095] = *(volatile uint16_t *)T2_COUNT_; break;   /* buf */
    case 5: if ((obsK & 31) == 0 && (*(volatile uint16_t *)0x1F801054u & 1)) *(volatile uint8_t *)0x1F801050u = 'z'; break;   /* sio */
    case 6: obsSink += *(volatile uint32_t *)0x1F000000u; break;                                                             /* cart */
    default: break;
    }
    (void)v; obsK++;
}
static void __attribute__((noinline, noipa)) obs_report(uint32_t a0, uint32_t a1) {
    uint32_t s = 0; for (int i = 0; i < 4096; i++) s = s * 31u + obsTrace[i];
    printf("OBS %s hooks %u code %x %x trace %08x sink %08x\n", obsName[obsArm], obsK, a0, a1, s, obsSink);
}
