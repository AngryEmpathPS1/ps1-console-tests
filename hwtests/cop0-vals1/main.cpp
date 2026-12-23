/*
 * cpu/cop0-vals1 - COP0 registers, CAUSE's writable bits, BadVaddr, COM_DELAY's bits and the scratchpad's size, as values (queue session, 2026-12-22)
 *
 * WHY. Mutation batch 6a: five wrong rules were each seen by one gate only (nocash or redux): a store's address error not latching BadVaddr, cop0r10 readable, CAUSE bit 9 not
 * writable, COM_DELAY (1F801020h) bit 17 lost, a 512-byte scratchpad. This prints each as a value the consoles can be asked for.
 *
 * WHAT IT DOES. Interrupts off, the general exception vector (80000080h) pointed at a handler that keeps CAUSE, EPC and BadVaddr and skips the instruction; everything put back.
 *   MFC0 r     mfc0 from cop0 r0..r15: the exception code, or -- (no value printed: several are leftovers)
 *   CAUSE w    CAUSE written, read back, bits 8, 9 and 11-15 (10 is the live interrupt line)
 *   ADDR op+o  a misaligned load or store: the exception code, BadVaddr less the buffer's address; then BadVaddr again after a reserved instruction (does it hold)
 *   COMD w     COM_DELAY written, read back; the BIOS's value put back at once
 *   SPAD       256 words written, the words that read back wrong; then a read just past the end, 1F800400h
 * There are no assertions - compare against your emulator.
 * THE RULE: `node tools/hwrunner.js cop0-vals1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" void cvHandler(void);
__asm__(".text\n.set push\n.set noreorder\n.set noat\n.balign 16\n.global cvHandler\ncvHandler:\n"
        "  mfc0 $t8, $13\n  mfc0 $t7, $8\n  mfc0 $t6, $14\n  nop\n  addiu $k0, $t6, 4\n  jr $k0\n  rfe\n.set pop\n");

struct Got { uint32_t cause, badv, v; };
static uint32_t buf[8] __attribute__((aligned(16)));
static uint32_t spSave[256];

/* one instruction (operands %3 = address or value) under the handler: cause 0 = no exception */
#define TRY(g, insn, in) __asm__ volatile(".set push\n.set noreorder\n.set noat\n  move $t8, $zero\n  move $t7, $zero\n  li %2, 0\n  nop\n  " insn "\n  nop\n  nop\n  nop\n  nop\n" \
    "  move %0, $t8\n  move %1, $t7\n.set pop\n" : "=&r"((g).cause), "=&r"((g).badv), "=&r"((g).v) : "r"(in) : "t6", "t7", "t8", "memory")

static void flushCache() {
    __asm__ volatile("li $t2, 0xA0\n\tli $t1, 0x44\n\tjalr $t2\n\tnop\n\t"
                     :::"t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "v0", "v1", "a0", "a1", "a2", "a3", "ra", "memory");
}
static void irqOff() { __asm__ volatile(".set push\n.set noreorder\n  mfc0 $t8, $12\n  nop\n  srl $t8, $t8, 1\n  sll $t8, $t8, 1\n  mtc0 $t8, $12\n  nop\n  nop\n.set pop\n" ::: "t8"); }
static uint32_t causeRW(uint32_t w) {
    uint32_t r;
    __asm__ volatile(".set push\n.set noreorder\n  mtc0 %1, $13\n  nop\n  nop\n  nop\n  mfc0 %0, $13\n  nop\n  nop\n  mtc0 $zero, $13\n  nop\n  nop\n.set pop\n" : "=&r"(r) : "r"(w));
    return r & 0xFB00u;
}

int main() {
    static Got m[16], a[10], k;
    static const uint32_t CW[6] = { 0, 0x100, 0x200, 0x300, 0xFFFFFFFFu, 0xFFFFFCFFu };
    static const uint32_t DW[7] = { 0x00010000u, 0x00020000u, 0x00030000u, 0x00040000u, 0xFFFC0000u, 0x0000FFFFu, 0xFFFFFFFFu };
    static uint32_t cr[6], dr[7]; uint32_t spBad = 0, spFirst = 0xFFF;
    static Got past;
    printf("\ncpu/cop0-vals1\n");
    printf("COP0 registers, CAUSE's writable bits, BadVaddr, COM_DELAY's bits, the scratchpad's size. No assertions.\n\n");
    EnterCriticalSection();
    volatile uint32_t *vec = (volatile uint32_t *)0xA0000080u; const uint32_t h = (uint32_t)&cvHandler;
    uint32_t sv[4]; for (int i = 0; i < 4; i++) sv[i] = vec[i];
    vec[0] = 0x3C1A0000u | (h >> 16); vec[1] = 0x375A0000u | (h & 0xFFFFu); vec[2] = 0x03400008u; vec[3] = 0;   /* lui k0 / ori k0 / jr k0 / nop */
    flushCache(); irqOff();
#define M(r) TRY(m[r], "mfc0 %2, $" #r, 0)
    M(0); M(1); M(2); M(3); M(4); M(5); M(6); M(7); M(8); M(9); M(10); M(11); M(12); M(13); M(14); M(15);
    const uint32_t b = (uint32_t)buf;
    TRY(a[0], "lw %2, 1(%3)", b); TRY(a[1], "lw %2, 2(%3)", b); TRY(a[2], "lh %2, 5(%3)", b); TRY(a[3], "lhu %2, 7(%3)", b);
    TRY(a[4], "sw $zero, 9(%3)", b); TRY(a[5], "sw $zero, 10(%3)", b); TRY(a[6], "sh $zero, 13(%3)", b); TRY(a[7], "sh $zero, 15(%3)", b);
    TRY(k, "mfc0 %2, $0", 0);
    for (int i = 0; i < 6; i++) cr[i] = causeRW(CW[i]);
    volatile uint32_t *cd = (volatile uint32_t *)0x1F801020u; const uint32_t old = *cd;
    for (int i = 0; i < 7; i++) { *cd = DW[i]; dr[i] = *cd; *cd = old; }
    volatile uint32_t *sp = (volatile uint32_t *)0x1F800000u;
    for (int i = 0; i < 256; i++) spSave[i] = sp[i];
    for (int i = 0; i < 256; i++) sp[i] = 0xA5000000u + (uint32_t)i;
    for (int i = 0; i < 256; i++) if (sp[i] != 0xA5000000u + (uint32_t)i) { if (!spBad) spFirst = (uint32_t)i; spBad++; }
    for (int i = 0; i < 256; i++) sp[i] = spSave[i];
    TRY(past, "lw %2, 0(%3)", 0x1F800400u);
    for (int i = 0; i < 4; i++) vec[i] = sv[i];
    flushCache(); irqOff();
    ExitCriticalSection();
    for (int i = 0; i < 16; i++) { if (m[i].cause) printf("MFC0 r%d exc=%02x\n", i, (unsigned)((m[i].cause >> 2) & 31)); else printf("MFC0 r%d exc=--\n", i); }
    static const char *const OP[8] = { "lw+1", "lw+2", "lh+5", "lhu+7", "sw+9", "sw+10", "sh+13", "sh+15" };
    for (int i = 0; i < 8; i++) printf("ADDR %s exc=%02x badv=+%d\n", OP[i], (unsigned)((a[i].cause >> 2) & 31), (int)(a[i].badv - b));
    printf("ADDR then a reserved mfc0 exc=%02x badv=+%d\n", (unsigned)((k.cause >> 2) & 31), (int)(k.badv - b));
    for (int i = 0; i < 6; i++) printf("CAUSE w=%08x r=%04x\n", (unsigned)CW[i], (unsigned)cr[i]);
    for (int i = 0; i < 7; i++) printf("COMD w=%08x r=%08x\n", (unsigned)DW[i], (unsigned)dr[i]);
    printf("SPAD wrong=%d first=%03x\n", (int)spBad, (unsigned)spFirst);
    if (past.cause) printf("SPAD past the end exc=%02x\n", (unsigned)((past.cause >> 2) & 31)); else printf("SPAD past the end exc=-- v=%08x\n", (unsigned)past.v);
    printf("\ncpu/cop0-vals1: Done.\n");
    for (;;) VSync(0);
}
