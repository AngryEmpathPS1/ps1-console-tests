/*
 * obs-rfr-p4k - hwtests/cpu-rfr-fill's measurement under the observer arm "p4k" (experiments/observer/gen.js writes this file;
 * edit the generator). F probe pass p0: 16 Timer 2 differences at refresh-grid phases p0..p0+15 (LOAD a RAM load, FILL0 / FILL2 a cold
 * line from word 0 / 2). No assertions. Run it here first: node tools/hwrunner.js hwtests/build/obs-rfr-p4k.exe --emu --crumbs
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define T2_TGT   0x1F801128u
#define NPROBE 3

/* THE OBSERVATION (experiments/observer/gen.js): EVERY arm carries every hook body, picked at run time by obsArm (one data word), so the
 * code and data of all the non-placement arms are the same bytes but that word - the compiler cannot lay one arm out unlike another
 * (the first build const-propagated the hook's argument away in some arms: main 984 / 988 / 992 bytes, the emulator's window 110 / 101 / 108) */
static volatile uint32_t obsArm = 7;   /* 1 pre, 2 clean, 3 mark, 4 buf, 5 sio, 6 cart, 7 p4k, 8 pline (from 1: a 0 puts the word in .bss and moves the data) */
static const char *const obsName[9] = { "?", "pre", "clean", "mark", "buf", "sio", "cart", "p4k", "pline" };
#define T2_COUNT_ 0x1F801120u
extern "C" void obs_putc(int c);
__asm__(".set push\n.set noreorder\n.global obs_putc\nobs_putc:\n  li $t1, 0x3C\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(3Ch) putchar: the runner's
static void __attribute__((noinline, noipa)) obs_hook(uint32_t v);
static void __attribute__((noinline, noipa)) obs_report(uint32_t a0, uint32_t a1);

extern "C" {
uint32_t rf_trial(volatile uint16_t *t2, uint32_t target, uint32_t go, uint32_t *data);
extern char rf_P[], rf_A[], rf_Aend[], rf_load[], rf_fill0[], rf_fill2[];
uint32_t rfData[4] __attribute__((aligned(16)));
}

__asm__(
    ".set push\n.set noreorder\n.set noat\n"
    ".text\n.skip 4096\n.balign 4096\n.global rf_P\nrf_P:\n"
    "rf_C0:\n  nop\n  nop\n  j rf_R\n  nop\n"
    "  nop\n  nop\n"
    "rf_C2:\n  j rf_R\n  nop\n"
    ".balign 4096\n.global rf_T\nrf_T:\n"
    "  .rept 512\n  nop\n  .endr\n  jr $ra\n  nop\n"
    ".balign 4096\n.skip 0x900\n.global rf_A\nrf_A:\n"
    "rf_align:\n"
    "  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n"
    "  bltz $t1, 3f\n  nop\n"
    "  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "rf_slide:\n  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    ".global rf_load\nrf_load:\n"
    "  lhu $t4, 0($t8)\n  lw $t0, 0($a3)\n  lhu $t6, 0($t8)\n  nop\n"
    "  subu $v0, $t6, $t4\n  jr $t9\n  andi $v0, $v0, 0xFFFF\n"
    ".global rf_fill0\nrf_fill0:\n"
    "  lhu $t4, 0($t8)\n  j rf_C0\n  nop\n"
    ".global rf_fill2\nrf_fill2:\n"
    "  lhu $t4, 0($t8)\n  j rf_C2\n  nop\n"
    "rf_R:\n  lhu $t6, 0($t8)\n  nop\n"
    "  subu $v0, $t6, $t4\n  jr $t9\n  andi $v0, $v0, 0xFFFF\n"
    ".global rf_trial\nrf_trial:\n"
    "  addiu $sp, $sp, -8\n  sw $ra, 0($sp)\n  sw $s0, 4($sp)\n"
    "  move $t8, $a0\n  move $v1, $a2\n  move $s0, $a1\n"
    "  lw $a1, 12($a3)\n  jal rf_align\n  nop\n"
    "  la $t9, 4f\n  jr $v1\n  nop\n"
    "4:\n  jal rf_T\n  nop\n"
    "  jal rf_slide\n  nop\n"
    "  lw $a1, 12($a3)\n  jal rf_align\n  nop\n"
    "  move $a1, $s0\n  jal rf_align\n  nop\n"
    "  la $t9, 5f\n  jr $v1\n  nop\n"
    "5:\n  lw $s0, 4($sp)\n  lw $ra, 0($sp)\n  nop\n  jr $ra\n  addiu $sp, $sp, 8\n"
    ".global rf_Aend\nrf_Aend:\n"
    ".set pop\n");

static uint16_t res[2][NPROBE][256];

static void header() {
    printf("\nobs-rfr-%s\n", obsName[obsArm]);
    printf("F probe pass p0: Timer 2 counts of one probe at refresh-grid phases p0..p0+15 (LOAD = a RAM data load, the runner's probe;\n");
    printf("FILL0 = a cold line fetched from word 0, FILL2 = from word 2). Where it meets the refresh it reads longer. No assertions.\n\n");
}

int main() {
    if (obsArm == 1) header();   /* pre: the header ahead of the window */
    const char *nm[NPROBE] = { "LOAD", "FILL0", "FILL2" };
    const uint32_t go[NPROBE] = { (uint32_t)rf_load, (uint32_t)rf_fill0, (uint32_t)rf_fill2 };
    const uint32_t pI = ((uint32_t)rf_P >> 4) & 0xFF, aI = ((uint32_t)rf_A >> 4) & 0xFF, aE = (((uint32_t)rf_Aend + 15) >> 4) & 0xFF;
    const bool ok = aI >= pI + 129 && aE > aI && (((uint32_t)rf_P) & 0xFFF) == 0;
    rfData[0] = 0;
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), g2 = read16(T2_TGT);
    write16(T2_TGT, 49150);
    write16(T2_MODE, 0x0008);
    volatile uint16_t *t2 = (volatile uint16_t *)T2_COUNT;
    for (int pass = 0; pass < 2; pass++)
        for (int v = 0; v < NPROBE; v++)
            for (int p = 0; p < 256; p++) {
                uint32_t base = (((uint32_t)*t2 + 8000u) % 49152u) & ~0xFFu; if (base >= 49152u - 4096u) base = 256;
                const uint32_t tg = base | (uint32_t)p;
                rfData[3] = (tg + 49152u - 1024u) % 49152u;
                res[pass][v][p] = (uint16_t)rf_trial(t2, tg, go[v], rfData);
                obs_hook(res[pass][v][p]);
            }
    write16(T2_TGT, g2);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    if (obsArm != 1) header();
    printf("LAYOUT P %x A %x-%x %s\n", (uint32_t)rf_P, (uint32_t)rf_A, (uint32_t)rf_Aend, ok ? "OK" : "BAD");
    for (int pass = 0; pass < 2; pass++)
        for (int v = 0; v < NPROBE; v++)
            for (int p0 = 0; p0 < 256; p0 += 16) {
                printf("F %s %d %3d:", nm[v], pass, p0);
                for (int i = 0; i < 16; i++) printf(" %u", res[pass][v][p0 + i]);
                printf("\n");
            }
    obs_report((uint32_t)rf_A, (uint32_t)rf_P);
    printf("\nobs-rfr-%s: Done.\n", obsName[obsArm]);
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
