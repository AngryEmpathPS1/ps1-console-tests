/*
 * cpu/irq-line - do the 3 cycles between I_STAT and the CPU stand behind every source of an interrupt? (2026-12-26, zero-reach; behind irq-race3)
 *
 * WHY. irq-race3's STORM found the handler entered with its bit gone in 40 of 256 turns for Timer 2 and 16 - 20 of 128 for the VBlank: the CPU hears of I_STAT 3 cycles late, up and down, and the loop's store comes round
 * every ~20. The emulator put every device's interrupt where a program that POLLS I_STAT sees it and has no such 3 cycles behind it. No program measured the line for the GPU, DMA, SPU, CD or SIO0.
 *
 * WHAT IT DOES. The same storm for each source, one interrupt a turn: interrupts on, a store that acknowledges the source every ~20 cycles, until the handler has run. Entries with the bit set and with it gone. 3 of ~20 = 15% gone.
 *   Timer 2, VBlank   as in irq-race3, the control
 *   GPU               GP0(1Fh) behind a fill of 16 to 512 rows: it comes when the fill is done
 *   DMA 6             an ordering table of 32 to 1,055 words. The CPU's store waits for the bus while it runs: that store's place is then not one of ~20. Read this row by itself
 *   SIO0 receive      a byte with JOY_CTRL's receive interrupt on and NOTHING selected: no pad or card sees it
 *   SPU               the IRQ address on a silent looping voice
 * The CD is NOT here: tools/drivelock.js could not read the form of its writes (Getstat alone), so the test does nothing to the drive at all.
 * No assertions. THE RULE (hwtests/README.md): run here first. Every wait has an end: a source that never comes is counted as "no interrupt".
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT   0x1F801070u
#define I_MASK   0x1F801074u
#define MODE(n)  (0x1F801104u + 16u * (n))
#define TGT(n)   (0x1F801108u + 16u * (n))
#define GP0      0x1F801810u
#define GP1      0x1F801814u
#define DPCR     0x1F8010F0u
#define DICR     0x1F8010F4u
#define JOY(o)   (0x1F801040u + (o))
#define SPU(o)   (0x1F801C00u + (o))

extern "C" {
void storm_int(uint32_t v, uint32_t turns);
void irq_handler();
void bios_flush();
extern uint32_t asm_begin[], asm_end[];
extern volatile uint32_t irq_rec[128];
}
static uint32_t otc[1100];

static void spin(int n) { for (volatile int i = 0; i < n; i++) {} }

enum { T2, VBL, GPU, DMA6, SIO0, SPUI };
static void arm(int s, int i) {
    if (s == T2) { write16(MODE(2), 0); write16(TGT(2), 300 + (i * 5) % 97); write16(MODE(2), 0x0050); }
    if (s == GPU) { write32(GP0, 0x02000000); write32(GP0, (0u << 16) | 640u); write32(GP0, ((16u + (i * 37) % 200) << 16) | 0x100u); write32(GP0, 0x1F000000); }
    if (s == DMA6) { const uint32_t n = 32 + (i * 41) % 1024; write32(0x1F8010E0u, (uint32_t)&otc[n - 1] & 0x1FFFFFFFu); write32(0x1F8010E4u, n); }
    if (s == SPUI) { write16(SPU(0x1AA), 0x8000); spin(3 + (i * 37) % 101); write16(SPU(0x1AA), 0x8040); }
}
static void kick(int s) {
    if (s == DMA6) write32(0x1F8010E8u, 0x11000002);
    if (s == SIO0) write8(JOY(0), 0);
}
static void done(int s) {
    if (s == GPU) write32(GP1, 0x02000000);
    if (s == DMA6) write32(DICR, 0x40C00000u);
    if (s == SIO0) { spin(400); (void)read8(JOY(0)); write16(JOY(0xA), 0x0815); }
    if (s == SPUI) write16(SPU(0x1AA), 0x8000);
}
static void storm(const char* name, int s, uint32_t bit, int turns) {
    int in[3] = { 0, 0, 0 };
    for (int i = -1; i < turns; i++) {                      /* turn -1 brings the code in, not counted */
        write32(I_MASK, 0); irq_rec[0] = 0;
        arm(s, i + 1);
        write32(I_STAT, ~bit);
        kick(s);
        write32(I_MASK, bit);
        storm_int(~bit, 60000);
        write32(I_MASK, 0);
        if (i >= 0) in[irq_rec[0] == 0 ? 2 : (irq_rec[4] & bit) ? 0 : 1]++;
        done(s);
    }
    printf("=> STORM %s: the handler found the bit set %d, gone %d; no interrupt %d\n", name, in[0], in[1], in[2]);
}

int main() {
    printf("\ncpu/irq-line\n");
    printf("a store that acknowledges every ~20 cycles, one interrupt a turn, six sources. No assertions.\n");
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK), dpcr = read32(DPCR), dicr = read32(DICR); uint16_t m2 = read16(MODE(2));
    const uint16_t jm = read16(JOY(8)), jc = read16(JOY(0xA)), jb = read16(JOY(0xE)), sc = read16(SPU(0x1AA)), sa = read16(SPU(0x1A4)), sm = read16(SPU(0x1AC));
    write32(I_MASK, 0);
    volatile uint32_t* vec = (volatile uint32_t*)0x80000080;
    const uint32_t saved[4] = { vec[0], vec[1], vec[2], vec[3] }, h = (uint32_t)irq_handler;
    vec[0] = 0x3C1A0000 | ((h + 0x8000) >> 16); vec[1] = 0x275A0000 | (h & 0xFFFF); vec[2] = 0x03400008; vec[3] = 0;
    bios_flush();

    storm("Timer 2     ", T2, 0x40, 256);
    storm("VBlank      ", VBL, 0x01, 128);
    storm("GPU GP0(1Fh)", GPU, 0x02, 256);
    write32(DPCR, dpcr | 0x08000000); write32(DICR, 0x40C00000u);
    storm("DMA 6       ", DMA6, 0x08, 256);
    write32(DICR, 0x7F000000u); write32(DICR, dicr & 0x00FFFFFFu); write32(DPCR, dpcr);

    write16(JOY(0xA), 0x0040); write16(JOY(8), 0x000D); write16(JOY(0xE), 0x0088); write16(JOY(0xA), 0x0805);   /* no /JOYn: nobody is addressed */
    storm("SIO0 receive", SIO0, 0x80, 256);
    write16(JOY(0xA), 0x0040); write16(JOY(8), jm); write16(JOY(0xE), jb); write16(JOY(0xA), jc);

    /* a silent block that loops on itself at 1000h, voice 0 at volume 0 */
    write16(SPU(0x1AA), 0x8000); spin(200); write16(SPU(0x1AC), 4); write16(SPU(0x1A6), 0x1000 >> 3);
    for (int i = 0; i < 8; i++) write16(SPU(0x1A8), i ? 0 : 0x0700);
    write16(SPU(0x1AA), 0x8010); spin(2000); write16(SPU(0x1AA), 0x8000); spin(200);
    write16(SPU(0), 0); write16(SPU(2), 0); write16(SPU(4), 0x1000); write16(SPU(6), 0x1000 >> 3); write16(SPU(8), 0x00FF); write16(SPU(0xA), 0); write16(SPU(0xE), 0x1000 >> 3); write16(SPU(0x1A4), 0x1000 >> 3);
    write16(SPU(0x188), 1); write16(SPU(0x18A), 0); spin(4000);
    storm("SPU         ", SPUI, 0x200, 256);
    write16(SPU(0x18C), 1); write16(SPU(0x18E), 0); write16(SPU(0x1A4), sa); write16(SPU(0x1AC), sm); write16(SPU(0x1AA), sc);

    vec[0] = saved[0]; vec[1] = saved[1]; vec[2] = saved[2]; vec[3] = saved[3];
    bios_flush();
    write16(MODE(2), m2);
    write32(I_STAT, 0); write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ncpu/irq-line: Done.\n");
    for (;;) VSync(0);
}
