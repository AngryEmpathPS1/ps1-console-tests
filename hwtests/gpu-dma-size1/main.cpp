/*
 * gpu/gpu-dma-size1 - DOES A GPU DMA BLOCK'S SIZE COST THE CPU, OR ONLY THE CODE'S PLACE IN ITS LINE? (the GPU session, 2026-12-09)
 *
 * WHY. gpu-acc-cold3 (d075e445f, SCPH-7001 x6): cold, a 4-word DMA2 block reads 27 and a 16-word one 31 on the console; this core reads 27
 * and 24. Its two functions differ in BOTH the block size and the line offset. In the core the size does nothing (scratch/bcrswap.js swapped
 * the BCR values under each function's own layout: 27 / 24 unchanged) - the 3 is layout. On the console it is unknown which. The r3 GPU cases'
 * DMAs run 5 an op early on this core (STATUS "Where the r3 GPU cold bias lives"), the same sign as DMA16.
 *
 * WHAT IT DOES. One asm function per pad (0-3 nops before the first Timer 2 read; each function aligned to a 16-byte line): lw Timer 2;
 * GP1(04h) = 2; MADR; BCR (from a register - the size changes nothing in the code); CHCR = 01000201h (lui / ori / sw, the fuzz host's way);
 * lw Timer 2. Sizes: 1, 4, 8, 16 words in one block; 2 blocks of 16. A triangle list in RAM. The GPU reset and idle first.
 *   WARM: the function once at a RAM buffer, then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h. 4 reps each.
 *
 * READ IT LIKE THIS. A line: pad and size, WARM's and COLD's cycles. Down a pad's column the size is the only change; across pads the layout.
 * No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-dma-size1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t pk[32] __attribute__((aligned(16))) = { 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004 };
__asm__(".set push\n.set noreorder\n.global ac_flush\nac_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global dmaP0\ndmaP0:\n"
    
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

int main() {
    printf("\ngpu/gpu-dma-size1\n");
    printf("a GPU DMA2 block (size from a register) started between two Timer 2 reads, by pad (line offset) and size, WARM and COLD. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    write32(0x1F8010F0u, read32(0x1F8010F0u) | 0x00000800u);   // DPCR: DMA2 enabled
    const uint32_t ra = (uint32_t)&pk[0];
    for (int r = 0; r < 4; r++) for (int p = 0; p < 4; p++) for (int s = 0; s < 5; s++) {
        prep(); F[p]((uint32_t)&dummy[0], (uint32_t)&dummy[0x100], BCR[s]); w[p][s][r] = (uint16_t)F[p](0x1F801000u, ra, BCR[s]);
        prep(); ac_flush(); c[p][s][r] = (uint16_t)F[p](0x1F801000u, ra, BCR[s]);
    }
    gpuIdle(); dmaIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int p = 0; p < 4; p++) for (int s = 0; s < 5; s++) {
        printf("PAD%d %-5s WARM", p, SZ[s]);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[p][s][r]);
        printf("  COLD");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)c[p][s][r]);
        printf("\n");
    }
    printf("\ngpu/gpu-dma-size1: Done.\n");
    for (;;) VSync(0);
}
